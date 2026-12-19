#include "game/meta/Progress.h"

#include <doctest/doctest.h>

#include <filesystem>

using namespace hd;

TEST_CASE("Progress round-trips through the save file") {
    Progress p;
    p.runs = 4;
    p.bestDepth = 6;
    p.totalKills = 90;
    p.victories = 1;
    p.onBossDefeated(2);
    const auto file = std::filesystem::temp_directory_path() / "hd_progress_test.sav";
    REQUIRE(p.save(file));
    Progress q;
    REQUIRE(Progress::load(file, q));
    CHECK(q.runs == 4);
    CHECK(q.bestDepth == 6);
    CHECK(q.totalKills == 90);
    CHECK(q.victories == 1);
    CHECK(q.classUnlocked(PlayerClass::Barbarian));
    CHECK(q.actsUnlocked == 2);
    std::filesystem::remove(file);
    CHECK_FALSE(Progress::load(file, q));
}

TEST_CASE("Only options unlock: classes and starting acts") {
    Progress p;
    CHECK(p.classUnlocked(PlayerClass::Knight));
    CHECK_FALSE(p.classUnlocked(PlayerClass::Barbarian));
    CHECK(p.onBossDefeated(1) == 0u); // Not an act's Warden
    CHECK(p.onBossDefeated(2) == (1u << unsigned(PlayerClass::Barbarian)));
    CHECK(p.actsUnlocked == 2);
    p.onDepthReached(5);
    CHECK(p.classUnlocked(PlayerClass::Rogue));
    p.onBossDefeated(4);
    CHECK(p.classUnlocked(PlayerClass::Mage));
    CHECK(p.actsUnlocked == 3);
    p.onBossDefeated(6); // The Hollow Heart never becomes a start
    CHECK(p.actsUnlocked == kStartingActs);
    p.onBossDefeated(7);
    CHECK(p.actsUnlocked == kStartingActs);
}

TEST_CASE("Run seeds change with every run") {
    Progress p;
    const auto a = p.nextRunSeed();
    ++p.runs;
    CHECK(p.nextRunSeed() != a);
}
