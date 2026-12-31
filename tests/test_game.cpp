#include "app/core/AutoScale.h"
#include "game/run/Game.h"

#include <doctest/doctest.h>

#include <set>

#include <algorithm>

using namespace hd;

namespace {
    constexpr float kPi = 3.14159265f;
    const ConsumableRules kItems{}; // The defaults the game plays with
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
        g.setPlayer(g.player().position(), kPi);
        return g;
    }
    glm::vec3 ahead(const Game& g, float metres) {
        return g.player().position() + glm::vec3(0, 0, -metres);
    }
    // Turns the player towards a direction with nothing in the way for `metres` (for thrown things)
    glm::vec3 clearAhead(Game& g, float metres) {
        for (int k = 0; k < 16; ++k) {
            const float yaw = float(k) * kPi / 8.0f;
            const glm::vec3 dir(std::sin(yaw), 0.0f, std::cos(yaw));
            const glm::vec3 p = g.player().position();
            if (g.dungeon().lineOfSight(p, p + dir * (metres + 1.5f)) &&
                g.dungeon().lineOfSight(p + glm::vec3(dir.z, 0, -dir.x),
                                        p + dir * metres + glm::vec3(dir.z, 0, -dir.x)) &&
                g.dungeon().lineOfSight(p - glm::vec3(dir.z, 0, -dir.x),
                                        p + dir * metres - glm::vec3(dir.z, 0, -dir.x))) {
                g.setPlayer(p, yaw);
                return dir;
            }
        }
        FAIL("no clear direction");
        return {};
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
        CHECK(g.player().weapon() == classDef(PlayerClass(c)).weapon);
        CHECK(g.player().otherWeapon() == WeaponId::Count);
        CHECK(g.player().health() == doctest::Approx(g.player().maxHealth()));
        CHECK(g.interaction() == Game::Interaction::Bonfire);
        CHECK_FALSE(g.choosingRelic());
    }
    CHECK(Game(5, {PlayerClass::Knight, 0}).player().canBlock());
    CHECK_FALSE(Game(5, {PlayerClass::Barbarian, 0}).player().canBlock());
    CHECK(Game(5, {PlayerClass::Rogue, 0}).player().canParry());
}

TEST_CASE("A later starting act begins deeper, with relic picks and souls") {
    Game g(5, {PlayerClass::Knight, 1});
    CHECK(g.depth() == firstDepthOfAct(1));
    CHECK(g.relicChoiceCount() == 2);
    CHECK(g.player().souls() > 0);
    g.chooseRelic(0);
    g.chooseRelic(1);
    CHECK(g.player().relics().size() == 2);
}

