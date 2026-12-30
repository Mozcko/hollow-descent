#include "game/run/Bot.h"
#include "game/run/Game.h"

#include <doctest/doctest.h>

#include <algorithm>

using namespace hd;

namespace {
    void run(Game& g, float seconds) {
        for (int i = 0; i < int(seconds / Game::kStep); ++i) g.step({});
    }
    int roomOf(const Dungeon& d, RoomType type) {
        for (std::size_t i = 0; i < d.rooms().size(); ++i)
            if (d.rooms()[i].type == type) return int(i);
        return -1;
    }
    Input interact() {
        Input in;
        in.interact = true;
        return in;
    }
} // namespace

TEST_CASE("A challenge room shuts, sends its waves and pays with rare relics") {
    bool found = false;
    for (std::uint32_t seed = 1; seed <= 20 && !found; ++seed) {
        Game g(seed);
        g.startFloor(2);
        const int room = roomOf(g.dungeon(), RoomType::Challenge);
        if (room < 0) continue;
        found = true;
        const glm::vec3 centre = g.dungeon().rooms()[std::size_t(room)].center();
        for (const Enemy& e : g.enemies()) CHECK(e.room != room); // Empty until it is asked for
        g.clearEnemies();
        g.setPlayer(centre + glm::vec3(0.0f, 0.0f, 1.6f), 3.14f);
        g.step(interact());
        CHECK(g.challengeRoom() == room);
        CHECK(g.dungeon().gatesClosed(room));
        CHECK_FALSE(g.dungeon().gatesClosed()); // The boss room's stay open
        CHECK_FALSE(g.choosingRelic());
        for (int wave = 1; wave <= g.rules.risk.challengeWaves; ++wave) {
            run(g, 1.5f);
            CHECK(g.challengeWave() == wave);
            int alive = 0;
            for (std::size_t i = 0; i < g.enemies().size(); ++i) {
                if (!g.enemies()[i].alive()) continue;
                ++alive;
                CHECK(g.enemies()[i].challenger);
                CHECK(g.dungeon().rooms()[std::size_t(room)].containsPoint(g.enemies()[i].position, -0.5f));
                g.enemy(i).state = EnemyState::Dead;
            }
            CHECK(alive >= 2);
            g.setHealth(g.player().maxHealth());
        }
        run(g, 1.5f);
        CHECK_FALSE(g.dungeon().gatesClosed(room));
        CHECK(g.challengeRoom() == -1);
        REQUIRE(g.choosingRelic());
        for (const Offer& o : g.relicChoice())
            if (o.kind == OfferKind::Relic) CHECK(relicInfo(o.relic).rarity == Rarity::Rare);
    }
    CHECK(found);
}

TEST_CASE("A cursed chest gives twice and curses until the next floor") {
    bool found = false;
    for (std::uint32_t seed = 1; seed <= 30 && !found; ++seed) {
        Game g(seed);
        g.startFloor(3);
        g.clearEnemies();
        for (const Chest& c : g.chests()) {
            if (c.kind != ChestKind::Cursed) continue;
            found = true;
            g.setPlayer(c.position + glm::vec3(0.0f, 0.0f, 1.5f), 3.14f);
            g.step(interact());
            CHECK(g.relicChoiceCount() == 2);
            CHECK(g.player().curse() != Curse::None);
            g.startFloor(4);
            CHECK(g.player().curse() == Curse::None);
            break;
        }
    }
    CHECK(found);
}

TEST_CASE("Curses and pacts change the numbers they say") {
    Game g(5);
    const Player& p = g.player();
    const float health = p.maxHealth(), stamina = p.maxStamina(), damage = p.damageMultiplier(),
                skill = p.skillCost();
    const int flasks = p.maxFlasks();
    g.swear(Pact::Blood);
    CHECK(p.maxHealth() == doctest::Approx(health * 0.8f));
    CHECK(p.health() <= p.maxHealth());
    CHECK(p.damageMultiplier() == doctest::Approx(damage * 1.25f));
    g.swear(Pact::Ash);
    CHECK(p.maxFlasks() == flasks - 1);
    CHECK(p.flasks() == flasks - 1);
    g.swear(Pact::Thirst);
    CHECK(p.maxStamina() == doctest::Approx(stamina * 0.8f));
    CHECK(p.skillCost() == doctest::Approx(skill * 0.5f));
    // The Toll takes every soul and pays by how many they were
    g.setSouls(200);
    g.swear(Pact::Toll);
    CHECK(p.souls() == 0);
    CHECK(g.relicChoiceCount() == 1);
    while (g.choosingRelic()) g.chooseRelic(-1);
    g.setSouls(900);
    g.swear(Pact::Toll);
    CHECK(g.relicChoiceCount() == 2);
    CHECK_FALSE(p.sworn(Pact::Toll)); // It may come again
}

