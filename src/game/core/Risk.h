#pragma once

#include "game/core/Types.h"

#include <array>
#include <string_view>

// Danger the player asks for: the curses of a cursed chest, the pacts of a shrine, and the descent levels
// that open by winning. Curses and pacts pay within the run; the levels only change the rules, never power.
namespace hd {

    // A cursed chest gives two relics to choose, and one of these until the next floor
    enum class Curse : std::uint8_t {
        None,
        Brittle, // Blows hurt more
        Leaden,  // Stamina comes back slowly
        Parched, // Flasks heal half
        Hunted,  // Creatures see from anywhere in sight, whichever way they face
        Count
    };
    struct RiskInfo {
        std::string_view name;
        std::string_view description;
    };
    inline RiskInfo curseInfo(Curse c) {
        switch (c) {
        case Curse::Brittle: return {"Brittle", "Blows hurt a quarter more until the next floor"};
        case Curse::Leaden: return {"Leaden", "Stamina returns a third slower until the next floor"};
        case Curse::Parched: return {"Parched", "Flasks heal half until the next floor"};
        case Curse::Hunted: return {"Hunted", "Creatures notice you from afar until the next floor"};
        default: return {"", ""};
        }
    }

    // What a shrine asks for, and what it gives, for the rest of the run
    enum class Pact : std::uint8_t {
        Blood,  // Health for damage
        Ash,    // A flask for stronger ones
        Thirst, // Stamina for cheaper skills
        Toll,   // Every soul for rare relics, at once
        Count
    };
    inline constexpr int kPactCount = int(Pact::Count);
    inline RiskInfo pactInfo(Pact p) {
        switch (p) {
        case Pact::Blood: return {"Pact of Blood", "Costs a fifth of your health. A quarter more damage"};
        case Pact::Ash: return {"Pact of Ash", "Costs a flask. The others heal half as much again"};
        case Pact::Thirst:
            return {"Pact of Thirst", "Costs a fifth of your stamina. Weapon skills cost half"};
        case Pact::Toll:
            return {"Pact of the Toll", "Costs all your souls. A rare relic, two from 500 souls"};
        default: return {"", ""};
        }
    }

    struct RiskRules {
        float brittleTaken = 1.25f, leadenRegen = 0.65f, parchedHeal = 0.5f, huntedSight = 1.8f;
        float bloodHealth = 0.8f, bloodDamage = 1.25f;
        float ashHeal = 1.5f;
        float thirstStamina = 0.8f, thirstSkill = 0.5f;
        int tollSouls = 500;     // From here the Toll pays twice
        int challengeWaves = 3;  // Of a challenge room
        int challengeBudget = 5; // Threat of the first wave; kWaveBudget more in each
        int waveBudget = 2;
        float wavePause = 1.2f; // Seconds between waves
    };

    // Each level adds its rule to those before it. Winning on one opens the next
    inline constexpr int kDescentLevels = 8;
    inline RiskInfo descentInfo(int level) {
        static constexpr std::array<RiskInfo, kDescentLevels + 1> kLevels{{
            {"The Descent", "The abyss as it is"},
            {"Marked Brood", "Elites on every floor, twice as often"},
            {"Dry Season", "One flask less"},
            {"Long Memory", "Creatures know what they would learn a floor deeper"},
            {"Restless Wardens", "Bosses rage from three quarters of their health"},
            {"Dear Souls", "Shops and forges ask a third more"},
            {"Cold Embers", "The bonfire heals only half"},
            {"Crowded Halls", "More creatures in every room"},
            {"Twice Marked", "Every elite carries two marks, and every floor begins with a curse"},
        }};
        return kLevels[std::size_t(level < 0 ? 0 : level > kDescentLevels ? kDescentLevels : level)];
    }
    // The rules by name, for the code that asks
    enum class Descent : std::uint8_t {
        MarkedBrood = 1,
        DrySeason,
        LongMemory,
        RestlessWardens,
        DearSouls,
        ColdEmbers,
        CrowdedHalls,
        TwiceMarked
    };

} // namespace hd
