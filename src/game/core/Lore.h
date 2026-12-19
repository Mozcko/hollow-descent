#pragma once

#include "game/core/Types.h"

#include <algorithm>
#include <array>
#include <string_view>
#include <vector>

// The story's text (docs/LORE.md): the prologue, the peoples' titles and motives, the strata, epitaphs,
// codex entries, NPC multi-page dialogues, and Custodian boss lines. Data only; the view decides how to show
// it.
namespace hd::lore {

    enum class NpcKind : std::uint8_t {
        Lyra,
        Krag,
        Peddler,
        Custodian
    };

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

    struct CodexEntry {
        std::string_view title;
        std::string_view category;
        std::string_view text;
    };

    inline constexpr std::array<CodexEntry, 10> kCodex{{
        {"The Pact of Oskara", "History",
         "A century ago humans, elves and orcs laid down their blades beneath Oskara's valley. Under one "
         "banner they dug for Aurelia, raising barracks, galleries and deep forges before the seal broke."},
        {"Aurelia", "Relic",
         "A pale golden ore that drinks memory and hums when swung. Smiths forged it into blades and wards "
         "bright enough to hold back the dark, until the dark learned to wear the same glow."},
        {"The Containment Galleries", "Stratum",
         "When the first miners returned without names, the Pact built iron cages and glass cells beneath "
         "the barracks. The bars were set from the outside—yet every lock is now shattered from within."},
        {"The Aurelia Forges", "Stratum",
         "Orcish engineers built roaring crucibles directly over the deep veins. Their hammers echoed day "
         "and night until the molten ore cooled into golems that remembered only how to strike."},
        {"The Hollow Heart", "Stratum",
         "At the pit's bottom something listens. It takes no flesh—only names, debts and oaths—and spits "
         "back twisted shapes forged from whatever the Pact left behind."},
        {"The Blank Ledger", "NPC",
         "The quartermaster stayed after the evacuation, tallying rations for soldiers who never came back. "
         "His own name vanished from page one, leaving only his prices and his memory of trade."},
        {"Archivist Lyra's Vigil", "NPC",
         "Sent by the Keepers to seal the leak of Aurelia, Lyra remained in the barracks copying names into "
         "bone tablets before the abyss can erase them."},
        {"Forgemaster Krag's Hammer", "NPC",
         "Krag returned to prove the Exiles never broke the seal. He mends robes, mail and steel alike, "
         "saying any bearer who survives below deserves whatever gear keeps them breathing."},
        {"The Brood", "Bestiary",
         "Crawlers, skitterers, spitters, husks and golems are not fallen soldiers. They are hunger shaped "
         "by the stone, the forge slag and the Aurelia crystals leaked from the Heart."},
        {"The Nameless Wardens", "Bestiary",
         "Each stratum ends behind iron gates where a Warden keeps watch. Empty armor filled with dark "
         "memory, standing forever at a post whose orders were forgotten a hundred years ago."},
    }};
    inline constexpr int kCodexCount = int(kCodex.size());

    struct DialoguePage {
        std::string_view speaker;
        std::string_view text;
    };
    struct Dialogue {
        std::vector<DialoguePage> pages;
        int codexUnlock = -1;
    };

    inline Dialogue lyraDialogue(int depth, Race race) {
        Dialogue d;
        const int act = actOf(depth);
        d.codexUnlock = act == 0 ? 0 : act == 1 ? 2 : act == 2 ? 6 : 4;
        const std::string_view raceLine =
            race == Race::Elf
                ? "A Keeper walks below again. Remember our oath: copy the names before they blur."
            : race == Race::Orc
                ? "Your kin swung the hammers that raised these walls. I am glad you returned to see them."
                : "Still counting coin in the dark, Child of the Debt? Read the stones before you spend it.";
        d.pages.push_back({"Archivist Lyra", raceLine});
        if (act == 0) {
            d.pages.push_back({"Archivist Lyra",
                               "The barracks were built for all three peoples. We ate together, bled "
                               "together, and swore the pit was only a mine."});
            d.pages.push_back({"Archivist Lyra",
                               "Take care with the bonfires. Gear you swap beside the ash stays yours, "
                               "whether it began as a mage's robe or vanguard steel."});
        } else if (act == 1) {
            d.pages.push_back({"Archivist Lyra",
                               "These galleries held the first things to crawl up without names. Look at the "
                               "cages—the iron is bent outward."});
            d.pages.push_back({"Archivist Lyra",
                               "The Abyssal Weaver nests in this stratum. Listen when the air hums purple; "
                               "its volleys hunt by motion."});
        } else if (act == 2) {
            d.pages.push_back({"Archivist Lyra",
                               "Every tablet here is warm to the touch. The Aurelia veins run right under "
                               "our boots—brighter every day, and hungrier."});
            d.pages.push_back({"Archivist Lyra",
                               "I wrote down every smith who walked into the Forges. When I finished the "
                               "list, half the ink had faded."});
        } else {
            d.pages.push_back({"Archivist Lyra",
                               "This is the last threshold. Whatever name you brought down, hold it close "
                               "until the final Warden falls."});
        }
        return d;
    }

