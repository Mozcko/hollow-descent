#pragma once

#include "game/core/Lessons.h"
#include "game/world/Dungeon.h"
#include "game/enemies/Enemy.h"
#include "game/player/Player.h"
#include "game/core/Rules.h"

#include <mge/core/Random.h>

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>
#include <string>
#include <vector>

// The rules of a run, headless and deterministic at 60 Hz.
// Player: light combos, heavies, a shield block with parries and guard breaks, ripostes and backstabs, a
// dodge roll with i-frames, healing flasks, two weapon slots. Enemies: creatures that notice, chase along the
// navmesh, attack in readable windows or cast bolts from range; elites with modifiers; a boss at the end of
// every floor behind closing gates. Relic choices from chests, traps, breakable props. Permadeath: dying ends
// the run.
namespace hd {

    enum class RunOutcome : std::uint8_t {
        Running,
        Died,
        Victory
    };

    struct RunConfig {
        PlayerClass playerClass = PlayerClass::Knight;
        int startAct = 0; // Later acts start with relic picks and souls to catch up
        Race race = Race::Human;
        int descent = 0;      // The descent level (core/Risk.h): 0..kDescentLevels
        bool lessons = false; // The first floor's tablets teach (core/Lessons.h)
    };

    struct Input {
        glm::vec2 move{0.0f}; // World xz direction (camera-relative, from the view), length ≤ 1
        bool light = false;   // Pressed this step
        bool heavy = false;
        bool heavyHeld = false; // The heavy's button still down: holds the blow back to charge it
        bool roll = false;
        bool skill = false; // The weapon's skill
        bool interact = false;
        bool flask = false;
        bool swap = false;  // Switch weapon slots
        bool item = false;  // Use the selected consumable
        bool block = false; // Held; a light pressed while blocking parries
        // Locked on: the player faces lockYaw (strafing) and attacks towards it
        bool lockOn = false;
        float lockYaw = 0.0f;
    };

    enum class BoltKind : std::uint8_t {
        Magic,
        Knife,      // Thrown, straight
        Firebomb,   // Thrown in an arc; bursts in fire where it lands
        FrostFlask, // Thrown in an arc; chills and slows foes in an area
        VenomDart,  // Thrown, straight; poisons over time
        AcidBomb    // Enemy Spitter projectile; leaves poison pool / hurts hero
    };
    struct Bolt {
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
        float damage = 0.0f;
        float life = 0.0f;
        bool fromPlayer = false;
        BoltKind kind = BoltKind::Magic;
        Status status = Status::Count; // What it leaves on what it hits
        EnemyKind shooter = EnemyKind::Count;
    };

    // Fire on the ground: embers from rolls (hurt enemies) or burning elites (hurt the player)
    struct Hazard {
        glm::vec3 position{0.0f};
        float radius = 1.0f;
        float life = 3.0f;
        bool hurtsPlayer = false;
    };

    struct Chest {
        glm::vec3 position{0.0f};
        float yaw = 0.0f;
        ChestKind kind = ChestKind::Wooden;
        bool opened = false;
    };

    struct WeaponPickup {
        glm::vec3 position{0.0f};
        WeaponId weapon = WeaponId::Sword;
        bool taken = false;
        int level = 0; // Forge level (a weapon you drop keeps it)
    };

    struct ArmorPickup {
        glm::vec3 position{0.0f};
        ArmorId armor = ArmorId::LeatherCap;
        bool taken = false;
    };

    // A weapon in the bag (not in one of the two hands)

    struct FloorItem {
        glm::vec3 position{0.0f};
        ItemKind kind = ItemKind::Map;
        bool taken = false;
    };

    enum class PickupKind : std::uint8_t {
        Souls,
        Heal
    };
    struct Pickup {
        glm::vec3 position{0.0f};
        PickupKind kind = PickupKind::Souls;
        int amount = 0;
    };

