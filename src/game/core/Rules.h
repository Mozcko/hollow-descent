#pragma once

#include "game/core/Types.h"

#include <algorithm>
#include <cmath>
#include <array>
#include <string_view>

// Tunable numbers of Hollow Descent. Times in seconds, distances in metres, speeds in m/s.
namespace hd {

    // One swing (or cast) of a weapon
    struct AttackDef {
        float cost = 15.0f;    // Stamina
        float time = 0.6f;     // Whole animation
        float hitStart = 0.2f; // Damage window (projectiles leave at hitStart)
        float hitEnd = 0.35f;
        float damage = 20.0f;
        float reach = 2.4f;  // Melee reach; nova radius for magic heavies
        float cone = 140.0f; // Degrees
        float lunge = 1.5f;  // Forward speed during the window
    };

    enum class MagicHeavy : std::uint8_t {
        None,
        Nova,  // A ring of fire around the caster
        Spread // Three bolts in a fan
    };

    struct WeaponDef {
        std::string_view name;
        Grip grip = Grip::OneHanded;
        std::array<AttackDef, 3> combo; // Light attacks chain through these
        int comboLength = 3;
        AttackDef heavy;
        bool superArmor = false; // Heavies can't be interrupted
        MagicHeavy magicHeavy = MagicHeavy::None;
        float boltSpeed = 14.0f; // Magic: light attacks shoot bolts
        float stagger = 1.0f;    // × poise damage (blunt weapons break guards)
    };

