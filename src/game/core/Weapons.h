#pragma once

#include "game/core/Skills.h"
#include "game/core/Types.h"

#include <array>
#include <string_view>

// The weapons: each one's blows (WeaponDef), the family it belongs to (Moveset) and what it asks of its
// wielder (WeaponScaling). Times in seconds, distances in metres, speeds in m/s, angles in degrees.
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
        std::array<AttackDef, 4> combo; // Light attacks chain through these
        int comboLength = 3;
        AttackDef heavy;
        bool superArmor = false; // Heavies can't be interrupted
        MagicHeavy magicHeavy = MagicHeavy::None;
        float boltSpeed = 14.0f; // Magic: light attacks shoot bolts
        float stagger = 1.0f;    // × poise damage (blunt weapons break guards)
        // Filled in from the family below (weaponDef)
        MovesetId family = MovesetId::StraightSword;
        Status status = Status::Count; // What its blows leave on a creature (Count = nothing)
        AttackDef roll{}, run{};       // The light out of a roll, and at the end of a run
        AttackDef skill{};             // Its skill as a blow (core/Skills.h has the rest)
    };

    // A family of weapons: how it is fought with. Damage and reach stay each weapon's own; the family says
    // what its light becomes out of a roll or a run, how soon it lets go into a roll, what charging its heavy
    // is worth, and how much its blows weigh (hitstop, shake, how far bodies fly)
    struct ContextAttack {
        float time = 0.5f, hitStart = 0.18f, hitEnd = 0.3f;
        float damage = 1.2f; // × the first light's
        float reach = 0.0f;  // Added to the first light's
        float cone = 120.0f;
        float lunge = 3.0f;
    };
    struct Moveset {
        std::string_view name;
        std::string_view style; // One line for the inventory
        ContextAttack roll, run;
        float rollCancel = 0.05f;  // Seconds after a blow ends before a roll may cut the recovery
        float chargeTime = 0.9f;   // Holding the heavy: seconds to a full charge…
        float chargeDamage = 0.6f; // …worth this much more damage
        float weight = 1.0f;       // How heavy its blows feel (0.6 daggers .. 1.6 warhammer)
    };

    inline const Moveset& movesetDef(MovesetId id) {
        static const std::array<Moveset, kMovesetCount> kMovesets{{
            // name, style, {roll: time start end dmg reach cone lunge}, {run}, cancel, charge, weight
            {"Straight sword",
             "Balanced: three blows and a leaping cut",
             {0.45f, 0.13f, 0.25f, 1.15f, 0.4f, 60, 3.5f},
             {0.75f, 0.3f, 0.45f, 1.7f, 0.3f, 120, 6.0f},
             0.05f,
             0.9f,
             0.6f,
             1.0f},
            {"Short sword",
             "Close and quick: four blows, and a roll cuts any of them short",
             {0.3f, 0.07f, 0.17f, 1.5f, 0.3f, 90, 4.5f},
             {0.5f, 0.18f, 0.3f, 1.8f, 0.4f, 90, 7.0f},
             -0.04f,
             0.6f,
             0.5f,
             0.75f},
            {"Long sword",
             "Reach: keep them at the tip, finish with the long thrust",
             {0.5f, 0.16f, 0.28f, 1.25f, 0.9f, 45, 4.0f},
             {0.8f, 0.32f, 0.46f, 1.9f, 1.1f, 45, 6.5f},
             0.08f,
             1.0f,
             0.8f,
             1.1f},
            {"Greatsword",
             "Slow, wide arcs nothing interrupts",
             {0.8f, 0.3f, 0.46f, 1.2f, 0.2f, 300, 2.5f},
             {1.0f, 0.45f, 0.62f, 1.7f, 0.4f, 130, 5.0f},
             0.1f,
             1.1f,
             0.8f,
             1.4f},
            {"Paired blades",
             "Flurries, and death from behind",
             {0.36f, 0.09f, 0.2f, 1.7f, 0.3f, 130, 5.0f},
             {0.5f, 0.18f, 0.3f, 2.0f, 0.5f, 110, 8.0f},
             -0.03f,
             0.6f,
             0.7f,
             0.65f},
            {"Rapier",
             "Thrusts in a line; a long lunge out of a run",
             {0.36f, 0.1f, 0.2f, 1.5f, 0.6f, 40, 5.5f},
             {0.6f, 0.22f, 0.34f, 2.1f, 1.0f, 40, 9.0f},
             0.0f,
             0.7f,
             0.8f,
             0.8f},
            {"Curved sword",
             "Flowing cuts that never quite stop; opens wounds",
             {0.45f, 0.13f, 0.28f, 1.2f, 0.3f, 360, 3.0f},
             {0.6f, 0.22f, 0.38f, 1.6f, 0.4f, 200, 6.5f},
             0.0f,
             0.8f,
             0.6f,
             0.9f},
            {"Axe",
             "Chops that bite deep",
             {0.5f, 0.17f, 0.3f, 1.2f, 0.2f, 140, 3.0f},
             {0.8f, 0.34f, 0.48f, 1.8f, 0.2f, 110, 5.5f},
             0.06f,
             1.0f,
             0.8f,
             1.2f},
            {"Great axe",
             "Reaping spins for a crowd",
             {0.8f, 0.3f, 0.48f, 1.15f, 0.2f, 360, 2.0f},
             {1.05f, 0.48f, 0.64f, 1.7f, 0.2f, 150, 5.0f},
             0.12f,
             1.2f,
             0.9f,
             1.5f},
            {"Bludgeon",
             "Breaks guards and poise",
             {0.5f, 0.17f, 0.3f, 1.2f, 0.2f, 130, 3.0f},
             {0.8f, 0.34f, 0.48f, 1.7f, 0.2f, 110, 5.0f},
             0.06f,
             1.0f,
             0.8f,
             1.25f},
            {"Great hammer",
             "Two blows that shake the floor",
             {0.9f, 0.36f, 0.52f, 1.2f, 0.2f, 180, 2.0f},
             {1.15f, 0.54f, 0.7f, 1.8f, 0.4f, 160, 4.5f},
             0.14f,
             1.3f,
             1.0f,
             1.6f},
            {"Polearm",
             "Sweeps the ground around, strikes from afar",
             {0.65f, 0.24f, 0.4f, 1.1f, 0.2f, 360, 1.5f},
             {0.9f, 0.38f, 0.54f, 1.7f, 0.4f, 90, 5.5f},
             0.1f,
             1.0f,
             0.7f,
             1.3f},
            {"Spear",
             "Thrusts out of reach, and a charge",
             {0.42f, 0.13f, 0.25f, 1.3f, 0.4f, 40, 4.0f},
             {0.75f, 0.28f, 0.46f, 2.0f, 0.6f, 40, 9.0f},
             0.03f,
             0.8f,
             0.8f,
             0.95f},
            {"Sorcery",
             "Casts from afar",
             {0.36f, 0.14f, 0.16f, 0.9f, 0.0f, 0, 0.0f},
             {0.45f, 0.2f, 0.22f, 1.3f, 0.0f, 0, 0.0f},
             0.0f,
             1.0f,
             0.8f,
             0.8f},
            {"Scythe",
             "Reaps in half circles, and wounds everything it passes",
             {0.65f, 0.24f, 0.42f, 1.2f, 0.3f, 360, 2.0f},
             {0.9f, 0.38f, 0.56f, 1.7f, 0.5f, 220, 5.0f},
             0.08f,
             1.0f,
             0.7f,
             1.2f},
            {"Fists",
             "Right on top of them: four blows and an uppercut",
             {0.3f, 0.08f, 0.17f, 1.6f, 0.2f, 90, 5.0f},
             {0.5f, 0.18f, 0.3f, 2.2f, 0.3f, 80, 8.5f},
             -0.05f,
             0.7f,
             0.9f,
             0.9f},
        }};
        return kMovesets[std::size_t(id)];
    }

    inline const WeaponDef& weaponDef(WeaponId id) {
        //                 cost  time  start end   dmg   reach cone  lunge
        static const std::array<WeaponDef, kWeaponCount> kWeapons = [] {
            std::array<WeaponDef, kWeaponCount> all{{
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
                {"Shortsword",
                 Grip::OneHanded,
                 {{{10, 0.36f, 0.1f, 0.2f, 14, 2.0f, 130, 2.2f},
                   {10, 0.34f, 0.1f, 0.2f, 15, 2.0f, 130, 2.2f},
                   {10, 0.34f, 0.1f, 0.2f, 16, 2.0f, 70, 2.6f},
                   {14, 0.5f, 0.18f, 0.3f, 27, 2.2f, 150, 3.4f}}},
                 4,
                 {22, 0.75f, 0.3f, 0.44f, 36, 2.3f, 90, 4.0f}},
                {"Longsword",
                 Grip::TwoHanded,
                 {{{16, 0.62f, 0.22f, 0.36f, 24, 3.2f, 130, 1.6f},
                   {16, 0.6f, 0.22f, 0.36f, 26, 3.2f, 140, 1.6f},
                   {20, 0.78f, 0.32f, 0.46f, 42, 3.9f, 40, 4.0f}}},
                 3,
                 {32, 1.05f, 0.5f, 0.66f, 58, 3.6f, 90, 3.0f}},
                {"Scythe",
                 Grip::TwoHanded,
                 {{{18, 0.72f, 0.28f, 0.44f, 24, 3.2f, 210, 1.2f},
                   {18, 0.7f, 0.28f, 0.44f, 26, 3.2f, 210, 1.2f},
                   {24, 0.95f, 0.38f, 0.58f, 38, 3.4f, 360, 1.6f}}},
                 3,
                 {34, 1.15f, 0.54f, 0.72f, 56, 3.6f, 180, 2.4f}},
                {"Gauntlets",
                 Grip::Dual,
                 {{{8, 0.32f, 0.09f, 0.18f, 12, 1.7f, 80, 2.4f},
                   {8, 0.3f, 0.08f, 0.17f, 13, 1.7f, 80, 2.4f},
                   {9, 0.34f, 0.1f, 0.2f, 16, 1.7f, 120, 2.4f},
                   {13, 0.52f, 0.18f, 0.3f, 30, 1.9f, 90, 3.2f}}},
                 4,
                 {22, 0.85f, 0.36f, 0.5f, 44, 2.1f, 100, 4.5f},
                 false,
                 MagicHeavy::None,
                 14.0f,
                 1.6f},
            }};
            const auto is = [&](WeaponId weapon, MovesetId family, Status status = Status::Count) {
                all[std::size_t(weapon)].family = family;
                all[std::size_t(weapon)].status = status;
            };
            using W = WeaponId;
            using M = MovesetId;
            is(W::Sword, M::StraightSword);
            is(W::Shortsword, M::ShortSword);
            is(W::Longsword, M::LongSword);
            is(W::Greatsword, M::Greatsword);
            is(W::Claymore, M::Greatsword);
            is(W::Daggers, M::Paired, Status::Poison);
            is(W::TwinClaws, M::Paired, Status::Bleed);
            is(W::Rapier, M::Rapier);
            is(W::Scimitar, M::Curved, Status::Bleed);
            is(W::Axe, M::Axe);
            is(W::Greataxe, M::GreatAxe);
            is(W::Battleaxe, M::GreatAxe);
            is(W::Mace, M::Blunt);
            is(W::Flail, M::Blunt);
            is(W::Warhammer, M::GreatHammer);
            is(W::Halberd, M::Polearm);
            is(W::Glaive, M::Polearm, Status::Bleed);
            is(W::Spear, M::Spear);
            is(W::Staff, M::Sorcery, Status::Burning);
            is(W::Wand, M::Sorcery);
            is(W::AureliaScepter, M::Sorcery);
            is(W::HollowTome, M::Sorcery, Status::Frost);
            is(W::Scythe, M::Scythe, Status::Bleed);
            is(W::Gauntlets, M::Fists);
            // The warhammer swings twice, not three times; the claws once more
            WeaponDef& hammer = all[std::size_t(W::Warhammer)];
            hammer.combo[1] = hammer.combo[2];
            hammer.comboLength = 2;
            WeaponDef& claws = all[std::size_t(W::TwinClaws)];
            claws.combo[3] = claws.combo[2];
            claws.combo[2] = claws.combo[0];
            claws.comboLength = 4;
            for (std::size_t i = 0; i < all.size(); ++i) {
                WeaponDef& w = all[i];
                const Moveset& m = movesetDef(w.family);
                const auto attack = [&](const ContextAttack& c) {
                    const AttackDef& first = w.combo[0];
                    return AttackDef{
                        first.cost * 1.15f,    c.time, c.hitStart, c.hitEnd, first.damage * c.damage,
                        first.reach + c.reach, c.cone, c.lunge};
                };
                w.roll = attack(m.roll);
                w.run = attack(m.run);
                const SkillDef& s = skillDef(WeaponId(i), w.family);
                w.skill = {
                    s.cost, s.time, s.hitStart, s.hitEnd, w.heavy.damage * s.damage, w.heavy.reach + s.reach,
                    s.cone, s.lunge};
            }
            return all;
        }();
        return kWeapons[std::size_t(id)];
    }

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
            {{1, 2, 0}, {0.3f, 0.7f, 0.0f}, 2.6f},       // Shortsword
            {{3, 2, 0}, {0.5f, 0.5f, 0.0f}},             // Longsword
            {{2, 3, 2}, {0.2f, 0.4f, 0.4f}},             // Scythe
            {{3, 2, 0}, {0.6f, 0.4f, 0.0f}, 2.0f, true}, // Gauntlets
        }};
        return kScaling[std::size_t(id)];
    }

} // namespace hd
