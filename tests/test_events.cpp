#include "game/run/Game.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <vector>

using namespace hd;

namespace {
    Input interact() {
        Input in;
        in.interact = true;
        return in;
    }
    int alive(const Game& g) {
        return int(
            std::count_if(g.enemies().begin(), g.enemies().end(), [](const Enemy& e) { return e.alive(); }));
    }
    // What the last use said, or -1
    int outcome(Game& g) {
        int said = -1;
        for (const Event& e : g.events())
            if (e.kind == EventKind::RoomEventUsed) said = e.subject;
        return said;
    }
    // Every event of that kind on the floors of some runs, the hero before it and nobody else around
    int each(RoomEvent kind, const std::function<void(Game&, int)>& visit) {
        int found = 0;
        for (std::uint32_t seed = 1; seed <= 60; ++seed)
            for (int depth = 1; depth <= 3; ++depth) {
                Game g(seed);
                g.startFloor(depth);
                for (std::size_t i = 0; i < g.dungeon().events().size(); ++i) {
                    if (g.dungeon().events()[i].kind != kind) continue;
                    g.clearEnemies();
                    g.setPlayer(g.dungeon().events()[i].position + glm::vec3(0.0f, 0.0f, 1.2f), 3.14f);
                    if (g.nearRoomEvent() != int(i) || g.interaction() != Game::Interaction::RoomEvent)
                        continue;
                    ++found;
                    visit(g, int(i));
                }
            }
        return found;
    }
} // namespace

TEST_CASE("Floors hold up to two different things to try, only in ordinary rooms") {
    std::array<int, std::size_t(kRoomEventCount)> seen{};
    int floors = 0, with = 0;
    for (std::uint32_t seed = 1; seed <= 60; ++seed)
        for (int depth = 1; depth <= 3; ++depth) {
            const Dungeon d = Dungeon::generate(seed, depth);
            ++floors;
            with += d.events().empty() ? 0 : 1;
            REQUIRE(d.events().size() <= 2);
            if (d.events().size() == 2) CHECK(d.events()[0].kind != d.events()[1].kind);
            for (const RoomEventSpawn& e : d.events()) {
                ++seen[std::size_t(e.kind)];
                const int room = d.roomAt(Dungeon::cellAt(e.position));
                REQUIRE(room > 0);
                CHECK(d.rooms()[std::size_t(room)].type == RoomType::Normal);
            }
        }
    CHECK(with > floors / 2);
    for (const int n : seen) CHECK(n > 0);
}

TEST_CASE("Nothing placed in a room cuts it off or can't be reached") {
    for (std::uint32_t seed = 150; seed < 170; ++seed) // 158 once had a room shut by its tablets
        for (int depth = 1; depth <= kFinalDepth; ++depth) {
            const Dungeon d = Dungeon::generate(seed, depth);
            auto reached = [&](const glm::vec3& p, float radius) {
                for (int a = 0; a < 16; ++a) {
                    const float angle = float(a) * 0.3927f;
                    for (float r = 0.9f; r <= radius; r += 0.3f) {
                        const mge::NavPoint at = d.navmesh().findNearest(
                            p + glm::vec3(std::sin(angle), 0.0f, std::cos(angle)) * r, 0.3f);
                        if (at.valid() && !d.navmesh().findPath(d.playerStart(), at.position).points.empty())
                            return true;
                    }
                }
                return false;
            };
            CAPTURE(seed);
            CAPTURE(depth);
            for (const RoomEventSpawn& e : d.events()) CHECK(reached(e.position, 2.5f));
            for (const TabletSpawn& t : d.tablets()) CHECK(reached(t.position, 2.1f));
            for (const ChestSpawn& c : d.chests()) CHECK(reached(c.position, 2.1f));
        }
}

TEST_CASE("The spring heals once") {
    CHECK(each(RoomEvent::Spring, [](Game& g, int i) {
              g.setHealth(10.0f);
              g.step(interact());
              CHECK(g.player().health() > g.player().maxHealth() * 0.35f);
              CHECK(g.roomEventUses(std::size_t(i)) == 1);
              CHECK(g.nearRoomEvent() == -1);
          }) > 0);
}

TEST_CASE("The basin trades blood for souls, more each time, and never kills") {
    CHECK(each(RoomEvent::BloodBasin, [](Game& g, int i) {
              g.setHealth(g.player().maxHealth());
              const int before = g.player().souls();
              g.step(interact());
              const int first = g.player().souls() - before;
              CHECK(first > 0);
              CHECK(g.player().health() < g.player().maxHealth() * 0.85f);
              g.step({});
              g.step(interact());
              CHECK(g.player().souls() - before - first > first);
              g.setHealth(5.0f);
              g.step({});
              g.step(interact());
              CHECK(outcome(g) == int(EventOutcome::Refused));
              CHECK_FALSE(g.player().dead());
              CHECK(g.roomEventUses(std::size_t(i)) == 2);
          }) > 0);
}