    inline const WeaponDef& weaponDef(WeaponId id) {
        //                 cost  time  start end   dmg   reach cone  lunge
        static const std::array<WeaponDef, kWeaponCount> kWeapons{{
            {"Sword",
             Grip::OneHanded,
             {{{14, 0.55f, 0.18f, 0.32f, 20, 2.4f, 140, 1.5f},
               {14, 0.5f, 0.16f, 0.3f, 22, 2.4f, 150, 1.5f},
               {18, 0.7f, 0.28f, 0.42f, 32, 2.6f, 170, 2.2f}}},
             3,
             {30, 1.0f, 0.48f, 0.64f, 46, 2.6f, 120, 2.5f}},
            {"Axe",
             Grip::OneHanded,
             {{{16, 0.6f, 0.22f, 0.36f, 24, 2.3f, 150, 1.4f},
               {16, 0.6f, 0.22f, 0.36f, 26, 2.3f, 150, 1.4f},
               {20, 0.75f, 0.3f, 0.46f, 38, 2.5f, 170, 2.0f}}},
             3,
             {34, 1.1f, 0.52f, 0.68f, 55, 2.5f, 120, 2.5f}},
            {"Greataxe",
             Grip::TwoHanded,
             {{{22, 0.8f, 0.32f, 0.48f, 34, 2.9f, 200, 1.2f},
               {22, 0.8f, 0.32f, 0.48f, 36, 2.9f, 200, 1.2f},
               {26, 1.0f, 0.45f, 0.62f, 52, 3.0f, 300, 1.0f}}},
             3,
             {40, 1.3f, 0.65f, 0.82f, 78, 3.1f, 200, 2.0f},
             true},
            {"Greatsword",
             Grip::TwoHanded,
             {{{20, 0.75f, 0.3f, 0.45f, 30, 3.1f, 160, 1.6f},
               {20, 0.75f, 0.3f, 0.45f, 32, 3.1f, 120, 2.2f},
               {24, 0.95f, 0.42f, 0.6f, 46, 3.2f, 300, 1.2f}}},
             3,
             {38, 1.2f, 0.6f, 0.78f, 68, 3.4f, 90, 3.0f},
             true},
            {"Daggers",
             Grip::Dual,
             {{{9, 0.35f, 0.1f, 0.2f, 12, 2.0f, 120, 1.8f},
               {9, 0.35f, 0.1f, 0.2f, 13, 2.0f, 120, 1.8f},
               {12, 0.5f, 0.18f, 0.3f, 20, 2.1f, 140, 2.6f}}},
             3,
             {22, 0.8f, 0.35f, 0.5f, 30, 2.3f, 70, 3.5f}},
            {"Staff",
             Grip::Magic,
             {{{12, 0.6f, 0.3f, 0.32f, 22, 2.0f, 0, 0.0f}, {}, {}}},
             1,
             {35, 1.1f, 0.7f, 0.8f, 45, 4.2f, 360, 0.0f},
             false,
             MagicHeavy::Nova,
             14.0f},
            {"Wand",
             Grip::Magic,
             {{{7, 0.35f, 0.15f, 0.17f, 12, 2.0f, 0, 0.0f}, {}, {}}},
             1,
             {25, 0.8f, 0.45f, 0.47f, 16, 2.0f, 0, 0.0f},
             false,
             MagicHeavy::Spread,
             17.0f},
            {"Mace",
             Grip::OneHanded,
             {{{16, 0.6f, 0.22f, 0.36f, 23, 2.3f, 140, 1.4f},
               {16, 0.6f, 0.22f, 0.36f, 25, 2.3f, 140, 1.4f},
               {20, 0.75f, 0.3f, 0.46f, 36, 2.4f, 160, 2.0f}}},
             3,
             {34, 1.1f, 0.52f, 0.68f, 58, 2.5f, 120, 2.4f},
             false,
             MagicHeavy::None,
             14.0f,
             1.7f},
            {"Warhammer",
             Grip::TwoHanded,
             {{{24, 0.9f, 0.38f, 0.54f, 40, 2.8f, 160, 1.0f},
               {24, 0.9f, 0.38f, 0.54f, 42, 2.8f, 160, 1.0f},
               {28, 1.1f, 0.5f, 0.66f, 58, 2.9f, 220, 1.0f}}},
             3,
             {44, 1.4f, 0.72f, 0.9f, 92, 3.0f, 160, 1.6f},
             true,
             MagicHeavy::None,
             14.0f,
             2.2f},
            {"Halberd",
             Grip::TwoHanded,
             {{{20, 0.8f, 0.32f, 0.48f, 30, 3.6f, 90, 1.6f},
               {20, 0.8f, 0.32f, 0.48f, 30, 3.4f, 180, 1.2f},
               {24, 1.0f, 0.42f, 0.58f, 44, 3.8f, 60, 2.4f}}},
             3,
             {36, 1.2f, 0.58f, 0.76f, 62, 3.8f, 200, 1.6f},
             true},
            {"Spear",
             Grip::TwoHanded,
             {{{14, 0.5f, 0.18f, 0.3f, 20, 3.8f, 50, 2.2f},
               {14, 0.5f, 0.18f, 0.3f, 21, 3.8f, 50, 2.2f},
               {18, 0.65f, 0.26f, 0.4f, 30, 4.0f, 60, 3.0f}}},
             3,
             {28, 0.95f, 0.42f, 0.58f, 46, 4.2f, 50, 4.0f}},
            {"Rapier",
             Grip::OneHanded,
             {{{11, 0.42f, 0.14f, 0.25f, 16, 2.9f, 55, 2.0f},
               {11, 0.40f, 0.13f, 0.24f, 18, 2.9f, 55, 2.0f},
               {14, 0.54f, 0.20f, 0.32f, 26, 3.1f, 60, 2.8f}}},
             3,
             {24, 0.82f, 0.36f, 0.50f, 42, 3.3f, 50, 3.4f}},
            {"Scimitar",
             Grip::OneHanded,
             {{{12, 0.46f, 0.15f, 0.27f, 19, 2.3f, 165, 1.7f},
               {12, 0.44f, 0.15f, 0.27f, 21, 2.3f, 165, 1.7f},
               {16, 0.60f, 0.22f, 0.35f, 30, 2.5f, 190, 2.3f}}},
             3,
             {28, 0.88f, 0.40f, 0.55f, 44, 2.6f, 150, 2.6f}},
            {"Flail",
             Grip::OneHanded,
             {{{18, 0.66f, 0.26f, 0.42f, 26, 2.8f, 160, 1.2f},
               {18, 0.64f, 0.26f, 0.42f, 28, 2.8f, 170, 1.2f},
               {22, 0.80f, 0.34f, 0.50f, 40, 3.0f, 210, 1.8f}}},
             3,
             {36, 1.15f, 0.55f, 0.72f, 62, 3.1f, 160, 2.0f},
             false,
             MagicHeavy::None,
             14.0f,
             1.9f},
            {"Claymore",
             Grip::TwoHanded,
             {{{19, 0.72f, 0.28f, 0.42f, 29, 3.3f, 150, 1.7f},
               {19, 0.70f, 0.28f, 0.42f, 31, 3.3f, 140, 2.0f},
               {23, 0.90f, 0.38f, 0.54f, 44, 3.4f, 240, 1.6f}}},
             3,
             {36, 1.15f, 0.56f, 0.74f, 66, 3.6f, 110, 3.0f},
             true},
            {"Battleaxe",
             Grip::TwoHanded,
             {{{21, 0.78f, 0.30f, 0.46f, 33, 2.8f, 195, 1.3f},
               {21, 0.76f, 0.30f, 0.46f, 35, 2.8f, 200, 1.3f},
               {25, 0.96f, 0.42f, 0.58f, 50, 3.0f, 280, 1.2f}}},
             3,
             {39, 1.28f, 0.62f, 0.80f, 76, 3.1f, 190, 2.1f},
             true,
             MagicHeavy::None,
             14.0f,
             1.4f},
            {"Glaive",
             Grip::TwoHanded,
             {{{18, 0.68f, 0.26f, 0.40f, 27, 3.6f, 165, 1.6f},
               {18, 0.66f, 0.26f, 0.40f, 28, 3.6f, 185, 1.4f},
               {22, 0.88f, 0.36f, 0.52f, 42, 3.8f, 230, 2.0f}}},
             3,
             {34, 1.12f, 0.52f, 0.68f, 60, 3.9f, 200, 2.2f},
             true},
            {"Twin Claws",
             Grip::Dual,
             {{{8, 0.30f, 0.08f, 0.17f, 11, 1.9f, 130, 2.0f},
               {8, 0.30f, 0.08f, 0.17f, 12, 1.9f, 130, 2.0f},
               {11, 0.44f, 0.14f, 0.25f, 19, 2.0f, 150, 2.8f}}},
             3,
             {20, 0.72f, 0.30f, 0.44f, 28, 2.1f, 90, 3.8f}},
            {"Aurelia Scepter",
             Grip::Magic,
             {{{13, 0.56f, 0.26f, 0.28f, 28, 2.0f, 0, 0.0f}, {}, {}}},
             1,
             {38, 1.05f, 0.65f, 0.75f, 58, 4.8f, 360, 0.0f},
             false,
             MagicHeavy::Nova,
             16.0f},
            {"Hollow Tome",
             Grip::Magic,
             {{{9, 0.40f, 0.18f, 0.20f, 16, 2.0f, 0, 0.0f}, {}, {}}},
             1,
             {28, 0.85f, 0.48f, 0.50f, 22, 2.0f, 0, 0.0f},
             false,
             MagicHeavy::Spread,
             18.0f},
        }};
        return kWeapons[std::size_t(id)];
    }

    struct ArmorDef {
        std::string_view name;
        ArmorSlot slot = ArmorSlot::Chest;
        float defence = 0.0f; // Fraction of every blow taken off (summed over the pieces)
        float poise = 0.0f;   // Damage absorbed without flinching (summed; recovers when not hit)
        float weight = 0.0f;
        float magicBonus = 0.0f;    // Additive bonus to magic damage (robes, circlets)
        float staminaRegen = 0.0f;  // Additive bonus fraction to stamina regen (light/scout gear)
        float backstabBonus = 0.0f; // Additive bonus to backstab/riposte multiplier
        int price = 180;            // Base price in souls at depth 1 (shops)
    };

