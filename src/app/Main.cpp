// Hollow Descent: the playable view. The rules live in hd::Game (headless, tested); this file draws them with
// KayKit models – the dungeon pieces, the Knight and the skeletons with their animations – a third-person
// camera with lock-on, torches and a bonfire, post-processing, synthesized sounds, the HUD and the menus.
//
// Keyboard + mouse: WASD move, mouse look, LMB light attack, RMB heavy attack, Shift (hold) block, Space
// roll, R drink a flask, E interact (bonfire, chest, the way down), Q / MMB lock-on, Esc pause. Gamepad: left
// stick move, right stick look, RB light, RT heavy, LB block, East roll, West flask, South interact, R3
// lock-on, Start pause. Debug: HD_DEMO=1 plays by itself; HD_CAPTURE=file.png saves frame HD_CAPTURE_FRAME
// (default 90) and quits; HD_DEPTH=n starts the run on floor n.
#include "app/Actor.h"
#include "app/Kit.h"
#include "game/Game.h"
#include "game/Progress.h"

#include <mge/mge.h>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace {

    using hd::EnemyKind;
    using hd::EnemyState;
    using hd::EventKind;
    using hd::PlayerAction;

    constexpr float kPi = 3.14159265f;

    enum class Screen : std::uint8_t {
        Title,
        Game,
        Pause,
        Settings,
        Bonfire,
        Dead,
        Victory
    };

    struct EnemyView {
        hd::Actor actor;
        float runTime = 0.0f;
        float idleOffset = 0.0f;
    };

    struct Torch {
        glm::vec3 flame{0.0f};
        mge::ParticleEmitter fire;
    };

    // Clips of the KayKit rigs (looked up by name once per model)
    struct PlayerClips {
        int idle, run, walkBack, strafeLeft, strafeRight, block, roll, light, heavy, hit, blockHit, drink,
            death, interact;
    };
    struct EnemyClips {
        int idle, combatIdle, walk, run, back, attack, hit, death;
    };

    std::string actName(int depth) {
        static const char* names[] = {"The Ossuary", "The Sunken Halls", "The Hollow Throne"};
        return names[std::clamp(hd::actOf(depth), 0, 2)];
    }

    class HollowDescentApp : public mge::Application {
    public:
        HollowDescentApp() : mge::Application(makeConfig()) {
            addModule<mge::PlatformModule>();
            addModule<mge::GpuModule>();
            addModule<mge::AudioModule>();
        }

    protected:
        bool onInit() override {
            m_platform = getModule<mge::PlatformModule>();
            m_gpu = getModule<mge::GpuModule>();
            m_audio = getModule<mge::AudioModule>();
            if (!m_platform || !m_gpu) return false;
            useSourceAssetsIfNeeded();
            bindInput();
            m_demo = std::getenv("HD_DEMO") != nullptr;
            if (const char* capture = std::getenv("HD_CAPTURE")) m_capturePath = capture;
            if (const char* frame = std::getenv("HD_CAPTURE_FRAME")) m_captureFrame = std::atoi(frame);
            if (const char* depth = std::getenv("HD_DEPTH"))
                m_startDepth = std::clamp(std::atoi(depth), 1, 9);
            m_headless = m_demo || !m_capturePath.empty() || std::getenv("MGE_MAX_FRAMES") != nullptr;

            m_saveFile = mge::userDataPath("hollow-descent", "hollow-descent") / "progress.sav";
            if (!m_headless) hd::Progress::load(m_saveFile, m_progress);

            mge::GpuDevice& device = m_gpu->device();
            const SDL_GPUTextureFormat format = m_gpu->swapchainFormat();
            m_post = std::make_unique<mge::PostProcess>(device, format);
            const SDL_GPUTextureFormat sceneFormat =
                m_post->valid() ? mge::PostProcess::kSceneFormat : format;
            if (!m_post->valid()) m_post.reset();
            m_renderer = std::make_unique<mge::MeshRenderer>(device, sceneFormat);
            m_particles = std::make_unique<mge::ParticleRenderer>(device, sceneFormat);
            m_ui2d = std::make_unique<mge::Renderer2D>(device, format);
            m_palette = std::make_unique<mge::JointPalette>(device);
            m_instances = std::make_unique<mge::InstanceBuffer>(device);
            if (!m_renderer->valid() || !m_ui2d->valid() || !m_particles->valid() || !m_palette->valid() ||
                !m_instances->valid())
                return false;
            if (m_post) {
                mge::PostSettings post;
                post.bloom = true;
                post.bloomThreshold = 1.0f;
                post.bloomIntensity = 0.5f;
                post.tonemap = mge::Tonemap::Aces;
                post.exposure = 1.0f;
                post.colorGrading = true;
                post.grade.contrast = 1.08f;
                post.grade.saturation = 0.9f;
                post.grade.temperature = 0.08f;
                post.vignette = 0.45f;
                post.fxaa = true;
                m_post->setSettings(post);
            }
            mge::ShadowSettings shadows;
            shadows.enabled = true;
            shadows.maxDistance = 35.0f;
            m_shadows = std::make_unique<mge::ShadowMap>(device, shadows);
            if (!m_shadows->valid()) m_shadows.reset();

            if (!m_kit.load(device)) {
                MGE_LOG_ERROR("HollowDescent", "KayKit models missing: run scripts/fetch-kaykit.sh");
                return false;
            }
            m_bonfireMesh = device.uploadMesh(bonfireMesh());
            m_boltMesh = device.uploadMesh(mge::primitives::uvSphere(0.22f, 12, 8, {0.6f, 0.4f, 1.0f, 1.0f}));
            m_echoMesh = device.uploadMesh(mge::primitives::uvSphere(0.3f, 16, 10, {0.5f, 0.9f, 1.0f, 1.0f}));

            mge::ThirdPersonCameraConfig cameraConfig;
            cameraConfig.distance = 5.5f;
            cameraConfig.pivotOffset = {0.0f, 2.0f, 0.0f};
            cameraConfig.sensitivity = m_sensitivity;
            m_camera = mge::ThirdPersonCamera(cameraConfig, -90.0f, -18.0f);
            m_camera.setCollisionProbe([this](const glm::vec3& origin, const glm::vec3& direction,
                                              float maxDistance) -> std::optional<float> {
                if (!m_game) return std::nullopt;
                if (auto hit = m_game->dungeon().collider().raycast(mge::Ray(origin, direction), maxDistance))
                    return hit->distance;
                return std::nullopt;
            });

            m_fire = mge::ParticleEmitter(mge::particles::fire());
            m_sparks = mge::ParticleEmitter(mge::particles::sparks());
            mge::ParticleEmitterDesc wisps = mge::particles::fire();
            wisps.rate = 14.0f;
            wisps.colorOverLife =
                mge::ParticleGradient::fade({0.5f, 0.9f, 1.0f, 0.9f}, {0.2f, 0.4f, 1.0f, 0.0f});
            m_echoWisps = mge::ParticleEmitter(wisps);
            mge::ParticleEmitterDesc trail = mge::particles::sparks();
            trail.rate = 0.0f;
            trail.gravity = {0.0f, 0.5f, 0.0f};
            trail.colorOverLife =
                mge::ParticleGradient::fade({0.7f, 0.5f, 1.0f, 1.0f}, {0.3f, 0.1f, 0.8f, 0.0f});
            m_boltTrail = mge::ParticleEmitter(trail);
            mge::ParticleEmitterDesc dust = mge::particles::smoke();
            dust.rate = 0.0f;
            dust.colorOverLife =
                mge::ParticleGradient::fade({0.8f, 0.75f, 0.65f, 0.5f}, {0.5f, 0.45f, 0.4f, 0.0f});
            m_dust = mge::ParticleEmitter(dust);

            if (m_audio) {
                m_sndSwing = m_audio->addSfx(mge::sfx::mutate(mge::sfx::click(), 0.4f, 7));
                m_sndHit = m_audio->addSfx(mge::sfx::hurt(3));
                m_sndPlayerHit = m_audio->addSfx(mge::sfx::explosion(5));
                m_sndBlock = m_audio->addSfx(mge::sfx::mutate(mge::sfx::hurt(8), 0.5f, 2));
                m_sndRest = m_audio->addSfx(mge::sfx::powerUp(2));
                m_sndSouls = m_audio->addSfx(mge::sfx::coin(4));
                m_sndRoll = m_audio->addSfx(mge::sfx::jump(6));
                m_sndClick = m_audio->addSfx(mge::sfx::click(1));
                m_sndCast = m_audio->addSfx(mge::sfx::mutate(mge::sfx::powerUp(9), 0.6f, 3));
                m_sndChest = m_audio->addSfx(mge::sfx::powerUp(5));
                m_sndDrink = m_audio->addSfx(mge::sfx::mutate(mge::sfx::coin(11), 0.5f, 4));
            }

            if (m_headless) {
                newRun();
            } else {
                m_screen = Screen::Title;
                m_platform->setCursorLocked(false);
            }
            return true;
        }

        void onFixedUpdate(float) override {
            if (!m_game || m_screen != Screen::Game) return;
            hd::Input input = m_demo ? demoInput() : m_pending;
            if (!m_demo) {
                const glm::vec2 stick(m_platform->axis("MoveX"), m_platform->axis("MoveZ"));
                const glm::vec3 move = m_camera.right() * stick.x - m_camera.flatForward() * stick.y;
                input.move = glm::vec2(move.x, move.z);
                if (glm::length(input.move) > 1.0f) input.move = glm::normalize(input.move);
                input.block = m_platform->isActionDown("Block");
            }
            if (m_lockedEnemy >= 0 && std::size_t(m_lockedEnemy) < m_game->enemies().size()) {
                const glm::vec3 to =
                    m_game->enemies()[std::size_t(m_lockedEnemy)].position - m_game->playerPosition();
                input.lockOn = true;
                input.lockYaw = std::atan2(to.x, to.z);
            }
            m_pending = {};
            const int depthBefore = m_game->depth();
            m_game->step(input);
            for (const hd::Event& e : m_game->events()) onEvent(e);
            m_game->events().clear();
            if (m_game->depth() != depthBefore) buildFloor();
            if (m_game->dead()) {
                m_deathTimer += hd::Game::kStep;
                if (m_deathTimer > 3.0f && m_screen == Screen::Game) {
                    m_screen = Screen::Dead;
                    m_platform->setCursorLocked(false);
                    if (m_demo) newRun();
                }
            }
            if (m_game->outcome() == hd::RunOutcome::Victory) {
                m_victoryTimer += hd::Game::kStep;
                if (m_victoryTimer > 4.0f && m_screen == Screen::Game) {
                    m_screen = Screen::Victory;
                    m_platform->setCursorLocked(false);
                }
            }
        }

        void onUpdate(float dt) override {
            m_clock += dt;
            if (m_platform->wasActionPressed("Pause")) {
                if (m_screen == Screen::Game)
                    m_screen = Screen::Pause;
                else if (m_screen == Screen::Pause || m_screen == Screen::Bonfire)
                    m_screen = Screen::Game;
                else if (m_screen == Screen::Settings)
                    m_screen = Screen::Pause;
                m_platform->setCursorLocked(m_screen == Screen::Game && !m_headless);
            }
            if (m_screen == Screen::Game && m_game) {
                // Edge-triggered actions are latched until the next fixed step consumes them
                m_pending.light |= m_platform->wasActionPressed("Light");
                const bool trigger = m_platform->axis("HeavyTrigger") > 0.5f; // RT has no button binding
                m_pending.heavy |= m_platform->wasActionPressed("Heavy") || (trigger && !m_triggerHeld);
                m_triggerHeld = trigger;
                m_pending.roll |= m_platform->wasActionPressed("Roll");
                m_pending.interact |= m_platform->wasActionPressed("Interact");
                m_pending.flask |= m_platform->wasActionPressed("Flask");
                if (m_platform->wasActionPressed("LockOn")) toggleLockOn();
            }
            if (!m_game) return;
            updateLockOn();

            mge::ThirdPersonCameraInput look;
            if (m_screen == Screen::Game) {
                const mge::Vec2f mouse = m_platform->input().mouseDelta();
                look.lookX = mouse.x + m_platform->axis("LookX") * 600.0f * dt;
                look.lookY = mouse.y + m_platform->axis("LookY") * 600.0f * dt;
            }
            m_camera.config().sensitivity = m_sensitivity;
            m_camera.config().invertY = m_invertY;
            const bool paused = m_screen == Screen::Pause || m_screen == Screen::Settings;
            m_camera.update(paused ? 0.0f : dt, m_game->playerPosition(), look);

            const float simDt = paused ? 0.0f : dt;
            m_shake = std::max(0.0f, m_shake - dt * 3.0f);
            m_fade = std::max(0.0f, m_fade - dt * 1.2f);
            m_messageTimer = std::max(0.0f, m_messageTimer - dt);
            m_fire.update(simDt, m_game->dungeon().bonfire() + glm::vec3(0.0f, 0.2f, 0.0f));
            m_sparks.update(simDt);
            m_dust.update(simDt);
            for (const hd::Bolt& b : m_game->bolts()) m_boltTrail.burst(2, b.position);
            m_boltTrail.update(simDt);
            const hd::EchoDrop& echo = m_game->echoDrop();
            if (echo.active != m_echoWisps.emitting()) {
                if (echo.active)
                    m_echoWisps.play();
                else
                    m_echoWisps.stop();
            }
            m_echoWisps.update(simDt, echo.position + glm::vec3(0.0f, 0.3f, 0.0f));
            const glm::vec3 me = m_game->playerPosition();
            for (Torch& t : m_torches)
                if (glm::length(t.flame - me) < 26.0f) t.fire.update(simDt, t.flame);
            animate(simDt);
        }

        void onRender() override {
            const mge::GpuFrame* frame = m_gpu->frame();
            if (!frame) return;
            renderTo(*frame->cmd, frame->swapchain, frame->width, frame->height);
            if (!m_capturePath.empty() && time().frameCount() == std::uint64_t(m_captureFrame))
                capture(frame->width, frame->height);
        }

        void onShutdown() override {
            clearFloor();
            m_player.destroy(m_registry);
            m_kit.clear();
            m_bonfireMesh = {};
            m_boltMesh = {};
            m_echoMesh = {};
            m_shadows.reset();
            m_instances.reset();
            m_palette.reset();
            m_particles.reset();
            m_ui2d.reset();
            m_renderer.reset();
            m_post.reset();
        }

    private:
        static mge::ApplicationConfig makeConfig() {
            mge::ApplicationConfig config;
            config.title = "Hollow Descent";
            config.width = 1280;
            config.height = 720;
            config.tickRate = 1.0 / hd::Game::kStep;
            return config;
        }

        // Running from the build tree: the models are in the source tree's assets/
        static void useSourceAssetsIfNeeded() {
            if (std::getenv("MGE_ASSET_DIR")) return;
            const std::filesystem::path exe = mge::executableDir();
            if (std::filesystem::is_directory(exe / "assets") ||
                std::filesystem::is_directory(exe / "../assets"))
                return;
#ifdef HD_SOURCE_ASSET_DIR
            if (std::filesystem::is_directory(HD_SOURCE_ASSET_DIR)) mge::setAssetRoot(HD_SOURCE_ASSET_DIR);
#endif
        }

        void bindInput() {
            auto& actions = m_platform->actions();
            actions.bindAxis("MoveX", mge::Key::D, mge::Key::A);
            actions.bindAxis("MoveZ", mge::Key::S, mge::Key::W);
            actions.bindAxis("MoveX", mge::GamepadAxis::LeftX);
            actions.bindAxis("MoveZ", mge::GamepadAxis::LeftY);
            actions.bindAxis("LookX", mge::GamepadAxis::RightX);
            actions.bindAxis("LookY", mge::GamepadAxis::RightY);
            actions.bind("Light", mge::MouseButton::Left);
            actions.bind("Light", mge::Key::J);
            actions.bind("Light", mge::GamepadButton::RightShoulder);
            actions.bind("Heavy", mge::MouseButton::Right);
            actions.bind("Heavy", mge::Key::K);
            actions.bindAxis("HeavyTrigger", mge::GamepadAxis::RightTrigger);
            actions.bind("Block", mge::Key::LeftShift);
            actions.bind("Block", mge::Key::L);
            actions.bind("Block", mge::GamepadButton::LeftShoulder);
            actions.bind("Roll", mge::Key::Space);
            actions.bind("Roll", mge::GamepadButton::East);
            actions.bind("Flask", mge::Key::R);
            actions.bind("Flask", mge::GamepadButton::West);
            actions.bind("Interact", mge::Key::E);
            actions.bind("Interact", mge::GamepadButton::South);
            actions.bind("LockOn", mge::Key::Q);
            actions.bind("LockOn", mge::MouseButton::Middle);
            actions.bind("LockOn", mge::GamepadButton::RightStick);
            actions.bind("Pause", mge::Key::Escape);
            actions.bind("Pause", mge::GamepadButton::Start);
        }

        // --- Runs and floors ---

        void newRun() {
            const std::uint32_t seed = m_progress.nextRunSeed();
            ++m_progress.runs;
            saveProgress();
            m_game = std::make_unique<hd::Game>(seed, m_progress.echo);
            if (m_startDepth > 1) m_game->startFloor(m_startDepth);
            m_deathTimer = 0.0f;
            m_victoryTimer = 0.0f;
            m_lockedEnemy = -1;
            m_camera.clearLockOn();
            m_player.destroy(m_registry);
            m_player.spawn(
                m_registry, m_kit.knight(),
                {"1H_Sword_Offhand", "Badge_Shield", "Rectangle_Shield", "Spike_Shield", "2H_Sword"});
            const hd::Actor& p = m_player;
            m_playerClips = {p.clip("Idle"),
                             p.clip("Running_A"),
                             p.clip("Walking_Backwards"),
                             p.clip("Running_Strafe_Left"),
                             p.clip("Running_Strafe_Right"),
                             p.clip("Blocking"),
                             p.clip("Dodge_Forward"),
                             p.clip("1H_Melee_Attack_Slice_Diagonal"),
                             p.clip("1H_Melee_Attack_Chop"),
                             p.clip("Hit_A"),
                             p.clip("Block_Hit"),
                             p.clip("Use_Item"),
                             p.clip("Death_A"),
                             p.clip("Interact")};
            buildFloor();
            m_screen = Screen::Game;
            m_platform->setCursorLocked(!m_headless);
        }

        void saveProgress() {
            if (!m_headless) m_progress.save(m_saveFile);
        }

        void clearFloor() {
            for (const mge::Entity e : m_floorEntities)
                if (m_registry.valid(e)) m_registry.destroy(e);
            m_floorEntities.clear();
            for (EnemyView& v : m_enemyViews) v.actor.destroy(m_registry);
            m_enemyViews.clear();
            m_chestLids.clear();
            m_chestCoins.clear();
            m_torches.clear();
        }

        // A static model at a place; its entities are the floor's (destroyed with it)
        mge::Entity place(const mge::GpuModel& model, const glm::vec3& position, float yaw,
                          float scale = 1.0f) {
            const mge::Entity holder = m_registry.create();
            mge::Transform t;
            t.position = position;
            t.rotation = glm::angleAxis(yaw, glm::vec3(0.0f, 1.0f, 0.0f));
            t.scale = glm::vec3(scale);
            m_registry.add<mge::Transform>(holder, t);
            m_floorEntities.push_back(holder);
            const mge::ModelInstance instance = mge::instantiateModel(m_registry, model);
            for (const mge::Entity e : instance.rootEntities)
                m_registry.add<mge::Parent>(e, mge::Parent{holder});
            m_floorEntities.insert(m_floorEntities.end(), instance.entities.begin(), instance.entities.end());
            m_lastInstance = instance;
            return holder;
        }

        void buildFloor() {
            clearFloor();
            const hd::Dungeon& d = m_game->dungeon();
            const int act = hd::actOf(d.depth());
            int banner = 0;
            for (const hd::Piece& piece : d.pieces()) {
                if (const mge::GpuModel* model = m_kit.piece(piece.kind, act))
                    place(*model, piece.position, piece.yaw);
                const glm::vec3 inward(std::sin(piece.yaw), 0.0f, std::cos(piece.yaw));
                if (piece.kind == hd::PieceKind::WallTorch) {
                    const glm::vec3 base = piece.position + inward * 0.5f + glm::vec3(0.0f, 2.1f, 0.0f);
                    place(m_kit.torch(), base, piece.yaw);
                    mge::ParticleEmitterDesc flame = mge::particles::fire();
                    flame.rate = 28.0f;
                    flame.radius = 0.08f;
                    flame.sizeMin = 0.16f;
                    flame.sizeMax = 0.26f;
                    flame.capacity = 64;
                    flame.seed = std::uint64_t(m_torches.size() + 1);
                    m_torches.push_back(
                        {base + inward * 0.42f + glm::vec3(0.0f, 0.75f, 0.0f), mge::ParticleEmitter(flame)});
                } else if (piece.kind == hd::PieceKind::WallBanner) {
                    place(m_kit.banner(banner++), piece.position, piece.yaw);
                }
            }
            place(m_kit.bonfireSword(), d.bonfire() + glm::vec3(0.0f, 0.15f, 0.0f), 0.6f, 0.8f);
            for (const hd::Chest& c : m_game->chests()) {
                place(m_kit.chest(), c.position, c.yaw);
                mge::Entity lid{};
                for (std::size_t i = 0; i < m_kit.chest().nodes.size(); ++i)
                    if (m_kit.chest().nodes[i].name == "chest_lid") lid = m_lastInstance.entities[i];
                m_chestLids.push_back(lid);
                m_chestCoins.push_back(mge::Entity{});
            }
            for (const hd::Enemy& e : m_game->enemies()) {
                EnemyView v;
                spawnEnemy(v.actor, e.kind);
                v.idleOffset = float(m_enemyViews.size()) * 0.37f;
                m_enemyViews.push_back(std::move(v));
            }
            if (!m_enemyViews.empty()) {
                const hd::Actor& a = m_enemyViews[0].actor;
                m_enemyClips = {
                    a.clip("Idle"),      a.clip("Idle_Combat"),       a.clip("Walking_D_Skeletons"),
                    a.clip("Running_A"), a.clip("Walking_Backwards"), -1,
                    a.clip("Hit_B"),     a.clip("Death_C_Skeletons")};
            }
            m_lockedEnemy = -1;
            m_camera.clearLockOn();
            m_camera.snap(m_game->playerPosition());
            m_fade = 1.0f;
            showMessage(d.depth() == 1 ? actName(1)
                                       : "Depth " + std::to_string(d.depth()) + "  -  " + actName(d.depth()));
            if (m_progress.bestDepth < d.depth()) {
                m_progress.bestDepth = d.depth();
                saveProgress();
            }
            MGE_LOG_INFO("HollowDescent", "Depth ", d.depth(), " (seed ", m_game->runSeed(), ")\n",
                         d.toString());
        }

        void spawnEnemy(hd::Actor& actor, EnemyKind kind) {
            actor.spawn(m_registry, m_kit.skeleton(kind));
            mge::Transform right;
            right.position = {0.0f, 0.033f, 0.0f};
            right.rotation = glm::angleAxis(kPi, glm::vec3(0.0f, 1.0f, 0.0f));
            mge::Transform left;
            left.position = {0.0f, 0.017f, 0.1f};
            switch (kind) {
            case EnemyKind::Minion: actor.attach(m_registry, m_kit.blade(), "handslot.r", right); break;
            case EnemyKind::Warrior:
                actor.attach(m_registry, m_kit.axe(), "handslot.r", right);
                actor.attach(m_registry, m_kit.smallShield(), "handslot.l", left);
                break;
            case EnemyKind::Rogue:
                actor.attach(m_registry, m_kit.blade(), "handslot.r", right);
                actor.attach(m_registry, m_kit.blade(), "handslot.l", right);
                break;
            case EnemyKind::Mage: actor.attach(m_registry, m_kit.staff(), "handslot.r", right); break;
            case EnemyKind::Boss:
                actor.attach(m_registry, m_kit.axe(), "handslot.r", right);
                actor.attach(m_registry, m_kit.largeShield(), "handslot.l", left);
                break;
            }
        }

        int attackClip(const hd::Actor& actor, EnemyKind kind) const {
            switch (kind) {
            case EnemyKind::Rogue: return actor.clip("Dualwield_Melee_Attack_Stab");
            case EnemyKind::Mage: return actor.clip("Spellcast_Shoot");
            case EnemyKind::Warrior: return actor.clip("1H_Melee_Attack_Slice_Horizontal");
            case EnemyKind::Boss: return actor.clip("1H_Melee_Attack_Jump_Chop");
            default: return actor.clip("1H_Melee_Attack_Chop");
            }
        }

        // --- Events ---

        void showMessage(const std::string& text, float seconds = 3.5f) {
            m_message = text;
            m_messageTimer = seconds;
        }

        void onEvent(const hd::Event& e) {
            const glm::vec3 chest = e.position + glm::vec3(0.0f, 1.2f, 0.0f);
            switch (e.kind) {
            case EventKind::Attack: play(m_sndSwing, 0.35f); break;
            case EventKind::Rolled:
                play(m_sndRoll, 0.3f);
                m_dust.burst(10, e.position + glm::vec3(0.0f, 0.2f, 0.0f));
                break;
            case EventKind::EnemyHit:
            case EventKind::EnemyStaggered:
                m_sparks.burst(e.kind == EventKind::EnemyStaggered ? 36 : 22, e.position);
                m_shake = std::max(m_shake, 0.25f);
                play(m_sndHit, 0.5f);
                break;
            case EventKind::Blocked:
                m_sparks.burst(14, chest + glm::vec3(0.0f, 0.2f, 0.0f));
                play(m_sndBlock, 0.5f);
                m_shake = std::max(m_shake, 0.2f);
                break;
            case EventKind::GuardBroken:
                showMessage("Guard broken", 1.5f);
                m_shake = 0.6f;
                play(m_sndPlayerHit, 0.5f);
                break;
            case EventKind::PlayerHit:
            case EventKind::BoltHit:
                m_sparks.burst(16, chest);
                m_shake = 0.6f;
                play(m_sndPlayerHit, 0.45f);
                break;
            case EventKind::EnemyKilled: play(m_sndSouls, 0.45f); break;
            case EventKind::EnemyCast: play(m_sndCast, 0.35f); break;
            case EventKind::BoltFizzled: m_sparks.burst(10, e.position); break;
            case EventKind::EchoRecovered:
                play(m_sndSouls, 0.8f);
                showMessage("Echo recovered: " + std::to_string(e.value) + " souls");
                m_progress.echo = {};
                saveProgress();
                break;
            case EventKind::Rested:
                play(m_sndRest, 0.5f);
                m_restFlash = 1.0f;
                m_screen = Screen::Bonfire;
                m_platform->setCursorLocked(false);
                if (m_demo) m_screen = Screen::Game;
                break;
            case EventKind::FlaskUsed: play(m_sndDrink, 0.5f); break;
            case EventKind::FlaskEmpty: showMessage("No flasks left", 1.5f); break;
            case EventKind::ChestOpened: {
                play(m_sndChest, 0.6f);
                const auto relic = hd::Relic(e.value);
                if (relic == hd::Relic::Count)
                    showMessage("A pile of souls");
                else
                    showMessage(std::string(hd::relicInfo(relic).name) + ": " +
                                std::string(hd::relicInfo(relic).description));
                break;
            }
            case EventKind::NeedBoss: showMessage("The Warden bars the way down", 2.0f); break;
            case EventKind::BossDefeated:
                showMessage(e.value >= hd::kFinalDepth ? "THE HOLLOW WARDEN FALLS" : "WARDEN SLAIN", 4.0f);
                m_restFlash = 1.0f;
                break;
            case EventKind::NotEnoughStamina: break;
            case EventKind::PlayerDied: {
                m_camera.clearLockOn();
                m_lockedEnemy = -1;
                m_progress.echo = m_game->deathEcho();
                m_progress.totalKills += m_game->kills();
                saveProgress();
                break;
            }
            case EventKind::Victory:
                ++m_progress.victories;
                m_progress.totalKills += m_game->kills();
                m_progress.echo = {};
                saveProgress();
                break;
            default: break;
            }
        }

        void play(mge::SampleId id, float gain) {
            if (m_audio) m_audio->play(id, gain);
        }

        void toggleLockOn() {
            if (m_lockedEnemy >= 0) {
                m_lockedEnemy = -1;
                m_camera.clearLockOn();
                return;
            }
            int target = m_game->lockOnCandidate();
            if (target < 0) {
                std::vector<glm::vec3> positions;
                std::vector<int> indices;
                for (std::size_t i = 0; i < m_game->enemies().size(); ++i)
                    if (m_game->enemies()[i].alive()) {
                        positions.push_back(m_game->enemies()[i].position);
                        indices.push_back(int(i));
                    }
                if (auto best =
                        mge::selectLockOnTarget(m_camera.position(), m_camera.forward(), positions, 16.0f))
                    target = indices[*best];
            }
            m_lockedEnemy = target;
            if (target >= 0) play(m_sndClick, 0.4f);
        }

        void updateLockOn() {
            if (m_lockedEnemy < 0) return;
            const hd::Enemy& enemy = m_game->enemies()[std::size_t(m_lockedEnemy)];
            if (!enemy.alive() || m_game->dead() ||
                glm::distance(enemy.position, m_game->playerPosition()) > 20.0f) {
                m_lockedEnemy = -1;
                m_camera.clearLockOn();
            } else {
                const float scale = m_game->rules.stats(enemy.kind).scale;
                m_camera.setLockOnTarget(enemy.position + glm::vec3(0.0f, 1.3f * scale, 0.0f));
            }
        }

        // HD_DEMO: fight the nearest skeleton, drink when hurt, open chests, take the way down
        hd::Input demoInput() {
            hd::Input input;
            ++m_demoTick;
            const glm::vec3 me = m_game->playerPosition();
            int nearest = -1;
            float best = 1e9f;
            for (std::size_t i = 0; i < m_game->enemies().size(); ++i) {
                const hd::Enemy& e = m_game->enemies()[i];
                const float d = glm::distance(e.position, me);
                if (e.alive() && d < best) {
                    best = d;
                    nearest = int(i);
                }
            }
            glm::vec3 goal = m_game->dungeon().exit();
            if (nearest >= 0 && best < 14.0f) goal = m_game->enemies()[std::size_t(nearest)].position;
            const mge::NavPath path = m_game->dungeon().navmesh().findPath(me, goal);
            glm::vec3 next = goal;
            for (std::size_t i = 1; i < path.points.size(); ++i)
                if (glm::length(glm::vec2(path.points[i].x - me.x, path.points[i].z - me.z)) > 0.5f) {
                    next = path.points[i];
                    break;
                }
            glm::vec3 to = next - me;
            to.y = 0.0f;
            const float distance = glm::length(glm::vec2(goal.x - me.x, goal.z - me.z));
            if (nearest >= 0 && best < 2.2f) {
                const glm::vec3 t = m_game->enemies()[std::size_t(nearest)].position - me;
                input.lockOn = true;
                input.lockYaw = std::atan2(t.x, t.z);
                input.light = m_demoTick % 45 == 0;
                input.heavy = m_demoTick % 160 == 0;
                input.roll = m_demoTick % 210 == 0;
                input.block = m_demoTick % 90 > 70;
            } else if (glm::length(to) > 0.2f) {
                input.move = glm::normalize(glm::vec2(to.x, to.z));
            }
            input.flask = m_game->health() < m_game->maxHealth() * 0.35f && m_demoTick % 60 == 0;
            input.interact = (m_game->interaction() == hd::Game::Interaction::Chest ||
                              (m_game->interaction() == hd::Game::Interaction::Descend && distance < 2.0f)) &&
                             m_demoTick % 30 == 0;
            return input;
        }

        // --- Animation ---

        void animate(float dt) {
            const hd::Rules& rules = m_game->rules;
            const hd::PlayerRules& pr = rules.player;
            const glm::vec3 position = m_game->playerPosition();
            const glm::vec2 velocity =
                glm::vec2(position.x - m_lastPlayer.x, position.z - m_lastPlayer.z) / std::max(dt, 1e-4f);
            m_lastPlayer = position;
            const float speed = dt > 0.0f ? glm::length(velocity) : 0.0f;
            const PlayerClips& c = m_playerClips;
            hd::Actor& p = m_player;
            auto normalized = [&](int clip, float t, float duration) {
                p.play(clip, std::clamp(t / duration, 0.0f, 1.0f) * p.duration(clip), false, 0.1f);
            };
            const float t = m_game->actionTime();
            switch (m_game->action()) {
            case PlayerAction::Move:
                if (speed > 0.6f) {
                    int clip = c.run;
                    const float yaw = m_game->playerYaw();
                    const glm::vec2 fwd(std::sin(yaw), std::cos(yaw)), right(-std::cos(yaw), std::sin(yaw));
                    const glm::vec2 dir = velocity / speed;
                    if (glm::dot(dir, fwd) < -0.5f)
                        clip = c.walkBack;
                    else if (glm::dot(dir, right) > 0.7f)
                        clip = c.strafeRight;
                    else if (glm::dot(dir, right) < -0.7f)
                        clip = c.strafeLeft;
                    m_runTime += dt * std::clamp(speed / pr.runSpeed, 0.5f, 1.3f);
                    p.play(clip, m_runTime, true, 0.15f);
                } else {
                    p.play(m_game->blocking() ? c.block : c.idle, m_clock, true, 0.2f);
                }
                break;
            case PlayerAction::Roll: normalized(c.roll, t, pr.rollTime); break;
            case PlayerAction::LightAttack: normalized(c.light, t, pr.lightTime); break;
            case PlayerAction::HeavyAttack: normalized(c.heavy, t, pr.heavyTime); break;
            case PlayerAction::Hit: normalized(c.hit, t, pr.hitStunTime); break;
            case PlayerAction::GuardBreak: normalized(c.blockHit, t, pr.guardBreakTime * 0.6f); break;
            case PlayerAction::Flask: normalized(c.drink, t, pr.flaskTime); break;
            case PlayerAction::Dead: p.play(c.death, m_deathTimer, false, 0.1f); break;
            }
            p.update(m_registry, dt, position, m_game->playerYaw());

            for (std::size_t i = 0; i < m_enemyViews.size() && i < m_game->enemies().size(); ++i) {
                const hd::Enemy& e = m_game->enemies()[i];
                const hd::EnemyStats& stats = rules.stats(e.kind);
                EnemyView& v = m_enemyViews[i];
                hd::Actor& a = v.actor;
                const int attack = attackClip(a, e.kind);
                const float d = a.duration(attack);
                const float h = 0.45f; // Where the blow lands in the attack clips
                auto segment = [&](float duration, float from, float to) {
                    const float k = std::clamp(e.timer / std::max(duration, 1e-4f), 0.0f, 1.0f);
                    a.play(attack, (from + (to - from) * k) * d, false, 0.12f);
                };
                switch (e.state) {
                case EnemyState::Idle: a.play(m_enemyClips.idle, m_clock + v.idleOffset, true, 0.3f); break;
                case EnemyState::Notice: a.play(m_enemyClips.combatIdle, m_clock, true, 0.15f); break;
                case EnemyState::Wander:
                case EnemyState::Return:
                    v.runTime += dt;
                    a.play(m_enemyClips.walk, v.runTime, true, 0.25f);
                    break;
                case EnemyState::Chase:
                    v.runTime += dt * std::clamp(stats.speed / 3.5f, 0.7f, 1.2f);
                    a.play(m_enemyClips.run, v.runTime, true, 0.2f);
                    break;
                case EnemyState::Retreat:
                    v.runTime += dt;
                    a.play(m_enemyClips.back, v.runTime, true, 0.2f);
                    break;
                case EnemyState::Windup:
                    segment(stats.windup * (e.combo > 0 ? 0.6f : 1.0f), e.combo > 0 ? 0.2f : 0.0f, h);
                    break;
                case EnemyState::Strike: segment(stats.active, h, h + 0.15f); break;
                case EnemyState::Recover: segment(stats.recover, h + 0.15f, 1.0f); break;
                case EnemyState::Stagger:
                    a.play(m_enemyClips.hit,
                           std::clamp(e.timer / stats.stagger, 0.0f, 1.0f) * a.duration(m_enemyClips.hit),
                           false, 0.08f);
                    break;
                case EnemyState::Dead: a.play(m_enemyClips.death, e.timer, false, 0.1f); break;
                }
                a.update(m_registry, dt, e.position, e.yaw, stats.scale);
            }
            // Opened chests: the lid swings up, coins inside
            for (std::size_t i = 0; i < m_chestLids.size() && i < m_game->chests().size(); ++i) {
                if (!m_game->chests()[i].opened || !m_registry.valid(m_chestLids[i])) continue;
                mge::Transform& lid = m_registry.get<mge::Transform>(m_chestLids[i]);
                const glm::quat open = glm::angleAxis(-1.3f, glm::vec3(1.0f, 0.0f, 0.0f));
                lid.rotation = glm::slerp(lid.rotation, open, std::min(1.0f, dt * 6.0f));
                if (m_chestCoins[i].isNull()) {
                    const hd::Chest& chest = m_game->chests()[i];
                    m_chestCoins[i] =
                        place(m_kit.coins(), chest.position + glm::vec3(0.0f, 0.35f, 0.0f), chest.yaw, 0.5f);
                }
            }
            mge::TransformSystem::update(m_registry);
        }

        // --- Rendering ---

        mge::Lighting lighting() const {
            const int act = hd::actOf(m_game->depth());
            mge::Lighting l;
            l.sunDirection = glm::normalize(glm::vec3(-0.35f, -1.0f, -0.45f));
            static const glm::vec3 sun[3] = {
                {0.32f, 0.36f, 0.5f}, {0.25f, 0.4f, 0.38f}, {0.45f, 0.25f, 0.22f}};
            static const glm::vec3 fog[3] = {
                {0.02f, 0.02f, 0.035f}, {0.015f, 0.03f, 0.03f}, {0.035f, 0.012f, 0.012f}};
            l.sunColor = sun[act];
            l.skyAmbient = glm::vec3(0.2f, 0.21f, 0.28f);
            l.groundAmbient = glm::vec3(0.1f, 0.08f, 0.07f);
            l.fog = true;
            l.fogColor = fog[act];
            l.fogStart = 10.0f;
            l.fogEnd = 38.0f;
            return l;
        }

        void renderTo(mge::CommandBuffer& cmd, SDL_GPUTexture* target, std::uint32_t width,
                      std::uint32_t height) {
            if (!m_game) {
                // Title screen without a run yet: just the menu
                drawUi(cmd, target, width, height, glm::mat4(1.0f), true);
                return;
            }
            SDL_GPUTexture* scene = target;
            std::uint32_t sceneW = width, sceneH = height;
            if (m_post) {
                scene = m_post->beginScene(width, height);
                if (!scene) return;
                sceneW = m_post->sceneWidth();
                sceneH = m_post->sceneHeight();
            }
            const float aspect = float(sceneW) / float(sceneH > 0 ? sceneH : 1);
            mge::Transform camTransform;
            m_camera.apply(camTransform);
            if (m_shake > 0.0f) {
                const float s = m_shake * m_shake * 0.08f;
                camTransform.position +=
                    glm::vec3(std::sin(m_clock * 71.0f), std::sin(m_clock * 53.0f), 0.0f) * s;
            }
            const float fovY = glm::radians(55.0f);
            const glm::mat4 view = glm::inverse(camTransform.localMatrix());
            const glm::mat4 proj = glm::perspectiveRH_ZO(fovY, aspect, 0.1f, 90.0f);
            const glm::mat4 viewProj = proj * view;
            const glm::vec3 eye = camTransform.position;
            const glm::vec3 forward = -glm::vec3(glm::inverse(view)[2]);

            const mge::Lighting light = lighting();
            m_renderer->setLighting(light);
            const bool skinned = mge::prepareSkinnedModels(m_registry, *m_palette);
            m_queue.clear();
            mge::enqueueModelEntities(m_registry, m_queue);
            m_queue.sort(eye, forward);
            m_instances->clear();
            const std::vector<mge::InstanceBatch> batches =
                mge::batchQueue(m_queue, m_instances->instances());
            m_instances->upload();

            const glm::vec3 bonfire = m_game->dungeon().bonfire();
            if (m_shadows && m_shadowsOn) {
                const mge::ShadowCascades cascades = mge::computeShadowCascades(
                    view, fovY, aspect, 0.1f, light.sunDirection, m_shadows->settings());
                m_shadows->render(cmd, cascades, [&](mge::ShadowPass& pass) {
                    pass.submit(m_queue);
                    pass.draw(m_bonfireMesh, glm::translate(glm::mat4(1.0f), bonfire));
                    if (skinned) mge::drawSkinnedModels(m_registry, pass, *m_palette);
                });
                m_renderer->setShadows(m_shadows.get());
            } else {
                m_renderer->setShadows(nullptr);
            }

            // Lights: bonfire, the nearest torches, the echo, bolts, and a faint lantern on the player
            const glm::vec3 me = m_game->playerPosition();
            const float flicker =
                0.85f + 0.1f * std::sin(m_clock * 13.0f) + 0.05f * std::sin(m_clock * 31.0f);
            std::vector<mge::LocalLight> lights;
            lights.push_back(mge::LocalLight::point(bonfire + glm::vec3(0.0f, 0.9f, 0.0f),
                                                    {1.0f, 0.55f, 0.2f},
                                                    (1.8f + m_restFlash * 2.5f) * flicker, 10.0f));
            std::vector<const Torch*> near;
            for (const Torch& t : m_torches) near.push_back(&t);
            std::sort(near.begin(), near.end(), [&](const Torch* a, const Torch* b) {
                return glm::length(a->flame - me) < glm::length(b->flame - me);
            });
            for (std::size_t i = 0; i < near.size() && i < 10; ++i) {
                const float f = 0.85f + 0.15f * std::sin(m_clock * (9.0f + float(i)) + float(i) * 1.7f);
                lights.push_back(mge::LocalLight::point(near[i]->flame, {1.0f, 0.6f, 0.25f}, 0.9f * f, 7.5f));
            }
            lights.push_back(
                mge::LocalLight::point(me + glm::vec3(0.0f, 2.6f, 0.0f), {0.9f, 0.8f, 0.65f}, 0.45f, 7.0f));
            if (m_game->echoDrop().active)
                lights.push_back(
                    mge::LocalLight::point(m_game->echoDrop().position + glm::vec3(0.0f, 0.6f, 0.0f),
                                           {0.4f, 0.8f, 1.0f}, 1.6f, 4.0f));
            for (const hd::Bolt& b : m_game->bolts())
                lights.push_back(mge::LocalLight::point(b.position, {0.6f, 0.4f, 1.0f}, 1.5f, 4.0f));
            m_renderer->setLocalLights(lights);
            m_restFlash = std::max(0.0f, m_restFlash - 0.02f);

            if (m_renderer->begin(cmd, scene, sceneW, sceneH, glm::vec4(light.fogColor, 1.0f))) {
                m_renderer->setCamera(viewProj, eye);
                m_renderer->submit(batches, *m_instances);
                m_renderer->draw(m_bonfireMesh, glm::translate(glm::mat4(1.0f), bonfire));
                if (m_game->echoDrop().active) {
                    const float bob = 0.5f + 0.12f * std::sin(m_clock * 2.0f);
                    m_renderer->draw(m_echoMesh, glm::translate(glm::mat4(1.0f), m_game->echoDrop().position +
                                                                                     glm::vec3(0, bob, 0)));
                }
                for (const hd::Bolt& b : m_game->bolts())
                    m_renderer->draw(m_boltMesh, glm::translate(glm::mat4(1.0f), b.position));
                if (skinned) mge::drawSkinnedModels(m_registry, *m_renderer, *m_palette);
                const glm::mat4 inv = glm::inverse(view);
                const glm::vec3 right(inv[0]), up(inv[1]);
                m_particles->add(m_fire, eye, right, up);
                for (const Torch& t : m_torches)
                    if (glm::length(t.flame - me) < 26.0f) m_particles->add(t.fire, eye, right, up);
                m_particles->add(m_echoWisps, eye, right, up);
                m_particles->add(m_boltTrail, eye, right, up);
                m_particles->add(m_dust, eye, right, up);
                m_particles->add(m_sparks, eye, right, up);
                m_particles->flush(*m_renderer);
                m_renderer->end();
            }
            if (m_post) m_post->apply(cmd, target, m_clock);
            drawUi(cmd, target, width, height, viewProj, false);
        }

        // --- UI ---

        void drawUi(mge::CommandBuffer& cmd, SDL_GPUTexture* target, std::uint32_t width,
                    std::uint32_t height, const glm::mat4& viewProj, bool titleOnly) {
            const glm::vec2 screen{float(width), float(height)};
            const bool menu = m_screen != Screen::Game;
            m_ui.begin(screen, menu ? mge::ui::uiInputFrom(m_platform->input()) : mge::ui::UiInput{});
            if (!titleOnly && m_game) hud(viewProj, screen);
            switch (m_screen) {
            case Screen::Title: titleMenu(); break;
            case Screen::Pause: pauseMenu(); break;
            case Screen::Settings: settingsMenu(); break;
            case Screen::Bonfire: bonfireMenu(); break;
            case Screen::Dead: deathMenu(); break;
            case Screen::Victory: victoryMenu(); break;
            case Screen::Game: break;
            }
            m_ui.end();
            m_ui2d->begin(width, height, 1);
            if (titleOnly) m_ui2d->rect({0, 0}, screen, {0.02f, 0.02f, 0.03f, 1.0f});
            if (m_fade > 0.0f) m_ui2d->rect({0, 0}, screen, {0, 0, 0, std::min(1.0f, m_fade)});
            if (m_game && m_game->dead())
                bigText(screen, "YOU DIED", {0.75f, 0.1f, 0.08f}, m_deathTimer / 1.5f);
            if (m_game && m_game->outcome() == hd::RunOutcome::Victory)
                bigText(screen, "LIGHT RETURNS", {0.95f, 0.8f, 0.4f}, m_victoryTimer / 1.5f);
            if (titleOnly || m_screen == Screen::Title) {
                const std::string title = "HOLLOW DESCENT";
                const float scale = 7.0f;
                m_ui2d->text({screen.x * 0.5f - float(title.size()) * 4.0f * scale, screen.y * 0.18f}, title,
                             {0.85f, 0.75f, 0.55f, 1.0f}, scale);
            }
            mge::drawUi(*m_ui2d, m_ui.drawList());
            m_ui2d->flush(cmd, target);
        }

        void bigText(const glm::vec2& screen, const std::string& text, const glm::vec3& color, float alpha) {
            const float a = std::clamp(alpha, 0.0f, 1.0f);
            m_ui2d->rect({0, screen.y * 0.4f}, {screen.x, screen.y * 0.2f}, {0, 0, 0, 0.7f * a});
            const float scale = 6.0f;
            m_ui2d->text(
                {screen.x * 0.5f - float(text.size()) * 4.0f * scale, screen.y * 0.5f - 4.0f * scale}, text,
                glm::vec4(color, a), scale);
        }

        void hud(const glm::mat4& viewProj, const glm::vec2& screen) {
            const hd::Game& g = *m_game;
            // Enemy bars over their heads (hurt or locked) and the lock-on marker
            for (std::size_t i = 0; i < g.enemies().size(); ++i) {
                const hd::Enemy& e = g.enemies()[i];
                if (!e.alive() || e.kind == EnemyKind::Boss) continue;
                const float scale = g.rules.stats(e.kind).scale;
                const bool locked = int(i) == m_lockedEnemy;
                if (e.health < e.maxHealth || locked)
                    if (auto p = mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 2.6f * scale, 0),
                                                        screen))
                        m_ui.healthBar(*p, e.health / e.maxHealth, {64, 6});
                if (locked)
                    if (auto p = mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 1.3f * scale, 0),
                                                        screen))
                        m_ui.healthBar(*p, 1.0f, {8, 8}, {1.0f, 1.0f, 1.0f, 0.9f});
            }
            if (m_lockedEnemy >= 0 && g.enemies()[std::size_t(m_lockedEnemy)].kind == EnemyKind::Boss)
                if (auto p = mge::ui::worldToScreen(
                        viewProj, g.enemies()[std::size_t(m_lockedEnemy)].position + glm::vec3(0, 2.2f, 0),
                        screen))
                    m_ui.healthBar(*p, 1.0f, {10, 10}, {1.0f, 1.0f, 1.0f, 0.9f});

            m_ui.beginPanel("bars", mge::ui::Rect{{16, 16}, {320, 0}});
            m_ui.progressBar(g.health() / g.maxHealth(), "HP " + std::to_string(int(std::ceil(g.health()))),
                             {0.75f, 0.15f, 0.12f, 1.0f});
            m_ui.progressBar(g.stamina() / g.maxStamina(), "STAMINA", {0.25f, 0.7f, 0.3f, 1.0f});
            m_ui.label("Flasks " + std::to_string(g.flasks()) + "/" + std::to_string(g.maxFlasks()) +
                       "   Depth " + std::to_string(g.depth()));
            for (const hd::Relic r : g.relics())
                m_ui.label(std::string("* ") + std::string(hd::relicInfo(r).name));
            m_ui.endPanel();

            m_ui.beginPanel("souls", mge::ui::Anchor::BottomRight, {200, 0});
            mge::ui::TextOptions right;
            right.align = mge::ui::Align::Right;
            m_ui.label("Souls " + std::to_string(g.souls()), right);
            m_ui.endPanel();

            // Boss bar
            if (g.bossIndex() >= 0) {
                const hd::Enemy& boss = g.enemies()[std::size_t(g.bossIndex())];
                if (boss.alive() && boss.aggressive()) {
                    m_ui.beginPanel("boss", mge::ui::Anchor::Bottom, {640, 0}, mge::ui::Axis::Column,
                                    {0, -48});
                    m_ui.label(std::string(g.rules.stats(EnemyKind::Boss).name));
                    m_ui.progressBar(boss.health / boss.maxHealth, {}, {0.7f, 0.12f, 0.1f, 1.0f});
                    m_ui.endPanel();
                }
            }

            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            if (m_screen == Screen::Game && !g.dead()) {
                std::string prompt;
                switch (g.interaction()) {
                case hd::Game::Interaction::Chest: prompt = "E / A: open the chest"; break;
                case hd::Game::Interaction::Bonfire:
                    prompt = g.restedHere() ? "E / A: the bonfire (level up)" : "E / A: rest at the bonfire";
                    break;
                case hd::Game::Interaction::Descend:
                    prompt = g.bossAlive() ? "The way down is sealed" : "E / A: descend deeper";
                    break;
                case hd::Game::Interaction::None: break;
                }
                if (!prompt.empty()) {
                    m_ui.beginPanel("prompt", mge::ui::Anchor::Bottom, {340, 0}, mge::ui::Axis::Column,
                                    {0, -130});
                    m_ui.label(prompt, center);
                    m_ui.endPanel();
                }
            }
            if (m_messageTimer > 0.0f) {
                m_ui.beginPanel("message", mge::ui::Anchor::Top, {520, 0}, mge::ui::Axis::Column, {0, 60});
                m_ui.label(m_message, center);
                m_ui.endPanel();
            }
        }

        void titleMenu() {
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.beginPanel("title", mge::ui::Anchor::Center, {380, 0}, mge::ui::Axis::Column, {0, 60});
            m_ui.label("A soulslike roguelike", center);
            if (m_progress.runs > 0)
                m_ui.label("Runs " + std::to_string(m_progress.runs) + "   Deepest " +
                               std::to_string(m_progress.bestDepth) + "   Victories " +
                               std::to_string(m_progress.victories),
                           center);
            if (m_progress.echo.active())
                m_ui.label("Your echo waits at depth " + std::to_string(m_progress.echo.depth) + " (" +
                               std::to_string(m_progress.echo.souls) + " souls)",
                           center);
            if (m_ui.button("Descend")) newRun();
            if (m_ui.button("Settings")) {
                m_settingsFromTitle = true;
                m_screen = Screen::Settings;
            }
            if (m_ui.button("Quit")) requestStop();
            m_ui.endPanel();
        }

        void pauseMenu() {
            m_ui.beginPanel("pause", mge::ui::Anchor::Center, {300, 0});
            mge::ui::TextOptions title;
            title.align = mge::ui::Align::Center;
            m_ui.label("PAUSED", title);
            if (m_ui.button("Resume")) resume();
            if (m_ui.button("Settings")) {
                m_settingsFromTitle = false;
                m_screen = Screen::Settings;
            }
            if (m_ui.button("Abandon run")) {
                // Counts as a death: the souls stay behind as an echo
                m_progress.echo = {m_game->depth(), m_game->souls()};
                m_progress.totalKills += m_game->kills();
                saveProgress();
                m_game.reset();
                clearFloor();
                m_player.destroy(m_registry);
                m_screen = Screen::Title;
            }
            if (m_ui.button("Quit")) requestStop();
            m_ui.endPanel();
        }

        void settingsMenu() {
            m_ui.beginPanel("settings", mge::ui::Anchor::Center, {420, 0});
            mge::ui::TextOptions title;
            title.align = mge::ui::Align::Center;
            m_ui.label("SETTINGS", title);
            m_ui.slider("Look sensitivity", m_sensitivity, 0.03f, 0.5f, 0.01f);
            m_ui.toggle("Invert Y", m_invertY);
            m_ui.toggle("Shadows", m_shadowsOn);
            if (m_ui.slider("Volume", m_volume, 0.0f, 1.0f, 0.05f) && m_audio)
                m_audio->setMasterVolume(m_volume);
            if (m_ui.button("Back") || m_ui.backPressed())
                m_screen = m_settingsFromTitle ? Screen::Title : Screen::Pause;
            m_ui.endPanel();
        }

        void bonfireMenu() {
            hd::Game& g = *m_game;
            m_ui.beginPanel("bonfire", mge::ui::Anchor::Center, {440, 0});
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.label("BONFIRE", center);
            m_ui.label("Souls " + std::to_string(g.souls()) + "   Next level " +
                           std::to_string(g.nextLevelCost()),
                       center);
            const struct {
                hd::Stat stat;
                const char* name;
                const char* effect;
            } stats[] = {{hd::Stat::Vigor, "Vigor", "+12 HP"},
                         {hd::Stat::Endurance, "Endurance", "+8 stamina"},
                         {hd::Stat::Strength, "Strength", "+8% damage"}};
            for (const auto& s : stats) {
                const std::string label =
                    std::string(s.name) + " " + std::to_string(g.level(s.stat)) + "  (" + s.effect + ")";
                if (m_ui.button(label)) {
                    if (g.levelUp(s.stat))
                        play(m_sndRest, 0.4f);
                    else
                        play(m_sndClick, 0.3f);
                }
            }
            if (m_ui.button("Leave") || m_ui.backPressed()) resume();
            m_ui.endPanel();
            for (const hd::Event& e : g.events()) onEvent(e);
            g.events().clear();
        }

        void deathMenu() {
            m_ui.beginPanel("dead", mge::ui::Anchor::Center, {420, 0}, mge::ui::Axis::Column, {0, 140});
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.label("Fell at depth " + std::to_string(m_game->depth()) + "  -  " +
                           std::to_string(m_game->kills()) + " kills",
                       center);
            if (m_progress.echo.active())
                m_ui.label("Your echo (" + std::to_string(m_progress.echo.souls) + " souls) waits at depth " +
                               std::to_string(m_progress.echo.depth),
                           center);
            if (m_ui.button("Descend again")) newRun();
            if (m_ui.button("Title")) m_screen = Screen::Title;
            m_ui.endPanel();
        }

        void victoryMenu() {
            m_ui.beginPanel("victory", mge::ui::Anchor::Center, {420, 0}, mge::ui::Axis::Column, {0, 140});
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.label("The Hollow Throne is empty. " + std::to_string(m_game->kills()) + " kills", center);
            if (m_ui.button("A new descent")) newRun();
            if (m_ui.button("Title")) m_screen = Screen::Title;
            m_ui.endPanel();
        }

        void resume() {
            m_screen = Screen::Game;
            m_platform->setCursorLocked(!m_headless);
        }

        // A ring of stones and ashes under the KayKit sword
        static mge::MeshData bonfireMesh() {
            mge::MeshData mesh;
            for (int i = 0; i < 9; ++i) {
                const float a = float(i) * 0.6981f;
                mge::MeshData stone = mge::primitives::box({0.3f, 0.2f, 0.3f}, {0.33f, 0.31f, 0.3f, 1.0f});
                for (glm::vec3& p : stone.positions)
                    p += glm::vec3(std::sin(a) * 0.6f, 0.1f, std::cos(a) * 0.6f);
                mge::appendMesh(mesh, stone);
            }
            for (int i = 0; i < 3; ++i) {
                mge::MeshData log = mge::primitives::box({0.8f, 0.12f, 0.12f}, {0.28f, 0.17f, 0.1f, 1.0f});
                const glm::mat4 r = glm::rotate(glm::mat4(1.0f), float(i) * 1.047f, glm::vec3(0, 1, 0));
                for (glm::vec3& p : log.positions)
                    p = glm::vec3(r * glm::vec4(p + glm::vec3(0, 0.08f, 0), 1.0f));
                for (glm::vec3& n : log.normals) n = glm::mat3(r) * n;
                mge::appendMesh(mesh, log);
            }
            mge::MeshData ash = mge::primitives::box({0.9f, 0.04f, 0.9f}, {0.12f, 0.11f, 0.1f, 1.0f});
            mge::appendMesh(mesh, ash);
            return mesh;
        }

        void capture(std::uint32_t width, std::uint32_t height) {
            mge::GpuDevice& device = m_gpu->device();
            const SDL_GPUTextureFormat format = m_gpu->swapchainFormat();
            mge::GpuTexture target = device.createRenderTarget(width, height, format);
            mge::CommandBuffer cmd = device.acquireCommandBuffer();
            renderTo(cmd, target.get(), width, height);
            cmd.submitAndWait();
            std::vector<std::uint8_t> pixels = device.downloadTexture(target, width, height);
            mge::Image image(width, height);
            const bool bgra = format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM ||
                              format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB;
            for (std::uint32_t y = 0; y < height; ++y)
                for (std::uint32_t x = 0; x < width; ++x) {
                    const std::uint8_t* p = &pixels[(std::size_t(y) * width + x) * 4];
                    image.set(int(x), int(y),
                              {p[bgra ? 2 : 0] / 255.0f, p[1] / 255.0f, p[bgra ? 0 : 2] / 255.0f, 1.0f});
                }
            mge::writePng(image, m_capturePath);
            MGE_LOG_INFO("HollowDescent", "Captured ", m_capturePath);
            requestStop();
        }

        mge::PlatformModule* m_platform = nullptr;
        mge::GpuModule* m_gpu = nullptr;
        mge::AudioModule* m_audio = nullptr;
        hd::Progress m_progress;
        std::filesystem::path m_saveFile;
        std::unique_ptr<hd::Game> m_game;
        hd::Input m_pending;
        hd::Kit m_kit;
        mge::Registry m_registry;
        hd::Actor m_player;
        PlayerClips m_playerClips{};
        EnemyClips m_enemyClips{};
        std::vector<EnemyView> m_enemyViews;
        std::vector<mge::Entity> m_floorEntities;
        std::vector<mge::Entity> m_chestLids, m_chestCoins;
        std::vector<Torch> m_torches;
        mge::ModelInstance m_lastInstance;
        mge::ThirdPersonCamera m_camera;
        int m_lockedEnemy = -1;
        std::unique_ptr<mge::PostProcess> m_post;
        std::unique_ptr<mge::MeshRenderer> m_renderer;
        std::unique_ptr<mge::Renderer2D> m_ui2d;
        std::unique_ptr<mge::ParticleRenderer> m_particles;
        std::unique_ptr<mge::JointPalette> m_palette;
        std::unique_ptr<mge::InstanceBuffer> m_instances;
        std::unique_ptr<mge::ShadowMap> m_shadows;
        mge::RenderQueue m_queue;
        mge::GpuMesh m_bonfireMesh, m_boltMesh, m_echoMesh;
        mge::ParticleEmitter m_fire, m_sparks, m_echoWisps, m_boltTrail, m_dust;
        mge::ui::Context m_ui;
        Screen m_screen = Screen::Title;
        mge::SampleId m_sndSwing{}, m_sndHit{}, m_sndPlayerHit{}, m_sndBlock{}, m_sndRest{}, m_sndSouls{},
            m_sndRoll{}, m_sndClick{}, m_sndCast{}, m_sndChest{}, m_sndDrink{};
        std::string m_message;
        float m_messageTimer = 0.0f;
        glm::vec3 m_lastPlayer{0.0f};
        float m_runTime = 0.0f;
        float m_clock = 0.0f;
        float m_deathTimer = 0.0f;
        float m_victoryTimer = 0.0f;
        float m_shake = 0.0f;
        float m_fade = 0.0f;
        float m_restFlash = 0.0f;
        float m_sensitivity = 0.15f;
        float m_volume = 1.0f;
        bool m_invertY = false;
        bool m_triggerHeld = false;
        bool m_shadowsOn = true;
        bool m_settingsFromTitle = false;
        bool m_demo = false;
        bool m_headless = false;
        int m_startDepth = 1;
        int m_demoTick = 0;
        std::string m_capturePath;
        int m_captureFrame = 90;
    };

} // namespace

mge::Application* mge::createApplication() {
    return new HollowDescentApp();
}
