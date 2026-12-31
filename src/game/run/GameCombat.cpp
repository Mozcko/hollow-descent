// Combat: the player's attacks, hits both ways, explosions, bolts and hazards
#include "game/run/Game.h"
#include "game/core/GameMath.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    // A blow (or bolt, explosion...) reaches the hero. In order:
    //   1. rolling i-frames or death ignore it;
    //   2. relics, the ward and the armour's defence (capped at 80%) reduce it;
    //   3. a parry in its window deflects it (the attacker becomes open to a riposte);
    //   4. a raised shield turns it into stamina loss plus a little chip damage, or a guard break;
    //   5. otherwise it hurts; Second Wind may save a death; poise decides whether the hero flinches.
    // `unblockable` = slams and explosions (no parry or block). `attacker` = index of the enemy, -1 = none.
    void Game::hitPlayer(float damage, const glm::vec3& from, bool unblockable, int attacker) {
        if (m_player.m_action == PlayerAction::Roll && m_player.invulnerable() && !m_player.m_dodged) {
            m_player.m_dodged = true; // Once a roll
            learn(Lesson::Dodge);
            if (m_player.hasRelic(Relic::StillWinter))
                afflictNear(m_player.m_position, rules.status.relicRadius, Status::Frost);
            trigger(On::Dodge, attacker);
        }
        if (m_player.invulnerable() || m_player.dead()) return;
        if (attacker >= 0) m_lastHurt = rules.stats(m_enemies[std::size_t(attacker)].kind).name;
        const PlayerRules& pr = rules.player;
        if (m_player.m_curse == Curse::Brittle) damage *= rules.risk.brittleTaken;
        damage *= 1.0f - 0.15f * m_player.relicScale(Relic::IronSkin);
        if (m_player.m_wardTimer > 0.0f) damage *= rules.items.wardTaken;
        damage *= 1.0f - std::clamp(m_player.defence(), 0.0f, 0.8f);
        // Blocks and parries only work against blows from the front
        const bool facing = inReach(m_player.m_position, m_player.m_yaw, from, 1000.0f, pr.blockConeDegrees);
        // Thorn Guard: a blocked or parried blow hurts its attacker too
        auto thorns = [&](float amount) {
            if (m_player.hasRelic(Relic::ThornGuard) && attacker >= 0 &&
                m_enemies[std::size_t(attacker)].alive())
                damageEnemy(std::size_t(attacker), amount * 0.6f * m_player.relicScale(Relic::ThornGuard),
                            false, m_player.m_position);
            if (m_player.hasRelic(Relic::EmberShield))
                afflictNear(m_player.m_position, rules.status.relicRadius, Status::Burning);
        };
        // Parry: a melee blow from the front during the parry's active window
        if (m_player.parrying() && !unblockable && attacker >= 0 && facing) {
            Enemy& e = m_enemies[std::size_t(attacker)];
            e.state = EnemyState::Parried;
            e.timer = 0.0f;
            e.combo = 0;
            m_hitstop = std::max(m_hitstop, 0.12f);
            const glm::vec3 away = flatDir(m_player.m_position, e.position);
            e.knockback = away * (pr.parryPush * (isBoss(e.kind) ? 0.25f : 1.0f));
            m_player.m_action = PlayerAction::ParrySuccess;
            m_player.m_actionTime = 0.0f;
            m_player.m_comboQueued = false;
            m_player.m_yaw = yawOf(away);
            if (m_player.hasRelic(Relic::ParryBloom)) {
                m_player.m_health = std::min(m_player.maxHealth(), m_player.m_health + 15.0f);
                m_player.m_stamina = m_player.maxStamina();
            }
            // Where the weapon met the guard: at arm's length in front of the hero
            m_events.push_back(
                {EventKind::Parried, m_player.m_position + away * 0.7f + glm::vec3(0.0f, 1.35f, 0.0f)});
            learn(Lesson::Parry);
            thorns(damage);
            if (m_player.hasRelic(Relic::CrimsonRiposte))
                for (int k = 0; k < 3; ++k) applyWeaponStatus(std::size_t(attacker), Status::Bleed);
            trigger(On::Parry, attacker);
            return;
        }
        // Blocking: each point of damage costs the shield's stamina (scaled by the class); with too little
        // stamina the guard breaks and the rest goes through
        if (m_player.m_blocking && !unblockable && facing && !m_player.hasRelic(Relic::GlassSoul)) {
            const ShieldDef shield = shieldDef(m_player.armor(ArmorSlot::Shield));
            const float perDamage = shield.stamina * m_player.classDef().blockStamina *
                                    (1.0f - 0.20f * m_player.relicScale(Relic::GuardRing));
            const float cost = damage * perDamage;
            if (m_player.m_stamina >= cost) {
                m_player.m_stamina -= cost;
                m_player.m_staminaCooldown = pr.staminaDelay;
                m_player.m_health =
                    std::max(1.0f, m_player.m_health - damage * shield.chip); // Chip damage never kills
                m_events.push_back({EventKind::Blocked, m_player.m_position, int(damage)});
                learn(Lesson::Block);
                thorns(damage);
                trigger(On::Block, attacker);
                return;
            }
            damage -= m_player.m_stamina / perDamage; // Guard break: the rest goes through
            m_player.m_stamina = 0.0f;
            m_player.m_staminaCooldown = pr.staminaDelay * 1.5f;
            m_events.push_back({EventKind::GuardBroken, m_player.m_position});
            m_player.m_health -= damage;
            if (m_player.m_health > 0.0f) {
                m_player.m_action = PlayerAction::GuardBreak;
                m_player.m_actionTime = 0.0f;
                m_player.m_blocking = false;
                m_player.m_comboStep = 0;
                return;
            }
        } else {
            m_player.m_health -= m_player.hasRelic(Relic::GlassSoul) ? m_player.m_health + 1.0f : damage;
        }
        m_player.m_blocking = false;
        // A real hit: a short freeze, then death or a flinch
        m_hitstop = std::max(m_hitstop, 0.06f);
        if (m_player.m_health <= 0.0f && m_secondWindsUsed < m_player.relicCopies(Relic::SecondWind)) {
            ++m_secondWindsUsed;
            m_player.m_health = 1.0f;
            if (m_player.hasRelic(Relic::PhoenixAsh))
                m_player.m_flasks = std::min(m_player.maxFlasks(), m_player.m_flasks + 2);
            m_hitstop = 0.2f;
            m_events.push_back({EventKind::SecondWind, m_player.m_position});
        }
        if (m_player.m_health <= 0.0f) {
            m_player.m_health = 0.0f;
            m_player.m_action = PlayerAction::Dead;
            m_player.m_actionTime = 0.0f;
            m_outcome = RunOutcome::Died;
            m_events.push_back({EventKind::PlayerDied, m_player.m_position, m_player.m_souls});
            return;
        }
        m_events.push_back({EventKind::PlayerHit, m_player.m_position, int(damage)});
        trigger(On::Hurt, attacker);
        // Two-handed heavies don't flinch; armour's poise soaks blows until it breaks
        if (m_player.m_action == PlayerAction::HeavyAttack && m_player.weaponDef().superArmor) return;
        if (m_player.m_action == PlayerAction::Skill && m_player.skill().armoured) return;
        m_player.m_poiseTimer = 0.0f;
        m_player.m_poiseDamage += damage;
        if (m_player.m_poiseDamage < m_player.poise()) {
            m_events.push_back({EventKind::PoiseHeld, m_player.m_position});
            return;
        }
        m_player.m_poiseDamage = 0.0f;
        m_player.m_action = PlayerAction::Hit;
        m_player.m_actionTime = 0.0f;
        m_player.m_comboStep = 0;
        m_player.m_yaw = yawOf(from - m_player.m_position);
    }

    // The hero's attack in progress, every step: the riposte's single big hit, a spell's bolt (or nova, or
    // fan), or a melee swing that checks every enemy and breakable prop in reach during the active frames
    // (hitStart..hitEnd of the AttackDef, Rules.h). At the end of the attack, a buffered light continues the
    // combo, otherwise back to Move.
    void Game::learn(Lesson l) {
        if (m_lesson != l) return;
        m_lesson = Lesson::Count;
        m_learnt[std::size_t(l)] = true;
        m_player.m_souls += kLessonSouls;
        m_events.push_back({EventKind::LessonLearned, m_player.m_position, int(l)});
    }

    int Game::backstabTarget(float yaw) const {
        const PlayerRules& pr = rules.player;
        int best = -1;
        float bestDistance = 1e9f;
        for (std::size_t i = 0; i < m_enemies.size(); ++i) {
            const Enemy& e = m_enemies[i];
            if (!e.alive() || isBoss(e.kind) || e.attacking() || e.state == EnemyState::Backstabbed) continue;
            const float distance = flatDistance(m_player.m_position, e.position);
            if (distance > pr.backstabReach + rules.stats(e.kind).radius || distance >= bestDistance)
                continue;
            const float fromFront = std::abs(wrapAngle(yawOf(m_player.m_position - e.position) - e.yaw));
            if (fromFront <= glm::radians(pr.backstabBehind)) continue; // Not behind it
            if (!inReach(m_player.m_position, yaw, e.position, distance + 0.1f, 140.0f))
                continue; // Facing it
            best = int(i);
            bestDistance = distance;
        }
        return best;
    }

    void Game::startBackstab(int target) {
        Enemy& e = m_enemies[std::size_t(target)];
        m_player.m_action = PlayerAction::Backstab;
        m_player.m_actionTime = 0.0f;
        m_player.m_riposteTarget = target;
        m_player.m_projectileFired = false;
        m_player.m_relicsClosed = m_player.m_relicsStrong = false;
        m_player.m_comboStep = 0;
        m_player.m_yaw = e.yaw; // Facing its back
        // Held from now on: whether it had noticed the hero is kept for the damage
        e.caughtUnaware = !e.aggressive();
        e.state = EnemyState::Backstabbed;
        learn(Lesson::Backstab);
        e.timer = 0.0f;
        e.knockback = glm::vec3(0.0f);
        e.path.clear();
        m_events.push_back({EventKind::Attack, m_player.m_position, 3});
    }

    glm::vec3 Game::backstabStep(float dt) {
        const int target = m_player.m_riposteTarget;
        if (target < 0 || std::size_t(target) >= m_enemies.size()) return glm::vec3(0.0f);
        const Enemy& e = m_enemies[std::size_t(target)];
        const glm::vec3 spot =
            e.position - e.forward() * (rules.stats(e.kind).radius + rules.player.backstabDistance);
        glm::vec3 to = spot - m_player.m_position;
        to.y = 0.0f;
        m_player.m_yaw = e.yaw;
        return to * std::min(1.0f, dt * 14.0f); // Most of the way in the first few steps
    }

    void Game::updateBackstab() {
        const PlayerRules& pr = rules.player;
        const int target = m_player.m_riposteTarget;
        if (m_player.m_projectileFired || m_player.m_actionTime < pr.backstabHit || target < 0 ||
            std::size_t(target) >= m_enemies.size())
            return;
        m_player.m_projectileFired = true;
        Enemy& e = m_enemies[std::size_t(target)];
        if (!e.alive()) return;
        float dmg =
            m_player.attackDamage(m_player.weaponDef().heavy) * weaponScaling(m_player.weapon()).backstab *
            (m_player.classDef().backstab + m_player.armorBackstabBonus()) * (e.caughtUnaware ? 1.5f : 1.0f);
        dmg *= 1.0f + 0.5f * m_player.relicScale(Relic::AssassinMark) +
               (m_player.hasRelic(Relic::AbyssalEye) ? 0.5f : 0.0f) + m_player.bonus(Bonus::Critical);
        m_hitstop = std::max(m_hitstop, 0.16f);
        m_events.push_back({EventKind::Critical, e.position + glm::vec3(0, 1.2f, 0), 0});
        damageEnemy(std::size_t(target), dmg, true, m_player.m_position, true);
        relicsOnBlow(std::size_t(target), false, true);
        e.knockback *= 0.25f; // A stumble, not a shove out of the hero's reach
    }

    void Game::updateAttack() {
        const PlayerRules& pr = rules.player;
        const WeaponDef& w = m_player.weaponDef();
        // Riposte on a parried enemy: the heavy's damage times riposteDamage and the weapon's / class's
        // backstab
        if (m_player.m_action == PlayerAction::Riposte) {
            if (!m_player.m_projectileFired && m_player.m_actionTime >= pr.riposteHit) {
                m_player.m_projectileFired = true;
                if (m_player.m_riposteTarget >= 0 &&
                    std::size_t(m_player.m_riposteTarget) < m_enemies.size()) {
                    Enemy& e = m_enemies[std::size_t(m_player.m_riposteTarget)];
                    if (e.alive()) {
                        float dmg = m_player.attackDamage(w.heavy) * pr.riposteDamage *
                                    (weaponScaling(m_player.weapon()).backstab / 2.0f) *
                                    (m_player.classDef().backstab + m_player.armorBackstabBonus());
                        dmg *= 1.0f + 0.5f * m_player.relicScale(Relic::AssassinMark) +
                               (m_player.hasRelic(Relic::AbyssalEye) ? 0.5f : 0.0f) +
                               m_player.bonus(Bonus::Critical);
                        m_hitstop = std::max(m_hitstop, 0.16f);
                        m_events.push_back({EventKind::Critical, e.position + glm::vec3(0, 1.2f, 0), 1});
                        damageEnemy(std::size_t(m_player.m_riposteTarget), dmg, true, m_player.m_position,
                                    true);
                        relicsOnBlow(std::size_t(m_player.m_riposteTarget), false, true);
                    }
                }
            }
            if (m_player.m_actionTime >= pr.riposteTime) m_player.m_action = PlayerAction::Move;
            return;
        }
        const bool heavy = m_player.m_action == PlayerAction::HeavyAttack;
        const AttackDef& a = m_player.currentAttack();
        // The last light of a chain hits like a heavy (staggers, knocks back further)
        const bool finisher = m_player.finisher();
        const Moveset& moves = movesetDef(w.family);
        // Heavies grow with their charge; a full one always staggers
        const float charged = heavy ? 1.0f + moves.chargeDamage * m_player.m_charge : 1.0f;
        const float weight = moves.weight * (heavy ? 1.5f + 0.5f * m_player.m_charge
                                             : finisher || m_player.m_move == Move::Run ? 1.4f
                                                                                        : 1.0f);

        // Staves and wands: one projectile per cast, released at hitStart
        if (w.grip == Grip::Magic) {
            if (!m_player.m_projectileFired && m_player.m_actionTime >= a.hitStart) {
                m_player.m_projectileFired = true;
                const glm::vec3 from =
                    m_player.m_position + glm::vec3(0.0f, 1.4f, 0.0f) +
                    glm::vec3(std::sin(m_player.m_yaw), 0, std::cos(m_player.m_yaw)) * 0.7f;
                // Soft aim: the nearest enemy within a narrow cone
                glm::vec3 dir(std::sin(m_player.m_yaw), 0.0f, std::cos(m_player.m_yaw));
                float best = 18.0f;
                for (const Enemy& e : m_enemies) {
                    if (!e.alive()) continue;
                    const float d = flatDistance(e.position, m_player.m_position);
                    if (d < best && inReach(m_player.m_position, m_player.m_yaw, e.position, 18.0f, 30.0f)) {
                        best = d;
                        dir = glm::normalize(e.position +
                                             glm::vec3(0, chestHeight(rules.stats(e.kind).scale), 0) - from);
                    }
                }
                const float dmg = m_player.attackDamage(a) * charged;
                // Heavy spells: a nova (an area around the hero) or a fan of three bolts, by weapon
                if (heavy && w.magicHeavy == MagicHeavy::Nova) {
                    for (std::size_t i = 0; i < m_enemies.size(); ++i)
                        if (m_enemies[i].alive() && flatDistance(m_enemies[i].position, m_player.m_position) <
                                                        a.reach + rules.stats(m_enemies[i].kind).radius) {
                            damageEnemy(i, dmg, true, m_player.m_position);
                            applyWeaponStatus(i, w.status);
                            relicsOnBlow(i, false, m_player.m_charge >= 1.0f);
                        }
                    m_hitstop = std::max(m_hitstop, 0.08f);
                    m_events.push_back({EventKind::Nova, m_player.m_position, int(a.reach * 10.0f)});
                } else if (heavy && w.magicHeavy == MagicHeavy::Spread) {
                    for (const float spread : {-0.26f, 0.0f, 0.26f}) {
                        const glm::vec3 d =
                            glm::vec3(glm::cos(spread) * dir.x + glm::sin(spread) * dir.z, dir.y,
                                      -glm::sin(spread) * dir.x + glm::cos(spread) * dir.z);
                        m_bolts.push_back({from, glm::normalize(d) * w.boltSpeed, dmg, 2.0f, true,
                                           BoltKind::Magic, w.status});
                    }
                } else {
                    m_bolts.push_back({from, dir * w.boltSpeed, dmg, 2.0f, true, BoltKind::Magic, w.status});
                    if (m_player.hasRelic(Relic::SpellEcho)) {
                        const float spread = 0.14f;
                        const glm::vec3 d(glm::cos(spread) * dir.x + glm::sin(spread) * dir.z, dir.y,
                                          -glm::sin(spread) * dir.x + glm::cos(spread) * dir.z);
                        m_bolts.push_back({from, glm::normalize(d) * w.boltSpeed, dmg * 0.7f, 2.0f, true,
                                           BoltKind::Magic, w.status});
                    }
                }
                m_events.push_back({EventKind::EnemyCast, from, 1});
            }
            // Melee: during the active frames, every enemy within reach and inside the swing's cone is hit
            // once
        } else if (m_player.m_actionTime >= a.hitStart && m_player.m_actionTime < a.hitEnd) {
            bool landed = false;
            for (std::size_t i = 0; i < m_enemies.size(); ++i) {
                const Enemy& e = m_enemies[i];
                if (!e.alive() || m_player.m_hitThisSwing[i]) continue;
                const float reach = a.reach + rules.stats(e.kind).radius;
                if (!inReach(m_player.m_position, m_player.m_yaw, e.position, reach, a.cone)) continue;
                m_player.m_hitThisSwing[i] = true;
                // Backstabs are their own action (startBackstab): a swing from behind is an ordinary blow.
                // Armoured elites take half damage from the front
                const float angleFromFront =
                    std::abs(wrapAngle(yawOf(m_player.m_position - e.position) - e.yaw));
                float dmg = m_player.attackDamage(a) * charged;
                if (e.is(Elite::Armored) && angleFromFront < glm::radians(90.0f)) dmg *= 0.5f;
                landed = true;
                damageEnemy(i, dmg, heavy || finisher || m_player.m_move == Move::Run, m_player.m_position,
                            false, weight);
                applyWeaponStatus(i, w.status);
                relicsOnBlow(i, finisher, heavy && m_player.m_charge >= 1.0f);
            }
            // Barrels and crates break
            for (std::size_t b = 0; b < m_dungeon.breakables().size(); ++b) {
                if (m_dungeon.propBroken(int(b))) continue;
                const glm::vec3 p = m_dungeon.breakables()[b].position;
                if (!inReach(m_player.m_position, m_player.m_yaw, p, a.reach + 0.9f, a.cone)) continue;
                breakProp(int(b));
                landed = true;
            }
            // Something was hit: Stamina Leech refills a little, and the game freezes for a few frames
            // (hitstop), longer for heavier blows. That freeze is most of what makes a hit feel solid
            if (landed) {
                m_player.m_shadowBonusTimer = 0.0f;
                if (m_player.hasRelic(Relic::StaminaLeech))
                    m_player.m_stamina =
                        std::min(m_player.maxStamina(),
                                 m_player.m_stamina + 6.0f * m_player.relicScale(Relic::StaminaLeech));
                m_hitstop = std::max(m_hitstop, std::clamp(0.045f * weight, 0.03f, 0.13f));
            }
            // Echo Strike: the finisher's shockwave
            if (finisher && m_player.hasRelic(Relic::EchoStrike) && !m_player.m_projectileFired) {
                m_player.m_projectileFired = true;
                for (std::size_t i = 0; i < m_enemies.size(); ++i)
                    if (m_enemies[i].alive() && !m_player.m_hitThisSwing[i] &&
                        flatDistance(m_enemies[i].position, m_player.m_position) < 3.5f)
                        damageEnemy(i, 25.0f * m_player.damageMultiplier(), true, m_player.m_position);
                m_events.push_back({EventKind::Shockwave, m_player.m_position});
                if (m_player.hasRelic(Relic::EchoStorm)) looseBolts(m_player.m_position, 5);
            }
        }
        // The attack is over: continue the combo if the next light was pressed in time and there is stamina
        if (m_player.m_actionTime >= a.time) {
            // The light out of a roll or a run opens the chain: its first blow is the one after
            const int next = m_player.m_move == Move::Chain ? m_player.m_comboStep + 1 : 0;
            if (m_player.m_action == PlayerAction::LightAttack && m_player.m_comboQueued &&
                next < w.comboLength && spend(m_player.attackCost(w.combo[std::size_t(next)]))) {
                m_player.m_comboStep = next;
                m_player.m_move = Move::Chain;
                m_player.m_actionTime = 0.0f;
                m_player.m_comboQueued = false;
                m_player.m_projectileFired = false;
                m_player.m_relicsClosed = m_player.m_relicsStrong = false;
                std::fill(m_player.m_hitThisSwing.begin(), m_player.m_hitThisSwing.end(), false);
                if (m_player.m_lockOn) {
                    // Keep facing the target through the combo (set by the view's lockYaw last step)
                }
                m_events.push_back({EventKind::Attack, m_player.m_position, 0});
            } else {
                m_player.m_action = PlayerAction::Move;
                m_player.m_comboStep = 0;
                m_player.m_comboQueued = false;
            }
        }
    }

    // Damage to a creature: knockback away from the source (bosses barely move), Blood Fang's heal, then
    // death or a possible stagger. Creatures without poise stagger on heavy blows, criticals, or when caught
    // unaware; the others stagger when the damage soaked passes their poise (Rules.h, EnemyStats::poise)
    void Game::damageEnemy(std::size_t index, float damage, bool heavy, const glm::vec3& from, bool critical,
                           float weight) {
        Enemy& e = m_enemies[index];
        if (!e.alive()) return;
        const EnemyStats& stats = rules.stats(e.kind);
        // A wound that bursts comes from the creature itself: relics don't add to it
        if (from != e.position) damage *= 1.0f + m_player.foeBonus(e);
        damage = reactToBlow(index, damage, heavy, critical);
        e.health -= damage;
        if (heavy && from == m_player.m_position && m_player.hasRelic(Relic::Executioner) &&
            !isBoss(e.kind) && e.health < e.maxHealth * rules.status.executeBelow)
            e.health = 0.0f;
        e.memory = 8.0f;
        e.lastSeen = m_player.m_position;
        if (weight <= 0.0f) weight = critical ? 1.8f : heavy ? 1.4f : 0.8f;
        const float push =
            (heavy ? 6.0f : 3.0f) * std::clamp(weight, 0.7f, 1.6f) * (isBoss(e.kind) ? 0.25f : 1.0f);
        const glm::vec3 direction = flatDir(from, e.position);
        e.knockback = direction * push;
        if (m_player.hasRelic(Relic::BloodFang) && from == m_player.m_position)
            m_player.m_health = std::min(m_player.maxHealth(),
                                         m_player.m_health + 3.0f * m_player.relicScale(Relic::BloodFang));
        m_events.push_back({EventKind::EnemyHit, e.position + glm::vec3(0, chestHeight(stats.scale), 0),
                            int(damage), int(index), critical ? std::max(weight, 1.8f) : weight, direction});
        if (e.health <= 0.0f) {
            killEnemy(index);
            return;
        }
        alertNear(e.position, 8.0f);
        if (e.state == EnemyState::Parried || e.state == EnemyState::Backstabbed) return; // Still open / held
        bool stagger = false, broken = false;
        if (stats.poise <= 0.0f) {
            stagger = heavy || critical || !e.aggressive();
        } else {
            // Apply WeaponDef::stagger (blunt weapons break poise faster!) and Poise Breaker relic
            const float staggerMult = (from == m_player.m_position ? m_player.weaponDef().stagger : 1.0f) *
                                      (1.0f + 0.5f * m_player.relicScale(Relic::PoiseBreaker));
            e.poiseDamage += damage * (critical ? 2.0f : 1.0f) * staggerMult;
            if (e.poiseDamage >= stats.poise) {
                stagger = broken = true;
                e.poiseDamage = 0.0f;
            }
        }
        if (stagger) {
            e.state = EnemyState::Stagger;
            e.timer = 0.0f;
            e.combo = 0;
            e.path.clear();
            m_events.push_back({EventKind::EnemyStaggered, e.position, broken ? 1 : 0});
        } else if (!e.attacking() && e.state != EnemyState::Recover) {
            e.state = EnemyState::Chase;
            e.timer = 0.0f;
        }
    }

    // A creature dies: souls (more for elites and with some relics, less for summons), a chance of dropping
    // gear (elites) or a heal, the Volatile elite's fuse, and for bosses the end of their summons and maybe
    // the run's victory. Drops come from a seeded generator, so the same run drops the same things
    void Game::killEnemy(std::size_t index) {
        Enemy& e = m_enemies[index];
        e.state = EnemyState::Dead;
        e.timer = 0.0f;
        e.knockback *= isBoss(e.kind) ? 0.5f : 1.5f; // The last blow throws the body
        float souls = float(rules.scaledSouls(e.kind, m_depth));
        if (e.champion)
            souls *= rules.champion.souls;
        else if (e.elite != Elite::None)
            souls *= e.elite2 != Elite::None ? 4.0f : 2.5f;
        if (e.summoned) souls *= 0.3f;
        souls *= 1.0f + 0.5f * m_player.relicScale(Relic::SoulSiphon);
        if (m_player.hasRelic(Relic::HollowCrown)) souls *= 1.5f;
        souls *= 1.0f + m_player.bonus(Bonus::Souls);
        if (m_player.m_soulLure) souls *= rules.items.lureSouls;
        m_player.m_souls += int(souls);
        ++m_kills;
        if (m_player.hasRelic(Relic::VampirePact))
            m_player.m_health =
                std::min(m_player.maxHealth(), m_player.m_health + m_player.maxHealth() * 0.1f);
        m_events.push_back({EventKind::EnemyKilled, e.position, int(souls), int(index)});
        trigger(On::Kill, int(index));
        mge::Pcg32 rng(mge::hash3i(int(m_runSeed), m_depth, int(index), 0xd20bu));
        if (e.is(Elite::Explosive)) e.fuse = rules.explosionFuse;
        if (e.elite != Elite::None && rng.nextFloat01() < 0.35f) {
            if (rng.nextFloat01() < 0.5f)
                m_armorPickups.push_back({e.position, randomArmor(rng.nextU32()), false});
            else
                m_weaponPickups.push_back({e.position, WeaponId(rng.nextBounded(kWeaponCount)), false});
        } else if (!isBoss(e.kind) && rng.nextFloat01() < 0.08f)
            m_pickups.push_back(
                {e.position + glm::vec3(0, 0.3f, 0), PickupKind::Heal, int(m_player.maxHealth() * 0.12f)});
        if (e.champion) {
            m_events.push_back({EventKind::ChampionSlain, e.position, m_depth});
            offerRelics(RelicSource::Challenge, 80);
        }
        if (isBoss(e.kind)) {
            m_events.push_back({EventKind::BossDefeated, e.position, m_depth});
            for (Enemy& other : m_enemies)
                if (other.summoned && other.alive()) {
                    other.state = EnemyState::Dead;
                    other.timer = 0.0f;
                }
            if (m_depth >= kFinalDepth) {
                m_outcome = RunOutcome::Victory;
                m_events.push_back({EventKind::Victory, e.position});
            }
        }
    }

    // The hero breaks a barrel or a crate: souls or a heal inside, now and then
    void Game::breakProp(int prop) {
        const glm::vec3 p = m_dungeon.breakables()[std::size_t(prop)].position;
        m_dungeon.breakProp(prop);
        m_events.push_back({EventKind::PropBroken, p, prop});
        mge::Pcg32 rng(mge::hash3i(int(m_runSeed), m_depth, prop, 0xb4e4u));
        const float roll = rng.nextFloat01();
        if (roll < 0.55f)
            m_pickups.push_back({p + glm::vec3(0, 0.3f, 0), PickupKind::Souls, 10 + 6 * m_depth});
        else if (roll < 0.75f)
            m_pickups.push_back(
                {p + glm::vec3(0, 0.3f, 0), PickupKind::Heal, int(m_player.maxHealth() * 0.12f)});
    }

    // An explosion: hurts every creature (and maybe the hero) within `radius`, breaks props
    void Game::explode(const glm::vec3& position, float radius, float damage, bool hurtsPlayer,
                       std::string_view cause) {
        m_events.push_back({EventKind::Explosion, position, int(radius * 10.0f)});
        for (std::size_t i = 0; i < m_enemies.size(); ++i)
            if (m_enemies[i].alive() && flatDistance(m_enemies[i].position, position) < radius)
                damageEnemy(i, damage, true, position);
        if (hurtsPlayer && flatDistance(m_player.m_position, position) < radius) {
            if (!m_player.invulnerable()) m_lastHurt = cause;
            hitPlayer(damage, position, true);
        }
        for (std::size_t b = 0; b < m_dungeon.breakables().size(); ++b)
            if (!m_dungeon.propBroken(int(b)) &&
                flatDistance(m_dungeon.breakables()[b].position, position) < radius) {
                m_dungeon.breakProp(int(b));
                m_events.push_back({EventKind::PropBroken, m_dungeon.breakables()[b].position, int(b)});
            }
    }

    // Moves every projectile: bolts fly straight, firebombs arc under gravity and burst on landing. They stop
    // at walls; the hero's hit creatures, the creatures' hit the hero (rolling through them dodges)
    void Game::updateBolts() {
        m_bolts.insert(m_bolts.end(), m_newBolts.begin(), m_newBolts.end());
        m_newBolts.clear();
        const float dt = kStep;
        std::vector<Bolt>
            bursts; // Firebombs / frost flasks / acid bombs that landed (burst() may add hazards)
        for (Bolt& b : m_bolts) {
            const bool arc = b.kind == BoltKind::Firebomb || b.kind == BoltKind::FrostFlask ||
                             b.kind == BoltKind::AcidBomb;
            if (arc) b.velocity.y -= rules.items.gravity * dt;
            const glm::vec3 step = b.velocity * dt;
            const float len = glm::length(step);
            b.life -= dt;
            const bool landed = arc && b.position.y + step.y <= m_player.m_position.y;
            if (landed ||
                (len > 0.0f && m_dungeon.collider().raycast(mge::Ray(b.position, step / len), len)) ||
                (b.life <= 0.0f && arc)) {
                b.life = 0.0f;
                if (arc)
                    bursts.push_back(b);
                else
                    m_events.push_back({EventKind::BoltFizzled, b.position});
                continue;
            }
            b.position += step;
            if (b.fromPlayer) {
                for (std::size_t i = 0; i < m_enemies.size(); ++i) {
                    const Enemy& e = m_enemies[i];
                    const float scale = rules.stats(e.kind).scale;
                    if (!e.alive() ||
                        glm::length(b.position - (e.position + glm::vec3(0, chestHeight(scale), 0))) >
                            rules.boltRadius + rules.stats(e.kind).radius + 0.3f * scale)
                        continue;
                    b.life = 0.0f;
                    if (arc) {
                        bursts.push_back(b);
                        break;
                    }
                    damageEnemy(i, b.damage, false, b.position - b.velocity);
                    if (b.kind == BoltKind::VenomDart)
                        applyStatus(i, Status::Poison, rules.items.venomTime,
                                    rules.items.venomDps *
                                        (1.0f + rules.items.perDepth * float(m_depth - 1)));
                    applyWeaponStatus(i, b.status);
                    if (b.kind == BoltKind::Magic) relicsOnBlow(i, false, false);
                    if (m_player.hasRelic(Relic::StaminaLeech))
                        m_player.m_stamina =
                            std::min(m_player.maxStamina(),
                                     m_player.m_stamina + 4.0f * m_player.relicScale(Relic::StaminaLeech));
                    m_hitstop = std::max(m_hitstop, 0.03f);
                    m_events.push_back({EventKind::BoltHit, b.position, 1});
                    break;
                }
                continue;
            }
            const glm::vec3 chest = m_player.m_position + glm::vec3(0.0f, 1.1f, 0.0f);
            if (!m_player.dead() &&
                glm::length(b.position - chest) < rules.boltRadius + rules.player.radius + 0.2f) {
                b.life = 0.0f;
                if (arc) {
                    bursts.push_back(b);
                    continue;
                }
                if (m_player.invulnerable()) continue; // Rolled through
                m_lastHurt = b.shooter != EnemyKind::Count ? rules.stats(b.shooter).name : "a bolt";
                hitPlayer(b.damage, b.position - b.velocity);
                m_events.push_back({EventKind::BoltHit, b.position, 0});
            }
        }
        m_bolts.erase(
            std::remove_if(m_bolts.begin(), m_bolts.end(), [](const Bolt& b) { return b.life <= 0.0f; }),
            m_bolts.end());
        for (const Bolt& b : bursts) burst(b);
    }

    // Fire on the ground burns whoever stands in it every step, then goes out. The creatures' fire hurts the
    // hero; the hero's (relics, firebombs) hurts the creatures. It sets them alight
    // (Status::Burning), so fires that overlap burn like one: a pile of them lasts, but hurts no more
    void Game::updateHazards() {
        const float dt = kStep;
        bool heroBurned = false;
        for (Hazard& h : m_hazards) {
            h.life -= dt;
            if (h.hurtsPlayer) {
                if (!heroBurned && !m_player.dead() && !m_player.invulnerable() &&
                    flatDistance(h.position, m_player.m_position) < h.radius + rules.player.radius) {
                    heroBurned = true;
                    m_player.m_health -= rules.fireDps * dt;
                    if (m_player.m_health <= 0.0f) {
                        m_player.m_health = 0.5f;
                        m_lastHurt = "fire";
                        hitPlayer(1.0f, h.position, true);
                    }
                }
                continue;
            }
            for (std::size_t i = 0; i < m_enemies.size(); ++i)
                if (m_enemies[i].alive() && flatDistance(h.position, m_enemies[i].position) <
                                                h.radius + rules.stats(m_enemies[i].kind).radius)
                    applyStatus(i, Status::Burning, rules.status.burnLinger,
                                rules.fireDps * m_player.damageMultiplier(DamageType::Magic));
        }
        m_hazards.erase(std::remove_if(m_hazards.begin(), m_hazards.end(),
                                       [](const Hazard& h) { return h.life <= 0.0f; }),
                        m_hazards.end());
    }

} // namespace hd