    // 9 modular 4-piece sets (robes, light, medium, heavy) + 6 shields = 42 ArmorIds
    inline const ArmorDef& armorDef(ArmorId a) {
        static const std::array<ArmorDef, kArmorCount> kArmor{{
            // 0: Apprentice Robes
            {"Apprentice Hood", ArmorSlot::Helm, 0.01f, 1, 0.8f, 0.05f, 0.04f, 0.0f, 110},
            {"Apprentice Robe", ArmorSlot::Chest, 0.03f, 2, 2.0f, 0.10f, 0.06f, 0.0f, 160},
            {"Apprentice Wraps", ArmorSlot::Gauntlets, 0.01f, 1, 0.5f, 0.04f, 0.02f, 0.0f, 95},
            {"Apprentice Skirt", ArmorSlot::Greaves, 0.01f, 1, 1.0f, 0.05f, 0.03f, 0.0f, 110},
            // 1: Pact Scout Garb
            {"Scout Hood", ArmorSlot::Helm, 0.015f, 1, 1.0f, 0.0f, 0.05f, 0.04f, 120},
            {"Scout Tunic", ArmorSlot::Chest, 0.04f, 3, 2.8f, 0.0f, 0.08f, 0.06f, 180},
            {"Scout Bracers", ArmorSlot::Gauntlets, 0.015f, 1, 0.8f, 0.0f, 0.03f, 0.05f, 110},
            {"Scout Boots", ArmorSlot::Greaves, 0.015f, 1, 1.2f, 0.0f, 0.05f, 0.03f, 120},
            // 2: Exile Fur Harness
            {"Exile Crown", ArmorSlot::Helm, 0.02f, 4, 1.8f, 0.0f, 0.02f, 0.0f, 130},
            {"Exile Harness", ArmorSlot::Chest, 0.045f, 8, 4.2f, 0.0f, 0.04f, 0.0f, 190},
            {"Exile Wraps", ArmorSlot::Gauntlets, 0.015f, 3, 1.2f, 0.0f, 0.02f, 0.0f, 110},
            {"Exile Greaves", ArmorSlot::Greaves, 0.02f, 4, 2.0f, 0.0f, 0.02f, 0.0f, 130},
            // 3: Pact Vanguard Set
            {"Vanguard Helm", ArmorSlot::Helm, 0.045f, 6, 3.8f, 0.0f, 0.0f, 0.0f, 200},
            {"Vanguard Surcoat", ArmorSlot::Chest, 0.095f, 14, 9.0f, 0.0f, 0.0f, 0.0f, 290},
            {"Vanguard Gauntlets", ArmorSlot::Gauntlets, 0.03f, 4, 2.8f, 0.0f, 0.0f, 0.0f, 170},
            {"Vanguard Greaves", ArmorSlot::Greaves, 0.04f, 7, 5.2f, 0.0f, 0.0f, 0.0f, 200},
            // 4: Leather Armor
            {"Leather Cap", ArmorSlot::Helm, 0.02f, 2, 1.5f, 0.0f, 0.03f, 0.0f, 125},
            {"Leather Jerkin", ArmorSlot::Chest, 0.05f, 5, 4.0f, 0.0f, 0.05f, 0.0f, 195},
            {"Leather Gloves", ArmorSlot::Gauntlets, 0.015f, 1, 1.0f, 0.0f, 0.02f, 0.02f, 115},
            {"Leather Boots", ArmorSlot::Greaves, 0.015f, 2, 1.5f, 0.0f, 0.03f, 0.0f, 125},
            // 5: Chain Armor
            {"Chain Coif", ArmorSlot::Helm, 0.04f, 5, 3.0f, 0.0f, 0.0f, 0.0f, 190},
            {"Chain Hauberk", ArmorSlot::Chest, 0.09f, 12, 8.0f, 0.0f, 0.0f, 0.0f, 270},
            {"Chain Gauntlets", ArmorSlot::Gauntlets, 0.025f, 3, 2.5f, 0.0f, 0.0f, 0.0f, 160},
            {"Chain Leggings", ArmorSlot::Greaves, 0.035f, 6, 4.5f, 0.0f, 0.0f, 0.0f, 190},
            // 6: Plate Armor
            {"Plate Helm", ArmorSlot::Helm, 0.06f, 8, 5.0f, 0.0f, 0.0f, 0.0f, 280},
            {"Plate Cuirass", ArmorSlot::Chest, 0.13f, 20, 13.0f, 0.0f, 0.0f, 0.0f, 400},
            {"Plate Gauntlets", ArmorSlot::Gauntlets, 0.035f, 5, 4.0f, 0.0f, 0.0f, 0.0f, 230},
            {"Plate Greaves", ArmorSlot::Greaves, 0.055f, 9, 7.0f, 0.0f, 0.0f, 0.0f, 270},
            // 7: Aurelia Arcanist Vestments
            {"Arcanist Circlet", ArmorSlot::Helm, 0.025f, 2, 1.0f, 0.10f, 0.05f, 0.0f, 300},
            {"Arcanist Robe", ArmorSlot::Chest, 0.055f, 4, 2.6f, 0.18f, 0.08f, 0.0f, 420},
            {"Arcanist Cuffs", ArmorSlot::Gauntlets, 0.02f, 2, 0.8f, 0.08f, 0.04f, 0.0f, 250},
            {"Arcanist Vestments", ArmorSlot::Greaves, 0.025f, 3, 1.5f, 0.10f, 0.05f, 0.0f, 290},
            // 8: Gilded Sentinel Plate
            {"Sentinel Helm", ArmorSlot::Helm, 0.075f, 11, 5.8f, 0.03f, 0.0f, 0.0f, 390},
            {"Sentinel Cuirass", ArmorSlot::Chest, 0.16f, 26, 14.5f, 0.05f, 0.0f, 0.0f, 540},
            {"Sentinel Gauntlets", ArmorSlot::Gauntlets, 0.045f, 7, 4.6f, 0.02f, 0.0f, 0.0f, 320},
            {"Sentinel Greaves", ArmorSlot::Greaves, 0.065f, 12, 7.8f, 0.02f, 0.0f, 0.0f, 370},
            // Shields (6)
            {"Wooden Shield", ArmorSlot::Shield, 0.0f, 0, 1.5f, 0.0f, 0.0f, 0.0f, 110},
            {"Buckler", ArmorSlot::Shield, 0.0f, 1, 1.0f, 0.0f, 0.05f, 0.10f, 150},
            {"Iron Round Shield", ArmorSlot::Shield, 0.0f, 2, 2.6f, 0.0f, 0.0f, 0.0f, 190},
            {"Kite Shield", ArmorSlot::Shield, 0.0f, 2, 3.0f, 0.0f, 0.0f, 0.0f, 230},
            {"Aurelia Shield", ArmorSlot::Shield, 0.02f, 4, 3.6f, 0.08f, 0.0f, 0.0f, 360},
            {"Tower Shield", ArmorSlot::Shield, 0.0f, 5, 9.0f, 0.0f, 0.0f, 0.0f, 340},
        }};
        return kArmor[std::size_t(a)];
    }
    inline const char* armorSlotName(ArmorSlot s) {
        static const char* names[] = {"Helm", "Chest", "Gauntlets", "Greaves", "Shield"};
        return names[std::size_t(s)];
    }
    // Set index 0..kArmorSetCount-1 for body slots, or 0..kShieldCount-1 for shields
    inline ArmorId armorPiece(ArmorSlot slot, int set) {
        if (slot == ArmorSlot::Shield) return ArmorId(int(ArmorId::WoodenShield) + set);
        return ArmorId(set * 4 + int(slot));
    }
    inline int armorSet(ArmorId a) {
        return a >= ArmorId::WoodenShield ? int(a) - int(ArmorId::WoodenShield) : int(a) / 4;
    }