TEST_CASE("Each descent level adds its rule") {
    const Game plain(5);
    const Game dry(5, {PlayerClass::Knight, 0, Race::Human, 2});
    CHECK(dry.player().maxFlasks() == plain.player().maxFlasks() - 1);
    CHECK(plain.lessons() == 1);
    CHECK(Game(5, {PlayerClass::Knight, 0, Race::Human, 3}).lessons() == 2);
    CHECK(Game(5, {PlayerClass::Knight, 0, Race::Human, 5}).upgradeCost() > plain.upgradeCost());
    int before = 0, marked = 0, crowded = 0, usual = 0, twice = 0, elites = 0;
    for (std::uint32_t seed = 1; seed <= 25; ++seed) {
        const Game first(seed), second(seed, {PlayerClass::Knight, 0, Race::Human, 1}),
            seventh(seed, {PlayerClass::Knight, 0, Race::Human, 7}),
            last(seed, {PlayerClass::Knight, 0, Race::Human, 8});
        for (const Enemy& e : first.enemies()) before += e.elite != Elite::None;
        for (const Enemy& e : second.enemies()) marked += e.elite != Elite::None;
        usual += int(second.enemies().size());
        crowded += int(seventh.enemies().size());
        for (const Enemy& e : last.enemies()) {
            elites += e.elite != Elite::None;
            twice += e.elite2 != Elite::None;
        }
        CHECK(last.player().curse() != Curse::None);
        CHECK(first.player().curse() == Curse::None);
    }
    CHECK(before == 0);
    CHECK(marked > 0);
    CHECK(crowded > usual);
    CHECK(elites > 0);
    CHECK(elites == twice);
    for (int level = 0; level <= kDescentLevels; ++level) CHECK_FALSE(descentInfo(level).name.empty());
}

TEST_CASE("The bot plays: it clears its way and its runs end somewhere") {
    int kills = 0, deepest = 0;
    for (std::uint32_t seed = 1; seed <= 3; ++seed) {
        Game g(seed);
        Bot bot(0.9f);
        for (int i = 0; i < 60 * 60 * 6 && g.outcome() == RunOutcome::Running; ++i) {
            bot.manage(g);
            g.step(bot.think(g));
            g.events().clear();
        }
        kills += g.kills();
        deepest = std::max(deepest, g.depth());
        if (g.outcome() == RunOutcome::Died) CHECK_FALSE(g.deathCause().empty());
    }
    CHECK(kills > 10);
    CHECK(deepest >= 1);
}

TEST_CASE("The first floor teaches only when asked, and a lesson is learnt by doing it") {
    const Game silent(4);
    for (const TabletSpawn& t : silent.dungeon().tablets()) CHECK(t.lesson < 0);
    RunConfig config;
    config.lessons = true;
    Game g(4, config);
    std::vector<bool> found(std::size_t(kLessonCount), false);
    int dodge = -1;
    for (std::size_t i = 0; i < g.dungeon().tablets().size(); ++i) {
        const TabletSpawn& t = g.dungeon().tablets()[i];
        if (t.lesson < 0) continue;
        found[std::size_t(t.lesson)] = true;
        if (t.lesson == int(Lesson::Dodge)) dodge = int(i);
    }
    for (const bool f : found) CHECK(f);
    // The rest of the floor is the same
    CHECK(g.enemies().size() == silent.enemies().size());
    CHECK(g.dungeon().rooms().size() == silent.dungeon().rooms().size());
    REQUIRE(dodge >= 0);
    g.clearEnemies();
    const glm::vec3 tablet = g.dungeon().tablets()[std::size_t(dodge)].position;
    g.setPlayer(tablet + glm::vec3(0.0f, 0.0f, 1.2f), 3.14f);
    if (g.interaction() == Game::Interaction::Tablet) {
        g.step(interact());
        CHECK(g.lesson() == Lesson::Dodge);
        CHECK_FALSE(g.learnt(Lesson::Dodge));
    }
    // The backstab one, done
    for (const TabletSpawn& t : g.dungeon().tablets()) {
        if (t.lesson != int(Lesson::Backstab)) continue;
        for (const glm::vec3 side : {glm::vec3(0, 0, 1.3f), glm::vec3(0, 0, -1.3f), glm::vec3(1.3f, 0, 0)}) {
            g.setPlayer(t.position + side, 0.0f);
            if (g.lesson() != Lesson::Backstab && g.interaction() == Game::Interaction::Tablet)
                g.step(interact());
        }
        REQUIRE(g.lesson() == Lesson::Backstab);
        g.setPlayer(g.dungeon().trapdoor(), 0.0f); // Room to do it
        g.addEnemy(EnemyKind::Warrior, g.player().position() + glm::vec3(0.0f, 0.0f, 1.6f), 0.0f);
        const int souls = g.player().souls();
        Input strike;
        strike.light = true;
        g.step(strike);
        CHECK(g.learnt(Lesson::Backstab));
        CHECK(g.lesson() == Lesson::Count);
        CHECK(g.player().souls() == souls + kLessonSouls);
        break;
    }
    g.startFloor(2);
    CHECK(g.lesson() == Lesson::Count);
    for (const TabletSpawn& t : g.dungeon().tablets()) CHECK(t.lesson < 0);
}
