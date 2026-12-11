// Hollow Descent: the playable view. The rules live in hd::Game (headless, tested); this file draws them with
// KayKit models – the dungeon pieces, the four classes and the skeletons with their animations – a
// third-person camera with lock-on, torches, a bonfire and the trapdoor's beacon, post-processing,
// synthesized sounds, the HUD with an Isaac-style minimap, and the menus (class select, relic choice,
// bonfire).
//
// Keyboard + mouse: WASD move, mouse look, LMB light (combo), RMB heavy, Shift block / parry, Space roll,
// R flask, E interact, F swap weapon, Q / MMB lock-on, M map, Esc pause.
// Gamepad: left stick move, right stick look, RB light, RT heavy, LB block, B roll, X flask, A interact,
// Y swap, R3 lock-on, Back map, Start pause.
// Debug: HD_DEMO=1 plays by itself; HD_CAPTURE=file.png saves frame HD_CAPTURE_FRAME (default 90) and quits;
// HD_DEPTH=n starts on floor n; HD_CLASS=0..3 picks the class; HD_SEED=n the run; HD_WEAPON=0..10 the weapon.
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

    using hd::Ability;
    using hd::EnemyKind;
    using hd::EnemyState;
    using hd::EventKind;
    using hd::PlayerAction;

    constexpr float kPi = 3.14159265f;

    enum class Screen : std::uint8_t {
        Title,
        ClassSelect,
        Game,
        Pause,
        Settings,
        Bonfire,
        Relic,
        Forge,
        Dead,
        Victory
    };

    struct EnemyView {
        hd::Actor actor;
        float runTime = 0.0f;
        float idleOffset = 0.0f;
        int glintedAttack = -1;
        bool aura = false;
        mge::ParticleEmitter auraEmitter;
    };

    struct Torch {
        glm::vec3 flame{0.0f};
        mge::ParticleEmitter fire;
    };

    struct WeaponView {
        hd::WeaponId shown = hd::WeaponId::Count;
        std::vector<mge::Entity> entities;
        mge::Entity holder{};
    };

    // Clips of the hero rig that depend on the weapon in hand
    struct GripClips {
        int idle = -1, block = -1, heavy = -1, riposte = -1;
        int combo[3] = {-1, -1, -1};
    };
    struct HeroClips {
        int run, walkBack, strafeLeft, strafeRight, roll, hit, blockHit, drink, death;
    };

    std::string actName(int depth) {
        static const char* names[] = {"The Ossuary", "The Sunken Halls", "The Hollow Throne"};
        return names[std::clamp(hd::actOf(depth), 0, 2)];
    }
    const char* romanAct(int act) {
        static const char* roman[] = {"I", "II", "III"};
        return roman[std::clamp(act, 0, 2)];
    }
    const char* rarityName(hd::Rarity r) {
        switch (r) {
        case hd::Rarity::Common: return "common";
        case hd::Rarity::Rare: return "rare";
        case hd::Rarity::Cursed: return "CURSED";
        }
        return "";
    }
    const std::vector<std::string_view>& heroWeaponNodes() {
        // Every weapon baked into the Adventurers models: the game attaches its own
        static const std::vector<std::string_view> nodes{"1H_Sword_Offhand",
                                                         "Badge_Shield",
                                                         "Rectangle_Shield",
                                                         "Round_Shield",
                                                         "Spike_Shield",
                                                         "1H_Sword",
                                                         "2H_Sword",
                                                         "1H_Axe_Offhand",
                                                         "Barbarian_Round_Shield",
                                                         "1H_Axe",
                                                         "2H_Axe",
                                                         "Mug",
                                                         "Knife_Offhand",
                                                         "1H_Crossbow",
                                                         "2H_Crossbow",
                                                         "Knife",
                                                         "Throwable",
                                                         "Spellbook",
                                                         "Spellbook_open",
                                                         "1H_Wand",
                                                         "2H_Staff"};
        return nodes;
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
                m_startDepth = std::clamp(std::atoi(depth), 1, hd::kFinalDepth);
            if (const char* cls = std::getenv("HD_CLASS"))
                m_class = hd::PlayerClass(std::clamp(std::atoi(cls), 0, hd::kClassCount - 1));
            m_headless = m_demo || !m_capturePath.empty() || std::getenv("MGE_MAX_FRAMES") != nullptr;

            m_saveFile = mge::userDataPath("hollow-descent", "hollow-descent") / "progress.sav";
            if (!m_headless) hd::Progress::load(m_saveFile, m_progress);

            mge::GpuDevice& device = m_gpu->device();
            const SDL_GPUTextureFormat format = m_gpu->swapchainFormat();
            m_post = std::make_unique<mge::PostProcess>(device, format);
            if (!m_post->valid()) m_post.reset();
            const SDL_GPUTextureFormat sceneFormat = m_post ? mge::PostProcess::kSceneFormat : format;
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
            m_playerBoltMesh =
                device.uploadMesh(mge::primitives::uvSphere(0.2f, 12, 8, {1.0f, 0.6f, 0.2f, 1.0f}));
            m_soulMesh = device.uploadMesh(mge::primitives::uvSphere(0.18f, 12, 8, {0.5f, 0.9f, 1.0f, 1.0f}));
            m_healMesh =
                device.uploadMesh(mge::primitives::uvSphere(0.2f, 12, 8, {1.0f, 0.25f, 0.25f, 1.0f}));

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
            makeEmitters();
            makeSounds();

            if (m_headless) {
                newRun(m_class, std::max(0, hd::actOf(m_startDepth)));
                if (m_startDepth > 1 && m_game->depth() != m_startDepth) {
                    m_game->startFloor(m_startDepth);
                    buildFloor();
                }
            } else {
                m_screen = Screen::Title;
                m_platform->setCursorLocked(false);
            }
            return true;
        }

        void onFixedUpdate(float) override {
            if (!m_game) return;
            if (m_screen == Screen::Game && m_game->choosingRelic()) openRelicChoice();
            if (m_screen != Screen::Game) return;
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
                    if (m_demo) newRun(m_class, 0);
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
                else if (m_screen == Screen::Pause || m_screen == Screen::Bonfire ||
                         m_screen == Screen::Forge)
                    m_screen = Screen::Game;
                else if (m_screen == Screen::Settings)
                    m_screen = m_settingsFromTitle ? Screen::Title : Screen::Pause;
                else if (m_screen == Screen::ClassSelect)
                    m_screen = Screen::Title;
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
                m_pending.swap |= m_platform->wasActionPressed("Swap");
                if (m_platform->wasActionPressed("LockOn")) toggleLockOn();
                if (m_platform->wasActionPressed("Map")) m_bigMap = !m_bigMap;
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
            const bool paused =
                m_screen != Screen::Game && m_screen != Screen::Dead && m_screen != Screen::Victory;
            m_camera.update(paused ? 0.0f : dt, m_game->playerPosition(), look);

            const float simDt = paused ? 0.0f : dt;
            m_shake = std::max(0.0f, m_shake - dt * 3.0f);
            m_fade = std::max(0.0f, m_fade - dt * 1.2f);
            m_messageTimer = std::max(0.0f, m_messageTimer - dt);
            m_bannerTimer = std::max(0.0f, m_bannerTimer - dt);
            m_fire.update(simDt, m_game->dungeon().bonfire() + glm::vec3(0.0f, 0.2f, 0.0f));
            m_sparks.update(simDt);
            m_glint.update(simDt);
            m_dust.update(simDt);
            m_ring.update(simDt);
            for (const hd::Bolt& b : m_game->bolts()) m_boltTrail.burst(2, b.position);
            m_boltTrail.update(simDt);
            m_emberTick += simDt;
            if (m_emberTick > 0.05f) {
                m_emberTick = 0.0f;
                for (const hd::Hazard& h : m_game->hazards())
                    m_embers.burst(1, h.position + glm::vec3(0.0f, 0.1f, 0.0f));
            }
            m_embers.update(simDt);
            const bool beacon = !m_game->bossAlive();
            if (beacon != m_beacon.emitting()) {
                if (beacon)
                    m_beacon.play();
                else
                    m_beacon.stop();
            }
            m_beacon.update(simDt, m_game->dungeon().trapdoor() + glm::vec3(0.0f, 0.1f, 0.0f));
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
            for (hd::Attachment& a : m_playerGear) hd::Actor::detach(m_registry, a);
            m_player.destroy(m_registry);
            m_kit.clear();
            m_bonfireMesh = {};
            m_boltMesh = {};
            m_playerBoltMesh = {};
            m_soulMesh = {};
            m_healMesh = {};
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
            actions.bind("Swap", mge::Key::F);
            actions.bind("Swap", mge::GamepadButton::North);
            actions.bind("LockOn", mge::Key::Q);
            actions.bind("LockOn", mge::MouseButton::Middle);
            actions.bind("LockOn", mge::GamepadButton::RightStick);
            actions.bind("Map", mge::Key::M);
            actions.bind("Map", mge::Key::Tab);
            actions.bind("Map", mge::GamepadButton::Back);
            actions.bind("Pause", mge::Key::Escape);
            actions.bind("Pause", mge::GamepadButton::Start);
        }

        void makeEmitters() {
            m_fire = mge::ParticleEmitter(mge::particles::fire());
            m_sparks = mge::ParticleEmitter(mge::particles::sparks());
            mge::ParticleEmitterDesc glint = mge::particles::sparks();
            glint.speedMin = 0.2f;
            glint.speedMax = 0.8f;
            glint.gravity = {0.0f, 0.0f, 0.0f};
            glint.sizeMin = 0.25f;
            glint.sizeMax = 0.4f;
            glint.lifeMin = 0.15f;
            glint.lifeMax = 0.25f;
            glint.colorOverLife =
                mge::ParticleGradient::fade({1.0f, 0.95f, 0.6f, 1.0f}, {1.0f, 0.4f, 0.1f, 0.0f});
            m_glint = mge::ParticleEmitter(glint);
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
            mge::ParticleEmitterDesc embers = mge::particles::fire();
            embers.rate = 0.0f;
            embers.radius = 0.5f;
            embers.sizeMin = 0.2f;
            embers.sizeMax = 0.35f;
            embers.capacity = 512;
            m_embers = mge::ParticleEmitter(embers);
            mge::ParticleEmitterDesc ring = mge::particles::explosion();
            ring.gravity = {0.0f, 0.0f, 0.0f};
            ring.capacity = 512;
            m_ring = mge::ParticleEmitter(ring);
            mge::ParticleEmitterDesc beacon = mge::particles::fire();
            beacon.rate = 40.0f;
            beacon.radius = 1.2f;
            beacon.speedMin = 2.0f;
            beacon.speedMax = 4.0f;
            beacon.lifeMin = 1.2f;
            beacon.lifeMax = 2.0f;
            beacon.colorOverLife =
                mge::ParticleGradient::fade({0.5f, 0.9f, 1.0f, 0.9f}, {0.2f, 0.4f, 1.0f, 0.0f});
            m_beacon = mge::ParticleEmitter(beacon);
            m_beacon.stop();
        }

        void makeSounds() {
            if (!m_audio) return;
            m_sndSwing = m_audio->addSfx(mge::sfx::mutate(mge::sfx::click(), 0.4f, 7));
            m_sndHit = m_audio->addSfx(mge::sfx::hurt(3));
            m_sndPlayerHit = m_audio->addSfx(mge::sfx::explosion(5));
            m_sndBlock = m_audio->addSfx(mge::sfx::mutate(mge::sfx::hurt(8), 0.5f, 2));
            m_sndParry = m_audio->addSfx(mge::sfx::mutate(mge::sfx::coin(21), 0.3f, 6));
            m_sndCrit = m_audio->addSfx(mge::sfx::mutate(mge::sfx::explosion(17), 0.3f, 2));
            m_sndRest = m_audio->addSfx(mge::sfx::powerUp(2));
            m_sndSouls = m_audio->addSfx(mge::sfx::coin(4));
            m_sndRoll = m_audio->addSfx(mge::sfx::jump(6));
            m_sndClick = m_audio->addSfx(mge::sfx::click(1));
            m_sndCast = m_audio->addSfx(mge::sfx::mutate(mge::sfx::powerUp(9), 0.6f, 3));
            m_sndChest = m_audio->addSfx(mge::sfx::powerUp(5));
            m_sndDrink = m_audio->addSfx(mge::sfx::mutate(mge::sfx::coin(11), 0.5f, 4));
            m_sndBoom = m_audio->addSfx(mge::sfx::explosion(9));
            m_sndGate = m_audio->addSfx(mge::sfx::mutate(mge::sfx::explosion(31), 0.6f, 5));
            m_sndTell = m_audio->addSfx(mge::sfx::mutate(mge::sfx::click(3), 0.7f, 8));
        }

        // --- Runs and floors ---

        void newRun(hd::PlayerClass playerClass, int startAct) {
            m_class = playerClass;
            std::uint32_t seed = m_progress.nextRunSeed();
            if (const char* forced = std::getenv("HD_SEED")) seed = std::uint32_t(std::strtoul(forced, nullptr, 10));
            ++m_progress.runs;
            saveProgress();
            m_game = std::make_unique<hd::Game>(seed, hd::RunConfig{playerClass, startAct});
            if (const char* weapon = std::getenv("HD_WEAPON"))
                m_game->giveWeapon(hd::WeaponId(std::clamp(std::atoi(weapon), 0, hd::kWeaponCount - 1)));
            m_deathTimer = 0.0f;
            m_victoryTimer = 0.0f;
            m_lockedEnemy = -1;
            m_camera.clearLockOn();
            for (hd::Attachment& a : m_playerGear) hd::Actor::detach(m_registry, a);
            m_player.destroy(m_registry);
            m_player.spawn(m_registry, m_kit.hero(playerClass), heroWeaponNodes());
            const hd::Actor& p = m_player;
            m_heroClips = {p.clip("Running_A"),
                           p.clip("Walking_Backwards"),
                           p.clip("Running_Strafe_Left"),
                           p.clip("Running_Strafe_Right"),
                           p.clip("Dodge_Forward"),
                           p.clip("Hit_A"),
                           p.clip("Block_Hit"),
                           p.clip("Use_Item"),
                           p.clip("Death_A")};
            m_gearWeapon = hd::WeaponId::Count;
            buildFloor();
            m_screen = Screen::Game;
            m_platform->setCursorLocked(!m_headless);
        }

        void saveProgress() {
            if (!m_headless) m_progress.save(m_saveFile);
        }

        // Weapons in the hero's hands follow the rules' weapon slot
        void refreshPlayerGear() {
            if (m_gearWeapon == m_game->weapon()) return;
            m_gearWeapon = m_game->weapon();
            for (hd::Attachment& a : m_playerGear) hd::Actor::detach(m_registry, a);
            m_playerGear.clear();
            mge::Transform right;
            right.position = {0.0f, 0.033f, 0.0f};
            right.rotation = glm::angleAxis(kPi, glm::vec3(0.0f, 1.0f, 0.0f));
            m_playerGear.push_back(
                m_player.attach(m_registry, m_kit.gear(m_gearWeapon), "handslot.r", right));
            const hd::WeaponDef& w = hd::weaponDef(m_gearWeapon);
            if (w.grip == hd::Grip::Dual) {
                mge::Transform left;
                left.rotation = right.rotation;
                m_playerGear.push_back(
                    m_player.attach(m_registry, m_kit.gear(m_gearWeapon), "handslot.l", left));
            } else if (m_game->canBlock()) {
                mge::Transform shield;
                shield.position = {0.0f, 0.017f, 0.156f};
                m_playerGear.push_back(m_player.attach(m_registry, m_kit.shield(), "handslot.l", shield));
            }
            // Clips for this grip
            const hd::Actor& p = m_player;
            auto clipOr = [&](const char* name, const char* fallback) {
                const int c = p.clip(name);
                return c >= 0 ? c : p.clip(fallback);
            };
            GripClips g;
            g.idle = p.clip("Idle");
            g.block = p.clip("Blocking");
            switch (w.grip) {
            case hd::Grip::OneHanded:
                g.combo[0] = p.clip("1H_Melee_Attack_Slice_Diagonal");
                g.combo[1] = p.clip("1H_Melee_Attack_Slice_Horizontal");
                g.combo[2] = p.clip("1H_Melee_Attack_Stab");
                g.heavy = p.clip("1H_Melee_Attack_Chop");
                g.riposte = p.clip("1H_Melee_Attack_Stab");
                break;
            case hd::Grip::TwoHanded:
                g.idle = clipOr("2H_Melee_Idle", "Idle");
                g.block = g.idle;
                g.riposte = p.clip("2H_Melee_Attack_Stab");
                if (m_gearWeapon == hd::WeaponId::Spear || m_gearWeapon == hd::WeaponId::Halberd) {
                    // Polearms thrust
                    g.combo[0] = p.clip("2H_Melee_Attack_Stab");
                    g.combo[1] = p.clip(m_gearWeapon == hd::WeaponId::Halberd ? "2H_Melee_Attack_Slice"
                                                                              : "2H_Melee_Attack_Stab");
                    g.combo[2] = p.clip("2H_Melee_Attack_Stab");
                    g.heavy = p.clip(m_gearWeapon == hd::WeaponId::Halberd ? "2H_Melee_Attack_Spin"
                                                                           : "2H_Melee_Attack_Stab");
                    break;
                }
                g.combo[0] = p.clip("2H_Melee_Attack_Slice");
                g.combo[1] = p.clip(m_gearWeapon == hd::WeaponId::Greatsword ? "2H_Melee_Attack_Stab"
                                                                             : "2H_Melee_Attack_Chop");
                g.combo[2] = p.clip("2H_Melee_Attack_Spin");
                g.heavy = p.clip(m_gearWeapon == hd::WeaponId::Greatsword ? "2H_Melee_Attack_Stab"
                                                                          : "2H_Melee_Attack_Chop");
                break;
            case hd::Grip::Dual:
                g.combo[0] = p.clip("Dualwield_Melee_Attack_Slice");
                g.combo[1] = p.clip("Dualwield_Melee_Attack_Chop");
                g.combo[2] = p.clip("Dualwield_Melee_Attack_Stab");
                g.heavy = p.clip("Dualwield_Melee_Attack_Stab");
                g.riposte = g.heavy;
                break;
            case hd::Grip::Magic:
                g.combo[0] = g.combo[1] = g.combo[2] = p.clip("Spellcast_Shoot");
                g.heavy = w.magicHeavy == hd::MagicHeavy::Nova ? p.clip("Spellcast_Long")
                                                               : p.clip("Spellcast_Raise");
                g.riposte = p.clip("1H_Melee_Attack_Stab");
                break;
            }
            m_gripClips = g;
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
            m_props.clear();
            m_spikes.clear();
            m_gates.clear();
            m_weaponViews.clear();
            m_itemViews.clear();
        }

        // A static model at a place; its entities are the floor's (destroyed with it). Returns all of them,
        // the holder first
        std::vector<mge::Entity> place(const mge::GpuModel& model, const glm::vec3& position, float yaw,
                                       float scale = 1.0f) {
            const mge::Entity holder = m_registry.create();
            mge::Transform t;
            t.position = position;
            t.rotation = glm::angleAxis(yaw, glm::vec3(0.0f, 1.0f, 0.0f));
            t.scale = glm::vec3(scale);
            m_registry.add<mge::Transform>(holder, t);
            const mge::ModelInstance instance = mge::instantiateModel(m_registry, model);
            for (const mge::Entity e : instance.rootEntities)
                m_registry.add<mge::Parent>(e, mge::Parent{holder});
            std::vector<mge::Entity> all{holder};
            all.insert(all.end(), instance.entities.begin(), instance.entities.end());
            m_floorEntities.insert(m_floorEntities.end(), all.begin(), all.end());
            return all;
        }
        static mge::Entity nodeEntity(const mge::GpuModel& model, const std::vector<mge::Entity>& placed,
                                      std::string_view name) {
            for (std::size_t i = 0; i < model.nodes.size(); ++i)
                if (model.nodes[i].name == name) return placed[i + 1];
            return {};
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
            // The trapdoor: a shut grate until the boss falls
            m_grateClosed = place(m_kit.grate(false), d.trapdoor() + glm::vec3(0.0f, 0.01f, 0.0f), 0.0f)[0];
            m_grateOpen = place(m_kit.grate(true), d.trapdoor() + glm::vec3(0.0f, -6.0f, 0.0f), 0.0f)[0];
            for (const hd::Gate& g : d.gates())
                m_gates.push_back(place(m_kit.gate(), g.position + glm::vec3(0, -4.2f, 0), g.yaw)[0]);
            for (const hd::SpikeTrap& t : d.traps()) {
                const std::vector<mge::Entity> placed = place(m_kit.spikes(), t.center, 0.0f);
                m_spikes.push_back(nodeEntity(m_kit.spikes(), placed, "spikes"));
            }
            for (const hd::BreakableSpawn& b : d.breakables())
                m_props.push_back(place(m_kit.breakable(b.kind), b.position, b.yaw));
            for (const hd::Chest& c : m_game->chests()) {
                if (c.kind == hd::ChestKind::Shrine) {
                    m_chestLids.push_back({});
                    m_chestCoins.push_back({});
                    continue;
                }
                const mge::GpuModel& model = m_kit.chest(c.kind);
                const std::vector<mge::Entity> placed = place(model, c.position, c.yaw);
                m_chestLids.push_back(nodeEntity(
                    model, placed, c.kind == hd::ChestKind::Golden ? "chest_gold_lid" : "chest_lid"));
                m_chestCoins.push_back(mge::Entity{});
            }
            for (std::size_t i = 0; i < m_game->enemies().size(); ++i) addEnemyView();
            for (const hd::FloorItem& it : m_game->items())
                m_itemViews.push_back(place(m_kit.item(it.kind), it.position, 0.0f)[0]);
            m_lockedEnemy = -1;
            m_camera.clearLockOn();
            m_camera.snap(m_game->playerPosition());
            m_fade = 1.0f;
            showBanner("Depth " + std::to_string(d.depth()), actName(d.depth()));
            m_progress.onDepthReached(d.depth());
            saveProgress();
            refreshPlayerGear();
            MGE_LOG_INFO("HollowDescent", "Depth ", d.depth(), " (seed ", m_game->runSeed(), ")\n",
                         d.toString());
        }

        void addEnemyView() {
            const hd::Enemy& e = m_game->enemies()[m_enemyViews.size()];
            EnemyView v;
            v.actor.spawn(m_registry, m_kit.skeleton(e.kind));
            mge::Transform right;
            right.position = {0.0f, 0.033f, 0.0f};
            right.rotation = glm::angleAxis(kPi, glm::vec3(0.0f, 1.0f, 0.0f));
            mge::Transform left;
            left.position = {0.0f, 0.017f, 0.1f};
            switch (e.kind) {
            case EnemyKind::Minion: v.actor.attach(m_registry, m_kit.blade(), "handslot.r", right); break;
            case EnemyKind::Warrior:
                v.actor.attach(m_registry, m_kit.axe(), "handslot.r", right);
                v.actor.attach(m_registry, m_kit.smallShield(), "handslot.l", left);
                break;
            case EnemyKind::Rogue:
            case EnemyKind::Stalker:
                v.actor.attach(m_registry, m_kit.blade(), "handslot.r", right);
                v.actor.attach(m_registry, m_kit.blade(), "handslot.l", right);
                break;
            case EnemyKind::Mage:
            case EnemyKind::Hexer: v.actor.attach(m_registry, m_kit.staff(), "handslot.r", right); break;
            case EnemyKind::Brute: v.actor.attach(m_registry, m_kit.axe(), "handslot.r", right); break;
            case EnemyKind::Warden:
                v.actor.attach(m_registry, m_kit.axe(), "handslot.r", right);
                v.actor.attach(m_registry, m_kit.largeShield(), "handslot.l", left);
                break;
            default: break;
            }
            v.idleOffset = float(m_enemyViews.size()) * 0.37f;
            if (e.elite != hd::Elite::None) {
                static const glm::vec4 colors[] = {{1, 1, 1, 1},
                                                   {1.0f, 0.4f, 0.1f, 0.9f},
                                                   {0.7f, 0.75f, 0.8f, 0.8f},
                                                   {0.3f, 0.8f, 1.0f, 0.9f},
                                                   {1.0f, 0.15f, 0.15f, 0.9f}};
                mge::ParticleEmitterDesc aura = mge::particles::fire();
                aura.rate = 22.0f;
                aura.radius = 0.6f;
                aura.sizeMin = 0.15f;
                aura.sizeMax = 0.3f;
                aura.capacity = 96;
                aura.seed = std::uint64_t(m_enemyViews.size() + 100);
                const glm::vec4 c = colors[std::size_t(e.elite)];
                aura.colorOverLife = mge::ParticleGradient::fade(c, glm::vec4(glm::vec3(c) * 0.5f, 0.0f));
                v.auraEmitter = mge::ParticleEmitter(aura);
                v.aura = true;
            }
            m_enemyViews.push_back(std::move(v));
        }

        int attackClip(const hd::Actor& actor, const hd::Enemy& e) const {
            switch (e.ability) {
            case Ability::Bolt:
            case Ability::Volley: return actor.clip("Spellcast_Shoot");
            case Ability::Summon: return actor.clip("Spellcast_Summon");
            case Ability::Slam: return actor.clip("1H_Melee_Attack_Jump_Chop");
            case Ability::Dash: return actor.clip("Dualwield_Melee_Attack_Stab");
            case Ability::Melee: break;
            }
            switch (e.kind) {
            case EnemyKind::Rogue: return actor.clip("Dualwield_Melee_Attack_Stab");
            case EnemyKind::Stalker: return actor.clip("Dualwield_Melee_Attack_Slice");
            case EnemyKind::Warrior:
            case EnemyKind::Warden: return actor.clip("1H_Melee_Attack_Slice_Horizontal");
            default: return actor.clip("1H_Melee_Attack_Chop");
            }
        }

        // --- Events ---

        void showMessage(const std::string& text, float seconds = 3.5f) {
            m_message = text;
            m_messageTimer = seconds;
        }
        void showBanner(const std::string& title, const std::string& subtitle) {
            m_bannerTitle = title;
            m_bannerSubtitle = subtitle;
            m_bannerTimer = 3.0f;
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
            case EventKind::Critical:
                m_sparks.burst(80, e.position);
                m_glint.burst(20, e.position);
                m_shake = std::max(m_shake, 0.55f);
                play(m_sndCrit, 0.7f);
                showMessage(e.value == 1 ? "RIPOSTE" : "BACKSTAB", 1.0f);
                break;
            case EventKind::Parried:
                m_glint.burst(30, e.position);
                m_sparks.burst(40, e.position);
                m_shake = std::max(m_shake, 0.4f);
                play(m_sndParry, 0.8f);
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
            case EventKind::SpikeHit:
                if (e.kind == EventKind::BoltHit && e.value == 1) {
                    m_sparks.burst(16, e.position);
                    play(m_sndHit, 0.4f);
                    break;
                }
                m_sparks.burst(16, chest);
                m_shake = 0.6f;
                play(m_sndPlayerHit, 0.45f);
                break;
            case EventKind::SecondWind:
                showMessage("SECOND WIND", 2.0f);
                m_restFlash = 1.0f;
                play(m_sndRest, 0.6f);
                break;
            case EventKind::EnemyKilled: play(m_sndSouls, 0.45f); break;
            case EventKind::EnemyCast: play(m_sndCast, e.value == 1 ? 0.25f : 0.35f); break;
            case EventKind::BoltFizzled: m_sparks.burst(10, e.position); break;
            case EventKind::EnemySlam:
            case EventKind::Shockwave:
            case EventKind::Nova:
            case EventKind::Explosion:
                m_ring.burst(e.kind == EventKind::Nova ? 120 : 80, e.position + glm::vec3(0.0f, 0.3f, 0.0f));
                m_dust.burst(20, e.position);
                m_shake = std::max(m_shake, e.kind == EventKind::Shockwave ? 0.3f : 0.6f);
                play(m_sndBoom, 0.5f);
                break;
            case EventKind::EnemyDash: m_dust.burst(16, e.position + glm::vec3(0, 0.2f, 0)); break;
            case EventKind::EnemySummoned:
                m_ring.burst(40, e.position);
                play(m_sndCast, 0.5f);
                break;
            case EventKind::BossAwake: {
                const auto kind = EnemyKind(e.value);
                showBanner(std::string(m_game->rules.stats(kind).name), "");
                break;
            }
            case EventKind::BossPhase:
                showMessage(std::string(m_game->rules.stats(EnemyKind(e.value)).name) + " rages", 2.5f);
                break;
            case EventKind::GatesClosed:
            case EventKind::GatesOpened:
                play(m_sndGate, 0.6f);
                m_shake = std::max(m_shake, 0.35f);
                break;
            case EventKind::BossDefeated: {
                m_restFlash = 1.0f;
                showBanner(e.value >= hd::kFinalDepth ? "THE HOLLOW WARDEN FALLS" : "BOSS FELLED",
                           e.value >= hd::kFinalDepth ? "" : "The way down is open");
                const std::uint32_t unlocked = m_progress.onBossDefeated(e.value);
                for (int c = 0; c < hd::kClassCount; ++c)
                    if (unlocked & (1u << unsigned(c)))
                        showMessage("New class unlocked: " +
                                        std::string(hd::classDef(hd::PlayerClass(c)).name),
                                    5.0f);
                saveProgress();
                break;
            }
            case EventKind::PropBroken:
                if (std::size_t(e.value) < m_props.size()) {
                    for (const mge::Entity p : m_props[std::size_t(e.value)])
                        if (m_registry.valid(p)) m_registry.destroy(p);
                    m_props[std::size_t(e.value)].clear();
                }
                m_dust.burst(18, e.position + glm::vec3(0.0f, 0.6f, 0.0f));
                m_sparks.burst(12, e.position + glm::vec3(0.0f, 0.8f, 0.0f));
                play(m_sndBlock, 0.4f);
                break;
            case EventKind::PickedUp: play(e.value > 0 ? m_sndSouls : m_sndDrink, 0.5f); break;
            case EventKind::Rested:
                play(m_sndRest, 0.5f);
                m_restFlash = 1.0f;
                m_screen = Screen::Bonfire;
                m_platform->setCursorLocked(false);
                if (m_demo) m_screen = Screen::Game;
                break;
            case EventKind::FlaskUsed: play(m_sndDrink, 0.5f); break;
            case EventKind::FlaskEmpty:
                showMessage(m_game->maxFlasks() == 0 ? "The Pact forbids flasks" : "No flasks left", 1.5f);
                break;
            case EventKind::ChestOpened: play(m_sndChest, 0.6f); break;
            case EventKind::RelicChosen: {
                const auto relic = hd::Relic(e.value);
                showMessage(relic == hd::Relic::Count ? "A pile of souls"
                                                      : std::string(hd::relicInfo(relic).name) + ": " +
                                                            std::string(hd::relicInfo(relic).description));
                play(m_sndRest, 0.4f);
                break;
            }
            case EventKind::WeaponTaken:
            case EventKind::WeaponSwapped:
                showMessage(std::string(hd::weaponDef(hd::WeaponId(e.value)).name), 1.5f);
                play(m_sndClick, 0.5f);
                break;
            case EventKind::NeedBoss: showMessage("Sealed while the boss lives", 2.0f); break;
            case EventKind::ForgeOpened:
                play(m_sndClick, 0.5f);
                if (!m_demo) {
                    m_screen = Screen::Forge;
                    m_platform->setCursorLocked(false);
                }
                break;
            case EventKind::WeaponUpgraded:
                play(m_sndBoom, 0.4f);
                m_sparks.burst(40, m_game->dungeon().forge() + glm::vec3(0.0f, 1.0f, 0.0f));
                showMessage(std::string(m_game->weaponDef().name) + " +" + std::to_string(e.value), 1.5f);
                break;
            case EventKind::ItemTaken: {
                static const char* texts[] = {"Map: the floor is revealed",
                                              "Compass: special rooms and chests revealed",
                                              "Lantern: a brighter light, and traps on the map"};
                showMessage(texts[std::clamp(e.value, 0, 2)], 3.0f);
                play(m_sndChest, 0.5f);
                break;
            }
            case EventKind::PlayerDied:
                m_camera.clearLockOn();
                m_lockedEnemy = -1;
                m_progress.totalKills += m_game->kills();
                saveProgress();
                break;
            case EventKind::Victory:
                ++m_progress.victories;
                m_progress.totalKills += m_game->kills();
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
            if (std::size_t(m_lockedEnemy) >= m_game->enemies().size()) {
                m_lockedEnemy = -1;
                m_camera.clearLockOn();
                return;
            }
            const hd::Enemy& enemy = m_game->enemies()[std::size_t(m_lockedEnemy)];
            if (!enemy.alive() || m_game->dead() ||
                glm::distance(enemy.position, m_game->playerPosition()) > 22.0f) {
                m_lockedEnemy = -1;
                m_camera.clearLockOn();
            } else {
                const float scale = m_game->rules.stats(enemy.kind).scale;
                m_camera.setLockOnTarget(enemy.position + glm::vec3(0.0f, 1.3f * scale, 0.0f));
            }
        }

        void openRelicChoice() {
            if (m_demo) {
                m_game->chooseRelic(0);
                return;
            }
            m_screen = Screen::Relic;
            m_platform->setCursorLocked(false);
        }

        // HD_DEMO: fight the nearest skeleton, open chests, head for the boss and the trapdoor
        hd::Input demoInput() {
            hd::Input input;
            ++m_demoTick;
            const glm::vec3 me = m_game->playerPosition();
            int nearest = -1;
            float best = 1e9f;
            for (std::size_t i = 0; i < m_game->enemies().size(); ++i) {
                const hd::Enemy& e = m_game->enemies()[i];
                const float d = glm::distance(e.position, me);
                if (e.alive() && d < best && (!hd::isBoss(e.kind) || m_game->bossFight())) {
                    best = d;
                    nearest = int(i);
                }
            }
            glm::vec3 goal = m_game->dungeon().trapdoor();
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
            const float reach =
                nearest >= 0 ? 2.0f + m_game->rules.stats(m_game->enemies()[std::size_t(nearest)].kind).radius
                             : 0.0f;
            if (nearest >= 0 && best < reach) {
                const glm::vec3 t = m_game->enemies()[std::size_t(nearest)].position - me;
                input.lockOn = true;
                input.lockYaw = std::atan2(t.x, t.z);
                input.light = m_demoTick % 20 == 0;
                input.heavy = m_demoTick % 170 == 0;
                input.roll = m_demoTick % 230 == 0;
                input.block = m_demoTick % 90 > 70;
            } else if (glm::length(to) > 0.2f) {
                input.move = glm::normalize(glm::vec2(to.x, to.z));
            }
            input.flask = m_game->health() < m_game->maxHealth() * 0.35f && m_demoTick % 60 == 0;
            const auto interaction = m_game->interaction();
            input.interact = (interaction == hd::Game::Interaction::Chest ||
                              interaction == hd::Game::Interaction::Descend) &&
                             m_demoTick % 30 == 0;
            return input;
        }

        // --- Animation ---

        void animate(float dt) {
            refreshPlayerGear();
            const hd::Rules& rules = m_game->rules;
            const hd::PlayerRules& pr = rules.player;
            const glm::vec3 position = m_game->playerPosition();
            const glm::vec2 velocity =
                glm::vec2(position.x - m_lastPlayer.x, position.z - m_lastPlayer.z) / std::max(dt, 1e-4f);
            m_lastPlayer = position;
            const float speed = dt > 0.0f ? glm::length(velocity) : 0.0f;
            const HeroClips& c = m_heroClips;
            const GripClips& g = m_gripClips;
            hd::Actor& p = m_player;
            auto normalized = [&](int clip, float t, float duration) {
                p.play(clip, std::clamp(t / duration, 0.0f, 1.0f) * p.duration(clip), false, 0.08f);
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
                    p.play(m_game->blocking() ? g.block : g.idle, m_clock, true, 0.2f);
                }
                break;
            case PlayerAction::Roll: normalized(c.roll, t, pr.rollTime); break;
            case PlayerAction::LightAttack:
                normalized(g.combo[std::clamp(m_game->comboStep(), 0, 2)], t, m_game->currentAttack().time);
                break;
            case PlayerAction::HeavyAttack: normalized(g.heavy, t, m_game->currentAttack().time); break;
            case PlayerAction::Riposte: normalized(g.riposte, t, pr.riposteTime); break;
            case PlayerAction::Hit: normalized(c.hit, t, pr.hitStunTime); break;
            case PlayerAction::GuardBreak: normalized(c.blockHit, t, pr.guardBreakTime * 0.6f); break;
            case PlayerAction::Flask: normalized(c.drink, t, pr.flaskTime); break;
            case PlayerAction::Dead: p.play(c.death, m_deathTimer, false, 0.1f); break;
            }
            p.update(m_registry, dt, position, m_game->playerYaw());

            while (m_enemyViews.size() < m_game->enemies().size()) addEnemyView(); // Summoned minions
            for (std::size_t i = 0; i < m_enemyViews.size(); ++i) {
                const hd::Enemy& e = m_game->enemies()[i];
                const hd::EnemyStats& stats = rules.stats(e.kind);
                EnemyView& v = m_enemyViews[i];
                hd::Actor& a = v.actor;
                const int attack = attackClip(a, e);
                const float d = a.duration(attack);
                const bool dash = e.ability == Ability::Dash;
                const float h = dash ? 0.3f : 0.45f; // Where the blow lands in the attack clip
                auto segment = [&](float duration, float from, float to) {
                    const float k = std::clamp(e.timer / std::max(duration, 1e-4f), 0.0f, 1.0f);
                    a.play(attack, (from + (to - from) * k) * d, false, 0.12f);
                };
                auto named = [&](const char* clip) { return a.clip(clip); };
                switch (e.state) {
                case EnemyState::Idle: a.play(named("Idle"), m_clock + v.idleOffset, true, 0.3f); break;
                case EnemyState::Notice: a.play(named("Idle_Combat"), m_clock, true, 0.15f); break;
                case EnemyState::Wander:
                case EnemyState::Return:
                    v.runTime += dt;
                    a.play(named("Walking_D_Skeletons"), v.runTime, true, 0.25f);
                    break;
                case EnemyState::Chase:
                    v.runTime += dt * std::clamp(stats.speed / 3.5f, 0.7f, 1.2f);
                    a.play(named("Running_A"), v.runTime, true, 0.2f);
                    break;
                case EnemyState::Retreat:
                    v.runTime += dt;
                    a.play(named("Walking_Backwards"), v.runTime, true, 0.2f);
                    break;
                case EnemyState::Windup: {
                    const float windup = m_game->windupTime(e);
                    segment(windup, e.combo > 0 ? 0.2f : 0.0f, h);
                    // The tell: a glint just before the blow
                    if (windup - e.timer < 0.3f && v.glintedAttack != e.attacks) {
                        v.glintedAttack = e.attacks;
                        m_glint.burst(14, e.position + glm::vec3(0.0f, 1.9f * stats.scale, 0.0f) +
                                              e.forward() * 0.3f);
                        play(m_sndTell, 0.25f);
                    }
                    break;
                }
                case EnemyState::Strike:
                    segment(dash ? 0.45f : stats.active, h, h + (dash ? 0.3f : 0.15f));
                    break;
                case EnemyState::Recover: segment(stats.recover, h + 0.15f, 1.0f); break;
                case EnemyState::Stagger:
                    a.play(named("Hit_B"),
                           std::clamp(e.timer / stats.stagger, 0.0f, 1.0f) * a.duration(named("Hit_B")),
                           false, 0.08f);
                    break;
                case EnemyState::Parried:
                    a.play(named("Hit_A"), std::min(e.timer * 0.4f, a.duration(named("Hit_A")) * 0.6f), false,
                           0.08f);
                    break;
                case EnemyState::Dead: a.play(named("Death_C_Skeletons"), e.timer, false, 0.1f); break;
                }
                a.update(m_registry, dt, e.position, e.yaw, stats.scale);
                if (v.aura) {
                    if (!e.alive() && v.auraEmitter.emitting()) v.auraEmitter.stop();
                    v.auraEmitter.update(dt, e.position + glm::vec3(0.0f, 0.8f, 0.0f));
                }
            }
            const hd::Dungeon& dungeon = m_game->dungeon();
            const float k = std::min(1.0f, dt * 6.0f);
            // Opened chests: the lid swings up, coins inside
            for (std::size_t i = 0; i < m_chestLids.size() && i < m_game->chests().size(); ++i) {
                const hd::Chest& chest = m_game->chests()[i];
                if (!chest.opened || chest.kind == hd::ChestKind::Shrine) continue;
                if (m_registry.valid(m_chestLids[i])) {
                    mge::Transform& lid = m_registry.get<mge::Transform>(m_chestLids[i]);
                    lid.rotation =
                        glm::slerp(lid.rotation, glm::angleAxis(-1.3f, glm::vec3(1.0f, 0.0f, 0.0f)), k);
                }
                if (m_chestCoins[i].isNull())
                    m_chestCoins[i] = place(m_kit.coins(), chest.position + glm::vec3(0.0f, 0.35f, 0.0f),
                                            chest.yaw, 0.5f)[0];
            }
            // Spikes rise and sink, gates fall and lift, the trapdoor opens
            for (std::size_t i = 0; i < m_spikes.size(); ++i) {
                if (!m_registry.valid(m_spikes[i])) continue;
                static const float heights[] = {-2.05f, -1.55f, -0.85f};
                mge::Transform& s = m_registry.get<mge::Transform>(m_spikes[i]);
                const float target = heights[m_game->trapState(i)];
                s.position.y +=
                    (target - s.position.y) * std::min(1.0f, dt * (target > s.position.y ? 30.0f : 6.0f));
            }
            for (std::size_t i = 0; i < m_gates.size(); ++i) {
                mge::Transform& gate = m_registry.get<mge::Transform>(m_gates[i]);
                const float target = dungeon.gatesClosed() ? 0.0f : -4.2f;
                gate.position.y += (target - gate.position.y) * std::min(1.0f, dt * 8.0f);
            }
            const bool open = !m_game->bossAlive();
            m_registry.get<mge::Transform>(m_grateClosed).position.y = open ? -6.0f : 0.01f;
            m_registry.get<mge::Transform>(m_grateOpen).position.y = open ? 0.01f : -6.0f;
            // Items float and turn until taken
            for (std::size_t i = 0; i < m_itemViews.size() && i < m_game->items().size(); ++i) {
                if (!m_registry.valid(m_itemViews[i])) continue;
                const hd::FloorItem& it = m_game->items()[i];
                mge::Transform& tf = m_registry.get<mge::Transform>(m_itemViews[i]);
                tf.position =
                    it.position +
                    glm::vec3(0.0f, it.taken ? -10.0f : 0.7f + 0.12f * std::sin(m_clock * 2.5f), 0.0f);
                tf.rotation = glm::angleAxis(m_clock * 1.5f, glm::vec3(0, 1, 0));
            }
            // Weapons lying on the floor, turning slowly
            while (m_weaponViews.size() < m_game->weaponPickups().size()) m_weaponViews.push_back({});
            for (std::size_t i = 0; i < m_weaponViews.size(); ++i) {
                const hd::WeaponPickup& w = m_game->weaponPickups()[i];
                WeaponView& view = m_weaponViews[i];
                const hd::WeaponId shown = w.taken ? hd::WeaponId::Count : w.weapon;
                if (shown != view.shown) {
                    for (const mge::Entity e : view.entities)
                        if (m_registry.valid(e)) m_registry.destroy(e);
                    view.entities.clear();
                    view.shown = shown;
                    if (shown != hd::WeaponId::Count) {
                        view.entities = place(m_kit.gear(shown), w.position, 0.0f);
                        view.holder = view.entities[0];
                    }
                }
                if (view.shown != hd::WeaponId::Count && m_registry.valid(view.holder)) {
                    mge::Transform& tf = m_registry.get<mge::Transform>(view.holder);
                    tf.position =
                        w.position + glm::vec3(0.0f, 0.5f + 0.1f * std::sin(m_clock * 2.0f + float(i)), 0.0f);
                    tf.rotation = glm::angleAxis(m_clock * 1.2f, glm::vec3(0, 1, 0)) *
                                  glm::angleAxis(0.4f, glm::vec3(0, 0, 1));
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

            const hd::Dungeon& dungeon = m_game->dungeon();
            const glm::vec3 bonfire = dungeon.bonfire();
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

            // Lights: bonfire, the nearest torches, a faint lantern, bolts, fire, and the trapdoor's beacon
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
            lights.push_back(mge::LocalLight::point(me + glm::vec3(0.0f, 2.6f, 0.0f), {0.9f, 0.8f, 0.65f},
                                                    m_game->hasLantern() ? 0.9f : 0.45f,
                                                    m_game->hasLantern() ? 11.0f : 7.0f));
            if (!m_game->bossAlive())
                lights.push_back(mge::LocalLight::point(dungeon.trapdoor() + glm::vec3(0.0f, 1.5f, 0.0f),
                                                        {0.4f, 0.8f, 1.0f}, 2.2f * flicker, 12.0f));
            for (const hd::Bolt& b : m_game->bolts())
                lights.push_back(mge::LocalLight::point(
                    b.position, b.fromPlayer ? glm::vec3(1.0f, 0.6f, 0.2f) : glm::vec3(0.6f, 0.4f, 1.0f),
                    1.5f, 4.0f));
            m_renderer->setLocalLights(lights);
            m_restFlash = std::max(0.0f, m_restFlash - 0.02f);

            if (m_renderer->begin(cmd, scene, sceneW, sceneH, glm::vec4(light.fogColor, 1.0f))) {
                m_renderer->setCamera(viewProj, eye);
                m_renderer->submit(batches, *m_instances);
                m_renderer->draw(m_bonfireMesh, glm::translate(glm::mat4(1.0f), bonfire));
                for (const hd::Bolt& b : m_game->bolts())
                    m_renderer->draw(b.fromPlayer ? m_playerBoltMesh : m_boltMesh,
                                     glm::translate(glm::mat4(1.0f), b.position));
                for (const hd::Pickup& pk : m_game->pickups()) {
                    const float bob = 0.15f * std::sin(m_clock * 3.0f + pk.position.x);
                    const glm::mat4 at =
                        glm::translate(glm::mat4(1.0f), pk.position + glm::vec3(0, 0.1f + bob, 0));
                    if (pk.kind == hd::PickupKind::Souls)
                        drawModel(m_kit.souls(),
                                  glm::scale(glm::rotate(at, m_clock, glm::vec3(0, 1, 0)), glm::vec3(0.6f)));
                    else
                        m_renderer->draw(m_healMesh, glm::translate(at, glm::vec3(0, 0.2f, 0)));
                }
                if (skinned) mge::drawSkinnedModels(m_registry, *m_renderer, *m_palette);
                const glm::mat4 inv = glm::inverse(view);
                const glm::vec3 right(inv[0]), up(inv[1]);
                m_particles->add(m_fire, eye, right, up);
                for (const Torch& t : m_torches)
                    if (glm::length(t.flame - me) < 26.0f) m_particles->add(t.fire, eye, right, up);
                for (const EnemyView& v : m_enemyViews)
                    if (v.aura) m_particles->add(v.auraEmitter, eye, right, up);
                m_particles->add(m_beacon, eye, right, up);
                m_particles->add(m_embers, eye, right, up);
                m_particles->add(m_boltTrail, eye, right, up);
                m_particles->add(m_dust, eye, right, up);
                m_particles->add(m_ring, eye, right, up);
                m_particles->add(m_sparks, eye, right, up);
                m_particles->add(m_glint, eye, right, up);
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
            case Screen::ClassSelect: classMenu(); break;
            case Screen::Pause: pauseMenu(); break;
            case Screen::Settings: settingsMenu(); break;
            case Screen::Bonfire: bonfireMenu(); break;
            case Screen::Relic: relicMenu(); break;
            case Screen::Forge: forgeMenu(); break;
            case Screen::Dead: deathMenu(); break;
            case Screen::Victory: victoryMenu(); break;
            case Screen::Game: break;
            }
            m_ui.end();
            m_ui2d->begin(width, height, 1);
            if (titleOnly || !m_game) m_ui2d->rect({0, 0}, screen, {0.02f, 0.02f, 0.03f, 1.0f});
            if (m_game && !titleOnly) minimap(screen);
            if (m_fade > 0.0f) m_ui2d->rect({0, 0}, screen, {0, 0, 0, std::min(1.0f, m_fade)});
            if (m_game && m_bannerTimer > 0.0f && m_screen == Screen::Game) {
                const float a = std::min(1.0f, m_bannerTimer);
                centeredText(screen, m_bannerTitle, screen.y * 0.22f, 4.0f, {0.9f, 0.8f, 0.6f, a});
                if (!m_bannerSubtitle.empty())
                    centeredText(screen, m_bannerSubtitle, screen.y * 0.22f + 44.0f, 2.0f,
                                 {0.8f, 0.75f, 0.7f, a});
            }
            if (m_game && m_game->dead())
                bigText(screen, "YOU DIED", {0.75f, 0.1f, 0.08f}, m_deathTimer / 1.5f);
            if (m_game && m_game->outcome() == hd::RunOutcome::Victory)
                bigText(screen, "LIGHT RETURNS", {0.95f, 0.8f, 0.4f}, m_victoryTimer / 1.5f);
            if (titleOnly || m_screen == Screen::Title || m_screen == Screen::ClassSelect)
                centeredText(screen, "HOLLOW DESCENT", screen.y * 0.12f, 7.0f, {0.85f, 0.75f, 0.55f, 1.0f});
            mge::drawUi(*m_ui2d, m_ui.drawList());
            m_ui2d->flush(cmd, target);
        }

        void centeredText(const glm::vec2& screen, const std::string& text, float y, float scale,
                          const glm::vec4& color) {
            m_ui2d->text({screen.x * 0.5f - float(text.size()) * 4.0f * scale, y}, text, color, scale);
        }

        void bigText(const glm::vec2& screen, const std::string& text, const glm::vec3& color, float alpha) {
            const float a = std::clamp(alpha, 0.0f, 1.0f);
            m_ui2d->rect({0, screen.y * 0.4f}, {screen.x, screen.y * 0.2f}, {0, 0, 0, 0.7f * a});
            centeredText(screen, text, screen.y * 0.5f - 24.0f, 6.0f, glm::vec4(color, a));
        }

        // Isaac-style map: the rooms you have seen, the boss room always (so you know where to go)
        void minimap(const glm::vec2& screen) {
            const hd::Dungeon& d = m_game->dungeon();
            const float cell = m_bigMap ? 30.0f : 9.0f;
            const glm::vec2 size(float(d.width()) * cell, float(d.height()) * cell);
            const glm::vec2 origin =
                m_bigMap ? (screen - size) * 0.5f : glm::vec2(screen.x - size.x - 16.0f, 16.0f);
            m_ui2d->rect(origin - glm::vec2(6.0f), size + glm::vec2(12.0f),
                         {0.0f, 0.0f, 0.0f, m_bigMap ? 0.8f : 0.45f});
            const hd::Room& boss = d.rooms()[std::size_t(d.bossRoom())];
            for (int z = 0; z < d.height(); ++z)
                for (int x = 0; x < d.width(); ++x) {
                    const glm::ivec2 c{x, z};
                    const bool inBoss = boss.contains(c);
                    const int room = d.roomAt(c);
                    const bool special =
                        room >= 0 && d.rooms()[std::size_t(room)].type != hd::RoomType::Normal;
                    const bool known =
                        m_game->seen(c) || m_game->mapRevealed() || (m_game->compass() && special);
                    if (!d.floor(c) || (!known && !inBoss)) continue;
                    glm::vec4 color{0.38f, 0.38f, 0.4f, 0.9f};
                    if (const int r = d.roomAt(c); r >= 0) {
                        switch (d.rooms()[std::size_t(r)].type) {
                        case hd::RoomType::Start: color = {0.85f, 0.5f, 0.2f, 0.9f}; break;
                        case hd::RoomType::Normal: color = {0.55f, 0.55f, 0.58f, 0.9f}; break;
                        case hd::RoomType::Treasure: color = {0.9f, 0.75f, 0.2f, 0.9f}; break;
                        case hd::RoomType::Shrine: color = {0.6f, 0.3f, 0.8f, 0.9f}; break;
                        case hd::RoomType::Forge: color = {0.35f, 0.55f, 0.8f, 0.9f}; break;
                        case hd::RoomType::Boss:
                            color = {0.7f, 0.12f, 0.1f, m_game->seen(c) ? 0.95f : 0.5f};
                            break;
                        }
                    }
                    if (!m_game->seen(c)) color.a *= 0.55f; // Known from the map, not yet visited
                    m_ui2d->rect(origin + glm::vec2(float(x), float(z)) * cell, glm::vec2(cell - 1.0f),
                                 color);
                }
            auto marker = [&](const glm::vec3& p, const glm::vec4& color, float s) {
                const glm::vec2 m = origin + glm::vec2(p.x, p.z) / hd::kCell * cell;
                m_ui2d->rect(m - glm::vec2(s * 0.5f), glm::vec2(s), color);
            };
            if (!m_game->bossAlive()) marker(d.trapdoor(), {0.4f, 0.9f, 1.0f, 1.0f}, cell * 0.7f);
            if (m_game->hasLantern())
                for (const hd::SpikeTrap& t : d.traps())
                    marker(t.center, {0.9f, 0.3f, 0.2f, 0.9f}, cell * 0.5f);
            for (const hd::FloorItem& it : m_game->items())
                if (!it.taken && (m_game->seen(hd::Dungeon::cellAt(it.position)) || m_game->compass()))
                    marker(it.position, {0.5f, 1.0f, 0.5f, 1.0f}, cell * 0.4f);
            for (const hd::Chest& ch : m_game->chests())
                if (!ch.opened && (m_game->seen(hd::Dungeon::cellAt(ch.position)) || m_game->compass()))
                    marker(ch.position, {1.0f, 0.9f, 0.4f, 1.0f}, cell * 0.4f);
            marker(m_game->playerPosition(), {1.0f, 1.0f, 1.0f, 1.0f}, cell * 0.55f);
            if (m_bigMap)
                m_ui2d->text(origin + glm::vec2(0.0f, size.y + 12.0f),
                             "Orange bonfire  Gold treasure  Purple shrine  Red boss  Blue way down",
                             {0.8f, 0.8f, 0.8f, 1.0f}, 1.5f);
        }

        void hud(const glm::mat4& viewProj, const glm::vec2& screen) {
            const hd::Game& g = *m_game;
            for (std::size_t i = 0; i < g.enemies().size(); ++i) {
                const hd::Enemy& e = g.enemies()[i];
                if (!e.alive() || hd::isBoss(e.kind)) continue;
                const float scale = g.rules.stats(e.kind).scale;
                const bool locked = int(i) == m_lockedEnemy;
                if (e.health < e.maxHealth || locked || e.elite != hd::Elite::None)
                    if (auto p = mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 2.6f * scale, 0),
                                                        screen))
                        m_ui.healthBar(*p, e.health / e.maxHealth, {64, 6},
                                       e.elite != hd::Elite::None ? glm::vec4(0.95f, 0.65f, 0.1f, 1.0f)
                                                                  : glm::vec4(0.85f, 0.2f, 0.2f, 1.0f));
                if (e.state == EnemyState::Parried)
                    if (auto p = mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 2.9f * scale, 0),
                                                        screen))
                        m_ui.healthBar(*p, 1.0f, {16, 16}, {1.0f, 0.9f, 0.3f, 0.9f});
            }
            if (m_lockedEnemy >= 0 && std::size_t(m_lockedEnemy) < g.enemies().size()) {
                const hd::Enemy& e = g.enemies()[std::size_t(m_lockedEnemy)];
                const float scale = g.rules.stats(e.kind).scale;
                if (auto p =
                        mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 1.3f * scale, 0), screen))
                    m_ui.healthBar(*p, 1.0f, {8, 8}, {1.0f, 1.0f, 1.0f, 0.9f});
            }

            m_ui.beginPanel("bars", mge::ui::Rect{{16, 16}, {340, 0}});
            m_ui.progressBar(g.health() / g.maxHealth(), "HP " + std::to_string(int(std::ceil(g.health()))),
                             {0.75f, 0.15f, 0.12f, 1.0f});
            m_ui.progressBar(g.stamina() / g.maxStamina(), "STAMINA", {0.25f, 0.7f, 0.3f, 1.0f});
            m_ui.label(std::string(g.classDef().name) + "   Depth " + std::to_string(g.depth()) +
                       "   Flasks " + std::to_string(g.flasks()) + "/" + std::to_string(g.maxFlasks()));
            auto level = [](int l) { return l > 0 ? " +" + std::to_string(l) : std::string(); };
            std::string weapons = std::string(g.weaponDef().name) + level(g.weaponLevel());
            if (g.otherWeapon() != hd::WeaponId::Count)
                weapons += "   [F] " + std::string(hd::weaponDef(g.otherWeapon()).name) +
                           level(g.otherWeaponLevel());
            m_ui.label(weapons);
            for (const hd::Relic r : g.relics()) {
                const hd::RelicInfo info = hd::relicInfo(r);
                m_ui.label((info.rarity == hd::Rarity::Cursed ? "! " : "* ") + std::string(info.name));
            }
            m_ui.endPanel();

            m_ui.beginPanel("souls", mge::ui::Anchor::BottomRight, {200, 0});
            mge::ui::TextOptions right;
            right.align = mge::ui::Align::Right;
            m_ui.label("Souls " + std::to_string(g.souls()), right);
            m_ui.endPanel();

            if (g.bossIndex() >= 0 && g.bossFight()) {
                const hd::Enemy& boss = g.enemies()[std::size_t(g.bossIndex())];
                m_ui.beginPanel("boss", mge::ui::Anchor::Bottom, {640, 0}, mge::ui::Axis::Column, {0, -48});
                m_ui.label(std::string(g.rules.stats(boss.kind).name));
                m_ui.progressBar(boss.health / boss.maxHealth, {}, {0.7f, 0.12f, 0.1f, 1.0f});
                m_ui.endPanel();
            }

            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            if (m_screen == Screen::Game && !g.dead()) {
                std::string prompt;
                switch (g.interaction()) {
                case hd::Game::Interaction::Chest: prompt = "E / A: open"; break;
                case hd::Game::Interaction::Weapon:
                    for (const hd::WeaponPickup& w : g.weaponPickups())
                        if (!w.taken && glm::distance(w.position, g.playerPosition()) < 2.0f)
                            prompt = "E / A: take the " + std::string(hd::weaponDef(w.weapon).name);
                    break;
                case hd::Game::Interaction::Forge: prompt = "E / A: the forge"; break;
                case hd::Game::Interaction::Bonfire:
                    prompt = g.restedHere() ? "E / A: the bonfire (level up)" : "E / A: rest at the bonfire";
                    break;
                case hd::Game::Interaction::Descend:
                    prompt = "E / A: descend to depth " + std::to_string(g.depth() + 1);
                    break;
                case hd::Game::Interaction::None: break;
                }
                if (!prompt.empty()) {
                    m_ui.beginPanel("prompt", mge::ui::Anchor::Bottom, {560, 0}, mge::ui::Axis::Column,
                                    {0, -130});
                    m_ui.label(prompt, center);
                    m_ui.endPanel();
                }
            }
            if (m_messageTimer > 0.0f) {
                m_ui.beginPanel("message", mge::ui::Anchor::Top, {760, 0}, mge::ui::Axis::Column, {0, 150});
                m_ui.label(m_message, center);
                m_ui.endPanel();
            }
        }

        void titleMenu() {
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.beginPanel("title", mge::ui::Anchor::Center, {420, 0}, mge::ui::Axis::Column, {0, 60});
            m_ui.label("A soulslike roguelike", center);
            if (m_progress.runs > 0)
                m_ui.label("Runs " + std::to_string(m_progress.runs) + "   Deepest " +
                               std::to_string(m_progress.bestDepth) + "   Victories " +
                               std::to_string(m_progress.victories),
                           center);
            if (m_ui.button("Descend")) {
                m_pickAct = false;
                m_screen = Screen::ClassSelect;
            }
            if (m_ui.button("Settings")) {
                m_settingsFromTitle = true;
                m_screen = Screen::Settings;
            }
            if (m_ui.button("Quit")) requestStop();
            m_ui.endPanel();
        }

        void classMenu() {
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.beginPanel("classes", mge::ui::Anchor::Center, {620, 0}, mge::ui::Axis::Column, {0, 50});
            if (!m_pickAct) {
                m_ui.label("CHOOSE YOUR CLASS", center);
                for (int c = 0; c < hd::kClassCount; ++c) {
                    const auto pc = hd::PlayerClass(c);
                    const hd::ClassDef& def = hd::classDef(pc);
                    const bool unlocked = m_progress.classUnlocked(pc);
                    const std::string label =
                        unlocked ? std::string(def.name) + "  -  " + std::string(def.description)
                                 : std::string("Locked  -  ") + hd::Progress::unlockHint(pc);
                    m_ui.pushId(def.name);
                    if (m_ui.button(label)) {
                        if (!unlocked) {
                            play(m_sndClick, 0.3f);
                        } else {
                            m_class = pc;
                            if (m_progress.actsUnlocked > 1)
                                m_pickAct = true;
                            else
                                newRun(pc, 0);
                        }
                    }
                    m_ui.popId();
                }
            } else {
                m_ui.label("WHERE DO YOU BEGIN?", center);
                for (int a = 0; a < m_progress.actsUnlocked; ++a) {
                    const std::string label = std::string("Act ") + romanAct(a) + "  -  " +
                                              actName(hd::firstDepthOfAct(a)) +
                                              (a > 0 ? "  (" + std::to_string(2 * a) + " relic picks)" : "");
                    if (m_ui.button(label)) newRun(m_class, a);
                }
            }
            if (m_ui.button("Back") || m_ui.backPressed()) {
                if (m_pickAct)
                    m_pickAct = false;
                else
                    m_screen = Screen::Title;
            }
            m_ui.endPanel();
        }

        void relicMenu() {
            hd::Game& g = *m_game;
            if (!g.choosingRelic()) {
                resume();
                return;
            }
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.beginPanel("relic", mge::ui::Anchor::Center, {640, 0});
            m_ui.label("CHOOSE A RELIC", center);
            const std::array<hd::Relic, 3> choice = g.relicChoice();
            for (int i = 0; i < 3; ++i) {
                const hd::Relic r = choice[std::size_t(i)];
                std::string label = "A pile of souls  -  " + std::to_string(80 * g.depth());
                if (r != hd::Relic::Count) {
                    const hd::RelicInfo info = hd::relicInfo(r);
                    label = std::string(info.name) + " (" + rarityName(info.rarity) + ")  -  " +
                            std::string(info.description);
                }
                m_ui.pushId(std::to_string(i));
                if (m_ui.button(label)) {
                    g.chooseRelic(i);
                    for (const hd::Event& e : g.events()) onEvent(e);
                    g.events().clear();
                }
                m_ui.popId();
            }
            if (m_ui.button("Leave it")) g.chooseRelic(-1);
            m_ui.endPanel();
            if (!g.choosingRelic()) resume();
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
                m_progress.totalKills += m_game->kills();
                saveProgress();
                clearFloor();
                for (hd::Attachment& a : m_playerGear) hd::Actor::detach(m_registry, a);
                m_playerGear.clear();
                m_player.destroy(m_registry);
                m_game.reset();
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
                if (m_ui.button(label)) play(g.levelUp(s.stat) ? m_sndRest : m_sndClick, 0.4f);
            }
            if (m_ui.button("Leave") || m_ui.backPressed()) resume();
            m_ui.endPanel();
            for (const hd::Event& e : g.events()) onEvent(e);
            g.events().clear();
        }

        void forgeMenu() {
            hd::Game& g = *m_game;
            m_ui.beginPanel("forge", mge::ui::Anchor::Center, {460, 0});
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.label("FORGE", center);
            m_ui.label("Souls " + std::to_string(g.souls()), center);
            const std::string name = std::string(g.weaponDef().name) + " +" + std::to_string(g.weaponLevel());
            if (g.weaponLevel() >= hd::kMaxWeaponLevel) {
                m_ui.label(name + "  (fully reinforced)", center);
            } else {
                m_ui.label(name + "  ->  +" + std::to_string(g.weaponLevel() + 1) + "   (+12% damage)",
                           center);
                if (m_ui.button("Reinforce  -  " + std::to_string(g.upgradeCost()) + " souls")) {
                    if (!g.upgradeWeapon()) play(m_sndClick, 0.3f);
                }
            }
            if (m_ui.button("Leave") || m_ui.backPressed()) resume();
            m_ui.endPanel();
            for (const hd::Event& e : g.events()) onEvent(e);
            g.events().clear();
        }

        // Draws a static model's meshes at `transform` (for things that come and go every frame)
        void drawModel(const mge::GpuModel& model, const glm::mat4& transform) {
            for (const mge::GpuModelNode& node : model.nodes) {
                if (node.meshIndex < 0) continue;
                for (const mge::GpuModelPrimitive& prim :
                     model.meshes[std::size_t(node.meshIndex)].primitives) {
                    const mge::Texture2D* tex =
                        prim.textureIndex >= 0 ? &model.textures[std::size_t(prim.textureIndex)] : nullptr;
                    m_renderer->draw(prim.mesh, transform * node.modelMatrix, tex, prim.pass);
                }
            }
        }

        void deathMenu() {
            m_ui.beginPanel("dead", mge::ui::Anchor::Center, {420, 0}, mge::ui::Axis::Column, {0, 140});
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.label("Fell at depth " + std::to_string(m_game->depth()) + "  -  " +
                           std::to_string(m_game->kills()) + " kills",
                       center);
            if (m_ui.button("Descend again")) {
                m_pickAct = false;
                m_screen = Screen::ClassSelect;
            }
            if (m_ui.button("Title")) m_screen = Screen::Title;
            m_ui.endPanel();
        }

        void victoryMenu() {
            m_ui.beginPanel("victory", mge::ui::Anchor::Center, {420, 0}, mge::ui::Axis::Column, {0, 140});
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.label("The Hollow Throne is empty. " + std::to_string(m_game->kills()) + " kills", center);
            if (m_ui.button("A new descent")) {
                m_pickAct = false;
                m_screen = Screen::ClassSelect;
            }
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
        hd::PlayerClass m_class = hd::PlayerClass::Knight;
        hd::Input m_pending;
        hd::Kit m_kit;
        mge::Registry m_registry;
        hd::Actor m_player;
        std::vector<hd::Attachment> m_playerGear;
        hd::WeaponId m_gearWeapon = hd::WeaponId::Count;
        HeroClips m_heroClips{};
        GripClips m_gripClips{};
        std::vector<EnemyView> m_enemyViews;
        std::vector<mge::Entity> m_floorEntities;
        std::vector<mge::Entity> m_chestLids, m_chestCoins, m_spikes, m_gates;
        std::vector<std::vector<mge::Entity>> m_props;
        std::vector<WeaponView> m_weaponViews;
        std::vector<mge::Entity> m_itemViews; // Holders of the floor items (Map, Compass, Lantern)
        mge::Entity m_grateOpen{}, m_grateClosed{};
        std::vector<Torch> m_torches;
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
        mge::GpuMesh m_bonfireMesh, m_boltMesh, m_playerBoltMesh, m_soulMesh, m_healMesh;
        mge::ParticleEmitter m_fire, m_sparks, m_glint, m_boltTrail, m_dust, m_embers, m_ring, m_beacon;
        mge::ui::Context m_ui;
        Screen m_screen = Screen::Title;
        mge::SampleId m_sndSwing{}, m_sndHit{}, m_sndPlayerHit{}, m_sndBlock{}, m_sndParry{}, m_sndCrit{},
            m_sndRest{}, m_sndSouls{}, m_sndRoll{}, m_sndClick{}, m_sndCast{}, m_sndChest{}, m_sndDrink{},
            m_sndBoom{}, m_sndGate{}, m_sndTell{};
        std::string m_message, m_bannerTitle, m_bannerSubtitle;
        float m_messageTimer = 0.0f, m_bannerTimer = 0.0f;
        glm::vec3 m_lastPlayer{0.0f};
        float m_runTime = 0.0f;
        float m_clock = 0.0f;
        float m_deathTimer = 0.0f;
        float m_victoryTimer = 0.0f;
        float m_shake = 0.0f;
        float m_fade = 0.0f;
        float m_restFlash = 0.0f;
        float m_emberTick = 0.0f;
        float m_sensitivity = 0.15f;
        float m_volume = 1.0f;
        bool m_invertY = false;
        bool m_triggerHeld = false;
        bool m_shadowsOn = true;
        bool m_settingsFromTitle = false;
        bool m_pickAct = false;
        bool m_bigMap = false;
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
