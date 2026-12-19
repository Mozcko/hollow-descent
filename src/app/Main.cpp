// Hollow Descent: the playable view. The rules live in hd::Game (headless, tested); this file draws them with
// our own models – the dungeon of four strata, the heroes, the abyss's creatures, props and weapons – a
// third-person camera with lock-on, torches, a bonfire and the trapdoor's beacon, post-processing,
// synthesized sounds, the HUD with an Isaac-style minimap, and the menus (class select, relic choice,
// bonfire).
//
// Keyboard + mouse: WASD move, mouse look, LMB light (combo), RMB heavy, Shift block, Shift + LMB parry,
// Space roll, R flask, E interact, F swap weapon, I inventory, Q / MMB lock-on (flick to switch), M map,
// Esc pause.
// Gamepad: left stick move, right stick look, RB light, RT heavy, LB block, LB + RB parry, B roll, X flask, A
// interact, Y swap, R3 lock-on, D-pad up inventory, Back map, Start pause. Debug: HD_DEMO=1 plays by itself;
// HD_CAPTURE=file.png saves frame HD_CAPTURE_FRAME (default 90) and quits; HD_DEPTH=n starts on floor n;
// HD_CLASS=0..3 picks the class; HD_SEED=n the run; HD_WEAPON=0..10 the weapon; HD_ARMOR=0..2 a full set
// (leather, chain, plate; -1 none); HD_RACE=0..2 (human, elf, orc) and HD_FEMALE=1 the look; HD_SHOWCASE=1
// lines up every enemy in the boss room; HD_SCREEN=n opens a menu (Screen order); HD_UNLOCK=1 unlocks every
// class and act (not saved); HD_WINDOW=WxH sets the window size; HD_SOULS=n starts with n souls; HD_RELICS=n
// with n copies of every non-cursed relic.
#include "app/Actor.h"
#include "app/AnimLibrary.h"
#include "app/Kit.h"
#include "app/Music.h"
#include "app/Settings.h"
#include "game/Game.h"
#include "game/Lore.h"
#include "game/Progress.h"

