#pragma once

#include "game/Dungeon.h"
#include "game/Rules.h"

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

// The rules of a run, headless and deterministic at 60 Hz.
// Player: light combos, heavies, a shield block with parries and guard breaks, ripostes and backstabs, a
// dodge roll with i-frames, healing flasks, two weapon slots. Enemies: creatures that notice, chase along the
// navmesh, attack in readable windows or cast bolts from range; elites with modifiers; a boss at the end of
// every floor behind closing gates. Relic choices from chests, traps, breakable props. Permadeath: dying ends
// the run.
namespace hd {

    enum class PlayerAction : std::uint8_t {
        Move,
        Roll,
        LightAttack,
        HeavyAttack,
        Riposte,
        Hit,
        GuardBreak,
        Parry, // Block + light: deflects a blow in its window, else open until it ends
        Flask,
        UseItem, // Drinking or rubbing a consumable
        Throw,   // A firebomb or a knife
        Dead
    };

    enum class EnemyState : std::uint8_t {
        Idle,
        Wander,
        Notice,
        Chase,
        Retreat, // Casters keep their distance
        Windup,
        Strike,
        Recover,
        Stagger,
        Parried, // Open to a riposte
        Return,  // Lost the player: back home
        Dead
    };

    // Bosses' special attacks (the current one while winding up / striking)
    enum class Ability : std::uint8_t {
        Melee,
        Bolt,
        Volley, // Three bolts in a fan
        Slam,   // A shockwave around the boss
        Dash,   // A charge across the room
        Summon  // Raises two minions
    };

    enum class RunOutcome : std::uint8_t {
        Running,
        Died,
        Victory
    };

    struct RunConfig {
        PlayerClass playerClass = PlayerClass::Knight;
        int startAct = 0; // Later acts start with relic picks and souls to catch up
        Race race = Race::Human;
    };

    struct Input {
        glm::vec2 move{0.0f}; // World xz direction (camera-relative, from the view), length ≤ 1
        bool light = false;   // Pressed this step
        bool heavy = false;
        bool roll = false;
        bool interact = false;
        bool flask = false;
        bool swap = false;  // Switch weapon slots
        bool item = false;  // Use the selected consumable
        bool block = false; // Held; a light pressed while blocking parries
        // Locked on: the player faces lockYaw (strafing) and attacks towards it
        bool lockOn = false;
        float lockYaw = 0.0f;
    };

    struct Enemy {
        EnemyKind kind = EnemyKind::Minion;
        Elite elite = Elite::None;
        glm::vec3 position{0.0f};
        glm::vec3 home{0.0f};
        glm::vec3 knockback{0.0f}; // Velocity, decays
        float yaw = 0.0f;          // Radians, 0 = facing +z
        float health = 0.0f;
        float maxHealth = 0.0f;
        float damage = 0.0f;
        EnemyState state = EnemyState::Idle;
        Ability ability = Ability::Melee;
        float timer = 0.0f;
        float abilityCooldown = 0.0f;
        float summonCooldown = 8.0f;
        float hazardTimer = 0.0f; // Burning elites drop fire
        bool struck = false;      // This strike already hit
        int combo = 0;            // Bosses chain a second swing
        int attacks = 0;          // Attacks made (bosses alternate abilities)
        bool phase2 = false;      // The Warden below half health
        bool summoned = false;
        float fuse = -1.0f; // Explosive elites: seconds left after death (−1 = none)
        std::vector<glm::vec3> path;
        float repath = 0.0f;
        glm::vec3 wanderTarget{0.0f};
        glm::vec3 lastSeen{0.0f};
        float memory = 0.0f;
        float poiseDamage = 0.0f;
        float spikeCooldown = 0.0f;
        int room = -1;
        bool alive() const { return state != EnemyState::Dead; }
        bool aggressive() const {
            return state != EnemyState::Idle && state != EnemyState::Wander && state != EnemyState::Return &&
                   state != EnemyState::Dead;
        }
        bool attacking() const { return state == EnemyState::Windup || state == EnemyState::Strike; }
        glm::vec3 forward() const { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }
    };

