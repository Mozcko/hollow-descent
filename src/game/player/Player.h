#pragma once

#include "game/core/Rules.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace hd {

    class Enemy;
    class Game;
    struct Input;

    // What the hero is doing. Only Move accepts new input; every other action runs for its own time
    // (see Player::update) and returns to Move. Timings live in Rules.h (PlayerRules).
    enum class PlayerAction : std::uint8_t {
        Move,
        Roll,
        LightAttack,
        HeavyAttack,
        Riposte,
        Backstab, // From behind a creature: one long thrust, invulnerable (the target is the riposte's)
        Hit,
        GuardBreak,
        Skill,        // The weapon's own blow (core/Skills.h)
        Parry,        // Block + light: deflects a blow in its window, else open until it ends
        ParrySuccess, // The blow met: a moment open to the riposte (or a roll)
        Flask,
        UseItem, // Drinking or rubbing a consumable
        Throw,   // A firebomb or a knife
        Dead
    };

    // Which light attack: the chain's step, or the one its situation calls for
    enum class Move : std::uint8_t {
        Chain,
        Roll, // Out of a roll
        Run   // At the end of a run
    };

    // A weapon in the bag (not in either hand), with its forge level.
    struct StoredWeapon {
        WeaponId weapon = WeaponId::Sword;
        int level = 0;
    };

    // The hero: where it stands and what it is doing, its health, stamina and flasks, its levels, gear,
    // relics and consumables. The rules that touch the world (combat, interaction, floors) stay in Game.
    class Player {
    public:
        Player(PlayerClass playerClass, Race race) : m_class(playerClass), m_race(race) {}

        // Who
        PlayerClass playerClass() const { return m_class; }
        const ClassDef& classDef() const { return hd::classDef(m_class); }
        Race race() const { return m_race; }
        const RaceDef& raceDef() const { return hd::raceDef(m_race); }

        // Body
        glm::vec3 position() const { return m_position; }
        float yaw() const { return m_yaw; }
        float health() const { return m_health; }
        float maxHealth() const;
        float stamina() const { return m_stamina; }
        float maxStamina() const;
        int flasks() const { return m_flasks; }
        int maxFlasks() const;
        PlayerAction action() const { return m_action; }
        float actionTime() const { return m_actionTime; } // Seconds into the current action
        int comboStep() const { return m_comboStep; }     // Light attack in the chain (0..3)
        Move move() const { return m_move; }              // Which light: the chain's, out of a roll or a run
        float charge() const { return m_charge; }         // The heavy's charge, 0..1
        bool charging() const { return m_charging; }
        bool finisher() const; // The last light of a chain of three or more: it hits like a heavy
        bool blocking() const { return m_blocking; }
        bool invulnerable() const;
        bool parrying() const; // In the active window of a parry
        bool dead() const { return m_action == PlayerAction::Dead; }
        float moveSpeed() const;
        float rollSpeed() const;
        float rollTime() const { return rules.player.rollTime; }

        // Levels and souls
        int souls() const { return m_souls; }
        int level(Stat s) const { return classDef().stats[std::size_t(s)] + m_levels[std::size_t(s)]; }
        int levelsBought() const;
        int nextLevelCost() const { return Rules::levelCost(levelsBought()); }

        // Relics
        bool hasRelic(Relic r) const { return m_relicCopies[std::size_t(r)] > 0; }
        Relic completes(Relic relic) const; // The fusion it would make with those held (Count = none)
        int relicCopies(Relic r) const { return m_relicCopies[std::size_t(r)]; }
        // The relic's effect for the copies owned (relicScale in Rules.h: softcapped, linear or once)
        float relicScale(Relic r) const { return hd::relicScale(relicInfo(r), relicCopies(r)); }
        // Relics that are data (GameTriggers.cpp)
        float bonus(Bonus b) const;
        float foeBonus(const Enemy& foe) const;
        std::vector<Relic> relics() const; // The relics owned, each once (relicCopies says how many)

        // Danger taken on (core/Risk.h)
        Curse curse() const { return m_curse; }
        bool sworn(Pact p) const { return m_pacts[std::size_t(p)]; }

        // Consumables
        int consumables(Consumable c) const { return m_consumables[std::size_t(c)]; }
        Consumable selectedConsumable() const { return m_selected; } // Count = none
        float oilLeft() const { return m_oilTimer; }
        float wardLeft() const { return m_wardTimer; }
        float draughtLeft() const { return m_draughtTimer; }
        float ironLeft() const { return m_ironTimer; }
        float arcaneLeft() const { return m_arcaneTimer; }
        float shadowBonusLeft() const { return m_shadowBonusTimer; }
        bool soulLure() const { return m_soulLure; }

        // Weapons: two hands, the active one swaps; levels are per weapon in hand
        WeaponId weapon() const { return m_weapons[std::size_t(m_slot)]; }
        int weaponLevel() const { return m_weaponLevels[std::size_t(m_slot)]; }
        WeaponId otherWeapon() const { return m_weapons[std::size_t(1 - m_slot)]; }
        int otherWeaponLevel() const { return m_weaponLevels[std::size_t(1 - m_slot)]; }
        WeaponId weaponIn(int hand) const { return m_weapons[std::size_t(hand & 1)]; }
        int weaponLevelIn(int hand) const { return m_weaponLevels[std::size_t(hand & 1)]; }
        int activeHand() const { return m_slot; }
        const WeaponDef& weaponDef() const { return hd::weaponDef(weapon()); }
        const std::vector<StoredWeapon>& storedWeapons() const { return m_storedWeapons; }
        float attributeFactor(WeaponId w) const;
        bool meetsRequirements(WeaponId w) const;
        DamageType weaponDamageType() const; // Magic for staffs and wands
        float damageMultiplier(DamageType type = DamageType::Physical) const;
        const SkillDef& skill() const { return skillDef(weapon(), weaponDef().family); }
        const AttackDef& currentAttack() const;
        float attackDamage(const AttackDef& a) const;
        float attackCost(const AttackDef& a) const;
        float skillCost() const;

        // Armour: one piece per slot (Count = none), the rest in the bag
        ArmorId armor(ArmorSlot slot) const { return m_armor[std::size_t(slot)]; }
        const std::vector<ArmorId>& storedArmor() const { return m_storedArmor; }
        float defence() const;            // Fraction of damage taken off
        float poise() const;              // Damage absorbed before flinching
        float magicBonus() const;         // Additive bonus to magic damage from robes/armor
        float armorStaminaRegen() const;  // Additive bonus to stamina regen from light armor
        float armorBackstabBonus() const; // Additive bonus to backstab/riposte multiplier
        float equipLoad() const;          // Total armour weight
        float loadFactor() const;         // 0 (no armour) .. 1 (heavyLoad or more)
        bool canBlock() const {
            return armor(ArmorSlot::Shield) != ArmorId::Count && weaponDef().grip == Grip::OneHanded;
        }
        bool canParry() const { return canBlock() || weaponScaling(weapon()).bareParry; }

        // One fixed step: input, movement and the current action (attacks land in Game::updateAttack)
        void update(Game& game, const Input& input);

    private:
        friend class Game;
        friend class Enemy;

        // All the game's numbers (Rules.h)
        const Rules& rules = kRules;
        PlayerClass m_class;
        Race m_race;

        bool holds(When when) const;

        // Souls carried: the currency for levels, forging and shops
        int m_souls = 0;
        // Levels bought per attribute, on top of the class's starting stats
        std::array<int, kStatCount> m_levels{};
        std::array<std::uint8_t, kRelicCount> m_relicCopies{};
        Curse m_curse = Curse::None;
        std::array<bool, kPactCount> m_pacts{};
        int m_fewerFlasks = 0; // A descent level's
        // The two hands (Count = empty) and which one is active
        std::array<WeaponId, 2> m_weapons{WeaponId::Sword, WeaponId::Count};
        int m_slot = 0;
        std::array<ArmorId, kArmorSlotCount> m_armor{};
        std::vector<ArmorId> m_storedArmor;
        std::vector<StoredWeapon> m_storedWeapons;
        // Damage soaked since the last stagger, and time since the last blow (resets after poiseRecovery)
        float m_poiseDamage = 0.0f, m_poiseTimer = 0.0f;
        std::array<int, 2> m_weaponLevels{0, 0};
        std::array<std::uint8_t, kConsumableCount> m_consumables{};
        Consumable m_selected = Consumable::Count;
        Consumable m_using = Consumable::Count; // During UseItem / Throw
        bool m_itemDone = false;                // The effect started, or the item left the hand
        // Seconds left on each buff (weapon oil, ward, stamina draught, iron elixir, arcane tonic, shadow
        // cloak)
        float m_oilTimer = 0.0f, m_wardTimer = 0.0f, m_draughtTimer = 0.0f;
        float m_ironTimer = 0.0f, m_arcaneTimer = 0.0f, m_shadowBonusTimer = 0.0f;
        bool m_soulLure = false; // Until the floor ends
        glm::vec3 m_position{0.0f};
        // Facing, radians around Y: 0 looks down +Z, pi (the start) down -Z
        float m_yaw = 3.14159265f;
        float m_verticalSpeed = 0.0f;
        bool m_grounded = true;
        float m_health = 100.0f;
        float m_stamina = 100.0f;
        // After spending stamina it waits this long before regenerating
        float m_staminaCooldown = 0.0f;
        int m_flasks = 3;
        bool m_flaskHealed = false;
        bool m_blocking = false;
        PlayerAction m_action = PlayerAction::Move;
        float m_actionTime = 0.0f;
        // The light combo: which step, and whether the next one was pressed in time (buffered)
        int m_comboStep = 0;
        bool m_comboQueued = false;
        Move m_move = Move::Chain;
        float m_runTimer = 0.0f;   // Seconds running without stopping
        bool m_dodged = false;     // This roll already went through a blow
        float m_sinceRoll = 10.0f; // Seconds since the last roll ended
        float m_sinceKill = 100.0f, m_sinceParry = 100.0f, m_sinceHurt = 100.0f;
        bool m_relicsClosed = false, m_relicsStrong = false; // This attack already set those relics off
        int m_foesNear = 0;                                  // Within RelicRules::near
        bool m_charging = false;                             // The heavy held back
        float m_charge = 0.0f;
        int m_skillBlow = 0; // Which of the skill's blows is landing
        // A spell's bolt leaves once per cast
        bool m_projectileFired = false;
        // The enemy being riposted or backstabbed (index into Game's enemies)
        int m_riposteTarget = -1;
        glm::vec2 m_rollDirection{0.0f};
        float m_emberTimer = 0.0f;
        bool m_lockOn = false;
        // One flag per enemy: each swing hits an enemy once at most
        std::vector<bool> m_hitThisSwing;
    };

} // namespace hd
