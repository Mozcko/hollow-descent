// The player: movement, interaction and the state machine
#include "game/Game.h"
#include "game/GameMath.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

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

    void Game::interact() {
        const float r = rules.player.interactRadius;
        switch (interaction()) {
        case Interaction::Chest:
            for (std::size_t i = 0; i < m_chests.size(); ++i) {
                Chest& c = m_chests[i];
                if (c.opened || flatDistance(m_position, c.position) >= r) continue;
                c.opened = true;
                const RelicSource source = c.kind == ChestKind::Golden   ? RelicSource::Treasure
                                           : c.kind == ChestKind::Shrine ? RelicSource::Shrine
                                                                         : RelicSource::Chest;
                offerRelics(source, int(i));
                m_events.push_back({EventKind::ChestOpened, c.position, int(c.kind)});
                break;
            }
            break;
        case Interaction::Weapon:
            for (WeaponPickup& w : m_weaponPickups) {
                if (w.taken || flatDistance(m_position, w.position) >= r * 0.8f) continue;
                // An empty hand takes it; otherwise it goes to the bag (changed at a bonfire)
                w.taken = true;
                const int empty = m_weapons[0] == WeaponId::Count   ? 0
                                  : m_weapons[1] == WeaponId::Count ? 1
                                                                    : -1;
                if (empty >= 0) {
                    m_weapons[std::size_t(empty)] = w.weapon;
                    m_weaponLevels[std::size_t(empty)] = w.level;
                    m_slot = empty;
                    m_comboStep = 0;
                } else {
                    m_storedWeapons.push_back({w.weapon, w.level});
                }
                m_events.push_back({EventKind::WeaponTaken, w.position, int(w.weapon)});
                break;
            }
            break;
        case Interaction::Armor:
            for (ArmorPickup& a : m_armorPickups) {
                if (a.taken || flatDistance(m_position, a.position) >= r * 0.8f) continue;
                a.taken = true;
                m_storedArmor.push_back(a.armor);
                m_events.push_back({EventKind::ArmorTaken, a.position, int(a.armor)});
                break;
            }
            break;
        case Interaction::Forge: m_events.push_back({EventKind::ForgeOpened, m_dungeon.forge()}); break;
        case Interaction::Altar:
            m_events.push_back({EventKind::ShopOpened, m_dungeon.altar(), int(Shop::Altar)});
            break;
        case Interaction::Merchant:
            m_events.push_back({EventKind::ShopOpened, m_dungeon.merchant(), int(Shop::Merchant)});
            break;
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
                m_events.push_back({EventKind::NeedBoss, m_dungeon.trapdoor()});
                break;
            }
            startFloor(m_depth + 1);
            m_events.push_back({EventKind::Descended, m_position, m_depth});
            break;
        case Interaction::None: break;
        }
    }

    void Game::updatePlayer(const Input& input) {
        const PlayerRules& pr = rules.player;
        const float dt = kStep;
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
            m_events.push_back({EventKind::Rolled, m_position});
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
            m_events.push_back({EventKind::Attack, m_position, action == PlayerAction::HeavyAttack ? 1 : 0});
        };

        // Start actions (only from free movement)
        if (m_action == PlayerAction::Move) {
            if (input.roll && spend(rollCost)) {
                startRoll();
            } else if (input.light) {
                // A riposte on a parried enemy in front, else the first light of the combo
                int target = -1;
                for (std::size_t i = 0; i < m_enemies.size(); ++i) {
                    const Enemy& e = m_enemies[i];
                    if (e.state == EnemyState::Parried &&
                        inReach(m_position, input.lockOn ? input.lockYaw : m_yaw, e.position,
                                2.4f + rules.stats(e.kind).radius, 120.0f))
                        target = int(i);
                }
                if (target >= 0) {
                    m_action = PlayerAction::Riposte;
                    m_actionTime = 0.0f;
                    m_riposteTarget = target;
                    m_yaw = yawOf(m_enemies[std::size_t(target)].position - m_position);
                    m_events.push_back({EventKind::Attack, m_position, 2});
                } else if (input.block && canParry()) {
                    if (spend(pr.parryCost)) {
                        m_action = PlayerAction::Parry;
                        m_actionTime = 0.0f;
                        m_comboStep = 0;
                        faceAttack();
                        m_events.push_back({EventKind::Attack, m_position, 3});
                    }
                } else if (spend(attackCost(weaponDef().combo[0]))) {
                    beginAttack(PlayerAction::LightAttack, 0);
                }
            } else if (input.heavy && spend(attackCost(weaponDef().heavy))) {
                beginAttack(PlayerAction::HeavyAttack, 0);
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
            } else if (input.item) {
                if (m_selected == Consumable::Count || consumables(m_selected) == 0) {
                    m_events.push_back({EventKind::NoConsumable, m_position});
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
                m_events.push_back({EventKind::WeaponSwapped, m_position, int(weapon())});
            } else if (input.interact) {
                const int depthBefore = m_depth;
                interact();
                if (m_depth != depthBefore) return;
            }
        } else if (m_action == PlayerAction::LightAttack || m_action == PlayerAction::HeavyAttack) {
            const AttackDef& a = currentAttack();
            // Buffer the next light; cancel the recovery into a roll
            if (input.light && m_action == PlayerAction::LightAttack && m_actionTime >= a.hitStart)
                m_comboQueued = true;
            if (input.roll && m_actionTime > a.hitEnd + 0.05f && spend(rollCost)) startRoll();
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
                    m_hazards.push_back({m_position, 1.0f, 2.5f, false});
                }
            }
            if (m_actionTime >= pr.rollTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::LightAttack:
        case PlayerAction::HeavyAttack:
        case PlayerAction::Riposte: {
            updateAttack();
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
                applyConsumable(m_using);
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
        moveCapsule(m_position, delta, pr.radius, m_grounded);
        markSeen();
    }

} // namespace hd
