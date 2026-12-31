// The relics that are data (core/Relics.h, run/GameTriggers.cpp)
#include "game/run/Game.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <set>
#include <string>

using namespace hd;

namespace {
    // Alone in the dungeon, with nothing but what the test gives
    Game quiet(PlayerClass c = PlayerClass::Knight) {
        Game g(7, {c, 0});
        g.clearEnemies();
        return g;
    }
    void run(Game& g, float seconds) {
        for (float t = 0.0f; t < seconds; t += Game::kStep) g.step({});
    }
    glm::vec3 ahead(const Game& g, float distance) {
        return g.player().position() +
               glm::vec3(std::sin(g.player().yaw()), 0.0f, std::cos(g.player().yaw())) * distance;
    }
    // A creature that takes everything, in front of the hero
    void dummy(Game& g, float distance = 1.8f, float health = 100000.0f) {
        g.addEnemy(EnemyKind::Golem, ahead(g, distance), 0.0f);
        Enemy& e = g.enemy(int(g.enemies().size()) - 1);
        e.maxHealth = e.health = health;
    }
    Input light() {
        Input in;
        in.light = true;
        return in;
    }
    // What one light takes from a fresh creature
    float lightDamage(Game& g, float share = 1.0f) {
        g.clearEnemies();
        run(g, 1.0f); // Out of the last chain
        dummy(g);
        g.enemy(0).health *= share;
        const float before = g.enemies()[0].health;
        g.step(light());
        run(g, 0.45f);
        return before - g.enemies()[0].health;
    }
    bool has(Game& g, EventKind kind) {
        return std::any_of(g.events().begin(), g.events().end(),
                           [&](const Event& e) { return e.kind == kind; });
    }
} // namespace

TEST_CASE("Over a hundred relics, each with its own name and words; every fusion has a recipe of its own") {
    std::set<std::string_view> names, words;
    int ordinary = 0, fused = 0;
    for (int i = 0; i < kRelicCount; ++i) {
        const RelicInfo& info = relicInfo(Relic(i));
        CHECK(names.insert(info.name).second);
        CHECK(words.insert(info.description).second);
        CHECK_FALSE(info.description.empty());
        ++(info.rarity == Rarity::Fusion ? fused : ordinary);
        for (const RelicEffect& e : info.effects) {
            if (e.bonus == Bonus::Count && e.on == On::Never) continue; // Empty
            INFO(std::string(info.name));
            CHECK((e.bonus == Bonus::Count) != (e.on == On::Never)); // One or the other
            CHECK(e.amount != 0.0f);
            if (e.act == Do::Afflict && e.on != On::Never) CHECK(e.status != Status::Count);
            if (e.act == Do::AfflictNear) CHECK(e.status != Status::Count);
        }
    }
    CHECK(ordinary > 100);
    CHECK(fused == int(kFusions.size()));
    CHECK(fused > 20);
    std::set<Relic> made;
    std::set<std::pair<Relic, Relic>> recipes;
    for (const RelicFusion& f : kFusions) {
        CHECK(made.insert(f.result).second);
        CHECK(recipes.insert(std::minmax(f.a, f.b)).second);
        CHECK(relicInfo(f.a).rarity < Rarity::Cursed);
        CHECK(relicInfo(f.b).rarity < Rarity::Cursed);
    }
}

TEST_CASE("Bonuses add up with their copies and only while their condition holds") {
    Game plain = quiet();
    const float base = lightDamage(plain);
    REQUIRE(base > 0.0f);

    Game ribbon = quiet(); // Lights +15%, heavies the same
    ribbon.giveRelic(Relic::FencersRibbon);
    CHECK(lightDamage(ribbon) == doctest::Approx(base * 1.15f).epsilon(0.01));
    const AttackDef& heavy = ribbon.player().weaponDef().heavy;
    CHECK(ribbon.player().attackDamage(heavy) == doctest::Approx(plain.player().attackDamage(heavy)));
    ribbon.giveRelic(Relic::FencersRibbon);
    CHECK(ribbon.player().bonus(Bonus::Light) > 0.2f);

    Game calm = quiet(); // Only at full health
    calm.giveRelic(Relic::CalmMind);
    CHECK(calm.player().bonus(Bonus::Damage) == doctest::Approx(0.2f));
    calm.setHealth(calm.player().maxHealth() * 0.6f);
    CHECK(calm.player().bonus(Bonus::Damage) == 0.0f);

    Game vulture = quiet(); // Only to what is nearly dead
    vulture.giveRelic(Relic::VultureCharm);
    CHECK(lightDamage(vulture) == doctest::Approx(base).epsilon(0.01));
    CHECK(lightDamage(vulture, 0.4f) == doctest::Approx(base * 1.2f).epsilon(0.01));

    Game duel = quiet(); // One creature near, not two
    duel.giveRelic(Relic::DuelistsPin);
    dummy(duel, 3.0f);
    duel.step({});
    CHECK(duel.player().bonus(Bonus::Damage) == doctest::Approx(0.2f));
    dummy(duel, 4.0f);
    duel.step({});
    CHECK(duel.player().bonus(Bonus::Damage) == 0.0f);

    Game rich = quiet();
    rich.giveRelic(Relic::GildedScales);
    rich.setSouls(499);
    CHECK(rich.player().bonus(Bonus::Damage) == 0.0f);
    rich.setSouls(500);
    CHECK(rich.player().bonus(Bonus::Damage) == doctest::Approx(0.25f));
}

