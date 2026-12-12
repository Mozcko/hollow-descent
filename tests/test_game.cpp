#include "game/Game.h"

#include <doctest/doctest.h>

#include <algorithm>

using namespace hd;

namespace {
    constexpr float kPi = 3.14159265f;
    void run(Game& g, float seconds, const Input& input = {}) {
        for (int i = 0; i < int(seconds / Game::kStep); ++i) g.step(input);
    }
    bool hasEvent(Game& g, EventKind kind) {
        return std::any_of(g.events().begin(), g.events().end(),
                           [&](const Event& e) { return e.kind == kind; });
    }
    // The player alone at the bonfire, facing −z (where the tests put enemies)
    Game quiet(PlayerClass c = PlayerClass::Knight) {
        Game g(5, {c, 0});
        g.clearEnemies();
        g.setPlayer(g.playerPosition(), kPi);
        return g;
    }
    glm::vec3 ahead(const Game& g, float metres) {
        return g.playerPosition() + glm::vec3(0, 0, -metres);
    }
    Input press(bool Input::* button) {
        Input in;
        in.*button = true;
        return in;
    }
} // namespace

TEST_CASE("Runs start on the first floor at the bonfire with the class's weapon") {
    for (int c = 0; c < kClassCount; ++c) {
        Game g(5, {PlayerClass(c), 0});
        CHECK(g.depth() == 1);
        CHECK(g.weapon() == classDef(PlayerClass(c)).weapon);
        CHECK(g.otherWeapon() == WeaponId::Count);
        CHECK(g.health() == doctest::Approx(g.maxHealth()));
        CHECK(g.interaction() == Game::Interaction::Bonfire);
        CHECK_FALSE(g.choosingRelic());
    }
    CHECK(Game(5, {PlayerClass::Knight, 0}).canBlock());
    CHECK_FALSE(Game(5, {PlayerClass::Barbarian, 0}).canBlock());
    CHECK(Game(5, {PlayerClass::Rogue, 0}).canParry());
}

TEST_CASE("A later starting act begins deeper, with relic picks and souls") {
    Game g(5, {PlayerClass::Knight, 1});
    CHECK(g.depth() == 4);
    CHECK(g.relicChoiceCount() == 2);
    CHECK(g.souls() > 0);
    g.chooseRelic(0);
    g.chooseRelic(1);
    CHECK(g.relics().size() == 2);
}

TEST_CASE("Light attacks chain into a three-hit combo when buffered") {
    Game g = quiet();
    g.step(press(&Input::light));
    CHECK(g.action() == PlayerAction::LightAttack);
    CHECK(g.comboStep() == 0);
    Input mash;
    mash.light = true;
    int maxStep = 0;
    for (int i = 0; i < 150; ++i) {
        g.setStamina(g.maxStamina());
        g.step(mash);
        maxStep = std::max(maxStep, g.comboStep());
    }
    CHECK(maxStep == 2);
    run(g, 2.0f);
    CHECK(g.action() == PlayerAction::Move);
    CHECK(g.comboStep() == 0);
}

TEST_CASE("Hits stagger, knock back and freeze the world for a moment") {
    Game g = quiet();
    g.addEnemy(EnemyKind::Minion, ahead(g, 1.6f), 0.0f);
    g.enemy(0).state = EnemyState::Chase;
    const glm::vec3 before = g.enemies()[0].position;
    g.step(press(&Input::heavy));
    bool froze = false;
    for (int i = 0; i < 70; ++i) {
        g.step({});
        froze |= g.hitstop() > 0.0f;
    }
    CHECK(froze);
    CHECK(hasEvent(g, EventKind::EnemyHit));
    CHECK(glm::length(g.enemies()[0].position - before) > 0.2f);
}

TEST_CASE("Backstabs crit unaware enemies") {
    Game g = quiet();
    g.addEnemy(EnemyKind::Warrior, ahead(g, 1.6f), kPi); // Facing away from the player
    const float hp = g.enemies()[0].health;
    g.step(press(&Input::light));
    run(g, 0.6f);
    CHECK(hasEvent(g, EventKind::Critical));
    CHECK(hp - g.enemies()[0].health >= weaponDef(WeaponId::Sword).combo[0].damage * 1.9f);
}

namespace {
    // Block + light: the parry input (Shift + LMB, LB + RB)
    Input parryInput() {
        Input in;
        in.block = true;
        in.light = true;
        return in;
    }
    // Starts a parry so that its active window is open when the enemy's blow lands
    void parryJustBefore(Game& g, Enemy& e, float early = 0.1f) {
        run(g, g.windupTime(e) - early);
        g.step(parryInput());
    }
} // namespace

