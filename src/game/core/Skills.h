#pragma once

#include "game/core/Types.h"

#include <array>
#include <string_view>

// The weapon skills: one blow of its own for every family of weapons, on its own button, and five weapons
// that bring a different one. They cost stamina, and most of them leave a status or feed on one, so that a
// weapon is also half of a combination. Times in seconds, distances in metres, angles in degrees.
namespace hd {

    struct SkillDef {
        std::string_view name;
        std::string_view description; // One line for the inventory and the offers
        float cost = 28.0f;           // Stamina
        float time = 0.9f, hitStart = 0.35f, hitEnd = 0.5f;
        float damage = 1.0f; // × the weapon's heavy, for each of its blows
        float reach = 0.0f;  // Added to the heavy's
        float cone = 120.0f;
        float lunge = 0.0f;            // Forward speed during the window
        int blows = 1;                 // The window split in as many: each may hit the same creature again
        Status status = Status::Count; // Left on whoever it hits (Count = the weapon's own)
        int doses = 1;                 // Wounds add up, the rest only last
        bool heavy = true;             // Staggers, throws, and shatters the frozen
        bool critical = false;         // Bursts open wounds, like a backstab
        bool stuns = false;            // Staggers whatever its poise (bosses hold)
        bool untouchable = false;      // Nothing hits the hero during the window
        bool armoured = false;         // The hero doesn't flinch
        float gather = 0.0f;           // Drags creatures this near towards the hero while it winds up
        float throwBack = 1.0f;        // × the knockback
        int bolts = 0;                 // Thrown at the blow, spread over `fan` degrees
        float fan = 60.0f;
        float boltDamage = 0.4f; // × the heavy's, each
    };

