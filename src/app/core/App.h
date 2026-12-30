#pragma once

// The app (the view): everything the player sees and hears. The class is declared here and its parts are
// defined by area in App*.cpp; the rules live in src/game and the view never decides gameplay.

#include "app/animation/Actor.h"
#include "app/animation/AnimLibrary.h"
#include "app/world/Kit.h"
#include "app/audio/Music.h"
#include "app/audio/Voice.h"
#include "app/core/AutoScale.h"
#include "app/core/Settings.h"
#include "app/ui/UiSkin.h"
#include "game/run/Bot.h"
#include "game/run/Game.h"
#include "game/core/Lore.h"
#include "game/meta/Progress.h"
#include <mge/graphics/DynamicMesh.h>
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

namespace hd::app {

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
        Shop,     // A soul altar's or the Peddler's wares
        Dialogue, // Multi-page NPC or Lore Tablet dialogue with Animalese speech
        Codex     // Persistent journal of discovered lore entries
    };

    // A health bar's "ghost": the recent damage, held for a moment and then drained toward the real value
    struct GhostBar {
        float ghost = 1.0f, last = 1.0f, hold = 0.0f;
        inline void update(float target, float dt) {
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
    inline const glm::vec4 kGhostColour{0.85f, 0.7f, 0.42f, 1.0f};
    inline const glm::vec4 kHealth{0.72f, 0.22f, 0.17f, 1.0f}, kStamina{0.37f, 0.57f, 0.32f, 1.0f};
    // Hit flash: enemies go white, the hero red, for about 0.15 s
    constexpr float kFlashFade = 7.0f;      // Per second
    constexpr float kFlashStrength = 0.85f; // At the moment of the blow
    inline const glm::vec3 kPlayerFlash{1.0f, 0.3f, 0.25f};

    // Where a body was at the last fixed step: drawn between that and now (time().alpha()), so motion is
    // smooth at any frame rate although the rules run at 60 Hz
    struct Pose {
        glm::vec3 position{0.0f};
        float yaw = 0.0f;
    };

    struct EnemyView {
        float warning = 0.0f; // Embers owed to the ring on the ground that warns of an area attack
        hd::Actor actor;
        float runTime = 0.0f; // Locomotion phase, in cycles
        float speed = 0.0f;   // Ground speed over the last steps (smoothed), m/s
        float idleOffset = 0.0f;
        int glintedAttack = -1;
        float flash = 0.0f;       // Hit flash, 1 → 0
        float lastHealth = -1.0f; // To notice the blows (the rules keep no hit timer)
        bool zombie = false;
        bool aura = false;
        hd::EnemyState heard = hd::EnemyState::Idle; // The state its voice last answered (alert, hurt)
        float voiceTimer = 6.0f;                     // Seconds to its next idle sound
        float flinch = 0.0f;                         // Seconds left of its upper-body flinch
        mge::ParticleEmitter auraEmitter;
    };

    // A wall or a pillar that is cut down while it hides the hero from the camera (AppAtmosphere.cpp)
    struct Cutaway {
        glm::vec2 center{0.0f}, half{0.0f}; // x, z
        bool wall = true, alongX = true;
        float amount = 0.0f; // 0 whole .. 1 cut
    };
    struct Torch {
        glm::vec3 flame{0.0f};
        mge::ParticleEmitter fire;
        int cutaway = -1; // Its wall, in m_cutaways
    };

    struct WeaponView {
        hd::WeaponId shown = hd::WeaponId::Count;
        std::vector<mge::Entity> entities;
        mge::Entity holder{};
    };

    // A clip played over an attack, in seconds of the clip: its blow (impact) lands at the rules' hitStart
    // and has gone through (follow) at hitEnd. impact < 0: the whole clip, stretched
    struct Swing {
        int clip = -1;
        float start = 0.0f, impact = -1.0f, follow = -1.0f, end = -1.0f;
    };
    // What a creature is made of, for the sparks and the sound of a blow
    enum class Hide : std::uint8_t {
        Flesh,
        Shell, // Stone and carapace
        Metal,
        Spirit
    };
    inline Hide hideOf(hd::EnemyKind kind) {
        switch (kind) {
        case hd::EnemyKind::Warrior:
        case hd::EnemyKind::Brute:
        case hd::EnemyKind::Golem: return Hide::Shell;
        case hd::EnemyKind::Husk:
        case hd::EnemyKind::ForgeColossus:
        case hd::EnemyKind::Warden: return Hide::Metal;
        case hd::EnemyKind::Mage:
        case hd::EnemyKind::Hexer:
        case hd::EnemyKind::Shade: return Hide::Spirit;
        default: return Hide::Flesh;
        }
    }
    inline glm::vec3 statusColour(hd::Status s) {
        switch (s) {
        case hd::Status::Burning: return {1.0f, 0.52f, 0.18f};
        case hd::Status::Poison: return {0.5f, 0.85f, 0.3f};
        case hd::Status::Frost: return {0.55f, 0.85f, 1.0f};
        case hd::Status::Bleed: return {0.85f, 0.12f, 0.14f};
        case hd::Status::Count: break;
        }
        return glm::vec3(1.0f);
    }
    // The edge of the weapon at one moment of a blow (AppTrails)
    struct TrailPoint {
        glm::vec3 base{0.0f}, tip{0.0f};
        float age = 0.0f;
    };
    // A number rising from a blow (the "Damage numbers" setting)
    struct DamageNumber {
        glm::vec3 position{0.0f};
        int value = 0;
        float weight = 1.0f, age = 0.0f;
    };
    // Clips of the hero rig that depend on the weapon in hand
    struct GripClips {
        int idle = -1, block = -1, riposte = -1, parry = -1, parryHit = -1;
        int carry = -1; // The arms that hold the weapon while moving
        bool carryBoth = false;
        std::array<Swing, 4> combo;
        Swing roll, run, heavy, skill;
    };
    struct HeroClips {
        int run, backpedal, strafeLeft, strafeRight, roll, hit, blockHit, drink, death, throwing, backstab;
    };

    inline std::string actName(int depth) {
        return std::string(hd::lore::stratumName(hd::actOf(depth)));
    }
    inline const char* romanAct(int act) {
        static const char* roman[hd::kActs] = {"I", "II", "III", "IV"};
        return roman[std::clamp(act, 0, hd::kActs - 1)];
    }
    inline const char* rarityName(hd::Rarity r) {
        switch (r) {
        case hd::Rarity::Common: return "Common";
        case hd::Rarity::Rare: return "Rare";
        case hd::Rarity::Cursed: return "Cursed";
        case hd::Rarity::Fusion: return "Fusion";
        }
        return "";
    }
    // --- Characters (all code-generated on the universal rig) ---

    using hd::Race;
    // The race's build on the shared rig: width (x, z) and height (y)
    inline glm::vec3 raceBuild(Race r) {
        switch (r) {
        case Race::Elf: return {0.96f, 1.03f, 0.96f};
        case Race::Orc: return {1.04f, 1.04f, 1.04f};
        default: return glm::vec3(1.0f);
        }
    }
    struct Appearance {
        Race race = Race::Human;
        bool female = false;
    };
    using WornArmor = std::array<hd::ArmorId, hd::kArmorSlotCount>; // Per slot (Count = nothing)
    inline std::string bodyModel(Race race, bool female) {
        static const char* names[] = {"human", "elf", "orc"};
        return std::string("body_") + names[std::size_t(race)] + (female ? "_female" : "_male");
    }
    inline bool hidesHair(hd::ArmorId helm) {
        return helm != hd::ArmorId::Count && helm != hd::ArmorId::ExileCrown &&
               helm != hd::ArmorId::ArcanistCirclet;
    }
    // The body segments under an armour piece: hidden so wider bodies (female, orc) never poke through.
    // Every piece is 100% modular across all classes (assets-src/custom/armor_kit.py).
    inline std::vector<std::string_view> hiddenUnder(hd::ArmorId a) {
        switch (hd::armorDef(a).slot) {
        case hd::ArmorSlot::Helm:
            if (a == hd::ArmorId::PlateHelm || a == hd::ArmorId::SentinelHelm) return {"seg_head"};
            return {};
        case hd::ArmorSlot::Chest:
            if (a == hd::ArmorId::ExileHarness) return {"seg_torso", "seg_hips"};
            if (a == hd::ArmorId::LeatherJerkin || a == hd::ArmorId::ChainHauberk ||
                a == hd::ArmorId::PlateCuirass || a == hd::ArmorId::SentinelCuirass)
                return {"seg_torso", "seg_hips", "seg_upperarm_l", "seg_upperarm_r"};
            return {"seg_torso",      "seg_hips",      "seg_upperarm_l",
                    "seg_upperarm_r", "seg_forearm_l", "seg_forearm_r"};
        case hd::ArmorSlot::Gauntlets: return {"seg_forearm_l", "seg_forearm_r", "seg_hand_l", "seg_hand_r"};
        case hd::ArmorSlot::Greaves:
            return {"seg_hips",   "seg_thigh_l", "seg_thigh_r", "seg_shin_l",
                    "seg_shin_r", "seg_foot_l",  "seg_foot_r"};
        default: return {};
        }
    }
    // Grips on the universal rig's hands (T-pose: the hand's X is up, Y along the arm, Z forward). Weapons
    // point along their +Y with the grip at the origin
    inline mge::Transform rightGrip() {
        mge::Transform t;
        t.position = {-0.03f, 0.08f, 0.0f};
        t.rotation = glm::angleAxis(kPi * 0.5f, glm::vec3(1.0f, 0.0f, 0.0f));
        return t;
    }
    inline mge::Transform leftGrip() {
        mge::Transform t;
        t.position = {0.03f, 0.08f, 0.0f};
        t.rotation = glm::angleAxis(kPi * 0.5f, glm::vec3(1.0f, 0.0f, 0.0f));
        return t;
    }
    // The Crimson Flask in the left hand while drinking (its neck along the fingers, like a hilt)
    inline mge::Transform flaskGrip() {
        mge::Transform t;
        t.position = {0.03f, 0.09f, -0.02f};
        t.rotation = glm::angleAxis(-kPi * 0.5f, glm::vec3(1.0f, 0.0f, 0.0f));
        return t;
    }
    inline mge::Transform shieldGrip() {
        // The shield's face (+Z) on the back of the hand, its top (+Y) along the thumb
        mge::Transform t;
        t.position = {-0.07f, 0.03f, 0.0f};
        t.rotation = glm::quat_cast(glm::mat3(glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f),
                                              glm::vec3(-1.0f, 0.0f, 0.0f)));
        return t;
    }

    // How an enemy looks (native abyss creature models)
    struct EnemyLook {
        std::string body;
        std::vector<std::string> parts;
        std::string right, left; // Weapon models by name ("" = none)
        bool shield = false;     // The left model is a shield
        bool zombie = false;     // Shambles (zombie clips)
    };
    inline EnemyLook lookFor(EnemyKind kind, std::size_t /*variant*/) {
        // The brood (assets/game/characters/crt_*.glb, made by assets-src/custom/creatures.py): natural
        // weapons only. The bosses are their elders (the rules scale them up)
        switch (kind) {
        case EnemyKind::Minion: return {"crt_crawler", {}, "", "", false, true}; // Shambles and claws
        case EnemyKind::Skitterer: return {"crt_skitterer", {}, "", "", false, true};
        case EnemyKind::Warrior: return {"crt_carapace", {}, "", "", false, false};
        case EnemyKind::Rogue: return {"crt_stalker", {}, "", "", false, false};
        case EnemyKind::Lancer: return {"crt_lancer", {}, "", "", false, false};
        case EnemyKind::Mage: return {"crt_echo", {}, "", "", false, false};
        case EnemyKind::Spitter: return {"crt_spitter", {}, "", "", false, false};
        case EnemyKind::Husk: return {"crt_husk", {}, "", "", false, true};
        case EnemyKind::Golem: return {"crt_golem", {}, "", "", false, false};
        case EnemyKind::Shade: return {"crt_shade", {}, "", "", false, false};
        case EnemyKind::Brute: return {"crt_shellback", {}, "", "", false, false};
        case EnemyKind::Hexer: return {"crt_matron", {}, "", "", false, false};
        case EnemyKind::Stalker: return {"crt_gilded", {}, "", "", false, false};
        case EnemyKind::AbyssalWeaver: return {"crt_weaver", {}, "", "", false, false};
        case EnemyKind::ForgeColossus: return {"crt_colossus", {}, "", "", false, false};
        case EnemyKind::Warden: return {"crt_warden", {}, "", "", false, false};
        default: return {"crt_crawler", {}, "", "", false, true};
        }
    }

    // How a menu's row looks (HollowDescentApp::row)
    struct RowLook {
        std::string id;    // Its own (default: the label)
        std::string icon;  // A model's name
        std::string note;  // A second, muted line
        std::string value; // At the right
        glm::vec4 colour = ink::kText, valueColour = ink::kText;
        bool enabled = true; // false: faded (it can still be chosen, to read about it)
        bool marked = false; // The lozenge stays
        bool centred = false;
        float height = 0.0f; // 0: by its lines
        mge::ui::Size width = mge::ui::Size::fill();
    };

    class HollowDescentApp : public mge::Application {
    public:
        HollowDescentApp();

    protected:
        bool onInit() override;

        void onFixedUpdate(float) override;

        // The act's exploring theme, the boss theme while a boss fights, silence after a boss or death
        void updateMusic();

        void onUpdate(float dt) override;

        void onRender() override;

        void onShutdown() override;

    private:
        static mge::ApplicationConfig makeConfig();

        // Running from the build tree: the models are in the source tree's assets/
        static void useSourceAssetsIfNeeded();

        void bindInput();
        void debugKeys(); // HD_KEYS

        void makeEmitters();

        void makeSounds();

        // --- Runs and floors ---

        void newRun(hd::PlayerClass playerClass, int startAct);

        // The hero of a class wearing `armor`: the chosen race and body, the worn pieces
        // (assets/game/characters/armor_<piece>.glb) over what is left of the class's clothes, and the body
        // segments under both hidden
        void spawnHero(hd::Actor& actor, hd::PlayerClass playerClass, const Appearance& look,
                       const WornArmor& armor);
        // armor_<name>.glb: "Leather Cap" -> armor_leather_cap
        static std::string armorModel(hd::ArmorId a);
        WornArmor wornArmor() const;
        // The hero as the rules have it now (again when the armour changes)
        void respawnPlayer();

        // A weapon in the right hand, and a second one or the shield in the left
        void attachGear(hd::Actor& actor, hd::WeaponId weapon, hd::ArmorId shield,
                        std::vector<hd::Attachment>& out);
        static std::string pieceModel(hd::ArmorId a);
        static const char* shieldModel(hd::ArmorId a);

        // A body on the universal rig, its outfit pieces and hair as layers, the shared animations
        void spawnHumanoid(hd::Actor& actor, const std::string& body, const std::vector<std::string>& parts,
                           const std::string& hair = "", const std::vector<std::string_view>& hidden = {});

        // Our own weapon models: assets/game/weapons/wpn_<name>.glb (e.g. wpn_sword, wpn_greataxe)
        static std::string ownWeapon(hd::WeaponId w);
        const mge::GpuModel& weaponModel(hd::WeaponId w) const;

        // HD_SHOWCASE: every enemy kind twice (both looks) in a row in the boss room, facing the player
        void setupShowcase();

        void saveProgress();

        // Weapons in the hero's hands follow the rules' weapon slot
        void refreshPlayerGear();
        void pickSwings(GripClips& g, const hd::WeaponDef& weapon) const; // AppSwings.cpp
        void playSkill(float t);
        void warnArea(EnemyView& v, const hd::Enemy& e, float dt);
        void playSwing(const Swing& s, float t, const hd::AttackDef& a);
        // The weapon's trail (AppTrails.cpp)
        void updateTrails(float dt);
        void buildTrails();
        void drawTrails();
        auto weaponTip(hd::WeaponId weapon) const -> float;
        // A blow landing on a creature: sparks, sound and shake by its weight and what it hit
        void blowLands(const hd::Event& e);
        void statusMarks(const hd::Enemy& e, const glm::vec2& at);
        void damageNumbers(const glm::mat4& viewProj, const glm::vec2& screen);

        void clearFloor();

        // A static model at a place; its entities are the floor's (destroyed with it). Returns all of them,
        // the holder first
        std::vector<mge::Entity> place(const mge::GpuModel& model, const glm::vec3& position, float yaw,
                                       float scale = 1.0f);
        static mge::Entity nodeEntity(const mge::GpuModel& model, const std::vector<mge::Entity>& placed,
                                      std::string_view name);

        void buildFloor();

        void addEnemyView();

        int attackClip(const hd::Actor& actor, const hd::Enemy& e, bool zombie) const;

        // --- Events ---

        void showMessage(const std::string& text, float seconds = 3.5f);
        void showBanner(const std::string& title, const std::string& subtitle,
                        const std::string& epitaph = "");

        void startPrologue(Screen then);
        void endPrologue();

        // Slows the world for `seconds` of real time (the strongest request wins while one is running)
        void slowMotion(float scale, float seconds);

        void updateSlowMotion();
        void updateAutoScale();
        static const char* carryClip(hd::WeaponId weapon);

        void onEvent(const hd::Event& e);

        // A sound effect: its takes (one is picked at random) and the bus it plays on (effects get the room's
        // reverb, the interface doesn't)
        struct Sound {
            std::vector<mge::SampleId> takes;
            mge::AudioBus bus = mge::AudioBus::Effects;
        };
        // One of a sound's takes (never the same one twice in a row), its pitch and level varied a little
        void play(const Sound& sound, float gain);
        // The same, heard from `where`: panned to its side of the camera and quieter far away
        void play(const Sound& sound, float gain, const glm::vec3& where, float pitch = 1.0f);
        void playVoice(const Sound& sound, float gain, float pan, float lowpassHz = 0.0f, float pitch = 1.0f);
        // assets/game/sfx/sfx_<name>_<n>.wav (n = 1, 2, ...), or the synth preset when there are none
        Sound loadTakes(const std::string& name, const mge::SfxParams& fallback,
                        mge::AudioBus bus = mge::AudioBus::Effects);
        // The stone room every effect sounds in: a reverb on the effects bus, longer in the deeper strata
        void setRoomReverb(int act);
        // The soundscape (audio/AppSoundscape.cpp): footsteps by surface, the strata's ambience
        enum class Surface : std::uint8_t {
            Stone,
            Earth,
            Wood,
            Metal,
            Crystal,
            Count
        };
        Surface surfaceAt(const glm::vec3& p) const;
        void footstep(float speed);
        void updateAmbience(float dt);
        // A creature's voice (alert on noticing the hero, hurt when staggered, idle now and then) and its
        // footfalls, given its locomotion phase before and after this frame
        void creatureSounds(EnemyView& v, const hd::Enemy& e, float dt);
        void creatureFootfall(const hd::Enemy& e, float phaseBefore, float phaseAfter, bool walking);

        // An enemy the hero can see: no wall between them
        bool visible(const hd::Enemy& e) const;

        void toggleLockOn();

        // While locked on, a flick of the mouse (or the right stick) to one side moves the lock to the
        // nearest enemy on that side. Slow drift is forgotten; a short cooldown stops one flick from skipping
        // several
        void flickLockOn(float mouseX, float stickX, float dt);

        void updateLockOn(float dt);

        // HD_SCREEN: opens a menu over the run, for captures of the UI
        // HD_UNLOCK: every class and starting act, for testing (the save keeps its real unlocks)
        int actsUnlocked() const;

        void openScreen(int screen);

        void openRelicChoice();

        // HD_DEMO: fight the nearest creature, open chests, head for the boss and the trapdoor
        hd::Input demoInput();

        // --- Animation ---

        void animate(float dt);
        void snapshotPoses();  // Before a fixed step
        void measureSteps();   // After it: how fast everything moved
        Pose heroPose() const; // Interpolated for drawing
        Pose enemyPose(std::size_t i) const;

        // --- Rendering ---

        mge::Lighting lighting() const;

        // --- Class select preview: the hero as the class, race and body chosen, turning on a stage far below
        // the dungeon (nothing of a floor is in view) ---

        static constexpr glm::vec3 kPreviewSpot{0.0f, -500.0f, 0.0f};

        void updatePreview(float dt);

        void renderPreview(mge::CommandBuffer& cmd, SDL_GPUTexture* target, std::uint32_t width,
                           std::uint32_t height);

        void updateSight(const glm::mat4& viewProj, float aspect);

        // The air and the camera's view of the hero (AppAtmosphere.cpp)
        mge::VolumetricFogSettings mist() const;
        void updateRim(const glm::mat4& viewProj, float fovY);
        void addCutaway(const hd::Piece& piece, const std::vector<mge::Entity>& placed);
        void updateCutaways(const glm::vec3& eye);
        void applyCutaways();
        bool cutThrough(const mge::Aabb& box) const;
        void renderTo(mge::CommandBuffer& cmd, SDL_GPUTexture* target, std::uint32_t width,
                      std::uint32_t height);

        // --- UI ---

        void drawUi(mge::CommandBuffer& cmd, SDL_GPUTexture* target, std::uint32_t width,
                    std::uint32_t height, const glm::mat4& viewProj);

        void backgroundShade(const glm::vec2& screen);
        void band(const glm::vec2& screen, float y, float height, float alpha);
        void banner(const glm::vec2& screen);
        // Text centred on the screen; `size` in pixels at 1280 x 720 (the UI scale applies)
        void centeredText(const glm::vec2& screen, const std::string& text, float y, float size,
                          const glm::vec4& color, bool title = false);
        void centredLines(const glm::vec2& screen, const std::string& text, float y, float size, float width,
                          const glm::vec4& color, bool shade);
        void bigText(const glm::vec2& screen, const std::string& text, const glm::vec3& color, float alpha);

        // Isaac-style map: the rooms you have seen, the boss room always (so you know where to go)
        void minimap(const glm::vec2& screen);

        // The HUD: light, no panels (AppHud.cpp)
        void hud(const glm::mat4& viewProj, const glm::vec2& screen);
        void heroBars();
        void heldItems(const glm::vec2& screen);
        void thinBar(const mge::ui::Rect& r, float fraction, float ghost, const glm::vec4& colour, bool ends);
        void hudLine(float y, const std::string& text, const char* action); // action: its key is shown first

        // Logical pixels (laid out for 1280 x 720) to screen pixels
        float px(float v) const;

        // --- Widgets (AppWidgets.cpp): the stone and ember of the menus ---

        static constexpr float kBodySize = 20.0f, kNoteSize = 16.5f; // Text, pixels at 1280 x 720
        enum class Panel : std::uint8_t {
            Slab, // Carved stone
            Bare  // Nothing behind (the HUD, cards)
        };
        void applySkin();
        // A panel sized for 1280 x 720, scaled with the window; when its content is taller than the screen it
        // shrinks (measured the frame before) until it fits, so its last button never ends up off screen
        void beginMenu(std::string_view id, mge::ui::Anchor anchor, glm::vec2 size,
                       mge::ui::Axis axis = mge::ui::Axis::Column, glm::vec2 offset = glm::vec2(0.0f),
                       Panel panel = Panel::Slab);
        void endMenu();
        void textIn(const mge::ui::Rect& r, std::string_view text, const glm::vec4& colour, float size,
                    mge::ui::Align align = mge::ui::Align::Left, bool title = false);
        float paragraph(const mge::ui::Rect& r, std::string_view text, const glm::vec4& colour, float size,
                        mge::ui::Align align = mge::ui::Align::Left);
        void menuTitle(const std::string& text);
        void divider();
        void heading(const std::string& text);
        void helpLine();
        void lozenge(const glm::vec2& centre, float size, const glm::vec4& tint = glm::vec4(1.0f));
        void drawIcon(const mge::ui::Rect& r, const std::string& model,
                      const glm::vec4& tint = glm::vec4(1.0f));
        auto readable(float size) const -> float;
        // Keys (AppControls.cpp)
        auto boundTo(const std::string& action, bool pad) const -> std::string;
        auto withKeys(std::string_view text) const -> std::string;
        void keySettings();
        auto captureControl() -> bool;
        void rebind(const std::string& action, int direction, const mge::InputBinding& to);
        void saveControls() const;
        void loadControls(const std::filesystem::path& file);
        void accessSettings();
        auto copiedSeed() const -> std::optional<std::uint32_t>;
        // Log and crash reports (AppReports.cpp)
        void startReports(const std::filesystem::path& folder);
        void noteRun();
        void keyGlyph(const glm::vec2& centre, float height, const char* action, float alpha = 1.0f);
        static std::string consumableModel(hd::Consumable c);
        std::string offerModel(const hd::Offer& offer) const;

        // Something to choose, as it was this frame
        struct Hit {
            mge::ui::Rect rect;
            mge::ui::WidgetId id = 0;
            bool pressed = false, hovered = false;
            bool chosen = false; // It has the focus: the only one drawn as ember
        };
        Hit hit(const std::string& id, float height, mge::ui::Size width = mge::ui::Size::fill(),
                bool horizontal = false, bool first = true); // first: it may take the focus on opening
        mge::ui::Rect rowBack(const Hit& h, bool marked);
        Hit row(const std::string& label, const RowLook& look = {});
        bool option(const std::string& label);
        int optionsRow(const std::vector<std::string>& labels);
        Hit card(const std::string& id, const std::string& icon, const std::string& name,
                 const std::string& kind, const glm::vec4& kindColour, const std::string& text);
        bool backPressed() const;
        // Settings: their name at the left, the value at the right; true when it changed. `help` is shown at
        // the foot of the menu while they are chosen
        mge::ui::Rect settingRow(const char* label, const char* help, Hit& h);
        bool stepper(const char* label, int& index, const std::vector<std::string>& names,
                     const char* help = "");
        bool toggle(const char* label, bool& value, const char* help = "");
        bool valueSlider(const char* label, float& value, float min, float max, float step,
                         const std::string& shown, const char* help = "");
        void tabs(int& open, const std::vector<std::string>& names);

        // Common window sizes that fit, title bar included, in the usable area of the window's monitor
        std::vector<glm::ivec2> resolutions() const;
        static std::string percent(float v);

        // Frame rate (and, detailed, where the time goes) at the top of the screen
        void perfOverlay();

        // Muted, wrapped to the panel
        void note(const std::string& text, bool centered = false);
        void wrapped(const std::string& text, const glm::vec4& colour = ink::kText);

        // The title: a quiet floor behind it, its hero by the bonfire (nobody plays it)
        void openTitle();
        mge::Transform titleCamera() const;
        void titleMenu();

        // The prologue's buttons (its text is drawn by drawUi): next block, or skip it all
        void prologueMenu();

        void classMenu();

        void relicMenu();

        void pauseMenu();

        void settingsMenu();
        void closeSettings();
        // One per tab; true when the graphics changed
        bool generalSettings();
        bool graphicsSettings();
        void soundSettings();
        void controlSettings();
        void interfaceSettings();
        bool advancedSettings();
        void applyAudio();

        // Window sizes that fit this monitor; the current size first when it is none of them
        bool resolutionStepper();

        // A soul count that stays short: 9,999 / 12.3k / 456k / 7.8M
        static std::string amount(long long n);

        static std::string decimal(float v, int places);

        // The display and graphics settings onto the window, the swapchain, the shadows and the
        // post-processing
        void applyGraphics();

        void soulsLine(const std::string& costName, int cost);
        void flushEvents();
        void bonfireMenu();

        void openInventory(Screen from);

        // Equipment and the bag: seen anywhere, changed only at a bonfire (click a piece to put it on or
        // take it off)
        // "Str 2  Dex 2  x1.04": what a weapon asks (short ones marked) and what it gets from the attributes
        static std::string weaponNeeds(const hd::Game& g, hd::WeaponId w);

        static std::string pieceNote(hd::ArmorId a, bool slot);
        void inventoryMenu();

        void forgeMenu();

        // A shop item's name and what it does
        std::pair<std::string, std::string> offerText(const hd::Offer& offer) const;

        void openShop(hd::Shop shop);

        void shopMenu();

        void startDialogue(hd::lore::Dialogue dialogue, VoiceProfile voice, Screen returnTo);
        void dialogueMenu();
        void openCodex(Screen from);
        void codexMenu();

        // What the altar offers floats over its table, turning slowly
        void drawAltarWares();

        // Draws a static model's meshes at `transform` (for things that come and go every frame)
        void drawModel(const mge::GpuModel& model, const glm::mat4& transform);
        // One node's meshes (`transform` places the model)
        // Frustum and occlusion culling of m_queue; the walls (their collision boxes, a little smaller, so
        // always inside the stone) are the occluders. Returns how many items were removed
        std::size_t cullHidden(const glm::mat4& viewProj, const glm::vec3& eye);
        // Characters: those that can't matter to the picture are neither posed nor drawn (AppCulling.cpp)
        void setSeen(const glm::mat4& view, float fovY, float aspect);
        bool nearView(const mge::Sphere& body) const;
        static mge::Sphere boundsOf(const glm::vec3& feet, float scale);
        void eachActor(const std::function<void(hd::Actor&, const mge::Sphere&)>& visit);
        void hideActors(const std::function<bool(const mge::Sphere&)>& keep);
        void showActors();
        void renderShadows(mge::CommandBuffer& cmd, const glm::mat4& view, float fovY, float aspect,
                           const glm::vec3& sun, bool skinned);

        // The floor's occluders: its full-height walls, a little inside the stone, with the walls in a line
        // merged into one long box (a few dozen boxes instead of hundreds)
        void buildOccluders();

        void drawNode(const mge::GpuModel& model, const mge::GpuModelNode& node, const glm::mat4& transform);

        void endMenuFor(const char* id, const std::string& summary, const char* again);
        void deathMenu();

        void victoryMenu();

        void resume();

        // The middle of a model's meshes (or of one mesh node), in model space
        static glm::vec3 modelCentre(const mge::GpuModel& model, int only = -1);
        // An armour piece lying on the floor, centred on `at`: as worn (rest pose), except pairs (gloves,
        // boots...), whose halves are worn far apart and lie side by side
        // prop_relic_<name>.glb: "Assassin's Mark" -> prop_relic_assassins_mark
        static std::string relicModel(hd::Relic r);
        void drawPickup(const mge::GpuModel& model, const glm::mat4& at);

        void capture(std::uint32_t width, std::uint32_t height);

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
        hd::Attachment m_heldFlask; // The flask in the hero's hand, only while drinking
        struct PreviewKey {
            int playerClass = -1; // -1: no preview
            Race race = Race::Human;
            bool female = false;
            WornArmor armor{};
            hd::WeaponId weapon = hd::WeaponId::Count;
            bool operator==(const PreviewKey& o) const {
                return playerClass == o.playerClass && race == o.race && female == o.female &&
                       armor == o.armor && weapon == o.weapon;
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
        float m_menuWidth = 0.0f; // Inside the open panel
        UiSkin m_skin;
        std::string m_help;          // The chosen setting's, this frame
        glm::vec2 m_lastMouse{0.0f}; // The mouse takes the focus only when it moves
        bool m_mouseMoved = false;
        mge::ui::WidgetId m_dragged = 0;    // The slider the mouse holds
        mge::ui::WidgetId m_shownFocus = 0; // To notice that the choice moved
        Screen m_shownScreen = Screen::Title;
        float m_menuGuard = 0.0f; // Seconds left of ignoring the buttons (a menu that opens in a fight)
        int m_codexEntry = 0;
        bool m_backdrop = false; // m_game is only what is seen behind the title
        float m_titleYaw = 0.0f, m_titleDistance = 5.0f;
        hd::WeaponId m_gearWeapon = hd::WeaponId::Count;
        bool m_gearShield = false;
        WornArmor m_gearArmor{}; // The armour the hero's actor was built with
        HeroClips m_heroClips{};
        GripClips m_gripClips{};
        std::array<std::vector<TrailPoint>, 2> m_trails; // Right hand, left hand
        mge::DynamicMesh m_trailMesh;
        bool m_trailShown = false;
        glm::vec3 m_kick{0.0f}; // The view pushed along a blow, metres, springing back
        std::vector<DamageNumber> m_damageNumbers;
        std::vector<EnemyView> m_enemyViews;
        std::vector<mge::Entity> m_floorEntities;
        std::vector<mge::Entity> m_chestCoins, m_spikes, m_gates;
        std::vector<hd::Actor> m_chestActors; // Chests (animated)
        hd::Actor m_merchant;                 // The Peddler (when the floor has him)
        float m_merchantYaw = 0.0f, m_merchantNod = 0.0f;
        hd::Actor m_lyra; // Archivist Lyra (odd depths)
        float m_lyraYaw = 0.0f;
        hd::Actor m_krag; // Forgemaster Krag (forge / even depths)
        float m_kragYaw = 0.0f;
        hd::Shop m_shop = hd::Shop::Altar; // The one open on Screen::Shop
        std::string m_shopLine;            // What it says to you
        TypewriterSpeech m_speech;         // Active dialogue / prologue / peddler typewriter + voice blips
        TypewriterSpeech m_bossSpeech;     // Non-blocking Custodian boss-entry subtitle + voice
        float m_bossLineTimer = 0.0f;
        hd::lore::Dialogue m_dialogue;
        VoiceProfile m_dialogueVoice = VoiceProfile::Narrator;
        int m_dialoguePage = 0;
        Screen m_dialogueReturn = Screen::Game;
        Screen m_codexFrom = Screen::Title;
        std::vector<float> m_chestOpenTime;
        std::vector<std::vector<mge::Entity>> m_props;
        std::vector<WeaponView> m_weaponViews;
        std::vector<mge::Entity> m_itemViews; // Holders of the floor items (Map, Compass, Lantern)
        mge::Entity m_grateOpen{}, m_grateClosed{};
        std::vector<Torch> m_torches;
        std::vector<Cutaway> m_cutaways;
        std::vector<int> m_cutawayOf; // By entity index: which one it belongs to, or -1
        std::vector<int> m_cutting;   // In the way in this frame
        std::vector<mge::DrawItem> m_cutQueue;
        float m_cutawayClock = 0.0f;
        mge::ThirdPersonCamera m_camera;
        int m_lockedEnemy = -1;
        float m_lockHidden = 0.0f; // Seconds the locked enemy has been behind a wall
        std::unique_ptr<mge::PostProcess> m_post;
        int m_sightPass = -1; // The dungeon sight pass (render/shaders/dungeon_sight.frag), -1 if it failed
        int m_rimPass = -1;   // The characters' rim light (render/shaders/character_rim.frag)
        std::unique_ptr<mge::MeshRenderer> m_renderer;
        std::unique_ptr<mge::Renderer2D> m_ui2d;
        std::unique_ptr<mge::ParticleRenderer> m_particles;
        std::unique_ptr<mge::JointPalette> m_palette;
        std::unique_ptr<mge::InstanceBuffer> m_instances;
        std::unique_ptr<mge::InstanceBuffer> m_shadowInstances; // renderShadows
        std::unique_ptr<mge::ShadowMap> m_shadows;
        mge::RenderQueue m_queue;
        mge::GpuMesh m_boltMesh, m_playerBoltMesh, m_soulMesh, m_healMesh;
        Screen m_inventoryFrom = Screen::Game;
        mge::ParticleEmitter m_fire, m_sparks, m_glint, m_boltTrail, m_dust, m_embers, m_ring, m_beacon,
            m_warn;
        std::uint32_t m_warnStep = 0;
        mge::ParticleEmitter m_blood, m_chips, m_wisps; // What a blow throws off flesh, stone and spirits
        mge::ui::Context m_ui;
        Screen m_screen = Screen::Title;
        std::array<mge::SongId, hd::kActs> m_songExplore{mge::kInvalidSong, mge::kInvalidSong,
                                                         mge::kInvalidSong, mge::kInvalidSong};
        std::array<mge::SongId, hd::kActs> m_songBoss{mge::kInvalidSong, mge::kInvalidSong, mge::kInvalidSong,
                                                      mge::kInvalidSong};
        mge::SongId m_song = mge::kInvalidSong; // Playing now (kInvalidSong = silence)
        // Sound effects (assets-src/custom/sfx_kit.py), one per kind of event
        Sound m_sndSwing, m_sndSwingHeavy, m_sndHit, m_sndCrit, m_sndPlayerHit, m_sndBlock, m_sndParry,
            m_sndGuardBreak, m_sndRoll, m_sndTell, m_sndKill, m_sndCast, m_sndBoom; // Combat
        Sound m_sndHitShell, m_sndHitMetal, m_sndHitSpirit, m_sndCharged, m_sndBloodBurst, m_sndShatter,
            m_sndSteam;
        Sound m_sndSouls, m_sndPickup, m_sndDrink, m_sndRest, m_sndRelic, m_sndBuy, m_sndForge, m_sndChest,
            m_sndGate, m_sndPropBreak, m_sndEquip, m_sndSecondWind; // World
        Sound m_sndClick;                                           // Interface
        std::array<Sound, std::size_t(Surface::Count)> m_sndStep;   // Footsteps by Surface
        Sound m_sndStepMail;                                        // Heavy armour shifting, over a step
        std::array<Sound, hd::kActs> m_sndAmbBed;                   // Each stratum's looping bed
        Sound m_sndAmbDrip, m_sndAmbCreak, m_sndAmbClang, m_sndAmbHiss, m_sndAmbChime, m_sndAmbStones;
        struct CreatureVoice {
            Sound alert, hurt, idle;
        };
        std::array<CreatureVoice, 3> m_crtVoices; // Beast, spirit, construct
        Sound m_sndCrtStepHeavy, m_sndCrtStepLight;
        float m_lastAlert = -1.0f;     // When a creature last cried out (a pack noticing at once: one voice)
        mge::VoiceHandle m_ambVoice{}; // The bed playing now
        int m_ambAct = -1;             // Its stratum (-1: none)
        float m_ambGain = 0.0f;        // Its fade, 0..1
        float m_ambNext = 3.0f;        // Seconds to the next distant sound
        mge::SampleId m_lastTake{};
        std::uint32_t m_sfxRandom = 0x9e3779b9u; // Picks takes and varies pitch (xorshift)
        int m_reverbAct = -1;                    // The stratum the reverb is set for
        glm::vec3 m_listener{0.0f}, m_listenerRight{1.0f, 0.0f, 0.0f}; // The camera, for positioned sounds
        std::string m_message, m_bannerTitle, m_bannerSubtitle, m_bannerEpitaph;
        int m_prologueBlock = 0;
        float m_prologueStart = 0.0f;
        Screen m_prologueThen = Screen::Title;
        float m_messageTimer = 0.0f, m_bannerTimer = 0.0f;
        float m_runTime = 0.0f; // The hero's locomotion phase, in cycles
        Pose m_heroPrev;        // At the step before the last one (see Pose)
        std::vector<Pose> m_enemyPrev;
        glm::vec2 m_heroVelocity{0.0f}; // Ground velocity over the last step, m/s
        float m_heroSpeed = 0.0f;       // Smoothed
        float m_clock = 0.0f;
        float m_deathTimer = 0.0f;
        float m_victoryTimer = 0.0f;
        float m_shake = 0.0f;
        float m_benchGame = 0.0f; // Seconds of game since the benchmark's last line
        std::chrono::steady_clock::time_point m_benchStart{};
        float m_punch = 0.0f; // The view closes in for an instant (a parry), 1..0
        hd::AutoScale m_autoScale;
        float m_playerFlash = 0.0f, m_playerLastHealth = -1.0f;
        float m_heroFlinch = 0.0f; // Seconds left of the hero's upper-body flinch
        float m_slowTimer = 0.0f;  // Real seconds of slow motion left (parry, boss felled, death)
        float m_slowScale = 1.0f;
        GhostBar m_playerGhost, m_bossGhost;
        std::vector<GhostBar> m_enemyGhosts;
        float m_fade = 0.0f;
        float m_restFlash = 0.0f;
        float m_emberTick = 0.0f;
        bool m_triggerHeld = false, m_skillTriggerHeld = false;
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
            std::size_t culled = 0, queued = 0, hiddenActors = 0;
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
        static constexpr float kFogEnd = 38.0f;        // Metres from the eye where the fog hides everything
        static constexpr float kSightReach = kFogEnd + 1.0f;
        static constexpr float kShadowReach = 6.0f; // How far a creature's shadow falls from it
        mge::Frustum m_seen;                        // Of the last frame drawn (setSeen)
        bool m_seenSet = false;
        std::vector<mge::Aabb> m_shadowBounds; // Per batch of renderShadows
        std::vector<std::pair<mge::SkinnedModelComponent*, std::vector<glm::mat4>>> m_hiddenSkins;
        bool m_bench = false;                 // HD_BENCH: demo run without vsync, logging the numbers
        hd::Settings m_settings;              // Saved to settings.cfg next to the progress file
        int m_settingsTab = 0;                // See settingsMenu
        glm::ivec2 m_appliedResolution{0, 0}; // The last size set on the window
        bool m_appliedFullscreen = false;     // The window opens in a window
        std::filesystem::path m_settingsFile;
        bool m_settingsFromTitle = false;
        std::optional<std::uint32_t> m_chosenSeed;
        bool m_seedCopied = false;
        int m_rebinding = -1; // The control waiting for its new key (AppControls.cpp)
        bool m_rebindWait = false;
        std::filesystem::path m_controlsFile, m_crashFolder;
        std::string m_crashNotice; // On the title, after a crash
        std::string m_lessonText;
        int m_descent = 0; // The descent level chosen
        bool m_pickAct = false;
        bool m_bigMap = false;
        bool m_demo = false;
        bool m_showcase = false;
        bool m_unlockAll = false;
        bool m_showcaseReady = false;
        bool m_headless = false;
        int m_startDepth = 1;
        hd::Bot m_bot;
        std::string m_capturePath;
        int m_captureFrame = 90;
        float m_flickMouse = 0.0f, m_flickCooldown = 0.0f; // Lock-on target switching
        bool m_stickFlicked = false;
    };

} // namespace hd::app
