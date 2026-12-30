// The AI every creature shares, and the factory that picks each kind's subclass
#include "game/enemies/Enemy.h"

#include "game/run/Game.h"
#include "game/core/GameMath.h"
#include "game/enemies/Enemies.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    // Builds the right subclass for a kind. A new creature: add its EnemyKind and stats (Types.h, Rules.h),
    // a file in enemies/ with its make function (declared in enemies/Enemies.h), and a case here.
    std::unique_ptr<Enemy> Enemy::create(EnemyKind kind) {
        switch (kind) {
        case EnemyKind::Minion: return enemies::makeCrawler();
        case EnemyKind::Skitterer: return enemies::makeSkitterer();
        case EnemyKind::Warrior: return enemies::makeCarapace();
        case EnemyKind::Rogue: return enemies::makeCrystalStalker();
        case EnemyKind::Lancer: return enemies::makeLancer();
        case EnemyKind::Mage: return enemies::makeEcho();
        case EnemyKind::Spitter: return enemies::makeSpitter();
        case EnemyKind::Husk: return enemies::makeHusk();
        case EnemyKind::Golem: return enemies::makeGolem();
        case EnemyKind::Shade: return enemies::makeShade();
        case EnemyKind::Brute: return enemies::makeShellback();
        case EnemyKind::Hexer: return enemies::makeEchoMatron();
        case EnemyKind::Stalker: return enemies::makeGildedStalker();
        case EnemyKind::AbyssalWeaver: return enemies::makeAbyssalWeaver();
        case EnemyKind::ForgeColossus: return enemies::makeForgeColossus();
        case EnemyKind::Warden: return enemies::makeWarden();
        case EnemyKind::Count: break;
        }
        return enemies::makeCrawler();
    }

    // Most creatures close in and swing when the player is within reach
    std::optional<Ability> Enemy::chooseAttack(const AttackContext& context) {
        if (context.distance < context.stats.attackRange) return Ability::Melee;
        return std::nullopt;
    }

    float areaOf(Ability ability, const EnemyStats& stats) {
        switch (ability) {
        case Ability::Slam: return 4.0f;
        case Ability::Spin: return stats.attackRange + 0.9f;
        case Ability::Leap: return 1.5f + stats.radius;
        default: return 0.0f;
        }
    }

    // One 60 Hz step of a creature's AI. A state machine (EnemyState):
    //   Idle -> Wander (short strolls near home) -> Notice (sees the hero, alerts its neighbours)
    //   -> Chase (follows the navmesh; ranged kinds Retreat when too close) -> Windup (the tell)
    //   -> Strike (the blow lands) -> Recover (open to punishment) -> back to Chase.
    //   Stagger / Parried interrupt it; Return walks home and heals when the hero is lost.
    // The subclass hooks decide which attack (chooseAttack), follow-up combos and summons.
    // `index` is this creature's place in Game's enemy list (events and blows refer to it).
    void Enemy::update(Game& game, std::size_t index) {
        Enemy& e = *this;
        const Rules& rules = game.rules;
        const EnemyStats& stats = rules.stats(e.kind);
        const float dt = Game::kStep;
        e.timer += dt;
        e.spikeCooldown = std::max(0.0f, e.spikeCooldown - dt);
        if (e.alive() && !game.updateAfflictions(index)) return; // It died of them
        // Ability cooldowns run all the time, not only while chasing (a caster that never stops casting
        // still gets to summon)
        e.abilityCooldown -= dt;
        e.summonCooldown -= dt;
        // Knockback from heavy blows slides the body and dies out quickly
        if (glm::length(e.knockback) > 0.05f) {
            bool grounded = true;
            game.moveCapsule(e.position, e.knockback * dt + glm::vec3(0, -0.02f, 0), stats.radius, grounded);
            e.knockback *= std::max(0.0f, 1.0f - 9.0f * dt);
        }
        // Dead: only the Volatile elite's fuse still counts down to its explosion
        if (e.state == EnemyState::Dead) {
            if (e.fuse > 0.0f) {
                e.fuse -= dt;
                if (e.fuse <= 0.0f) {
                    e.fuse = -1.0f;
                    game.explode(e.position, rules.explosionRadius,
                                 rules.explosionDamage * (1.0f + 0.1f * float(game.m_depth - 1)), true);
                }
            }
            return;
        }
        const bool boss = isBoss(e.kind);
        // Swift elites and bosses in their second phase move faster; frost halves speed
        const float speedMul = (e.is(Elite::Swift) ? 1.4f : 1.0f) * (e.phase2 ? 1.2f : 1.0f) *
                               (e.suffers(Status::Frost) ? rules.status.frostSpeed : 1.0f);
        // Bosses sleep until the gates close behind the player
        if (boss && !game.m_bossFight) {
            e.state = EnemyState::Idle;
            e.yaw =
                approachAngle(e.yaw, yawOf(game.m_dungeon.trapdoor() + glm::vec3(0, 0, 1) - e.position), dt);
            return;
        }
        // Bosses change phase at half health: faster, shorter recoveries, and some summon
        if (boss && !e.phase2 &&
            e.health < e.maxHealth * (game.descends(Descent::RestlessWardens) ? 0.75f : 0.5f)) {
            e.phase2 = true;
            game.m_events.push_back({EventKind::BossPhase, e.position, int(e.kind)});
            if (summonsOnPhaseTwo()) game.spawnSummons(e);
        }

        // Perception: a sight cone (130 degrees, sightRange metres), always aware within 3 m, and walls block
        // it. Once seen, the hero's last position is remembered for 5 s
        const glm::vec3 eye = e.position + glm::vec3(0, 1.6f * stats.scale, 0);
        mge::SightSettings sight;
        const bool hunted = game.m_player.m_curse == Curse::Hunted;
        sight.range = stats.sightRange * (hunted ? rules.risk.huntedSight : 1.0f);
        sight.fovDegrees = boss || hunted ? 360.0f : 130.0f;
        sight.closeRange = 3.0f; // Heard
        bool sees =
            !game.m_player.dead() &&
            mge::inSightCone(eye, e.forward(), game.m_player.m_position + glm::vec3(0, 1.0f, 0), sight);
        if (sees) {
            const glm::vec3 to = game.m_player.m_position + glm::vec3(0, 1.2f, 0) - eye;
            const float len = glm::length(to);
            if (len > 0.1f && game.m_dungeon.collider().raycast(mge::Ray(eye, to / len), len - 0.3f))
                sees = false;
        }
        if (boss && !game.m_player.dead()) sees = true; // The arena is small and lit
        // An ambush springs all at once, when the hero is well inside or something wakes it
        if (e.lurking) {
            const bool inside = e.room >= 0 && game.m_dungeon.rooms()[std::size_t(e.room)].containsPoint(
                                                   game.m_player.m_position, rules.ambushMargin);
            if (e.state == EnemyState::Idle && !inside)
                sees = false;
            else
                game.springAmbush(e.room);
        }
        if (sees) {
            e.lastSeen = game.m_player.m_position;
            e.memory = 5.0f;
        } else {
            e.memory = std::max(0.0f, e.memory - dt);
        }
        const float distance = flatDistance(e.position, game.m_player.m_position);
        // Burning elites leave fire behind them while they fight
        if (e.is(Elite::Burning) && e.aggressive()) {
            e.hazardTimer -= dt;
            if (e.hazardTimer <= 0.0f) {
                e.hazardTimer = 0.8f;
                game.m_hazards.push_back({e.position, 1.0f, 2.5f, true});
            }
        }
        // Walks along a navmesh path to `target` (recomputed every 0.35 s, as the hero moves)
        auto moveTowards = [&](const glm::vec3& target, float speed) {
            e.repath -= dt;
            if (e.path.empty() || e.repath <= 0.0f) {
                const mge::NavPath found = game.m_dungeon.navmesh().findPath(e.position, target);
                e.path = found.points;
                if (!e.path.empty()) e.path.erase(e.path.begin());
                e.repath = 0.35f;
            }
            if (e.path.empty()) return;
            glm::vec3 to = e.path.front() - e.position;
            to.y = 0.0f;
            if (glm::length(to) < 0.25f) {
                e.path.erase(e.path.begin());
                return;
            }
            e.yaw = approachAngle(e.yaw, yawOf(to), 8.0f * dt);
            const glm::vec3 step = glm::normalize(to) * std::min(speed * dt, glm::length(to));
            bool grounded = true;
            game.moveCapsule(e.position, step + glm::vec3(0, -0.02f, 0), stats.radius, grounded);
        };
        // Begins an attack: the wind-up (the readable tell) comes first, its length from Game::windupTime
        auto startAttack = [&](Ability chosen) {
            e.state = EnemyState::Windup;
            e.ability = chosen;
            e.timer = 0.0f;
            e.struck = false;
            ++e.attacks;
        };
        // Spots the hero: a short pause, an exclamation in the view, and nearby creatures wake up too
        auto notice = [&] {
            e.state = EnemyState::Notice;
            e.timer = 0.0f;
            e.path.clear();
            game.m_events.push_back(
                {EventKind::EnemyNoticed, e.position + glm::vec3(0, 2.4f * stats.scale, 0)});
            game.alertNear(e.position, 7.0f);
        };
        // A magic bolt from the chest toward the hero; `spread` turns it sideways (radians) for volleys
        // Acid in an arc, to land on `target`
        auto lobAcid = [&](const glm::vec3& target) {
            const glm::vec3 from =
                e.position + glm::vec3(0.0f, 1.3f * stats.scale, 0.0f) + e.forward() * 0.5f * stats.scale;
            const glm::vec3 to = target - from;
            const float horiz = std::max(0.5f, flatDistance(e.position, target));
            const float flight = std::clamp(horiz / 8.5f, 0.45f, 1.6f);
            const glm::vec3 vel(to.x / flight, (to.y + 0.5f * rules.items.gravity * flight * flight) / flight,
                                to.z / flight);
            game.m_bolts.push_back(
                {from, vel, e.damage, 3.0f, false, BoltKind::AcidBomb, Status::Count, e.kind});
        };
        auto fireBolt = [&](float spread) {
            const glm::vec3 from =
                e.position + glm::vec3(0.0f, 1.4f * stats.scale, 0.0f) + e.forward() * 0.6f * stats.scale;
            glm::vec3 dir = game.m_player.m_position + glm::vec3(0.0f, 1.1f, 0.0f) - from;
            dir = glm::length(dir) > 0.01f ? glm::normalize(dir) : e.forward();
            const glm::vec3 d(glm::cos(spread) * dir.x + glm::sin(spread) * dir.z, dir.y,
                              -glm::sin(spread) * dir.x + glm::cos(spread) * dir.z);
            game.m_bolts.push_back({from, glm::normalize(d) * rules.boltSpeed, e.damage, 3.0f, false,
                                    BoltKind::Magic, Status::Count, e.kind});
        };
        // What to do when the player is in range (bosses pick abilities)
        auto tryAttack = [&]() -> bool {
            const float behind = std::abs(wrapAngle(yawOf(game.m_player.m_position - e.position) - e.yaw));
            const auto summons = std::count_if(game.m_enemies.begin(), game.m_enemies.end(),
                                               [](const Enemy& o) { return o.summoned && o.alive(); });
            if (const std::optional<Ability> chosen =
                    chooseAttack({distance, stats, int(summons), game.lessons(), behind})) {
                startAttack(*chosen);
                return true;
            }
            return false;
        };

        switch (e.state) {
        // Standing at home; now and then it wanders a couple of metres (summons never wander)
        case EnemyState::Idle:
            if (sees) {
                notice();
                break;
            }
            if (e.timer > 2.5f + float(index % 5) * 0.7f && !e.summoned && !e.lurking) {
                const float a = float(mge::hash2i(int(index), int(e.timer * 10.0f), 3u) % 628u) * 0.01f;
                e.wanderTarget = e.home + glm::vec3(std::sin(a), 0.0f, std::cos(a)) * 2.0f;
                e.state = EnemyState::Wander;
                e.timer = 0.0f;
                e.path.clear();
            }
            break;
        case EnemyState::Wander:
            if (sees) {
                notice();
                break;
            }
            moveTowards(e.wanderTarget, stats.speed * 0.35f);
            if (flatDistance(e.position, e.wanderTarget) < 0.4f || e.timer > 4.0f || e.path.empty()) {
                e.state = EnemyState::Idle;
                e.timer = 0.0f;
            }
            break;
        // Turns to face the hero for half a second, then gives chase
        case EnemyState::Notice:
            e.yaw = approachAngle(e.yaw, yawOf(game.m_player.m_position - e.position), 6.0f * dt);
            if (e.timer >= 0.5f) {
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
            }
            break;
        // Follows the hero, or the last place it saw it; gives up when the memory runs out (bosses never do)
        case EnemyState::Chase:
            if ((e.memory <= 0.0f || game.m_player.dead()) && !boss) {
                e.state = EnemyState::Return;
                e.path.clear();
                break;
            }
            if (stats.ranged && sees && distance < (boss ? 5.0f : 4.0f) &&
                !(standsGround(game.lessons()) && distance < 3.5f)) {
                e.state = EnemyState::Retreat;
                e.timer = 0.0f;
                break;
            }
            if ((sees || boss) && tryAttack()) break;
            moveTowards(boss ? game.m_player.m_position : e.lastSeen, stats.speed * speedMul);
            break;
        // Casters back away from a hero that gets close, then try again (stops at a wall, after 1.5 s or 6.5
        // m)
        case EnemyState::Retreat: {
            const glm::vec3 away = flatDir(game.m_player.m_position, e.position);
            bool grounded = true;
            const glm::vec3 before = e.position;
            game.moveCapsule(e.position, away * stats.speed * speedMul * dt + glm::vec3(0, -0.02f, 0),
                             stats.radius, grounded);
            e.yaw = approachAngle(e.yaw, yawOf(game.m_player.m_position - e.position), 6.0f * dt);
            if (glm::length(e.position - before) < stats.speed * dt * 0.3f || distance > 6.5f ||
                e.timer > 1.5f) {
                e.state = EnemyState::Chase;
                e.timer = 0.5f;
                if (sees) tryAttack();
            }
            break;
        }
        // The tell: it keeps turning toward the hero (slowly, so rolling past it works), then the ability
        // fires. A dash locks its direction just before it goes
        case EnemyState::Windup:
            if ((e.ability != Ability::Dash && e.ability != Ability::Spin) ||
                e.timer < game.windupTime(e) - 0.15f)
                e.yaw = approachAngle(e.yaw, yawOf(game.m_player.m_position - e.position),
                                      (stats.ranged ? 6.0f : 3.5f) * dt);
            if (e.timer >= game.windupTime(e)) {
                e.state = EnemyState::Strike;
                e.timer = 0.0f;
                switch (e.ability) {
                case Ability::Bolt:
                    if (e.kind == EnemyKind::Spitter) {
                        lobAcid(game.m_player.m_position);
                    } else {
                        fireBolt(0.0f);
                    }
                    e.struck = true;
                    game.m_events.push_back(
                        {EventKind::EnemyCast, e.position + glm::vec3(0, 1.4f * stats.scale, 0)});
                    break;
                case Ability::Volley:
                    if (e.kind == EnemyKind::Spitter) { // One on the hero, one to each side
                        const glm::vec3 to = flatDir(e.position, game.m_player.m_position);
                        for (const float side : {-2.4f, 0.0f, 2.4f})
                            lobAcid(game.m_player.m_position + glm::vec3(to.z, 0.0f, -to.x) * side);
                        e.struck = true;
                        game.m_events.push_back(
                            {EventKind::EnemyCast, e.position + glm::vec3(0, 1.4f * stats.scale, 0)});
                        break;
                    }
                    for (const float s : {-0.25f, 0.0f, 0.25f}) fireBolt(s);
                    if (e.phase2)
                        for (const float s : {-0.5f, 0.5f}) fireBolt(s);
                    e.struck = true;
                    game.m_events.push_back(
                        {EventKind::EnemyCast, e.position + glm::vec3(0, 1.4f * stats.scale, 0)});
                    break;
                case Ability::Summon:
                    game.spawnSummons(e);
                    e.struck = true;
                    break;
                // Slam: an area blow 1.2 m in front, 4 m wide, that can't be blocked well (the `true` =
                // heavy)
                case Ability::Slam: {
                    const glm::vec3 center = e.position + e.forward() * 1.2f;
                    game.m_events.push_back({EventKind::EnemySlam, center, 40});
                    if (flatDistance(center, game.m_player.m_position) < 4.0f)
                        game.hitPlayer(e.damage * 1.3f, center, true, int(index));
                    e.struck = true;
                    break;
                }
                case Ability::Dash: game.m_events.push_back({EventKind::EnemyDash, e.position}); break;
                // Aims at where the hero stands now: moving on is the answer
                case Ability::Leap: {
                    const mge::NavPoint at =
                        game.m_dungeon.navmesh().findNearest(game.m_player.m_position, 2.0f);
                    e.leapFrom = e.position;
                    e.leapTo = at.valid() ? at.position : e.position;
                    if (!game.m_dungeon.lineOfSight(e.leapFrom, e.leapTo)) e.leapTo = e.position;
                    game.m_events.push_back({EventKind::EnemyLeapt, e.position});
                    break;
                }
                case Ability::Blink: {
                    const glm::vec3 back =
                        game.m_player.m_position -
                        glm::vec3(std::sin(game.m_player.m_yaw), 0.0f, std::cos(game.m_player.m_yaw)) *
                            (stats.attackRange * 0.8f);
                    const mge::NavPoint at = game.m_dungeon.navmesh().findNearest(back, 1.5f);
                    if (at.valid() && game.m_dungeon.lineOfSight(game.m_player.m_position, at.position)) {
                        game.m_events.push_back({EventKind::EnemyBlinked, e.position});
                        e.position = at.position;
                        e.yaw = yawOf(game.m_player.m_position - e.position);
                        e.path.clear();
                        game.m_events.push_back({EventKind::EnemyBlinked, e.position});
                    }
                    startAttack(stats.ranged ? Ability::Burst : Ability::Melee); // With its whole tell
                    break;
                }
                case Ability::Burst:
                    for (int k = 0; k < 8; ++k) {
                        const float around = e.yaw + float(k) * kPi * 0.25f;
                        const glm::vec3 d(std::sin(around), 0.0f, std::cos(around));
                        game.m_bolts.push_back({e.position + glm::vec3(0.0f, 1.1f, 0.0f) + d * 0.6f,
                                                d * rules.boltSpeed * 0.7f, e.damage, 1.2f, false,
                                                BoltKind::Magic, Status::Count, e.kind});
                    }
                    e.struck = true;
                    game.m_events.push_back(
                        {EventKind::EnemyCast, e.position + glm::vec3(0, 1.4f * stats.scale, 0)});
                    break;
                case Ability::Held:
                case Ability::Spin:
                case Ability::Melee: break;
                }
            }
            break;
        // The blow is active: melee checks reach and angle once per attack; a dash charges at 12 m/s
        case EnemyState::Strike: {
            float active = stats.active;
            if (e.ability == Ability::Dash) {
                active = 0.45f;
                bool grounded = true;
                game.moveCapsule(e.position, e.forward() * 12.0f * dt + glm::vec3(0, -0.02f, 0), stats.radius,
                                 grounded);
                if (!e.struck && flatDistance(e.position, game.m_player.m_position) <
                                     stats.radius + rules.player.radius + 0.6f) {
                    e.struck = true;
                    game.hitPlayer(e.damage, e.position, false, int(index));
                }
            } else if (e.ability == Ability::Leap) {
                active = rules.leapTime;
                const float along = std::min(1.0f, e.timer / active);
                glm::vec3 step = glm::mix(e.leapFrom, e.leapTo, along) - e.position;
                step.y = -0.02f;
                bool grounded = true;
                game.moveCapsule(e.position, step, stats.radius, grounded);
                if (e.timer >= active && !e.struck) {
                    e.struck = true;
                    game.m_events.push_back({EventKind::EnemySlam, e.position, 15});
                    if (flatDistance(e.position, game.m_player.m_position) <
                        areaOf(Ability::Leap, stats) + rules.player.radius)
                        game.hitPlayer(e.damage * 1.15f, e.position, false, int(index));
                }
            } else if (e.ability == Ability::Spin) {
                if (!e.struck && distance < areaOf(Ability::Spin, stats) + rules.player.radius) {
                    e.struck = true;
                    game.hitPlayer(e.damage, e.position, false, int(index));
                }
            } else if (e.ability == Ability::Melee || e.ability == Ability::Held) {
                // Melee steps forward a little while swinging
                const float reach = stats.attackRange + 0.4f + rules.player.radius;
                if (!e.struck &&
                    inReach(e.position, e.yaw, game.m_player.m_position, reach, boss ? 150.0f : 100.0f)) {
                    e.struck = true;
                    game.hitPlayer(e.damage * (e.ability == Ability::Held ? 1.3f : 1.0f), e.position, false,
                                   int(index));
                }
                bool grounded = true;
                game.moveCapsule(e.position, e.forward() * 2.0f * stats.scale * dt + glm::vec3(0, -0.02f, 0),
                                 stats.radius, grounded);
            }
            if (e.state == EnemyState::Strike && e.timer >= active) {
                e.state = EnemyState::Recover;
                e.timer = 0.0f;
            }
            break;
        }
        // After the blow: the window to punish it. Some kinds (followUpChance) chain a second swing; the roll
        // is a hash of the run's state, so it stays deterministic
        case EnemyState::Recover: {
            const float recover = stats.recover * (e.phase2 ? 0.8f : 1.0f);
            if (followUpChance() > 0 && e.ability == Ability::Melee && e.combo == 0 && e.timer >= 0.35f &&
                distance < stats.attackRange + 1.0f &&
                (mge::hash2i(int(game.m_depth), int(game.m_kills + int(e.health)), 9u) % 100u) <
                    followUpChance()) {
                e.combo = 1;
                startAttack(Ability::Melee);
                break;
            }
            if (e.timer >= recover) {
                e.combo = 0;
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
            }
            break;
        }
        // Staggered by a blow that broke its poise
        case EnemyState::Stagger:
            if (e.timer >= stats.stagger) {
                e.combo = 0;
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
                e.memory = std::max(e.memory, 3.0f);
            }
            break;
        // Backstabbed: held while the hero's thrust plays out, then gets up and turns on it
        case EnemyState::Backstabbed:
            if (e.timer >= game.rules.player.backstabTime + game.rules.player.backstabGetUp) {
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
                e.memory = std::max(e.memory, 4.0f);
                e.caughtUnaware = false;
            }
            break;
        // Parried: open to a riposte for a while (shorter for bosses)
        case EnemyState::Parried:
            if (e.timer >= (boss ? 1.2f : 1.6f)) {
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
            }
            break;
        // Lost the hero: walks home and recovers half its health
        case EnemyState::Return:
            if (sees) {
                notice();
                break;
            }
            moveTowards(e.home, stats.speed * 0.6f);
            if (flatDistance(e.position, e.home) < 0.5f || e.path.empty()) {
                e.state = EnemyState::Idle;
                e.timer = 0.0f;
                e.health = std::min(e.maxHealth, e.health + e.maxHealth * 0.5f);
            }
            break;
        case EnemyState::Dead: break;
        }
    }

} // namespace hd