TEST_CASE("Block + light parries and opens the enemy to a riposte") {
    Game g = quiet();
    g.addEnemy(EnemyKind::Warrior, ahead(g, 1.8f), 0.0f);
    Enemy& e = g.enemy(0);
    e.state = EnemyState::Windup;
    e.timer = 0.0f;
    parryJustBefore(g, e);
    CHECK(g.action() == PlayerAction::Parry);
    CHECK(g.stamina() < g.maxStamina());
    Input block;
    block.block = true;
    run(g, 0.3f, block);
    CHECK(hasEvent(g, EventKind::Parried));
    CHECK(g.health() == doctest::Approx(g.maxHealth()));
    CHECK(g.enemies()[0].state == EnemyState::Parried);
    run(g, 0.3f, block);
    CHECK(g.action() == PlayerAction::Move); // A clean deflect recovers quickly
    // The riposte comes out of the same input, even with the guard still up
    g.events().clear();
    g.step(parryInput());
    CHECK(g.action() == PlayerAction::Riposte);
    CHECK(g.invulnerable());
    run(g, 1.0f);
    CHECK(hasEvent(g, EventKind::Critical));
}

TEST_CASE("Raising the shield just in time blocks but doesn't parry") {
    Game g = quiet();
    g.addEnemy(EnemyKind::Warrior, ahead(g, 1.8f), 0.0f);
    Enemy& e = g.enemy(0);
    e.state = EnemyState::Windup;
    e.timer = 0.0f;
    run(g, g.windupTime(e) - 0.08f);
    Input block;
    block.block = true;
    run(g, 0.3f, block);
    CHECK(hasEvent(g, EventKind::Blocked));
    CHECK_FALSE(hasEvent(g, EventKind::Parried));
}

TEST_CASE("Holding the shield blocks") {
    Game g = quiet();
    g.addEnemy(EnemyKind::Warrior, ahead(g, 1.8f), 0.0f);
    g.enemy(0).state = EnemyState::Windup;
    Input block;
    block.block = true;
    run(g, 1.3f, block);
    CHECK(hasEvent(g, EventKind::Blocked));
    CHECK_FALSE(hasEvent(g, EventKind::Parried));
    CHECK(g.stamina() < g.maxStamina());
}

TEST_CASE("A mistimed parry leaves the guard open: the blow lands in full") {
    Game g = quiet();
    g.addEnemy(EnemyKind::Warrior, ahead(g, 1.8f), 0.0f);
    Enemy& e = g.enemy(0);
    e.state = EnemyState::Windup;
    e.timer = 0.0f;
    parryJustBefore(g, e, 0.4f); // Far too early: the window closes before the blow
    Input block;
    block.block = true;
    run(g, 0.6f, block);
    CHECK_FALSE(hasEvent(g, EventKind::Parried));
    CHECK_FALSE(hasEvent(g, EventKind::Blocked));
    CHECK(hasEvent(g, EventKind::PlayerHit));
    CHECK(g.health() < g.maxHealth());
}

TEST_CASE("The rogue parries bare-handed but has no guard") {
    Game g = quiet(PlayerClass::Rogue);
    CHECK_FALSE(g.canBlock());
    CHECK(g.canParry());
    g.addEnemy(EnemyKind::Warrior, ahead(g, 1.8f), 0.0f);
    Enemy& e = g.enemy(0);
    e.state = EnemyState::Windup;
    e.timer = 0.0f;
    parryJustBefore(g, e);
    CHECK(g.action() == PlayerAction::Parry);
    run(g, 0.3f);
    CHECK(hasEvent(g, EventKind::Parried));

    Game h = quiet(PlayerClass::Barbarian); // No shield, no parry: block + light is a light attack
    h.step(parryInput());
    CHECK(h.action() == PlayerAction::LightAttack);
}

