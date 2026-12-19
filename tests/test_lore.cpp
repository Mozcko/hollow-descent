#include "game/core/Lore.h"

#include <doctest/doctest.h>

#include <set>
#include <string_view>

using namespace hd;

TEST_CASE("Every floor has its own epitaph, short enough for one or two lines") {
    std::set<std::string_view> seen;
    for (int depth = 1; depth <= kFinalDepth; ++depth) {
        CAPTURE(depth);
        const std::string_view line = lore::epitaph(depth);
        CHECK_FALSE(line.empty());
        CHECK(line.size() <= 80);
        seen.insert(line);
    }
    CHECK(int(seen.size()) == kFinalDepth);
}

TEST_CASE("Strata, peoples and the prologue are complete") {
    for (int act = 0; act < kActs; ++act) CHECK_FALSE(lore::stratumName(act).empty());
    CHECK(lore::stratumName(actOf(kFinalDepth)) == "The Hollow Heart");
    for (int r = 0; r < kRaceCount; ++r) {
        CHECK_FALSE(lore::people(Race(r)).title.empty());
        CHECK_FALSE(lore::people(Race(r)).motive.empty());
    }
    for (int depth = 1; depth <= kFinalDepth; ++depth) {
        CHECK_FALSE(lore::peddlerGreeting(depth).empty());
        CHECK(lore::peddlerGreeting(depth).size() <= 90); // Two lines in the shop
    }
    for (const std::string_view block : lore::kPrologue) {
        CHECK_FALSE(block.empty());
        CHECK(block.size() <= 260); // Fits a screen at the prologue's text size
    }
}
