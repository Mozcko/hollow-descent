// The AI every creature shares, and the factory that picks each kind's subclass
#include "game/Enemy.h"

#include "game/Game.h"
#include "game/GameMath.h"
#include "game/enemies/Enemies.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    std::unique_ptr<Enemy> Enemy::create(EnemyKind kind) {
        switch (kind) {
        case EnemyKind::Minion: return enemies::makeCrawler();
        case EnemyKind::Warrior: return enemies::makeCarapace();
        case EnemyKind::Rogue: return enemies::makeCrystalStalker();
        case EnemyKind::Mage: return enemies::makeEcho();
        case EnemyKind::Brute: return enemies::makeShellback();
        case EnemyKind::Hexer: return enemies::makeEchoMatron();
        case EnemyKind::Stalker: return enemies::makeGildedStalker();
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

    void Enemy::update(Game& game, std::size_t index) {
        Enemy& e = *this;
        const Rules& rules = game.rules;
        const EnemyStats& stats = rules.stats(e.kind);
        const float dt = Game::kStep;
        e.timer += dt;
        e.spikeCooldown = std::max(0.0f, e.spikeCooldown - dt);
        // Ability cooldowns run all the time, not only while chasing (a caster that never stops casting
        // still gets to summon)
        e.abilityCooldown -= dt;
        e.summonCooldown -= dt;
        if (glm::length(e.knockback) > 0.05f) {
            bool grounded = true;
            game.moveCapsule(e.position, e.knockback * dt + glm::vec3(0, -0.02f, 0), stats.radius, grounded);
            e.knockback *= std::max(0.0f, 1.0f - 9.0f * dt);
        }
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
        const float speedMul = (e.elite == Elite::Swift ? 1.4f : 1.0f) * (e.phase2 ? 1.2f : 1.0f);
        // Bosses sleep until the gates close behind the player
        if (boss && !game.m_bossFight) {
            e.state = EnemyState::Idle;
            e.yaw =
                approachAngle(e.yaw, yawOf(game.m_dungeon.trapdoor() + glm::vec3(0, 0, 1) - e.position), dt);
            return;
        }
        if (boss && !e.phase2 && e.health < e.maxHealth * 0.5f) {
            e.phase2 = true;
            game.m_events.push_back({EventKind::BossPhase, e.position, int(e.kind)});
            if (summonsOnPhaseTwo()) game.spawnSummons(e);
        }

        const glm::vec3 eye = e.position + glm::vec3(0, 1.6f * stats.scale, 0);
        mge::SightSettings sight;
        sight.range = stats.sightRange;
        sight.fovDegrees = boss ? 360.0f : 130.0f;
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
        if (sees) {
            e.lastSeen = game.m_player.m_position;
            e.memory = 5.0f;
        } else {
            e.memory = std::max(0.0f, e.memory - dt);
        }
        const float distance = flatDistance(e.position, game.m_player.m_position);
        if (e.elite == Elite::Burning && e.aggressive()) {
            e.hazardTimer -= dt;
            if (e.hazardTimer <= 0.0f) {
                e.hazardTimer = 0.8f;
                game.m_hazards.push_back({e.position, 1.0f, 2.5f, true});
            }
        }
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
        auto startAttack = [&](Ability chosen) {
            e.state = EnemyState::Windup;
            e.ability = chosen;
            e.timer = 0.0f;
            e.struck = false;
            ++e.attacks;
        };
        auto notice = [&] {
            e.state = EnemyState::Notice;
            e.timer = 0.0f;
            e.path.clear();
            game.m_events.push_back(
                {EventKind::EnemyNoticed, e.position + glm::vec3(0, 2.4f * stats.scale, 0)});
            game.alertNear(e.position, 7.0f);
        };
        auto fireBolt = [&](float spread) {
            const glm::vec3 from =
                e.position + glm::vec3(0.0f, 1.4f * stats.scale, 0.0f) + e.forward() * 0.6f * stats.scale;
            glm::vec3 dir = game.m_player.m_position + glm::vec3(0.0f, 1.1f, 0.0f) - from;
            dir = glm::length(dir) > 0.01f ? glm::normalize(dir) : e.forward();
            const glm::vec3 d(glm::cos(spread) * dir.x + glm::sin(spread) * dir.z, dir.y,
                              -glm::sin(spread) * dir.x + glm::cos(spread) * dir.z);
            game.m_bolts.push_back({from, glm::normalize(d) * rules.boltSpeed, e.damage, 3.0f, false});
        };
        // What to do when the player is in range (bosses pick abilities)
        auto tryAttack = [&]() -> bool {
            const auto summons = std::count_if(game.m_enemies.begin(), game.m_enemies.end(),
                                               [](const Enemy& o) { return o.summoned && o.alive(); });
            if (const std::optional<Ability> chosen = chooseAttack({distance, stats, int(summons)})) {
                startAttack(*chosen);
                return true;
            }
            return false;
        };

        switch (e.state) {
        case EnemyState::Idle:
            if (sees) {
                notice();
                break;
            }
            if (e.timer > 2.5f + float(index % 5) * 0.7f && !e.summoned) {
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
        case EnemyState::Notice:
            e.yaw = approachAngle(e.yaw, yawOf(game.m_player.m_position - e.position), 6.0f * dt);
            if (e.timer >= 0.5f) {
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
            }
            break;
        case EnemyState::Chase:
            if ((e.memory <= 0.0f || game.m_player.dead()) && !boss) {
                e.state = EnemyState::Return;
                e.path.clear();
                break;
            }
            if (stats.ranged && sees && distance < (boss ? 5.0f : 4.0f)) {
                e.state = EnemyState::Retreat;
                e.timer = 0.0f;
                break;
            }
            if ((sees || boss) && tryAttack()) break;
            moveTowards(boss ? game.m_player.m_position : e.lastSeen, stats.speed * speedMul);
            break;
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
        case EnemyState::Windup:
            if (e.ability != Ability::Dash || e.timer < game.windupTime(e) - 0.15f)
                e.yaw = approachAngle(e.yaw, yawOf(game.m_player.m_position - e.position),
                                      (stats.ranged ? 6.0f : 3.5f) * dt);
            if (e.timer >= game.windupTime(e)) {
                e.state = EnemyState::Strike;
                e.timer = 0.0f;
                switch (e.ability) {
                case Ability::Bolt:
                    fireBolt(0.0f);
                    e.struck = true;
                    game.m_events.push_back(
                        {EventKind::EnemyCast, e.position + glm::vec3(0, 1.4f * stats.scale, 0)});
                    break;
                case Ability::Volley:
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
                case Ability::Slam: {
                    const glm::vec3 center = e.position + e.forward() * 1.2f;
                    game.m_events.push_back({EventKind::EnemySlam, center, 40});
                    if (flatDistance(center, game.m_player.m_position) < 4.0f)
                        game.hitPlayer(e.damage * 1.3f, center, true, int(index));
                    e.struck = true;
                    break;
                }
                case Ability::Dash: game.m_events.push_back({EventKind::EnemyDash, e.position}); break;
                case Ability::Melee: break;
                }
            }
            break;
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
            } else if (e.ability == Ability::Melee) {
                const float reach = stats.attackRange + 0.4f + rules.player.radius;
                if (!e.struck &&
                    inReach(e.position, e.yaw, game.m_player.m_position, reach, boss ? 150.0f : 100.0f)) {
                    e.struck = true;
                    game.hitPlayer(e.damage, e.position, false, int(index));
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
        case EnemyState::Stagger:
            if (e.timer >= stats.stagger) {
                e.combo = 0;
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
                e.memory = std::max(e.memory, 3.0f);
            }
            break;
        case EnemyState::Parried:
            if (e.timer >= (boss ? 1.2f : 1.6f)) {
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
            }
            break;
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