    // The weapon's skill: its own if it has one, else its family's
    inline const SkillDef& skillDef(WeaponId weapon, MovesetId family) {
        static const std::array<SkillDef, kMovesetCount> kFamily = [] {
            std::array<SkillDef, kMovesetCount> all;
            const auto set = [&](MovesetId id) -> SkillDef& { return all[std::size_t(id)]; };
            using M = MovesetId;
            {
                SkillDef& s = set(M::StraightSword);
                s = {"Crescent", "A wide cut that sends its edge flying ahead", 26, 0.85f, 0.32f, 0.46f, 1.0f,
                     0.3f};
                s.cone = 160.0f;
                s.bolts = 3;
                s.fan = 24.0f;
            }
            {
                SkillDef& s = set(M::ShortSword);
                s = {"Slip Through",
                     "Darts through them, untouchable, cutting on the way",
                     22,
                     0.55f,
                     0.1f,
                     0.34f,
                     0.9f,
                     0.2f};
                s.cone = 300.0f;
                s.lunge = 15.0f;
                s.untouchable = true;
            }
            {
                SkillDef& s = set(M::LongSword);
                s = {"Skewer", "One long thrust to the heart: critical, so it bursts open wounds",
                     32,       1.0f,
                     0.42f,    0.56f,
                     1.25f,    1.6f};
                s.cone = 32.0f;
                s.lunge = 7.0f;
                s.critical = true;
            }
            {
                SkillDef& s = set(M::Greatsword);
                s = {"Kindled Edge",
                     "Drags the blade alight and brings it down: sets them on fire",
                     36,
                     1.2f,
                     0.55f,
                     0.72f,
                     1.2f,
                     0.4f};
                s.cone = 140.0f;
                s.lunge = 3.0f;
                s.status = Status::Burning;
                s.armoured = true;
            }
            {
                SkillDef& s = set(M::Paired);
                s = {"Thousand Cuts",
                     "Five cuts in a breath, each with the blades' own venom",
                     28,
                     0.95f,
                     0.15f,
                     0.75f,
                     0.45f,
                     0.2f};
                s.lunge = 2.5f;
                s.blows = 5;
                s.heavy = false;
            }
            {
                SkillDef& s = set(M::Rapier);
                s = {"Red Needles", "Three thrusts that each open a wound", 26, 0.8f, 0.15f, 0.6f, 0.45f,
                     0.4f};
                s.cone = 45.0f;
                s.lunge = 3.0f;
                s.blows = 3;
                s.status = Status::Bleed;
                s.heavy = false;
            }
            {
                SkillDef& s = set(M::Curved);
                s = {"Dancing Wind",
                     "Spins through the crowd, three cuts all around",
                     28,
                     0.95f,
                     0.2f,
                     0.75f,
                     0.5f,
                     0.3f};
                s.cone = 360.0f;
                s.lunge = 4.0f;
                s.blows = 3;
                s.status = Status::Bleed;
                s.heavy = false;
            }
            {
                SkillDef& s = set(M::Axe);
                s = {"Marrow Splitter",
                     "A leaping chop that opens three wounds at once",
                     30,
                     1.0f,
                     0.42f,
                     0.56f,
                     1.1f,
                     0.2f};
                s.cone = 80.0f;
                s.lunge = 8.0f;
                s.status = Status::Bleed;
                s.doses = 3;
            }
            {
                SkillDef& s = set(M::GreatAxe);
                s = {"Whirlwind", "Four turns nothing stops", 40, 1.5f, 0.3f, 1.25f, 0.5f, 0.2f};
                s.cone = 360.0f;
                s.lunge = 2.5f;
                s.blows = 4;
                s.armoured = true;
            }
            {
                SkillDef& s = set(M::Blunt);
                s = {"Toll the Bell",
                     "Stuns everything in front, whatever its poise",
                     28,
                     0.95f,
                     0.4f,
                     0.54f,
                     0.8f,
                     0.8f};
                s.cone = 180.0f;
                s.stuns = true;
            }
            {
                SkillDef& s = set(M::GreatHammer);
                s = {"Shatter the Floor",
                     "Shakes the ground all around: stuns, and breaks the frozen",
                     42,
                     1.35f,
                     0.62f,
                     0.78f,
                     0.9f,
                     2.2f};
                s.cone = 360.0f;
                s.stuns = true;
                s.armoured = true;
            }
            {
                SkillDef& s = set(M::Polearm);
                s = {"Clear the Ring",
                     "A great sweep that throws them all back",
                     32,
                     1.05f,
                     0.4f,
                     0.58f,
                     0.9f,
                     0.5f};
                s.cone = 360.0f;
                s.throwBack = 2.6f;
            }
            {
                SkillDef& s = set(M::Spear);
                s = {"Impale", "A charge behind the point that nothing turns aside",
                     30,       0.95f,
                     0.25f,    0.6f,
                     1.15f,    0.0f};
                s.cone = 60.0f;
                s.lunge = 13.0f;
                s.armoured = true;
            }
            {
                SkillDef& s = set(M::Sorcery);
                s = {
                    "Kindle", "A ring of cinders: sets everything near alight", 34, 0.95f, 0.45f, 0.55f, 0.8f,
                    0.0f};
                s.reach = 3.0f;
                s.cone = 360.0f;
                s.status = Status::Burning;
            }
            {
                SkillDef& s = set(M::Scythe);
                s = {"Harvest", "Drags them in from all around, then reaps", 34, 1.1f, 0.52f, 0.7f, 1.0f,
                     0.2f};
                s.cone = 360.0f;
                s.status = Status::Bleed;
                s.gather = 8.0f;
            }
            {
                SkillDef& s = set(M::Fists);
                s = {"Open Palm", "Point blank: stuns the one it hits and throws it into the rest",
                     26,          0.75f,
                     0.26f,       0.38f,
                     1.3f,        0.2f};
                s.cone = 80.0f;
                s.lunge = 6.0f;
                s.stuns = true;
                s.throwBack = 2.4f;
            }
            return all;
        }();
        // Five weapons with one of their own
        static const std::array<SkillDef, 5> kOwn = [] {
            std::array<SkillDef, 5> all;
            all[0] = {"Red Pounce", "Leaps on its prey and tears: critical, it bursts open wounds",
                      26,           0.7f,
                      0.2f,         0.42f,
                      0.8f,         0.3f};
            all[0].lunge = 13.0f;
            all[0].blows = 2;
            all[0].critical = true;
            all[1] = {"Comet", "Whirls the head alight around you, three times", 34, 1.2f, 0.3f, 0.95f, 0.5f,
                      0.6f};
            all[1].cone = 360.0f;
            all[1].blows = 3;
            all[1].status = Status::Burning;
            all[2] = {"Moonfall", "A reaping cut that looses five crescents", 34, 1.0f, 0.4f, 0.56f, 0.9f,
                      0.2f};
            all[2].cone = 200.0f;
            all[2].bolts = 5;
            all[2].fan = 80.0f;
            all[3] = {
                "Falling Star", "Ten bolts of Aurelia in every direction", 40, 1.0f, 0.5f, 0.6f, 0.6f, 0.0f};
            all[3].cone = 360.0f;
            all[3].bolts = 10;
            all[3].fan = 324.0f;
            all[4] = {"Winter Page",
                      "Freezes everything around for the next heavy to break",
                      34,
                      0.95f,
                      0.45f,
                      0.55f,
                      1.0f,
                      0.0f};
            all[4].reach = 5.0f;
            all[4].cone = 360.0f;
            all[4].status = Status::Frost;
            all[4].heavy = false; // It must not shatter its own ice
            return all;
        }();
        switch (weapon) {
        case WeaponId::TwinClaws: return kOwn[0];
        case WeaponId::Flail: return kOwn[1];
        case WeaponId::Glaive: return kOwn[2];
        case WeaponId::AureliaScepter: return kOwn[3];
        case WeaponId::HollowTome: return kOwn[4];
        default: return kFamily[std::size_t(family)];
        }
    }

} // namespace hd
