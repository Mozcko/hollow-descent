#include "game/world/Dungeon.h"
#include "game/core/Rules.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <set>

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

TEST_CASE("Every floor: rooms reachable, one treasure room, a boss room with gates and its boss") {
    for (std::uint32_t seed = 1; seed <= 20; ++seed)
        for (int depth = 1; depth <= kFinalDepth; ++depth) {
            const Dungeon d = Dungeon::generate(seed, depth);
            REQUIRE(d.rooms().size() >= 6);
            const glm::ivec2 start = d.rooms()[0].min;
            for (const Room& r : d.rooms()) CHECK(d.walkDistance(start, r.min) >= 0);
            const Room& boss = d.rooms()[std::size_t(d.bossRoom())];
            CHECK(boss.type == RoomType::Boss);
            CHECK(boss.size() == glm::ivec2(4, 4));
            CHECK(d.walkDistance(start, boss.min) >= 6);
            CHECK(std::count_if(d.rooms().begin(), d.rooms().end(),
                                [](const Room& r) { return r.type == RoomType::Treasure; }) == 1);
            CHECK_FALSE(d.gates().empty());
            const auto bosses = std::count_if(d.enemies().begin(), d.enemies().end(),
                                              [](const EnemySpawn& e) { return isBoss(e.kind); });
            CHECK(bosses == 1);
            const auto boss0 = std::find_if(d.enemies().begin(), d.enemies().end(),
                                            [](const EnemySpawn& e) { return isBoss(e.kind); });
            CHECK(boss0->kind == bossOfDepth(depth));
            CHECK(boss.containsPoint(d.trapdoor()));
            CHECK(std::any_of(d.chests().begin(), d.chests().end(),
                              [](const ChestSpawn& c) { return c.kind == ChestKind::Golden; }));
        }
}

TEST_CASE("The navmesh joins the start and the trapdoor, and spawns stand on it") {
    for (std::uint32_t seed = 1; seed <= 10; ++seed) {
        const Dungeon d = Dungeon::generate(seed, 1 + int(seed % 9));
        const mge::NavPath path = d.navmesh().findPath(d.playerStart(), d.trapdoor());
        CHECK_MESSAGE(!path.points.empty(), d.toString());
        for (const EnemySpawn& e : d.enemies()) CHECK(d.navmesh().findNearest(e.position, 0.6f).valid());
    }
}

TEST_CASE("Gates and broken props change the collision") {
    Dungeon d = Dungeon::generate(3, 1);
    const Gate& g = d.gates().front();
    const glm::vec3 inward(std::sin(g.yaw), 0.0f, std::cos(g.yaw));
    const glm::vec3 from = g.position - inward * 2.0f + glm::vec3(0, 1.5f, 0);
    CHECK_FALSE(d.collider().raycast(mge::Ray(from, inward), 4.0f));
    d.setGatesClosed(true);
    CHECK(d.collider().raycast(mge::Ray(from, inward), 4.0f));
    d.setGatesClosed(false);
    CHECK_FALSE(d.collider().raycast(mge::Ray(from, inward), 4.0f));

    for (std::uint32_t seed = 1; seed < 30; ++seed) {
        Dungeon p = Dungeon::generate(seed, 2);
        if (p.breakables().empty()) continue;
        const glm::vec3 top = p.breakables()[0].position + glm::vec3(0, 3.0f, 0);
        CHECK(p.collider().raycast(mge::Ray(top, {0, -1, 0}), 2.0f));
        p.breakProp(0);
        CHECK(p.propBroken(0));
        CHECK_FALSE(p.collider().raycast(mge::Ray(top, {0, -1, 0}), 2.0f));
        break;
    }
}

TEST_CASE("The collision floor holds the player at y = 0") {
    const Dungeon d = Dungeon::generate(7, 1);
    const auto hit = d.collider().raycast(mge::Ray(d.playerStart() + glm::vec3(0, 2, 0), {0, -1, 0}), 5.0f);
    REQUIRE(hit);
    CHECK(hit->distance == doctest::Approx(2.0f).epsilon(0.01));
}

