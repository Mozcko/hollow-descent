#pragma once

#include <cstdint>

// Shared enums of Hollow Descent's rules
namespace hd {

    // Nine floors in three acts; every floor ends with a boss (the third one of each act is the act's Warden)
    inline constexpr int kFloorsPerAct = 3;
    inline constexpr int kActs = 3;
    inline constexpr int kFinalDepth = kFloorsPerAct * kActs;
    inline int actOf(int depth) {
        return (depth - 1) / kFloorsPerAct; // 0, 1, 2
    }
    inline int firstDepthOfAct(int act) {
        return 1 + act * kFloorsPerAct;
    }

    enum class EnemyKind : std::uint8_t {
        Minion,
        Warrior,
        Rogue,
        Mage,
        // Bosses
        Brute,   // A huge warrior: heavy swings and a ground slam
        Hexer,   // A skeleton sorcerer: bolt volleys and summoned minions
        Stalker, // A rogue that dashes across the room
        Warden,  // The act's last boss: combos, slams, and a second phase
        Count
    };
    inline constexpr int kEnemyKindCount = int(EnemyKind::Count);
    inline bool isBoss(EnemyKind k) {
        return k >= EnemyKind::Brute;
    }

    // Elite modifiers on ordinary enemies
    enum class Elite : std::uint8_t {
        None,
        Burning,   // Leaves fire behind
        Armored,   // Takes half damage from the front
        Swift,     // Faster moves and wind-ups
        Explosive, // Blows up shortly after dying
        Count
    };

    enum class PlayerClass : std::uint8_t {
        Knight,    // Sword and shield: blocks and parries
        Barbarian, // Greataxe: big swings, unstoppable heavies, no shield
        Rogue,     // Daggers: fast, cheap rolls, deadly backstabs, parries without a shield
        Mage,      // Staff: bolts and novas from range, fragile
        Count
    };
    inline constexpr int kClassCount = int(PlayerClass::Count);

    // What a blow is made of: races (and later gear) favour one or the other
    enum class DamageType : std::uint8_t {
        Physical, // Weapons, shockwaves
        Magic     // Staffs and wands (bolts, novas), fire
    };

    // Armour: four slots; every piece adds defence and poise, and weight that slows moving and rolling
    enum class ArmorSlot : std::uint8_t {
        Helm,
        Chest,
        Gauntlets,
        Greaves,
        Shield, // The left hand: blocks with a one-handed weapon
        Count
    };
    inline constexpr int kArmorSlotCount = int(ArmorSlot::Count);
    enum class ArmorId : std::uint8_t {
        LeatherCap,
        LeatherJerkin,
        LeatherGloves,
        LeatherBoots,
        ChainCoif,
        ChainHauberk,
        ChainGauntlets,
        ChainLeggings,
        PlateHelm,
        PlateCuirass,
        PlateGauntlets,
        PlateGreaves,
        WoodenShield,
        KiteShield,
        TowerShield,
        Count // = nothing in the slot
    };
    inline constexpr int kArmorCount = int(ArmorId::Count);

    // The hero's race: a look and a trade-off (the human is the baseline)
    enum class Race : std::uint8_t {
        Human, // Balanced
        Elf,   // Frail, but quicker on the feet and with the blade
        Orc,   // Tough and hard-hitting, but slower
        Count
    };
    inline constexpr int kRaceCount = int(Race::Count);

    enum class WeaponId : std::uint8_t {
        Sword,
        Axe,
        Greataxe,
        Greatsword,
        Daggers,
        Staff,
        Wand,
        Mace,
        Warhammer,
        Halberd,
        Spear,
        Count // = no weapon
    };
    inline constexpr int kWeaponCount = int(WeaponId::Count);

    enum class Grip : std::uint8_t {
        OneHanded,
        TwoHanded,
        Dual,
        Magic
    };

    enum class Rarity : std::uint8_t {
        Common,
        Rare,
        Cursed
    };

    enum class Relic : std::uint8_t {
        // Common
        EmberHeart,
        Whetstone,
        IronSkin,
        SwiftBoots,
        DeepFlask,
        SoulSiphon,
        StaminaLeech,
        FeatherStep,
        // Rare
        BloodFang,
        EmberTrail,
        ParryBloom,
        EchoStrike,
        ThornGuard,
        AssassinMark,
        SecondWind,
        BerserkerBrand,
        // Cursed
        GlassSoul,
        VampirePact,
        HollowCrown,
        Count
    };
    inline constexpr int kRelicCount = int(Relic::Count);

    // Isaac-style floor items (RPG Tools kit)
    enum class ItemKind : std::uint8_t {
        Map,     // Reveals the floor's layout
        Compass, // Reveals the special rooms, chests and traps
        Lantern  // For the run: a brighter light and the traps on the map
    };

    inline constexpr int kMaxWeaponLevel = 5;

    // Attributes, raised with souls at a bonfire. Strength and Dexterity scale weapons (each weapon its own
    // mix), Intelligence scales magic
    enum class Stat : std::uint8_t {
        Vigor,     // Health
        Endurance, // Stamina
        Strength,
        Dexterity,
        Intelligence
    };
    inline constexpr int kStatCount = 5;

} // namespace hd
