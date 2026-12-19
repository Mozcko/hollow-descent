// The hero's own rules: stats from levels, race, gear and relics, its attacks' numbers, and its state
// machine (moving, rolling, attacking, blocking, drinking...), which reads the world through Game
#include "game/Player.h"

#include "game/Game.h"
#include "game/GameMath.h"

#include <mge/core/Random.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    float Player::maxHealth() const {
        const PlayerRules& pr = rules.player;
        return raceDef().health * (pr.baseHealth + pr.healthPerVigor * float(level(Stat::Vigor))) +
               30.0f * relicScale(Relic::EmberHeart);
    }

    float Player::maxStamina() const {
        return rules.player.baseStamina + rules.player.staminaPerEndurance * float(level(Stat::Endurance));
    }

    int Player::maxFlasks() const {
        if (hasRelic(Relic::VampirePact)) return 0;
        return rules.player.flasks + relicCopies(Relic::DeepFlask);
    }

    float Player::damageMultiplier(DamageType type) const {
        const float race = type == DamageType::Magic ? raceDef().magicDamage : raceDef().physicalDamage;
        float m = race;
        m *= 1.0f + 0.15f * relicScale(Relic::Whetstone);
        if (m_oilTimer > 0.0f) m *= rules.items.oilDamage;
        if (hasRelic(Relic::GlassSoul)) m *= 2.0f;
        if (hasRelic(Relic::HollowCrown)) m *= 1.3f;
        if (hasRelic(Relic::BerserkerBrand))
            m *= 1.0f + 0.5f * relicScale(Relic::BerserkerBrand) *
                            (1.0f - std::clamp(m_health / maxHealth(), 0.0f, 1.0f));
        return m;
    }

    float Player::moveSpeed() const {
        const PlayerRules& pr = rules.player;
        return pr.runSpeed * raceDef().speed * (pr.lightSpeed - pr.loadSpeedLoss * loadFactor()) *
               (1.0f + 0.1f * relicScale(Relic::SwiftBoots));
    }

    int Player::levelsBought() const {
        int n = 0;
        for (const int l : m_levels) n += l;
        return n;
    }

    float Player::attributeFactor(WeaponId w) const {
        const PlayerRules& pr = rules.player;
        const WeaponScaling& ws = weaponScaling(w);
        float bonus = 0.0f;
        int missing = 0;
        for (std::size_t i = 0; i < 3; ++i) {
            const int have = level(Stat(int(Stat::Strength) + int(i)));
            const int need = ws.requirement[i];
            if (have < need)
                missing += need - have;
            else
                bonus += ws.scaling[i] * float(have - need);
        }
        const float penalty = std::max(pr.minRequirementFactor, 1.0f - pr.penaltyPerMissing * float(missing));
        return (1.0f + pr.damagePerPoint * bonus) * penalty;
    }

    bool Player::meetsRequirements(WeaponId w) const {
        const WeaponScaling& ws = weaponScaling(w);
        for (std::size_t i = 0; i < 3; ++i)
            if (level(Stat(int(Stat::Strength) + int(i))) < ws.requirement[i]) return false;
        return true;
    }

    DamageType Player::weaponDamageType() const {
        return weaponDef().grip == Grip::Magic ? DamageType::Magic : DamageType::Physical;
    }

    float Player::defence() const {
        float d = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) d += armorDef(a).defence;
        return d;
    }

    float Player::poise() const {
        float p = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) p += armorDef(a).poise;
        return p * classDef().poise;
    }

    float Player::equipLoad() const {
        float w = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) w += armorDef(a).weight;
        return w;
    }

    float Player::loadFactor() const {
        return std::clamp(equipLoad() / rules.player.heavyLoad, 0.0f, 1.0f);
    }

    float Player::rollSpeed() const {
        const PlayerRules& pr = rules.player;
        return pr.rollSpeed * (pr.lightRoll - pr.loadRollLoss * loadFactor());
    }

    float Player::attackDamage(const AttackDef& a) const {
        return a.damage * damageMultiplier(weaponDamageType()) * attributeFactor(weapon()) *
               Rules::forgeDamage(weaponLevel());
    }

    float Player::attackCost(const AttackDef& a) const {
        return a.cost * (weaponDef().grip == Grip::Magic ? classDef().spellCost : 1.0f);
    }

    const AttackDef& Player::currentAttack() const {
        const WeaponDef& w = weaponDef();
        if (m_action == PlayerAction::LightAttack) return w.combo[std::size_t(std::clamp(m_comboStep, 0, 2))];
        return w.heavy;
    }

    std::vector<Relic> Player::relics() const {
        std::vector<Relic> out;
        for (int i = 0; i < kRelicCount; ++i)
            if (hasRelic(Relic(i))) out.push_back(Relic(i));
        return out;
    }

    bool Player::invulnerable() const {
        if (m_action == PlayerAction::Riposte) return true;
        const float end = rules.player.rollIFrameEnd + 0.12f * relicScale(Relic::FeatherStep);
        return m_action == PlayerAction::Roll && m_actionTime >= rules.player.rollIFrameStart &&
               m_actionTime < end;
    }

    bool Player::parrying() const {
        const PlayerRules& pr = rules.player;
        const float window = pr.parryWindow + (canBlock() ? 0.0f : pr.bareParryBonus);
        return m_action == PlayerAction::Parry && m_actionTime >= pr.parryStart &&
               m_actionTime < pr.parryStart + window;
    }

    void Player::update(Game& game, const Input& input) {
        const PlayerRules& pr = rules.player;
        const float dt = Game::kStep;
        const bool attacking = m_action == PlayerAction::LightAttack || m_action == PlayerAction::HeavyAttack;
        m_actionTime += attacking ? dt * raceDef().attackSpeed : dt;
        m_staminaCooldown = std::max(0.0f, m_staminaCooldown - dt);
        m_poiseTimer += dt;
        if (m_poiseTimer >= pr.poiseRecovery) m_poiseDamage = 0.0f;
        m_oilTimer = std::max(0.0f, m_oilTimer - dt);
        m_wardTimer = std::max(0.0f, m_wardTimer - dt);
        m_draughtTimer = std::max(0.0f, m_draughtTimer - dt);
        m_lockOn = input.lockOn;
        if (m_action == PlayerAction::Dead) return;
        const glm::vec2 move = glm::length(input.move) > 1.0f ? glm::normalize(input.move) : input.move;
        const float rollCost =
            pr.rollCost * classDef().rollCost * (1.0f - 0.25f * relicScale(Relic::SwiftBoots));
        auto startRoll = [&] {
            m_action = PlayerAction::Roll;
            m_actionTime = 0.0f;
            m_comboStep = 0;
            m_comboQueued = false;
            m_rollDirection =
                glm::length(move) > 0.1f ? glm::normalize(move) : glm::vec2(std::sin(m_yaw), std::cos(m_yaw));
            m_yaw = std::atan2(m_rollDirection.x, m_rollDirection.y);
            game.m_events.push_back({EventKind::Rolled, m_position});
        };
        auto faceAttack = [&] {
            if (input.lockOn)
                m_yaw = input.lockYaw;
            else if (glm::length(move) > 0.1f)
                m_yaw = std::atan2(move.x, move.y);
        };
        auto beginAttack = [&](PlayerAction action, int step) {
            m_action = action;
            m_actionTime = 0.0f;
            m_comboStep = step;
            m_comboQueued = false;
            m_projectileFired = false;
            std::fill(m_hitThisSwing.begin(), m_hitThisSwing.end(), false);
            faceAttack();
            game.m_events.push_back(
                {EventKind::Attack, m_position, action == PlayerAction::HeavyAttack ? 1 : 0});
        };

        // Start actions (only from free movement)
        if (m_action == PlayerAction::Move) {
            if (input.roll && game.spend(rollCost)) {
                startRoll();
            } else if (input.light) {
                // A riposte on a parried enemy in front, else the first light of the combo
                int target = -1;
                for (std::size_t i = 0; i < game.m_enemies.size(); ++i) {
                    const Enemy& e = game.m_enemies[i];
                    if (e.state == EnemyState::Parried &&
                        inReach(m_position, input.lockOn ? input.lockYaw : m_yaw, e.position,
                                2.4f + rules.stats(e.kind).radius, 120.0f))
                        target = int(i);
                }
                if (target >= 0) {
                    m_action = PlayerAction::Riposte;
                    m_actionTime = 0.0f;
                    m_riposteTarget = target;
                    m_yaw = yawOf(game.m_enemies[std::size_t(target)].position - m_position);
                    game.m_events.push_back({EventKind::Attack, m_position, 2});
                } else if (input.block && canParry()) {
                    if (game.spend(pr.parryCost)) {
                        m_action = PlayerAction::Parry;
                        m_actionTime = 0.0f;
                        m_comboStep = 0;
                        faceAttack();
                        game.m_events.push_back({EventKind::Attack, m_position, 3});
                    }
                } else if (game.spend(attackCost(weaponDef().combo[0]))) {
                    beginAttack(PlayerAction::LightAttack, 0);
                }
            } else if (input.heavy && game.spend(attackCost(weaponDef().heavy))) {
                beginAttack(PlayerAction::HeavyAttack, 0);
            } else if (input.flask) {
                if (m_flasks > 0) {
                    m_action = PlayerAction::Flask;
                    m_actionTime = 0.0f;
                    m_flaskHealed = false;
                    --m_flasks;
                    game.m_events.push_back({EventKind::FlaskUsed, m_position, m_flasks});
                } else {
                    game.m_events.push_back({EventKind::FlaskEmpty, m_position});
                }
            } else if (input.item) {
                if (m_selected == Consumable::Count || consumables(m_selected) == 0) {
                    game.m_events.push_back({EventKind::NoConsumable, m_position});
                } else {
                    const bool thrown = consumableInfo(m_selected).thrown;
                    m_action = thrown ? PlayerAction::Throw : PlayerAction::UseItem;
                    m_actionTime = 0.0f;
                    m_using = m_selected;
                    m_itemDone = false;
                    if (thrown) faceAttack();
                    --m_consumables[std::size_t(m_selected)];
                    if (consumables(m_selected) == 0) { // The next kind in the bag, if any
                        for (int k = 1; k <= kConsumableCount; ++k) {
                            const Consumable next = Consumable((int(m_selected) + k) % kConsumableCount);
                            if (consumables(next) > 0) {
                                m_selected = next;
                                break;
                            }
                        }
                    }
                }
            } else if (input.swap && otherWeapon() != WeaponId::Count) {
                m_slot = 1 - m_slot;
                m_comboStep = 0;
                game.m_events.push_back({EventKind::WeaponSwapped, m_position, int(weapon())});
            } else if (input.interact) {
                const int depthBefore = game.m_depth;
                game.interact();
                if (game.m_depth != depthBefore) return;
            }
        } else if (m_action == PlayerAction::LightAttack || m_action == PlayerAction::HeavyAttack) {
            const AttackDef& a = currentAttack();
            // Buffer the next light; cancel the recovery into a roll
            if (input.light && m_action == PlayerAction::LightAttack && m_actionTime >= a.hitStart)
                m_comboQueued = true;
            if (input.roll && m_actionTime > a.hitEnd + 0.05f && game.spend(rollCost)) startRoll();
        }
        m_blocking = input.block && canBlock() && m_action == PlayerAction::Move;

        // Regeneration after the action checks: an empty bar stays empty this step
        if ((m_action == PlayerAction::Move || m_action == PlayerAction::Flask) && m_staminaCooldown <= 0.0f)
            m_stamina = std::min(
                maxStamina(), m_stamina + pr.staminaRegen * (m_blocking ? pr.blockRegenFactor : 1.0f) *
                                              (m_draughtTimer > 0.0f ? rules.items.draughtRegen : 1.0f) * dt);

        glm::vec3 delta{0.0f};
        switch (m_action) {
        case PlayerAction::Move:
            if (input.lockOn) m_yaw = approachAngle(m_yaw, input.lockYaw, 14.0f * dt);
            if (glm::length(move) > 0.05f) {
                if (!m_blocking && !input.lockOn)
                    m_yaw = approachAngle(m_yaw, std::atan2(move.x, move.y), 12.0f * dt);
                delta = glm::vec3(move.x, 0.0f, move.y) * (m_blocking ? pr.blockSpeed : moveSpeed()) * dt;
            }
            break;
        case PlayerAction::Roll:
            delta = glm::vec3(m_rollDirection.x, 0.0f, m_rollDirection.y) * rollSpeed() * dt *
                    (1.0f - m_actionTime / pr.rollTime * 0.5f);
            if (hasRelic(Relic::EmberTrail)) {
                m_emberTimer -= dt;
                if (m_emberTimer <= 0.0f) {
                    m_emberTimer = 0.1f;
                    game.m_hazards.push_back({m_position, 1.0f, 2.5f, false});
                }
            }
            if (m_actionTime >= pr.rollTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::LightAttack:
        case PlayerAction::HeavyAttack:
        case PlayerAction::Riposte: {
            game.updateAttack();
            const bool riposte = m_action == PlayerAction::Riposte;
            if (m_action == PlayerAction::LightAttack || m_action == PlayerAction::HeavyAttack || riposte) {
                const AttackDef& a = currentAttack();
                if (!riposte && m_actionTime >= a.hitStart && m_actionTime < a.hitEnd)
                    delta = glm::vec3(std::sin(m_yaw), 0.0f, std::cos(m_yaw)) * a.lunge * dt;
            }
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
        case PlayerAction::UseItem:
        case PlayerAction::Throw: {
            const ConsumableRules& ir = rules.items;
            const bool thrown = m_action == PlayerAction::Throw;
            if (!thrown && glm::length(move) > 0.05f)
                delta = glm::vec3(move.x, 0.0f, move.y) * pr.blockSpeed * 0.6f * dt;
            if (!m_itemDone && m_actionTime >= (thrown ? ir.throwAt : ir.useAt)) {
                m_itemDone = true;
                game.applyConsumable(m_using);
            }
            if (m_actionTime >= (thrown ? ir.throwTime : ir.useTime)) m_action = PlayerAction::Move;
            break;
        }
        case PlayerAction::Hit:
            if (m_actionTime >= pr.hitStunTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::GuardBreak:
            if (m_actionTime >= pr.guardBreakTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::Parry:
            if (m_actionTime >= pr.parryTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::Dead: return;
        }
        m_verticalSpeed = m_grounded ? -1.0f : std::max(m_verticalSpeed - 25.0f * dt, -30.0f);
        delta.y = m_verticalSpeed * dt;
        game.moveCapsule(m_position, delta, pr.radius, m_grounded);
        game.markSeen();
    }

} // namespace hd
