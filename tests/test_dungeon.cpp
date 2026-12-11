#include "game/Dungeon.h"

#include <doctest/doctest.h>

#include <algorithm>

using namespace hd;

TEST_CASE("Dungeon generation is deterministic") {
    const Dungeon a = Dungeon::generate(42, 1);
    const Dungeon b = Dungeon::generate(42, 1);
    CHECK(a.toString() == b.toString());
    CHECK(a.pieces().size() == b.pieces().size());
    CHECK(a.enemies().size() == b.enemies().size());
    CHECK(Dungeon::generate(43, 1).toString() != a.toString());
    CHECK(Dungeon::generate(42, 2).toString() != a.toString());
}

TEST_CASE("Every room is reachable from the start, and the exit is far") {
    for (std::uint32_t seed = 1; seed <= 25; ++seed)
        for (int depth = 1; depth <= kFinalDepth; ++depth) {
            const Dungeon d = Dungeon::generate(seed, depth);
            REQUIRE(d.rooms().size() >= 5);
            const glm::ivec2 start = d.rooms()[0].min;
            for (const Room& r : d.rooms()) CHECK(d.walkDistance(start, r.min) >= 0);
            CHECK(d.exitRoom() != d.startRoom());
            CHECK(d.floor(Dungeon::cellAt(d.bonfire())));
            CHECK(d.floor(Dungeon::cellAt(d.playerStart())));
            CHECK(d.floor(Dungeon::cellAt(d.exit())));
        }
}

TEST_CASE("Boss floors have one boss in the exit room") {
    for (std::uint32_t seed = 1; seed <= 10; ++seed) {
        for (int depth : {3, 6, 9}) {
            const Dungeon d = Dungeon::generate(seed, depth);
            const auto bosses = std::count_if(d.enemies().begin(), d.enemies().end(),
                                              [](const EnemySpawn& e) { return e.kind == EnemyKind::Boss; });
            CHECK(bosses == 1);
            CHECK(d.rooms()[std::size_t(d.exitRoom())].size() == glm::ivec2(4, 4));
        }
        const Dungeon normal = Dungeon::generate(seed, 2);
        CHECK(std::none_of(normal.enemies().begin(), normal.enemies().end(),
                           [](const EnemySpawn& e) { return e.kind == EnemyKind::Boss; }));
    }
}

TEST_CASE("The navmesh joins the start and the exit, and spawns stand on it") {
    for (std::uint32_t seed = 1; seed <= 10; ++seed) {
        const Dungeon d = Dungeon::generate(seed, 1 + int(seed % 4));
        const mge::NavPath path = d.navmesh().findPath(d.playerStart(), d.exit());
        CHECK_MESSAGE(!path.points.empty(), d.toString());
        for (const EnemySpawn& e : d.enemies()) CHECK(d.navmesh().findNearest(e.position, 0.6f).valid());
    }
}

TEST_CASE("The collision floor holds the player at y = 0") {
    const Dungeon d = Dungeon::generate(7, 1);
    const auto hit = d.collider().raycast(mge::Ray(d.playerStart() + glm::vec3(0, 2, 0), {0, -1, 0}), 5.0f);
    REQUIRE(hit);
    CHECK(hit->distance == doctest::Approx(2.0f).epsilon(0.01));
}