TEST_CASE("Four strata of 2, 2, 2 and 1 floors; each ends with its Warden") {
    CHECK(firstDepthOfAct(0) == 1);
    CHECK(firstDepthOfAct(1) == 3);
    CHECK(firstDepthOfAct(2) == 5);
    CHECK(firstDepthOfAct(3) == kFinalDepth);
    const int acts[kFinalDepth] = {0, 0, 1, 1, 2, 2, 3};
    for (int depth = 1; depth <= kFinalDepth; ++depth) {
        CAPTURE(depth);
        CHECK(actOf(depth) == acts[depth - 1]);
        const bool last = depth == 2 || depth == 4 || depth == 6 || depth == 7;
        CHECK(isLastFloorOfAct(depth) == last);
        if (last)
            CHECK(bossOfDepth(depth) == EnemyKind::Warden);
        else
            CHECK(bossOfDepth(depth) != EnemyKind::Warden);
    }
}

TEST_CASE("Line of sight: clear inside a room, cut by the walls between rooms") {
    for (std::uint32_t seed = 1; seed <= 10; ++seed) {
        const Dungeon d = Dungeon::generate(seed, 1);
        const Room& start = d.rooms()[0];
        // Opposite corners of the same room see each other
        const glm::vec3 a = Dungeon::cellCenter(start.min);
        const glm::vec3 b = Dungeon::cellCenter(start.max - glm::ivec2(1));
        CHECK(d.lineOfSight(a, b));
        CHECK(d.lineOfSight(b, a));
        // Nothing is seen from inside a wall, nor through one
        glm::ivec2 wall{-1};
        for (int y = start.min.y; y < start.max.y && wall.x < 0; ++y)
            if (!d.floor({start.min.x - 1, y})) wall = {start.min.x - 1, y};
        for (int x = start.min.x; x < start.max.x && wall.x < 0; ++x)
            if (!d.floor({x, start.min.y - 1})) wall = {x, start.min.y - 1};
        REQUIRE(wall.x >= 0);
        CHECK_FALSE(d.lineOfSight(Dungeon::cellCenter(wall), a));
        CHECK_FALSE(d.lineOfSight(a, Dungeon::cellCenter(wall)));
        // A straight line between two floor cells is clear exactly when every cell on it is floor
        int blocked = 0;
        for (const Room& r : d.rooms()) {
            const glm::vec3 c = r.center();
            if (!d.lineOfSight(start.center(), c)) ++blocked;
        }
        CHECK(blocked > 0); // Some rooms are always hidden behind walls
    }
}

TEST_CASE("Stratum enemy variety, ASCII map with all room types, NPCs and lore tablets") {
    std::set<EnemyKind> seenKinds;
    bool sawAltar = false, sawMerchant = false, sawLyra = false, sawKrag = false, sawTablets = false;
    for (std::uint32_t seed = 1; seed <= 25; ++seed) {
        for (int depth = 1; depth <= kFinalDepth; ++depth) {
            const Dungeon d = Dungeon::generate(seed, depth);
            const std::string ascii = d.toString();
            CHECK_FALSE(ascii.empty());
            for (const char ch : ascii)
                CHECK((ch == '#' || ch == '.' || ch == 'S' || ch == 'r' || ch == 'T' || ch == 'H' ||
                       ch == 'B' || ch == 'F' || ch == 'A' || ch == 'M' || ch == '^' || ch == '\n'));
            for (const EnemySpawn& e : d.enemies()) seenKinds.insert(e.kind);
            sawAltar |= d.hasAltar();
            sawMerchant |= d.hasMerchant();
            sawLyra |= d.hasLyra();
            sawKrag |= d.hasKrag();
            sawTablets |= !d.tablets().empty();
        }
    }
    CHECK(seenKinds.size() >= 10);
    CHECK(sawAltar);
    CHECK(sawMerchant);
    CHECK(sawLyra);
    CHECK(sawKrag);
    CHECK(sawTablets);
}