    // How a shield takes a blow while blocking
    struct ShieldDef {
        float chip = 0.15f;   // Fraction of a blocked blow that still hurts
        float stamina = 1.1f; // Stamina per point of damage blocked
    };
    inline ShieldDef shieldDef(ArmorId a) {
        switch (a) {
        case ArmorId::WoodenShield: return {0.25f, 1.35f};
        case ArmorId::BucklerShield: return {0.30f, 1.25f};
        case ArmorId::IronRoundShield: return {0.18f, 1.05f};
        case ArmorId::AureliaShield: return {0.08f, 0.90f};
        case ArmorId::TowerShield: return {0.04f, 0.75f};
        default: return {0.15f, 1.1f};
        }
    }

    // A class is where a run starts: attributes, weapon and armour, plus one small trait that stays for the
    // whole run. Everything else comes from gear and levels, so a run can drift into any build
    struct ClassDef {
        std::string_view name;
        std::string_view description;
        std::array<int, kStatCount> stats{}; // Starting Vigor, Endurance, Strength, Dexterity, Intelligence
        WeaponId weapon = WeaponId::Sword;
        std::array<ArmorId, kArmorSlotCount> armor{ArmorId::Count, ArmorId::Count, ArmorId::Count,
                                                   ArmorId::Count,
                                                   ArmorId::Count}; // Helm, chest, gauntlets, greaves, shield
        std::string_view trait;                                     // The class's lasting trait, for menus
        float blockStamina = 1.0f;                                  // × the stamina a blocked blow costs
        float poise = 1.0f;                                         // × the armour's poise
        float backstab = 1.0f;                                      // × backstab and riposte damage
        float rollCost = 1.0f;                                      // × the roll's stamina
        float spellCost = 1.0f;                                     // × the stamina of magic attacks
    };

    // What a weapon asks of its wielder: below a requirement it hits weaker, above it the weapon's
    // attributes add damage in its own mix
    struct WeaponScaling {
        std::array<int, 3> requirement{}; // Strength, Dexterity, Intelligence
        std::array<float, 3> scaling{};   // Share of each attribute's bonus (sums to 1)
        float backstab = 2.0f;            // Damage × on backstabs (half of it on ripostes)
        bool bareParry = false;           // Parries without a shield (a longer window, no lasting guard)
    };

    inline const WeaponScaling& weaponScaling(WeaponId id) {
        //                         Str Dex Int    Str   Dex   Int
        static const std::array<WeaponScaling, kWeaponCount> kScaling{{
            {{2, 2, 0}, {0.5f, 0.5f, 0.0f}},             // Sword
            {{3, 1, 0}, {0.7f, 0.3f, 0.0f}},             // Axe
            {{5, 0, 0}, {1.0f, 0.0f, 0.0f}},             // Greataxe
            {{4, 2, 0}, {0.7f, 0.3f, 0.0f}},             // Greatsword
            {{0, 4, 0}, {0.0f, 1.0f, 0.0f}, 3.0f, true}, // Daggers
            {{0, 0, 4}, {0.0f, 0.0f, 1.0f}},             // Staff
            {{0, 1, 3}, {0.0f, 0.0f, 1.0f}},             // Wand
            {{3, 0, 0}, {1.0f, 0.0f, 0.0f}},             // Mace
            {{5, 0, 0}, {1.0f, 0.0f, 0.0f}},             // Warhammer
            {{4, 2, 0}, {0.6f, 0.4f, 0.0f}},             // Halberd
            {{2, 3, 0}, {0.4f, 0.6f, 0.0f}},             // Spear
            {{1, 4, 0}, {0.2f, 0.8f, 0.0f}, 2.6f, true}, // Rapier
            {{1, 4, 0}, {0.2f, 0.8f, 0.0f}},             // Scimitar
            {{4, 1, 0}, {0.8f, 0.2f, 0.0f}},             // Flail
            {{4, 2, 0}, {0.65f, 0.35f, 0.0f}},           // Claymore
            {{5, 1, 0}, {0.9f, 0.1f, 0.0f}},             // Battleaxe
            {{3, 3, 0}, {0.5f, 0.5f, 0.0f}},             // Glaive
            {{0, 5, 0}, {0.0f, 1.0f, 0.0f}, 3.2f, true}, // Twin Claws
            {{0, 0, 5}, {0.0f, 0.0f, 1.0f}},             // Aurelia Scepter
            {{0, 1, 4}, {0.0f, 0.0f, 1.0f}},             // Hollow Tome
        }};
        return kScaling[std::size_t(id)];
    }

    // Multipliers on the class's numbers
    struct RaceDef {
        std::string_view name;
        std::string_view description;
        float health = 1.0f;
        float physicalDamage = 1.0f;
        float magicDamage = 1.0f;
        float speed = 1.0f;       // Run speed
        float attackSpeed = 1.0f; // Attacks (and their animations) play this much faster
    };