    enum class EventKind : std::uint8_t {
        PlayerHit,
        Blocked,
        Parried,
        GuardBroken,
        PlayerDied,
        SecondWind,
        Rolled,
        Attack,
        Critical, // Backstab or riposte (value 1 = riposte)
        EnemyHit,
        Afflicted,      // A status took hold (value = Status)
        BloodBurst,     // Its open wounds burst
        Reacted,        // Statuses met (value = Reaction, subject = the creature)
        SkillStruck,    // The weapon's skill let go (value = its reach in tenths of a metre)
        Charged,        // The heavy reached its full charge
        EnemyStaggered, // value = 1 when its poise broke
        EnemyNoticed,
        EnemyKilled,
        EnemyCast,
        EnemySlam,
        EnemyDash,
        EnemyLeapt,   // It jumps at where the hero stood
        EnemyBlinked, // Gone from here, behind the hero (position = where it comes out)
        EnemySummoned,
        BossAwake,
        BossPhase,
        BossDefeated,
        Explosion,
        Shockwave,
        Nova,
        BoltHit,
        BoltFizzled,
        SpikeHit,
        PropBroken,
        PickedUp, // Souls or health orb (value = amount; position)
        Rested,
        LeveledUp,
        FlaskUsed,
        FlaskEmpty,
        ChestOpened,
        RelicChosen,
        RelicsFused, // Two relics made a third (value = Relic)
        WeaponTaken, // value = WeaponId (in hand, or the bag when both hands are full)
        WeaponSwapped,
        ArmorTaken,    // value = ArmorId (into the bag)
        GearChanged,   // At a bonfire
        PoiseHeld,     // A blow that didn't make the hero flinch
        ChallengeWave, // A challenge room's next wave (value = which; 0 = its gates just shut)
        ChallengeWon,
        Cursed,    // value = Curse
        PactSworn, // value = Pact
        GatesClosed,
        GatesOpened,
        Descended,
        Victory,
        NotEnoughStamina,
        NeedBoss, // Tried the trapdoor while it is shut
        ForgeOpened,
        WeaponUpgraded,  // value = the new level
        ItemTaken,       // value = ItemKind
        ShopOpened,      // value = Shop
        Bought,          // value = the item's index
        ConsumableTaken, // value = Consumable
        ConsumableUsed,  // value = Consumable (thrown ones: when they leave the hand)
        NoConsumable,    // The button with nothing selected
        NpcTalked,       // value = lore::NpcKind
        TabletRead,      // value = codexId (0..9)
        LessonRead,      // value = Lesson
        RoomEventUsed,   // value = RoomEvent, subject = EventOutcome
        ChampionSlain,   // value = depth
        LessonLearned    // value = Lesson
    };
    // Something for sale at a soul altar or the Peddler
    struct ShopItem {
        Offer offer;
        int price = 0;
        bool sold = false;
    };
    enum class Shop : std::uint8_t {
        Altar,
        Merchant
    };

    struct Event {
        EventKind kind;
        glm::vec3 position{0.0f};
        int value = 0;
        int subject = -1;          // EnemyHit, EnemyKilled: which creature
        float weight = 0.0f;       // EnemyHit: how heavy the blow was (Moveset::weight, more for heavies)
        glm::vec3 direction{0.0f}; // EnemyHit: where it pushes
    };

    // The run: owns the hero (Player), the current floor (Dungeon), its creatures (EnemyList), projectiles,
    // fire, chests, pickups and shops, and advances them all in step(), 60 times a second, with no graphics.
    // The view (src/app) feeds it an Input each step, reads its state to draw it, and turns its Events into
    // sounds and effects. Its methods are split by area over the Game*.cpp files (see the private section).
    class Game {
    public:
        // Seconds per step: the rules are deterministic at this fixed rate
        static constexpr float kStep = 1.0f / 60.0f;
        const Rules& rules = kRules;

        explicit Game(std::uint32_t runSeed = 1, RunConfig config = {});
        // While a relic choice is pending the world waits (no step happens)
        void step(const Input& input);

