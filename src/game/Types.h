#pragma once

#include <cstdint>

// Shared enums of Hollow Descent's rules
namespace hd {

    // Seven floors in four strata (acts): the Barracks of the Pact, the Containment Galleries and the Aurelia
    // Forges have two floors each, the Hollow Heart one. Every floor ends with a boss; the last one of each
    // stratum is its Warden
    inline constexpr int kActs = 4;
    inline constexpr int kFloorsInAct[kActs] = {2, 2, 2, 1};
    inline constexpr int kFinalDepth = 7;
    // A run can start at any stratum but the Hollow Heart
    inline constexpr int kStartingActs = kActs - 1;
    constexpr int firstDepthOfAct(int act) {
        int depth = 1;
        for (int a = 0; a < act && a < kActs; ++a) depth += kFloorsInAct[a];
        return depth;
    }
    constexpr int actOf(int depth) {
        int act = 0;
        while (act + 1 < kActs && depth >= firstDepthOfAct(act + 1)) ++act;
        return act; // 0..3
    }
    constexpr bool isLastFloorOfAct(int depth) {
        return depth == firstDepthOfAct(actOf(depth)) + kFloorsInAct[actOf(depth)] - 1;
    }

    enum class EnemyKind : std::uint8_t {
        // The abyss's brood (docs/LORE.md): creatures, never like the playable characters
        Minion,  // Crawler: blind, clawed, comes in packs
        Warrior, // Carapace: a stone shell and a slab of an arm it blocks with
        Rogue,   // Crystal Stalker: fast, Aurelia blades on its forearms
        Mage,    // Echo: a shape of memory that throws bolts
        // Bosses
        Brute,   // The Shellback, an old Carapace: heavy swings and a ground slam
        Hexer,   // The Echo Matron: bolt volleys and summoned crawlers
        Stalker, // The Gilded Stalker: dashes across the room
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

    // Single-use items, stacked in the bag; the selected one is used with its own button
    enum class Consumable : std::uint8_t {
        EmberOil,     // +damage for a while
        AshWard,      // -damage taken for a while
        SoulLure,     // More souls until the floor ends
        ClearDraught, // Full stamina, faster stamina for a while
        Firebomb,     // Thrown in an arc: bursts and leaves fire that hurts enemies
        ThrowingKnife,
        Count
    };
    inline constexpr int kConsumableCount = int(Consumable::Count);
    inline constexpr int kMaxConsumables = 9; // Of each kind

    // One of the three things a chest, shrine or boss offers
    enum class OfferKind : std::uint8_t {
        Relic,
        WeaponUpgrade, // +1 on the weapon in hand, free (chests only, while it can still grow)
        Consumable,    // A few of a consumable (chests)
        Souls          // A pile of souls: only if every pool ran dry
    };
    struct Offer {
        OfferKind kind = OfferKind::Souls;
        Relic relic = Relic::Count;          // kind == Relic
        Consumable item = Consumable::Count; // kind == Consumable
        int count = 0;                       // kind == Consumable
        bool operator==(const Offer& o) const {
            return kind == o.kind && relic == o.relic && item == o.item && count == o.count;
        }
        bool operator!=(const Offer& o) const { return !(*this == o); }
    };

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
