#pragma once

#include "game/core/Types.h"

#include <algorithm>
#include <array>
#include <string_view>

// The story's text (docs/LORE.md): the prologue, the peoples' titles and motives, the strata and the one-line
// epitaph that greets every floor. Data only; the view decides how to show it.
namespace hd::lore {

    // The prologue, one block at a time before the first run (skippable)
    inline constexpr std::array<std::string_view, 6> kPrologue{{
        "Before the world split into three grudges, there was a single banner.",
        "Beneath the valley of Oskara we found the gold that could heal the war. Humans, elves and orcs laid "
        "their weapons on the stone and dug together into the dark. We raised barracks, forges and walls. We "
        "believed the abyss was a mine.",
        "It was not.",
        "When we broke the last seal, the dark looked back. It did not take our flesh; it took our names. "
        "Those "
        "it emptied wandered into the deep and were never seen again, and what climbed the shafts in their "
        "place "
        "had never been anything but hungry.",
        "We sealed the pit and blamed one another. For a hundred years we swore never to return. But the "
        "surface "
        "is failing, old wounds fester, and the stone has given way again.",
        "Today you go down for gold, for redemption or for the truth. The abyss does not tell kings from "
        "sages "
        "or warriors. It only asks how much of yourself you are willing to leave behind.",
    }};

    struct People {
        std::string_view title;  // "Children of the Debt"
        std::string_view motive; // Why they descend (the class menu shows it under the race)
    };
    inline const People& people(Race r) {
        static const std::array<People, kRaceCount> kPeoples{{
            {"Children of the Debt",
             "Pragmatic and ambitious. They descend to pay impossible debts and reclaim the old garrison's "
             "legacy."},
            {"Keepers of the Echo",
             "Wardens of arcane memory. They descend to stop the leak of Aurelia and free their kin from the "
             "endless vigil."},
            {"Forgers of the Exile", "Exiled engineers and untamed warriors. They return to reclaim their "
                                     "lost forges and clear their "
                                     "people's name."},
        }};
        return kPeoples[std::size_t(r)];
    }

    inline std::string_view stratumName(int act) {
        static constexpr std::array<std::string_view, kActs> kNames{
            {"The Barracks of the Pact", "The Containment Galleries", "The Aurelia Forges",
             "The Hollow Heart"}};
        return kNames[std::size_t(std::clamp(act, 0, kActs - 1))];
    }

    // One line for every floor, shown as it begins
    inline std::string_view epitaph(int depth) {
        static constexpr std::array<std::string_view, kFinalDepth> kEpitaphs{{
            "The rations are still here. No one came back to eat.",
            "Here we stopped counting those who went down and never returned.",
            "The bars were not lowered to keep something out, but to keep it in.",
            "The banner still hangs over the gate. No one remembers its colour.",
            "The gold shone brighter every day. Our names, less.",
            "Someone broke the lock from this side.",
            "Leave your name at the door.",
        }};
        return kEpitaphs[std::size_t(std::clamp(depth, 1, kFinalDepth) - 1)];
    }

    // The Peddler: a quartermaster of the Pact. The Heart drank his name a hundred years ago but left him his
    // trade, so he never wandered off; he sells what the fallen left behind. One greeting per floor.
    inline constexpr std::array<std::string_view, 7> kPeddlerGreetings{{
        "Supplies, rations, oil. I kept the ledgers for the Pact. I keep them still.",
        "You again? No. You all look alike to me. Souls on the table, then.",
        "They gave everything to the dark for nothing. You can at least get a fair price.",
        "My name? It was on page one of the ledger. The page is blank now. Buy something.",
        "The forges ate the smiths. I only sell what they left on the anvils.",
        "Down here gold is worthless. Souls keep a man... keep me.",
        "Beyond this door the Heart listens. Spend everything. You won't need it.",
    }};
    inline constexpr std::string_view kPeddlerThanks = "Entered in the ledger. Mind the dark.";
    inline constexpr std::string_view kPeddlerTooPoor = "The ledger says no. Come back with more souls.";
    inline std::string_view peddlerGreeting(int depth) {
        return kPeddlerGreetings[std::size_t(std::clamp(depth, 1, kFinalDepth) - 1) %
                                 kPeddlerGreetings.size()];
    }

} // namespace hd::lore
