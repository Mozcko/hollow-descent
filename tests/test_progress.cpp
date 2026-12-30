#include "game/core/Risk.h"
#include "game/meta/Progress.h"

#include <doctest/doctest.h>
#include <mge/core/serial/SaveFile.h>

#include <filesystem>

using namespace hd;

TEST_CASE("Progress round-trips through the save file") {
    Progress p;
    p.runs = 4;
    p.bestDepth = 6;
    p.totalKills = 90;
    p.victories = 1;
    p.onBossDefeated(2);
    p.seenPrologue = true;
    CHECK(p.unlockCodex(0));
    CHECK_FALSE(p.unlockCodex(0));
    CHECK(p.unlockCodex(5));
    CHECK(p.codexCount() == 2);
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
    CHECK(q.seenPrologue);
    CHECK(q.hasCodex(0));
    CHECK(q.hasCodex(5));
    CHECK_FALSE(q.hasCodex(1));
    CHECK(q.codexCount() == 2);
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

TEST_CASE("Progress v2 migrates to v3 with seenPrologue derived from runs") {
    const auto file = std::filesystem::temp_directory_path() / "hd_progress_v2_test.sav";
    {
        mge::json::Value::Object o;
        o["runs"] = 2;
        o["victories"] = 0;
        o["bestDepth"] = 3;
        o["totalKills"] = 14;
        o["classes"] = 3;
        o["actsUnlocked"] = 2;
        REQUIRE(mge::writeSaveFile(file, o, 2));
        Progress q;
        REQUIRE(Progress::load(file, q));
        CHECK(q.runs == 2);
        CHECK(q.seenPrologue);
        CHECK(q.codexMask == 0u);
    }
    {
        mge::json::Value::Object o;
        o["runs"] = 0;
        o["victories"] = 0;
        o["bestDepth"] = 0;
        o["totalKills"] = 0;
        o["classes"] = 1;
        o["actsUnlocked"] = 1;
        REQUIRE(mge::writeSaveFile(file, o, 2));
        Progress q;
        REQUIRE(Progress::load(file, q));
        CHECK_FALSE(q.seenPrologue);
        CHECK(q.codexMask == 0u);
    }
    std::filesystem::remove(file);
}

TEST_CASE("Progress v3 saves are still read: no fusion found yet") {
    const auto file = std::filesystem::temp_directory_path() / "hd_progress_v3_test.sav";
    mge::json::Value::Object o;
    o["runs"] = 9;
    o["victories"] = 1;
    o["bestDepth"] = 7;
    o["totalKills"] = 300;
    o["classes"] = 15;
    o["actsUnlocked"] = 3;
    o["seenPrologue"] = true;
    o["codexMask"] = 5;
    REQUIRE(mge::writeSaveFile(file, o, 3));
    Progress q;
    REQUIRE(Progress::load(file, q));
    CHECK(q.runs == 9);
    CHECK(q.codexMask == 5u);
    CHECK(q.fusionMask == 0u);
    q.fusionMask = 0x81u;
    REQUIRE(q.save(file));
    Progress r;
    REQUIRE(Progress::load(file, r));
    CHECK(r.knowsFusion(0));
    CHECK(r.knowsFusion(7));
    CHECK_FALSE(r.knowsFusion(3));
    std::filesystem::remove(file);
}

TEST_CASE("Winning opens the next descent level; older winners start with the first") {
    Progress p;
    CHECK(p.descentUnlocked == 0);
    CHECK(p.onVictory(0));
    CHECK(p.victories == 1);
    CHECK(p.descentUnlocked == 1);
    CHECK_FALSE(p.onVictory(0)); // Again on the same level: nothing new
    CHECK(p.onVictory(1));
    CHECK(p.bestDescent == 1);
    for (int level = 2; level <= kDescentLevels; ++level) p.onVictory(level);
    CHECK(p.descentUnlocked == kDescentLevels);
    CHECK(p.bestDescent == kDescentLevels);
    const auto file = std::filesystem::temp_directory_path() / "hd_progress_v4_test.sav";
    for (const int victories : {0, 2}) {
        mge::json::Value::Object o;
        o["runs"] = 5;
        o["victories"] = victories;
        o["fusionMask"] = 3;
        REQUIRE(mge::writeSaveFile(file, o, 4));
        Progress q;
        REQUIRE(Progress::load(file, q));
        CHECK(q.fusionMask == 3u);
        CHECK(q.descentUnlocked == (victories > 0 ? 1 : 0));
        CHECK(q.bestDescent == (victories > 0 ? 0 : -1));
        REQUIRE(q.save(file));
        Progress again;
        REQUIRE(Progress::load(file, again));
        CHECK(again.descentUnlocked == q.descentUnlocked);
    }
    std::filesystem::remove(file);
}