    inline Dialogue kragDialogue(int depth, Race race) {
        Dialogue d;
        const int act = actOf(depth);
        d.codexUnlock = act == 0 ? 3 : act == 1 ? 7 : act == 2 ? 1 : 8;
        const std::string_view raceLine =
            race == Race::Orc
                ? "Brother of the Exile! Good iron on your back. Let the dark break itself on our craft."
            : race == Race::Elf
                ? "Hmph. Silk and sigils from a Keeper. Good—if it stops a claw, I respect the weave."
                : "Human grit and debt. Well, coin spends poorly down here, so mind your edge instead.";
        d.pages.push_back({"Forgemaster Krag", raceLine});
        if (act == 0) {
            d.pages.push_back({"Forgemaster Krag",
                               "Never mind what class you trained in. Wear a tunic with steel greaves, or "
                               "pair a robe with iron gauntlets—anything fits if you strap it tight."});
            d.pages.push_back({"Forgemaster Krag",
                               "Heavy hammers crack carapace poise fast. When you find an anvil, feed your "
                               "souls into the blade you trust."});
        } else if (act == 1) {
            d.pages.push_back({"Forgemaster Krag",
                               "They blamed the orcs when the galleries broke. Truth? The seal shattered "
                               "from the bottom up."});
            d.pages.push_back({"Forgemaster Krag",
                               "Watch the acid spitters. One bad puddle melts your boots before you see "
                               "the lob."});
        } else if (act == 2) {
            d.pages.push_back({"Forgemaster Krag",
                               "My grandfather poured these crucibles. Now his golems walk them on their "
                               "own, hammering empty air."});
            d.pages.push_back({"Forgemaster Krag",
                               "If you meet the Forge Colossus, roll under its slam and break its core "
                               "before it heats again."});
        } else {
            d.pages.push_back({"Forgemaster Krag",
                               "The brood down here wears gold and shadow both. Temper everything you carry "
                               "before you cross the final gate."});
        }
        return d;
    }

    inline Dialogue peddlerDialogue(int depth, Race race) {
        Dialogue d;
        d.codexUnlock = 5;
        d.pages.push_back({"The Peddler", peddlerGreeting(depth)});
        d.pages.push_back(
            {"The Peddler", race == Race::Elf
                                ? "Your kind wrote the first inventories. Mine outlasted the scribes."
                            : race == Race::Orc
                                ? "Your smiths left crates of fine steel behind. Still balanced to the ounce."
                                : "Souls are the only ink left that will not fade from these pages."});
        d.pages.push_back({"The Peddler",
                           "Robes, harnesses, plate, tonics—if a runner dropped it in the dark, I put it "
                           "in the ledger. Take what keeps you breathing."});
        return d;
    }

    inline std::string_view custodianLine(EnemyKind boss, int /*depth*/) {
        switch (boss) {
        case EnemyKind::Brute: return "Stone shell, old bone—none pass the Barracks unbroken.";
        case EnemyKind::Hexer: return "Three masks remember what the abyss swallowed.";
        case EnemyKind::Stalker: return "Aurelia sings along the blade. Run if you still remember how.";
        case EnemyKind::AbyssalWeaver: return "Every thread of the galleries ends inside my web.";
        case EnemyKind::ForgeColossus: return "The crucible never cooled. Step into the molten roar.";
        case EnemyKind::Warden: return "Leave your name at the gate. The post remains mine.";
        default: return "The abyss does not forget its own.";
        }
    }

} // namespace hd::lore