TEST_CASE("Bolts can't be parried") {
    // Start the parry at different moments of the bolt's flight: some land inside the window, none is parried
    bool hitInWindow = false;
    for (int offset = 0; offset < 12; ++offset) {
        Game g = quiet();
        g.addEnemy(EnemyKind::Mage, ahead(g, 4.5f), 0.0f);
        g.enemy(0).state = EnemyState::Windup;
        g.enemy(0).ability = Ability::Bolt;
        run(g, g.windupTime(g.enemies()[0]) + 0.05f);
        REQUIRE(g.bolts().size() == 1);
        run(g, offset * 0.05f);
        g.step(parryInput());
        for (int i = 0; i < 60 && g.health() == g.maxHealth(); ++i) {
            const bool window = g.parrying();
            g.step({});
            if (g.health() < g.maxHealth()) hitInWindow |= window;
        }
        CHECK_FALSE(hasEvent(g, EventKind::Parried));
    }
    CHECK(hitInWindow);
}

TEST_CASE("Rolling dodges a strike") {
    Game g = quiet();
    g.addEnemy(EnemyKind::Warrior, ahead(g, 1.6f), 0.0f);
    g.enemy(0).state = EnemyState::Windup;
    run(g, g.windupTime(g.enemies()[0]) - 0.06f);
    Input roll;
    roll.roll = true;
    roll.move = {1.0f, 0.0f};
    g.step(roll);
    run(g, 0.3f);
    CHECK(g.health() == doctest::Approx(g.maxHealth()));
}

TEST_CASE("Flasks heal and run out; the Vampire Pact takes them") {
    Game g = quiet();
    g.setHealth(20.0f);
    g.step(press(&Input::flask));
    run(g, 1.2f);
    CHECK(g.health() > 20.0f);
    CHECK(g.flasks() == 2);
    Game v = quiet();
    v.giveRelic(Relic::VampirePact);
    CHECK(v.maxFlasks() == 0);
}

TEST_CASE("Levels are bought with souls at the bonfire only; resting heals once per floor") {
    Game g = quiet();
    CHECK_FALSE(g.levelUp(Stat::Vigor));
    g.setSouls(10000);
    const float before = g.maxHealth();
    CHECK(g.levelUp(Stat::Vigor));
    CHECK(g.maxHealth() > before);
    g.setHealth(10.0f);
    g.step(press(&Input::interact));
    CHECK(g.health() == doctest::Approx(g.maxHealth()));
    g.setHealth(10.0f);
    g.step(press(&Input::interact));
    CHECK(g.health() == doctest::Approx(10.0f).epsilon(0.05));
    g.setPlayer(g.dungeon().trapdoor(), 0.0f);
    CHECK_FALSE(g.levelUp(Stat::Strength));
}

TEST_CASE("Chests offer three relics to choose from; the world waits") {
    Game g(9);
    g.clearEnemies();
    REQUIRE(!g.chests().empty());
    g.setPlayer(g.chests()[0].position + glm::vec3(1.2f, 0, 0), 0.0f);
    g.step(press(&Input::interact));
    REQUIRE(g.choosingRelic());
    const auto choice = g.relicChoice();
    CHECK(choice[0] != choice[1]);
    const glm::vec3 p = g.playerPosition();
    Input walk;
    walk.move = {1.0f, 0.0f};
    run(g, 0.5f, walk);
    CHECK(g.playerPosition() == p); // Frozen while choosing
    g.chooseRelic(1);
    CHECK_FALSE(g.choosingRelic());
    if (choice[1] != Relic::Count) CHECK(g.hasRelic(choice[1]));
}

TEST_CASE("Weapons on the floor fill the second slot, then swap with the one in hand") {
    for (std::uint32_t seed = 1; seed < 200; ++seed) {
        Game g(seed);
        if (g.weaponPickups().empty()) continue;
        g.clearEnemies();
        const WeaponId found = g.weaponPickups()[0].weapon;
        g.setPlayer(g.weaponPickups()[0].position + glm::vec3(0.5f, 0, 0), 0.0f);
        REQUIRE(g.interaction() == Game::Interaction::Weapon);
        g.step(press(&Input::interact));
        CHECK(g.weapon() == found);
        CHECK(g.otherWeapon() == WeaponId::Sword);
        g.step(press(&Input::swap));
        CHECK(g.weapon() == WeaponId::Sword);
        return;
    }
    FAIL("no floor with a weapon");
}