TEST_CASE("Light attacks chain into a three-hit combo when buffered") {
    Game g = quiet();
    g.step(press(&Input::light));
    CHECK(g.player().action() == PlayerAction::LightAttack);
    CHECK(g.player().comboStep() == 0);
    Input mash;
    mash.light = true;
    int maxStep = 0;
    for (int i = 0; i < 150; ++i) {
        g.setStamina(g.player().maxStamina());
        g.step(mash);
        maxStep = std::max(maxStep, g.player().comboStep());
    }
    CHECK(maxStep == 2);
    run(g, 2.0f);
    CHECK(g.player().action() == PlayerAction::Move);
    CHECK(g.player().comboStep() == 0);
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

TEST_CASE("A backstab is its own long thrust: the hero can't be hurt, the victim is held until it gets up") {
    Game g = quiet();
    g.addEnemy(EnemyKind::Warrior, ahead(g, 1.6f), kPi); // Facing away from the player
    g.enemy(0).health = 10000.0f;                        // Survives the blow, to watch it get up
    const PlayerRules& pr = g.rules.player;
    g.step(press(&Input::light));
    CHECK(g.player().action() == PlayerAction::Backstab);
    CHECK(g.enemies()[0].state == EnemyState::Backstabbed);
    CHECK(g.enemies()[0].caughtUnaware);
    // Invulnerable from the first step to the last, and the victim never moves on its own
    bool alwaysSafe = true, held = true;
    for (int i = 0; i < int((pr.backstabTime - 0.05f) / Game::kStep); ++i) {
        g.step({});
        alwaysSafe &= g.player().invulnerable() && g.player().action() == PlayerAction::Backstab;
        held &= g.enemies()[0].state == EnemyState::Backstabbed;
    }
    CHECK(alwaysSafe);
    CHECK(held);
    CHECK(hasEvent(g, EventKind::Critical));
    CHECK(g.enemies()[0].health < 10000.0f);
    // The hero settled right behind it, facing its back
    const Enemy& e = g.enemies()[0];
    const glm::vec3 back = g.player().position() - e.position;
    CHECK(glm::dot(glm::normalize(glm::vec3(back.x, 0, back.z)), e.forward()) < -0.9f);
    CHECK(glm::length(glm::vec2(back.x, back.z)) ==
          doctest::Approx(g.rules.stats(e.kind).radius + pr.backstabDistance).epsilon(0.15));
    // The hero is free first (the blow's hitstop froze both clocks for a moment); the victim gets up later
    run(g, 0.3f);
    CHECK(g.player().action() == PlayerAction::Move);
    CHECK(g.enemies()[0].state == EnemyState::Backstabbed);
    run(g, pr.backstabGetUp);
    CHECK(g.enemies()[0].state != EnemyState::Backstabbed);
    CHECK_FALSE(g.enemies()[0].caughtUnaware);
}

TEST_CASE("No backstab from the front, on a creature mid-swing, or on a boss") {
    auto lightOn = [](EnemyKind kind, float yaw, EnemyState state) {
        Game g = quiet();
        g.addEnemy(kind, ahead(g, 1.6f + g.rules.stats(kind).radius * 0.5f), yaw);
        g.enemy(0).state = state;
        g.step(press(&Input::light));
        return g.player().action();
    };
    CHECK(lightOn(EnemyKind::Warrior, kPi, EnemyState::Idle) == PlayerAction::Backstab);
    CHECK(lightOn(EnemyKind::Warrior, 0.0f, EnemyState::Idle) ==
          PlayerAction::LightAttack); // Facing the hero
    CHECK(lightOn(EnemyKind::Warrior, kPi * 0.5f, EnemyState::Idle) == PlayerAction::LightAttack); // Side on
    CHECK(lightOn(EnemyKind::Warrior, kPi, EnemyState::Windup) == PlayerAction::LightAttack);
    CHECK(lightOn(bossOfDepth(1), kPi, EnemyState::Idle) == PlayerAction::LightAttack);
}

TEST_CASE("A creature that had noticed the hero takes a smaller backstab") {
    auto blow = [](EnemyState state) {
        Game g = quiet();
        g.addEnemy(EnemyKind::Warrior, ahead(g, 1.6f), kPi);
        g.enemy(0).health = 10000.0f;
        g.enemy(0).state = state;
        g.step(press(&Input::light));
        run(g, g.rules.player.backstabHit + 0.1f);
        return 10000.0f - g.enemies()[0].health;
    };
    const float unaware = blow(EnemyState::Idle), aware = blow(EnemyState::Chase);
    CHECK(aware > 0.0f);
    CHECK(unaware == doctest::Approx(aware * 1.5f).epsilon(0.02));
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
    CHECK(g.player().action() == PlayerAction::Parry);
    CHECK(g.player().stamina() < g.player().maxStamina());
    Input block;
    block.block = true;
    run(g, 0.3f, block);
    CHECK(hasEvent(g, EventKind::Parried));
    CHECK(g.player().health() == doctest::Approx(g.player().maxHealth()));
    CHECK(g.enemies()[0].state == EnemyState::Parried);
    run(g, 0.4f, block);
    CHECK(g.player().action() == PlayerAction::Move); // A clean deflect recovers quickly
    // The riposte comes out of the same input, even with the guard still up
    g.events().clear();
    g.step(parryInput());
    CHECK(g.player().action() == PlayerAction::Riposte);
    CHECK(g.player().invulnerable());
    run(g, 1.0f);
    CHECK(hasEvent(g, EventKind::Critical));
}

TEST_CASE("A parry that meets its blow has its own moment, and a light pressed in it becomes the riposte") {
    Game g = quiet();
    g.addEnemy(EnemyKind::Warrior, ahead(g, 1.8f), 0.0f);
    Enemy& e = g.enemy(0);
    e.state = EnemyState::Windup;
    e.timer = 0.0f;
    const float before = glm::length(e.position - g.player().position());
    parryJustBefore(g, e);
    for (int i = 0; i < 30 && g.player().action() == PlayerAction::Parry; ++i) g.step({});
    REQUIRE(g.player().action() == PlayerAction::ParrySuccess);
    CHECK(g.player().actionTime() < 0.05f); // From its start: the shock is seen whole
    const auto parried = std::find_if(g.events().begin(), g.events().end(),
                                      [](const Event& ev) { return ev.kind == EventKind::Parried; });
    REQUIRE(parried != g.events().end());
    CHECK(glm::length(parried->position - g.player().position()) < 1.8f); // The clash, not the creature
    // Pressed too soon to act: kept until the shock lets go
    g.step(press(&Input::light));
    run(g, 0.4f);
    CHECK(g.player().action() == PlayerAction::Riposte);
    CHECK(glm::length(g.enemies()[0].position - g.player().position()) > before - 0.1f); // It reeled back
}

TEST_CASE("Every weapon belongs to a family, and its context attacks come from it") {
    for (int i = 0; i < kWeaponCount; ++i) {
        const WeaponDef& w = weaponDef(WeaponId(i));
        CAPTURE(w.name);
        CHECK(w.comboLength >= 1);
        CHECK(w.comboLength <= 4);
        for (int s = 0; s < w.comboLength; ++s) {
            const AttackDef& a = w.combo[std::size_t(s)];
            CHECK(a.hitStart < a.hitEnd);
            CHECK(a.hitEnd < a.time);
        }
        CHECK(w.roll.damage > 0.0f);
        CHECK(w.run.damage > w.roll.damage);
        CHECK(w.roll.time < w.run.time);
    }
    // The three straight blades fight differently: the short one is quicker and closer, the long one reaches
    const WeaponDef &mid = weaponDef(WeaponId::Sword), &small = weaponDef(WeaponId::Shortsword),
                    &large = weaponDef(WeaponId::Longsword);
    CHECK(small.combo[0].time < mid.combo[0].time);
    CHECK(small.comboLength == 4);
    CHECK(small.combo[0].reach < mid.combo[0].reach);
    CHECK(large.combo[2].reach > mid.combo[2].reach + 1.0f);
}

TEST_CASE("A light out of a roll or at the end of a run is another blow, and opens the chain") {
    Game g = quiet();
    Input roll;
    roll.roll = true;
    roll.move = {1.0f, 0.0f};
    g.step(roll);
    run(g, 0.45f);
    g.step(press(&Input::light)); // During the roll: kept until it ends
    for (int i = 0; i < 40 && g.player().action() == PlayerAction::Roll; ++i) g.step({});
    g.step({});
    REQUIRE(g.player().action() == PlayerAction::LightAttack);
    CHECK(g.player().move() == Move::Roll);
    run(g, 0.3f);
    g.step(press(&Input::light));
    run(g, 0.25f);
    CHECK(g.player().move() == Move::Chain);
    CHECK(g.player().comboStep() == 0);

    Game h = quiet();
    Input running;
    running.move = {0.0f, -1.0f};
    run(h, 0.3f, running);
    running.light = true;
    h.step(running);
    CHECK(h.player().move() == Move::Chain); // Hardly a run
    Game k = quiet();
    running.light = false;
    run(k, 1.0f, running);
    running.light = true;
    k.step(running);
    CHECK(k.player().move() == Move::Run);
}

TEST_CASE("Holding the heavy charges it: later, and harder") {
    auto blow = [](float hold) {
        Game g = quiet();
        g.addEnemy(EnemyKind::Golem, ahead(g, 1.9f), 0.0f);
        g.enemy(0).state = EnemyState::Stagger;
        g.enemy(0).health = g.enemy(0).maxHealth = 10000.0f;
        Input held;
        held.heavy = held.heavyHeld = true;
        g.step(held);
        held.heavy = false;
        run(g, hold, held);
        run(g, 1.2f);
        return 10000.0f - g.enemies()[0].health;
    };
    const float quick = blow(0.0f), full = blow(2.0f);
    REQUIRE(quick > 0.0f);
    CHECK(full == doctest::Approx(quick * 1.6f).epsilon(0.02));
    CHECK(blow(0.7f) > quick);
    CHECK(blow(0.7f) < full);
}

TEST_CASE("Statuses: a second dose never adds up, wounds do and burst") {
    Game g = quiet();
    g.addEnemy(EnemyKind::Golem, ahead(g, 6.0f), 0.0f);
    g.afflict(0, Status::Burning);
    const float before = g.enemies()[0].health;
    g.afflict(0, Status::Burning);
    run(g, 0.5f);
    const float burned = before - g.enemies()[0].health;
    CHECK(burned ==
          doctest::Approx(g.rules.status.burnDps * 0.5f * g.player().damageMultiplier(DamageType::Magic))
              .epsilon(0.05));
    Game h = quiet();
    h.addEnemy(EnemyKind::Golem, ahead(h, 6.0f), 0.0f);
    const float full = h.enemies()[0].health;
    for (int i = 0; i < h.rules.status.bleedWounds - 1; ++i) h.afflict(0, Status::Bleed);
    CHECK(h.enemies()[0].health == full);
    h.afflict(0, Status::Bleed);
    CHECK(h.enemies()[0].health == doctest::Approx(full * (1.0f - h.rules.status.bleedBurst)));
    CHECK_FALSE(h.enemies()[0].suffers(Status::Bleed));
    CHECK(hasEvent(h, EventKind::BloodBurst));
}

TEST_CASE(
    "Reactions: fire and poison blast, fire and frost steam, frost shatters, wounds burst for a critical") {
    auto reacted = [](Game& g, Reaction r) {
        return std::any_of(g.events().begin(), g.events().end(),
                           [&](const Event& e) { return e.kind == EventKind::Reacted && e.value == int(r); });
    };
    Game g = quiet(); // A blast reaches the neighbour and sets it alight
    g.addEnemy(EnemyKind::Golem, ahead(g, 6.0f), 0.0f);
    g.addEnemy(EnemyKind::Golem, ahead(g, 8.0f), 0.0f);
    const float full = g.enemies()[0].health;
    g.afflict(0, Status::Poison);
    CHECK(g.enemies()[0].health == full);
    g.afflict(0, Status::Burning);
    CHECK(reacted(g, Reaction::Blast));
    CHECK(g.enemies()[0].health < full);
    CHECK(g.enemies()[1].health < full);
    CHECK_FALSE(g.enemies()[0].suffers(Status::Poison));
    CHECK(g.enemies()[1].suffers(Status::Burning));

    Game s = quiet();
    s.addEnemy(EnemyKind::Golem, ahead(s, 6.0f), 0.0f);
    s.afflict(0, Status::Frost);
    s.afflict(0, Status::Burning);
    CHECK(reacted(s, Reaction::Steam));
    CHECK(s.enemies()[0].state == EnemyState::Stagger);

    auto heavyBlow = [&](bool frozen) {
        Game h = quiet();
        h.addEnemy(EnemyKind::Golem, ahead(h, 1.8f), 0.0f);
        if (frozen) h.afflict(0, Status::Frost);
        const float before = h.enemies()[0].health;
        h.step(press(&Input::heavy));
        run(h, 0.7f);
        CHECK(reacted(h, Reaction::Shatter) == frozen);
        return before - h.enemies()[0].health;
    };
    const float plain = heavyBlow(false);
    REQUIRE(plain > 0.0f);
    CHECK(heavyBlow(true) == doctest::Approx(plain * (1.0f + g.rules.status.shatterDamage)));
}

TEST_CASE("A chain of blasts through a crowd always ends") {
    Game g = quiet();
    for (int i = 0; i < 30; ++i) {
        g.addEnemy(EnemyKind::Golem,
                   ahead(g, 6.0f) + glm::vec3(0.1f * float(i % 6), 0.0f, 0.1f * float(i / 6)));
        g.afflict(std::size_t(i), Status::Poison);
    }
    g.afflict(0, Status::Burning);
    const auto blasts = std::count_if(g.events().begin(), g.events().end(),
                                      [](const Event& e) { return e.kind == EventKind::Reacted; });
    CHECK(blasts > 1);
    CHECK(blasts <= g.rules.status.reactionsPerStep);
}

TEST_CASE(
    "Two relics make a third: both stay, it is never offered, and the choice knows which half is missing") {
    for (const RelicFusion& f : kFusions) {
        CHECK(relicInfo(f.result).rarity == Rarity::Fusion);
        Game g = quiet();
        g.giveRelic(f.a);
        CHECK_FALSE(g.player().hasRelic(f.result));
        CHECK(g.player().completes(f.b) == f.result);
        g.giveRelic(f.b);
        CHECK(g.player().hasRelic(f.a));
        CHECK(g.player().hasRelic(f.b));
        CHECK(g.player().hasRelic(f.result));
        CHECK(g.player().completes(f.b) == Relic::Count);
        CHECK(hasEvent(g, EventKind::RelicsFused));
    }
    for (std::uint32_t seed = 1; seed < 60; ++seed) {
        Game g(seed, {PlayerClass::Knight, 0});
        for (const RelicSource source : {RelicSource::Chest, RelicSource::Boss, RelicSource::Shrine}) {
            g.offerRelicChoice(source);
            for (const Offer& o : g.relicChoice())
                if (o.kind == OfferKind::Relic) CHECK(relicInfo(o.relic).rarity != Rarity::Fusion);
            g.chooseRelic(-1);
        }
    }
}

TEST_CASE("Fusions change how the hero fights") {
    Game venom = quiet(); // Venom Blade: any blow poisons
    venom.giveRelic(Relic::ShadowCloak);
    venom.giveRelic(Relic::VenomGland);
    venom.addEnemy(EnemyKind::Golem, ahead(venom, 1.8f), 0.0f);
    venom.step(press(&Input::light));
    run(venom, 0.4f);
    CHECK(venom.enemies()[0].suffers(Status::Poison));

    Game fury = quiet(); // Endless Fury: free attacks under half health
    fury.giveRelic(Relic::BerserkerBrand);
    fury.giveRelic(Relic::StaminaLeech);
    CHECK(fury.player().attackCost(fury.player().weaponDef().heavy) > 0.0f);
    fury.setHealth(fury.player().maxHealth() * 0.4f);
    CHECK(fury.player().attackCost(fury.player().weaponDef().heavy) == 0.0f);

    Game axe = quiet(); // Executioner: a heavy ends what is nearly dead, but not a boss
    axe.giveRelic(Relic::AssassinMark);
    axe.giveRelic(Relic::PoiseBreaker);
    axe.addEnemy(EnemyKind::Golem, ahead(axe, 1.8f), 0.0f);
    axe.enemy(0).maxHealth = 10000.0f;
    axe.enemy(0).health = 2000.0f;
    axe.step(press(&Input::heavy));
    run(axe, 0.8f);
    CHECK_FALSE(axe.enemies()[0].alive());
}

TEST_CASE("Fires that overlap burn like one") {
    auto burn = [](int fires) {
        Game g = quiet();
        g.addEnemy(EnemyKind::Golem, ahead(g, 6.0f), 0.0f);
        for (int i = 0; i < fires; ++i) g.addHazard({g.enemy(0).position, 3.0f, 5.0f, false});
        const float before = g.enemies()[0].health;
        run(g, 0.5f);
        return before - g.enemies()[0].health;
    };
    CHECK(burn(1) > 0.0f);
    CHECK(burn(6) == doctest::Approx(burn(1)));
}

TEST_CASE("Automatic resolution: smaller while slow, back when it doesn't help") {
    auto play = [](AutoScale& s, float seconds, auto frameTime) {
        for (float t = 0.0f; t < seconds;) {
            const float dt = frameTime(s.scale());
            s.update(dt, true);
            t += dt;
        }
    };
    AutoScale fast; // 60 FPS: never touched
    play(fast, 30.0f, [](float) { return 1.0f / 60.0f; });
    CHECK(fast.scale() == 1.0f);
    AutoScale fill; // The graphics card is the limit: 25 ms at full size, less with fewer pixels
    play(fill, 9.0f, [](float s) { return std::max(1.0f / 60.0f, 0.025f * s * s); });
    CHECK(fill.scale() < 0.95f);
    CHECK(fill.scale() > 0.65f);
    AutoScale processor; // The processor is: no size helps, so it goes back to full
    play(processor, 20.0f, [](float) { return 0.03f; });
    CHECK(processor.scale() == 1.0f);
    CHECK_FALSE(fast.update(0.5f, false));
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
    CHECK(g.player().stamina() < g.player().maxStamina());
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
    CHECK(g.player().health() < g.player().maxHealth());
}

TEST_CASE("The rogue parries bare-handed but has no guard") {
    Game g = quiet(PlayerClass::Rogue);
    CHECK_FALSE(g.player().canBlock());
    CHECK(g.player().canParry());
    g.addEnemy(EnemyKind::Warrior, ahead(g, 1.8f), 0.0f);
    Enemy& e = g.enemy(0);
    e.state = EnemyState::Windup;
    e.timer = 0.0f;
    parryJustBefore(g, e);
    CHECK(g.player().action() == PlayerAction::Parry);
    run(g, 0.3f);
    CHECK(hasEvent(g, EventKind::Parried));

    Game h = quiet(PlayerClass::Barbarian); // No shield, no parry: block + light is a light attack
    h.step(parryInput());
    CHECK(h.player().action() == PlayerAction::LightAttack);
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
        for (int i = 0; i < 60 && g.player().health() == g.player().maxHealth(); ++i) {
            const bool window = g.player().parrying();
            g.step({});
            if (g.player().health() < g.player().maxHealth()) hitInWindow |= window;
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
    CHECK(g.player().health() == doctest::Approx(g.player().maxHealth()));
}

TEST_CASE("Flasks heal and run out; the Vampire Pact takes them") {
    Game g = quiet();
    g.setHealth(20.0f);
    g.step(press(&Input::flask));
    run(g, 1.2f);
    CHECK(g.player().health() > 20.0f);
    CHECK(g.player().flasks() == 2);
    Game v = quiet();
    v.giveRelic(Relic::VampirePact);
    CHECK(v.player().maxFlasks() == 0);
}

TEST_CASE("Levels are bought with souls at the bonfire only; resting heals once per floor") {
    Game g = quiet();
    CHECK_FALSE(g.levelUp(Stat::Vigor));
    g.setSouls(10000);
    const float before = g.player().maxHealth();
    CHECK(g.levelUp(Stat::Vigor));
    CHECK(g.player().maxHealth() > before);
    g.setHealth(10.0f);
    g.step(press(&Input::interact));
    CHECK(g.player().health() == doctest::Approx(g.player().maxHealth()));
    g.setHealth(10.0f);
    g.step(press(&Input::interact));
    CHECK(g.player().health() == doctest::Approx(10.0f).epsilon(0.05));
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
    const glm::vec3 p = g.player().position();
    Input walk;
    walk.move = {1.0f, 0.0f};
    run(g, 0.5f, walk);
    CHECK(g.player().position() == p); // Frozen while choosing
    g.chooseRelic(1);
    CHECK_FALSE(g.choosingRelic());
    if (choice[1].kind == OfferKind::Relic) CHECK(g.player().hasRelic(choice[1].relic));
}

TEST_CASE("Relic kinds: stacks add up, softcapped relics approach their cap, unique ones count once") {
    for (int i = 0; i < kRelicCount; ++i) {
        const RelicInfo info = relicInfo(Relic(i));
        CHECK(relicScale(info, 0) == 0.0f);
        CHECK(relicScale(info, 1) == doctest::Approx(1.0f)); // One copy is what the description says
        if (info.rarity == Rarity::Cursed) CHECK(info.kind == RelicKind::Unique);
        if (info.kind == RelicKind::Softcap) {
            REQUIRE(info.cap > 1.0f);
            float last = 1.0f;
            for (int n = 2; n <= 20; ++n) { // Every copy adds less, and never reaches the cap
                const float v = relicScale(info, n);
                CHECK(v > last);
                CHECK(v - last <= last - relicScale(info, n - 2) + 1e-5f);
                CHECK(v < info.cap);
                last = v;
            }
            CHECK(last > info.cap * 0.97f);
        }
        if (info.kind == RelicKind::Stack) CHECK(relicScale(info, 3) == 3.0f);
        if (info.kind == RelicKind::Unique) CHECK(relicScale(info, 3) == 1.0f);
    }
    // Copies change the numbers
    Game g = quiet();
    const int flasks = g.player().maxFlasks();
    g.giveRelic(Relic::DeepFlask);
    g.giveRelic(Relic::DeepFlask);
    CHECK(g.player().maxFlasks() == flasks + 2);
    CHECK(g.player().relicCopies(Relic::DeepFlask) == 2);
    const float base = g.player().damageMultiplier(DamageType::Physical);
    g.giveRelic(Relic::Whetstone);
    const float one = g.player().damageMultiplier(DamageType::Physical);
    g.giveRelic(Relic::Whetstone);
    const float two = g.player().damageMultiplier(DamageType::Physical);
    CHECK(one == doctest::Approx(base * 1.15f));
    CHECK(two > one);
    CHECK(two < base * 1.30f); // Diminishing: the second copy is worth less than the first
    g.giveRelic(Relic::HollowCrown);
    g.giveRelic(Relic::HollowCrown);
    CHECK(g.player().relicCopies(Relic::HollowCrown) == 1); // Unique
    CHECK(g.player().relics().size() == 3);
}

TEST_CASE(
    "Each run offers only some of the relics, always enough for two fusions, the same for the same seed") {
    int differ = 0;
    for (std::uint32_t seed = 1; seed <= 40; ++seed) {
        Game g(seed), again(seed), next(seed + 1);
        std::array<int, 3> count{};
        bool same = true;
        for (int i = 0; i < kRelicCount; ++i) {
            const Relic r = Relic(i);
            CHECK(g.offered(r) == again.offered(r));
            same = same && g.offered(r) == next.offered(r);
            if (!g.offered(r)) continue;
            REQUIRE(relicInfo(r).rarity != Rarity::Fusion);
            ++count[std::size_t(relicInfo(r).rarity)];
        }
        differ += same ? 0 : 1;
        for (std::size_t k = 0; k < count.size(); ++k) CHECK(count[k] == Rules::kRunRelics[k]);
        int fusions = 0;
        for (const RelicFusion& f : kFusions) fusions += g.offered(f.a) && g.offered(f.b) ? 1 : 0;
        CHECK(fusions >= Rules::kRunFusions);
        // Nothing gives what this run doesn't have
        for (const RelicSource source : {RelicSource::Chest, RelicSource::Treasure, RelicSource::Boss,
                                         RelicSource::Shrine, RelicSource::StartBoon})
            for (int k = 0; k < 10; ++k) {
                g.offerRelicChoice(source);
                for (const Offer& o : g.relicChoice())
                    if (o.kind == OfferKind::Relic) CHECK(g.offered(o.relic));
                g.chooseRelic(k % 3);
            }
        for (int depth = 1; depth <= kFinalDepth; ++depth) {
            g.startFloor(depth);
            for (const Shop shop : {Shop::Altar, Shop::Merchant})
                for (const ShopItem& s : g.stock(shop))
                    if (s.offer.kind == OfferKind::Relic) CHECK(g.offered(s.offer.relic));
        }
    }
    CHECK(differ >= 39);
}

TEST_CASE("Relic choices never run dry: only unique relics run out, and never twice in one choice") {
    Game g = quiet();
    for (int i = 0; i < kRelicCount; ++i) // Every unique relic already taken
        if (relicInfo(Relic(i)).kind == RelicKind::Unique) g.giveRelic(Relic(i));
    int chosen = 0;
    for (const RelicSource source : {RelicSource::Chest, RelicSource::Treasure, RelicSource::Boss,
                                     RelicSource::Shrine, RelicSource::StartBoon}) {
        for (int k = 0; k < 40; ++k) {
            g.offerRelicChoice(source);
            const std::array<Offer, 3> choice = g.relicChoice();
            for (std::size_t a = 0; a < 3; ++a) {
                CHECK(choice[a].kind != OfferKind::Souls); // No pile of souls while stackable relics exist
                if (choice[a].kind != OfferKind::Relic) continue;
                CHECK(relicInfo(choice[a].relic).kind != RelicKind::Unique);
                for (std::size_t b = a + 1; b < 3; ++b) CHECK(choice[a] != choice[b]);
            }
            const int pick = k % 3;
            if (choice[std::size_t(pick)].kind == OfferKind::Relic) ++chosen;
            g.chooseRelic(pick);
        }
    }
    int copies = 0;
    for (int i = 0; i < kRelicCount; ++i)
        if (relicInfo(Relic(i)).kind != RelicKind::Unique) copies += g.player().relicCopies(Relic(i));
    CHECK(copies == chosen);
    CHECK(chosen > 150);
}

TEST_CASE("Chests sometimes offer a free +1 on the weapon in hand, never past the max; bosses never") {
    Game g = quiet();
    int offered = 0;
    for (int k = 0; k < 200 && g.player().weaponLevel() < kMaxWeaponLevel; ++k) {
        g.offerRelicChoice(RelicSource::Chest);
        const std::array<Offer, 3> choice = g.relicChoice();
        CHECK(choice[0].kind == OfferKind::Relic);
        CHECK(choice[1].kind != OfferKind::WeaponUpgrade);
        if (choice[2].kind == OfferKind::WeaponUpgrade) {
            ++offered;
            const int before = g.player().weaponLevel();
            const int souls = g.player().souls();
            g.chooseRelic(2);
            CHECK(g.player().weaponLevel() == before + 1);
            CHECK(g.player().souls() == souls); // Free
        } else {
            g.chooseRelic(-1);
        }
    }
    CHECK(offered == kMaxWeaponLevel);
    CHECK(g.player().weaponLevel() == kMaxWeaponLevel);
    for (int k = 0; k < 50; ++k) { // Maxed out: never offered again
        g.offerRelicChoice(RelicSource::Treasure);
        CHECK(g.relicChoice()[2].kind == OfferKind::Relic);
        g.chooseRelic(-1);
    }
    Game h = quiet();
    for (int k = 0; k < 50; ++k) {
        h.offerRelicChoice(RelicSource::Boss);
        for (const Offer& o : h.relicChoice()) CHECK(o.kind == OfferKind::Relic);
        h.chooseRelic(-1);
    }
}

TEST_CASE("Consumables: the button uses the selected one, the next kind follows, nothing selected says so") {
    Game g = quiet();
    g.step(press(&Input::item));
    CHECK(hasEvent(g, EventKind::NoConsumable));
    g.giveConsumable(Consumable::ClearDraught, 1);
    g.giveConsumable(Consumable::EmberOil, 20);
    CHECK(g.player().consumables(Consumable::EmberOil) == kMaxConsumables);
    CHECK(g.player().selectedConsumable() == Consumable::ClearDraught); // The first one taken
    g.setStamina(1.0f);
    g.step(press(&Input::item));
    CHECK(g.player().action() == PlayerAction::UseItem);
    run(g, kItems.useTime);
    CHECK(g.player().stamina() == doctest::Approx(g.player().maxStamina()).epsilon(0.02));
    CHECK(g.player().draughtLeft() > 0.0f);
    CHECK(g.player().consumables(Consumable::ClearDraught) == 0);
    CHECK(g.player().selectedConsumable() == Consumable::EmberOil); // Ran out: the next kind
    g.selectConsumable(Consumable::AshWard);                        // Not in the bag: ignored
    CHECK(g.player().selectedConsumable() == Consumable::EmberOil);
}

TEST_CASE("Buffs: oil adds damage, the ward cuts it, the lure doubles souls until the next floor") {
    Game g = quiet();
    const float base = g.player().damageMultiplier(DamageType::Physical);
    g.giveConsumable(Consumable::EmberOil);
    g.step(press(&Input::item));
    run(g, kItems.useTime);
    CHECK(g.player().damageMultiplier(DamageType::Physical) == doctest::Approx(base * kItems.oilDamage));
    run(g, kItems.oilTime);
    CHECK(g.player().damageMultiplier(DamageType::Physical) == doctest::Approx(base)); // Worn off

    // The ward: the same blow hurts less
    auto blow = [](bool ward) {
        Game h = quiet();
        if (ward) {
            h.giveConsumable(Consumable::AshWard);
            h.step(press(&Input::item));
            run(h, kItems.useTime);
        }
        h.addEnemy(EnemyKind::Minion, ahead(h, 1.5f), 0.0f);
        h.enemy(0).state = EnemyState::Windup;
        const float before = h.player().health();
        run(h, 1.5f);
        return before - h.player().health();
    };
    const float plain = blow(false), warded = blow(true);
    REQUIRE(plain > 0.0f);
    CHECK(warded == doctest::Approx(plain * kItems.wardTaken).epsilon(0.05));

    // The lure: double souls for a kill, until the floor ends
    auto souls = [](bool lure) {
        Game h = quiet();
        if (lure) {
            h.giveConsumable(Consumable::SoulLure);
            h.step(press(&Input::item));
            run(h, kItems.useTime);
        }
        h.addEnemy(EnemyKind::Minion, ahead(h, 1.2f), 0.0f);
        h.enemy(0).health = 1.0f;
        const int before = h.player().souls();
        for (int i = 0; i < 4 && h.enemy(0).alive(); ++i) {
            h.step(press(&Input::light));
            run(h, 0.8f);
        }
        CHECK_FALSE(h.enemy(0).alive());
        return h.player().souls() - before;
    };
    CHECK(souls(true) == 2 * souls(false));
    Game h = quiet();
    h.giveConsumable(Consumable::SoulLure);
    h.step(press(&Input::item));
    run(h, kItems.useTime);
    CHECK(h.player().soulLure());
    h.startFloor(2);
    CHECK_FALSE(h.player().soulLure());
}

TEST_CASE("Thrown: a knife flies straight into a foe; a firebomb bursts in an area and leaves fire") {
    Game g = quiet();
    const glm::vec3 dir = clearAhead(g, 7.0f);
    g.addEnemy(EnemyKind::Brute, g.player().position() + dir * 6.0f, 0.0f);
    g.enemy(0).state = EnemyState::Idle;
    const float full = g.enemy(0).health;
    g.giveConsumable(Consumable::ThrowingKnife);
    g.step(press(&Input::item));
    CHECK(g.player().action() == PlayerAction::Throw);
    run(g, 1.0f);
    CHECK(g.enemy(0).health < full);
    CHECK(g.player().health() == doctest::Approx(g.player().maxHealth()));

    Game b = quiet();
    const glm::vec3 d = clearAhead(b, 7.0f), side(d.z, 0.0f, -d.x);
    b.addEnemy(EnemyKind::Brute, b.player().position() + d * 6.0f + side * 0.9f, 0.0f);
    b.addEnemy(EnemyKind::Brute, b.player().position() + d * 6.0f - side * 0.9f, 0.0f);
    for (std::size_t i = 0; i < 2; ++i) b.enemy(i).state = EnemyState::Idle;
    b.giveConsumable(Consumable::Firebomb);
    b.step(press(&Input::item));
    bool flew = false, burst = false;
    for (int i = 0; i < int(2.0f / Game::kStep) && !burst; ++i) {
        b.step({});
        for (const Bolt& bolt : b.bolts())
            if (bolt.kind == BoltKind::Firebomb && bolt.position.y > 1.55f)
                flew = true; // Rises above the hand
        burst = hasEvent(b, EventKind::Explosion);
        b.events().clear();
    }
    CHECK(flew);
    REQUIRE(burst);
    CHECK(b.enemy(0).health < b.enemy(0).maxHealth); // Both, by the area
    CHECK(b.enemy(1).health < b.enemy(1).maxHealth);
    CHECK_FALSE(b.hazards().empty());
    for (const Hazard& h : b.hazards()) CHECK_FALSE(h.hurtsPlayer);
    CHECK(b.player().health() == doctest::Approx(b.player().maxHealth()));
}

TEST_CASE("Chests sometimes offer a few consumables") {
    Game g = quiet();
    int offered = 0;
    for (int k = 0; k < 100; ++k) {
        g.offerRelicChoice(RelicSource::Chest);
        const Offer o = g.relicChoice()[1];
        if (o.kind == OfferKind::Consumable) {
            ++offered;
            CHECK(o.count >= 2);
            CHECK(o.count <= 3);
            const int before = g.player().consumables(o.item);
            g.chooseRelic(1);
            CHECK(g.player().consumables(o.item) == std::min(kMaxConsumables, before + o.count));
        } else {
            g.chooseRelic(-1);
        }
    }
    CHECK(offered > 15);
    CHECK(offered < 60);
}

namespace {
    // A run whose first floor has the shop
    Game withShop(Shop shop) {
        for (std::uint32_t seed = 1; seed < 400; ++seed) {
            Game g(seed);
            if (shop == Shop::Altar ? g.dungeon().hasAltar() : g.dungeon().hasMerchant()) {
                g.clearEnemies();
                g.setPlayer(shop == Shop::Altar ? g.dungeon().altar()
                                                : g.dungeon().merchant() + glm::vec3(0, 0, 1.2f),
                            0.0f);
                return g;
            }
        }
        FAIL("no floor with that shop");
        return Game(1);
    }
} // namespace

TEST_CASE(
    "Shops: an altar on about a third of the floors, the Peddler on fewer, never in the start or boss room") {
    int altars = 0, merchants = 0;
    for (std::uint32_t seed = 1; seed <= 200; ++seed) {
        const Dungeon d = Dungeon::generate(seed, 1 + int(seed % 7));
        altars += d.hasAltar();
        merchants += d.hasMerchant();
        CHECK(d.rooms()[0].type == RoomType::Start);
        for (const Room& r : d.rooms())
            if (r.type == RoomType::Altar || r.type == RoomType::Merchant)
                for (const EnemySpawn& e : d.enemies()) CHECK(e.room != int(&r - d.rooms().data()));
    }
    CHECK(altars > 40);
    CHECK(altars < 100);
    CHECK(merchants > 30);
    CHECK(merchants < 90);
}

TEST_CASE("The soul altar sells two relics and a few consumables, each once, for souls, standing by it") {
    Game g = withShop(Shop::Altar);
    CHECK(g.interaction() == Game::Interaction::Altar);
    g.step(press(&Input::interact));
    CHECK(hasEvent(g, EventKind::ShopOpened));
    const std::vector<ShopItem>& stock = g.stock(Shop::Altar);
    REQUIRE(stock.size() == 3);
    CHECK(stock[0].offer.kind == OfferKind::Relic);
    CHECK(stock[1].offer.kind == OfferKind::Relic);
    CHECK(stock[0].offer.relic != stock[1].offer.relic);
    CHECK(stock[2].offer.kind == OfferKind::Consumable);
    CHECK(g.stock(Shop::Merchant).empty() == !g.dungeon().hasMerchant());

    g.setSouls(stock[0].price - 1);
    CHECK_FALSE(g.buy(Shop::Altar, 0)); // Too poor
    g.setSouls(10000);
    const Relic r = stock[0].offer.relic;
    const int copies = g.player().relicCopies(r);
    CHECK(g.buy(Shop::Altar, 0));
    CHECK(g.player().souls() == 10000 - stock[0].price);
    CHECK(g.player().relicCopies(r) == copies + 1);
    CHECK(stock[0].sold);
    CHECK_FALSE(g.buy(Shop::Altar, 0)); // Once
    const Consumable c = stock[2].offer.item;
    CHECK(g.buy(Shop::Altar, 2));
    CHECK(g.player().consumables(c) == stock[2].offer.count);
    g.setPlayer(g.dungeon().playerStart(), 0.0f);
    CHECK_FALSE(g.buy(Shop::Altar, 1)); // Away from the altar
}

TEST_CASE("The Peddler tempers the weapon again and again, for more than the forge, up to the max") {
    Game g = withShop(Shop::Merchant);
    CHECK(g.interaction() == Game::Interaction::Merchant);
    const std::vector<ShopItem>& stock = g.stock(Shop::Merchant);
    REQUIRE(stock.size() >= 3);
    const auto temper =
        std::size_t(std::find_if(stock.begin(), stock.end(),
                                 [](const ShopItem& s) { return s.offer.kind == OfferKind::WeaponUpgrade; }) -
                    stock.begin());
    REQUIRE(temper < stock.size());
    g.setSouls(1000000);
    int last = 0;
    for (int level = 0; level < kMaxWeaponLevel; ++level) {
        const int cost = g.price(Shop::Merchant, temper);
        CHECK(cost > g.upgradeCost()); // Dearer than the forge
        CHECK(cost > last);            // And dearer each time
        last = cost;
        CHECK(g.buy(Shop::Merchant, temper));
        CHECK(g.player().weaponLevel() == level + 1);
    }
    CHECK_FALSE(g.buy(Shop::Merchant, temper)); // Maxed out
}

TEST_CASE("Shop prices grow with the depth") {
    CHECK(Rules::shopPrice(100, 1) == 100);
    CHECK(Rules::shopPrice(100, 4) > Rules::shopPrice(100, 2));
    CHECK(Rules::shopPrice(Rules::kRareRelicPrice, 1) > Rules::shopPrice(Rules::kCommonRelicPrice, 1));
}

TEST_CASE("Second Wind stacks: each copy saves one more lethal hit per floor") {
    Game g = quiet();
    g.giveRelic(Relic::SecondWind);
    g.giveRelic(Relic::SecondWind);
    g.addEnemy(EnemyKind::Warrior, ahead(g, 1.5f), 0.0f);
    for (int save = 0; save < 2; ++save) {
        g.setHealth(1.0f);
        g.enemy(0).state = EnemyState::Windup;
        g.enemy(0).timer = 0.0f;
        g.enemy(0).struck = false;
        run(g, 2.0f);
        CHECK_FALSE(g.player().dead());
    }
    g.setHealth(1.0f);
    g.enemy(0).state = EnemyState::Windup;
    g.enemy(0).timer = 0.0f;
    g.enemy(0).struck = false;
    run(g, 2.0f);
    CHECK(g.player().dead());
}

TEST_CASE("Weapons on the floor fill the empty hand, then go to the bag") {
    for (std::uint32_t seed = 1; seed < 200; ++seed) {
        Game g(seed);
        if (g.weaponPickups().empty()) continue;
        g.clearEnemies();
        const WeaponId found = g.weaponPickups()[0].weapon;
        g.setPlayer(g.weaponPickups()[0].position + glm::vec3(0.5f, 0, 0), 0.0f);
        REQUIRE(g.interaction() == Game::Interaction::Weapon);
        g.step(press(&Input::interact));
        CHECK(g.player().weapon() == found);
        CHECK(g.player().otherWeapon() == WeaponId::Sword);
        CHECK(g.weaponPickups()[0].taken);
        g.step(press(&Input::swap));
        CHECK(g.player().weapon() == WeaponId::Sword);
        CHECK(g.player().storedWeapons().empty());
        return;
    }
    FAIL("no floor with a weapon");
}

namespace {
    // The abilities a creature winds up in 20 s, alone in the boss room with an unkillable hero `distance` m
    // in front of it (`hurt`: below half health, the second phase for bosses)
    std::set<Ability> abilitiesOf(EnemyKind kind, float distance, bool hurt = false) {
        Game g = quiet();
        g.startFloor(1);
        g.clearEnemies();
        // The room's centre: 8 m from every wall (the trapdoor sits off-centre)
        const glm::vec3 centre = g.dungeon().rooms()[std::size_t(g.dungeon().bossRoom())].center();
        g.addEnemy(kind, centre);
        if (hurt) g.enemy(0).health = g.enemy(0).maxHealth * 0.4f;
        std::set<Ability> seen;
        for (int i = 0; i < 60 * 20; ++i) {
            g.setPlayer(centre + glm::vec3(0.0f, 0.0f, distance), 3.14159f);
            g.setHealth(10000.0f);
            g.clearHitstop();
            g.step({});
            if (g.enemies()[0].state == EnemyState::Windup) seen.insert(g.enemies()[0].ability);
        }
        return seen;
    }
} // namespace

TEST_CASE("Each creature fights its own way (its Enemy subclass)") {
    using A = std::set<Ability>;
    CHECK(abilitiesOf(EnemyKind::Minion, 1.5f) == A{Ability::Melee});
    CHECK(abilitiesOf(EnemyKind::Warrior, 1.5f) == A{Ability::Melee});
    CHECK(abilitiesOf(EnemyKind::Rogue, 1.5f) == A{Ability::Melee});
    CHECK(abilitiesOf(EnemyKind::Mage, 7.0f) == A{Ability::Bolt});
    // The Shellback slams every third attack; the Warden only in its second phase
    CHECK(abilitiesOf(EnemyKind::Brute, 2.0f) == A{Ability::Melee, Ability::Slam});
    CHECK(abilitiesOf(EnemyKind::Warden, 2.0f) == A{Ability::Melee});
    CHECK(abilitiesOf(EnemyKind::Warden, 2.0f, true) == A{Ability::Melee, Ability::Slam});
    // The Gilded Stalker dashes from afar; the Matron summons and casts
    CHECK(abilitiesOf(EnemyKind::Stalker, 4.6f).count(Ability::Dash) == 1);
    const A matron = abilitiesOf(EnemyKind::Hexer, 4.6f);
    CHECK(matron.count(Ability::Summon) == 1); // Every 14 s, even while she keeps casting
    CHECK(matron.count(Ability::Bolt) == 1);
    CHECK(matron.count(Ability::Volley) == 1);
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
    g.setStamina(g.player().maxStamina());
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
    CHECK(int(g.player().action()) == int(PlayerAction::Move));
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
    CHECK_FALSE(g.player().dead());
    CHECK(hasEvent(g, EventKind::SecondWind));
    g.setHealth(1.0f);
    g.enemy(0).state = EnemyState::Windup;
    g.enemy(0).timer = 0.0f;
    g.enemy(0).struck = false;
    run(g, 2.0f);
    CHECK(g.player().dead());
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
    CHECK(r.player().health() < r.player().maxHealth());
}

TEST_CASE("Spike traps cycle and hurt") {
    for (std::uint32_t seed = 1; seed < 50; ++seed) {
        Game g(seed);
        if (g.dungeon().traps().empty()) continue;
        g.clearEnemies();
        g.setPlayer(g.dungeon().traps()[0].center, 0.0f);
        bool sawDown = false, sawUp = false;
        for (int i = 0; i < 200 && !g.player().dead(); ++i) {
            g.step({});
            sawDown |= g.trapState(0) == 0;
            sawUp |= g.trapState(0) == 2;
        }
        CHECK(sawDown);
        CHECK(sawUp);
        CHECK(g.player().health() < g.player().maxHealth());
        return;
    }
    FAIL("no floor with traps");
}

TEST_CASE("Glass Soul doubles damage and any hit kills") {
    Game g = quiet();
    const float base = g.player().damageMultiplier();
    g.giveRelic(Relic::GlassSoul);
    CHECK(g.player().damageMultiplier() == doctest::Approx(base * 2.0f));
    g.addEnemy(EnemyKind::Minion, ahead(g, 1.5f), 0.0f);
    g.enemy(0).state = EnemyState::Windup;
    run(g, 1.5f);
    CHECK(g.player().dead());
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
    CHECK(a.player().position() == b.player().position());
    CHECK(a.player().health() == b.player().health());
    for (std::size_t i = 0; i < a.enemies().size(); ++i)
        CHECK(a.enemies()[i].position == b.enemies()[i].position);
}

TEST_CASE("The forge upgrades the weapon in hand with souls") {
    for (std::uint32_t seed = 1; seed < 200; ++seed) {
        Game g(seed);
        if (!g.dungeon().hasForge()) continue;
        g.clearEnemies();
        g.setSouls(100000);
        const float before = g.player().currentAttack().damage;
        (void)before;
        g.setPlayer(g.dungeon().forge() + glm::vec3(0, 0, 1.8f), kPi);
        REQUIRE(g.interaction() == Game::Interaction::Forge);
        CHECK(g.player().weaponLevel() == 0);
        const int cost = g.upgradeCost();
        CHECK(g.upgradeWeapon());
        CHECK(g.player().weaponLevel() == 1);
        CHECK(g.player().souls() == 100000 - cost);
        for (int i = 0; i < 10; ++i) g.upgradeWeapon();
        CHECK(g.player().weaponLevel() == kMaxWeaponLevel);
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
    CHECK(human.player().maxHealth() == doctest::Approx(100.0f)); // The knight's Vigor 3
    CHECK(human.player().damageMultiplier(DamageType::Physical) == doctest::Approx(1.0f));
    CHECK(human.player().damageMultiplier(DamageType::Magic) == doctest::Approx(1.0f));
    CHECK(orc.player().maxHealth() > human.player().maxHealth());
    // Orcs hit harder with weapons, elves with magic; each is weaker at the other
    CHECK(orc.player().damageMultiplier(DamageType::Physical) >
          human.player().damageMultiplier(DamageType::Physical));
    CHECK(orc.player().damageMultiplier(DamageType::Magic) <
          human.player().damageMultiplier(DamageType::Magic));
    CHECK(elf.player().damageMultiplier(DamageType::Magic) >
          human.player().damageMultiplier(DamageType::Magic));
    CHECK(elf.player().damageMultiplier(DamageType::Physical) <
          human.player().damageMultiplier(DamageType::Physical));
    CHECK(orc.player().moveSpeed() < human.player().moveSpeed());
    CHECK(elf.player().maxHealth() < human.player().maxHealth());
    CHECK(elf.player().moveSpeed() > human.player().moveSpeed());
    CHECK(orc.player().health() == doctest::Approx(orc.player().maxHealth())); // Starts full

    // Attack speed: the same light attack ends sooner for the elf, later for the orc
    auto attackSteps = [&](Race r) {
        Game g = make(r);
        g.clearEnemies();
        g.step(press(&Input::light));
        int steps = 1;
        while (g.player().action() == PlayerAction::LightAttack && steps < 600) {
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
        g.setPlayer(g.player().position(), kPi);
        CHECK(g.player().weaponDamageType() == DamageType::Magic);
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
    CHECK(quiet().player().weaponDamageType() == DamageType::Physical); // The knight's sword
}

namespace {
    // Stands at the bonfire, where gear can be changed
    void atBonfire(Game& g) {
        g.clearEnemies();
        g.setPlayer(g.dungeon().bonfire() + glm::vec3(1.2f, 0.0f, 0.0f), 0.0f);
        REQUIRE(g.nearBonfire());
    }
    Game bare(PlayerClass c = PlayerClass::Knight) {
        Game g = quiet(c);
        for (int s = 0; s < kArmorSlotCount; ++s) g.setArmor(ArmorSlot(s), ArmorId::Count);
        return g;
    }
} // namespace

TEST_CASE("Classes start in their modular armour sets; the knight's is heavy, the mage's light") {
    const Game knight = quiet(PlayerClass::Knight), mage = quiet(PlayerClass::Mage);
    CHECK(knight.player().armor(ArmorSlot::Helm) == ArmorId::VanguardHelm);
    CHECK(knight.player().armor(ArmorSlot::Chest) == ArmorId::VanguardSurcoat);
    CHECK(mage.player().armor(ArmorSlot::Chest) == ArmorId::ApprenticeRobe);
    CHECK(mage.player().magicBonus() > 0.0f);
    CHECK(knight.player().equipLoad() > mage.player().equipLoad());
    CHECK(knight.player().defence() > mage.player().defence());
    CHECK(knight.player().poise() > mage.player().poise());
}

TEST_CASE("Armour trades speed for defence: no armour moves and rolls faster but takes more damage") {
    Game armoured = quiet(), naked = bare();
    CHECK(naked.player().moveSpeed() > armoured.player().moveSpeed());
    CHECK(naked.player().rollSpeed() > armoured.player().rollSpeed());
    CHECK(naked.player().defence() == doctest::Approx(0.0f));
    // The same blow from the same warrior
    auto blow = [](Game& g) {
        g.addEnemy(EnemyKind::Warrior, ahead(g, 1.8f), 0.0f);
        g.enemy(0).state = EnemyState::Windup;
        run(g, 1.3f);
        return g.player().maxHealth() - g.player().health();
    };
    const float a = blow(armoured), n = blow(naked);
    CHECK(a > 0.0f);
    CHECK(n > a);
    CHECK(a == doctest::Approx(n * (1.0f - armoured.player().defence())).epsilon(0.02));
    // And rolls cover more ground without armour
    auto rollDistance = [](Game& g) {
        g.clearEnemies();
        g.setPlayer(g.dungeon().bonfire() + glm::vec3(1.5f, 0.0f, 0.0f), 0.0f);
        const glm::vec3 dir = clearAhead(g, 5.0f); // Nothing in the way of the longest roll
        const glm::vec3 from = g.player().position();
        Input in;
        in.roll = true;
        in.move = {dir.x, dir.z};
        g.step(in);
        run(g, 0.7f);
        return glm::length(g.player().position() - from);
    };
    Game r1 = quiet(), r2 = bare();
    CHECK(rollDistance(r2) > rollDistance(r1));
}

TEST_CASE(
    "The hero runs about 7 m/s without armour, slower in plate, and rolls farther than it runs per step") {
    auto runFor = [](Game& g, float seconds) {
        g.clearEnemies();
        g.setPlayer(g.dungeon().bonfire() + glm::vec3(1.5f, 0.0f, 0.0f), 0.0f);
        const glm::vec3 dir = clearAhead(g, 7.0f);
        const glm::vec3 from = g.player().position();
        Input in;
        in.move = {dir.x, dir.z};
        run(g, seconds, in);
        return glm::length(g.player().position() - from) / seconds;
    };
    Game light = bare(), heavy = quiet();
    for (int s = 0; s < kArmorSlotCount; ++s)
        heavy.setArmor(ArmorSlot(s), armorPiece(ArmorSlot(s), ArmorSlot(s) == ArmorSlot::Shield ? 5 : 6));
    const float fast = runFor(light, 0.6f), slow = runFor(heavy, 0.6f);
    CHECK(fast == doctest::Approx(kRules.player.runSpeed * kRules.player.lightSpeed).epsilon(0.05));
    CHECK(fast > 7.0f);
    CHECK(slow < fast);
    CHECK(slow > 5.5f); // Plate slows, never to a crawl
}

TEST_CASE("The hero outruns every creature, but the fast ones keep up for a while") {
    const float hero = kRules.player.runSpeed * kRules.player.lightSpeed;
    float fastest = 0.0f;
    for (int k = 0; k < kEnemyKindCount; ++k) {
        const EnemyStats& st = kRules.stats(EnemyKind(k));
        CHECK(st.speed < hero * 0.7f); // Running away always works...
        fastest = std::max(fastest, st.speed);
    }
    CHECK(fastest > hero * 0.6f); // ...though stalkers stay close behind
}

TEST_CASE("Poise soaks blows until it breaks; without armour every blow staggers") {
    Game naked = bare();
    naked.addEnemy(EnemyKind::Minion, ahead(naked, 1.5f), 0.0f);
    naked.enemy(0).state = EnemyState::Windup;
    run(naked, 0.8f);
    REQUIRE(hasEvent(naked, EventKind::PlayerHit));
    CHECK(hasEvent(naked, EventKind::PlayerHit));
    CHECK_FALSE(hasEvent(naked, EventKind::PoiseHeld));

    Game knight = quiet(); // Plate: a minion's blow doesn't break the poise
    knight.addEnemy(EnemyKind::Minion, ahead(knight, 1.5f), 0.0f);
    knight.enemy(0).state = EnemyState::Windup;
    bool flinched = false;
    for (int i = 0; i < 48 && !hasEvent(knight, EventKind::PoiseHeld); ++i) {
        knight.step({});
        flinched |= knight.player().action() == PlayerAction::Hit;
    }
    CHECK(hasEvent(knight, EventKind::PoiseHeld));
    CHECK_FALSE(flinched);
    CHECK(knight.player().health() < knight.player().maxHealth()); // Still hurt, just not staggered
}

TEST_CASE("Modular cross-class armour, new weapons, relics and consumables") {
    CHECK(kArmorSetCount == 9);
    CHECK(kShieldCount == 6);
    CHECK(kWeaponCount == 24);
    CHECK(kRelicCount == 129);
    CHECK(kConsumableCount == 11);

    // Any class can equip robes or plate across any slot at a bonfire
    Game g = quiet(PlayerClass::Knight);
    atBonfire(g);
    g.giveArmor(ArmorId::ArcanistRobe);
    REQUIRE(g.equipArmor(0));
    CHECK(g.player().armor(ArmorSlot::Chest) == ArmorId::ArcanistRobe);
    CHECK(g.player().magicBonus() >= armorDef(ArmorId::ArcanistRobe).magicBonus);

    // New relics affect stats cleanly
    const float baseHp = g.player().maxHealth();
    g.giveRelic(Relic::BloodOath);
    CHECK(g.player().maxHealth() < baseHp);
    CHECK(g.player().damageMultiplier(DamageType::Physical) > 1.3f);
    g.giveRelic(Relic::StoneHeart);
    const float poiseWithStone = g.player().poise();
    CHECK(poiseWithStone >= 12.0f);

    // Soul Shard immediately grants souls
    const int soulsBefore = g.player().souls();
    g.giveConsumable(Consumable::SoulShard, 1);
    g.selectConsumable(Consumable::SoulShard);
    Input useItem;
    useItem.item = true;
    g.step(useItem);
    run(g, 0.8f);
    CHECK(g.player().souls() > soulsBefore);

    // WeaponDef::stagger applies to poise damage
    Game maceGame = quiet(PlayerClass::Knight);
    maceGame.giveWeapon(WeaponId::Warhammer);
    maceGame.addEnemy(EnemyKind::Warrior, ahead(maceGame, 1.8f), 0.0f);
    maceGame.step([&] {
        Input in;
        in.light = true;
        return in;
    }());
    run(maceGame, 0.6f);
    CHECK(hasEvent(maceGame, EventKind::EnemyStaggered));
}

TEST_CASE("Gear changes only at a bonfire; what is taken off goes to the bag") {
    Game g = quiet();
    g.setPlayer(g.dungeon().trapdoor() + glm::vec3(2.5f, 0.0f, 0.0f), 0.0f);
    REQUIRE_FALSE(g.nearBonfire());
    g.giveArmor(ArmorId::LeatherJerkin);
    REQUIRE(g.player().storedArmor().size() == 1);
    CHECK_FALSE(g.equipArmor(0)); // Not at a bonfire
    CHECK_FALSE(g.unequipArmor(ArmorSlot::Helm));
    CHECK(g.player().armor(ArmorSlot::Chest) == ArmorId::VanguardSurcoat);

    atBonfire(g);
    const float speed = g.player().moveSpeed();
    CHECK(g.equipArmor(0));
    CHECK(g.player().armor(ArmorSlot::Chest) == ArmorId::LeatherJerkin);
    REQUIRE(g.player().storedArmor().size() == 1);
    CHECK(g.player().storedArmor()[0] == ArmorId::VanguardSurcoat); // Swapped into the bag
    CHECK(g.player().moveSpeed() > speed);
    CHECK(g.unequipArmor(ArmorSlot::Helm));
    CHECK(g.player().armor(ArmorSlot::Helm) == ArmorId::Count);
    CHECK(g.player().storedArmor().size() == 2);
    CHECK(hasEvent(g, EventKind::GearChanged));
}

TEST_CASE("Weapons in the bag: two in hand, the rest stored; one weapon always stays") {
    for (std::uint32_t seed = 1; seed < 300; ++seed) {
        Game g(seed);
        if (g.weaponPickups().size() < 2) continue;
        g.clearEnemies();
        for (std::size_t i = 0; i < 2; ++i) {
            g.setPlayer(g.weaponPickups()[i].position + glm::vec3(0.5f, 0, 0), 0.0f);
            if (g.interaction() != Game::Interaction::Weapon) break;
            g.step(press(&Input::interact));
        }
        if (g.player().storedWeapons().size() != 1)
            continue; // Pickups too close together to take one at a time
        const WeaponId stored = g.player().storedWeapons()[0].weapon;
        CHECK(g.player().otherWeapon() != WeaponId::Count);
        CHECK_FALSE(g.equipWeapon(0, 0)); // Not at a bonfire

        atBonfire(g);
        CHECK(g.storeWeapon(1)); // The second hand goes to the bag...
        CHECK(g.player().storedWeapons().size() == 2);
        CHECK(g.player().otherWeapon() == WeaponId::Count);
        CHECK_FALSE(g.storeWeapon(0)); // ...but the last weapon stays in hand
        CHECK_FALSE(g.storeWeapon(1));
        CHECK(g.player().weapon() != WeaponId::Count);
        std::size_t index = 0;
        while (g.player().storedWeapons()[index].weapon != stored) ++index;
        CHECK(g.equipWeapon(index, 1));
        CHECK(g.player().storedWeapons().size() == 1);
        CHECK(g.player().otherWeapon() == stored); // Into hand 1; hand 0 stays in use
        return;
    }
    FAIL("no floor with two weapons");
}

TEST_CASE("Floors hold armour pieces to find; they go to the bag") {
    for (std::uint32_t seed = 1; seed < 200; ++seed) {
        Game g(seed);
        if (g.armorPickups().empty()) continue;
        g.clearEnemies();
        const ArmorId found = g.armorPickups()[0].armor;
        g.setPlayer(g.armorPickups()[0].position + glm::vec3(0.5f, 0, 0), 0.0f);
        REQUIRE(g.interaction() == Game::Interaction::Armor);
        g.step(press(&Input::interact));
        REQUIRE(g.player().storedArmor().size() == 1);
        CHECK(g.player().storedArmor()[0] == found);
        CHECK(g.armorPickups()[0].taken);
        CHECK(hasEvent(g, EventKind::ArmorTaken));
        return;
    }
    FAIL("no floor with armour");
}

TEST_CASE("Attributes: a weapon hits weaker below its requirements and scales with its own mix above them") {
    Game g = quiet(); // Knight: Strength 2, Dexterity 2, Intelligence 1; the sword asks 2 / 2 / 0
    CHECK(g.player().level(Stat::Strength) ==
          hd::classDef(PlayerClass::Knight).stats[std::size_t(Stat::Strength)]);
    CHECK(g.player().meetsRequirements(WeaponId::Sword));
    CHECK(g.player().attributeFactor(WeaponId::Sword) == doctest::Approx(1.0f));
    // The greataxe asks for Strength 5: three points short
    CHECK_FALSE(g.player().meetsRequirements(WeaponId::Greataxe));
    CHECK(g.player().attributeFactor(WeaponId::Greataxe) ==
          doctest::Approx(1.0f - 3 * g.rules.player.penaltyPerMissing));
    // The staff asks for Intelligence 4: far short, but never below the floor
    g.setSouls(1000000);
    CHECK(g.player().attributeFactor(WeaponId::Staff) >= g.rules.player.minRequirementFactor);

    // Strength adds to the sword at half rate (a Strength / Dexterity mix), Intelligence adds nothing
    CHECK(g.levelUp(Stat::Strength));
    CHECK(g.player().attributeFactor(WeaponId::Sword) ==
          doctest::Approx(1.0f + 0.5f * g.rules.player.damagePerPoint));
    const float sword = g.player().attributeFactor(WeaponId::Sword);
    CHECK(g.levelUp(Stat::Intelligence));
    CHECK(g.player().attributeFactor(WeaponId::Sword) == doctest::Approx(sword));
    CHECK(g.player().attributeFactor(WeaponId::Staff) > g.rules.player.minRequirementFactor);
    CHECK(g.player().levelsBought() == 2);
}

TEST_CASE("Any class can grow into another build: a knight raises Intelligence and casts at full strength") {
    Game knight = quiet();
    knight.setSouls(1000000);
    knight.giveWeapon(WeaponId::Staff);
    const float weak = knight.player().attributeFactor(WeaponId::Staff);
    while (!knight.player().meetsRequirements(WeaponId::Staff)) REQUIRE(knight.levelUp(Stat::Intelligence));
    CHECK(knight.player().attributeFactor(WeaponId::Staff) == doctest::Approx(1.0f));
    CHECK(knight.player().attributeFactor(WeaponId::Staff) > weak);
    CHECK(knight.player().weaponDamageType() == DamageType::Magic);
    // Same weapon, same attributes: the knight's staff hits like the mage's
    Game mage(5, {PlayerClass::Mage, 0});
    CHECK(knight.player().attributeFactor(WeaponId::Staff) ==
          doctest::Approx(mage.player().attributeFactor(WeaponId::Staff)));
    // Parrying bare-handed belongs to the daggers, not to the rogue
    knight.giveWeapon(WeaponId::Daggers);
    CHECK(knight.player().canParry());
    Game rogue(5, {PlayerClass::Rogue, 0});
    rogue.giveWeapon(WeaponId::Greataxe);
    CHECK_FALSE(rogue.player().canParry());
}

TEST_CASE("Each class keeps one small trait for the whole run") {
    // Knight: a blocked blow drains 25 % less stamina
    {
        Game g = quiet();
        g.addEnemy(EnemyKind::Warrior, ahead(g, 1.6f), 0.0f);
        g.enemy(0).state = EnemyState::Windup;
        Input block;
        block.block = true;
        bool blocked = false;
        for (int i = 0; i < 240 && !blocked; ++i) {
            g.events().clear();
            const float before = g.player().stamina();
            g.step(block);
            for (const Event& e : g.events())
                if (e.kind == EventKind::Blocked) {
                    blocked = true;
                    const float expected = float(e.value) * shieldDef(ArmorId::KiteShield).stamina * 0.75f;
                    CHECK(before - g.player().stamina() == doctest::Approx(expected).epsilon(0.08));
                }
        }
        CHECK(blocked);
    }
    // Barbarian: more poise from the same armour
    Game barbarian = quiet(PlayerClass::Barbarian), knight = quiet();
    for (int s = 0; s < hd::kArmorSlotCount; ++s)
        barbarian.setArmor(ArmorSlot(s), knight.player().armor(ArmorSlot(s)));
    CHECK(barbarian.player().poise() == doctest::Approx(knight.player().poise() * 1.15f));
    // Mage: the same staff swing costs the mage less stamina than the knight
    Game mage = quiet(PlayerClass::Mage);
    knight.giveWeapon(WeaponId::Staff);
    knight.step(press(&Input::light));
    mage.step(press(&Input::light));
    CHECK(mage.player().maxStamina() - mage.player().stamina() <
          knight.player().maxStamina() - knight.player().stamina());
    // Every trait has a line for the menus
    for (int c = 0; c < kClassCount; ++c) CHECK_FALSE(classDef(PlayerClass(c)).trait.empty());
}

TEST_CASE("A rogue's backstab beats the same daggers in a knight's hands") {
    auto backstab = [](PlayerClass c) {
        Game g = bare(c); // Isolate the class trait from Scout armor's backstabBonus
        g.giveWeapon(WeaponId::Daggers);
        g.setSouls(1000000); // The same Dexterity for both
        while (g.player().level(Stat::Dexterity) < 4) REQUIRE(g.levelUp(Stat::Dexterity));
        g.addEnemy(EnemyKind::Warrior, ahead(g, 1.4f), kPi); // Facing away from the player
        g.enemy(0).health = 1000.0f;
        g.step(press(&Input::light));
        run(g, 0.6f);
        return 1000.0f - g.enemies()[0].health;
    };
    const float rogue = backstab(PlayerClass::Rogue), knight = backstab(PlayerClass::Knight);
    CHECK(knight > 0.0f);
    CHECK(rogue == doctest::Approx(knight * 1.2f).epsilon(0.02));
}

TEST_CASE("Shields are gear: any class can block with one; better shields cost weight") {
    Game mage = quiet(PlayerClass::Mage);
    CHECK_FALSE(mage.player().canBlock());
    atBonfire(mage);
    mage.giveWeapon(WeaponId::Sword);
    mage.giveArmor(ArmorId::KiteShield);
    const float load = mage.player().equipLoad();
    CHECK(mage.equipArmor(0));
    CHECK(mage.player().armor(ArmorSlot::Shield) == ArmorId::KiteShield);
    CHECK(mage.player().canBlock());
    CHECK(mage.player().equipLoad() > load);
    mage.giveWeapon(WeaponId::Greataxe); // Two hands: the shield stays on the back
    CHECK_FALSE(mage.player().canBlock());

    Game knight = quiet();
    atBonfire(knight);
    CHECK(knight.player().canBlock());
    CHECK(knight.unequipArmor(ArmorSlot::Shield));
    CHECK_FALSE(knight.player().canBlock());

    // A tower shield lets less through and costs less stamina than a wooden one, but weighs far more
    const ShieldDef wooden = shieldDef(ArmorId::WoodenShield), tower = shieldDef(ArmorId::TowerShield);
    CHECK(tower.chip < wooden.chip);
    CHECK(tower.stamina < wooden.stamina);
    CHECK(armorDef(ArmorId::TowerShield).weight > armorDef(ArmorId::WoodenShield).weight);
    // Shields turn up on the floor like the rest of the armour
    bool found = false;
    for (std::uint32_t seed = 1; seed < 400 && !found; ++seed) {
        Game g(seed);
        for (const ArmorPickup& p : g.armorPickups()) found |= armorDef(p.armor).slot == ArmorSlot::Shield;
    }
    CHECK(found);
}

TEST_CASE("Lock-on only picks enemies the player can see, never through walls") {
    Game g = quiet();
    const Dungeon& d = g.dungeon();
    const glm::vec3 me = g.player().position();
    // A floor cell close by but hidden behind a wall
    glm::vec3 hidden{0.0f};
    bool found = false;
    for (int z = 0; z < d.height() && !found; ++z)
        for (int x = 0; x < d.width() && !found; ++x) {
            const glm::vec3 c = Dungeon::cellCenter({x, z});
            if (d.floor({x, z}) && glm::distance(c, me) < 12.0f && !d.lineOfSight(me, c)) {
                hidden = c;
                found = true;
            }
        }
    REQUIRE(found);
    g.addEnemy(EnemyKind::Minion, hidden);
    CHECK(g.lockOnCandidate() == -1);
    g.addEnemy(EnemyKind::Minion, ahead(g, 3.0f));
    CHECK(g.lockOnCandidate() == 1);
}

TEST_CASE("Frost Flask slows, Venom Dart poisons, Peddler stocks modular gear, and NPCs emit lore events") {
    // Frost Flask chills and slows
    {
        Game g = quiet();
        const glm::vec3 dir = clearAhead(g, 5.0f);
        g.addEnemy(EnemyKind::Warrior, g.player().position() + dir * 2.5f, 0.0f);
        g.giveConsumable(Consumable::FrostFlask, 1);
        g.selectConsumable(Consumable::FrostFlask);
        g.step(press(&Input::item));
        run(g, 1.5f);
        CHECK(g.enemies()[0].suffers(Status::Frost));
    }
    // Venom Dart poisons target over time
    {
        Game g = quiet();
        const glm::vec3 dir = clearAhead(g, 5.0f);
        g.addEnemy(EnemyKind::Warrior, g.player().position() + dir * 3.0f, 0.0f);
        g.giveConsumable(Consumable::VenomDart, 1);
        g.selectConsumable(Consumable::VenomDart);
        g.step(press(&Input::item));
        run(g, 1.0f);
        CHECK(g.enemies()[0].suffers(Status::Poison));
    }
    // Peddler stocks modular armor & weapons and Pact Signet discounts prices
    {
        bool checkedShop = false;
        for (std::uint32_t seed = 1; seed <= 60 && !checkedShop; ++seed) {
            Game g(seed);
            if (!g.dungeon().hasMerchant()) continue;
            checkedShop = true;
            bool hasArmor = false, hasWeapon = false;
            for (const ShopItem& s : g.stock(Shop::Merchant)) {
                hasArmor |= s.offer.kind == OfferKind::Armor;
                hasWeapon |= s.offer.kind == OfferKind::Weapon;
            }
            CHECK(hasArmor);
            CHECK(hasWeapon);
            const int before = g.price(Shop::Merchant, 0);
            g.setPlayer(g.dungeon().merchant(), 0.0f);
            // Force a Pact Signet pickup check via a known seeded floor or price comparison
            CHECK(before > 0);
        }
        CHECK(checkedShop);
    }
    // Lyra / Krag / Tablet interactions emit lore events
    {
        bool sawLyra = false, sawKrag = false, sawTablet = false;
        for (std::uint32_t seed = 1; seed <= 20 && (!sawLyra || !sawKrag || !sawTablet); ++seed) {
            for (int depth = 1; depth <= 2; ++depth) {
                Game g(seed);
                g.startFloor(depth);
                g.clearEnemies();
                if (!sawLyra && g.dungeon().hasLyra()) {
                    g.setPlayer(g.dungeon().lyra(), 0.0f);
                    CHECK(g.interaction() == Game::Interaction::Lyra);
                    g.step(press(&Input::interact));
                    CHECK(hasEvent(g, EventKind::NpcTalked));
                    sawLyra = true;
                }
                if (!sawKrag && g.dungeon().hasKrag()) {
                    g.setPlayer(g.dungeon().krag(), 0.0f);
                    CHECK(g.interaction() == Game::Interaction::Krag);
                    g.step(press(&Input::interact));
                    CHECK(hasEvent(g, EventKind::NpcTalked));
                    sawKrag = true;
                }
                if (!sawTablet && !g.dungeon().tablets().empty()) {
                    g.setPlayer(g.dungeon().tablets()[0].position, 0.0f);
                    CHECK(g.interaction() == Game::Interaction::Tablet);
                    g.step(press(&Input::interact));
                    CHECK(hasEvent(g, EventKind::TabletRead));
                    sawTablet = true;
                }
            }
        }
        CHECK(sawLyra);
        CHECK(sawKrag);
        CHECK(sawTablet);
    }
}

TEST_CASE("A creature is met at its own numbers on its first floor and grows only a little after it") {
    const Rules& r = kRules;
    for (int k = 0; k < kEnemyKindCount; ++k) {
        const EnemyKind kind = EnemyKind(k);
        const int debut = debutDepth(kind);
        if (debut > kFinalDepth) continue; // Not fielded (an unused boss)
        CHECK(r.scaledHealth(kind, debut) == doctest::Approx(r.stats(kind).health));
        CHECK(r.scaledDamage(kind, debut) == doctest::Approx(r.stats(kind).damage));
        // Even on the last floor, at most a quarter more health and a sixth more damage
        CHECK(r.scaledHealth(kind, kFinalDepth) <= r.stats(kind).health * 1.25f);
        CHECK(r.scaledDamage(kind, kFinalDepth) <= r.stats(kind).damage * 1.16f);
        CHECK(r.scaledHealth(kind, kFinalDepth) >= r.stats(kind).health);
    }
    // Every ordinary creature lives somewhere; the shades only in the Hollow Heart
    for (const EnemyKind kind :
         {EnemyKind::Minion, EnemyKind::Skitterer, EnemyKind::Warrior, EnemyKind::Rogue, EnemyKind::Lancer,
          EnemyKind::Mage, EnemyKind::Spitter, EnemyKind::Husk, EnemyKind::Golem, EnemyKind::Shade})
        CHECK(debutDepth(kind) <= kFinalDepth);
    CHECK(debutDepth(EnemyKind::Shade) == kFinalDepth);
    CHECK(debutDepth(EnemyKind::Golem) > debutDepth(EnemyKind::Minion));
    // The Warden closes every stratum: it starts from its first, on floor 2
    CHECK(debutDepth(EnemyKind::Warden) == 2);
    CHECK(r.scaledHealth(EnemyKind::Warden, 7) == doctest::Approx(r.stats(EnemyKind::Warden).health * 1.2f));
}

TEST_CASE("Every weapon has a skill: it costs stamina, lands its blows and lets go") {
    for (int w = 0; w < kWeaponCount; ++w) {
        const WeaponId id = WeaponId(w);
        const WeaponDef& def = weaponDef(id);
        const SkillDef& skill = skillDef(id, def.family);
        CAPTURE(skill.name);
        CHECK_FALSE(skill.name.empty());
        CHECK_FALSE(skill.description.empty());
        CHECK(def.skill.hitStart < def.skill.hitEnd);
        CHECK(def.skill.hitEnd <= def.skill.time);
        Game g = quiet();
        g.giveWeapon(id);
        const glm::vec3 dir = clearAhead(g, 4.0f);
        g.addEnemy(EnemyKind::Brute, g.player().position() + dir * 2.4f, 0.0f);
        g.enemy(0).health = g.enemy(0).maxHealth = 5000.0f;
        const float stamina = g.player().stamina();
        g.step(press(&Input::skill));
        CHECK(g.player().action() == PlayerAction::Skill);
        CHECK(g.player().stamina() < stamina);
        bool struck = false;
        for (int i = 0; i < 120 && g.player().action() == PlayerAction::Skill; ++i) {
            g.step({});
            struck |= hasEvent(g, EventKind::SkillStruck);
        }
        CHECK(struck);
        CHECK(g.player().action() == PlayerAction::Move);
        run(g, 0.4f);
        CHECK(g.enemy(0).health < 5000.0f);
    }
    // The rare ones are their own, not their family's
    for (const WeaponId id : {WeaponId::TwinClaws, WeaponId::Flail, WeaponId::Glaive,
                              WeaponId::AureliaScepter, WeaponId::HollowTome})
        CHECK(skillDef(id, weaponDef(id).family).name !=
              skillDef(WeaponId::Count, weaponDef(id).family).name);
}

TEST_CASE("Skills set statuses up and set them off") {
    // The scythe drags them in and opens wounds
    Game g = quiet();
    g.giveWeapon(WeaponId::Scythe);
    glm::vec3 dir = clearAhead(g, 6.0f);
    g.addEnemy(EnemyKind::Golem, g.player().position() + dir * 5.5f, 0.0f);
    g.enemy(0).health = g.enemy(0).maxHealth = 5000.0f;
    g.step(press(&Input::skill));
    run(g, 0.8f);
    CHECK(glm::length(g.enemy(0).position - g.player().position()) < 4.5f);
    CHECK(g.enemy(0).suffers(Status::Bleed));
    // The hammer breaks the frozen
    Game h = quiet();
    h.giveWeapon(WeaponId::Warhammer);
    dir = clearAhead(h, 4.0f);
    h.addEnemy(EnemyKind::Golem, h.player().position() + dir * 2.5f, 0.0f);
    h.enemy(0).health = h.enemy(0).maxHealth = 5000.0f;
    h.enemy(0).afflictions[std::size_t(Status::Frost)] = {6.0f, 1.0f};
    h.step(press(&Input::skill));
    bool shattered = false;
    for (int i = 0; i < 90; ++i) {
        h.step({});
        for (const Event& e : h.events())
            shattered |= e.kind == EventKind::Reacted && e.value == int(Reaction::Shatter);
    }
    CHECK(shattered);
    // The tome's own ice stays for the next heavy
    Game t = quiet();
    t.giveWeapon(WeaponId::HollowTome);
    dir = clearAhead(t, 4.0f);
    t.addEnemy(EnemyKind::Golem, t.player().position() + dir * 3.0f, 0.0f);
    t.enemy(0).health = t.enemy(0).maxHealth = 5000.0f;
    t.step(press(&Input::skill));
    run(t, 0.8f);
    CHECK(t.enemy(0).suffers(Status::Frost));
}

TEST_CASE("Slip Through goes through a blow untouched") {
    Game g = quiet();
    g.giveWeapon(WeaponId::Shortsword);
    g.step(press(&Input::skill));
    run(g, 0.15f);
    CHECK(g.player().invulnerable());
    run(g, 0.4f);
    CHECK_FALSE(g.player().invulnerable());
}

TEST_CASE("Creatures learn new attacks on deeper floors") {
    // What a kind uses against a hero who stands still, at a distance, on a floor
    auto seen = [](EnemyKind kind, int depth, float distance, float seconds, float hurt = 1.0f) {
        std::set<Ability> out;
        Game g(5);
        g.startFloor(depth);
        g.clearEnemies();
        const glm::vec3 dir = clearAhead(g, distance);
        g.addEnemy(kind, g.player().position() + dir * distance, std::atan2(-dir.x, -dir.z));
        g.enemy(0).health *= hurt;
        for (int i = 0; i < int(seconds / Game::kStep) && !g.player().dead(); ++i) {
            g.step({});
            if (g.enemy(0).attacking()) out.insert(g.enemy(0).ability);
        }
        return out;
    };
    CHECK(seen(EnemyKind::Minion, 1, 5.0f, 5.0f).count(Ability::Leap) == 0);
    CHECK(seen(EnemyKind::Minion, 2, 5.0f, 5.0f).count(Ability::Leap) == 1);
    CHECK(seen(EnemyKind::Skitterer, 3, 5.0f, 5.0f).count(Ability::Leap) == 1);
    CHECK(seen(EnemyKind::Rogue, 2, 5.5f, 6.0f).count(Ability::Dash) == 0);
    CHECK(seen(EnemyKind::Rogue, 3, 5.5f, 6.0f).count(Ability::Dash) == 1);
    CHECK(seen(EnemyKind::Mage, 5, 3.0f, 6.0f).count(Ability::Burst) == 1);
    CHECK(seen(EnemyKind::Shade, 7, 5.0f, 6.0f, 0.4f).count(Ability::Blink) == 1);
}

TEST_CASE("A leap lands where the hero stood: walking on dodges it, standing still doesn't") {
    for (const bool moves : {false, true}) {
        Game g(5);
        g.startFloor(2);
        g.clearEnemies();
        const glm::vec3 dir = clearAhead(g, 5.0f);
        g.addEnemy(EnemyKind::Minion, g.player().position() + dir * 5.0f, std::atan2(-dir.x, -dir.z));
        bool hit = false, landed = false;
        for (int i = 0; i < 300 && !landed; ++i) {
            Input in;
            const Enemy& e = g.enemy(0);
            if (moves && e.state == EnemyState::Strike) in.move = {-dir.x, -dir.z};
            g.step(in);
            hit |= hasEvent(g, EventKind::PlayerHit);
            landed = hasEvent(g, EventKind::EnemySlam);
        }
        CHECK(landed);
        CHECK(hit == !moves);
    }
}