TEST_CASE("The cracked anvil betters the weapon and curses") {
    CHECK(each(RoomEvent::CrackedAnvil, [](Game& g, int) {
              const int level = g.player().weaponLevel();
              g.step(interact());
              CHECK(g.player().weaponLevel() == level + 1);
              CHECK(g.player().curse() != Curse::None);
          }) > 0);
}

TEST_CASE("The scales take a common relic for a choice of better ones, or nothing at all") {
    CHECK(each(RoomEvent::Scales, [](Game& g, int i) {
              g.step(interact());
              CHECK(outcome(g) == int(EventOutcome::Refused));
              CHECK(g.roomEventUses(std::size_t(i)) == 0);
              CHECK_FALSE(g.choosingRelic());
              Relic common = Relic::Count;
              for (int r = 0; r < kRelicCount && common == Relic::Count; ++r)
                  if (relicInfo(Relic(r)).rarity == Rarity::Common) common = Relic(r);
              g.giveRelic(common);
              g.step({});
              g.step(interact());
              CHECK(g.player().relicCopies(common) == 0);
              REQUIRE(g.choosingRelic());
              for (const Offer& o : g.relicChoice())
                  if (o.kind == OfferKind::Relic) CHECK(relicInfo(o.relic).rarity == Rarity::Rare);
          }) > 0);
}

TEST_CASE("The nest pays and wakes its brood; the caged echo shows the floor") {
    CHECK(each(RoomEvent::Nest, [](Game& g, int) {
              const int before = g.player().souls();
              g.step(interact());
              g.step({});
              CHECK(g.player().souls() > before);
              CHECK(alive(g) >= 2);
          }) > 0);
    CHECK(each(RoomEvent::CagedEcho, [](Game& g, int) {
              g.step(interact());
              CHECK(g.mapRevealed());
          }) > 0);
}

TEST_CASE("The urns and the fallen delver give and bite, the same for the same run") {
    for (const RoomEvent kind : {RoomEvent::Urns, RoomEvent::FallenDelver}) {
        std::array<int, 6> seen{};
        std::array<std::vector<int>, 2> told;
        for (std::vector<int>& said : told)
            CHECK(each(kind, [&](Game& g, int i) {
                      g.step(interact());
                      said.push_back(outcome(g));
                      said.push_back(g.player().souls());
                      REQUIRE(outcome(g) >= 0);
                      ++seen[std::size_t(outcome(g))];
                      CHECK(g.roomEventUses(std::size_t(i)) == 1);
                  }) > 0);
        CHECK(told[0] == told[1]);
        CHECK(seen[std::size_t(EventOutcome::Item)] > 0);
        CHECK(seen[std::size_t(EventOutcome::Ambush)] > 0);
    }
}

TEST_CASE("One champion a stratum guards the golden chest, and pays for it") {
    std::array<int, 4> strata{};
    for (int depth = 1; depth <= kFinalDepth; ++depth) {
        Game g(7);
        g.startFloor(depth);
        const int c = g.championIndex();
        CHECK((c >= 0) == championOnFloor(depth));
        if (c < 0) continue;
        ++strata[std::size_t(actOf(depth))];
        const Enemy& e = g.enemies()[std::size_t(c)];
        CHECK(e.elite != Elite::None);
        CHECK((e.elite2 != Elite::None) == (actOf(depth) >= 2));
        CHECK(e.elite != e.elite2);
        CHECK(e.size > 1.0f);
        CHECK_FALSE(isBoss(e.kind));
        CHECK(e.maxHealth > g.rules.scaledHealth(e.kind, depth) * 3.0f);
        const auto golden = std::find_if(g.chests().begin(), g.chests().end(),
                                         [](const Chest& k) { return k.kind == ChestKind::Golden; });
        REQUIRE(golden != g.chests().end());
        CHECK(g.guarded(*golden));
        // A last blow of the hero's, right before it
        for (std::size_t k = 0; k < g.enemies().size(); ++k)
            if (int(k) != c) g.enemy(k).state = EnemyState::Dead;
        Enemy& weak = g.enemy(std::size_t(c));
        weak.state = EnemyState::Stagger;
        weak.timer = 0.0f;
        weak.health = 0.5f;
        g.setPlayer(weak.position + glm::vec3(0.0f, 0.0f, 1.3f), 3.14159f);
        Input light;
        light.light = true;
        g.step(light);
        for (int k = 0; k < 60 && !g.choosingRelic(); ++k) g.step({});
        CHECK_FALSE(g.guarded(*golden));
        CHECK(g.championIndex() == -1);
        CHECK(g.choosingRelic());
        CHECK(g.player().souls() > 0);
    }
    for (const int n : strata) CHECK(n == 1);
}