TEST_CASE("The boss room seals, the boss wakes, and the trapdoor opens when it dies") {
    Game g = quiet();
    g.startFloor(1);
    REQUIRE(g.bossIndex() >= 0);
    CHECK(g.bossAlive());
    CHECK_FALSE(g.trapdoorOpen());
    const glm::vec3 center = g.dungeon().trapdoor();
    g.setPlayer(center + glm::vec3(3.0f, 0, 3.0f), 0.0f);
    g.step({});
    CHECK(g.bossFight());
    CHECK(g.dungeon().gatesClosed());
    CHECK(hasEvent(g, EventKind::BossAwake));
    g.setPlayer(center, 0.0f);
    g.step(press(&Input::interact));
    CHECK(g.depth() == 1); // Sealed
    Enemy& boss = g.enemy(std::size_t(g.bossIndex()));
    boss.health = 1.0f;
    boss.state = EnemyState::Stagger;
    g.setPlayer(boss.position + glm::vec3(0, 0, 2.2f), kPi);
    g.setStamina(g.maxStamina());
    g.step(press(&Input::heavy));
    run(g, 1.5f);
    CHECK_FALSE(g.bossAlive());
    CHECK_FALSE(g.dungeon().gatesClosed());
    CHECK(g.trapdoorOpen());
    REQUIRE(g.choosingRelic()); // The boss's reward
    g.chooseRelic(0);
    run(g, 1.5f); // The rest of the swing
    g.setPlayer(center, 0.0f);
    CHECK(int(g.interaction()) == int(Game::Interaction::Descend));
    CHECK(int(g.action()) == int(PlayerAction::Move));
    CHECK(g.hitstop() == 0.0f);
    CHECK_FALSE(g.choosingRelic());
    g.step(press(&Input::interact));
    CHECK(g.depth() == 2);
}

TEST_CASE("Death ends the run; Second Wind saves you once") {
    Game g = quiet();
    g.giveRelic(Relic::SecondWind);
    g.addEnemy(EnemyKind::Warrior, ahead(g, 1.5f), 0.0f);
    g.setHealth(1.0f);
    g.enemy(0).state = EnemyState::Windup;
    run(g, 2.0f);
    CHECK_FALSE(g.dead());
    CHECK(hasEvent(g, EventKind::SecondWind));
    g.setHealth(1.0f);
    g.enemy(0).state = EnemyState::Windup;
    g.enemy(0).timer = 0.0f;
    g.enemy(0).struck = false;
    run(g, 2.0f);
    CHECK(g.dead());
    CHECK(g.outcome() == RunOutcome::Died);
}

TEST_CASE("Mage bolts hit enemies; enemy bolts can be rolled through") {
    Game g = quiet(PlayerClass::Mage);
    g.addEnemy(EnemyKind::Minion, ahead(g, 3.0f), 0.0f);
    const float hp = g.enemies()[0].health;
    g.step(press(&Input::light));
    run(g, 1.0f);
    CHECK(g.enemies()[0].health < hp);

    Game r = quiet();
    r.addEnemy(EnemyKind::Mage, ahead(r, 4.5f), 0.0f);
    r.enemy(0).state = EnemyState::Windup;
    r.enemy(0).ability = Ability::Bolt;
    run(r, r.windupTime(r.enemies()[0]) + 0.05f);
    CHECK(r.bolts().size() == 1);
    run(r, 0.6f);
    CHECK(r.health() < r.maxHealth());
}

TEST_CASE("Spike traps cycle and hurt") {
    for (std::uint32_t seed = 1; seed < 50; ++seed) {
        Game g(seed);
        if (g.dungeon().traps().empty()) continue;
        g.clearEnemies();
        g.setPlayer(g.dungeon().traps()[0].center, 0.0f);
        bool sawDown = false, sawUp = false;
        for (int i = 0; i < 200 && !g.dead(); ++i) {
            g.step({});
            sawDown |= g.trapState(0) == 0;
            sawUp |= g.trapState(0) == 2;
        }
        CHECK(sawDown);
        CHECK(sawUp);
        CHECK(g.health() < g.maxHealth());
        return;
    }
    FAIL("no floor with traps");
}