        // --- The run ---
        const Player& player() const { return m_player; }
        Player& player() { return m_player; } // Tests reach in; the view only reads
        std::uint32_t runSeed() const { return m_runSeed; }
        int depth() const { return m_depth; }
        RunOutcome outcome() const { return m_outcome; }
        int kills() const { return m_kills; }
        // What the last blow the hero took came from ("Bone Lancer", "spikes"): what ended a lost run
        const std::string& deathCause() const { return m_lastHurt; }
        int descent() const { return m_config.descent; }
        std::uint32_t seed() const { return m_runSeed; }
        Lesson lesson() const { return m_lesson; } // The one being learnt (Count: none)
        bool learnt(Lesson l) const { return m_learnt[std::size_t(l)]; }
        bool descends(Descent rule) const { return m_config.descent >= int(rule); }
        int lessons() const { return m_depth + (descends(Descent::LongMemory) ? 1 : 0); } // What they know
        int challengeRoom() const { return m_challengeRoom; } // -1: none is being fought
        int challengeWave() const { return m_challengeWave; }

        // Relic choices: three to pick one from (from a chest, a shrine, a boss or a late start)
        bool choosingRelic() const { return !m_choices.empty(); }
        const std::array<Offer, 3>& relicChoice() const { return m_choices.front(); }
        int relicChoiceCount() const { return int(m_choices.size()); }
        void chooseRelic(int index); // 0..2; -1 = skip

        void selectConsumable(Consumable c);
        void addConsumable(Consumable c, int count); // Up to kMaxConsumables; selects it if nothing is

        // --- Weapons ---
        // At the forge: souls for +1 on the weapon in hand (max kMaxWeaponLevel)
        int upgradeCost() const {
            return int(float(Rules::forgeCost(m_player.weaponLevel())) *
                       (descends(Descent::DearSouls) ? 1.35f : 1.0f));
        }
        bool upgradeWeapon();

        // --- Armour and the bag ---
        const std::vector<ArmorPickup>& armorPickups() const { return m_armorPickups; }
        bool canChangeGear() const;
        bool equipArmor(std::size_t bagIndex);            // Into its slot; what was there goes to the bag
        bool unequipArmor(ArmorSlot slot);                // Into the bag
        bool equipWeapon(std::size_t bagIndex, int hand); // Hand 0 or 1; what was there goes to the bag
        bool storeWeapon(int hand); // The hand not in use goes to the bag (one weapon always stays)

        // --- The floor ---
        const Dungeon& dungeon() const { return m_dungeon; }
        const EnemyList& enemies() const { return m_enemies; }
        const std::vector<Bolt>& bolts() const { return m_bolts; }
        const std::vector<Hazard>& hazards() const { return m_hazards; }
        const std::vector<Chest>& chests() const { return m_chests; }
        const std::vector<WeaponPickup>& weaponPickups() const { return m_weaponPickups; }
        const std::vector<FloorItem>& items() const { return m_items; }
        bool mapRevealed() const { return m_mapRevealed; }
        bool compass() const { return m_compass; }
        bool hasLantern() const { return m_lantern; }
        bool wayfinderBell() const { return m_wayfinderBell; }
        bool pactSignet() const { return m_pactSignet; }
        const std::vector<Pickup>& pickups() const { return m_pickups; }
        bool restedHere() const { return m_rested; }
        int bossIndex() const { return m_boss; }
        bool bossAlive() const;
        bool bossFight() const { return m_bossFight; }
        bool trapdoorOpen() const { return !bossAlive(); }
        // Spike traps: 0 = down, 1 = rising (warning), 2 = up (deadly)
        int trapState(std::size_t trap) const;
        float time() const { return m_time; }
        float hitstop() const { return m_hitstop; }
        // Cells the player has seen (the minimap)
        bool seen(const glm::ivec2& cell) const;
        // Seconds an enemy's current wind-up lasts (for the view's warnings)
        float windupTime(const Enemy& e) const;

        // --- The player ---