#include <mge/core/math/OcclusionBuffer.h>
#include <mge/mge.h>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <sstream>
#include <string_view>
#include <unordered_map>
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
        Inventory,
        Dead,
        Victory,
        Prologue, // The story's opening, block by block (before the first run, or from the title)
        Shop      // A soul altar's or the Peddler's wares
    };

    // A health bar's "ghost": the recent damage, held for a moment and then drained toward the real value
    struct GhostBar {
        float ghost = 1.0f, last = 1.0f, hold = 0.0f;
        void update(float target, float dt) {
            if (target < last - 1e-4f) hold = 0.5f; // Fresh damage: show the chunk before draining it
            last = target;
            if (target >= ghost) {
                ghost = target;
                hold = 0.0f;
            } else if (hold > 0.0f) {
                hold -= dt;
            } else {
                ghost = std::max(target, ghost - dt * 0.7f);
            }
        }
    };
    const glm::vec4 kGhostColour{0.95f, 0.85f, 0.6f, 1.0f};
    // Hit flash: enemies go white, the hero red, for about 0.15 s
    constexpr float kFlashFade = 7.0f;      // Per second
    constexpr float kFlashStrength = 0.85f; // At the moment of the blow
    const glm::vec3 kPlayerFlash{1.0f, 0.3f, 0.25f};

    struct EnemyView {
        hd::Actor actor;
        float runTime = 0.0f;
        float idleOffset = 0.0f;
        int glintedAttack = -1;
        float flash = 0.0f;       // Hit flash, 1 → 0
        float lastHealth = -1.0f; // To notice the blows (the rules keep no hit timer)
        bool zombie = false;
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
    // A part of a clip played over an attack: its blow (impact) lands at the rules' hitStart
    struct Swing {
        int clip = -1;
        float start = 0.0f, impact = -1.0f,
              end = -1.0f; // Seconds in the clip (−1: the whole clip, stretched)
    };
    struct GripClips {
        int idle = -1, block = -1, riposte = -1, parry = -1;
        Swing heavy;
        int combo[3] = {-1, -1, -1};
    };
    struct HeroClips {
        int run, walkBack, strafeLeft, strafeRight, roll, hit, blockHit, drink, death, throwing;
    };

    std::string actName(int depth) {
        return std::string(hd::lore::stratumName(hd::actOf(depth)));
    }
    const char* romanAct(int act) {
        static const char* roman[hd::kActs] = {"I", "II", "III", "IV"};
        return roman[std::clamp(act, 0, hd::kActs - 1)];
    }
    const char* rarityName(hd::Rarity r) {
        switch (r) {
        case hd::Rarity::Common: return "common";
        case hd::Rarity::Rare: return "rare";
        case hd::Rarity::Cursed: return "CURSED";
        }
        return "";
    }
    // --- Placeholder characters (Quaternius, temporary: our own models replace them) ---

    using hd::Race;
    // The race's build on the shared rig: width (x, z) and height (y)
    glm::vec3 raceBuild(Race r) {
        switch (r) {
        case Race::Elf: return {0.94f, 1.04f, 0.94f};
        case Race::Orc: return {1.1f, 1.05f, 1.1f};
        default: return glm::vec3(1.0f);
        }
    }
    struct Appearance {
        Race race = Race::Human;
        bool female = false;
    };
    using WornArmor = std::array<hd::ArmorId, hd::kArmorSlotCount>; // Per slot (Count = nothing)
    std::string bodyModel(Race race, bool female) {
        static const char* names[] = {"human", "elf", "orc"};
        return std::string("body_") + names[std::size_t(race)] + (female ? "_female" : "_male");
    }
    // A class's clothes (assets/game/characters/clothes_<outfit>_<zone>.glb, made by
    // assets-src/custom/clothes_kit.py): zones body (torso, hips, arms), legs, feet, and the rogue's hood
    std::vector<std::string> outfitParts(hd::PlayerClass c) {
        switch (c) {
        case hd::PlayerClass::Knight: // The surcoat is worn over whatever armour
            return {"clothes_tunic_body", "clothes_tunic_legs", "clothes_tunic_feet",
                    "clothes_knight_surcoat"};
        case hd::PlayerClass::Rogue:
            return {"clothes_rogue_body", "clothes_rogue_legs", "clothes_rogue_feet", "clothes_rogue_hood"};
        case hd::PlayerClass::Mage: return {"clothes_robe_body", "clothes_robe_legs", "clothes_robe_feet"};
        case hd::PlayerClass::Barbarian: return {"clothes_barbarian_legs", "clothes_barbarian_feet"};
        default: return {};
        }
    }
    // The body segments under an armour piece: hidden, so wider bodies (female, orc) don't show through it
    std::vector<std::string_view> hiddenUnder(hd::ArmorId a) {
        switch (hd::armorDef(a).slot) {
        case hd::ArmorSlot::Helm:
            if (a == hd::ArmorId::PlateHelm) return {"seg_head"}; // Closed; caps and coifs show the face
            return {};
        case hd::ArmorSlot::Chest: return {"seg_torso"};
        case hd::ArmorSlot::Gauntlets: return {"seg_hand_l", "seg_hand_r"};
        case hd::ArmorSlot::Greaves:
            if (a == hd::ArmorId::LeatherBoots) return {"seg_foot_l", "seg_foot_r"};
            return {"seg_thigh_l", "seg_thigh_r", "seg_shin_l", "seg_shin_r", "seg_foot_l", "seg_foot_r"};
        default: return {};
        }
    }
    // The body segments a piece of clothing hides (assets-src/custom/body_base.py names them)
    std::vector<std::string_view> hiddenBy(const std::string& part) {
        auto ends = [&](std::string_view zone) {
            return part.size() >= zone.size() &&
                   part.compare(part.size() - zone.size(), zone.size(), zone) == 0;
        };
        if (ends("_body"))
            return {"seg_torso",      "seg_hips",      "seg_upperarm_l",
                    "seg_upperarm_r", "seg_forearm_l", "seg_forearm_r"};
        if (ends("_legs")) return {"seg_thigh_l", "seg_thigh_r", "seg_shin_l", "seg_shin_r"};
        if (ends("_feet")) return {"seg_foot_l", "seg_foot_r"};
        if (ends("_hood")) return {"seg_head"};
        return {};
    }
    // Grips on the universal rig's hands (T-pose: the hand's X is up, Y along the arm, Z forward). Weapons
    // point along their +Y with the grip at the origin
    mge::Transform rightGrip() {
        mge::Transform t;
        t.position = {-0.03f, 0.08f, 0.0f};
        t.rotation = glm::angleAxis(kPi * 0.5f, glm::vec3(1.0f, 0.0f, 0.0f));
        return t;
    }
    mge::Transform leftGrip() {
        mge::Transform t;
        t.position = {0.03f, 0.08f, 0.0f};
        t.rotation = glm::angleAxis(kPi * 0.5f, glm::vec3(1.0f, 0.0f, 0.0f));
        return t;
    }
    mge::Transform shieldGrip() {
        // The shield's face (+Z) on the back of the hand, its top (+Y) along the thumb
        mge::Transform t;
        t.position = {-0.07f, 0.03f, 0.0f};
        t.rotation = glm::quat_cast(glm::mat3(glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f),
                                              glm::vec3(-1.0f, 0.0f, 0.0f)));
        return t;
    }

    // How an enemy looks (placeholder bodies, outfit pieces and weapons)
    struct EnemyLook {
        std::string body;
        std::vector<std::string> parts;
        std::string right, left; // Weapon models by name ("" = none)
        bool shield = false;     // The left model is a shield
        bool zombie = false;     // Shambles (zombie clips)
    };
    EnemyLook lookFor(EnemyKind kind, std::size_t /*variant*/) {
        // The brood (assets/game/characters/crt_*.glb, made by assets-src/custom/creatures.py): natural
        // weapons only. The bosses are their elders (the rules scale them up)
        switch (kind) {
        case EnemyKind::Minion: return {"crt_crawler", {}, "", "", false, true}; // Shambles and claws
        case EnemyKind::Warrior: return {"crt_carapace", {}, "", "", false, false};
        case EnemyKind::Rogue: return {"crt_stalker", {}, "", "", false, false};
        case EnemyKind::Mage: return {"crt_echo", {}, "", "", false, false};
        case EnemyKind::Brute: return {"crt_shellback", {}, "", "", false, false};
        case EnemyKind::Hexer: return {"crt_matron", {}, "", "", false, false};
        case EnemyKind::Stalker: return {"crt_gilded", {}, "", "", false, false};
        case EnemyKind::Warden: return {"crt_warden", {}, "", "", false, false};
        default: return {"crt_crawler", {}, "", "", false, true};
        }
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
#ifndef NDEBUG
            MGE_LOG_WARN("Game",
                         "Debug build: several times slower; play the release preset (./build-release)");
#endif
            m_platform = getModule<mge::PlatformModule>();
            m_gpu = getModule<mge::GpuModule>();
            m_audio = getModule<mge::AudioModule>();
            if (!m_platform || !m_gpu) return false;
            useSourceAssetsIfNeeded();
            bindInput();
            m_bench = std::getenv("HD_BENCH") != nullptr;
            m_demo = std::getenv("HD_DEMO") != nullptr || m_bench;
            if (const char* capture = std::getenv("HD_CAPTURE")) m_capturePath = capture;
            if (const char* frame = std::getenv("HD_CAPTURE_FRAME")) m_captureFrame = std::atoi(frame);
            if (const char* depth = std::getenv("HD_DEPTH"))
                m_startDepth = std::clamp(std::atoi(depth), 1, hd::kFinalDepth);
            if (const char* race = std::getenv("HD_RACE"))
                m_look.race = Race(std::clamp(std::atoi(race), 0, 2));
            m_look.female = std::getenv("HD_FEMALE") != nullptr;
            if (const char* cls = std::getenv("HD_CLASS"))
                m_class = hd::PlayerClass(std::clamp(std::atoi(cls), 0, hd::kClassCount - 1));
            m_previewClass = m_class;
            m_showcase = std::getenv("HD_SHOWCASE") != nullptr;
            m_unlockAll = std::getenv("HD_UNLOCK") != nullptr;
            m_headless =
                m_showcase || m_demo || !m_capturePath.empty() || std::getenv("MGE_MAX_FRAMES") != nullptr;

            m_saveFile = mge::userDataPath("hollow-descent", "hollow-descent") / "progress.sav";
            if (!m_headless) hd::Progress::load(m_saveFile, m_progress);
            m_settingsFile = m_saveFile.parent_path() / "settings.cfg";
            if (!m_headless) m_settings.load(m_settingsFile);
            if (std::getenv("HD_WINDOW")) m_settings.resolution = {0, 0}; // The debug size wins
            if (m_audio) m_audio->setMasterVolume(m_settings.volume);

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
            mge::ShadowSettings shadows;
            shadows.enabled = true;
            shadows.maxDistance = 35.0f;
            m_shadows = std::make_unique<mge::ShadowMap>(device, shadows);
            if (!m_shadows->valid()) m_shadows.reset();
            applyGraphics();

            if (!m_anims.load()) return false;
            if (!m_kit.load(device)) {
                MGE_LOG_ERROR("HollowDescent", "Dungeon models missing (assets/game/env)");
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
            cameraConfig.sensitivity = m_settings.sensitivity;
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
                if (const char* screen = std::getenv("HD_SCREEN")) openScreen(std::atoi(screen));
            } else {
                m_screen = Screen::Title;
                m_platform->setCursorLocked(false);
            }
            return true;
        }

        void onFixedUpdate(float) override {
            const Timed timed(m_perf.logicAcc);
            if (!m_game) return;
            if (m_showcase) {
                if (!m_showcaseReady) setupShowcase();
                return; // Nothing moves: the models play their idle clips
            }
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
                    m_game->enemies()[std::size_t(m_lockedEnemy)].position - m_game->player().position();
                input.lockOn = true;
                input.lockYaw = std::atan2(to.x, to.z);
            }
            m_pending = {};
            const int depthBefore = m_game->depth();
            m_game->step(input);
            for (const hd::Event& e : m_game->events()) onEvent(e);
            m_game->events().clear();
            if (m_game->depth() != depthBefore) buildFloor();
            if (m_game->player().dead()) {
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

        // The act's exploring theme, the boss theme while a boss fights, silence after a boss or death
        void updateMusic() {
            if (!m_audio) return;
            mge::SongId want = m_songExplore[0];
            if (m_game && m_screen != Screen::Title && m_screen != Screen::ClassSelect &&
                m_screen != Screen::Prologue) {
                const hd::Game& g = *m_game;
                const auto act = std::size_t(std::clamp(hd::actOf(g.depth()), 0, hd::kActs - 1));
                want = m_songExplore[act];
                if (g.bossIndex() >= 0) {
                    const hd::Enemy& boss = g.enemies()[std::size_t(g.bossIndex())];
                    if (!boss.alive())
                        want = mge::kInvalidSong;
                    else if (g.bossFight())
                        want = m_songBoss[act];
                }
                if (g.player().dead() || g.outcome() == hd::RunOutcome::Victory) want = mge::kInvalidSong;
            }
            if (want == m_song) return;
            m_song = want;
            if (want == mge::kInvalidSong)
                m_audio->stopMusic(2.5f);
            else
                m_audio->playSong(want, 2.0f);
        }

        void onUpdate(float dt) override {
            const Timed timed(m_perf.updateAcc);
            m_clock += dt;
            updateMusic();
            if (m_platform->wasActionPressed("Pause")) {
                if (m_screen == Screen::Game)
                    m_screen = Screen::Pause;
                else if (m_screen == Screen::Pause || m_screen == Screen::Bonfire ||
                         m_screen == Screen::Forge || m_screen == Screen::Shop)
                    m_screen = Screen::Game;
                else if (m_screen == Screen::Settings)
                    m_screen = m_settingsFromTitle ? Screen::Title : Screen::Pause;
                else if (m_screen == Screen::ClassSelect)
                    m_screen = Screen::Title;
                else if (m_screen == Screen::Prologue)
                    endPrologue();
                else if (m_screen == Screen::Inventory)
                    m_screen = m_inventoryFrom;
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
                m_pending.item |= m_platform->wasActionPressed("Item");
                if (m_platform->wasActionPressed("LockOn")) toggleLockOn();
                if (m_platform->wasActionPressed("Map")) m_bigMap = !m_bigMap;
                if (m_platform->wasActionPressed("Inventory")) openInventory(Screen::Game);
            }
            updatePreview(dt);
            if (!m_game) {
                mge::TransformSystem::update(m_registry);
                return;
            }
            if (!m_showcase) updateLockOn(dt);

            mge::ThirdPersonCameraInput look;
            if (m_screen == Screen::Game) {
                const mge::Vec2f mouse = m_platform->input().mouseDelta();
                look.lookX = mouse.x + m_platform->axis("LookX") * 600.0f * dt;
                look.lookY = mouse.y + m_platform->axis("LookY") * 600.0f * dt;
                flickLockOn(mouse.x, m_platform->axis("LookX"), dt);
            }
            m_camera.config().sensitivity = m_settings.sensitivity;
            m_camera.config().invertY = m_settings.invertY;
            const bool paused =
                m_screen != Screen::Game && m_screen != Screen::Dead && m_screen != Screen::Victory;
            m_camera.update(paused ? 0.0f : dt, m_game->player().position(), look);

            const float simDt = paused ? 0.0f : dt;
            m_shake = std::max(0.0f, m_shake - dt * 3.0f);
            updateSlowMotion();
            m_playerGhost.update(m_game->player().health() / m_game->player().maxHealth(), dt);
            m_enemyGhosts.resize(m_game->enemies().size());
            for (std::size_t i = 0; i < m_enemyGhosts.size(); ++i) {
                const hd::Enemy& e = m_game->enemies()[i];
                m_enemyGhosts[i].update(e.alive() ? e.health / e.maxHealth : 0.0f, dt);
            }
            if (m_game->bossIndex() >= 0) {
                const hd::Enemy& boss = m_game->enemies()[std::size_t(m_game->bossIndex())];
                m_bossGhost.update(boss.health / boss.maxHealth, dt);
            }
            m_fade = std::max(0.0f, m_fade - dt * 1.2f);
            m_messageTimer = std::max(0.0f, m_messageTimer - dt);
            m_bannerTimer = std::max(0.0f, m_bannerTimer - dt);
            m_fire.update(simDt, m_game->dungeon().bonfire() + glm::vec3(0.0f, 0.2f, 0.0f));
            m_sparks.update(simDt);
            m_glint.update(simDt);
            m_dust.update(simDt);
            m_ring.update(simDt);
            for (const hd::Bolt& b : m_game->bolts()) {
                if (b.kind == hd::BoltKind::Magic) m_boltTrail.burst(2, b.position);
                if (b.kind == hd::BoltKind::Firebomb) m_embers.burst(1, b.position);
            }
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
            const glm::vec3 me = m_game->player().position();
            for (Torch& t : m_torches)
                if (glm::length(t.flame - me) < 26.0f) t.fire.update(simDt, t.flame);
            animate(simDt);
        }

        void onRender() override {
            const mge::GpuFrame* frame = m_gpu->frame();
            if (!frame) return;
            const auto start = std::chrono::steady_clock::now();
            renderTo(*frame->cmd, frame->swapchain, frame->width, frame->height);
            const auto end = std::chrono::steady_clock::now();
            m_perf.frame(std::chrono::duration<float, std::milli>(end - m_perf.lastFrame).count(),
                         std::chrono::duration<float, std::milli>(end - start).count(), frame->acquireMs);
            m_perf.lastFrame = end;
            if (m_bench && m_perf.frames % 120 == 0)
                MGE_LOG_INFO("Bench", "fps ", int(1000.0f / std::max(m_perf.frameMs, 0.01f)), "  frame ",
                             m_perf.frameMs, " ms (worst ", m_perf.worstMs, ")  render cpu ", m_perf.cpuMs,
                             " ms  wait ", m_perf.waitMs, " ms  update ", m_perf.updateMs, " (logic ",
                             m_perf.logicMs, ", animate ", m_perf.animateMs, ") ms  draws ", m_perf.draws,
                             " + shadow ", m_perf.shadowDraws, "  cull ", m_perf.cullMs, " ms  tris ",
                             m_perf.triangles, "  culled ", m_perf.culled, "/", m_perf.queued);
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
            if (const char* size = std::getenv("HD_WINDOW")) { // "WxH", to try the UI at other sizes
                int w = 0, h = 0;
                if (std::sscanf(size, "%dx%d", &w, &h) == 2 && w >= 320 && h >= 240) {
                    config.width = w;
                    config.height = h;
                }
            }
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
            actions.bind("Item", mge::Key::C);
            actions.bind("Item", mge::GamepadButton::DpadDown);
            actions.bind("Swap", mge::Key::F);
            actions.bind("Swap", mge::GamepadButton::North);
            actions.bind("LockOn", mge::Key::Q);
            actions.bind("LockOn", mge::MouseButton::Middle);
            actions.bind("LockOn", mge::GamepadButton::RightStick);
            actions.bind("Map", mge::Key::M);
            actions.bind("Map", mge::Key::Tab);
            actions.bind("Map", mge::GamepadButton::Back);
            actions.bind("Inventory", mge::Key::I);
            actions.bind("Inventory", mge::GamepadButton::DpadUp);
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
            for (int act = 0; act < hd::kActs; ++act) {
                m_songExplore[std::size_t(act)] = m_audio->addSong(hd::music::explore(act));
                m_songBoss[std::size_t(act)] = m_audio->addSong(hd::music::boss(act));
            }
            m_audio->setBusVolume(mge::AudioBus::Music, 0.55f);
            // Combat: our own takes (assets-src/custom/sfx_kit.py), else the synth presets
            m_sndSwing = loadTakes("swing", mge::sfx::mutate(mge::sfx::click(), 0.4f, 7));
            m_sndHit = loadTakes("hit", mge::sfx::hurt(3));
            m_sndPlayerHit = loadTakes("player_hit", mge::sfx::explosion(5));
            m_sndBlock = loadTakes("block", mge::sfx::mutate(mge::sfx::hurt(8), 0.5f, 2));
            m_sndParry = loadTakes("parry", mge::sfx::mutate(mge::sfx::coin(21), 0.3f, 6));
            m_sndCrit = loadTakes("crit", mge::sfx::mutate(mge::sfx::explosion(17), 0.3f, 2));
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
            m_playerGhost = {};
            m_slowTimer = 0.0f;
            m_playerFlash = 0.0f;
            m_playerLastHealth = -1.0f; // No previous health yet: the first frame is not a blow
            m_class = playerClass;
            std::uint32_t seed = m_progress.nextRunSeed();
            if (const char* forced = std::getenv("HD_SEED"))
                seed = std::uint32_t(std::strtoul(forced, nullptr, 10));
            ++m_progress.runs;
            saveProgress();
            m_game = std::make_unique<hd::Game>(seed, hd::RunConfig{playerClass, startAct, m_look.race});
            if (const char* weapon = std::getenv("HD_WEAPON"))
                m_game->giveWeapon(hd::WeaponId(std::clamp(std::atoi(weapon), 0, hd::kWeaponCount - 1)));
            if (const char* set =
                    std::getenv("HD_ARMOR")) // Every slot from one set (0 leather .. 2 plate; -1 none)
                for (int s = 0; s < hd::kArmorSlotCount; ++s)
                    m_game->setArmor(hd::ArmorSlot(s),
                                     std::atoi(set) < 0
                                         ? hd::ArmorId::Count
                                         : hd::armorPiece(hd::ArmorSlot(s), std::min(std::atoi(set), 2)));
            if (const char* souls = std::getenv("HD_SOULS")) m_game->setSouls(std::atoi(souls));
            if (const char* items = std::getenv("HD_ITEMS")) // n of every consumable
                for (int i = 0; i < hd::kConsumableCount; ++i)
                    m_game->giveConsumable(hd::Consumable(i), std::atoi(items));
            if (const char* relics = std::getenv("HD_RELICS")) // n copies of every relic but the cursed ones
                for (int i = 0; i < hd::kRelicCount; ++i)
                    for (int n = 0; n < std::atoi(relics); ++n)
                        if (hd::relicInfo(hd::Relic(i)).rarity != hd::Rarity::Cursed)
                            m_game->giveRelic(hd::Relic(i)); // Debug
            m_deathTimer = 0.0f;
            m_victoryTimer = 0.0f;
            m_lockedEnemy = -1;
            m_camera.clearLockOn();
            respawnPlayer();
            buildFloor();
            m_screen = Screen::Game;
            m_platform->setCursorLocked(!m_headless);
        }

        // The hero of a class wearing `armor`: the chosen race and body, the worn pieces
        // (assets/game/characters/armor_<piece>.glb) over what is left of the class's clothes, and the body
        // segments under both hidden
        void spawnHero(hd::Actor& actor, hd::PlayerClass playerClass, const Appearance& look,
                       const WornArmor& armor) {
            auto worn = [&](hd::ArmorSlot s) { return armor[std::size_t(s)] != hd::ArmorId::Count; };
            // Boots in the greaves slot cover only the feet; the robe's skirt is worn over any leg armour
            const bool bootsOnly = armor[std::size_t(hd::ArmorSlot::Greaves)] == hd::ArmorId::LeatherBoots;
            // The clothes a worn piece covers make way for the armour
            auto covered = [&](const std::string& part) {
                auto has = [&](const char* word) { return part.find(word) != std::string::npos; };
                if (has("_hood")) return worn(hd::ArmorSlot::Helm);
                if (has("_body")) return worn(hd::ArmorSlot::Chest);
                if (has("_legs")) return worn(hd::ArmorSlot::Greaves) && !bootsOnly && !has("_robe_");
                if (has("_feet")) return worn(hd::ArmorSlot::Greaves);
                return false;
            };
            std::vector<std::string> parts;
            std::vector<std::string_view> hidden;
            bool hooded = false;
            for (const std::string& part : outfitParts(playerClass)) {
                if (covered(part)) continue;
                parts.push_back(part);
                for (const std::string_view seg : hiddenBy(part)) hidden.push_back(seg);
                hooded |= part.find("_hood") != std::string::npos;
            }
            for (int s = 0; s < hd::kArmorSlotCount; ++s)
                if (hd::ArmorSlot(s) != hd::ArmorSlot::Shield && worn(hd::ArmorSlot(s))) {
                    parts.push_back(armorModel(armor[std::size_t(s)]));
                    for (const std::string_view seg : hiddenUnder(armor[std::size_t(s)]))
                        hidden.push_back(seg);
                }
            std::string hair;
            if (look.race == Race::Human && !worn(hd::ArmorSlot::Helm) && !hooded)
                hair = look.female                                 ? "hair_long"
                       : playerClass == hd::PlayerClass::Barbarian ? "hair_braid"
                                                                   : "hair_short";
            spawnHumanoid(actor, bodyModel(look.race, look.female), parts, hair, hidden);
        }
        // armor_<name>.glb: "Leather Cap" -> armor_leather_cap
        static std::string armorModel(hd::ArmorId a) {
            std::string name = "armor_" + std::string(hd::armorDef(a).name);
            std::transform(name.begin(), name.end(), name.begin(),
                           [](unsigned char c) { return c == ' ' ? '_' : char(std::tolower(c)); });
            return name;
        }
        WornArmor wornArmor() const {
            WornArmor out{};
            for (int s = 0; s < hd::kArmorSlotCount; ++s)
                out[std::size_t(s)] = m_game->player().armor(hd::ArmorSlot(s));
            return out;
        }
        // The hero as the rules have it now (again when the armour changes)
        void respawnPlayer() {
            for (hd::Attachment& a : m_playerGear) hd::Actor::detach(m_registry, a);
            m_playerGear.clear();
            m_player.destroy(m_registry);
            m_gearArmor = wornArmor();
            spawnHero(m_player, m_game->player().playerClass(), m_look, m_gearArmor);
            const hd::Actor& p = m_player;
            m_heroClips = {p.clip("Jog_Fwd_Loop"),      p.clip("Walk_Loop"), p.clip("Jog_Fwd_Loop"),
                           p.clip("Jog_Fwd_Loop"),      p.clip("Roll"),      p.clip("Hit_Chest"),
                           p.clip("Idle_Shield_Break"), p.clip("Consume"),   p.clip("Death01"),
                           p.clip("OverhandThrow")};
            m_gearWeapon = hd::WeaponId::Count;
        }

        // A weapon in the right hand, and a second one or the shield in the left
        void attachGear(hd::Actor& actor, hd::WeaponId weapon, hd::ArmorId shield,
                        std::vector<hd::Attachment>& out) {
            out.push_back(actor.attach(m_registry, weaponModel(weapon), "hand_r", rightGrip()));
            if (hd::weaponDef(weapon).grip == hd::Grip::Dual)
                out.push_back(actor.attach(m_registry, weaponModel(weapon), "hand_l", leftGrip()));
            else if (shield != hd::ArmorId::Count)
                out.push_back(
                    actor.attach(m_registry, m_kit.placeholder(shieldModel(shield)), "hand_l", shieldGrip()));
        }
        static std::string pieceModel(hd::ArmorId a) {
            return hd::armorDef(a).slot == hd::ArmorSlot::Shield ? shieldModel(a) : armorModel(a);
        }
        static const char* shieldModel(hd::ArmorId a) {
            switch (a) {
            case hd::ArmorId::WoodenShield: return "wpn_shield_wooden";
            case hd::ArmorId::TowerShield: return "wpn_shield_tower";
            default: return "wpn_shield"; // The kite shield
            }
        }

        // A body on the universal rig, its outfit pieces and hair as layers, the shared animations
        void spawnHumanoid(hd::Actor& actor, const std::string& body, const std::vector<std::string>& parts,
                           const std::string& hair = "", const std::vector<std::string_view>& hidden = {}) {
            const mge::GpuModel& model = m_kit.placeholder(body);
            const std::vector<mge::AnimationClip>* clips =
                model.skins.empty() ? nullptr : &m_anims.clipsFor(model.skins[0].skeleton);
            actor.spawn(m_registry, model, clips, hidden);
            for (const std::string& part : parts)
                if (m_kit.hasPlaceholder(part)) actor.addLayer(m_registry, m_kit.placeholder(part));
            if (!hair.empty() && m_kit.hasPlaceholder(hair))
                actor.addLayer(m_registry, m_kit.placeholder(hair));
        }

        // Our own weapon models: assets/game/weapons/wpn_<name>.glb (e.g. wpn_sword, wpn_greataxe)
        static std::string ownWeapon(hd::WeaponId w) {
            std::string name = "wpn_" + std::string(hd::weaponDef(w).name);
            std::transform(name.begin(), name.end(), name.begin(),
                           [](unsigned char c) { return char(std::tolower(c)); });
            return name;
        }
        const mge::GpuModel& weaponModel(hd::WeaponId w) const { return m_kit.placeholder(ownWeapon(w)); }

        // HD_SHOWCASE: every enemy kind twice (both looks) in a row in the boss room, facing the player
        void setupShowcase() {
            m_showcaseReady = true;
            const glm::vec3 centre = m_game->dungeon().trapdoor();
            m_game->setPlayer(centre + glm::vec3(0.0f, 0.0f, -3.2f), 0.0f);
            m_game->clearEnemies();
            for (int i = 0; i < hd::kEnemyKindCount; ++i)
                for (int copy = 0; copy < 2; ++copy) {
                    const int n = i * 2 + copy;
                    const float x = (float(n % 8) - 3.5f) * 1.7f;
                    const float z = n < 8 ? 1.0f : 4.5f;
                    m_game->addEnemy(EnemyKind(i), centre + glm::vec3(x, 0.0f, z), kPi);
                }
            for (EnemyView& v : m_enemyViews) v.actor.destroy(m_registry);
            m_enemyViews.clear();
            for (std::size_t i = 0; i < m_game->enemies().size(); ++i) addEnemyView();
            m_camera.snap(m_game->player().position());
            m_camera.setLockOnTarget(centre + glm::vec3(0.0f, 1.2f, 2.5f));
        }

        void saveProgress() {
            if (!m_headless) m_progress.save(m_saveFile);
        }

        // Weapons in the hero's hands follow the rules' weapon slot
        void refreshPlayerGear() {
            if (wornArmor() != m_gearArmor) respawnPlayer();
            if (m_gearWeapon == m_game->player().weapon() && m_gearShield == m_game->player().canBlock())
                return;
            m_gearWeapon = m_game->player().weapon();
            m_gearShield = m_game->player().canBlock();
            for (hd::Attachment& a : m_playerGear) hd::Actor::detach(m_registry, a);
            m_playerGear.clear();
            attachGear(m_player, m_gearWeapon,
                       m_game->player().canBlock() ? m_game->player().armor(hd::ArmorSlot::Shield)
                                                   : hd::ArmorId::Count,
                       m_playerGear);
            const hd::WeaponDef& w = hd::weaponDef(m_gearWeapon);
            // Clips for this grip (Universal Animation Library)
            const hd::Actor& p = m_player;
            const int idle = p.clip("Idle_Loop");
            auto clipOr = [&](const char* name) {
                const int c = p.clip(name);
                return c >= 0 ? c : idle;
            };
            GripClips g;
            g.idle = clipOr("Sword_Idle");
            g.block = m_game->player().canBlock() ? clipOr("Idle_Shield_Loop") : clipOr("Sword_Block");
            g.combo[0] = clipOr("Sword_Regular_A");
            g.combo[1] = clipOr("Sword_Regular_B");
            g.combo[2] = clipOr("Sword_Regular_C");
            // One heavy overhead blow (the blow at 0.42 s), not the four-swing Sword_Heavy_Combo squeezed
            // into it
            g.heavy = {clipOr("Sword_Attack"), 0.0f, 0.42f, 1.0f};
            g.riposte = clipOr("Sword_Dash");
            g.parry = clipOr("HD_Parry");
            if (w.grip == hd::Grip::Dual) {
                g.combo[0] = clipOr("Melee_Hook");
                g.combo[1] = clipOr("Sword_Regular_B");
                g.combo[2] = clipOr("Sword_Regular_C");
                g.heavy = {clipOr("Sword_Regular_Combo"), 1.1f, 1.54f, 2.1f}; // Its last, lunging stab
            } else if (w.grip == hd::Grip::Magic) {
                g.idle = clipOr("Spell_Simple_Idle_Loop");
                g.combo[0] = g.combo[1] = g.combo[2] = clipOr("Spell_Simple_Shoot");
                g.heavy = {clipOr(w.magicHeavy == hd::MagicHeavy::Nova ? "Spell_Simple_Enter"
                                                                       : "Spell_Simple_Shoot")};
            }
            m_gripClips = g;
        }

        void clearFloor() {
            for (const mge::Entity e : m_floorEntities)
                if (m_registry.valid(e)) m_registry.destroy(e);
            m_floorEntities.clear();
            for (EnemyView& v : m_enemyViews) v.actor.destroy(m_registry);
            m_enemyViews.clear();
            m_enemyGhosts.clear();
            m_bossGhost = {};
            for (hd::Actor& a : m_chestActors) a.destroy(m_registry);
            m_chestActors.clear();
            m_chestCoins.clear();
            m_merchant.destroy(m_registry);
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
            buildOccluders();
            const hd::Dungeon& d = m_game->dungeon();
            const int act = hd::actOf(d.depth());
            int banner = 0;
            for (const hd::Piece& piece : d.pieces()) {
                if (piece.kind == hd::PieceKind::Candles)
                    place(m_kit.placeholder("prop_candles"), piece.position, piece.yaw, 1.6f);
                else if (const mge::GpuModel* model = m_kit.piece(piece.kind, act))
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
            place(m_kit.bonfire(), d.bonfire() + glm::vec3(0.0f, 0.15f, 0.0f), 0.6f, 0.8f);
            // The trapdoor: a shut grate until the boss falls
            m_grateClosed =
                place(m_kit.grate(false, act), d.trapdoor() + glm::vec3(0.0f, 0.01f, 0.0f), 0.0f)[0];
            m_grateOpen = place(m_kit.grate(true, act), d.trapdoor() + glm::vec3(0.0f, -6.0f, 0.0f), 0.0f)[0];
            for (const hd::Gate& g : d.gates())
                m_gates.push_back(place(m_kit.gate(act), g.position + glm::vec3(0, -4.2f, 0), g.yaw)[0]);
            for (const hd::SpikeTrap& t : d.traps()) {
                const std::vector<mge::Entity> placed = place(m_kit.spikes(act), t.center, 0.0f);
                m_spikes.push_back(nodeEntity(m_kit.spikes(act), placed, "spikes"));
            }
            // Barrels and crates (own models at the placeholders' size, scaled to the props' collision boxes)
            for (const hd::BreakableSpawn& b : d.breakables()) {
                const bool barrel = b.kind == hd::BreakableKind::Barrel;
                m_props.push_back(place(m_kit.placeholder(barrel ? "prop_barrel" : "prop_crate"), b.position,
                                        b.yaw, barrel ? 1.8f : 1.4f));
            }
            // Chests open with their own animation (the golden one is bigger and full of coins)
            m_chestActors.clear();
            m_chestActors.resize(m_game->chests().size());
            m_chestOpenTime.assign(m_game->chests().size(), 0.0f);
            for (std::size_t i = 0; i < m_game->chests().size(); ++i) {
                const hd::Chest& c = m_game->chests()[i];
                m_chestCoins.push_back({});
                if (c.kind == hd::ChestKind::Shrine) continue;
                const bool golden =
                    c.kind == hd::ChestKind::Golden && m_kit.hasPlaceholder("prop_chest_gold");
                m_chestActors[i].spawn(m_registry,
                                       m_kit.placeholder(golden ? "prop_chest_gold" : "prop_chest"));
                if (c.kind == hd::ChestKind::Golden)
                    m_chestCoins.back() = place(m_kit.placeholder("prop_coin_pile"),
                                                c.position + glm::vec3(1.1f, 0.0f, 0.4f), c.yaw, 1.4f)[0];
            }
            // The Peddler: a hooded old quartermaster in his travelling clothes
            if (m_game->dungeon().hasMerchant()) {
                std::vector<std::string> parts{"clothes_tunic_body", "clothes_tunic_legs",
                                               "clothes_tunic_feet", "clothes_rogue_hood"};
                std::vector<std::string_view> hidden;
                for (const std::string& part : parts)
                    for (const std::string_view seg : hiddenBy(part)) hidden.push_back(seg);
                spawnHumanoid(m_merchant, bodyModel(Race::Human, false), parts, "", hidden);
                m_merchantYaw = 0.0f;
            }
            for (std::size_t i = 0; i < m_game->enemies().size(); ++i) addEnemyView();
            for (const hd::FloorItem& it : m_game->items())
                m_itemViews.push_back(place(m_kit.item(it.kind), it.position, 0.0f)[0]);
            m_lockedEnemy = -1;
            m_camera.clearLockOn();
            m_camera.snap(m_game->player().position());
            m_fade = 1.0f;
            showBanner("Depth " + std::to_string(d.depth()), actName(d.depth()),
                       std::string(hd::lore::epitaph(d.depth())));
            m_progress.onDepthReached(d.depth());
            saveProgress();
            refreshPlayerGear();
            MGE_LOG_INFO("HollowDescent", "Depth ", d.depth(), " (seed ", m_game->runSeed(), ")\n",
                         d.toString());
        }

        void addEnemyView() {
            const hd::Enemy& e = m_game->enemies()[m_enemyViews.size()];
            EnemyView v;
            const std::size_t index = m_enemyViews.size();
            const EnemyLook look = lookFor(
                e.kind, m_showcase ? index : std::size_t(mge::hash2i(int(index), m_game->depth(), 77u)));
            spawnHumanoid(v.actor, look.body, look.parts);
            v.zombie = look.zombie;
            if (!look.right.empty())
                v.actor.attach(m_registry, m_kit.placeholder(look.right), "hand_r", rightGrip());
            if (!look.left.empty())
                v.actor.attach(m_registry, m_kit.placeholder(look.left), "hand_l",
                               look.shield ? shieldGrip() : leftGrip());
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

        int attackClip(const hd::Actor& actor, const hd::Enemy& e, bool zombie) const {
            auto clipOr = [&](const char* name) {
                const int c = actor.clip(name);
                return c >= 0 ? c : actor.clip("Sword_Regular_A");
            };
            switch (e.ability) {
            case Ability::Bolt:
            case Ability::Volley: return clipOr("Spell_Simple_Shoot");
            case Ability::Summon: return clipOr("Spell_Simple_Enter");
            case Ability::Slam: return clipOr("Sword_Heavy_Combo");
            case Ability::Dash: return clipOr("Sword_Dash");
            case Ability::Melee: break;
            }
            if (zombie) return clipOr("Zombie_Scratch");
            switch (e.kind) {
            case EnemyKind::Rogue:
            case EnemyKind::Stalker: return clipOr("Melee_Hook");
            case EnemyKind::Warrior:
            case EnemyKind::Warden: return clipOr("Sword_Regular_B");
            default: return clipOr("Sword_Regular_A");
            }
        }

        // --- Events ---

        void showMessage(const std::string& text, float seconds = 3.5f) {
            m_message = text;
            m_messageTimer = seconds;
        }
        void showBanner(const std::string& title, const std::string& subtitle,
                        const std::string& epitaph = "") {
            m_bannerTitle = title;
            m_bannerSubtitle = subtitle;
            m_bannerEpitaph = epitaph;
            m_bannerTimer = epitaph.empty() ? 3.0f : 5.0f;
        }

        void startPrologue(Screen then) {
            m_prologueBlock = 0;
            m_prologueStart = m_clock;
            m_prologueThen = then;
            m_screen = Screen::Prologue;
        }
        void endPrologue() {
            m_screen = m_prologueThen;
            if (m_screen == Screen::ClassSelect) m_pickAct = false;
        }

        // Slows the world for `seconds` of real time (the strongest request wins while one is running)
        void slowMotion(float scale, float seconds) {
            if (m_slowTimer <= 0.0f || scale <= m_slowScale) m_slowScale = scale;
            m_slowTimer = std::max(m_slowTimer, seconds);
        }

        void updateSlowMotion() {
            m_slowTimer = std::max(0.0f, m_slowTimer - time().unscaledDelta());
            // Ease back to full speed over the last 0.15 s
            const float ease = std::clamp(m_slowTimer / 0.15f, 0.0f, 1.0f);
            const bool paused =
                m_screen != Screen::Game && m_screen != Screen::Dead && m_screen != Screen::Victory;
            time().setTimeScale(paused || m_slowTimer <= 0.0f ? 1.0f : 1.0f + (m_slowScale - 1.0f) * ease);
        }

        // A progress bar with the recent damage shown in kGhostColour behind the fill
        void ghostBar(float fraction, float ghost, const std::string& overlay, const glm::vec4& colour) {
            m_ui.progressBar(ghost, {}, kGhostColour);
            const mge::ui::Rect r = m_ui.lastRect();
            m_ui.drawRect({r.pos, {r.size.x * std::clamp(fraction, 0.0f, 1.0f), r.size.y}}, colour);
            if (overlay.empty()) return;
            const glm::vec2 size{mge::ui::lineWidth(m_ui.font(), overlay, m_ui.textScale()),
                                 m_ui.lineHeight()};
            m_ui.drawText(glm::round(r.center() - size * 0.5f), overlay, glm::vec4(1.0f));
        }

        // An enemy's floating bar with its ghost
        void ghostHealthBar(const glm::vec2& centre, float fraction, float ghost, const glm::vec2& size,
                            const glm::vec4& colour) {
            m_ui.healthBar(centre, ghost, size, kGhostColour);
            m_ui.healthBar(centre, fraction, size, colour);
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
                slowMotion(0.3f, 0.35f);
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
                slowMotion(0.2f, 1.4f);
                m_restFlash = 1.0f;
                showBanner(e.value >= hd::kFinalDepth ? "THE HOLLOW HEART IS STILL" : "BOSS FELLED",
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
            case EventKind::ConsumableTaken: {
                const auto c = hd::Consumable(e.value);
                showMessage(std::string(hd::consumableInfo(c).name) + " (" +
                                std::to_string(m_game->player().consumables(c)) + ")  [C] to use",
                            1.8f);
                play(m_sndRest, 0.3f);
                break;
            }
            case EventKind::ConsumableUsed:
                if (hd::consumableInfo(hd::Consumable(e.value)).thrown)
                    play(m_sndSwing, 0.4f);
                else
                    play(m_sndDrink, 0.5f);
                break;
            case EventKind::NoConsumable: showMessage("No consumable at hand", 1.2f); break;
            case EventKind::FlaskEmpty:
                showMessage(m_game->player().maxFlasks() == 0 ? "The Pact forbids flasks" : "No flasks left",
                            1.5f);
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
            case EventKind::WeaponSwapped: {
                const auto w = hd::WeaponId(e.value);
                const bool inHand = m_game->player().weapon() == w || m_game->player().otherWeapon() == w;
                showMessage(std::string(hd::weaponDef(w).name) + (inHand ? "" : "  -  to the bag [I]"), 1.8f);
                play(m_sndClick, 0.5f);
                break;
            }
            case EventKind::ArmorTaken:
                showMessage(std::string(hd::armorDef(hd::ArmorId(e.value)).name) + "  -  to the bag [I]",
                            2.0f);
                play(m_sndClick, 0.5f);
                break;
            case EventKind::GearChanged: play(m_sndClick, 0.4f); break;
            case EventKind::PoiseHeld: m_sparks.burst(6, e.position + glm::vec3(0.0f, 1.3f, 0.0f)); break;
            case EventKind::NeedBoss: showMessage("Sealed while the boss lives", 2.0f); break;
            case EventKind::ShopOpened:
                play(m_sndClick, 0.5f);
                openShop(hd::Shop(e.value));
                if (!m_demo) {
                    m_screen = Screen::Shop;
                    m_platform->setCursorLocked(false);
                }
                break;
            case EventKind::Bought:
                play(m_sndRest, 0.4f);
                if (m_shop == hd::Shop::Merchant) {
                    m_shopLine = std::string(hd::lore::kPeddlerThanks);
                    m_merchantNod = 1.0f;
                }
                break;
            case EventKind::ForgeOpened:
                play(m_sndClick, 0.5f);
                if (!m_demo) {
                    m_screen = Screen::Forge;
                    m_platform->setCursorLocked(false);
                }
                break;
            case EventKind::WeaponUpgraded:
                play(m_sndBoom, 0.4f);
                m_sparks.burst(40,
                               e.position + glm::vec3(0.0f, 1.0f, 0.0f)); // The anvil, or the hero (a chest)
                showMessage(std::string(m_game->player().weaponDef().name) + " +" + std::to_string(e.value),
                            1.5f);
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
                slowMotion(0.25f, 1.2f);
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
        // One of a sound's takes, never the same one twice in a row
        void play(const std::vector<mge::SampleId>& takes, float gain) {
            if (takes.empty()) return;
            std::size_t pick = std::size_t(m_clock * 977.0f) % takes.size();
            if (takes.size() > 1 && takes[pick] == m_lastTake) pick = (pick + 1) % takes.size();
            m_lastTake = takes[pick];
            play(takes[pick], gain);
        }
        // assets/game/sfx/sfx_<name>_<n>.wav (n = 1, 2, ...), or the synth preset when there are none
        std::vector<mge::SampleId> loadTakes(const std::string& name, const mge::SfxParams& fallback) {
            std::vector<mge::SampleId> takes;
            for (int n = 1;; ++n) {
                const std::filesystem::path file =
                    mge::assetPath("game/sfx/sfx_" + name + "_" + std::to_string(n) + ".wav");
                std::error_code error;
                if (!std::filesystem::is_regular_file(file, error)) break;
                if (const mge::SampleId id = m_audio->loadWav(file); id != mge::kInvalidSample)
                    takes.push_back(id);
            }
            if (takes.empty()) takes.push_back(m_audio->addSfx(fallback));
            return takes;
        }

        // An enemy the hero can see: no wall between them
        bool visible(const hd::Enemy& e) const {
            return m_game->dungeon().lineOfSight(m_game->player().position(), e.position);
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
                    if (m_game->enemies()[i].alive() && visible(m_game->enemies()[i])) {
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

        // While locked on, a flick of the mouse (or the right stick) to one side moves the lock to the
        // nearest enemy on that side. Slow drift is forgotten; a short cooldown stops one flick from skipping
        // several
        void flickLockOn(float mouseX, float stickX, float dt) {
            m_flickCooldown = std::max(0.0f, m_flickCooldown - dt);
            m_flickMouse *= std::exp(-dt * 12.0f); // Only the last ~0.1 s of movement counts
            if (m_lockedEnemy < 0) {
                m_flickMouse = 0.0f;
                m_stickFlicked = false;
                return;
            }
            m_flickMouse += mouseX;
            int direction = 0;
            if (std::abs(m_flickMouse) > 90.0f) direction = m_flickMouse > 0.0f ? 1 : -1;
            const bool stick = std::abs(stickX) > 0.7f;
            if (stick && !m_stickFlicked) direction = stickX > 0.0f ? 1 : -1;
            m_stickFlicked = stick || (m_stickFlicked && std::abs(stickX) > 0.3f);
            if (direction == 0 || m_flickCooldown > 0.0f) return;
            m_flickMouse = 0.0f;
            m_flickCooldown = 0.25f;

            std::vector<glm::vec3> positions;
            std::vector<int> indices;
            std::size_t current = std::size_t(-1);
            for (std::size_t i = 0; i < m_game->enemies().size(); ++i) {
                const hd::Enemy& e = m_game->enemies()[i];
                if (!e.alive() || (int(i) != m_lockedEnemy && !visible(e))) continue;
                if (int(i) == m_lockedEnemy) current = positions.size();
                positions.push_back(e.position);
                indices.push_back(int(i));
            }
            const glm::vec3 forward = m_camera.forward();
            const glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f)));
            if (auto next = mge::switchLockOnTarget(m_camera.position(), forward, right, positions, current,
                                                    direction, 22.0f)) {
                m_lockedEnemy = indices[*next];
                play(m_sndClick, 0.3f);
            }
        }

        void updateLockOn(float dt) {
            if (m_lockedEnemy < 0) return;
            if (std::size_t(m_lockedEnemy) >= m_game->enemies().size()) {
                m_lockedEnemy = -1;
                m_camera.clearLockOn();
                return;
            }
            const hd::Enemy& enemy = m_game->enemies()[std::size_t(m_lockedEnemy)];
            // A target hidden behind a wall for a moment keeps the lock; for longer, it lets go
            m_lockHidden = visible(enemy) ? 0.0f : m_lockHidden + dt;
            if (!enemy.alive() || m_game->player().dead() || m_lockHidden > 1.0f ||
                glm::distance(enemy.position, m_game->player().position()) > 22.0f) {
                m_lockHidden = 0.0f;
                m_lockedEnemy = -1;
                m_camera.clearLockOn();
            } else {
                const float scale = m_game->rules.stats(enemy.kind).scale;
                m_camera.setLockOnTarget(enemy.position + glm::vec3(0.0f, 1.3f * scale, 0.0f));
            }
        }

        // HD_SCREEN: opens a menu over the run, for captures of the UI
        // HD_UNLOCK: every class and starting act, for testing (the save keeps its real unlocks)
        int actsUnlocked() const { return m_unlockAll ? hd::kStartingActs : m_progress.actsUnlocked; }

        void openScreen(int screen) {
            const auto s = Screen(std::clamp(screen, 0, int(Screen::Shop)));
            if (s == Screen::Shop) { // The floor's altar, or else its Peddler
                const hd::Dungeon& d = m_game->dungeon();
                if (!d.hasAltar() && !d.hasMerchant()) return;
                openShop(d.hasAltar() ? hd::Shop::Altar : hd::Shop::Merchant);
                m_game->setPlayer(d.hasAltar() ? d.altar() : d.merchant() + glm::vec3(0.0f, 0.0f, 1.4f),
                                  glm::pi<float>());
                m_camera.snap(m_game->player().position());
            }
            if (s == Screen::Relic) {
                if (m_game->chests().empty()) return;
                m_game->setPlayer(m_game->chests()[0].position + glm::vec3(1.2f, 0.0f, 0.0f), 0.0f);
                hd::Input open;
                open.interact = true;
                m_game->step(open);
                m_game->events().clear();
                if (!m_game->choosingRelic()) return;
                m_camera.snap(m_game->player().position());
            }
            m_screen = s;
        }

        void openRelicChoice() {
            if (m_demo) {
                m_game->chooseRelic(0);
                return;
            }
            m_screen = Screen::Relic;
            m_platform->setCursorLocked(false);
        }

        // HD_DEMO: fight the nearest creature, open chests, head for the boss and the trapdoor
        hd::Input demoInput() {
            hd::Input input;
            ++m_demoTick;
            const glm::vec3 me = m_game->player().position();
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
                // Parry (block + light) a blow about to land
                const hd::Enemy& e = m_game->enemies()[std::size_t(nearest)];
                const float left = m_game->windupTime(e) - e.timer;
                if (e.state == hd::EnemyState::Windup && left > 0.08f && left < 0.2f &&
                    m_game->player().canParry()) {
                    input.block = true;
                    input.light = true;
                    input.heavy = false;
                }
            } else if (glm::length(to) > 0.2f) {
                input.move = glm::normalize(glm::vec2(to.x, to.z));
            }
            input.flask =
                m_game->player().health() < m_game->player().maxHealth() * 0.35f && m_demoTick % 60 == 0;
            const auto interaction = m_game->interaction();
            input.interact = (interaction == hd::Game::Interaction::Chest ||
                              interaction == hd::Game::Interaction::Descend) &&
                             m_demoTick % 30 == 0;
            return input;
        }

        // --- Animation ---

        void animate(float dt) {
            const Timed timed(m_perf.animateAcc);
            refreshPlayerGear();
            const hd::Rules& rules = m_game->rules;
            const hd::PlayerRules& pr = rules.player;
            const glm::vec3 position = m_game->player().position();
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
            const float t = m_game->player().actionTime();
            switch (m_game->player().action()) {
            case PlayerAction::Move:
                if (speed > 0.6f) {
                    int clip = c.run;
                    const float yaw = m_game->player().yaw();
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
                    p.play(m_game->player().blocking() ? g.block : g.idle, m_clock, true, 0.2f);
                }
                break;
            case PlayerAction::Roll: normalized(c.roll, t, pr.rollTime); break;
            case PlayerAction::LightAttack:
                normalized(g.combo[std::clamp(m_game->player().comboStep(), 0, 2)], t,
                           m_game->player().currentAttack().time);
                break;
            case PlayerAction::HeavyAttack: {
                const hd::AttackDef& a = m_game->player().currentAttack();
                const Swing& s = g.heavy;
                if (s.impact < 0.0f) {
                    normalized(s.clip, t, a.time);
                } else {
                    // Windup up to the blow at the rules' hitStart, then the follow-through to the end
                    const float clipTime =
                        t < a.hitStart
                            ? s.start + (s.impact - s.start) * (t / a.hitStart)
                            : s.impact + (s.end - s.impact) *
                                             std::min(1.0f, (t - a.hitStart) / (a.time - a.hitStart));
                    p.play(s.clip, clipTime, false, 0.08f);
                }
                break;
            }
            case PlayerAction::Parry: normalized(g.parry, t, pr.parryTime); break;
            case PlayerAction::Riposte: normalized(g.riposte, t, pr.riposteTime); break;
            case PlayerAction::Hit: normalized(c.hit, t, pr.hitStunTime); break;
            case PlayerAction::GuardBreak: normalized(c.blockHit, t, pr.guardBreakTime * 0.6f); break;
            case PlayerAction::Flask: normalized(c.drink, t, pr.flaskTime); break;
            case PlayerAction::UseItem: normalized(c.drink, t, m_game->rules.items.useTime); break;
            case PlayerAction::Throw: normalized(c.throwing, t, m_game->rules.items.throwTime); break;
            case PlayerAction::Dead: p.play(c.death, m_deathTimer, false, 0.1f); break;
            }
            if (m_game->player().health() < m_playerLastHealth) m_playerFlash = 1.0f;
            m_playerLastHealth = m_game->player().health();
            m_playerFlash = std::max(0.0f, m_playerFlash - dt * kFlashFade);
            p.setFlash(m_registry, glm::vec4(kPlayerFlash, kFlashStrength * m_playerFlash));
            p.update(m_registry, dt, position, m_game->player().yaw(), raceBuild(m_game->player().race()));

            while (m_enemyViews.size() < m_game->enemies().size()) addEnemyView(); // Summoned minions
            for (std::size_t i = 0; i < m_enemyViews.size(); ++i) {
                const hd::Enemy& e = m_game->enemies()[i];
                const hd::EnemyStats& stats = rules.stats(e.kind);
                EnemyView& v = m_enemyViews[i];
                hd::Actor& a = v.actor;
                if (e.health < v.lastHealth) v.flash = 1.0f;
                v.lastHealth = e.health;
                v.flash = std::max(0.0f, v.flash - dt * kFlashFade);
                a.setFlash(m_registry, glm::vec4(1.0f, 1.0f, 1.0f, kFlashStrength * v.flash));
                const int attack = attackClip(a, e, v.zombie);
                const float d = a.duration(attack);
                const bool dash = e.ability == Ability::Dash;
                const float h = dash ? 0.3f : 0.45f; // Where the blow lands in the attack clip
                auto segment = [&](float duration, float from, float to) {
                    const float k = std::clamp(e.timer / std::max(duration, 1e-4f), 0.0f, 1.0f);
                    a.play(attack, (from + (to - from) * k) * d, false, 0.12f);
                };
                auto named = [&](const char* clip) { return a.clip(clip); };
                switch (e.state) {
                case EnemyState::Idle:
                    a.play(named(v.zombie ? "Zombie_Idle_Loop" : "Idle_Loop"), m_clock + v.idleOffset, true,
                           0.3f);
                    break;
                case EnemyState::Notice:
                    a.play(named(v.zombie ? "Zombie_Idle_Loop" : "Sword_Idle"), m_clock, true, 0.15f);
                    break;
                case EnemyState::Wander:
                case EnemyState::Return:
                    v.runTime += dt;
                    a.play(named(v.zombie ? "Zombie_Walk_Fwd_Loop" : "Walk_Loop"), v.runTime, true, 0.25f);
                    break;
                case EnemyState::Chase:
                    v.runTime += dt * std::clamp(stats.speed / 3.5f, 0.7f, 1.2f);
                    a.play(named(v.zombie ? "Zombie_Walk_Fwd_Loop" : "Jog_Fwd_Loop"), v.runTime, true, 0.2f);
                    break;
                case EnemyState::Retreat:
                    v.runTime += dt;
                    a.play(named("Walk_Loop"), v.runTime, true, 0.2f);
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
                    a.play(named("Hit_Knockback"),
                           std::clamp(e.timer / stats.stagger, 0.0f, 1.0f) *
                               a.duration(named("Hit_Knockback")),
                           false, 0.08f);
                    break;
                case EnemyState::Parried:
                    a.play(named("Idle_Shield_Break"),
                           std::min(e.timer * 0.4f, a.duration(named("Idle_Shield_Break")) * 0.6f), false,
                           0.08f);
                    break;
                case EnemyState::Dead: a.play(named("Death01"), e.timer, false, 0.1f); break;
                }
                a.update(m_registry, dt, e.position, e.yaw, stats.scale);
                if (v.aura) {
                    if (!e.alive() && v.auraEmitter.emitting()) v.auraEmitter.stop();
                    v.auraEmitter.update(dt, e.position + glm::vec3(0.0f, 0.8f, 0.0f));
                }
            }
            const hd::Dungeon& dungeon = m_game->dungeon();
            const float k = std::min(1.0f, dt * 6.0f);
            (void)k;
            // Chests: closed, then their opening animation
            for (std::size_t i = 0; i < m_chestActors.size() && i < m_game->chests().size(); ++i) {
                const hd::Chest& chest = m_game->chests()[i];
                hd::Actor& actor = m_chestActors[i];
                if (!actor.valid()) continue;
                if (chest.opened) m_chestOpenTime[i] += dt;
                actor.play(actor.clip(chest.opened ? "Chest_Open" : "Chest_Closed"), m_chestOpenTime[i],
                           false, 0.0f);
                actor.update(m_registry, dt, chest.position, chest.yaw,
                             chest.kind == hd::ChestKind::Golden ? 1.45f : 1.25f);
            }
            // The Peddler waits with folded arms, turns to whoever comes near, talks while you shop, nods on
            // a sale
            if (m_merchant.valid()) {
                const glm::vec3 at = dungeon.merchant();
                const glm::vec3 to = m_game->player().position() - at;
                const bool near = glm::length(glm::vec2(to.x, to.z)) < 7.0f;
                const float want = near ? std::atan2(to.x, to.z) : 0.0f;
                float turn = std::remainder(want - m_merchantYaw, glm::two_pi<float>());
                m_merchantYaw += turn * std::min(1.0f, dt * 4.0f);
                m_merchantNod = std::max(0.0f, m_merchantNod - dt);
                const bool talking = m_screen == Screen::Shop && m_shop == hd::Shop::Merchant;
                if (m_merchantNod > 0.0f && m_merchant.clip("Yes") >= 0)
                    m_merchant.play(m_merchant.clip("Yes"), 1.0f - m_merchantNod, false);
                else
                    m_merchant.play(m_merchant.clip(talking ? "Idle_Talking_Loop" : "Idle_FoldArms_Loop"),
                                    m_clock, true);
                m_merchant.update(m_registry, dt, at, m_merchantYaw);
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
                        view.entities = place(weaponModel(shown), w.position, 0.0f);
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
            static const glm::vec3 sun[hd::kActs] = {
                {0.32f, 0.36f, 0.5f}, {0.25f, 0.4f, 0.38f}, {0.45f, 0.25f, 0.22f}, {0.5f, 0.4f, 0.18f}};
            static const glm::vec3 fog[hd::kActs] = {{0.02f, 0.02f, 0.035f},
                                                     {0.015f, 0.03f, 0.03f},
                                                     {0.035f, 0.012f, 0.012f},
                                                     {0.03f, 0.022f, 0.006f}};
            l.sunColor = sun[act];
            l.skyAmbient = glm::vec3(0.2f, 0.21f, 0.28f);
            l.groundAmbient = glm::vec3(0.1f, 0.08f, 0.07f);
            l.fog = true;
            l.fogColor = fog[act];
            l.fogStart = 10.0f;
            l.fogEnd = 38.0f;
            return l;
        }

        // --- Class select preview: the hero as the class, race and body chosen, turning on a stage far below
        // the dungeon (nothing of a floor is in view) ---

        static constexpr glm::vec3 kPreviewSpot{0.0f, -500.0f, 0.0f};

        void updatePreview(float dt) {
            const bool show = m_screen == Screen::ClassSelect && !m_pickAct;
            const PreviewKey key{show ? int(m_previewClass) : -1, m_look.race, m_look.female};
            if (!(key == m_previewKey)) {
                m_preview.destroy(m_registry);
                m_previewKey = key;
                if (key.playerClass >= 0) {
                    const hd::ClassDef& def = hd::classDef(m_previewClass);
                    std::vector<hd::Attachment> gear; // Destroyed with the actor
                    spawnHero(m_preview, m_previewClass, m_look, def.armor);
                    attachGear(m_preview, def.weapon,
                               hd::weaponDef(def.weapon).grip == hd::Grip::OneHanded
                                   ? def.armor[std::size_t(hd::ArmorSlot::Shield)]
                                   : hd::ArmorId::Count,
                               gear);
                }
            }
            if (key.playerClass < 0) return;
            const bool magic = hd::weaponDef(hd::classDef(m_previewClass).weapon).grip == hd::Grip::Magic;
            int idle = m_preview.clip(magic ? "Spell_Simple_Idle_Loop" : "Sword_Idle");
            if (idle < 0) idle = m_preview.clip("Idle_Loop");
            m_preview.play(idle, m_clock, true, 0.2f);
            m_preview.update(m_registry, dt, kPreviewSpot, std::sin(m_clock * 0.4f) * 0.9f,
                             raceBuild(m_look.race));
        }

        void renderPreview(mge::CommandBuffer& cmd, SDL_GPUTexture* target, std::uint32_t width,
                           std::uint32_t height) {
            SDL_GPUTexture* scene = target;
            std::uint32_t sceneW = width, sceneH = height;
            if (m_post) {
                scene = m_post->beginScene(width, height);
                if (!scene) return;
                sceneW = m_post->sceneWidth();
                sceneH = m_post->sceneHeight();
            }
            const float aspect = float(sceneW) / float(sceneH > 0 ? sceneH : 1);
            // The camera looks left of the hero, so it stands on the right of the screen beside the menu
            const glm::vec3 eye = kPreviewSpot + glm::vec3(0.0f, 1.25f, 4.6f);
            const glm::vec3 at = kPreviewSpot + glm::vec3(-1.25f, 0.95f, 0.0f);
            const glm::mat4 view = glm::lookAt(eye, at, glm::vec3(0.0f, 1.0f, 0.0f));
            const glm::mat4 viewProj = glm::perspectiveRH_ZO(glm::radians(40.0f), aspect, 0.1f, 30.0f) * view;

            mge::Lighting light;
            light.sunDirection = glm::normalize(glm::vec3(-0.5f, -0.8f, -0.6f));
            light.sunColor = glm::vec3(0.75f, 0.68f, 0.6f);
            light.skyAmbient = glm::vec3(0.3f, 0.31f, 0.38f);
            light.groundAmbient = glm::vec3(0.12f, 0.1f, 0.09f);
            light.fog = false;
            m_renderer->setLighting(light);
            m_renderer->setShadows(nullptr);
            m_renderer->setLocalLights({mge::LocalLight::point(kPreviewSpot + glm::vec3(1.6f, 1.6f, 1.2f),
                                                               {1.0f, 0.6f, 0.3f}, 1.4f, 6.0f)});
            const bool skinned = mge::prepareSkinnedModels(m_registry, *m_palette);
            m_queue.clear();
            mge::enqueueModelEntities(m_registry, m_queue);
            m_queue.sort(eye, glm::normalize(at - eye));
            m_instances->clear();
            const std::vector<mge::InstanceBatch> batches =
                mge::batchQueue(m_queue, m_instances->instances());
            m_instances->upload();
            if (m_renderer->begin(cmd, scene, sceneW, sceneH, glm::vec4(0.025f, 0.022f, 0.03f, 1.0f))) {
                m_renderer->setCamera(viewProj, eye);
                m_renderer->submit(batches, *m_instances);
                if (skinned) mge::drawSkinnedModels(m_registry, *m_renderer, *m_palette);
                m_renderer->end();
            }
            if (m_post) m_post->apply(cmd, target, m_clock);
            drawUi(cmd, target, width, height, viewProj, false);
        }

        void renderTo(mge::CommandBuffer& cmd, SDL_GPUTexture* target, std::uint32_t width,
                      std::uint32_t height) {
            if (m_previewKey.playerClass >= 0) {
                renderPreview(cmd, target, width, height);
                return;
            }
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
            if (m_shake > 0.0f && m_settings.cameraShake > 0.0f) {
                const float s = m_shake * m_shake * 0.08f * m_settings.cameraShake;
                camTransform.position +=
                    glm::vec3(std::sin(m_clock * 71.0f), std::sin(m_clock * 53.0f), 0.0f) * s;
            }
            const float fovY = glm::radians(m_settings.fieldOfView);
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

            const hd::Dungeon& dungeon = m_game->dungeon();
            const glm::vec3 bonfire = dungeon.bonfire();
            if (m_shadows && m_settings.shadows) {
                const mge::ShadowCascades cascades = mge::computeShadowCascades(
                    view, fovY, aspect, 0.1f, light.sunDirection, m_shadows->settings());
                m_perf.shadowDraws = 0;
                m_shadows->render(cmd, cascades, [&](mge::ShadowPass& pass) {
                    pass.submit(m_queue);
                    pass.draw(m_bonfireMesh, glm::translate(glm::mat4(1.0f), bonfire));
                    if (skinned) mge::drawSkinnedModels(m_registry, pass, *m_palette);
                    m_perf.shadowDraws += pass.drawCalls();
                });
                m_renderer->setShadows(m_shadows.get());
            } else {
                m_renderer->setShadows(nullptr);
            }

            // Culling, after the shadows (something out of view can still cast into it): what the camera
            // can't see, or what stands behind the walls, is never drawn
            m_perf.queued = m_queue.size();
            m_perf.culled = cullHidden(viewProj, eye);
            m_instances->clear();
            const std::vector<mge::InstanceBatch> batches =
                mge::batchQueue(m_queue, m_instances->instances());
            m_instances->upload();

            // Lights: bonfire, the nearest torches, a faint lantern, bolts, fire, and the trapdoor's beacon
            const glm::vec3 me = m_game->player().position();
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
            if (m_game->dungeon().hasAltar()) // Its basin of soul-fire
                lights.push_back(
                    mge::LocalLight::point(m_game->dungeon().altar() + glm::vec3(0.0f, 1.6f, -1.5f),
                                           glm::vec3(0.45f, 0.75f, 1.0f), 1.6f, 6.0f));
            for (const hd::Bolt& b : m_game->bolts())
                if (b.kind != hd::BoltKind::Knife)
                    lights.push_back(mge::LocalLight::point(
                        b.position, b.fromPlayer ? glm::vec3(1.0f, 0.6f, 0.2f) : glm::vec3(0.6f, 0.4f, 1.0f),
                        b.kind == hd::BoltKind::Firebomb ? 0.9f : 1.5f, 4.0f));
            if (m_showcase) {
                const glm::vec3 c = dungeon.trapdoor();
                lights.push_back(mge::LocalLight::point(c + glm::vec3(-4.0f, 3.0f, -1.0f),
                                                        {1.0f, 0.95f, 0.85f}, 1.0f, 12.0f));
                lights.push_back(mge::LocalLight::point(c + glm::vec3(4.0f, 3.0f, -1.0f),
                                                        {1.0f, 0.95f, 0.85f}, 1.0f, 12.0f));
            }
            m_renderer->setLocalLights(lights);
            m_restFlash = std::max(0.0f, m_restFlash - 0.02f);

            if (m_renderer->begin(cmd, scene, sceneW, sceneH, glm::vec4(light.fogColor, 1.0f))) {
                m_renderer->setCamera(viewProj, eye);
                m_renderer->submit(batches, *m_instances);
                m_renderer->draw(m_bonfireMesh, glm::translate(glm::mat4(1.0f), bonfire));
                for (const hd::Bolt& b : m_game->bolts()) {
                    if (b.kind == hd::BoltKind::Magic) {
                        m_renderer->draw(b.fromPlayer ? m_playerBoltMesh : m_boltMesh,
                                         glm::translate(glm::mat4(1.0f), b.position));
                        continue;
                    }
                    // Thrown: the knife points along its flight and spins on it; the bomb tumbles
                    const glm::vec3 dir = glm::normalize(b.velocity);
                    glm::mat4 m = glm::translate(glm::mat4(1.0f), b.position);
                    const glm::vec3 up(0.0f, 1.0f, 0.0f);
                    const glm::vec3 axis = glm::cross(up, dir);
                    if (glm::length(axis) > 1e-4f)
                        m = glm::rotate(m, std::acos(glm::clamp(glm::dot(up, dir), -1.0f, 1.0f)),
                                        glm::normalize(axis));
                    m = glm::rotate(m, m_clock * (b.kind == hd::BoltKind::Knife ? 30.0f : 9.0f), up);
                    const hd::Consumable c = b.kind == hd::BoltKind::Knife ? hd::Consumable::ThrowingKnife
                                                                           : hd::Consumable::Firebomb;
                    drawModel(m_kit.consumable(c), glm::scale(m, glm::vec3(1.4f)));
                }
                drawAltarWares();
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
                for (const hd::ArmorPickup& a : m_game->armorPickups()) {
                    if (a.taken) continue;
                    const float bob = 0.1f * std::sin(m_clock * 2.0f + a.position.x);
                    drawPickup(m_kit.placeholder(pieceModel(a.armor)),
                               glm::rotate(
                                   glm::translate(glm::mat4(1.0f), a.position + glm::vec3(0, 0.55f + bob, 0)),
                                   m_clock * 1.2f, glm::vec3(0, 1, 0)));
                }
                if (m_screen == Screen::Relic && m_game->choosingRelic()) drawRelicChoice(view, me);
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
                m_perf.draws = m_renderer->stats().totalDrawCalls();
                m_perf.triangles = m_renderer->stats().totalTriangles();
            }
            if (m_post) m_post->apply(cmd, target, m_clock);
            drawUi(cmd, target, width, height, viewProj, false);
        }

        // --- UI ---

        void drawUi(mge::CommandBuffer& cmd, SDL_GPUTexture* target, std::uint32_t width,
                    std::uint32_t height, const glm::mat4& viewProj, bool titleOnly) {
            const glm::vec2 screen{float(width), float(height)};
            // The UI follows the window: 1 at 1280 x 720, times the player's "UI size"
            m_uiScreen = screen;
            m_uiScale = std::clamp(std::min(screen.x / 1280.0f, screen.y / 720.0f), 0.5f, 3.0f) *
                        kUiSizes[std::size_t(m_settings.uiSize)].scale;
            m_ui.setScale(m_uiScale);
            const bool menu = m_screen != Screen::Game;
            m_ui.begin(screen, menu ? mge::ui::uiInputFrom(m_platform->input()) : mge::ui::UiInput{});
            const bool inRun = m_game && !titleOnly && m_screen != Screen::ClassSelect &&
                               m_screen != Screen::Inventory && m_screen != Screen::Prologue;
            if (inRun) hud(viewProj, screen);
            switch (m_screen) {
            case Screen::Title: titleMenu(); break;
            case Screen::ClassSelect: classMenu(); break;
            case Screen::Pause: pauseMenu(); break;
            case Screen::Settings: settingsMenu(); break;
            case Screen::Bonfire: bonfireMenu(); break;
            case Screen::Relic: relicMenu(); break;
            case Screen::Forge: forgeMenu(); break;
            case Screen::Shop: shopMenu(); break;
            case Screen::Inventory: inventoryMenu(); break;
            case Screen::Dead: deathMenu(); break;
            case Screen::Victory: victoryMenu(); break;
            case Screen::Prologue: prologueMenu(); break;
            case Screen::Game: break;
            }
            if (m_settings.performance > 0) perfOverlay();
            m_ui.end();
            m_ui2d->begin(width, height, 1);
            if (titleOnly) m_ui2d->rect({0, 0}, screen, {0.02f, 0.02f, 0.03f, 1.0f});
            if (inRun) minimap(screen);
            if (m_fade > 0.0f) m_ui2d->rect({0, 0}, screen, {0, 0, 0, std::min(1.0f, m_fade)});
            if (m_game && m_bannerTimer > 0.0f && m_screen == Screen::Game) {
                const float a = std::min(1.0f, m_bannerTimer);
                const float band = px(m_bannerEpitaph.empty() ? 80.0f : 130.0f);
                m_ui2d->rect({0, screen.y * 0.22f - px(16.0f)}, {screen.x, band}, {0, 0, 0, 0.55f * a});
                centeredText(screen, m_bannerTitle, screen.y * 0.22f, 4.0f, {0.9f, 0.8f, 0.6f, a});
                if (!m_bannerSubtitle.empty())
                    centeredText(screen, m_bannerSubtitle, screen.y * 0.22f + px(44.0f), 2.0f,
                                 {0.8f, 0.75f, 0.7f, a});
                // The floor's epitaph fades in after the name
                const float e = std::clamp((5.0f - m_bannerTimer) / 0.8f, 0.0f, 1.0f) * a;
                float y = screen.y * 0.22f + px(76.0f);
                for (const std::string& line : wrapLines(m_bannerEpitaph, screen.x * 0.8f, px(2.0f))) {
                    centeredText(screen, line, y, 2.0f, {0.65f, 0.62f, 0.6f, e});
                    y += px(22.0f);
                }
            }
            if (m_screen == Screen::Prologue) {
                m_ui2d->rect({0, 0}, screen, {0.01f, 0.01f, 0.015f, 1.0f});
                const float a = std::clamp((m_clock - m_prologueStart) / 1.2f, 0.0f, 1.0f);
                const std::vector<std::string> lines =
                    wrapLines(std::string(hd::lore::kPrologue[std::size_t(m_prologueBlock)]),
                              std::min(screen.x * 0.8f, px(1100.0f)), px(2.5f));
                float y = screen.y * 0.42f - float(lines.size()) * px(15.0f);
                for (const std::string& line : lines) {
                    centeredText(screen, line, y, 2.5f, {0.85f, 0.8f, 0.7f, a});
                    y += px(30.0f);
                }
            }
            if (m_game && m_game->player().dead())
                bigText(screen, "YOU DIED", {0.75f, 0.1f, 0.08f}, m_deathTimer / 1.5f);
            if (m_game && m_game->outcome() == hd::RunOutcome::Victory)
                bigText(screen, "LIGHT RETURNS", {0.95f, 0.8f, 0.4f}, m_victoryTimer / 1.5f);
            if (titleOnly || m_screen == Screen::Title || (m_screen == Screen::ClassSelect && m_pickAct))
                centeredText(screen, "HOLLOW DESCENT", screen.y * 0.12f, 7.0f, {0.85f, 0.75f, 0.55f, 1.0f});
            mge::drawUi(*m_ui2d, m_ui.drawList());
            m_ui2d->flush(cmd, target);
        }

        // Text centred on the screen; `scale` is for 1280 x 720 (the UI scale applies, capped to the width)
        void centeredText(const glm::vec2& screen, const std::string& text, float y, float scale,
                          const glm::vec4& color) {
            scale = std::min(scale * m_uiScale, screen.x * 0.95f / std::max(1.0f, float(text.size()) * 8.0f));
            m_ui2d->text({screen.x * 0.5f - float(text.size()) * 4.0f * scale, y}, text, color, scale);
        }

        // Splits text into lines that fit `width` pixels with the built-in font at `scale` (8 px glyphs)
        static std::vector<std::string> wrapLines(const std::string& text, float width, float scale) {
            const std::size_t perLine = std::max<std::size_t>(8, std::size_t(width / (8.0f * scale)));
            std::vector<std::string> lines;
            std::string line, word;
            std::istringstream words(text);
            while (words >> word) {
                if (!line.empty() && line.size() + 1 + word.size() > perLine) {
                    lines.push_back(line);
                    line.clear();
                }
                line += (line.empty() ? "" : " ") + word;
            }
            if (!line.empty()) lines.push_back(line);
            return lines;
        }

        void bigText(const glm::vec2& screen, const std::string& text, const glm::vec3& color, float alpha) {
            const float a = std::clamp(alpha, 0.0f, 1.0f);
            m_ui2d->rect({0, screen.y * 0.4f}, {screen.x, screen.y * 0.2f}, {0, 0, 0, 0.7f * a});
            centeredText(screen, text, screen.y * 0.5f - px(24.0f), 6.0f, glm::vec4(color, a));
        }

        // Isaac-style map: the rooms you have seen, the boss room always (so you know where to go)
        void minimap(const glm::vec2& screen) {
            const hd::Dungeon& d = m_game->dungeon();
            // The big map fills most of the screen; the corner one scales with the UI
            const float fitCell =
                std::min((screen.x * 0.9f) / float(d.width()), (screen.y * 0.8f) / float(d.height()));
            const float cell = m_bigMap ? std::min(px(30.0f), fitCell) : px(9.0f);
            const glm::vec2 size(float(d.width()) * cell, float(d.height()) * cell);
            const glm::vec2 origin =
                m_bigMap ? (screen - size) * 0.5f : glm::vec2(screen.x - size.x - px(16.0f), px(16.0f));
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
                        case hd::RoomType::Altar: color = {0.4f, 0.75f, 0.95f, 0.9f}; break;
                        case hd::RoomType::Merchant: color = {0.85f, 0.65f, 0.3f, 0.9f}; break;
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
            marker(m_game->player().position(), {1.0f, 1.0f, 1.0f, 1.0f}, cell * 0.55f);
            if (m_bigMap)
                centeredText(screen, "Orange bonfire  Gold treasure  Purple shrine  Red boss  Blue way down",
                             origin.y + size.y + px(12.0f), 1.5f, {0.8f, 0.8f, 0.8f, 1.0f});
        }

        void hud(const glm::mat4& viewProj, const glm::vec2& screen) {
            const hd::Game& g = *m_game;
            for (std::size_t i = 0; i < g.enemies().size(); ++i) {
                const hd::Enemy& e = g.enemies()[i];
                if (!e.alive() || hd::isBoss(e.kind)) continue;
                if (!g.dungeon().lineOfSight(g.player().position(), e.position))
                    continue; // Not through walls
                const float scale = g.rules.stats(e.kind).scale;
                const bool locked = int(i) == m_lockedEnemy;
                if (e.health < e.maxHealth || locked || e.elite != hd::Elite::None)
                    if (auto p = mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 2.6f * scale, 0),
                                                        screen))
                        ghostHealthBar(*p, e.health / e.maxHealth,
                                       i < m_enemyGhosts.size() ? m_enemyGhosts[i].ghost : 0.0f,
                                       {px(64), px(6)},
                                       e.elite != hd::Elite::None ? glm::vec4(0.95f, 0.65f, 0.1f, 1.0f)
                                                                  : glm::vec4(0.85f, 0.2f, 0.2f, 1.0f));
                if (e.state == EnemyState::Parried)
                    if (auto p = mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 2.9f * scale, 0),
                                                        screen))
                        m_ui.healthBar(*p, 1.0f, {px(16), px(16)}, {1.0f, 0.9f, 0.3f, 0.9f});
            }
            if (m_lockedEnemy >= 0 && std::size_t(m_lockedEnemy) < g.enemies().size()) {
                const hd::Enemy& e = g.enemies()[std::size_t(m_lockedEnemy)];
                const float scale = g.rules.stats(e.kind).scale;
                if (auto p =
                        mge::ui::worldToScreen(viewProj, e.position + glm::vec3(0, 1.3f * scale, 0), screen))
                    m_ui.healthBar(*p, 1.0f, {px(8), px(8)}, {1.0f, 1.0f, 1.0f, 0.9f});
            }

            beginMenu("bars", mge::ui::Anchor::TopLeft, {380, 0}, mge::ui::Axis::Column, {16, 16});
            ghostBar(g.player().health() / g.player().maxHealth(), m_playerGhost.ghost,
                     "HP " + std::to_string(int(std::ceil(g.player().health()))),
                     {0.75f, 0.15f, 0.12f, 1.0f});
            m_ui.progressBar(g.player().stamina() / g.player().maxStamina(), "STAMINA",
                             {0.25f, 0.7f, 0.3f, 1.0f});
            // Short lines that wrap: the panel is narrow and class names, depths and flasks vary in length
            mge::ui::TextOptions wrap;
            wrap.wrap = true;
            m_ui.label(std::string(g.player().classDef().name) + "   Depth " + std::to_string(g.depth()),
                       wrap);
            m_ui.label("Flasks " + std::to_string(g.player().flasks()) + "/" +
                           std::to_string(g.player().maxFlasks()),
                       wrap);
            auto level = [](int l) { return l > 0 ? " +" + std::to_string(l) : std::string(); };
            std::string weapons = std::string(g.player().weaponDef().name) + level(g.player().weaponLevel());
            if (g.player().otherWeapon() != hd::WeaponId::Count)
                weapons += "   [F] " + std::string(hd::weaponDef(g.player().otherWeapon()).name) +
                           level(g.player().otherWeaponLevel());
            m_ui.label(weapons, wrap);
            // The consumable on the button, and what is running
            if (const hd::Consumable c = g.player().selectedConsumable(); c != hd::Consumable::Count)
                m_ui.label("[C] " + std::string(hd::consumableInfo(c).name) + " x" +
                               std::to_string(g.player().consumables(c)),
                           wrap);
            std::string effects;
            auto effect = [&](const char* name, float left) {
                if (left > 0.0f)
                    effects += std::string(effects.empty() ? "" : "  ") + name + " " +
                               std::to_string(int(std::ceil(left))) + "s";
            };
            effect("Oil", g.player().oilLeft());
            effect("Ward", g.player().wardLeft());
            effect("Draught", g.player().draughtLeft());
            if (g.player().soulLure()) effects += std::string(effects.empty() ? "" : "  ") + "Lure";
            if (!effects.empty()) m_ui.label(effects, wrap);
            // The relics, count first (a long name is cut at its end); a long list ends in "+N more"
            const std::vector<hd::Relic> relics = g.player().relics();
            constexpr std::size_t kHudRelics = 10;
            for (std::size_t k = 0; k < relics.size() && k < kHudRelics; ++k) {
                const hd::RelicInfo info = hd::relicInfo(relics[k]);
                const int copies = g.player().relicCopies(relics[k]);
                m_ui.label(std::string(info.rarity == hd::Rarity::Cursed ? "! " : "* ") +
                               (copies > 1 ? std::to_string(copies) + "x " : std::string()) +
                               std::string(info.name),
                           wrap);
            }
            if (relics.size() > kHudRelics)
                m_ui.label("  +" + std::to_string(relics.size() - kHudRelics) + " more", wrap);
            endMenu();

            beginMenu("souls", mge::ui::Anchor::BottomRight, {200, 0});
            mge::ui::TextOptions right;
            right.align = mge::ui::Align::Right;
            m_ui.label("Souls " + amount(g.player().souls()), right);
            endMenu();

            if (g.bossIndex() >= 0 && g.bossFight()) {
                const hd::Enemy& boss = g.enemies()[std::size_t(g.bossIndex())];
                beginMenu("boss", mge::ui::Anchor::Bottom, {640, 0}, mge::ui::Axis::Column, {0, -48});
                m_ui.label(std::string(g.rules.stats(boss.kind).name));
                ghostBar(boss.health / boss.maxHealth, m_bossGhost.ghost, {}, {0.7f, 0.12f, 0.1f, 1.0f});
                endMenu();
            }

            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            center.wrap = true;
            if (m_screen == Screen::Game && !g.player().dead()) {
                std::string prompt;
                switch (g.interaction()) {
                case hd::Game::Interaction::Chest: prompt = "E / A: open"; break;
                case hd::Game::Interaction::Weapon:
                    for (const hd::WeaponPickup& w : g.weaponPickups())
                        if (!w.taken && glm::distance(w.position, g.player().position()) < 2.0f)
                            prompt = "E / A: take the " + std::string(hd::weaponDef(w.weapon).name);
                    break;
                case hd::Game::Interaction::Armor:
                    for (const hd::ArmorPickup& a : g.armorPickups())
                        if (!a.taken && glm::distance(a.position, g.player().position()) < 2.0f)
                            prompt = "E / A: take the " + std::string(hd::armorDef(a.armor).name);
                    break;
                case hd::Game::Interaction::Forge: prompt = "E / A: the forge"; break;
                case hd::Game::Interaction::Altar: prompt = "E / A: the soul altar"; break;
                case hd::Game::Interaction::Merchant: prompt = "E / A: talk to the Peddler"; break;
                case hd::Game::Interaction::Bonfire:
                    prompt = g.restedHere() ? "E / A: the bonfire (level up)" : "E / A: rest at the bonfire";
                    break;
                case hd::Game::Interaction::Descend:
                    prompt = "E / A: descend to depth " + std::to_string(g.depth() + 1);
                    break;
                case hd::Game::Interaction::None: break;
                }
                if (!prompt.empty()) {
                    beginMenu("prompt", mge::ui::Anchor::Bottom, {560, 0}, mge::ui::Axis::Column, {0, -130});
                    m_ui.label(prompt, center);
                    endMenu();
                }
            }
            if (m_messageTimer > 0.0f) {
                beginMenu("message", mge::ui::Anchor::Top, {760, 0}, mge::ui::Axis::Column, {0, 150});
                m_ui.label(m_message, center);
                endMenu();
            }
        }

        // Logical pixels (laid out for 1280 x 720) to screen pixels
        float px(float v) const { return v * m_uiScale; }

        // A panel sized for 1280 x 720, scaled with the window; when its content is taller than the screen it
        // shrinks (measured the frame before) until it fits, so its last button never ends up off screen
        void beginMenu(std::string_view id, mge::ui::Anchor anchor, glm::vec2 size,
                       mge::ui::Axis axis = mge::ui::Axis::Column, glm::vec2 offset = glm::vec2(0.0f)) {
            m_menuId = std::string(id);
            const auto it = m_panelFit.find(m_menuId);
            m_menuFit = it == m_panelFit.end() ? 1.0f : it->second;
            const float scale = m_uiScale * m_menuFit;
            m_menuOffset = 2.0f * std::abs(offset.y) * scale; // A centred panel moved down needs it twice
            m_ui.setScale(scale);
            size *= scale;
            size.x = std::min(size.x, m_uiScreen.x - 2.0f * kUiMargin);
            m_ui.beginPanel(id, anchor, size, axis, offset * scale);
            m_ui.spacer(0.0f);
            m_menuTop = m_ui.lastRect().pos.y;
        }
        void endMenu() {
            m_ui.spacer(0.0f);
            const float content = m_ui.lastRect().pos.y - m_menuTop;
            m_ui.endPanel();
            const float scale = m_uiScale * m_menuFit;
            const float needed = content + 2.0f * m_ui.style().padding * scale + m_menuOffset;
            const float natural = needed / std::max(m_menuFit, 0.01f); // Its height at full size
            const float available = m_uiScreen.y - 2.0f * kUiMargin;
            m_panelFit[m_menuId] = std::clamp(available / std::max(natural, 1.0f), 0.35f, 1.0f);
            m_ui.setScale(m_uiScale);
        }
        // A setting picked from a list: its name, then < value >; returns true when it changed
        bool stepper(const char* label, int& index, const std::vector<std::string>& names) {
            const int count = int(names.size());
            const int before = index;
            m_ui.pushId(label);
            m_ui.beginRow();
            m_ui.nextSize(mge::ui::Size::percent(0.38f), mge::ui::Size::autoSize());
            m_ui.label(label);
            m_ui.nextSize(mge::ui::Size::percent(0.12f), mge::ui::Size::autoSize());
            if (m_ui.button("<") && count > 0) index = (index + count - 1) % count;
            m_ui.nextSize(mge::ui::Size::percent(0.38f), mge::ui::Size::autoSize());
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.label(count > 0 ? names[std::size_t(std::clamp(index, 0, count - 1))] : std::string(),
                       center);
            if (m_ui.button(">") && count > 0) index = (index + 1) % count;
            m_ui.endLayout();
            m_ui.popId();
            return index != before;
        }

        // Common window sizes that fit, title bar included, in the usable area of the window's monitor
        std::vector<glm::ivec2> resolutions() const {
            glm::ivec2 usable{1920, 1040};
            if (m_platform) {
                SDL_Rect bounds{};
                if (SDL_GetDisplayUsableBounds(
                        SDL_GetDisplayForWindow(m_platform->getWindow().getSDLWindow()), &bounds))
                    usable = {bounds.w, bounds.h};
            }
            constexpr int kTitleBar = 48;
            std::vector<glm::ivec2> sizes;
            for (const glm::ivec2 size :
                 {glm::ivec2{960, 540}, glm::ivec2{1280, 720}, glm::ivec2{1366, 768}, glm::ivec2{1600, 900},
                  glm::ivec2{1920, 1080}, glm::ivec2{2560, 1440}, glm::ivec2{3200, 1800},
                  glm::ivec2{3840, 2160}})
                if (size.x <= usable.x && size.y + kTitleBar <= usable.y) sizes.push_back(size);
            if (sizes.empty()) sizes.push_back({960, 540});
            return sizes;
        }

        // A setting's row: its name, the slider's track and the value ("100%"), in fixed shares of the width
        bool valueSlider(const char* label, float& value, float min, float max, float step,
                         const std::string& shown) {
            m_ui.beginRow();
            m_ui.nextSize(mge::ui::Size::percent(0.5f), mge::ui::Size::autoSize());
            m_ui.label(label);
            m_ui.nextSize(mge::ui::Size::percent(0.3f), mge::ui::Size::autoSize());
            const bool changed = m_ui.slider(std::string("##") + label, value, min, max, step);
            mge::ui::TextOptions right;
            right.align = mge::ui::Align::Right;
            right.muted = true;
            m_ui.label(shown, right);
            m_ui.endLayout();
            return changed;
        }
        // A heading inside a menu
        void heading(const char* text) {
            mge::ui::TextOptions o;
            o.align = mge::ui::Align::Center;
            o.muted = true;
            m_ui.spacer(px(4.0f));
            m_ui.label(text, o);
        }
        static std::string percent(float v) { return std::to_string(int(std::lround(v * 100.0f))) + "%"; }

        // Frame rate (and, detailed, where the time goes) at the top of the screen
        void perfOverlay() {
            const float fps = 1000.0f / std::max(m_perf.frameMs, 0.01f);
            beginMenu("perf", mge::ui::Anchor::Top, {m_settings.performance > 1 ? 440.0f : 160.0f, 0},
                      mge::ui::Axis::Column, {0, 8});
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            if (m_settings.performance == 1) {
                m_ui.label(std::to_string(int(fps + 0.5f)) + " FPS", center);
                endMenu();
                return;
            }
            const auto row = [&](const char* format, auto... values) {
                char line[96];
                std::snprintf(line, sizeof(line), format, values...);
                m_ui.label(line, center);
            };
            row("%d FPS  %.1f ms", int(fps + 0.5f), double(m_perf.frameMs));
            row("worst frame %.1f ms", double(m_perf.worstMs));
            row("update %.1f  animation %.1f", double(m_perf.updateMs + m_perf.logicMs),
                double(m_perf.animateMs));
            row("rules %.1f  render %.1f ms", double(m_perf.logicMs), double(m_perf.cpuMs));
            row("draws %u + %u shadow", m_perf.draws, m_perf.shadowDraws);
            row("%s tris  culled %zu/%zu", amount((long long)m_perf.triangles).c_str(), m_perf.culled,
                m_perf.queued);
#ifndef NDEBUG
            m_ui.label("DEBUG BUILD (slow)", center);
#endif
            endMenu();
        }

        // A description under a button: muted, wrapped to the panel (buttons don't wrap, so they keep short
        // names)
        void note(const std::string& text, bool centered = false) {
            mge::ui::TextOptions o;
            o.wrap = true;
            o.muted = true;
            if (centered) o.align = mge::ui::Align::Center;
            m_ui.label(text, o);
        }
        void wrapped(const std::string& text) {
            mge::ui::TextOptions o;
            o.wrap = true;
            o.align = mge::ui::Align::Center;
            m_ui.label(text, o);
        }

        void titleMenu() {
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            beginMenu("title", mge::ui::Anchor::Center, {420, 0}, mge::ui::Axis::Column, {0, 60});
            center.wrap = true;
            m_ui.label("A soulslike roguelike", center);
            if (m_progress.runs > 0)
                m_ui.label("Runs " + std::to_string(m_progress.runs) + "   Deepest " +
                               std::to_string(m_progress.bestDepth) + "   Victories " +
                               std::to_string(m_progress.victories),
                           center);
            if (m_ui.button("Descend")) {
                m_pickAct = false;
                m_screen = Screen::ClassSelect;
                if (m_progress.runs == 0) startPrologue(Screen::ClassSelect); // The story opens the first run
            }
            if (m_ui.button("Prologue")) startPrologue(Screen::Title);
            if (m_ui.button("Settings")) {
                m_settingsFromTitle = true;
                m_screen = Screen::Settings;
            }
            if (m_ui.button("Quit")) requestStop();
            endMenu();
        }

        // The prologue's buttons (its text is drawn by drawUi): next block, or skip it all
        void prologueMenu() {
            beginMenu("prologue", mge::ui::Anchor::Bottom, {420, 0}, mge::ui::Axis::Row, {0, -60});
            const bool last = m_prologueBlock + 1 >= int(hd::lore::kPrologue.size());
            const auto half = mge::ui::Size::percent(last ? 1.0f : 0.5f);
            m_ui.nextSize(half, mge::ui::Size::autoSize());
            if (m_ui.button(last ? "Descend" : "Continue")) {
                if (last) {
                    endPrologue();
                } else {
                    ++m_prologueBlock;
                    m_prologueStart = m_clock;
                }
            }
            m_ui.nextSize(half, mge::ui::Size::autoSize());
            if (!last && m_ui.button("Skip")) endPrologue();
            endMenu();
        }

        void classMenu() {
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            beginMenu("classes", mge::ui::Anchor::Center, {620, 0}, mge::ui::Axis::Column,
                      {m_pickAct ? 0.0f : -260.0f, 60});
            if (!m_pickAct) {
                m_ui.label("CHOOSE YOUR CLASS", center);
                m_ui.beginRow();
                m_ui.nextSize(mge::ui::Size::percent(0.5f), mge::ui::Size::autoSize());
                if (m_ui.button(std::string("Race: ") + std::string(hd::raceDef(m_look.race).name)))
                    m_look.race = Race((int(m_look.race) + 1) % hd::kRaceCount);
                m_ui.nextSize(mge::ui::Size::percent(0.5f), mge::ui::Size::autoSize());
                if (m_ui.button(m_look.female ? "Body: female" : "Body: male"))
                    m_look.female = !m_look.female;
                m_ui.endLayout();
                const hd::lore::People& people = hd::lore::people(m_look.race);
                m_ui.label(std::string(people.title), center);
                note(std::string(people.motive), true);
                note(std::string(hd::raceDef(m_look.race).description), true);
                for (int c = 0; c < hd::kClassCount; ++c) {
                    const auto pc = hd::PlayerClass(c);
                    const hd::ClassDef& def = hd::classDef(pc);
                    const bool unlocked = m_unlockAll || m_progress.classUnlocked(pc);
                    m_ui.pushId(def.name);
                    const bool pressed =
                        m_ui.button(unlocked ? std::string(def.name) : std::string("Locked"));
                    if (unlocked && (m_ui.lastHovered() || m_ui.lastFocused())) m_previewClass = pc;
                    if (pressed) {
                        if (!unlocked) {
                            play(m_sndClick, 0.3f);
                        } else {
                            m_class = pc;
                            if (actsUnlocked() > 1)
                                m_pickAct = true;
                            else
                                newRun(pc, 0);
                        }
                    }
                    note(unlocked ? std::string(def.description) + " " + std::string(def.trait)
                                  : hd::Progress::unlockHint(pc),
                         true);
                    m_ui.popId();
                }
            } else {
                m_ui.label("WHERE DO YOU BEGIN?", center);
                for (int a = 0; a < actsUnlocked(); ++a) {
                    if (m_ui.button(std::string("Act ") + romanAct(a) + "  -  " +
                                    actName(hd::firstDepthOfAct(a))))
                        newRun(m_class, a);
                    if (a > 0) note("Starts with " + std::to_string(2 * a) + " relic picks", true);
                }
            }
            if (m_ui.button("Back") || m_ui.backPressed()) {
                if (m_pickAct)
                    m_pickAct = false;
                else
                    m_screen = Screen::Title;
            }
            endMenu();
        }

        void relicMenu() {
            hd::Game& g = *m_game;
            if (!g.choosingRelic()) {
                resume();
                return;
            }
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            // Low on the screen: the relics on offer float above it, over the hero
            beginMenu("relic", mge::ui::Anchor::Bottom, {640, 0}, mge::ui::Axis::Column, {0, -40});
            m_ui.label("CHOOSE ONE", center);
            const std::array<hd::Offer, 3> choice = g.relicChoice();
            int hovered = -1;
            for (int i = 0; i < 3; ++i) {
                const hd::Offer offer = choice[std::size_t(i)];
                const hd::Relic r = offer.relic;
                std::string label = "A pile of souls", description = amount(80 * g.depth()) + " souls";
                if (offer.kind == hd::OfferKind::Consumable) {
                    const hd::ConsumableInfo info = hd::consumableInfo(offer.item);
                    label = std::string(info.name) + " x" + std::to_string(offer.count);
                    description = info.description;
                    if (const int have = g.player().consumables(offer.item); have > 0)
                        description += " (have " + std::to_string(have) + ")";
                } else if (offer.kind == hd::OfferKind::WeaponUpgrade) {
                    const std::string weapon(g.player().weaponDef().name);
                    label = "Temper the " + weapon;
                    description = "Your " + weapon + " becomes +" +
                                  std::to_string(g.player().weaponLevel() + 1) + ", free";
                } else if (offer.kind == hd::OfferKind::Relic) {
                    const hd::RelicInfo info = hd::relicInfo(r);
                    label = std::string(info.name) + " (" + rarityName(info.rarity) + ")";
                    description = info.description;
                    if (const int copies = g.player().relicCopies(r); copies > 0)
                        description += " (have " + std::to_string(copies) +
                                       (info.kind == hd::RelicKind::Softcap ? ", each adds less)" : ")");
                }
                m_ui.pushId(std::to_string(i));
                if (m_ui.button(label)) {
                    g.chooseRelic(i);
                    for (const hd::Event& e : g.events()) onEvent(e);
                    g.events().clear();
                }
                if (m_ui.lastHovered() || m_ui.lastFocused()) hovered = i;
                note(description, true);
                m_ui.popId();
            }
            if (m_ui.button("Leave it")) g.chooseRelic(-1);
            endMenu();
            m_relicHover = hovered;
            if (!g.choosingRelic()) resume();
        }

        void pauseMenu() {
            beginMenu("pause", mge::ui::Anchor::Center, {300, 0});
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
            endMenu();
        }

        void settingsMenu() {
            hd::Settings& st = m_settings;
            beginMenu("settings", mge::ui::Anchor::Center, {900, 0});
            mge::ui::TextOptions title;
            title.align = mge::ui::Align::Center;
            m_ui.label("SETTINGS", title);
            // Tabs: the open one is marked and does nothing
            static constexpr const char* kTabs[] = {"General", "Graphics", "Advanced"};
            m_ui.beginRow();
            for (int t = 0; t < 3; ++t) {
                m_ui.nextSize(mge::ui::Size::percent(0.33f), mge::ui::Size::autoSize());
                const std::string name = t == m_settingsTab ? std::string("- ") + kTabs[t] + " -" : kTabs[t];
                if (m_ui.button(name + "##tab" + std::to_string(t))) m_settingsTab = t;
            }
            m_ui.endLayout();
            bool graphics = false;
            m_ui.beginRow();
            m_ui.beginColumn(mge::ui::Size::percent(0.5f));
            if (m_settingsTab == 0) {
                heading("DISPLAY");
                graphics |= m_ui.toggle("Fullscreen", st.fullscreen);
                graphics |= m_ui.toggle("VSync", st.vsync);
                graphics |= resolutionStepper();
                std::vector<std::string> sizes;
                for (const UiSize& size : kUiSizes) sizes.emplace_back(size.name);
                stepper("UI size", st.uiSize, sizes);
                m_ui.endLayout();
                m_ui.beginColumn(mge::ui::Size::percent(0.5f));
                heading("CONTROLS");
                valueSlider("Sensitivity", st.sensitivity, 0.03f, 0.5f, 0.01f,
                            percent(st.sensitivity / 0.15f));
                m_ui.toggle("Invert Y", st.invertY);
                valueSlider("Camera shake", st.cameraShake, 0.0f, 1.0f, 0.1f, percent(st.cameraShake));
                heading("AUDIO");
                if (valueSlider("Volume", st.volume, 0.0f, 1.0f, 0.05f, percent(st.volume)) && m_audio)
                    m_audio->setMasterVolume(st.volume);
            } else if (m_settingsTab == 1) {
                heading("QUALITY");
                // Low..Ultra; Custom shows when the values match none (picking moves to a preset)
                std::vector<std::string> names;
                for (int q = 0; q <= hd::kQualityPresets; ++q)
                    names.emplace_back(hd::qualityName(hd::Quality(q)));
                int quality = int(st.quality());
                if (stepper("Preset", quality, names)) {
                    if (quality == int(hd::Quality::Custom)) quality = 0; // Wraps past Custom
                    st.applyQuality(hd::Quality(quality));
                    graphics = true;
                }
                graphics |=
                    valueSlider("Render scale", st.renderScale, 0.5f, 1.0f, 0.05f, percent(st.renderScale));
                graphics |=
                    valueSlider("Brightness", st.brightness, 0.5f, 1.8f, 0.05f, percent(st.brightness));
                heading("MONITORING");
                static const std::vector<std::string> kPerf{"Off", "FPS", "Detailed"};
                stepper("Overlay", st.performance, kPerf);
                m_ui.endLayout();
                m_ui.beginColumn(mge::ui::Size::percent(0.5f));
                heading("EFFECTS");
                graphics |= m_ui.toggle("Shadows", st.shadows);
                graphics |= m_ui.toggle("Bloom", st.bloom);
                graphics |= m_ui.toggle("Anti-aliasing", st.antiAliasing);
                graphics |= m_ui.toggle("Vignette", st.vignette);
            } else {
                heading("SHADOWS");
                static const std::vector<std::string> kShadowSizes{"1024", "2048", "4096"};
                int size = st.shadowResolution <= 1024 ? 0 : st.shadowResolution <= 2048 ? 1 : 2;
                if (stepper("Detail", size, kShadowSizes)) {
                    st.shadowResolution = 1024 << size;
                    graphics = true;
                }
                static const std::vector<std::string> kCascades{"1", "2", "3", "4"};
                int cascades = st.shadowCascades - 1;
                if (stepper("Cascades", cascades, kCascades)) {
                    st.shadowCascades = cascades + 1;
                    graphics = true;
                }
                graphics |= valueSlider("Distance", st.shadowDistance, 15.0f, 80.0f, 5.0f,
                                        decimal(st.shadowDistance, 0) + " m");
                heading("CAMERA");
                valueSlider("Field of view", st.fieldOfView, 45.0f, 80.0f, 1.0f, decimal(st.fieldOfView, 0));
                m_ui.endLayout();
                m_ui.beginColumn(mge::ui::Size::percent(0.5f));
                heading("POST-PROCESSING");
                graphics |=
                    valueSlider("Bloom", st.bloomIntensity, 0.0f, 1.5f, 0.05f, decimal(st.bloomIntensity, 2));
                graphics |= valueSlider("Bloom from", st.bloomThreshold, 0.5f, 2.0f, 0.05f,
                                        decimal(st.bloomThreshold, 2));
                graphics |= valueSlider("Contrast", st.contrast, 0.8f, 1.4f, 0.01f, decimal(st.contrast, 2));
                graphics |=
                    valueSlider("Saturation", st.saturation, 0.0f, 1.5f, 0.05f, percent(st.saturation));
                graphics |= valueSlider("Warmth", st.warmth, -0.5f, 0.5f, 0.01f, decimal(st.warmth, 2));
                graphics |= valueSlider("Vignette", st.vignetteStrength, 0.0f, 1.0f, 0.05f,
                                        percent(st.vignetteStrength));
            }
            m_ui.endLayout();
            m_ui.endLayout();
            if (m_settingsTab == 2 && m_ui.button("Reset advanced")) {
                st.resetAdvanced();
                graphics = true;
            }
            if (graphics) applyGraphics();
            if (m_ui.button("Back") || m_ui.backPressed()) {
                if (!m_headless) st.save(m_settingsFile);
                m_screen = m_settingsFromTitle ? Screen::Title : Screen::Pause;
            }
            endMenu();
        }

        // Window sizes that fit this monitor; the current size first when it is none of them
        bool resolutionStepper() {
            if (m_settings.fullscreen) { // Always the monitor's own size
                int only = 0;
                stepper("Resolution", only, {"Desktop"});
                return false;
            }
            const std::vector<glm::ivec2> sizes = resolutions();
            std::vector<std::string> names;
            int current = -1;
            for (std::size_t i = 0; i < sizes.size(); ++i) {
                names.push_back(std::to_string(sizes[i].x) + "x" + std::to_string(sizes[i].y));
                if (sizes[i] == m_settings.resolution) current = int(i);
            }
            const bool custom = current < 0;
            if (custom) {
                names.insert(names.begin(),
                             std::to_string(int(m_uiScreen.x)) + "x" + std::to_string(int(m_uiScreen.y)));
                current = 0;
            }
            if (!stepper("Resolution", current, names) || (custom && current == 0)) return false;
            m_settings.resolution = sizes[std::size_t(custom ? current - 1 : current)];
            return true;
        }

        // A soul count that stays short: 9,999 / 12.3k / 456k / 7.8M
        static std::string amount(long long n) {
            char text[32];
            const long long a = n < 0 ? -n : n;
            if (a < 10'000) {
                std::snprintf(text, sizeof(text), "%lld", n);
                std::string s = text; // Thousands separator
                const std::size_t digits = s.size() - (n < 0 ? 1 : 0);
                if (digits > 3) s.insert(s.size() - 3, ",");
                return s;
            }
            if (a < 100'000)
                std::snprintf(text, sizeof(text), "%.1fk", double(n) / 1e3);
            else if (a < 1'000'000)
                std::snprintf(text, sizeof(text), "%lldk", n / 1000);
            else if (a < 100'000'000)
                std::snprintf(text, sizeof(text), "%.1fM", double(n) / 1e6);
            else
                std::snprintf(text, sizeof(text), "%lldM", n / 1'000'000);
            return text;
        }

        static std::string decimal(float v, int places) {
            char text[32];
            std::snprintf(text, sizeof(text), "%.*f", places, double(v));
            return text;
        }

        // The display and graphics settings onto the window, the swapchain, the shadows and the
        // post-processing
        void applyGraphics() {
            const hd::Settings& st = m_settings;
            if (m_post) {
                mge::PostSettings post;
                post.renderScale = st.renderScale;
                post.bloom = st.bloom;
                post.bloomThreshold = st.bloomThreshold;
                post.bloomIntensity = st.bloomIntensity;
                post.tonemap = mge::Tonemap::Aces;
                post.exposure = st.brightness;
                post.colorGrading = true;
                post.grade.contrast = st.contrast;
                post.grade.saturation = st.saturation;
                post.grade.temperature = st.warmth;
                post.vignette = st.vignette ? st.vignetteStrength : 0.0f;
                post.fxaa = st.antiAliasing;
                post.dither = false;
                m_post->setSettings(post);
            }
            if (m_shadows) {
                mge::ShadowSettings shadows = m_shadows->settings();
                shadows.resolution = std::uint32_t(st.shadowResolution);
                shadows.cascadeCount = st.shadowCascades;
                shadows.maxDistance = st.shadowDistance;
                m_shadows->setSettings(shadows);
            }
            const bool vsync = st.vsync && !m_bench; // The benchmark runs as fast as it can
            if (m_gpu && m_gpu->vsync() != vsync) m_gpu->setVsync(vsync);
            if (m_platform && !m_headless) {
                // Fullscreen is borderless at the monitor's own size (changing the monitor's mode shuffles
                // windows between monitors); the resolution sizes the window, centred on its own monitor
                SDL_Window* window = m_platform->getWindow().getSDLWindow();
                const SDL_DisplayID display = SDL_GetDisplayForWindow(window);
                if (st.fullscreen != m_appliedFullscreen) {
                    SDL_SetWindowFullscreenMode(window, nullptr);
                    SDL_SetWindowFullscreen(window, st.fullscreen);
                    m_appliedFullscreen = st.fullscreen;
                    m_appliedResolution = {0, 0}; // Back in a window: size it again
                }
                if (!st.fullscreen && st.resolution.x > 0 && st.resolution != m_appliedResolution) {
                    // A saved size that doesn't fit this monitor becomes the largest one that does
                    const std::vector<glm::ivec2> sizes = resolutions();
                    if (std::find(sizes.begin(), sizes.end(), st.resolution) == sizes.end()) {
                        glm::ivec2 fit = sizes.front();
                        for (const glm::ivec2 size : sizes)
                            if (size.x <= st.resolution.x && size.y <= st.resolution.y) fit = size;
                        m_settings.resolution = fit;
                    }
                    SDL_SetWindowSize(window, st.resolution.x, st.resolution.y);
                    // Wayland doesn't let a window place itself: the compositor keeps it where it is
                    const char* driver = SDL_GetCurrentVideoDriver();
                    if (!driver || std::string_view(driver) != "wayland")
                        SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED_DISPLAY(display),
                                              SDL_WINDOWPOS_CENTERED_DISPLAY(display));
                    m_appliedResolution = st.resolution;
                }
            }
        }

        void bonfireMenu() {
            hd::Game& g = *m_game;
            beginMenu("bonfire", mge::ui::Anchor::Center, {440, 0});
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.label("BONFIRE", center);
            // Two halves, so long numbers never push each other out of the panel
            m_ui.beginRow();
            m_ui.nextSize(mge::ui::Size::percent(0.5f), mge::ui::Size::autoSize());
            m_ui.label("Souls " + amount(g.player().souls()), center);
            m_ui.label("Next " + amount(g.player().nextLevelCost()), center);
            m_ui.endLayout();
            const struct {
                hd::Stat stat;
                const char* name;
                const char* effect;
            } stats[] = {{hd::Stat::Vigor, "Vigor", "health"},
                         {hd::Stat::Endurance, "Endurance", "stamina"},
                         {hd::Stat::Strength, "Strength", "heavy"},
                         {hd::Stat::Dexterity, "Dexterity", "light"},
                         {hd::Stat::Intelligence, "Intelligence", "magic"}};
            for (const auto& s : stats) {
                const std::string label = std::string(s.name) + " " +
                                          std::to_string(g.player().level(s.stat)) + "  (" + s.effect + ")";
                if (m_ui.button(label)) play(g.levelUp(s.stat) ? m_sndRest : m_sndClick, 0.4f);
            }
            note("In hand: " + weaponNeeds(g, g.player().weapon()), true);
            if (m_ui.button("Equipment")) openInventory(Screen::Bonfire);
            if (m_ui.button("Leave") || m_ui.backPressed()) resume();
            endMenu();
            for (const hd::Event& e : g.events()) onEvent(e);
            g.events().clear();
        }

        void openInventory(Screen from) {
            m_inventoryFrom = from;
            m_screen = Screen::Inventory;
            m_platform->setCursorLocked(false);
        }

        // Equipment and the bag: seen anywhere, changed only at a bonfire (click a piece to put it on or
        // take it off)
        // "Str 2  Dex 2  x1.04": what a weapon asks (short ones marked) and what it gets from the attributes
        static std::string weaponNeeds(const hd::Game& g, hd::WeaponId w) {
            static const char* kNames[3] = {"Str", "Dex", "Int"};
            static const hd::Stat kStats[3] = {hd::Stat::Strength, hd::Stat::Dexterity,
                                               hd::Stat::Intelligence};
            const hd::WeaponScaling& ws = hd::weaponScaling(w);
            std::string out;
            for (int i = 0; i < 3; ++i) {
                if (ws.requirement[std::size_t(i)] == 0) continue;
                out += std::string(kNames[i]) + " " + std::to_string(ws.requirement[std::size_t(i)]) +
                       (g.player().level(kStats[i]) < ws.requirement[std::size_t(i)] ? "!" : "") + "  ";
            }
            char factor[16];
            std::snprintf(factor, sizeof factor, "x%.2f", double(g.player().attributeFactor(w)));
            return out + factor;
        }

        void inventoryMenu() {
            hd::Game& g = *m_game;
            const bool edit = g.canChangeGear();
            auto pct = [](float f) { return std::to_string(int(std::lround(f * 100.0f))) + "%"; };
            auto pieceNote = [&](hd::ArmorId a, bool slot) {
                const hd::ArmorDef& d = hd::armorDef(a);
                const std::string head =
                    slot ? std::string(hd::armorSlotName(d.slot)) + ":  " : std::string();
                const std::string weight = "  wt " + std::to_string(int(std::lround(d.weight)));
                if (d.slot == hd::ArmorSlot::Shield) // What gets through a block, and what it costs
                    return head + "chip " + pct(hd::shieldDef(a).chip) + "  guard " +
                           pct(1.0f / hd::shieldDef(a).stamina) + weight;
                return head + "def " + pct(d.defence) + "  poise " + std::to_string(int(d.poise)) + weight;
            };
            auto weaponName = [](hd::WeaponId w, int level) {
                return std::string(hd::weaponDef(w).name) + (level > 0 ? " +" + std::to_string(level) : "");
            };
            const float load = g.player().loadFactor();
            beginMenu("inventory", mge::ui::Anchor::Center, {1000, 0}, mge::ui::Axis::Column, {0, 20});
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.label("EQUIPMENT", center);
            note(edit ? "At the bonfire: click a piece to put it on or take it off"
                      : "Gear can only be changed at a bonfire",
                 true);
            wrapped("Defence " + pct(g.player().defence()) + "   Poise " +
                    std::to_string(int(g.player().poise())) + "   Load " +
                    std::to_string(int(std::lround(g.player().equipLoad()))) + " (" +
                    (load < 0.34f   ? "light"
                     : load < 0.75f ? "medium"
                                    : "heavy") +
                    ")   Speed " + pct(g.player().moveSpeed() / g.rules.player.runSpeed));
            m_ui.beginRow();
            m_ui.beginColumn(mge::ui::Size::percent(0.5f));
            m_ui.label("Hands");
            for (int hand = 0; hand < 2; ++hand) {
                const hd::WeaponId w = g.player().weaponIn(hand);
                m_ui.pushId("hand" + std::to_string(hand));
                const std::string text = w == hd::WeaponId::Count
                                             ? std::string("(empty)")
                                             : weaponName(w, g.player().weaponLevelIn(hand));
                if (m_ui.button(text) && edit && !g.storeWeapon(hand)) play(m_sndClick, 0.3f);
                note(w == hd::WeaponId::Count
                         ? std::string(hand == g.player().activeHand() ? "In hand" : "[F] to switch")
                         : weaponNeeds(g, w),
                     false);
                m_ui.popId();
            }
            m_ui.label("Armour");
            for (int slot = 0; slot < hd::kArmorSlotCount; ++slot) {
                const hd::ArmorId a = g.player().armor(hd::ArmorSlot(slot));
                m_ui.pushId("slot" + std::to_string(slot));
                if (m_ui.button(a == hd::ArmorId::Count
                                    ? std::string("(no ") + hd::armorSlotName(hd::ArmorSlot(slot)) + ")"
                                    : std::string(hd::armorDef(a).name)) &&
                    edit)
                    g.unequipArmor(hd::ArmorSlot(slot));
                if (a != hd::ArmorId::Count) note(pieceNote(a, false));
                m_ui.popId();
            }
            m_ui.endLayout();
            m_ui.beginColumn(mge::ui::Size::percent(0.5f));
            m_ui.label("Consumables");
            bool anyItem = false;
            for (int i = 0; i < hd::kConsumableCount; ++i) {
                const auto c = hd::Consumable(i);
                if (g.player().consumables(c) == 0) continue;
                anyItem = true;
                m_ui.pushId("item" + std::to_string(i));
                const bool marked = c == g.player().selectedConsumable();
                if (m_ui.button((marked ? "> " : "") + std::string(hd::consumableInfo(c).name) + " x" +
                                std::to_string(g.player().consumables(c))))
                    g.selectConsumable(c); // Anywhere, not only at a bonfire
                if (marked) note("[C] " + std::string(hd::consumableInfo(c).description));
                m_ui.popId();
            }
            if (!anyItem) note("None");
            m_ui.label("Bag");
            m_ui.beginScroll("bag", 420.0f);
            if (g.player().storedWeapons().empty() && g.player().storedArmor().empty()) note("Empty");
            for (std::size_t i = 0; i < g.player().storedWeapons().size(); ++i) {
                const hd::StoredWeapon& w = g.player().storedWeapons()[i];
                m_ui.pushId("weapon" + std::to_string(i));
                if (m_ui.button(weaponName(w.weapon, w.level)) && edit) {
                    // Into an empty hand, else the one not in use
                    const int hand = g.player().weaponIn(1 - g.player().activeHand()) == hd::WeaponId::Count
                                         ? 1 - g.player().activeHand()
                                     : g.player().weaponIn(g.player().activeHand()) == hd::WeaponId::Count
                                         ? g.player().activeHand()
                                         : 1 - g.player().activeHand();
                    g.equipWeapon(i, hand);
                    m_ui.popId();
                    break; // The bag changed
                }
                note(weaponNeeds(g, w.weapon));
                m_ui.popId();
            }
            for (std::size_t i = 0; i < g.player().storedArmor().size(); ++i) {
                const hd::ArmorId a = g.player().storedArmor()[i];
                m_ui.pushId("armor" + std::to_string(i));
                if (m_ui.button(std::string(hd::armorDef(a).name)) && edit) {
                    g.equipArmor(i);
                    m_ui.popId();
                    break;
                }
                note(pieceNote(a, true));
                m_ui.popId();
            }
            m_ui.endScroll();
            m_ui.endLayout();
            m_ui.endLayout();
            if (m_ui.button("Back") || m_ui.backPressed()) {
                m_screen = m_inventoryFrom;
                if (m_screen == Screen::Game) resume();
            }
            endMenu();
            for (const hd::Event& e : g.events()) onEvent(e);
            g.events().clear();
        }

        void forgeMenu() {
            hd::Game& g = *m_game;
            beginMenu("forge", mge::ui::Anchor::Center, {460, 0});
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.label("FORGE", center);
            m_ui.label("Souls " + amount(g.player().souls()), center);
            const std::string name =
                std::string(g.player().weaponDef().name) + " +" + std::to_string(g.player().weaponLevel());
            if (g.player().weaponLevel() >= hd::kMaxWeaponLevel) {
                wrapped(name + "  (fully reinforced)");
            } else {
                wrapped(name + "  ->  +" + std::to_string(g.player().weaponLevel() + 1));
                note("+12% damage", true);
                if (m_ui.button("Reinforce  -  " + amount(g.upgradeCost()) + " souls")) {
                    if (!g.upgradeWeapon()) play(m_sndClick, 0.3f);
                }
            }
            if (m_ui.button("Leave") || m_ui.backPressed()) resume();
            endMenu();
            for (const hd::Event& e : g.events()) onEvent(e);
            g.events().clear();
        }

        // A shop item's name and what it does
        std::pair<std::string, std::string> offerText(const hd::Offer& offer) const {
            switch (offer.kind) {
            case hd::OfferKind::Relic: {
                const hd::RelicInfo& info = hd::relicInfo(offer.relic);
                std::string text(info.description);
                if (const int have = m_game->player().relicCopies(offer.relic); have > 0)
                    text += " (have " + std::to_string(have) + ")";
                return {std::string(info.name), text};
            }
            case hd::OfferKind::Consumable: {
                const hd::ConsumableInfo info = hd::consumableInfo(offer.item);
                return {std::string(info.name) + " x" + std::to_string(offer.count),
                        std::string(info.description)};
            }
            case hd::OfferKind::WeaponUpgrade: {
                const std::string w(m_game->player().weaponDef().name);
                if (m_game->player().weaponLevel() >= hd::kMaxWeaponLevel)
                    return {"Temper the " + w, "Fully reinforced"};
                return {"Temper the " + w,
                        "Your " + w + " becomes +" + std::to_string(m_game->player().weaponLevel() + 1)};
            }
            case hd::OfferKind::Souls: break;
            }
            return {"", ""};
        }

        void openShop(hd::Shop shop) {
            m_shop = shop;
            m_shopLine = shop == hd::Shop::Merchant
                             ? std::string(hd::lore::peddlerGreeting(m_game->depth()))
                             : "Leave a part of yourself here. Take a part of another.";
        }

        void shopMenu() {
            hd::Game& g = *m_game;
            const bool altar = m_shop == hd::Shop::Altar;
            beginMenu("shop", mge::ui::Anchor::Center, {560, 0});
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            m_ui.label(altar ? "SOUL ALTAR" : "THE PEDDLER", center);
            wrapped(m_shopLine);
            m_ui.label("Souls " + amount(g.player().souls()), center);
            const std::vector<hd::ShopItem>& stock = g.stock(m_shop);
            for (std::size_t i = 0; i < stock.size(); ++i) {
                const auto [name, text] = offerText(stock[i].offer);
                m_ui.pushId("ware" + std::to_string(i));
                const bool maxed = stock[i].offer.kind == hd::OfferKind::WeaponUpgrade &&
                                   g.player().weaponLevel() >= hd::kMaxWeaponLevel;
                if (stock[i].sold || maxed) {
                    note(name + (stock[i].sold ? "  (sold)" : ""));
                } else if (m_ui.button(name + "  -  " + amount(g.price(m_shop, i)))) {
                    if (!g.buy(m_shop, i)) {
                        play(m_sndClick, 0.3f);
                        if (!altar) m_shopLine = std::string(hd::lore::kPeddlerTooPoor);
                    }
                }
                note(text);
                m_ui.popId();
            }
            if (stock.empty()) note("Nothing left");
            if (m_ui.button("Leave") || m_ui.backPressed()) resume();
            endMenu();
            for (const hd::Event& e : g.events()) onEvent(e);
            g.events().clear();
        }

        // What the altar offers floats over its table, turning slowly
        void drawAltarWares() {
            const hd::Dungeon& d = m_game->dungeon();
            if (!d.hasAltar()) return;
            const glm::vec3 table = d.altar() + glm::vec3(0.0f, 1.32f, -1.2f);
            static const glm::vec3 spots[] = {
                {-0.45f, 0.0f, 0.08f}, {0.0f, 0.0f, 0.18f}, {0.45f, 0.0f, 0.08f}};
            const std::vector<hd::ShopItem>& stock = m_game->stock(hd::Shop::Altar);
            for (std::size_t i = 0; i < stock.size() && i < 3; ++i) {
                if (stock[i].sold) continue;
                const float bob = 0.05f * std::sin(m_clock * 2.0f + float(i) * 2.1f);
                glm::mat4 m = glm::translate(glm::mat4(1.0f), table + spots[i] + glm::vec3(0.0f, bob, 0.0f));
                m = glm::rotate(m, m_clock * 0.8f + float(i), glm::vec3(0.0f, 1.0f, 0.0f));
                const hd::Offer& o = stock[i].offer;
                if (o.kind == hd::OfferKind::Consumable)
                    drawModel(m_kit.consumable(o.item), m);
                else if (o.kind == hd::OfferKind::Relic && m_kit.hasPlaceholder(relicModel(o.relic)))
                    drawModel(m_kit.placeholder(relicModel(o.relic)), glm::scale(m, glm::vec3(0.8f)));
            }
        }

        // Draws a static model's meshes at `transform` (for things that come and go every frame)
        void drawModel(const mge::GpuModel& model, const glm::mat4& transform) {
            for (const mge::GpuModelNode& node : model.nodes) drawNode(model, node, transform);
        }
        // One node's meshes (`transform` places the model)
        // Frustum and occlusion culling of m_queue; the walls (their collision boxes, a little smaller, so
        // always inside the stone) are the occluders. Returns how many items were removed
        std::size_t cullHidden(const glm::mat4& viewProj, const glm::vec3& eye) {
            const Timed timed(m_perf.cullAcc);
            const mge::Frustum frustum = mge::Frustum::fromViewProjection(viewProj);
            m_occlusion.begin(viewProj);
            for (const mge::Aabb& box : m_occluders) {
                const glm::vec3 nearest = glm::clamp(eye, box.min, box.max);
                if (glm::length(nearest - eye) > kOccluderRange)
                    continue; // Far walls hide little, cost the same
                if (glm::all(glm::greaterThan(eye, box.min - 0.3f)) &&
                    glm::all(glm::lessThan(eye, box.max + 0.3f)))
                    continue; // The camera inside (or touching) a wall must not hide the whole room
                if (frustum.intersects(box)) m_occlusion.addOccluder(box);
            }
            m_occlusion.finish();
            return m_queue.cull(&frustum, &m_occlusion);
        }

        // The floor's occluders: its full-height walls, a little inside the stone, with the walls in a line
        // merged into one long box (a few dozen boxes instead of hundreds)
        void buildOccluders() {
            m_occluders.clear();
            struct Wall {
                float line, from, to; // Along X (line = z) or along Z (line = x)
            };
            std::vector<Wall> alongX, alongZ;
            constexpr float kInset = 0.15f;
            for (const hd::Obstacle& o : m_game->dungeon().obstacles()) {
                if (o.gate || o.breakable >= 0 || o.size.y < hd::kWallHeight * 0.9f) continue;
                const glm::vec3 half = o.size * 0.5f;
                if (half.x > half.z * 2.0f)
                    alongX.push_back({o.center.z, o.center.x - half.x, o.center.x + half.x});
                else if (half.z > half.x * 2.0f)
                    alongZ.push_back({o.center.x, o.center.z - half.z, o.center.z + half.z});
                else // A pillar
                    m_occluders.push_back({o.center - half + kInset, o.center + half - kInset});
            }
            const auto merge = [&](std::vector<Wall>& walls, bool xAxis) {
                std::sort(walls.begin(), walls.end(), [](const Wall& a, const Wall& b) {
                    return a.line != b.line ? a.line < b.line : a.from < b.from;
                });
                const float thick = hd::kWallThickness * 0.5f - kInset;
                for (std::size_t i = 0; i < walls.size();) {
                    Wall w = walls[i++];
                    while (i < walls.size() && walls[i].line == w.line && walls[i].from <= w.to + 0.01f)
                        w.to = std::max(w.to, walls[i++].to);
                    const glm::vec3 lo = xAxis ? glm::vec3(w.from + kInset, kInset, w.line - thick)
                                               : glm::vec3(w.line - thick, kInset, w.from + kInset);
                    const glm::vec3 hi =
                        xAxis ? glm::vec3(w.to - kInset, hd::kWallHeight - kInset, w.line + thick)
                              : glm::vec3(w.line + thick, hd::kWallHeight - kInset, w.to - kInset);
                    m_occluders.push_back({lo, hi});
                }
            };
            merge(alongX, true);
            merge(alongZ, false);
        }

        void drawNode(const mge::GpuModel& model, const mge::GpuModelNode& node, const glm::mat4& transform) {
            if (node.meshIndex < 0) return;
            for (const mge::GpuModelPrimitive& prim : model.meshes[std::size_t(node.meshIndex)].primitives) {
                const mge::Texture2D* tex =
                    prim.textureIndex >= 0 ? model.textures[std::size_t(prim.textureIndex)].get() : nullptr;
                m_renderer->draw(prim.mesh, transform * node.modelMatrix, tex, prim.pass);
            }
        }

        void deathMenu() {
            beginMenu("dead", mge::ui::Anchor::Center, {420, 0}, mge::ui::Axis::Column, {0, 140});
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            wrapped("Fell at depth " + std::to_string(m_game->depth()) + "  -  " +
                    std::to_string(m_game->kills()) + " kills");
            if (m_ui.button("Descend again")) {
                m_pickAct = false;
                m_screen = Screen::ClassSelect;
            }
            if (m_ui.button("Title")) m_screen = Screen::Title;
            endMenu();
        }

        void victoryMenu() {
            beginMenu("victory", mge::ui::Anchor::Center, {420, 0}, mge::ui::Axis::Column, {0, 140});
            mge::ui::TextOptions center;
            center.align = mge::ui::Align::Center;
            wrapped("The Hollow Heart is still. " + std::to_string(m_game->kills()) + " kills");
            if (m_ui.button("A new descent")) {
                m_pickAct = false;
                m_screen = Screen::ClassSelect;
            }
            if (m_ui.button("Title")) m_screen = Screen::Title;
            endMenu();
        }

        void resume() {
            m_screen = Screen::Game;
            m_platform->setCursorLocked(!m_headless);
        }

        // The middle of a model's meshes (or of one mesh node), in model space
        static glm::vec3 modelCentre(const mge::GpuModel& model, int only = -1) {
            glm::vec3 lo(1e30f), hi(-1e30f);
            for (std::size_t n = 0; n < model.nodes.size(); ++n) {
                const mge::GpuModelNode& node = model.nodes[n];
                if (node.meshIndex < 0 || (only >= 0 && int(n) != only)) continue;
                for (const mge::GpuModelPrimitive& prim :
                     model.meshes[std::size_t(node.meshIndex)].primitives)
                    for (int c = 0; c < 8; ++c) {
                        const mge::Aabb& b = prim.localBounds;
                        const glm::vec3 corner(c & 1 ? b.max.x : b.min.x, c & 2 ? b.max.y : b.min.y,
                                               c & 4 ? b.max.z : b.min.z);
                        const glm::vec3 p = glm::vec3(node.modelMatrix * glm::vec4(corner, 1.0f));
                        lo = glm::min(lo, p);
                        hi = glm::max(hi, p);
                    }
            }
            return lo.x <= hi.x ? (lo + hi) * 0.5f : glm::vec3(0.0f);
        }
        // An armour piece lying on the floor, centred on `at`: as worn (rest pose), except pairs (gloves,
        // boots...), whose halves are worn far apart and lie side by side
        // prop_relic_<name>.glb: "Assassin's Mark" -> prop_relic_assassins_mark
        static std::string relicModel(hd::Relic r) {
            std::string name = "prop_relic_";
            for (const char c : hd::relicInfo(r).name)
                if (c == ' ')
                    name += '_';
                else if (std::isalnum(static_cast<unsigned char>(c)))
                    name += char(std::tolower(static_cast<unsigned char>(c)));
            return name;
        }
        // The relics on offer float over the hero while the choice is open, the hovered one larger
        void drawRelicChoice(const glm::mat4& view, glm::vec3 hero) {
            const glm::vec3 right = glm::normalize(glm::vec3(glm::inverse(view)[0]));
            const std::array<hd::Offer, 3> choice = m_game->relicChoice();
            for (int i = 0; i < 3; ++i) {
                const hd::Offer offer = choice[std::size_t(i)];
                const float bob = 0.06f * std::sin(m_clock * 2.0f + float(i) * 2.1f);
                const float size = i == m_relicHover ? 3.4f : 2.5f;
                const glm::vec3 at = hero + right * (float(i - 1) * 1.25f) + glm::vec3(0, 2.1f + bob, 0);
                const glm::mat4 m = glm::scale(glm::rotate(glm::translate(glm::mat4(1.0f), at),
                                                           m_clock * 0.9f + float(i), glm::vec3(0, 1, 0)),
                                               glm::vec3(size));
                if (offer.kind == hd::OfferKind::Souls)
                    drawModel(m_kit.souls(), glm::scale(m, glm::vec3(0.35f)));
                else if (offer.kind == hd::OfferKind::Consumable)
                    drawModel(m_kit.consumable(offer.item), m);
                else if (offer.kind == hd::OfferKind::WeaponUpgrade) { // The weapon itself, around its middle
                    const mge::GpuModel& w = weaponModel(m_game->player().weapon());
                    drawModel(w, glm::translate(glm::scale(m, glm::vec3(0.42f)), -modelCentre(w)));
                } else if (m_kit.hasPlaceholder(relicModel(offer.relic)))
                    drawModel(m_kit.placeholder(relicModel(offer.relic)), m);
            }
        }

        void drawPickup(const mge::GpuModel& model, const glm::mat4& at) {
            auto side = [&](const mge::GpuModelNode& node) {
                const std::string& n = node.name;
                const bool pair = n.size() > 2 && n[n.size() - 2] == '_';
                return !pair ? 0.0f : n.back() == 'l' ? 1.0f : n.back() == 'r' ? -1.0f : 0.0f;
            };
            bool pairs = true;
            for (const mge::GpuModelNode& node : model.nodes)
                if (node.meshIndex >= 0 && side(node) == 0.0f) pairs = false;
            if (!pairs) {
                drawModel(model, glm::translate(at, -modelCentre(model)));
                return;
            }
            for (std::size_t n = 0; n < model.nodes.size(); ++n) {
                const mge::GpuModelNode& node = model.nodes[n];
                if (node.meshIndex < 0) continue;
                drawNode(model, node,
                         glm::translate(at, glm::vec3(side(node) * 0.14f, 0.0f, 0.0f) -
                                                modelCentre(model, int(n))));
            }
        }

        // A ring of stones and ashes under the bonfire's spear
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
        hd::AnimLibrary m_anims;
        Appearance m_look;
        mge::Registry m_registry;
        hd::Actor m_player;
        std::vector<hd::Attachment> m_playerGear;
        struct PreviewKey {
            int playerClass = -1; // -1: no preview
            Race race = Race::Human;
            bool female = false;
            bool operator==(const PreviewKey& o) const {
                return playerClass == o.playerClass && race == o.race && female == o.female;
            }
        };
        hd::Actor m_preview; // The class select's hero
        PreviewKey m_previewKey;
        hd::PlayerClass m_previewClass = hd::PlayerClass::Knight;
        // UI scale: m_uiScale = the window's size against 1280 x 720 x the UI size; panels too tall for the
        // screen shrink by their own fit factor (see beginMenu)
        static constexpr float kUiMargin = 8.0f;
        float m_uiScale = 1.0f;
        glm::vec2 m_uiScreen{1280.0f, 720.0f};
        std::unordered_map<std::string, float> m_panelFit;
        std::string m_menuId;
        float m_menuTop = 0.0f, m_menuFit = 1.0f, m_menuOffset = 0.0f;
        int m_relicHover = -1; // The relic under the cursor in the choice (drawn larger)
        hd::WeaponId m_gearWeapon = hd::WeaponId::Count;
        bool m_gearShield = false;
        WornArmor m_gearArmor{}; // The armour the hero's actor was built with
        HeroClips m_heroClips{};
        GripClips m_gripClips{};
        std::vector<EnemyView> m_enemyViews;
        std::vector<mge::Entity> m_floorEntities;
        std::vector<mge::Entity> m_chestCoins, m_spikes, m_gates;
        std::vector<hd::Actor> m_chestActors; // Chests (animated)
        hd::Actor m_merchant;                 // The Peddler (when the floor has him)
        float m_merchantYaw = 0.0f, m_merchantNod = 0.0f;
        hd::Shop m_shop = hd::Shop::Altar; // The one open on Screen::Shop
        std::string m_shopLine;            // What it says to you
        std::vector<float> m_chestOpenTime;
        std::vector<std::vector<mge::Entity>> m_props;
        std::vector<WeaponView> m_weaponViews;
        std::vector<mge::Entity> m_itemViews; // Holders of the floor items (Map, Compass, Lantern)
        mge::Entity m_grateOpen{}, m_grateClosed{};
        std::vector<Torch> m_torches;
        mge::ThirdPersonCamera m_camera;
        int m_lockedEnemy = -1;
        float m_lockHidden = 0.0f; // Seconds the locked enemy has been behind a wall
        std::unique_ptr<mge::PostProcess> m_post;
        std::unique_ptr<mge::MeshRenderer> m_renderer;
        std::unique_ptr<mge::Renderer2D> m_ui2d;
        std::unique_ptr<mge::ParticleRenderer> m_particles;
        std::unique_ptr<mge::JointPalette> m_palette;
        std::unique_ptr<mge::InstanceBuffer> m_instances;
        std::unique_ptr<mge::ShadowMap> m_shadows;
        mge::RenderQueue m_queue;
        mge::GpuMesh m_bonfireMesh, m_boltMesh, m_playerBoltMesh, m_soulMesh, m_healMesh;
        Screen m_inventoryFrom = Screen::Game;
        mge::ParticleEmitter m_fire, m_sparks, m_glint, m_boltTrail, m_dust, m_embers, m_ring, m_beacon;
        mge::ui::Context m_ui;
        Screen m_screen = Screen::Title;
        std::array<mge::SongId, hd::kActs> m_songExplore{mge::kInvalidSong, mge::kInvalidSong,
                                                         mge::kInvalidSong, mge::kInvalidSong};
        std::array<mge::SongId, hd::kActs> m_songBoss{mge::kInvalidSong, mge::kInvalidSong, mge::kInvalidSong,
                                                      mge::kInvalidSong};
        mge::SongId m_song = mge::kInvalidSong; // Playing now (kInvalidSong = silence)
        std::vector<mge::SampleId> m_sndSwing, m_sndHit, m_sndPlayerHit, m_sndBlock, m_sndParry, m_sndCrit;
        mge::SampleId m_lastTake{};
        mge::SampleId m_sndRest{}, m_sndSouls{}, m_sndRoll{}, m_sndClick{}, m_sndCast{}, m_sndChest{},
            m_sndDrink{}, m_sndBoom{}, m_sndGate{}, m_sndTell{};
        std::string m_message, m_bannerTitle, m_bannerSubtitle, m_bannerEpitaph;
        int m_prologueBlock = 0;
        float m_prologueStart = 0.0f;
        Screen m_prologueThen = Screen::Title;
        float m_messageTimer = 0.0f, m_bannerTimer = 0.0f;
        glm::vec3 m_lastPlayer{0.0f};
        float m_runTime = 0.0f;
        float m_clock = 0.0f;
        float m_deathTimer = 0.0f;
        float m_victoryTimer = 0.0f;
        float m_shake = 0.0f;
        float m_playerFlash = 0.0f, m_playerLastHealth = -1.0f;
        float m_slowTimer = 0.0f; // Real seconds of slow motion left (parry, boss felled, death)
        float m_slowScale = 1.0f;
        GhostBar m_playerGhost, m_bossGhost;
        std::vector<GhostBar> m_enemyGhosts;
        float m_fade = 0.0f;
        float m_restFlash = 0.0f;
        float m_emberTick = 0.0f;
        bool m_triggerHeld = false;
        // UI sizes, times the automatic scale (which already follows the window)
        struct UiSize {
            const char* name;
            float scale;
        };
        static constexpr UiSize kUiSizes[] = {
            {"Small", 0.8f}, {"Normal", 1.0f}, {"Large", 1.2f}, {"Huge", 1.4f}};
        // Frame timings (moving averages) and what the last frame drew, for the overlay and HD_BENCH
        struct PerfStats {
            std::chrono::steady_clock::time_point lastFrame = std::chrono::steady_clock::now();
            float frameMs = 16.7f, worstMs = 0.0f, cpuMs = 0.0f, waitMs = 0.0f;
            std::uint32_t draws = 0, shadowDraws = 0;
            std::uint64_t triangles = 0, frames = 0;
            std::size_t culled = 0, queued = 0;
            float windowWorst = 0.0f;
            float logicMs = 0.0f, updateMs = 0.0f, animateMs = 0.0f, cullMs = 0.0f;     // Averages
            float logicAcc = 0.0f, updateAcc = 0.0f, animateAcc = 0.0f, cullAcc = 0.0f; // This frame so far
            void frame(float ms, float cpu, float wait) {
                const float a = 0.05f;
                logicMs += (logicAcc - logicMs) * a;
                updateMs += (updateAcc - updateMs) * a;
                animateMs += (animateAcc - animateMs) * a;
                cullMs += (cullAcc - cullMs) * a;
                logicAcc = updateAcc = animateAcc = cullAcc = 0.0f;
                frameMs += (ms - frameMs) * a;
                cpuMs += (cpu - cpuMs) * a;
                waitMs += (wait - waitMs) * a;
                windowWorst = std::max(windowWorst, ms);
                if (++frames % 120 == 0) { // The worst frame of the last two seconds or so
                    worstMs = windowWorst;
                    windowWorst = 0.0f;
                }
            }
        } m_perf;
        // Adds the time of a scope to a PerfStats accumulator
        struct Timed {
            explicit Timed(float& into) : total(into) {}
            ~Timed() {
                total += std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start)
                             .count();
            }
            Timed(const Timed&) = delete;
            Timed& operator=(const Timed&) = delete;
            float& total;
            std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
        };
        mge::OcclusionBuffer m_occlusion{128, 64}; // Small: walls are big, and rasterizing costs per pixel
        std::vector<mge::Aabb> m_occluders;        // buildOccluders
        static constexpr float kOccluderRange = 40.0f; // Metres
        bool m_bench = false;                 // HD_BENCH: demo run without vsync, logging the numbers
        hd::Settings m_settings;              // Saved to settings.cfg next to the progress file
        int m_settingsTab = 0;                // General, Graphics, Advanced
        glm::ivec2 m_appliedResolution{0, 0}; // The last size set on the window
        bool m_appliedFullscreen = false;     // The window opens in a window
        std::filesystem::path m_settingsFile;
        bool m_settingsFromTitle = false;
        bool m_pickAct = false;
        bool m_bigMap = false;
        bool m_demo = false;
        bool m_showcase = false;
        bool m_unlockAll = false;
        bool m_showcaseReady = false;
        bool m_headless = false;
        int m_startDepth = 1;
        int m_demoTick = 0;
        std::string m_capturePath;
        int m_captureFrame = 90;
        float m_flickMouse = 0.0f, m_flickCooldown = 0.0f; // Lock-on target switching
        bool m_stickFlicked = false;
    };

} // namespace

mge::Application* mge::createApplication() {
    return new HollowDescentApp();
}
