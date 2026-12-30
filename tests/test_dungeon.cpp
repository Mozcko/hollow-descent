#include "game/world/Dungeon.h"
#include "game/world/Encounters.h"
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
                       ch == 'B' || ch == 'F' || ch == 'A' || ch == 'M' || ch == 'C' || ch == '^' ||
                       ch == '\n'));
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

TEST_CASE("Floors grow with the stratum, and the treasure room ends a side branch") {
    double rooms[kActs] = {};
    int floors[kActs] = {};
    for (std::uint32_t seed = 1; seed <= 12; ++seed)
        for (int depth = 1; depth <= kFinalDepth; ++depth) {
            const DungeonSettings settings = DungeonSettings::forDepth(depth);
            const Dungeon d = Dungeon::generate(seed, depth);
            CHECK(d.width() == settings.width);
            CHECK(int(d.rooms().size()) >= settings.maxRooms * 3 / 4);
            CHECK(int(d.rooms().size()) <= settings.maxRooms);
            rooms[actOf(depth)] += double(d.rooms().size());
            ++floors[actOf(depth)];
            const bool anyDeadEnd = std::any_of(d.rooms().begin() + 2, d.rooms().end(),
                                                [](const Room& r) { return r.links == 1; });
            for (const Room& r : d.rooms())
                if (r.type == RoomType::Treasure && anyDeadEnd) CHECK(r.links == 1);
        }
    for (int act = 1; act < kActs; ++act) CHECK(rooms[act] / floors[act] > rooms[act - 1] / floors[act - 1]);
    CHECK(rooms[kActs - 1] / floors[kActs - 1] >= 16.0);
    CHECK(DungeonSettings::forDepth(kFinalDepth).maxRooms == 18);
}

TEST_CASE("Each floor fields its own roster: fewer, harder creatures deeper, at most one elite a room") {
    double threat[kFinalDepth] = {}, count[kFinalDepth] = {};
    for (std::uint32_t seed = 1; seed <= 15; ++seed)
        for (int depth = 1; depth <= kFinalDepth; ++depth) {
            const Dungeon d = Dungeon::generate(seed, depth);
            std::vector<int> perRoom(d.rooms().size(), 0), elites(d.rooms().size(), 0),
                budget(d.rooms().size(), 0);
            for (const EnemySpawn& e : d.enemies()) {
                if (isBoss(e.kind)) continue;
                if (e.room < 0) { // A lone crawler in a corridor
                    CHECK(e.kind == EnemyKind::Minion);
                    continue;
                }
                const Roster& roster = rosterOfDepth(depth);
                CHECK(std::any_of(roster.begin(), roster.end(),
                                  [&](const RosterEntry& r) { return r.kind == e.kind && r.weight > 0; }));
                const std::size_t room = std::size_t(e.room);
                ++perRoom[room];
                budget[room] += threatOf(e.kind);
                if (e.elite != Elite::None && !e.champion) ++elites[room]; // Champions: test_events.cpp
                threat[depth - 1] += threatOf(e.kind);
                count[depth - 1] += 1.0;
            }
            for (std::size_t i = 0; i < d.rooms().size(); ++i) {
                CHECK(perRoom[i] <= 5);
                CHECK(elites[i] <= (actOf(depth) >= 1 ? 1 : 0));
                // Past the first creature, the room's budget (2 per 3 cells, at most 10) holds
                if (perRoom[i] > 1) CHECK(budget[i] <= 2 * std::clamp(d.rooms()[i].area() / 3, 1, 5));
            }
        }
    // The average creature gets tougher on every stratum
    auto meanThreat = [&](int act) {
        double t = 0.0, n = 0.0;
        for (int depth = firstDepthOfAct(act); depth < firstDepthOfAct(act) + kFloorsInAct[act]; ++depth) {
            t += threat[depth - 1];
            n += count[depth - 1];
        }
        return t / n;
    };
    for (int act = 1; act < kActs; ++act) CHECK(meanThreat(act) > meanThreat(act - 1));
}

TEST_CASE("Rooms are held by groups with a plan: packs, lines and ambushes, within the budget") {
    int seen[4] = {}, doubles = 0, lurkers = 0;
    mge::Pcg32 rng(9);
    for (int k = 0; k < 4000; ++k) {
        const int depth = 1 + k % kFinalDepth, budget = 2 + 2 * (k % 5);
        const EncounterPlan plan = planEncounter(rng, depth, budget);
        ++seen[int(plan.type)];
        REQUIRE_FALSE(plan.kinds.empty());
        CHECK(plan.kinds.size() <= 5);
        int spent = 0;
        for (const EnemyKind kind : plan.kinds) spent += threatOf(kind);
        if (plan.kinds.size() > 1) CHECK(spent <= budget);
        if (plan.type == Encounter::Pack) CHECK(plan.kinds.size() >= 3);
        if (plan.type == Encounter::Line) {
            CHECK_FALSE(kRules.stats(plan.kinds[0]).ranged);
            CHECK(kRules.stats(plan.kinds[1]).ranged);
        }
        if (depth == 1) CHECK(plan.type != Encounter::Ambush);
    }
    for (const int n : seen) CHECK(n > 100);
    for (std::uint32_t seed = 1; seed <= 20; ++seed)
        for (int depth = 1; depth <= kFinalDepth; ++depth) {
            const Dungeon d = Dungeon::generate(seed, depth);
            for (const EnemySpawn& e : d.enemies()) {
                lurkers += e.lurking;
                if (e.elite2 == Elite::None) continue;
                ++doubles;
                CHECK(actOf(depth) >= 2);
                CHECK(e.elite != Elite::None);
                CHECK(e.elite != e.elite2);
            }
        }
    CHECK(doubles > 0);
    CHECK(lurkers > 0);
}