TEST_CASE("Relics that act: on kills, blows, drinks and new floors") {
    Game bell = quiet(); // Pyre Bell: a kill sets the others alight
    bell.giveRelic(Relic::PyreBell);
    dummy(bell, 1.8f, 1.0f);
    dummy(bell, 3.5f);
    bell.step(light());
    run(bell, 0.5f);
    REQUIRE_FALSE(bell.enemies()[0].alive());
    CHECK(bell.enemies()[1].suffers(Status::Burning));

    Game jar = quiet(); // Storm Jar: bolts that fly to the next one
    jar.giveRelic(Relic::StormJar);
    dummy(jar, 1.8f, 1.0f);
    dummy(jar, 6.0f);
    jar.step(light());
    run(jar, 1.2f);
    CHECK(jar.enemies()[1].health < jar.enemies()[1].maxHealth);

    Game resonator = quiet(); // Skill Resonator: the skill shakes what stands behind the hero too
    resonator.giveRelic(Relic::SkillResonator);
    dummy(resonator, -2.5f);
    Input skill;
    skill.skill = true;
    resonator.step(skill);
    run(resonator, 1.5f);
    CHECK(has(resonator, EventKind::Shockwave));
    CHECK(resonator.enemies()[0].health < resonator.enemies()[0].maxHealth);

    Game bandage = quiet();
    bandage.giveRelic(Relic::BandageRoll);
    bandage.setHealth(20.0f);
    dummy(bandage, 1.8f, 1.0f);
    bandage.step(light());
    run(bandage, 0.5f);
    CHECK(bandage.player().health() == doctest::Approx(24.0f));

    Game beads = quiet(); // Monk's Beads: a drink wards
    beads.giveRelic(Relic::MonksBeads);
    beads.setHealth(20.0f);
    Input drink;
    drink.flask = true;
    beads.step(drink);
    run(beads, 0.8f);
    CHECK(beads.player().wardLeft() > 3.0f);

    Game stamp = quiet(); // Pilgrim's Stamp: a new floor heals
    stamp.giveRelic(Relic::PilgrimsStamp);
    stamp.setHealth(10.0f);
    stamp.startFloor(2);
    CHECK(stamp.player().health() == doctest::Approx(10.0f + stamp.player().maxHealth() * 0.3f));
}

TEST_CASE("Relics that give and take: health and flasks follow, never past the most the hero can hold") {
    Game g = quiet();
    const float health = g.player().maxHealth();
    const int flasks = g.player().maxFlasks();
    g.giveRelic(Relic::CrackedChalice);
    CHECK(g.player().maxFlasks() == flasks + 2);
    CHECK(g.player().flasks() == flasks + 2);
    CHECK(g.player().maxHealth() == doctest::Approx(health * 0.75f));
    CHECK(g.player().health() == doctest::Approx(health * 0.75f));
    g.giveRelic(Relic::VampirePact);
    CHECK(g.player().flasks() == 0);

    Game thin = quiet(); // Paper Skin: a negative defence hurts more, and nothing goes below its floor
    thin.giveRelic(Relic::PaperSkin);
    CHECK(thin.player().moveSpeed() > quiet().player().moveSpeed() * 1.15f);
    thin.giveRelic(Relic::RestlessChain);
    CHECK(thin.player().poise() == 0.0f);
}

TEST_CASE("Every relic at once: the hero holds, and bolts that loose bolts come to an end") {
    for (const PlayerClass c : {PlayerClass::Knight, PlayerClass::Mage}) {
        Game g = quiet(c);
        for (int copies = 0; copies < 3; ++copies)
            for (int i = 0; i < kRelicCount; ++i)
                if (relicInfo(Relic(i)).rarity <= Rarity::Rare) g.giveRelic(Relic(i));
        for (const RelicFusion& f : kFusions) CHECK(g.player().hasRelic(f.result));
        for (int i = 0; i < 24; ++i) g.addEnemy(EnemyKind::Minion, ahead(g, 1.5f + 0.2f * float(i)), 0.0f);
        for (int step = 0; step < 900; ++step) {
            g.step(step % 20 == 0 ? light() : Input{});
            REQUIRE(int(g.bolts().size()) <= kRules.relics.maxBolts + 10);
            REQUIRE(std::isfinite(g.player().health()));
            REQUIRE(g.player().health() <= g.player().maxHealth() + 0.01f);
        }
        CHECK(std::none_of(g.enemies().begin(), g.enemies().end(), [](const Enemy& e) { return e.alive(); }));
    }
}