        // What E would do here (for the prompt)
        enum class Interaction : std::uint8_t {
            None,
            Chest,
            Weapon,
            Armor,
            Forge,
            Altar,
            Merchant,
            Lyra,
            Krag,
            Tablet,
            RoomEvent,
            Bonfire,
            Descend
        };
        Interaction interaction() const;
        bool nearBonfire() const;
        bool nearForge() const;
        bool nearLyra() const;
        bool nearKrag() const;
        int nearRoomEvent() const; // Index into dungeon().events(), or -1
        int roomEventUses(std::size_t i) const { return m_eventUses[i]; }
        bool guarded(const Chest& chest) const; // Its champion lives
        int championIndex() const;              // The floor's, alive, or -1
        int nearTablet() const;                 // Index into dungeon().tablets(), or -1
        bool nearShop(Shop shop) const;
        // The floor's wares (empty without that shop); buy() needs the souls and to stand by it
        const std::vector<ShopItem>& stock(Shop shop) const { return m_stock[std::size_t(shop)]; }
        int price(Shop shop, std::size_t index) const; // In souls, now
        bool buy(Shop shop, std::size_t index);
        // Spend souls on a level (only at the bonfire); false if too poor or too far
        bool levelUp(Stat stat);

        // The closest living enemy within range in front (lock-on target), or -1
        int lockOnCandidate(float range = 14.0f) const;
        std::vector<Event>& events() { return m_events; }

        // Tests
        void setPlayer(const glm::vec3& position, float yaw);
        void setStamina(float stamina) { m_player.m_stamina = stamina; }
        void setHealth(float health) { m_player.m_health = health; }
        void setSouls(int souls) { m_player.m_souls = souls; }
        void giveRelic(Relic r) { addRelic(r); }
        // Each run has only some of the relics to offer, so that runs differ (GameRelics.cpp)
        bool offered(Relic r) const { return m_runRelics[std::size_t(r)]; }
        void giveConsumable(Consumable c, int count = 1) { addConsumable(c, count); }
        void offerRelicChoice(RelicSource source) { offerRelics(source, 0); }
        void giveWeapon(WeaponId w) { m_player.m_weapons[std::size_t(m_player.m_slot)] = w; }
        void swear(Pact p) { takePact(p); }
        void setCurse(Curse c) { m_player.m_curse = c; }
        void beginChallenge(int room) { startChallenge(room); }
        void giveArmor(ArmorId a) { m_player.m_storedArmor.push_back(a); }
        void setArmor(ArmorSlot slot, ArmorId a) { m_player.m_armor[std::size_t(slot)] = a; }
        Enemy& enemy(std::size_t i) { return m_enemies[i]; }
        void clearEnemies();
        void addEnemy(EnemyKind kind, const glm::vec3& position, float yaw = 0.0f, Elite elite = Elite::None);
        void startFloor(int depth);
        void addHazard(const Hazard& hazard) { m_hazards.push_back(hazard); }
        void afflict(std::size_t i, Status s) { applyWeaponStatus(i, s); }
        void clearHitstop() { m_hitstop = 0.0f; }

    private:
        // The hero and the creatures read the world and act on it (move, hit, cast, summon, open, buy)
        friend class Player;
        friend class Enemy;

