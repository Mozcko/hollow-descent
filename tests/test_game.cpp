#include "game/Game.h"

#include <doctest/doctest.h>

#include <algorithm>

using namespace hd;

namespace {
    void run(Game& g, float seconds, const Input& input = {}) {
        for (int i = 0; i < int(seconds / Game::kStep); ++i) g.step(input);
    }
    bool hasEvent(Game& g, EventKind kind) {
        return std::any_of(g.events().begin(), g.events().end(),
                           [&](const Event& e) { return e.kind == kind; });
    }
    // A quiet game: the player alone at the bonfire
    Game quiet() {
        Game g(5);
        g.clearEnemies();
        return g;
    }
} // namespace

TEST_CASE("A run starts on the first floor at the bonfire with full bars") {
    Game g(5);
    CHECK(g.depth() == 1);
    CHECK(g.outcome() == RunOutcome::Running);
    CHECK(g.health() == doctest::Approx(g.maxHealth()));
    CHECK(g.flasks() == 3);
    CHECK(g.interaction() == Game::Interaction::Bonfire);
}

TEST_CASE("Light attacks cost stamina, which comes back") {
    Game g = quiet();
    Input attack;
    attack.light = true;
    g.step(attack);
    CHECK(g.action() == PlayerAction::LightAttack);
    CHECK(g.stamina() < g.maxStamina());
    run(g, 3.0f);
    CHECK(g.stamina() == doctest::Approx(g.maxStamina()));
}

TEST_CASE("Hits kill enemies and give souls") {
    Game g = quiet();
    const glm::vec3 p = g.playerPosition();
    g.setPlayer(p, 3.14159f);
    g.addEnemy(EnemyKind::Minion, p + glm::vec3(0, 0, -1.5f), 0.0f);
    Input heavy;
    heavy.heavy = true;
    for (int swing = 0; swing < 4 && g.enemies()[0].alive(); ++swing) {
        g.setStamina(g.maxStamina());
        g.setPlayer(g.playerPosition(), 3.14159f);
        g.step(heavy);
        run(g, 1.1f);
    }
    CHECK_FALSE(g.enemies()[0].alive());
    CHECK(g.souls() > 0);
    CHECK(g.kills() == 1);
}

TEST_CASE("Rolling dodges a strike; blocking soaks most of it") {
    Game g = quiet();
    const glm::vec3 p = g.playerPosition();
    g.setPlayer(p, 3.14159f);
    g.addEnemy(EnemyKind::Warrior, p + glm::vec3(0, 0, -1.6f), 0.0f);
    Enemy& e = g.enemy(0);
    e.state = EnemyState::Windup;
    e.timer = 0.0f;
    // Roll just before the strike lands
    run(g, g.rules.stats(EnemyKind::Warrior).windup - 0.06f);
    Input roll;
    roll.roll = true;
    roll.move = {1.0f, 0.0f};
    g.step(roll);
    run(g, 0.3f);
    CHECK(g.health() == doctest::Approx(g.maxHealth()));

    Game b = quiet();
    b.setPlayer(p, 3.14159f);
    b.addEnemy(EnemyKind::Warrior, p + glm::vec3(0, 0, -1.6f), 0.0f);
    b.enemy(0).state = EnemyState::Windup;
    Input block;
    block.block = true;
    run(b, 1.3f, block);
    CHECK(hasEvent(b, EventKind::Blocked));
    CHECK(b.health() > b.maxHealth() - b.rules.scaledDamage(EnemyKind::Warrior, 1) * 0.5f);
    CHECK(b.stamina() < b.maxStamina());
}

TEST_CASE("Flasks heal and run out") {
    Game g = quiet();
    g.setHealth(20.0f);
    Input drink;
    drink.flask = true;
    g.step(drink);
    run(g, 1.2f);
    CHECK(g.health() > 20.0f);
    CHECK(g.flasks() == 2);
    for (int i = 0; i < 3; ++i) {
        g.step(drink);
        run(g, 1.2f);
    }
    CHECK(g.flasks() == 0);
    g.events().clear();
    g.step(drink);
    CHECK(hasEvent(g, EventKind::FlaskEmpty));
}