    enum class BoltKind : std::uint8_t {
        Magic,
        Knife,   // Thrown, straight
        Firebomb // Thrown in an arc; bursts where it lands
    };
    struct Bolt {
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
        float damage = 0.0f;
        float life = 0.0f;
        bool fromPlayer = false;
        BoltKind kind = BoltKind::Magic;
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
    struct StoredWeapon {
        WeaponId weapon = WeaponId::Sword;
        int level = 0;
    };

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
        EnemyStaggered,
        EnemyNoticed,
        EnemyKilled,
        EnemyCast,
        EnemySlam,
        EnemyDash,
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
        WeaponTaken, // value = WeaponId (in hand, or the bag when both hands are full)
        WeaponSwapped,
        ArmorTaken,  // value = ArmorId (into the bag)
        GearChanged, // At a bonfire
        PoiseHeld,   // A blow that didn't make the hero flinch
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
        NoConsumable     // The button with nothing selected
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
    };

    class Game {
    public:
        static constexpr float kStep = 1.0f / 60.0f;
        Rules rules;

        explicit Game(std::uint32_t runSeed = 1, RunConfig config = {});
        // While a relic choice is pending the world waits (no step happens)
        void step(const Input& input);

        // --- The run ---
        std::uint32_t runSeed() const { return m_runSeed; }
        PlayerClass playerClass() const { return m_config.playerClass; }
        const ClassDef& classDef() const { return hd::classDef(m_config.playerClass); }
        Race race() const { return m_config.race; }
        const RaceDef& raceDef() const { return hd::raceDef(m_config.race); }
        int depth() const { return m_depth; }
        RunOutcome outcome() const { return m_outcome; }
        int souls() const { return m_souls; }
        int kills() const { return m_kills; }
        // An attribute: the class's start plus the levels bought for it this run
        int level(Stat s) const { return classDef().stats[std::size_t(s)] + m_levels[std::size_t(s)]; }
        int levelsBought() const;
        int nextLevelCost() const { return Rules::levelCost(levelsBought()); }
        bool hasRelic(Relic r) const { return m_relicCopies[std::size_t(r)] > 0; }
        int relicCopies(Relic r) const { return m_relicCopies[std::size_t(r)]; }
        // What the relics of a kind are worth, in first copies (Rules.h relicScale): 0 without it
        float relicScale(Relic r) const { return hd::relicScale(relicInfo(r), relicCopies(r)); }
        std::vector<Relic> relics() const; // The relics owned, each once (relicCopies says how many)

        // Relic choices: three to pick one from (from a chest, a shrine, a boss or a late start)
        bool choosingRelic() const { return !m_choices.empty(); }
        const std::array<Offer, 3>& relicChoice() const { return m_choices.front(); }
        int relicChoiceCount() const { return int(m_choices.size()); }
        void chooseRelic(int index); // 0..2; -1 = skip

        // Consumables: counts in the bag, the one the button uses, and the effects running
        int consumables(Consumable c) const { return m_consumables[std::size_t(c)]; }
        Consumable selectedConsumable() const { return m_selected; } // Count = none
        void selectConsumable(Consumable c);
        void addConsumable(Consumable c, int count); // Up to kMaxConsumables; selects it if nothing is
        float oilLeft() const { return m_oilTimer; }
        float wardLeft() const { return m_wardTimer; }
        float draughtLeft() const { return m_draughtTimer; }
        bool soulLure() const { return m_soulLure; }

        // --- Weapons ---
        WeaponId weapon() const { return m_weapons[std::size_t(m_slot)]; }
        int weaponLevel() const { return m_weaponLevels[std::size_t(m_slot)]; }
        int otherWeaponLevel() const { return m_weaponLevels[std::size_t(1 - m_slot)]; }
        // At the forge: souls for +1 on the weapon in hand (max kMaxWeaponLevel)
        int upgradeCost() const { return Rules::forgeCost(weaponLevel()); }
        bool upgradeWeapon();
        WeaponId otherWeapon() const { return m_weapons[std::size_t(1 - m_slot)]; }
        WeaponId weaponIn(int hand) const { return m_weapons[std::size_t(hand & 1)]; }
        int weaponLevelIn(int hand) const { return m_weaponLevels[std::size_t(hand & 1)]; }
        int activeHand() const { return m_slot; }