        // GameCombat.cpp: the hero's attacks, blows both ways, bolts, fire
        void updateAttack();
        // The creature a light attack would backstab now (facing `yaw`), or -1
        int backstabTarget(float yaw) const;
        void startBackstab(int target);
        glm::vec3 backstabStep(float dt); // The hero's move this step: into place behind the victim
        void updateBackstab();            // The blow at backstabHit
        void updateBolts();
        void updateHazards();
        // GameStatus.cpp: burning, poison, frost and bleeding on a creature
        void applyStatus(std::size_t index, Status status, float time, float power);
        void applyWeaponStatus(std::size_t index, Status status); // As a weapon's blow leaves it
        bool updateAfflictions(std::size_t index);                // One step; false when it dies of them
        void react(std::size_t index);                            // Two statuses that meet on a creature
        void stun(std::size_t index);
        float reactToBlow(std::size_t index, float damage, bool heavy, bool critical);
        // GameFusions.cpp: relics that touch the statuses, and two relics that make a third
        void fuseRelics();
        void relicsOnBlow(std::size_t index, bool closing, bool strong);
        void afflictNear(const glm::vec3& position, float radius, Status status);
        // GameTriggers.cpp: the relics that are data
        void trigger(On on, int target = -1);
        void act(const RelicEffect& e, float amount, int target);
        void looseBolts(const glm::vec3& position, int count, bool aimed = false);
        // Weapon skills (GameSkills.cpp)
        void updateSkill();
        void skillBlow();
        void gather(float radius);
        void throwSkillBolts();
        void breakProp(int prop);
        // GameRisk.cpp: challenge rooms, curses, pacts
        void startChallenge(int room);
        void useRoomEvent(int index);
        void drawRunRelics();
        void brood(const glm::vec3& centre, int count);
        void learn(Lesson l); // Done against a creature, while it was the goal
        void updateChallenge();
        void sendWave();
        void curse(std::uint32_t salt);
        void takePact(Pact p);
        // GameFloor.cpp: traps, pickups, the boss room, the map
        void updateTraps();
        void updatePickups();
        void updateBossRoom();
        // GameEnemies.cpp: bodies pushing apart (and alertNear, spawnSummons below)
        void separate();
        void markSeen();
        void damageEnemy(std::size_t index, float damage, bool heavy, const glm::vec3& from,
                         bool critical = false, float weight = 0.0f); // weight 0 = by the kind of blow
        void killEnemy(std::size_t index);
        void explode(const glm::vec3& position, float radius, float damage, bool hurtsPlayer,
                     std::string_view cause = "an explosion");
        void hitPlayer(float damage, const glm::vec3& from, bool unblockable = false, int attacker = -1);
        void springAmbush(int room);
        void alertNear(const glm::vec3& position, float radius);
        bool spend(float cost);
        // GameInteraction.cpp: the interact button and collision moves (moveCapsule)
        void interact();
        // GameRelics.cpp: relic choices
        void offerRelics(RelicSource source, int salt);
        void addRelic(Relic r);
        // GameItems.cpp: consumables and shops
        void applyConsumable(Consumable c); // UseItem's effect, or Throw's projectile
        void burst(const Bolt& bomb);
        void stockShops();
        // A random armour piece: lighter sets early, plate more likely deeper down
        ArmorId randomArmor(std::uint32_t seed) const;
        void spawnSummons(const Enemy& caster);
        bool moveCapsule(glm::vec3& feet, const glm::vec3& delta, float radius, bool& grounded) const;

        std::uint32_t m_runSeed = 1;
        RunConfig m_config;
        int m_depth = 1;
        RunOutcome m_outcome = RunOutcome::Running;
        int m_kills = 0;
        std::vector<std::array<Offer, 3>> m_choices;
        int m_choiceSalt = 0;
        std::vector<ArmorPickup> m_armorPickups;
        std::vector<FloorItem> m_items;
        bool m_mapRevealed = false;
        bool m_compass = false;
        bool m_lantern = false;
        bool m_wayfinderBell = false;
        bool m_pactSignet = false;

        Player m_player; // The hero: state, gear, inventory
        Dungeon m_dungeon;
        EnemyList m_enemies;
        std::vector<Bolt> m_bolts;
        std::vector<Hazard> m_hazards;
        std::vector<Chest> m_chests;
        std::vector<WeaponPickup> m_weaponPickups;
        std::vector<Pickup> m_pickups;
        std::vector<std::uint8_t> m_seen;
        std::vector<float> m_trapCooldown; // Per trap: the player was already hit this cycle
        bool m_rested = false;
        int m_boss = -1;
        bool m_bossFight = false;
        std::string m_lastHurt;
        Lesson m_lesson = Lesson::Count;
        std::array<bool, kLessonCount> m_learnt{};
        std::array<bool, kRelicCount> m_runRelics{}; // What this run can offer
        mge::Pcg32 m_relicRng{1};
        std::vector<Bolt> m_newBolts; // Loosed by relics this step
        std::vector<int> m_eventUses; // Of each of the floor's events
        int m_challengeRoom = -1, m_challengeWave = 0;
        float m_challengeTimer = 0.0f;
        int m_secondWindsUsed = 0;                    // This floor
        std::array<std::vector<ShopItem>, 2> m_stock; // By Shop
        float m_time = 0.0f;
        float m_hitstop = 0.0f;
        int m_reactions = 0; // This step (StatusRules::reactionsPerStep)
        Input m_buffered;    // Presses during hitstop or a relic choice, applied on the next step

        std::vector<std::pair<glm::vec3, int>> m_summonQueue; // Position, room: added after the enemy loop
        std::vector<Event> m_events;
    };

} // namespace hd
