#include "game/Progress.h"

#include <doctest/doctest.h>

#include <filesystem>

using namespace hd;

TEST_CASE("Progress round-trips through the save file") {
    Progress p;
    p.runs = 4;
    p.bestDepth = 6;
    p.totalKills = 90;
    p.victories = 1;
    p.echo = {5, 777};
    const auto file = std::filesystem::temp_directory_path() / "hd_progress_test.sav";
    REQUIRE(p.save(file));
    Progress q;
    REQUIRE(Progress::load(file, q));
    CHECK(q.runs == 4);
    CHECK(q.bestDepth == 6);
    CHECK(q.totalKills == 90);
    CHECK(q.victories == 1);
    CHECK(q.echo.depth == 5);
    CHECK(q.echo.souls == 777);
    std::filesystem::remove(file);
    CHECK_FALSE(Progress::load(file, q));
}

TEST_CASE("Run seeds change with every run") {
    Progress p;
    const auto a = p.nextRunSeed();
    ++p.runs;
    CHECK(p.nextRunSeed() != a);
}