        // --- Armour and the bag ---
        // Gear is seen anywhere but changed only at a bonfire; the bag holds any number of pieces
        ArmorId armor(ArmorSlot slot) const { return m_armor[std::size_t(slot)]; }
        const std::vector<ArmorId>& storedArmor() const { return m_storedArmor; }
        const std::vector<StoredWeapon>& storedWeapons() const { return m_storedWeapons; }
        const std::vector<ArmorPickup>& armorPickups() const { return m_armorPickups; }
        float defence() const;    // Fraction of damage taken off
        float poise() const;      // Damage absorbed before flinching
        float equipLoad() const;  // Total armour weight
        float loadFactor() const; // 0 (no armour) .. 1 (heavyLoad or more)
        float rollSpeed() const;
        bool canChangeGear() const;
        bool equipArmor(std::size_t bagIndex);            // Into its slot; what was there goes to the bag
        bool unequipArmor(ArmorSlot slot);                // Into the bag
        bool equipWeapon(std::size_t bagIndex, int hand); // Hand 0 or 1; what was there goes to the bag
        bool storeWeapon(int hand); // The hand not in use goes to the bag (one weapon always stays)
        const WeaponDef& weaponDef() const { return hd::weaponDef(weapon()); }
        // A shield on the arm and a one-handed weapon
        bool canBlock() const {
            return armor(ArmorSlot::Shield) != ArmorId::Count && weaponDef().grip == Grip::OneHanded;
        }
        bool canParry() const { return canBlock() || weaponScaling(weapon()).bareParry; }
        // Damage × from the attributes for a weapon: under 1 below its requirements, over 1 above them
        float attributeFactor(WeaponId w) const;
        bool meetsRequirements(WeaponId w) const;
        bool parrying() const; // In the active window of a parry

        // --- The floor ---
        const Dungeon& dungeon() const { return m_dungeon; }
        const std::vector<Enemy>& enemies() const { return m_enemies; }
        const std::vector<Bolt>& bolts() const { return m_bolts; }
        const std::vector<Hazard>& hazards() const { return m_hazards; }
        const std::vector<Chest>& chests() const { return m_chests; }
        const std::vector<WeaponPickup>& weaponPickups() const { return m_weaponPickups; }
        const std::vector<FloorItem>& items() const { return m_items; }
        bool mapRevealed() const { return m_mapRevealed; }
        bool compass() const { return m_compass; }
        bool hasLantern() const { return m_lantern; }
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
        glm::vec3 playerPosition() const { return m_position; }
        float playerYaw() const { return m_yaw; }
        float health() const { return m_health; }
        float maxHealth() const;
        float stamina() const { return m_stamina; }
        float maxStamina() const;
        int flasks() const { return m_flasks; }
        int maxFlasks() const;
        PlayerAction action() const { return m_action; }
        float actionTime() const { return m_actionTime; } // Seconds into the current action
        int comboStep() const { return m_comboStep; }     // Light attack in the chain (0..2)
        bool blocking() const { return m_blocking; }
        bool invulnerable() const;
        bool dead() const { return m_action == PlayerAction::Dead; }
        float damageMultiplier(DamageType type = DamageType::Physical) const;
        DamageType weaponDamageType() const; // Magic for staffs and wands
        float moveSpeed() const;
        float rollTime() const { return rules.player.rollTime; }
        const AttackDef& currentAttack() const;

        // What E would do here (for the prompt)
        enum class Interaction : std::uint8_t {
            None,
            Chest,
            Weapon,
            Armor,
            Forge,
            Altar,
            Merchant,
            Bonfire,
            Descend
        };
        Interaction interaction() const;
        bool nearBonfire() const;
        bool nearForge() const;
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
        void setStamina(float stamina) { m_stamina = stamina; }
        void setHealth(float health) { m_health = health; }
        void setSouls(int souls) { m_souls = souls; }
        void giveRelic(Relic r) { addRelic(r); }
        void giveConsumable(Consumable c, int count = 1) { addConsumable(c, count); }
        void offerRelicChoice(RelicSource source) { offerRelics(source, 0); }
        void giveWeapon(WeaponId w) { m_weapons[std::size_t(m_slot)] = w; }
        void giveArmor(ArmorId a) { m_storedArmor.push_back(a); }
        void setArmor(ArmorSlot slot, ArmorId a) { m_armor[std::size_t(slot)] = a; }
        Enemy& enemy(std::size_t i) { return m_enemies[i]; }
        void clearEnemies();
        void addEnemy(EnemyKind kind, const glm::vec3& position, float yaw = 0.0f, Elite elite = Elite::None);
        void startFloor(int depth);
        void clearHitstop() { m_hitstop = 0.0f; }