TEST_CASE("Levels are bought with souls at the bonfire only") {
    Game g = quiet();
    CHECK_FALSE(g.levelUp(Stat::Vigor)); // Too poor
    g.setSouls(10000);
    const float before = g.maxHealth();
    CHECK(g.levelUp(Stat::Vigor));
    CHECK(g.maxHealth() > before);
    CHECK(g.souls() == 10000 - Rules::levelCost(0));
    g.setPlayer(g.dungeon().exit(), 0.0f);
    CHECK_FALSE(g.levelUp(Stat::Strength));
}

TEST_CASE("Resting heals once per floor") {
    Game g = quiet();
    g.setHealth(10.0f);
    Input use;
    use.interact = true;
    g.step(use);
    CHECK(g.health() == doctest::Approx(g.maxHealth()));
    CHECK(g.restedHere());
    g.setHealth(10.0f);
    g.step(use);
    CHECK(g.health() == doctest::Approx(10.0f).epsilon(0.05));
}

TEST_CASE("Chests give a relic, then souls when every relic is owned") {
    Game g(9);
    REQUIRE(!g.chests().empty());
    g.clearEnemies();
    g.setPlayer(g.chests()[0].position + glm::vec3(1.2f, 0, 0), 0.0f);
    Input use;
    use.interact = true;
    g.step(use);
    CHECK(g.chests()[0].opened);
    CHECK(g.relics().size() == 1);
    CHECK(g.hasRelic(g.chests()[0].relic));
}

TEST_CASE("The way down needs the boss dead, and leads one floor deeper") {
    Game g = quiet();
    Input use;
    use.interact = true;
    g.setPlayer(g.dungeon().exit(), 0.0f);
    g.step(use);
    CHECK(g.depth() == 2);
    CHECK(hasEvent(g, EventKind::Descended));
    g.startFloor(3);
    REQUIRE(g.bossAlive());
    g.events().clear();
    g.setPlayer(g.dungeon().exit() + glm::vec3(0.5f, 0, 0), 0.0f);
    g.step(use);
    CHECK(g.depth() == 3);
    CHECK(hasEvent(g, EventKind::NeedBoss));
}

TEST_CASE("Death ends the run and leaves an echo that the next run can take back") {
    Game g = quiet();
    g.setSouls(321);
    g.addEnemy(EnemyKind::Warrior, g.playerPosition() + glm::vec3(0, 0, -1.5f), 0.0f);
    g.setPlayer(g.playerPosition(), 3.14159f);
    g.setHealth(1.0f);
    g.enemy(0).state = EnemyState::Windup;
    run(g, 2.0f);
    CHECK(g.dead());
    CHECK(g.outcome() == RunOutcome::Died);
    const Echo echo = g.deathEcho();
    CHECK(echo.depth == 1);
    CHECK(echo.souls == 321);

    Game next(77, echo);
    REQUIRE(next.echoDrop().active);
    next.clearEnemies();
    next.setPlayer(next.echoDrop().position, 0.0f);
    next.step({});
    CHECK(next.souls() == 321);
    CHECK_FALSE(next.pendingEcho().active());
}

TEST_CASE("Mages cast bolts that a roll goes through") {
    Game g = quiet();
    const glm::vec3 p = g.playerPosition();
    g.setPlayer(p, 3.14159f);
    g.addEnemy(EnemyKind::Mage, p + glm::vec3(0, 0, -4.5f), 0.0f);
    g.enemy(0).state = EnemyState::Windup;
    run(g, g.rules.stats(EnemyKind::Mage).windup + 0.05f);
    CHECK(g.bolts().size() == 1);
    run(g, 0.6f);
    CHECK(g.bolts().empty());
    CHECK(g.health() < g.maxHealth());
}

TEST_CASE("The same seed and inputs give the same run") {
    Game a(11), b(11);
    Input in;
    in.move = {0.3f, -1.0f};
    for (int i = 0; i < 600; ++i) {
        in.light = i % 40 == 0;
        a.step(in);
        b.step(in);
    }
    CHECK(a.playerPosition() == b.playerPosition());
    CHECK(a.health() == b.health());
    for (std::size_t i = 0; i < a.enemies().size(); ++i)
        CHECK(a.enemies()[i].position == b.enemies()[i].position);
}
