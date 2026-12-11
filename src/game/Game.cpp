#include "game/Game.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    namespace {
        constexpr float kPi = 3.14159265f;

        float wrapAngle(float a) {
            while (a > kPi) a -= 2.0f * kPi;
            while (a < -kPi) a += 2.0f * kPi;
            return a;
        }
        float approachAngle(float from, float to, float maxStep) {
            return from + std::clamp(wrapAngle(to - from), -maxStep, maxStep);
        }
        float yawOf(const glm::vec3& v) {
            return std::atan2(v.x, v.z);
        }
        float flatDistance(const glm::vec3& a, const glm::vec3& b) {
            return glm::length(glm::vec2(a.x - b.x, a.z - b.z));
        }
        // Target in front within reach and the cone
        bool inReach(const glm::vec3& from, float yaw, const glm::vec3& target, float reach,
                     float coneDegrees) {
            const glm::vec3 d = target - from;
            const float dist = glm::length(glm::vec2(d.x, d.z));
            if (dist > reach) return false;
            if (dist < 0.5f) return true;
            return std::abs(wrapAngle(yawOf(d) - yaw)) <= glm::radians(coneDegrees) * 0.5f;
        }
    } // namespace

    Game::Game(std::uint32_t runSeed, Echo echo) : m_runSeed(runSeed), m_echo(echo) {
        m_health = maxHealth();
        m_stamina = maxStamina();
        m_flasks = maxFlasks();
        startFloor(1);
    }

    // --- Derived stats ---

    float Game::maxHealth() const {
        return rules.player.baseHealth + rules.player.healthPerVigor * float(level(Stat::Vigor)) +
               (hasRelic(Relic::EmberHeart) ? 30.0f : 0.0f);
    }
    float Game::maxStamina() const {
        return rules.player.baseStamina + rules.player.staminaPerEndurance * float(level(Stat::Endurance));
    }
    int Game::maxFlasks() const {
        return rules.player.flasks + (hasRelic(Relic::DeepFlask) ? 1 : 0);
    }
    float Game::damageMultiplier() const {
        return (1.0f + rules.player.damagePerStrength * float(level(Stat::Strength))) *
               (hasRelic(Relic::Whetstone) ? 1.2f : 1.0f);
    }
    float Game::moveSpeed() const {
        return rules.player.runSpeed * (hasRelic(Relic::SwiftBoots) ? 1.12f : 1.0f);
    }
    std::vector<Relic> Game::relics() const {
        std::vector<Relic> out;
        for (int i = 0; i < kRelicCount; ++i)
            if (hasRelic(Relic(i))) out.push_back(Relic(i));
        return out;
    }

    bool Game::bossAlive() const {
        return m_boss >= 0 && m_enemies[std::size_t(m_boss)].alive();
    }

    bool Game::invulnerable() const {
        const float end = rules.player.rollIFrameEnd + (hasRelic(Relic::FeatherStep) ? 0.12f : 0.0f);
        return m_action == PlayerAction::Roll && m_actionTime >= rules.player.rollIFrameStart &&
               m_actionTime < end;
    }

    bool Game::nearBonfire() const {
        return flatDistance(m_position, m_dungeon.bonfire()) < rules.player.interactRadius;
    }

    Game::Interaction Game::interaction() const {
        if (dead()) return Interaction::None;
        for (const Chest& c : m_chests)
            if (!c.opened && flatDistance(m_position, c.position) < rules.player.interactRadius)
                return Interaction::Chest;
        if (nearBonfire()) return Interaction::Bonfire;
        if (flatDistance(m_position, m_dungeon.exit()) < rules.player.interactRadius)
            return Interaction::Descend;
        return Interaction::None;
    }

    // --- Floors ---

    void Game::startFloor(int depth) {
        m_depth = depth;
        m_dungeon = Dungeon::generate(m_runSeed, depth);
        m_enemies.clear();
        m_bolts.clear();
        m_boss = -1;
        for (const EnemySpawn& s : m_dungeon.enemies()) {
            addEnemy(s.kind, s.position, s.yaw);
            m_enemies.back().room = s.room;
        }
        m_chests.clear();
        for (const ChestSpawn& c : m_dungeon.chests())
            m_chests.push_back({c.position, c.yaw, false, Relic::Count});
        m_echoDrop = {};
        if (m_echo.active() && m_echo.depth == depth) m_echoDrop = {true, m_dungeon.echoSpot(), m_echo.souls};
        m_rested = false;
        m_position = m_dungeon.playerStart();
        m_yaw = kPi;
        m_verticalSpeed = 0.0f;
        m_grounded = true;
        m_action = PlayerAction::Move;
        m_actionTime = 0.0f;
    }

    void Game::addEnemy(EnemyKind kind, const glm::vec3& position, float yaw) {
        Enemy e;
        e.kind = kind;
        e.position = position;
        e.home = position;
        e.wanderTarget = position;
        e.yaw = yaw;
        e.maxHealth = e.health = rules.scaledHealth(kind, m_depth);
        e.damage = rules.scaledDamage(kind, m_depth);
        if (kind == EnemyKind::Boss) m_boss = int(m_enemies.size());
        m_enemies.push_back(e);
        m_hitThisSwing.assign(m_enemies.size(), false);
    }

    void Game::setPlayer(const glm::vec3& position, float yaw) {
        m_position = position;
        m_yaw = yaw;
    }

    // --- Player ---

    bool Game::spend(float cost) {
        if (m_stamina <= 0.0f) {
            m_events.push_back({EventKind::NotEnoughStamina, m_position});
            return false;
        }
        m_stamina = std::max(0.0f, m_stamina - cost); // Allowed while any stamina is left (goes to 0)
        m_staminaCooldown = rules.player.staminaDelay;
        return true;
    }

    bool Game::moveCapsule(glm::vec3& feet, const glm::vec3& delta, float radius, bool& grounded) const {
        mge::Capsule capsule;
        capsule.feet = feet;
        capsule.radius = radius;
        capsule.height = rules.player.height;
        mge::CapsuleMoveOptions options;
        options.wasGrounded = grounded;
        options.stepHeight = 0.3f;
        const mge::CapsuleMoveResult r = mge::moveCapsule(capsule, delta, m_dungeon.collider(), options);
        feet = r.feet;
        grounded = r.grounded;
        return r.hitWall;
    }

    void Game::hitPlayer(float damage, const glm::vec3& from, bool unblockable) {
        if (invulnerable() || dead()) return;
        if (hasRelic(Relic::IronSkin)) damage *= 0.8f;
        const PlayerRules& pr = rules.player;
        if (m_blocking && !unblockable && inReach(m_position, m_yaw, from, 1000.0f, pr.blockConeDegrees)) {
            const float cost = damage * pr.blockStamina;
            if (m_stamina >= cost) {
                m_stamina -= cost;
                m_staminaCooldown = pr.staminaDelay;
                m_health = std::max(1.0f, m_health - damage * pr.blockDamage); // Chip damage never kills
                m_events.push_back({EventKind::Blocked, m_position, int(damage)});
                return;
            }
            // Guard break: the rest goes through
            damage -= m_stamina / pr.blockStamina;
            m_stamina = 0.0f;
            m_staminaCooldown = pr.staminaDelay * 1.5f;
            m_events.push_back({EventKind::GuardBroken, m_position});
            m_health = std::max(0.0f, m_health - damage);
            if (m_health > 0.0f) {
                m_action = PlayerAction::GuardBreak;
                m_actionTime = 0.0f;
                m_blocking = false;
                return;
            }
        } else {
            m_health = std::max(0.0f, m_health - damage);
        }
        m_blocking = false;
        if (m_health <= 0.0f) {
            m_action = PlayerAction::Dead;
            m_actionTime = 0.0f;
            m_outcome = RunOutcome::Died;
            // Permadeath: the run ends; its souls (and any unclaimed echo on this floor) become the next echo
            m_droppedSouls = m_souls + (m_echoDrop.active ? m_echoDrop.souls : 0);
            m_souls = 0;
            m_events.push_back({EventKind::PlayerDied, m_position, m_droppedSouls});
            return;
        }
        m_action = PlayerAction::Hit;
        m_actionTime = 0.0f;
        m_yaw = yawOf(from - m_position);
        m_events.push_back({EventKind::PlayerHit, m_position, int(damage)});
    }

    bool Game::levelUp(Stat stat) {
        if (!nearBonfire() || dead() || m_souls < nextLevelCost()) return false;
        m_souls -= nextLevelCost();
        const float healthBefore = maxHealth();
        ++m_levels[std::size_t(stat)];
        m_health += maxHealth() - healthBefore;
        m_stamina = maxStamina();
        m_events.push_back({EventKind::LeveledUp, m_position, int(stat)});
        return true;
    }

    void Game::interact() {
        switch (interaction()) {
        case Interaction::Chest: {
            for (Chest& c : m_chests) {
                if (c.opened || flatDistance(m_position, c.position) >= rules.player.interactRadius) continue;
                c.opened = true;
                std::vector<Relic> missing;
                for (int i = 0; i < kRelicCount; ++i)
                    if (!hasRelic(Relic(i))) missing.push_back(Relic(i));
                const auto chestIndex = std::int32_t(&c - m_chests.data());
                mge::Pcg32 rng(mge::hash3i(int(m_runSeed), m_depth, chestIndex, 0xc4e57u));
                if (!missing.empty()) {
                    c.relic = missing[rng.nextBounded(std::uint32_t(missing.size()))];
                    m_relics |= 1u << unsigned(c.relic);
                    if (c.relic == Relic::DeepFlask) ++m_flasks;
                    if (c.relic == Relic::EmberHeart) m_health += 30.0f;
                } else {
                    m_souls += 100 * m_depth;
                }
                m_events.push_back({EventKind::ChestOpened, c.position, int(c.relic)});
                break;
            }
            break;
        }
        case Interaction::Bonfire:
            // One rest per floor heals and refills; the bonfire is also where levels are bought (the view)
            if (!m_rested) {
                m_rested = true;
                m_health = maxHealth();
                m_flasks = maxFlasks();
            }
            m_stamina = maxStamina();
            m_events.push_back({EventKind::Rested, m_dungeon.bonfire(), m_rested ? 1 : 0});
            break;
        case Interaction::Descend:
            if (bossAlive()) {
                m_events.push_back({EventKind::NeedBoss, m_dungeon.exit()});
                break;
            }
            if (m_echo.active() && m_echo.depth <= m_depth) m_echo = {}; // Left behind for good
            startFloor(m_depth + 1);
            m_events.push_back({EventKind::Descended, m_position, m_depth});
            break;
        case Interaction::None: break;
        }
    }

    void Game::damageEnemy(std::size_t index, float damage, bool heavy) {
        Enemy& e = m_enemies[index];
        const EnemyStats& stats = rules.stats(e.kind);
        e.health -= damage;
        e.memory = 8.0f;
        e.lastSeen = m_position;
        if (hasRelic(Relic::BloodFang)) m_health = std::min(maxHealth(), m_health + 4.0f);
        m_events.push_back(
            {EventKind::EnemyHit, e.position + glm::vec3(0, 1.2f * stats.scale, 0), int(damage)});
        if (e.health <= 0.0f) {
            e.state = EnemyState::Dead;
            e.timer = 0.0f;
            int souls = rules.scaledSouls(e.kind, m_depth);
            if (hasRelic(Relic::SoulSiphon)) souls = souls * 3 / 2;
            m_souls += souls;
            ++m_kills;
            m_events.push_back({EventKind::EnemyKilled, e.position, souls});
            if (e.kind == EnemyKind::Boss) {
                m_events.push_back({EventKind::BossDefeated, e.position, m_depth});
                if (m_depth >= kFinalDepth) {
                    m_outcome = RunOutcome::Victory;
                    m_events.push_back({EventKind::Victory, e.position});
                }
            }
            return;
        }
        alertNear(e.position, 8.0f);
        // Poise: 0 = heavies always stagger (and lights on an unaware enemy); else accumulated damage breaks
        // it
        bool stagger = false;
        if (stats.poise <= 0.0f) {
            stagger = heavy || !e.aggressive();
        } else {
            e.poiseDamage += damage;
            if (e.poiseDamage >= stats.poise) {
                stagger = true;
                e.poiseDamage = 0.0f;
            }
        }
        if (stagger) {
            e.state = EnemyState::Stagger;
            e.timer = 0.0f;
            e.path.clear();
            m_events.push_back({EventKind::EnemyStaggered, e.position});
        } else if (e.state != EnemyState::Windup && e.state != EnemyState::Strike &&
                   e.state != EnemyState::Recover) {
            e.state = EnemyState::Chase;
            e.timer = 0.0f;
        }
    }

    void Game::alertNear(const glm::vec3& position, float radius) {
        for (Enemy& o : m_enemies) {
            if (!o.alive() || o.aggressive() || flatDistance(o.position, position) > radius) continue;
            o.state = EnemyState::Notice;
            o.timer = 0.0f;
            o.memory = 6.0f;
            o.lastSeen = m_position;
            m_events.push_back({EventKind::EnemyNoticed, o.position + glm::vec3(0, 2.4f, 0)});
        }
    }

    void Game::updatePlayer(const Input& input) {
        const PlayerRules& pr = rules.player;
        const float dt = kStep;
        m_actionTime += dt;
        m_staminaCooldown = std::max(0.0f, m_staminaCooldown - dt);
        if (m_action == PlayerAction::Dead) return;
        const glm::vec2 move = glm::length(input.move) > 1.0f ? glm::normalize(input.move) : input.move;

        // Start actions (only from free movement)
        if (m_action == PlayerAction::Move) {
            const float rollCost = pr.rollCost * (hasRelic(Relic::SwiftBoots) ? 0.75f : 1.0f);
            if (input.roll && spend(rollCost)) {
                m_action = PlayerAction::Roll;
                m_actionTime = 0.0f;
                m_rollDirection = glm::length(move) > 0.1f ? glm::normalize(move)
                                                           : glm::vec2(std::sin(m_yaw), std::cos(m_yaw));
                m_yaw = std::atan2(m_rollDirection.x, m_rollDirection.y);
                m_events.push_back({EventKind::Rolled, m_position});
            } else if ((input.light || input.heavy) && spend(input.heavy ? pr.heavyCost : pr.lightCost)) {
                m_action = input.heavy ? PlayerAction::HeavyAttack : PlayerAction::LightAttack;
                m_actionTime = 0.0f;
                // Turn towards the target (or the input direction) before swinging
                if (input.lockOn)
                    m_yaw = input.lockYaw;
                else if (glm::length(move) > 0.1f)
                    m_yaw = std::atan2(move.x, move.y);
                std::fill(m_hitThisSwing.begin(), m_hitThisSwing.end(), false);
                m_events.push_back({EventKind::Attack, m_position, input.heavy ? 1 : 0});
            } else if (input.flask) {
                if (m_flasks > 0) {
                    m_action = PlayerAction::Flask;
                    m_actionTime = 0.0f;
                    m_flaskHealed = false;
                    --m_flasks;
                    m_events.push_back({EventKind::FlaskUsed, m_position, m_flasks});
                } else {
                    m_events.push_back({EventKind::FlaskEmpty, m_position});
                }
            } else if (input.interact) {
                interact();
                if (m_action != PlayerAction::Move) return;
            }
        }
        m_blocking = input.block && m_action == PlayerAction::Move;

        // Regeneration after the action checks: an empty bar stays empty this step
        if ((m_action == PlayerAction::Move || m_action == PlayerAction::Flask) && m_staminaCooldown <= 0.0f)
            m_stamina = std::min(
                maxStamina(), m_stamina + pr.staminaRegen * (m_blocking ? pr.blockRegenFactor : 1.0f) * dt);

        glm::vec3 delta{0.0f};
        switch (m_action) {
        case PlayerAction::Move:
            if (input.lockOn) m_yaw = approachAngle(m_yaw, input.lockYaw, 14.0f * dt);
            if (glm::length(move) > 0.05f) {
                // Blocking keeps the shield where the player faces; locked on, the player strafes
                if (!m_blocking && !input.lockOn)
                    m_yaw = approachAngle(m_yaw, std::atan2(move.x, move.y), 12.0f * dt);
                delta = glm::vec3(move.x, 0.0f, move.y) * (m_blocking ? pr.blockSpeed : moveSpeed()) * dt;
            }
            break;
        case PlayerAction::Roll:
            delta = glm::vec3(m_rollDirection.x, 0.0f, m_rollDirection.y) * pr.rollSpeed * dt *
                    (1.0f - m_actionTime / pr.rollTime * 0.5f);
            if (m_actionTime >= pr.rollTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::LightAttack:
        case PlayerAction::HeavyAttack: {
            const bool heavy = m_action == PlayerAction::HeavyAttack;
            const float start = heavy ? pr.heavyHitStart : pr.lightHitStart;
            const float end = heavy ? pr.heavyHitEnd : pr.lightHitEnd;
            if (m_actionTime >= start && m_actionTime < end) {
                delta =
                    glm::vec3(std::sin(m_yaw), 0.0f, std::cos(m_yaw)) * (heavy ? 2.5f : 1.5f) * dt; // Lunge
                for (std::size_t i = 0; i < m_enemies.size(); ++i) {
                    const Enemy& e = m_enemies[i];
                    if (!e.alive() || m_hitThisSwing[i]) continue;
                    const float reach = pr.attackReach + rules.stats(e.kind).radius;
                    if (!inReach(m_position, m_yaw, e.position, reach, pr.attackConeDegrees)) continue;
                    m_hitThisSwing[i] = true;
                    damageEnemy(i, (heavy ? pr.heavyDamage : pr.lightDamage) * damageMultiplier(), heavy);
                }
            }
            if (m_actionTime >= (heavy ? pr.heavyTime : pr.lightTime)) m_action = PlayerAction::Move;
            break;
        }
        case PlayerAction::Flask:
            if (glm::length(move) > 0.05f)
                delta = glm::vec3(move.x, 0.0f, move.y) * pr.blockSpeed * 0.6f * dt;
            if (!m_flaskHealed && m_actionTime >= pr.flaskHealAt) {
                m_flaskHealed = true;
                m_health = std::min(maxHealth(), m_health + maxHealth() * pr.flaskHeal);
            }
            if (m_actionTime >= pr.flaskTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::Hit:
            if (m_actionTime >= pr.hitStunTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::GuardBreak:
            if (m_actionTime >= pr.guardBreakTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::Dead: return;
        }
        // Gravity and collision
        m_verticalSpeed = m_grounded ? -1.0f : std::max(m_verticalSpeed - 25.0f * dt, -30.0f);
        delta.y = m_verticalSpeed * dt;
        moveCapsule(m_position, delta, pr.radius, m_grounded);

        // Taking back the echo of a past run
        if (m_echoDrop.active && flatDistance(m_position, m_echoDrop.position) < 1.4f) {
            m_souls += m_echoDrop.souls;
            m_events.push_back({EventKind::EchoRecovered, m_echoDrop.position, m_echoDrop.souls});
            m_echoDrop = {};
            m_echo = {};
        }
    }

    // --- Enemies ---

    void Game::updateEnemy(std::size_t index) {
        Enemy& e = m_enemies[index];
        const EnemyStats& stats = rules.stats(e.kind);
        const float dt = kStep;
        e.timer += dt;
        if (e.state == EnemyState::Dead) return;
        const glm::vec3 eye = e.position + glm::vec3(0, 1.6f * stats.scale, 0);
        mge::SightSettings sight;
        sight.range = stats.sightRange;
        sight.fovDegrees = 130.0f;
        sight.closeRange = 3.0f; // Heard
        bool sees = !dead() && mge::inSightCone(eye, e.forward(), m_position + glm::vec3(0, 1.0f, 0), sight);
        if (sees) {
            // Walls block the view
            const glm::vec3 to = m_position + glm::vec3(0, 1.2f, 0) - eye;
            const float len = glm::length(to);
            if (len > 0.1f && m_dungeon.collider().raycast(mge::Ray(eye, to / len), len - 0.3f)) sees = false;
        }
        if (sees) {
            e.lastSeen = m_position;
            e.memory = 5.0f;
        } else {
            e.memory = std::max(0.0f, e.memory - dt);
        }
        const float distance = flatDistance(e.position, m_position);
        auto moveTowards = [&](const glm::vec3& target, float speed) {
            e.repath -= dt;
            if (e.path.empty() || e.repath <= 0.0f) {
                const mge::NavPath path = m_dungeon.navmesh().findPath(e.position, target);
                e.path = path.points;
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
            moveCapsule(e.position, step + glm::vec3(0, -0.02f, 0), stats.radius, grounded);
        };
        auto startAttack = [&] {
            e.state = EnemyState::Windup;
            e.timer = 0.0f;
            e.struck = false;
        };
        auto notice = [&] {
            e.state = EnemyState::Notice;
            e.timer = 0.0f;
            e.path.clear();
            m_events.push_back({EventKind::EnemyNoticed, e.position + glm::vec3(0, 2.4f * stats.scale, 0)});
            alertNear(e.position, 7.0f);
        };
        switch (e.state) {
        case EnemyState::Idle:
            if (sees) {
                notice();
                break;
            }
            if (e.timer > 2.5f + float(index % 5) * 0.7f && e.kind != EnemyKind::Boss) {
                // Shuffle around home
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
            e.yaw = approachAngle(e.yaw, yawOf(m_position - e.position), 6.0f * dt);
            if (e.timer >= 0.5f) {
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
            }
            break;
        case EnemyState::Chase:
            if (e.memory <= 0.0f || dead()) {
                e.state = EnemyState::Return;
                e.path.clear();
                break;
            }
            if (stats.ranged) {
                if (sees && distance < 4.0f) {
                    e.state = EnemyState::Retreat;
                    e.timer = 0.0f;
                    break;
                }
                if (sees && distance <= stats.attackRange && e.timer > 0.4f) {
                    startAttack();
                    break;
                }
            } else if (sees && distance < stats.attackRange) {
                startAttack();
                break;
            }
            moveTowards(e.lastSeen, stats.speed);
            break;
        case EnemyState::Retreat: {
            glm::vec3 away = e.position - m_position;
            away.y = 0.0f;
            if (glm::length(away) > 0.01f) {
                away = glm::normalize(away);
                bool grounded = true;
                const glm::vec3 before = e.position;
                moveCapsule(e.position, away * stats.speed * dt + glm::vec3(0, -0.02f, 0), stats.radius,
                            grounded);
                e.yaw = approachAngle(e.yaw, yawOf(m_position - e.position), 6.0f * dt);
                // Cornered (or far enough): turn and cast
                if (glm::length(e.position - before) < stats.speed * dt * 0.3f || distance > 6.0f ||
                    e.timer > 1.5f) {
                    if (sees)
                        startAttack();
                    else {
                        e.state = EnemyState::Chase;
                        e.timer = 0.0f;
                    }
                }
            }
            break;
        }
        case EnemyState::Windup:
            e.yaw = approachAngle(e.yaw, yawOf(m_position - e.position), (stats.ranged ? 6.0f : 3.5f) * dt);
            if (e.timer >= stats.windup * (e.combo > 0 ? 0.6f : 1.0f)) {
                e.state = EnemyState::Strike;
                e.timer = 0.0f;
                if (stats.ranged) {
                    // A bolt towards the player's chest
                    const glm::vec3 from = e.position + glm::vec3(0.0f, 1.4f, 0.0f) + e.forward() * 0.6f;
                    glm::vec3 dir = m_position + glm::vec3(0.0f, 1.1f, 0.0f) - from;
                    dir = glm::length(dir) > 0.01f ? glm::normalize(dir) : e.forward();
                    m_bolts.push_back({from, dir * rules.boltSpeed, e.damage, 3.0f});
                    m_events.push_back({EventKind::EnemyCast, from});
                    e.struck = true;
                }
            }
            break;
        case EnemyState::Strike: {
            const float reach = stats.attackRange + 0.4f + rules.player.radius;
            if (!e.struck &&
                inReach(e.position, e.yaw, m_position, reach, e.kind == EnemyKind::Boss ? 150.0f : 100.0f)) {
                e.struck = true;
                hitPlayer(e.damage, e.position);
            }
            // Lunge forward with the swing
            if (!stats.ranged) {
                bool grounded = true;
                moveCapsule(e.position, e.forward() * 2.0f * stats.scale * dt + glm::vec3(0, -0.02f, 0),
                            stats.radius, grounded);
            }
            if (e.timer >= stats.active) {
                e.state = EnemyState::Recover;
                e.timer = 0.0f;
            }
            break;
        }
        case EnemyState::Recover:
            if (e.kind == EnemyKind::Boss && e.combo == 0 && e.timer >= 0.35f &&
                distance < stats.attackRange + 1.0f &&
                (mge::hash2i(int(m_depth), int(m_kills + int(e.health)), 9u) % 100u) < 45u) {
                e.combo = 1; // A quick follow-up swing
                startAttack();
                break;
            }
            if (e.timer >= stats.recover) {
                e.combo = 0;
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
            }
            break;
        case EnemyState::Stagger:
            if (e.timer >= stats.stagger) {
                e.combo = 0;
                e.state = EnemyState::Chase;
                e.timer = 0.0f;
                e.memory = std::max(e.memory, 3.0f);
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

    void Game::updateBolts() {
        const float dt = kStep;
        for (Bolt& b : m_bolts) {
            const glm::vec3 step = b.velocity * dt;
            const float len = glm::length(step);
            b.life -= dt;
            if (len > 0.0f && m_dungeon.collider().raycast(mge::Ray(b.position, step / len), len)) {
                b.life = 0.0f;
                m_events.push_back({EventKind::BoltFizzled, b.position});
                continue;
            }
            b.position += step;
            const glm::vec3 chest = m_position + glm::vec3(0.0f, 1.1f, 0.0f);
            if (!dead() && glm::length(b.position - chest) < rules.boltRadius + rules.player.radius + 0.2f) {
                b.life = 0.0f;
                if (invulnerable()) continue; // Rolled through
                hitPlayer(b.damage, b.position - b.velocity);
                m_events.push_back({EventKind::BoltHit, b.position});
            }
        }
        m_bolts.erase(
            std::remove_if(m_bolts.begin(), m_bolts.end(), [](const Bolt& b) { return b.life <= 0.0f; }),
            m_bolts.end());
    }

    // Living bodies push each other apart (enemies never stack, nor stand inside the player)
    void Game::separate() {
        for (std::size_t i = 0; i < m_enemies.size(); ++i) {
            Enemy& a = m_enemies[i];
            if (!a.alive()) continue;
            const float ra = rules.stats(a.kind).radius;
            glm::vec3 push{0.0f};
            for (std::size_t j = 0; j < m_enemies.size(); ++j) {
                const Enemy& b = m_enemies[j];
                if (i == j || !b.alive()) continue;
                glm::vec3 d = a.position - b.position;
                d.y = 0.0f;
                const float minDist = ra + rules.stats(b.kind).radius;
                const float dist = glm::length(d);
                if (dist >= minDist) continue;
                push += (dist > 1e-4f ? d / dist : glm::vec3(1, 0, 0)) * (minDist - dist) * 0.5f;
            }
            if (!dead()) {
                glm::vec3 d = a.position - m_position;
                d.y = 0.0f;
                const float minDist = ra + rules.player.radius;
                const float dist = glm::length(d);
                if (dist < minDist) push += (dist > 1e-4f ? d / dist : glm::vec3(0, 0, 1)) * (minDist - dist);
            }
            if (glm::length(push) > 1e-4f) {
                bool grounded = true;
                moveCapsule(a.position, push, ra, grounded);
            }
        }
    }

    void Game::step(const Input& input) {
        if (m_outcome == RunOutcome::Victory) return;
        const int depthBefore = m_depth;
        updatePlayer(input);
        if (m_depth != depthBefore) return; // A new floor starts next step
        for (std::size_t i = 0; i < m_enemies.size(); ++i) updateEnemy(i);
        updateBolts();
        separate();
    }

    int Game::lockOnCandidate(float range) const {
        int best = -1;
        float bestScore = 1e9f;
        for (std::size_t i = 0; i < m_enemies.size(); ++i) {
            const Enemy& e = m_enemies[i];
            if (!e.alive()) continue;
            const float d = flatDistance(e.position, m_position);
            if (d > range) continue;
            const float angle = std::abs(wrapAngle(yawOf(e.position - m_position) - m_yaw));
            const float score = d + angle * 3.0f;
            if (score < bestScore) {
                bestScore = score;
                best = int(i);
            }
        }
        return best;
    }

} // namespace hd
