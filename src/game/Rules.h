#pragma once

#include "game/Dungeon.h"

#include <array>
#include <cstdint>
#include <string_view>

// Tunable numbers of Hollow Descent. Times in seconds, distances in metres, speeds in m/s.
namespace hd {

    struct PlayerRules {
        float baseHealth = 100.0f;
        float healthPerVigor = 12.0f;
        float baseStamina = 100.0f;
        float staminaPerEndurance = 8.0f;
        float damagePerStrength = 0.08f; // +8 % damage per level
        float staminaRegen = 45.0f;      // Per second, after staminaDelay without spending
        float staminaDelay = 0.6f;
        float blockRegenFactor = 0.35f; // Regeneration while blocking
        float runSpeed = 5.5f;
        float blockSpeed = 2.2f;
        float radius = 0.45f;
        float height = 2.2f;
        // Light attack: cost, duration, hit window, damage
        float lightCost = 16.0f, lightTime = 0.6f, lightHitStart = 0.2f, lightHitEnd = 0.35f,
              lightDamage = 22.0f;
        float heavyCost = 32.0f, heavyTime = 1.05f, heavyHitStart = 0.5f, heavyHitEnd = 0.68f,
              heavyDamage = 48.0f;
        float attackReach = 2.4f;
        float attackConeDegrees = 140.0f;
        // Roll: cost, duration, invulnerability window, speed
        float rollCost = 20.0f, rollTime = 0.65f, rollIFrameStart = 0.05f, rollIFrameEnd = 0.45f,
              rollSpeed = 8.5f;
        float hitStunTime = 0.45f;
        // Blocking with the shield: incoming damage × blockDamage; stamina cost = blocked damage ×
        // blockStamina. Out of stamina = guard break
        float blockDamage = 0.15f, blockStamina = 1.1f, blockConeDegrees = 150.0f, guardBreakTime = 0.9f;
        // Estus-like flask
        int flasks = 3;
        float flaskHeal = 0.45f; // Of max health
        float flaskTime = 1.1f, flaskHealAt = 0.6f;
        float interactRadius = 2.2f;
    };

    // One kind of enemy. Damage and health grow with the depth (see Rules::scaled*)
    struct EnemyStats {
        std::string_view name;
        float health = 60.0f;
        float speed = 2.8f;
        float damage = 20.0f;
        float attackRange = 2.0f;
        float windup = 0.7f, active = 0.2f, recover = 0.9f; // The player's window is the recovery
        float stagger = 0.5f;                               // Heavy hits interrupt
        float poise = 0.0f; // 0 = every heavy staggers; bosses need several hits (accumulated damage)
        float sightRange = 12.0f;
        float radius = 0.45f;
        float scale = 1.0f; // Of the model and the hit radius
        int souls = 40;
        bool ranged = false; // Casts bolts from range instead of closing in
    };

    struct Rules {
        PlayerRules player;
        std::array<EnemyStats, 5> enemies{{
            // name, hp, speed, damage, range, windup, active, recover, stagger, poise, sight, radius, scale,
            // souls
            {"Skeleton Minion", 45.0f, 3.2f, 14.0f, 1.9f, 0.55f, 0.2f, 0.8f, 0.5f, 0.0f, 11.0f, 0.45f, 0.95f,
             30},
            {"Skeleton Warrior", 110.0f, 2.3f, 30.0f, 2.3f, 0.95f, 0.25f, 1.1f, 0.4f, 40.0f, 11.0f, 0.55f,
             1.1f, 80},
            {"Skeleton Rogue", 55.0f, 4.0f, 16.0f, 1.8f, 0.4f, 0.15f, 0.55f, 0.5f, 0.0f, 13.0f, 0.42f, 1.0f,
             50},
            {"Skeleton Mage", 40.0f, 2.4f, 22.0f, 9.0f, 1.0f, 0.1f, 1.4f, 0.6f, 0.0f, 14.0f, 0.42f, 1.0f, 60,
             true},
            {"The Hollow Warden", 650.0f, 2.6f, 38.0f, 3.2f, 0.9f, 0.3f, 1.0f, 0.7f, 120.0f, 18.0f, 0.9f,
             1.7f, 600},
        }};
        float boltSpeed = 10.0f;
        float boltRadius = 0.35f;
        float healthPerDepth = 0.22f; // +22 % enemy health per floor below the first
        float damagePerDepth = 0.12f;
        float soulsPerDepth = 0.25f;

        const EnemyStats& stats(EnemyKind kind) const { return enemies[std::size_t(kind)]; }
        float scaledHealth(EnemyKind kind, int depth) const {
            const float boss = kind == EnemyKind::Boss ? 1.0f + 0.6f * float(actOf(depth)) : 1.0f;
            return stats(kind).health * (1.0f + healthPerDepth * float(depth - 1)) * boss;
        }
        float scaledDamage(EnemyKind kind, int depth) const {
            return stats(kind).damage * (1.0f + damagePerDepth * float(depth - 1));
        }
        int scaledSouls(EnemyKind kind, int depth) const {
            return int(float(stats(kind).souls) * (1.0f + soulsPerDepth * float(depth - 1)));
        }
        // Souls for the next level when `level` levels were bought this run
        static int levelCost(int level) { return 120 + 70 * level + 12 * level * level; }
    };

    // Boons found in chests; one of each per run
    enum class Relic : std::uint8_t {
        EmberHeart,  // +30 max health
        Whetstone,   // +20 % damage
        IronSkin,    // −20 % damage taken
        SwiftBoots,  // +12 % move speed, rolls cost 25 % less
        BloodFang,   // Heal 4 on every hit you land
        SoulSiphon,  // +50 % souls
        DeepFlask,   // +1 flask
        FeatherStep, // Longer roll invulnerability
        Count
    };
    inline constexpr int kRelicCount = int(Relic::Count);

    struct RelicInfo {
        std::string_view name;
        std::string_view description;
    };
    inline RelicInfo relicInfo(Relic r) {
        switch (r) {
        case Relic::EmberHeart: return {"Ember Heart", "+30 max health"};
        case Relic::Whetstone: return {"Whetstone", "+20% damage"};
        case Relic::IronSkin: return {"Iron Skin", "-20% damage taken"};
        case Relic::SwiftBoots: return {"Swift Boots", "Faster, cheaper rolls"};
        case Relic::BloodFang: return {"Blood Fang", "Heal 4 on every hit"};
        case Relic::SoulSiphon: return {"Soul Siphon", "+50% souls"};
        case Relic::DeepFlask: return {"Deep Flask", "+1 flask"};
        case Relic::FeatherStep: return {"Feather Step", "Longer roll i-frames"};
        default: return {"?", ""};
        }
    }

    enum class Stat : std::uint8_t {
        Vigor,
        Endurance,
        Strength
    };

} // namespace hd