TEST_CASE("Glass Soul doubles damage and any hit kills") {
    Game g = quiet();
    const float base = g.damageMultiplier();
    g.giveRelic(Relic::GlassSoul);
    CHECK(g.damageMultiplier() == doctest::Approx(base * 2.0f));
    g.addEnemy(EnemyKind::Minion, ahead(g, 1.5f), 0.0f);
    g.enemy(0).state = EnemyState::Windup;
    run(g, 1.5f);
    CHECK(g.dead());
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

TEST_CASE("The forge upgrades the weapon in hand with souls") {
    for (std::uint32_t seed = 1; seed < 200; ++seed) {
        Game g(seed);
        if (!g.dungeon().hasForge()) continue;
        g.clearEnemies();
        g.setSouls(100000);
        const float before = g.currentAttack().damage;
        (void)before;
        g.setPlayer(g.dungeon().forge() + glm::vec3(0, 0, 1.8f), kPi);
        REQUIRE(g.interaction() == Game::Interaction::Forge);
        CHECK(g.weaponLevel() == 0);
        const int cost = g.upgradeCost();
        CHECK(g.upgradeWeapon());
        CHECK(g.weaponLevel() == 1);
        CHECK(g.souls() == 100000 - cost);
        for (int i = 0; i < 10; ++i) g.upgradeWeapon();
        CHECK(g.weaponLevel() == kMaxWeaponLevel);
        g.setPlayer(g.dungeon().bonfire(), 0.0f);
        CHECK_FALSE(g.upgradeWeapon());
        return;
    }
    FAIL("no floor with a forge");
}

TEST_CASE("Floor items reveal the map") {
    for (std::uint32_t seed = 1; seed < 200; ++seed) {
        Game g(seed);
        if (g.items().empty() || g.items()[0].kind != ItemKind::Map) continue;
        g.clearEnemies();
        CHECK_FALSE(g.mapRevealed());
        g.setPlayer(g.items()[0].position, 0.0f);
        g.step({});
        CHECK(g.mapRevealed());
        CHECK(g.items()[0].taken);
        g.startFloor(2);
        CHECK_FALSE(g.mapRevealed()); // Per floor
        return;
    }
    FAIL("no floor with a map");
}

TEST_CASE("Races trade health and damage for speed; the human is the baseline") {
    auto make = [](Race r) { return Game(5, {PlayerClass::Knight, 0, r}); };
    const Game human = make(Race::Human), elf = make(Race::Elf), orc = make(Race::Orc);
    CHECK(human.maxHealth() == doctest::Approx(hd::classDef(PlayerClass::Knight).health));
    CHECK(human.damageMultiplier(DamageType::Physical) == doctest::Approx(1.0f));
    CHECK(human.damageMultiplier(DamageType::Magic) == doctest::Approx(1.0f));
    CHECK(orc.maxHealth() > human.maxHealth());
    // Orcs hit harder with weapons, elves with magic; each is weaker at the other
    CHECK(orc.damageMultiplier(DamageType::Physical) > human.damageMultiplier(DamageType::Physical));
    CHECK(orc.damageMultiplier(DamageType::Magic) < human.damageMultiplier(DamageType::Magic));
    CHECK(elf.damageMultiplier(DamageType::Magic) > human.damageMultiplier(DamageType::Magic));
    CHECK(elf.damageMultiplier(DamageType::Physical) < human.damageMultiplier(DamageType::Physical));
    CHECK(orc.moveSpeed() < human.moveSpeed());
    CHECK(elf.maxHealth() < human.maxHealth());
    CHECK(elf.moveSpeed() > human.moveSpeed());
    CHECK(orc.health() == doctest::Approx(orc.maxHealth())); // Starts full

    // Attack speed: the same light attack ends sooner for the elf, later for the orc
    auto attackSteps = [&](Race r) {
        Game g = make(r);
        g.clearEnemies();
        g.step(press(&Input::light));
        int steps = 1;
        while (g.action() == PlayerAction::LightAttack && steps < 600) {
            g.step({});
            ++steps;
        }
        return steps;
    };
    const int h = attackSteps(Race::Human), e = attackSteps(Race::Elf), o = attackSteps(Race::Orc);
    CHECK(e < h);
    CHECK(o > h);
}

TEST_CASE("Staffs deal magic damage: an elf mage's bolt hurts more than an orc's") {
    auto boltDamage = [](Race r) {
        Game g(5, {PlayerClass::Mage, 0, r});
        g.clearEnemies();
        g.setPlayer(g.playerPosition(), kPi);
        CHECK(g.weaponDamageType() == DamageType::Magic);
        g.addEnemy(EnemyKind::Warrior, ahead(g, 3.0f), 0.0f);
        const float hp = g.enemies()[0].health;
        g.step(press(&Input::light));
        run(g, 1.0f);
        return hp - g.enemies()[0].health;
    };
    const float human = boltDamage(Race::Human), elf = boltDamage(Race::Elf), orc = boltDamage(Race::Orc);
    CHECK(human > 0.0f);
    CHECK(elf > human);
    CHECK(orc < human);
    CHECK(quiet().weaponDamageType() == DamageType::Physical); // The knight's sword
}