    private:
        void updatePlayer(const Input& input);
        void updateAttack();
        void updateEnemy(std::size_t index);
        void updateBoss(Enemy& e, std::size_t index, bool sees, float distance);
        void updateBolts();
        void updateHazards();
        void updateTraps();
        void updatePickups();
        void updateBossRoom();
        void separate();
        void markSeen();
        void damageEnemy(std::size_t index, float damage, bool heavy, const glm::vec3& from,
                         bool critical = false);
        void killEnemy(std::size_t index);
        void explode(const glm::vec3& position, float radius, float damage, bool hurtsPlayer);
        void hitPlayer(float damage, const glm::vec3& from, bool unblockable = false, int attacker = -1);
        void alertNear(const glm::vec3& position, float radius);
        bool spend(float cost);
        void interact();
        void offerRelics(RelicSource source, int salt);
        void addRelic(Relic r);
        void applyConsumable(Consumable c); // UseItem's effect, or Throw's projectile
        void burst(const Bolt& bomb);
        void stockShops();
        // A random armour piece: lighter sets early, plate more likely deeper down
        ArmorId randomArmor(std::uint32_t seed) const;
        void spawnSummons(const Enemy& caster);
        bool moveCapsule(glm::vec3& feet, const glm::vec3& delta, float radius, bool& grounded) const;
        float attackDamage(const AttackDef& a) const;
        float attackCost(const AttackDef& a) const;

        std::uint32_t m_runSeed = 1;
        RunConfig m_config;
        int m_depth = 1;
        RunOutcome m_outcome = RunOutcome::Running;
        int m_souls = 0;
        int m_kills = 0;
        std::array<int, kStatCount> m_levels{};
        std::array<std::uint8_t, kRelicCount> m_relicCopies{};
        std::vector<std::array<Offer, 3>> m_choices;
        int m_choiceSalt = 0;
        std::array<WeaponId, 2> m_weapons{WeaponId::Sword, WeaponId::Count};
        int m_slot = 0;
        std::array<ArmorId, kArmorSlotCount> m_armor{};
        std::vector<ArmorId> m_storedArmor;
        std::vector<StoredWeapon> m_storedWeapons;
        std::vector<ArmorPickup> m_armorPickups;
        float m_poiseDamage = 0.0f, m_poiseTimer = 0.0f;
        std::array<int, 2> m_weaponLevels{0, 0};
        std::vector<FloorItem> m_items;
        bool m_mapRevealed = false;
        bool m_compass = false;
        bool m_lantern = false;

        Dungeon m_dungeon;
        std::vector<Enemy> m_enemies;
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
        int m_secondWindsUsed = 0; // This floor
        std::array<std::uint8_t, kConsumableCount> m_consumables{};
        std::array<std::vector<ShopItem>, 2> m_stock; // By Shop
        Consumable m_selected = Consumable::Count;
        Consumable m_using = Consumable::Count; // During UseItem / Throw
        bool m_itemDone = false;                // The effect started, or the item left the hand
        float m_oilTimer = 0.0f, m_wardTimer = 0.0f, m_draughtTimer = 0.0f;
        bool m_soulLure = false; // Until the floor ends
        float m_time = 0.0f;
        float m_hitstop = 0.0f;
        Input m_buffered; // Presses during hitstop or a relic choice, applied on the next step

        glm::vec3 m_position{0.0f};
        float m_yaw = 3.14159265f;
        float m_verticalSpeed = 0.0f;
        bool m_grounded = true;
        float m_health = 100.0f;
        float m_stamina = 100.0f;
        float m_staminaCooldown = 0.0f;
        int m_flasks = 3;
        bool m_flaskHealed = false;
        bool m_blocking = false;
        PlayerAction m_action = PlayerAction::Move;
        float m_actionTime = 0.0f;
        int m_comboStep = 0;
        bool m_comboQueued = false;
        bool m_projectileFired = false;
        int m_riposteTarget = -1;
        glm::vec2 m_rollDirection{0.0f};
        float m_emberTimer = 0.0f;
        bool m_lockOn = false;
        std::vector<std::pair<glm::vec3, int>> m_summonQueue; // Position, room: added after the enemy loop
        std::vector<bool> m_hitThisSwing;
        std::vector<Event> m_events;
    };

} // namespace hd