    inline const RaceDef& raceDef(Race r) {
        static const std::array<RaceDef, kRaceCount> kRaces{{
            {"Human", "Balanced.", 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
            {"Elf", "Less health; stronger magic; moves and attacks faster.", 0.88f, 0.95f, 1.12f, 1.08f,
             1.1f},
            {"Orc", "More health; harder blows, weaker magic; slower.", 1.15f, 1.12f, 0.9f, 0.9f, 0.92f},
        }};
        return kRaces[std::size_t(r)];
    }

    inline const ClassDef& classDef(PlayerClass c) {
        //  stats: Vigor, Endurance, Strength, Dexterity, Intelligence
        static const std::array<ClassDef, kClassCount> kClasses{{
            {"Knight",
             "Sword and shield. Blocks and parries.",
             {3, 3, 2, 2, 1},
             WeaponId::Sword,
             {ArmorId::VanguardHelm, ArmorId::VanguardSurcoat, ArmorId::VanguardGauntlets,
              ArmorId::VanguardGreaves, ArmorId::KiteShield},
             "Trait: blocks cost 25% less stamina.",
             0.75f},
            {"Barbarian",
             "Greataxe. Huge swings, unstoppable heavies. No shield.",
             {6, 2, 5, 1, 0},
             WeaponId::Greataxe,
             {ArmorId::ExileCrown, ArmorId::ExileHarness, ArmorId::ExileWraps, ArmorId::ExileGreaves,
              ArmorId::Count},
             "Trait: 15% more poise.",
             1.0f,
             1.15f},
            {"Rogue",
             "Daggers. Deadly backstabs. Parries bare-handed.",
             {2, 4, 1, 4, 1},
             WeaponId::Daggers,
             {ArmorId::ScoutHood, ArmorId::ScoutTunic, ArmorId::ScoutBracers, ArmorId::ScoutBoots,
              ArmorId::Count},
             "Trait: backstabs +20%, rolls -15%.",
             1.0f,
             1.0f,
             1.2f,
             0.85f},
            {"Mage",
             "Staff. Bolts and fire novas from range. Fragile.",
             {1, 5, 0, 1, 4},
             WeaponId::Staff,
             {ArmorId::ApprenticeHood, ArmorId::ApprenticeRobe, ArmorId::ApprenticeWraps,
              ArmorId::ApprenticeSkirt, ArmorId::Count},
             "Trait: spells cost 20% less.",
             1.0f,
             1.0f,
             1.0f,
             1.0f,
             0.8f},
        }};
        return kClasses[std::size_t(c)];
    }

    struct PlayerRules {
        float baseHealth = 64.0f, healthPerVigor = 12.0f;
        float baseStamina = 76.0f, staminaPerEndurance = 8.0f;
        float damagePerPoint = 0.08f;    // +8 % per attribute point above a weapon's requirement (by its mix)
        float penaltyPerMissing = 0.15f; // −15 % per point missing below a requirement…
        float minRequirementFactor = 0.4f; // …down to this
        float staminaRegen = 45.0f;        // Per second, after staminaDelay without spending
        float staminaDelay = 0.6f;
        float blockRegenFactor = 0.35f; // Regeneration while blocking
        float runSpeed = 7.0f;
        float blockSpeed = 2.6f;
        float radius = 0.45f;
        float height = 2.2f;
        float comboBuffer = 0.35f; // A light pressed this close to the end of a swing chains the next one
        float rollCost = 20.0f, rollTime = 0.65f, rollIFrameStart = 0.05f, rollIFrameEnd = 0.45f,
              rollSpeed = 10.0f;
        float hitStunTime = 0.45f;
        float blockConeDegrees = 150.0f, guardBreakTime = 0.9f; // Chip and stamina: the shield (shieldDef)
        // Parry (block + light): a short active window, then a recovery that a whiff can be punished in
        float parryCost = 10.0f, parryTime = 0.6f, parryStart = 0.05f, parryWindow = 0.2f;
        // A parry that met its blow: the shock, then the hero is free. A light (even pressed during the
        // shock) or a roll leaves it from parryRiposteAt on
        float parrySuccessTime = 0.4f, parryRiposteAt = 0.14f;
        float parryPush = 3.5f;       // How hard the parried creature reels back (m/s, decays)
        float bareParryBonus = 0.05f; // Extra window for bare-handed parries (the rogue)
        float riposteTime = 0.9f, riposteHit = 0.35f, riposteDamage = 3.0f; // × the heavy attack
        // Backstab (a light from behind a creature that isn't swinging, not a boss): its own action,
        // invulnerable throughout; the hero settles behind the victim, the blow lands at backstabHit (the
        // heavy's damage × the weapon's and class's backstab, × 1.5 on one that hadn't noticed), and the
        // victim, held all along, gets up backstabGetUp after the hero is done
        float backstabTime = 1.3f, backstabHit = 0.55f, backstabGetUp = 0.6f;
        float backstabReach = 1.4f;     // Beyond the creature's radius
        float backstabBehind = 110.0f;  // Degrees from its front: further round than this is behind
        float backstabDistance = 0.55f; // The hero settles this far behind the creature's radius
        int flasks = 3;
        float flaskHeal = 0.45f; // Of max health
        float flaskTime = 1.1f, flaskHealAt = 0.6f;
        float interactRadius = 2.2f;
        // Equip load: 0 at no armour, 1 at heavyLoad; moving and rolling get slower as it grows
        float heavyLoad = 30.0f;
        float lightSpeed = 1.1f, loadSpeedLoss = 0.2f; // Run speed × (lightSpeed − loss × load)
        float lightRoll = 1.1f, loadRollLoss = 0.25f;  // Roll speed × (lightRoll − loss × load)
        float poiseRecovery = 2.0f;                    // Seconds without being hit restore full poise
    };

    // The boss at the end of each floor (last floor of every act is always its Warden)
    inline EnemyKind bossOfDepth(int depth) {
        static constexpr EnemyKind kBosses[kFinalDepth] = {
            EnemyKind::Brute,         EnemyKind::Warden, // The Barracks of the Pact
            EnemyKind::AbyssalWeaver, EnemyKind::Warden, // The Containment Galleries
            EnemyKind::ForgeColossus, EnemyKind::Warden, // The Aurelia Forges
            EnemyKind::Warden};                          // The Hollow Heart
        return kBosses[(depth - 1) % kFinalDepth];
    }

    // The common creatures of a floor and how often each turns up (weights; 0 = an unused slot). Every floor
    // brings in a kind or two and retires the weakest, so the depth gets harder through what you meet rather
    // than through bigger numbers on the same creatures
    struct RosterEntry {
        EnemyKind kind = EnemyKind::Minion;
        int weight = 0;
    };
    using Roster = std::array<RosterEntry, 6>;
    inline const Roster& rosterOfDepth(int depth) {
        using K = EnemyKind;
        static constexpr std::array<Roster, kFinalDepth> kRosters{{
            // The Barracks of the Pact: the brood's small fry, then the first blades and spears
            {{{K::Minion, 60}, {K::Skitterer, 40}}},
            {{{K::Minion, 35}, {K::Skitterer, 25}, {K::Rogue, 25}, {K::Lancer, 15}}},
            // The Containment Galleries: what kept its distance, bolts and acid
            {{{K::Minion, 15}, {K::Skitterer, 15}, {K::Rogue, 25}, {K::Lancer, 20}, {K::Mage, 25}}},
            {{{K::Skitterer, 10}, {K::Rogue, 20}, {K::Lancer, 20}, {K::Mage, 25}, {K::Spitter, 25}}},
            // The Aurelia Forges: shells and hulks that take a beating
            {{{K::Lancer, 15}, {K::Mage, 15}, {K::Spitter, 15}, {K::Warrior, 30}, {K::Husk, 25}}},
            {{{K::Mage, 15}, {K::Spitter, 15}, {K::Warrior, 20}, {K::Husk, 25}, {K::Golem, 25}}},
            // The Hollow Heart: the shades, among the worst of the forges
            {{{K::Mage, 10},
              {K::Spitter, 10},
              {K::Warrior, 15},
              {K::Husk, 15},
              {K::Golem, 20},
              {K::Shade, 30}}},
        }};
        return kRosters[std::size_t(std::clamp(depth, 1, kFinalDepth) - 1)];
    }

    // How much of a room's threat budget a creature takes (a crawler is 2): a room of tough creatures holds
    // fewer of them
    inline int threatOf(EnemyKind kind) {
        switch (kind) {
        case EnemyKind::Minion:
        case EnemyKind::Skitterer: return 2;
        case EnemyKind::Rogue:
        case EnemyKind::Lancer:
        case EnemyKind::Mage:
        case EnemyKind::Spitter: return 3;
        case EnemyKind::Warrior:
        case EnemyKind::Husk:
        case EnemyKind::Shade: return 4;
        case EnemyKind::Golem: return 5;
        default: return 8; // Bosses
        }
    }

    // The first floor a kind lives on (in a roster or as a boss); kFinalDepth + 1 for one that never does
    inline int debutDepth(EnemyKind kind) {
        for (int depth = 1; depth <= kFinalDepth; ++depth) {
            if (bossOfDepth(depth) == kind) return depth;
            for (const RosterEntry& e : rosterOfDepth(depth))
                if (e.kind == kind && e.weight > 0) return depth;
        }
        return kFinalDepth + 1;
    }

    // One kind of enemy. Health and damage grow a little on each floor after its first (see Rules::scaled*)
    struct EnemyStats {
        std::string_view name;
        float health = 60.0f;
        float speed = 2.8f;
        float damage = 20.0f;
        float attackRange = 2.0f;
        float windup = 0.7f, active = 0.2f, recover = 0.9f; // The player's window is the recovery
        float stagger = 0.5f;
        float poise = 0.0f; // 0 = heavies always stagger; else accumulated damage breaks it
        float sightRange = 12.0f;
        float radius = 0.45f;
        float scale = 1.0f; // Of the model and the hit radius
        int souls = 40;
        bool ranged = false; // Casts bolts from range instead of closing in
    };

    struct ConsumableInfo {
        std::string_view name;
        std::string_view description;
        bool thrown = false;
        int price = 0; // Souls at an altar or a merchant, on the first floor (prices grow with the depth)
    };
    inline ConsumableInfo consumableInfo(Consumable c) {
        switch (c) {
        case Consumable::EmberOil: return {"Ember Oil", "+30% damage for 60 s", false, 120};
        case Consumable::AshWard: return {"Ash Ward", "-40% damage taken for 30 s", false, 140};
        case Consumable::SoulLure: return {"Soul Lure", "Double souls until the floor ends", false, 160};
        case Consumable::ClearDraught:
            return {"Clear Draught", "Full stamina; it returns twice as fast for 20 s", false, 90};
        case Consumable::Firebomb: return {"Firebomb", "Thrown: bursts in flames that burn foes", true, 110};
        case Consumable::ThrowingKnife: return {"Throwing Knife", "Thrown: fast and straight", true, 60};
        case Consumable::FrostFlask: return {"Frost Flask", "Thrown: chills and slows foes", true, 100};
        case Consumable::IronElixir:
            return {"Iron Elixir", "+30% defence and +25 poise for 20 s", false, 150};
        case Consumable::ArcaneTonic: return {"Arcane Tonic", "+35% magic damage for 45 s", false, 130};
        case Consumable::SoulShard: return {"Soul Shard", "Crush for instant souls", false, 140};
        case Consumable::VenomDart: return {"Venom Dart", "Thrown: poisons foes over time", true, 75};
        default: return {"?", ""};
        }
    }

    // What the consumables do
    struct ConsumableRules {
        float useTime = 0.7f, useAt = 0.35f;      // Drinking or rubbing: the effect starts at useAt
        float throwTime = 0.55f, throwAt = 0.22f; // The item leaves the hand at throwAt
        float oilTime = 60.0f, oilDamage = 1.3f;
        float wardTime = 30.0f, wardTaken = 0.6f;
        float lureSouls = 2.0f;
        float draughtTime = 20.0f, draughtRegen = 2.0f;
        float ironTime = 20.0f, ironDefence = 0.30f, ironPoise = 25.0f;
        float arcaneTime = 45.0f, arcaneDamage = 1.35f;
        int shardSouls = 180;
        // Thrown: damage at depth 1, +perDepth per floor below (so they keep up with the enemies)
        float perDepth = 0.2f;
        float bombDamage = 40.0f, bombRadius = 2.6f, bombSpeed = 8.0f, bombLift = 3.0f, gravity = 14.0f;
        float bombFireRadius = 1.8f, bombFireTime = 4.0f;
        float frostDamage = 18.0f, frostRadius = 2.8f, frostSlowTime = 5.0f;
        float knifeDamage = 18.0f, knifeSpeed = 24.0f;
        float venomDamage = 10.0f, venomTime = 6.0f, venomDps = 8.0f;
    };

    struct Rules {
        PlayerRules player;
        std::array<EnemyStats, kEnemyKindCount> enemies{{
            // name, hp, speed, dmg, range, windup, active, recover, stagger, poise, sight, radius, scale,
            // souls, ranged
            {"Crawler", 45, 3.9f, 14, 1.9f, 0.55f, 0.2f, 0.8f, 0.5f, 0, 11, 0.45f, 0.95f, 30},
            {"Skitterer", 32, 5.2f, 11, 1.7f, 0.35f, 0.14f, 0.50f, 0.45f, 0, 12, 0.38f, 0.85f, 35},
            {"Carapace", 110, 2.7f, 30, 2.3f, 0.95f, 0.25f, 1.1f, 0.4f, 40, 11, 0.55f, 1.1f, 80},
            {"Crystal Stalker", 55, 4.8f, 16, 1.8f, 0.4f, 0.15f, 0.55f, 0.5f, 0, 13, 0.42f, 1.0f, 50},
            {"Bone Lancer", 78, 3.4f, 22, 3.3f, 0.65f, 0.20f, 0.85f, 0.45f, 20, 13, 0.48f, 1.05f, 75},
            {"Echo", 40, 2.4f, 22, 9.0f, 1.0f, 0.1f, 1.4f, 0.6f, 0, 14, 0.42f, 1.0f, 60, true},
            {"Acid Spitter", 55, 2.5f, 18, 9.5f, 0.9f, 0.1f, 1.3f, 0.55f, 0, 14, 0.46f, 1.0f, 65, true},
            {"Rusted Husk", 135, 2.2f, 34, 2.5f, 1.05f, 0.28f, 1.15f, 0.4f, 55, 11, 0.60f, 1.15f, 95},
            {"Forge Golem", 175, 2.0f, 40, 2.7f, 1.15f, 0.30f, 1.25f, 0.35f, 85, 12, 0.68f, 1.25f, 125},
            {"Hollow Shade", 62, 5.0f, 24, 2.0f, 0.42f, 0.16f, 0.60f, 0.55f, 0, 14, 0.42f, 1.0f, 90},
            {"The Shellback", 420, 2.9f, 34, 2.8f, 1.0f, 0.3f, 1.1f, 0.7f, 90, 18, 0.85f, 1.6f, 300},
            {"Echo Matron", 300, 2.6f, 24, 11.0f, 0.9f, 0.1f, 1.0f, 0.7f, 70, 20, 0.75f, 1.5f, 300, true},
            {"The Gilded Stalker", 340, 5.0f, 26, 2.2f, 0.5f, 0.2f, 0.7f, 0.6f, 60, 20, 0.7f, 1.45f, 300},
            {"The Abyssal Weaver", 370, 2.7f, 26, 11.5f, 0.85f, 0.12f, 0.95f, 0.7f, 75, 20, 0.8f, 1.55f, 360,
             true},
            {"The Forge Colossus", 520, 2.4f, 40, 3.1f, 1.1f, 0.32f, 1.15f, 0.65f, 110, 20, 0.95f, 1.75f,
             420},
            {"The Hollow Warden", 650, 3.1f, 38, 3.2f, 0.9f, 0.3f, 1.0f, 0.7f, 120, 20, 0.9f, 1.7f, 600},
        }};
        float boltSpeed = 10.0f;
        float boltRadius = 0.35f;
        // A creature is met at its own numbers on its first floor (debutDepth) and gains only a little on
        // each floor after it: the depth's difficulty comes from the rosters, not from inflating the same
        // creature
        float healthPerFloorSeen = 0.04f; // +4 % health per floor after its first
        float damagePerFloorSeen = 0.025f;
        float soulsPerDepth = 0.33f; // Souls grow with the depth itself: they pay for levels and shop prices
        // Traps and hazards
        float spikePeriod = 3.0f, spikeWarn = 1.6f, spikeUp = 2.1f, spikeDamage = 18.0f,
              spikeEnemyDamage = 30.0f;
        float fireDps = 14.0f;
        float explosionRadius = 3.2f, explosionDamage = 35.0f, explosionFuse = 1.4f;

        const EnemyStats& stats(EnemyKind kind) const { return enemies[std::size_t(kind)]; }
        static int floorsSeen(EnemyKind kind, int depth) { return std::max(0, depth - debutDepth(kind)); }
        float scaledHealth(EnemyKind kind, int depth) const {
            return stats(kind).health * (1.0f + healthPerFloorSeen * float(floorsSeen(kind, depth)));
        }
        float scaledDamage(EnemyKind kind, int depth) const {
            return stats(kind).damage * (1.0f + damagePerFloorSeen * float(floorsSeen(kind, depth)));
        }
        int scaledSouls(EnemyKind kind, int depth) const {
            return int(float(stats(kind).souls) * (1.0f + soulsPerDepth * float(depth - 1)));
        }
        // Souls for the next level when `level` levels were bought this run
        static int levelCost(int level) { return 120 + 70 * level + 12 * level * level; }
        // Souls to take a weapon from +level to +level+1 at a forge; each level adds 12 % damage
        static int forgeCost(int level) { return 150 + 130 * level; }
        // How often a chest's third offer is a free +1 on the weapon in hand (while below the max)
        static constexpr float kChestUpgradeChance = 0.3f;
        static constexpr float kTreasureUpgradeChance = 0.5f;
        // Shops: souls for relics (by rarity), consumables (consumableInfo price × count) and a tempering;
        // everything costs +perDepth more on each floor below the first
        static constexpr int kCommonRelicPrice = 300, kRareRelicPrice = 550;
        static constexpr float kShopPricePerDepth = 0.3f;
        static int shopPrice(int base, int depth) {
            return int(float(base) * (1.0f + kShopPricePerDepth * float(depth - 1)) + 0.5f);
        }
        // How often a chest's second offer is a few consumables (2..3)
        static constexpr float kChestConsumableChance = 0.35f;
        ConsumableRules items;
        static float forgeDamage(int level) { return 1.0f + 0.12f * float(level); }
    };
    // The game's numbers: one constant set, shared by the game, the player and the creatures
    inline const Rules kRules{};

    // How copies of a relic add up within a run
    enum class RelicKind : std::uint8_t {
        Softcap, // Numbers that could break the balance: each copy closes the same share of the gap to a cap
        Stack,   // Identical copies, each worth the same (+1 flask, one more save)
        Unique   // Once per run (abilities, the cursed pacts)
    };

    struct RelicInfo {
        std::string_view name;
        std::string_view description; // What the first copy does
        Rarity rarity = Rarity::Common;
        RelicKind kind = RelicKind::Unique;
        float cap = 1.0f; // Softcap: the most all copies together can reach, in first copies
    };
    inline RelicInfo relicInfo(Relic r) {
        using K = RelicKind;
        switch (r) {
        case Relic::EmberHeart: return {"Ember Heart", "+30 max health", Rarity::Common, K::Stack};
        case Relic::Whetstone: return {"Whetstone", "+15% damage", Rarity::Common, K::Softcap, 4.0f};
        case Relic::IronSkin: return {"Iron Skin", "-15% damage taken", Rarity::Common, K::Softcap, 3.5f};
        case Relic::SwiftBoots:
            return {"Swift Boots", "Faster, cheaper rolls", Rarity::Common, K::Softcap, 2.4f};
        case Relic::DeepFlask: return {"Deep Flask", "+1 flask", Rarity::Common, K::Stack};
        case Relic::SoulSiphon: return {"Soul Siphon", "+50% souls", Rarity::Common, K::Softcap, 4.0f};
        case Relic::StaminaLeech:
            return {"Stamina Leech", "Hits restore stamina", Rarity::Common, K::Softcap, 3.0f};
        case Relic::FeatherStep:
            return {"Feather Step", "Longer roll invulnerability", Rarity::Common, K::Softcap, 2.5f};
        case Relic::BloodFang: return {"Blood Fang", "Heal 3 on every hit", Rarity::Rare, K::Softcap, 3.0f};
        case Relic::EmberTrail: return {"Ember Trail", "Rolls leave burning embers", Rarity::Rare};
        case Relic::ParryBloom: return {"Parry Bloom", "Parries heal 15 and refill stamina", Rarity::Rare};
        case Relic::EchoStrike: return {"Echo Strike", "Combo finishers release a shockwave", Rarity::Rare};
        case Relic::ThornGuard:
            return {"Thorn Guard", "Blocked attackers take 60% back", Rarity::Rare, K::Softcap, 2.5f};
        case Relic::AssassinMark:
            return {"Assassin's Mark", "Critical hits deal +50%", Rarity::Rare, K::Softcap, 4.0f};
        case Relic::SecondWind:
            return {"Second Wind", "Survive one lethal hit per floor", Rarity::Rare, K::Stack};
        case Relic::BerserkerBrand:
            return {"Berserker Brand", "Up to +50% damage at low health", Rarity::Rare, K::Softcap, 3.0f};
        case Relic::GlassSoul: return {"Glass Soul", "Double damage. Any hit kills you", Rarity::Cursed};
        case Relic::VampirePact: return {"Vampire Pact", "No flasks. Kills heal 10%", Rarity::Cursed};
        case Relic::HollowCrown:
            return {"Hollow Crown", "+30% damage and souls. Stronger foes", Rarity::Cursed};
        case Relic::ArcaneLens: return {"Arcane Lens", "+20% magic damage", Rarity::Common, K::Softcap, 3.0f};
        case Relic::QuickHand: return {"Quick Hand", "+20% stamina regen", Rarity::Common, K::Softcap, 3.0f};
        case Relic::GuardRing:
            return {"Guard Ring", "-20% block stamina cost", Rarity::Common, K::Softcap, 2.5f};
        case Relic::MiserCoin: return {"Miser's Coin", "-15% shop prices", Rarity::Common, K::Softcap, 3.0f};
        case Relic::StoneHeart: return {"Stone Heart", "+12 poise", Rarity::Common, K::Stack};
        case Relic::SpellEcho: return {"Spell Echo", "Magic casts fire an extra bolt", Rarity::Rare};
        case Relic::PoiseBreaker:
            return {"Poise Breaker", "+50% stagger damage", Rarity::Rare, K::Softcap, 2.5f};
        case Relic::ShadowCloak: return {"Shadow Cloak", "Rolls empower next hit (+40%)", Rarity::Rare};
        case Relic::PhoenixAsh: return {"Phoenix Ash", "Reviving also restores 2 flasks", Rarity::Rare};
        case Relic::SoulForge: return {"Soul Forge", "+20% forge bonus", Rarity::Rare, K::Softcap, 2.5f};
        case Relic::BloodOath: return {"Blood Oath", "+40% damage. -30% max health", Rarity::Cursed};
        case Relic::AbyssalEye: return {"Abyssal Eye", "+50% crit damage. -15% defence", Rarity::Cursed};
        case Relic::LeadShackles:
            return {"Lead Shackles", "+40 poise, +20% def. Slower roll", Rarity::Cursed};
        default: return {"?", "", Rarity::Common};
        }
    }

    // What `copies` of a relic are worth, in first copies: 0 without it, 1 with one. Stacks add up;
    // softcapped relics approach their cap (each copy closes 1/cap of the gap left); unique relics count once
    inline float relicScale(const RelicInfo& info, int copies) {
        if (copies <= 0) return 0.0f;
        switch (info.kind) {
        case RelicKind::Stack: return float(copies);
        case RelicKind::Softcap: return info.cap * (1.0f - std::pow(1.0f - 1.0f / info.cap, float(copies)));
        case RelicKind::Unique: return 1.0f;
        }
        return 1.0f;
    }

    // Where a relic choice comes from (sets the rarity odds)
    enum class RelicSource : std::uint8_t {
        Chest,    // Mostly common
        Treasure, // The floor's golden chest: mostly rare
        Boss,     // Rare
        Shrine,   // Cursed, with a rare
        StartBoon // Starting in a later act
    };

} // namespace hd
