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
        Minion,    // Crawler: blind, clawed, comes in packs
        Skitterer, // Fast swarm skitterer: frail, relentless claw combos
        Warrior,   // Carapace: a stone shell and a slab of an arm it blocks with
        Rogue,     // Crystal Stalker: fast, Aurelia blades on its forearms
        Lancer,    // Bone Lancer: long spear-arm reach and lunging charge
        Mage,      // Echo: a shape of memory that throws bolts
        Spitter,   // Acid Spitter: lobs arcing acid bombs that leave hazards
        Husk,      // Rusted Husk: armored relic hulk with heavy cleaves
        Golem,     // Forge Golem: heavy stone-and-Aurelia construct with slams
        Shade,     // Hollow Shade: fast shadow assassin that dashes across rooms
        // Bosses (isBoss(k) checks k >= Brute)
        Brute,         // The Shellback, an old Carapace: heavy swings and a ground slam
        Hexer,         // The Echo Matron: bolt volleys and summoned crawlers
        Stalker,       // The Gilded Stalker: dashes across the room
        AbyssalWeaver, // The Abyssal Weaver: arcane broodmother firing volleys and summons
        ForgeColossus, // The Forge Colossus: towering Aurelia forge guardian with slams
        Warden,        // The act's last boss: combos, slams, and a second phase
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

    // Armour: four modular body slots plus shield; every piece adds defence, poise, weight, and optional
    // robe/light bonuses (magicBonus, staminaRegen, backstabBonus). All classes can mix & match any piece.
    enum class ArmorSlot : std::uint8_t {
        Helm,
        Chest,
        Gauntlets,
        Greaves,
        Shield, // The left hand: blocks with a one-handed weapon
        Count
    };
    inline constexpr int kArmorSlotCount = int(ArmorSlot::Count);
    inline constexpr int kArmorSetCount = 9;
    inline constexpr int kShieldCount = 6;
    enum class ArmorId : std::uint8_t {
        // 0: Apprentice Robes (Mage starter)
        ApprenticeHood,
        ApprenticeRobe,
        ApprenticeWraps,
        ApprenticeSkirt,
        // 1: Pact Scout Garb (Rogue starter)
        ScoutHood,
        ScoutTunic,
        ScoutBracers,
        ScoutBoots,
        // 2: Exile Fur Harness (Barbarian starter)
        ExileCrown,
        ExileHarness,
        ExileWraps,
        ExileGreaves,
        // 3: Pact Vanguard Set (Knight starter)
        VanguardHelm,
        VanguardSurcoat,
        VanguardGauntlets,
        VanguardGreaves,
        // 4: Leather Armor
        LeatherCap,
        LeatherJerkin,
        LeatherGloves,
        LeatherBoots,
        // 5: Chain Armor
        ChainCoif,
        ChainHauberk,
        ChainGauntlets,
        ChainLeggings,
        // 6: Plate Armor
        PlateHelm,
        PlateCuirass,
        PlateGauntlets,
        PlateGreaves,
        // 7: Aurelia Arcanist Vestments
        ArcanistCirclet,
        ArcanistRobe,
        ArcanistCuffs,
        ArcanistVestments,
        // 8: Gilded Sentinel Plate
        SentinelHelm,
        SentinelCuirass,
        SentinelGauntlets,
        SentinelGreaves,
        // Shields (kShieldCount = 6)
        WoodenShield,
        BucklerShield,
        IronRoundShield,
        KiteShield,
        AureliaShield,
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
        Rapier,
        Scimitar,
        Flail,
        Claymore,
        Battleaxe,
        Glaive,
        TwinClaws,
        AureliaScepter,
        HollowTome,
        Shortsword,
        Longsword,
        Scythe,
        Gauntlets,
        Count // = no weapon
    };
    inline constexpr int kWeaponCount = int(WeaponId::Count);

    // How a weapon is fought with (movesetDef in Weapons.h)
    enum class MovesetId : std::uint8_t {
        StraightSword,
        ShortSword,
        LongSword,
        Greatsword,
        Paired,
        Rapier,
        Curved,
        Axe,
        GreatAxe,
        Blunt,
        GreatHammer,
        Polearm,
        Spear,
        Sorcery,
        Scythe,
        Fists,
        Count
    };
    inline constexpr int kMovesetCount = int(MovesetId::Count);

    // What a creature suffers for a while (GameStatus.cpp)
    enum class Status : std::uint8_t {
        Burning, // Damage every moment
        Poison,  // Slower damage, for longer
        Frost,   // Half speed
        Bleed,   // Wounds add up; the fifth bursts for a share of its health
        Count
    };
    inline constexpr int kStatusCount = int(Status::Count);
    // What two of them do together, or one with the right blow (GameStatus.cpp)
    enum class Reaction : std::uint8_t {
        Blast,     // Burning + poison: everyone near is hurt and set alight
        Shatter,   // Frost + a heavy blow: the blow hurts far more
        Steam,     // Burning + frost: everyone near is stunned
        BloodBurst // Open wounds + a critical: they burst, and heal the hero
    };

    enum class Grip : std::uint8_t {
        OneHanded,
        TwoHanded,
        Dual,
        Magic
    };

    enum class Rarity : std::uint8_t {
        Common,
        Rare,
        Cursed,
        Fusion // Two relics become a third
    };

    enum class Relic : std::uint8_t {
        // Common (40)
        EmberHeart,
        Whetstone,
        IronSkin,
        SwiftBoots,
        DeepFlask,
        SoulSiphon,
        StaminaLeech,
        FeatherStep,
        ArcaneLens,
        QuickHand,
        GuardRing,
        MiserCoin,
        StoneHeart,
        ThickBlood,
        RunnersKnot,
        ButchersHook,
        FencersRibbon,
        AdeptsSeal,
        DuelistsPin,
        CrowdBreaker,
        GiantsTooth,
        FirstCut,
        VultureCharm,
        CalmMind,
        TravelRations,
        LuckyButton,
        GraveCoin,
        BandageRoll,
        HuntersWhistle,
        PaddedLining,
        MonksBeads,
        WornBuckler,
        TinderBox,
        SnakeFang,
        ColdNail,
        BarbedWire,
        SlowCandle,
        PilgrimsStamp,
        DancersBell,
        AnvilWeight,
        // Rare (47)
        BloodFang,
        ParryBloom,
        EchoStrike,
        ThornGuard,
        AssassinMark,
        SecondWind,
        BerserkerBrand,
        SpellEcho,
        PoiseBreaker,
        ShadowCloak,
        PhoenixAsh,
        SoulForge,
        CinderCore,
        VenomGland,
        FrostShard,
        KindlingCrown,
        RotCrown,
        RimeCrown,
        ThirstingThorn,
        PyreBell,
        PlagueBell,
        WinterBell,
        RedBell,
        StormJar,
        ThunderDrum,
        MirrorShard,
        IronEcho,
        FrostMirror,
        ViperCoil,
        CinderCloak,
        SpitefulIdol,
        VictoryDrum,
        RiposteManual,
        GrudgeStone,
        LastStand,
        EmptyCup,
        GildedScales,
        AlchemistsCase,
        BattleTrance,
        WarBanner,
        SkillResonator,
        BoilingFlask,
        HealersKiss,
        QuickGrip,
        LongGuard,
        StoppedWatch,
        BoneDice,
        // Cursed (18)
        GlassSoul,
        VampirePact,
        HollowCrown,
        BloodOath,
        AbyssalEye,
        LeadShackles,
        StarvingBlade,
        PaperSkin,
        DebtCollector,
        MartyrsNail,
        BurningVeins,
        RottenHeart,
        BlindOracle,
        RestlessChain,
        FrozenBlood,
        BrokenCrown,
        CrackedChalice,
        GamblersSkull,
        // Fusions (24): never offered, made by holding their two halves (kFusions, Relics.h)
        EmberTrail,
        VenomBlade,
        EchoStorm,
        EmberShield,
        CrimsonRiposte,
        StillWinter,
        EndlessFury,
        Executioner,
        Wildfire,
        BlackPlague,
        LongNight,
        RedHarvest,
        Thunderhead,
        HallOfMirrors,
        Bastion,
        SerpentDance,
        Revenant,
        Warpath,
        GrandArcanum,
        LastSupper,
        Bladestorm,
        Headsman,
        GoldenTouch,
        GiantSlayer,
        Count
    };
    inline constexpr int kRelicCount = int(Relic::Count);

    // Single-use items, stacked in the bag; the selected one is used with its own button
    enum class Consumable : std::uint8_t {
        EmberOil,      // +damage for a while
        AshWard,       // -damage taken for a while
        SoulLure,      // More souls until the floor ends
        ClearDraught,  // Full stamina, faster stamina for a while
        Firebomb,      // Thrown in an arc: bursts and leaves fire that hurts enemies
        ThrowingKnife, // Thrown: fast and straight
        FrostFlask,    // Thrown: chills and slows foes in an area
        IronElixir,    // Greatly boosts poise and defence briefly
        ArcaneTonic,   // Boosts magic damage for a while
        SoulShard,     // Crushes immediately into souls
        VenomDart,     // Thrown: poisons target over time
        Count
    };
    inline constexpr int kConsumableCount = int(Consumable::Count);
    inline constexpr int kMaxConsumables = 9; // Of each kind

    // One of the things a chest, shrine, boss or shop offers
    enum class OfferKind : std::uint8_t {
        Relic,
        WeaponUpgrade, // +1 on the weapon in hand, free (chests only, while it can still grow)
        Consumable,    // A few of a consumable (chests / shops)
        Armor,         // A modular armor or robe piece (shops)
        Weapon,        // A weapon (shops)
        Pact,          // A shrine's bargain (core/Risk.h)
        Souls          // A pile of souls: only if every pool ran dry
    };
    struct Offer {
        OfferKind kind = OfferKind::Souls;
        Relic relic = Relic::Count;          // kind == Relic
        Consumable item = Consumable::Count; // kind == Consumable
        int count = 0;                       // kind == Consumable
        ArmorId armor = ArmorId::Count;      // kind == Armor
        WeaponId weapon = WeaponId::Count;   // kind == Weapon
        std::uint8_t pact = 0;               // kind == Pact: hd::Pact
        bool operator==(const Offer& o) const {
            return kind == o.kind && relic == o.relic && item == o.item && count == o.count &&
                   armor == o.armor && weapon == o.weapon && pact == o.pact;
        }
        bool operator!=(const Offer& o) const { return !(*this == o); }
    };

    // Isaac-style floor items (RPG Tools kit)
    enum class ItemKind : std::uint8_t {
        Map,           // Reveals the floor's layout
        Compass,       // Reveals the special rooms, chests and traps
        Lantern,       // For the run: a brighter light and the traps on the map
        WayfinderBell, // Reveals shrines, lore tablets, and the boss room entrance
        PactSignet     // Lowers shop prices by 20% for the run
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
