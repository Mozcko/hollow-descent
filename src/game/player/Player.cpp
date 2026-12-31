// The hero's own rules: stats from levels, race, gear and relics, its attacks' numbers, and its state
// machine (moving, rolling, attacking, blocking, drinking...), which reads the world through Game
#include "game/player/Player.h"

#include "game/run/Game.h"
#include "game/core/GameMath.h"

#include <mge/core/Random.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    // Health: the race's multiplier times (base + per Vigor level), plus 30 per Ember Heart; Blood Oath takes
    // 30% off. Tune the numbers in Rules.h (PlayerRules::baseHealth / healthPerVigor, RaceDef::health).
    float Player::maxHealth() const {
        const PlayerRules& pr = rules.player;
        float h = raceDef().health * (pr.baseHealth + pr.healthPerVigor * float(level(Stat::Vigor))) +
                  30.0f * relicScale(Relic::EmberHeart);
        if (hasRelic(Relic::BloodOath)) h *= 0.7f;
        h *= std::max(0.2f, 1.0f + bonus(Bonus::HealthShare));
        if (sworn(Pact::Blood)) h *= rules.risk.bloodHealth;
        return std::max(1.0f, h);
    }

    // Stamina: base plus a fixed amount per Endurance level (PlayerRules).
    float Player::maxStamina() const {
        return std::max(30.0f, rules.player.baseStamina +
                                   rules.player.staminaPerEndurance * float(level(Stat::Endurance)) +
                                   bonus(Bonus::Stamina)) *
               (sworn(Pact::Thirst) ? rules.risk.thirstStamina : 1.0f);
    }

    // Estus-like flasks: the Vampire Pact takes them all (it heals on hits instead); each Deep Flask adds
    // one.
    int Player::maxFlasks() const {
        if (hasRelic(Relic::VampirePact)) return 0;
        return std::max(1, rules.player.flasks + relicCopies(Relic::DeepFlask) + int(bonus(Bonus::Flasks)) -
                               m_fewerFlasks - (sworn(Pact::Ash) ? 1 : 0));
    }

    // Everything that scales the hero's damage, multiplied together: the race (physical or magic), relics,
    // the weapon oil, and the Berserker Brand (up to +50% per copy as health runs out).
    float Player::damageMultiplier(DamageType type) const {
        const float race = type == DamageType::Magic ? raceDef().magicDamage : raceDef().physicalDamage;
        float m = race;
        m *= 1.0f + 0.15f * relicScale(Relic::Whetstone);
        if (type == DamageType::Magic) {
            m *= 1.0f + magicBonus() + 0.20f * relicScale(Relic::ArcaneLens);
            if (m_arcaneTimer > 0.0f) m *= rules.items.arcaneDamage;
        }
        if (m_oilTimer > 0.0f) m *= rules.items.oilDamage;
        if (m_shadowBonusTimer > 0.0f) m *= 1.4f;
        if (sworn(Pact::Blood)) m *= rules.risk.bloodDamage;
        if (hasRelic(Relic::GlassSoul)) m *= 2.0f;
        if (hasRelic(Relic::HollowCrown)) m *= 1.3f;
        if (hasRelic(Relic::BloodOath)) m *= 1.4f;
        if (hasRelic(Relic::BerserkerBrand))
            m *= 1.0f + 0.5f * relicScale(Relic::BerserkerBrand) *
                            (1.0f - std::clamp(m_health / maxHealth(), 0.0f, 1.0f));
        return m * std::max(0.1f, 1.0f + bonus(Bonus::Damage));
    }

    // Running speed in m/s: PlayerRules::runSpeed, scaled by the race, by armour weight (lightSpeed with no
    // armour, minus loadSpeedLoss at full load) and +10% per Swift Boots.
    float Player::moveSpeed() const {
        const PlayerRules& pr = rules.player;
        return pr.runSpeed * raceDef().speed * (pr.lightSpeed - pr.loadSpeedLoss * loadFactor()) *
               (1.0f + 0.1f * relicScale(Relic::SwiftBoots)) * std::max(0.4f, 1.0f + bonus(Bonus::Speed));
    }

    // How many attribute levels the hero has bought this run (the next level's price grows with it).
    int Player::levelsBought() const {
        int n = 0;
        for (const int l : m_levels) n += l;
        return n;
    }

    // How the attributes scale a weapon: every point above its requirement in Strength / Dexterity /
    // Intelligence adds damagePerPoint x that stat's scaling; every point missing takes penaltyPerMissing
    // off, down to minRequirementFactor. 1.0 = exactly the requirements.
    float Player::attributeFactor(WeaponId w) const {
        const PlayerRules& pr = rules.player;
        const WeaponScaling& ws = weaponScaling(w);
        float bonus = 0.0f;
        int missing = 0;
        for (std::size_t i = 0; i < 3; ++i) {
            // The three scaling stats are consecutive in the Stat enum: Strength, Dexterity, Intelligence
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

    // True when every requirement of the weapon is met (the inventory warns otherwise).
    bool Player::meetsRequirements(WeaponId w) const {
        const WeaponScaling& ws = weaponScaling(w);
        for (std::size_t i = 0; i < 3; ++i)
            if (level(Stat(int(Stat::Strength) + int(i))) < ws.requirement[i]) return false;
        return true;
    }

    // Staves and wands hit with magic; everything else is physical.
    DamageType Player::weaponDamageType() const {
        return weaponDef().grip == Grip::Magic ? DamageType::Magic : DamageType::Physical;
    }

    // Armour: each worn piece adds its defence (a fraction of the blow it absorbs, see Rules.h armour table).
    float Player::defence() const {
        float d = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) d += armorDef(a).defence;
        if (m_ironTimer > 0.0f) d += rules.items.ironDefence;
        if (hasRelic(Relic::LeadShackles)) d += 0.20f;
        if (hasRelic(Relic::AbyssalEye)) d -= 0.15f;
        d += bonus(Bonus::Defence);
        return d;
    }

    // Poise: how much damage the hero soaks before a blow staggers it; from the armour, scaled by the class.
    float Player::poise() const {
        float p = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) p += armorDef(a).poise;
        p += 12.0f * relicScale(Relic::StoneHeart);
        if (m_ironTimer > 0.0f) p += rules.items.ironPoise;
        if (hasRelic(Relic::LeadShackles)) p += 40.0f;
        p = std::max(0.0f, p + bonus(Bonus::Poise));
        return p * classDef().poise;
    }

    float Player::magicBonus() const {
        float b = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) b += armorDef(a).magicBonus;
        return b;
    }

    float Player::armorStaminaRegen() const {
        float b = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) b += armorDef(a).staminaRegen;
        return b;
    }

    float Player::armorBackstabBonus() const {
        float b = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) b += armorDef(a).backstabBonus;
        return b;
    }

    // Total weight of the worn armour.
    float Player::equipLoad() const {
        float w = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) w += armorDef(a).weight;
        return w;
    }

    // 0 = no armour, 1 = at or over PlayerRules::heavyLoad. Slows running and rolling.
    float Player::loadFactor() const {
        return std::clamp(equipLoad() / rules.player.heavyLoad, 0.0f, 1.0f);
    }

    // Roll speed: like running, heavier armour makes it shorter; Lead Shackles slow rolls further.
    float Player::rollSpeed() const {
        const PlayerRules& pr = rules.player;
        float s = pr.rollSpeed * (pr.lightRoll - pr.loadRollLoss * loadFactor());
        if (hasRelic(Relic::LeadShackles)) s *= 0.8f;
        return s;
    }

    // One blow's damage: the attack's base, times the multipliers, the attribute scaling and the forge level.
    float Player::attackDamage(const AttackDef& a) const {
        float forgeMult = Rules::forgeDamage(weaponLevel());
        if (weaponLevel() > 0 && hasRelic(Relic::SoulForge))
            forgeMult = 1.0f + (forgeMult - 1.0f) * (1.0f + 0.20f * relicScale(Relic::SoulForge));
        // Skills, heavies (criticals strike with them) and lights have relics of their own
        const WeaponDef& w = weaponDef();
        const float own = 1.0f + bonus(&a == &w.skill   ? Bonus::Skill
                                       : &a == &w.heavy ? Bonus::Heavy
                                                        : Bonus::Light);
        return a.damage * damageMultiplier(weaponDamageType()) * attributeFactor(weapon()) * forgeMult * own;
    }

    // Stamina an attack costs; spells cost more or less by class (ClassDef::spellCost).
    float Player::attackCost(const AttackDef& a) const {
        if (hasRelic(Relic::EndlessFury) && m_health < maxHealth() * 0.5f) return 0.0f;
        return a.cost * (weaponDef().grip == Grip::Magic ? classDef().spellCost : 1.0f) *
               std::max(0.2f, 1.0f + bonus(Bonus::AttackCost));
    }

    float Player::skillCost() const {
        return attackCost(weaponDef().skill) * std::max(0.2f, 1.0f + bonus(Bonus::SkillCost)) *
               (sworn(Pact::Thirst) ? rules.risk.thirstSkill : 1.0f);
    }

    // The attack in progress: the light combo's current step (0-2), otherwise the heavy.
    const AttackDef& Player::currentAttack() const {
        const WeaponDef& w = weaponDef();
        if (m_action == PlayerAction::Skill) return w.skill;
        if (m_action != PlayerAction::LightAttack) return w.heavy;
        if (m_move == Move::Roll) return w.roll;
        if (m_move == Move::Run) return w.run;
        return w.combo[std::size_t(std::clamp(m_comboStep, 0, w.comboLength - 1))];
    }

    bool Player::finisher() const {
        return m_action == PlayerAction::LightAttack && m_move == Move::Chain &&
               weaponDef().comboLength >= 3 && m_comboStep == weaponDef().comboLength - 1;
    }

    // Every relic the hero holds, once each (copies are counted by relicCopies).
    std::vector<Relic> Player::relics() const {
        std::vector<Relic> out;
        for (int i = 0; i < kRelicCount; ++i)
            if (hasRelic(Relic(i))) out.push_back(Relic(i));
        return out;
    }

    // Invulnerable during a riposte or a backstab and during the roll's i-frames (a window inside the roll;
    // the Feather Step relic lengthens it by 0.12 s per copy).
    bool Player::invulnerable() const {
        if (m_action == PlayerAction::Riposte || m_action == PlayerAction::Backstab) return true;
        if (m_action == PlayerAction::Skill && skill().untouchable)
            return m_actionTime < weaponDef().skill.hitEnd + 0.05f;
        const float end = rules.player.rollIFrameEnd + 0.12f * relicScale(Relic::FeatherStep);
        return m_action == PlayerAction::Roll && m_actionTime >= rules.player.rollIFrameStart &&
               m_actionTime < end;
    }

    // True while the parry window is open: from parryStart for parryWindow seconds (longer bare-handed,
    // without a shield). An enemy blow landing now is parried instead of hitting.
    bool Player::parrying() const {
        const PlayerRules& pr = rules.player;
        const float window =
            pr.parryWindow + (canBlock() ? 0.0f : pr.bareParryBonus) + bonus(Bonus::ParryWindow);
        return m_action == PlayerAction::Parry && m_actionTime >= pr.parryStart &&
               m_actionTime < pr.parryStart + window;
    }

    // One 60 Hz step of the hero: timers, then starting a new action from the player's input, stamina
    // regeneration, then what the current action does (moves, hits, heals...), and finally the movement
    // through the dungeon's collision. `game` gives access to the world (enemies, events, hazards).
    void Player::update(Game& game, const Input& pressed) {
        const PlayerRules& pr = rules.player;
        const float dt = Game::kStep;
        Input input = pressed;
        const bool attacking = m_action == PlayerAction::LightAttack ||
                               m_action == PlayerAction::HeavyAttack || m_action == PlayerAction::Skill;
        // Attacks run faster or slower by race; everything else in real time. A heavy held back waits near
        // the top of its wind-up until the button is let go or the charge is full
        const Moveset& moves = movesetDef(weaponDef().family);
        m_charging = m_action == PlayerAction::HeavyAttack && input.heavyHeld && m_charge < 1.0f &&
                     m_actionTime >= weaponDef().heavy.hitStart * pr.chargeAt &&
                     m_actionTime < weaponDef().heavy.hitStart;
        if (m_charging) {
            m_charge = std::min(1.0f, m_charge + dt / moves.chargeTime);
            if (m_charge >= 1.0f) game.m_events.push_back({EventKind::Charged, m_position});
        } else {
            m_actionTime += attacking ? dt * raceDef().attackSpeed : dt;
        }
        m_sinceRoll += dt;
        m_sinceKill += dt;
        m_sinceParry += dt;
        m_sinceHurt += dt;
        m_staminaCooldown = std::max(0.0f, m_staminaCooldown - dt);
        m_poiseTimer += dt;
        if (m_poiseTimer >= pr.poiseRecovery) m_poiseDamage = 0.0f;
        m_oilTimer = std::max(0.0f, m_oilTimer - dt);
        m_wardTimer = std::max(0.0f, m_wardTimer - dt);
        m_draughtTimer = std::max(0.0f, m_draughtTimer - dt);
        m_ironTimer = std::max(0.0f, m_ironTimer - dt);
        m_arcaneTimer = std::max(0.0f, m_arcaneTimer - dt);
        m_shadowBonusTimer = std::max(0.0f, m_shadowBonusTimer - dt);
        // Nothing happens while dead (the timers above still run)
        m_lockOn = input.lockOn;
        if (m_action == PlayerAction::Dead) return;
        // Out of a parry that met its blow: straight into the riposte or a roll
        if (m_action == PlayerAction::ParrySuccess) {
            m_comboQueued |= input.light;
            if (m_actionTime >= pr.parryRiposteAt && (m_comboQueued || input.roll)) {
                input.light = m_comboQueued;
                m_comboQueued = false;
                m_action = PlayerAction::Move;
            }
        }
        const glm::vec2 move = glm::length(input.move) > 1.0f ? glm::normalize(input.move) : input.move;
        // Rolling costs less for some classes and with Swift Boots
        const float rollCost =
            pr.rollCost * classDef().rollCost * (1.0f - 0.25f * relicScale(Relic::SwiftBoots));
        // Starts a roll toward the stick, or straight ahead with no stick
        auto startRoll = [&] {
            m_action = PlayerAction::Roll;
            m_actionTime = 0.0f;
            m_runTimer = 0.0f;
            m_comboStep = 0;
            m_comboQueued = false;
            m_rollDirection =
                glm::length(move) > 0.1f ? glm::normalize(move) : glm::vec2(std::sin(m_yaw), std::cos(m_yaw));
            m_yaw = std::atan2(m_rollDirection.x, m_rollDirection.y);
            if (hasRelic(Relic::ShadowCloak)) m_shadowBonusTimer = 3.0f;
            m_dodged = false;
            game.m_events.push_back({EventKind::Rolled, m_position});
            game.trigger(On::Roll);
        };
        // Attacks face the locked enemy, else the stick's direction, else stay as they are
        auto faceAttack = [&] {
            if (input.lockOn)
                m_yaw = input.lockYaw;
            else if (glm::length(move) > 0.1f)
                m_yaw = std::atan2(move.x, move.y);
        };
        // Starts an attack (light combo step or heavy): clears who this swing has hit and tells the view
        auto beginAttack = [&](PlayerAction action, int step) {
            m_action = action;
            m_actionTime = 0.0f;
            m_relicsClosed = m_relicsStrong = false;
            m_comboStep = step;
            m_comboQueued = false;
            m_projectileFired = false;
            m_charge = 0.0f;
            m_move = Move::Chain;
            if (action == PlayerAction::LightAttack)
                m_move = m_sinceRoll < pr.rollAttackWindow ? Move::Roll
                         : m_runTimer >= pr.runAttackAfter ? Move::Run
                                                           : Move::Chain;
            m_runTimer = 0.0f;
            std::fill(m_hitThisSwing.begin(), m_hitThisSwing.end(), false);
            faceAttack();
            game.m_events.push_back(
                {EventKind::Attack, m_position, action == PlayerAction::LightAttack ? 0 : 1});
        };

        // Start actions (only from free movement)
        if (m_action == PlayerAction::Move) {
            if (m_comboQueued && m_sinceRoll < pr.rollAttackWindow) input.light = true;
            m_comboQueued = false;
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
                const int behind =
                    target >= 0 ? -1 : game.backstabTarget(input.lockOn ? input.lockYaw : m_yaw);
                if (target >= 0) {
                    m_action = PlayerAction::Riposte;
                    m_actionTime = 0.0f;
                    m_riposteTarget = target;
                    m_relicsClosed = m_relicsStrong = false;
                    m_yaw = yawOf(game.m_enemies[std::size_t(target)].position - m_position);
                    game.m_events.push_back({EventKind::Attack, m_position, 2});
                } else if (behind >= 0) {
                    game.startBackstab(behind);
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
                // Heavy attack, if there is stamina for it
            } else if (input.heavy && game.spend(attackCost(weaponDef().heavy))) {
                beginAttack(PlayerAction::HeavyAttack, 0);
                // The weapon's skill
            } else if (input.skill && game.spend(skillCost())) {
                beginAttack(PlayerAction::Skill, 0);
                m_skillBlow = -1;
                // Drink a flask: the heal lands partway through (flaskHealAt), so being hit before it wastes
                // it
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
                // Use the selected consumable: thrown ones (firebombs, knives...) or used on the spot
                // (buffs). The item takes effect partway through the action, in the UseItem / Throw case
                // below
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
                // Swap between the two carried weapons
            } else if (input.swap && otherWeapon() != WeaponId::Count) {
                m_slot = 1 - m_slot;
                m_comboStep = 0;
                game.m_events.push_back({EventKind::WeaponSwapped, m_position, int(weapon())});
                // Bonfire, chests, doors, shops... (Game::interact). A new floor ends this step
            } else if (input.interact) {
                const int depthBefore = game.m_depth;
                game.interact();
                if (game.m_depth != depthBefore) return;
            }
        } else if (m_action == PlayerAction::LightAttack || m_action == PlayerAction::HeavyAttack ||
                   m_action == PlayerAction::Skill) {
            const AttackDef& a = currentAttack();
            // Buffer the next light; cancel the recovery into a roll
            if (input.light && m_action == PlayerAction::LightAttack && m_actionTime >= a.hitStart)
                m_comboQueued = true;
            if (input.roll && m_actionTime > a.hitEnd + moves.rollCancel && game.spend(rollCost)) startRoll();
        }
        // Blocking only while moving freely, holding Block, with a shield or a weapon that can block
        m_blocking = input.block && canBlock() && m_action == PlayerAction::Move;

        // Regeneration after the action checks: an empty bar stays empty this step
        if ((m_action == PlayerAction::Move || m_action == PlayerAction::Flask) &&
            m_staminaCooldown <= 0.0f) {
            const float regenMult = (m_blocking ? pr.blockRegenFactor : 1.0f) *
                                    (m_draughtTimer > 0.0f ? rules.items.draughtRegen : 1.0f) *
                                    (1.0f + armorStaminaRegen() + 0.20f * relicScale(Relic::QuickHand) +
                                     bonus(Bonus::StaminaRegen)) *
                                    (m_curse == Curse::Leaden ? rules.risk.leadenRegen : 1.0f);
            m_stamina = std::min(maxStamina(), m_stamina + pr.staminaRegen * regenMult * dt);
        }

        // What the current action does this step; `delta` is the movement it wants (collision comes after)
        glm::vec3 delta{0.0f};
        switch (m_action) {
        case PlayerAction::Move:
            if (input.lockOn) m_yaw = approachAngle(m_yaw, input.lockYaw, 14.0f * dt);
            m_runTimer = glm::length(move) > 0.8f && !m_blocking ? m_runTimer + dt : 0.0f;
            if (glm::length(move) > 0.05f) {
                if (!m_blocking && !input.lockOn)
                    m_yaw = approachAngle(m_yaw, std::atan2(move.x, move.y), 12.0f * dt);
                delta = glm::vec3(move.x, 0.0f, move.y) * (m_blocking ? pr.blockSpeed : moveSpeed()) * dt;
            }
            break;
        case PlayerAction::Roll:
            // The roll slows down to half speed by its end
            delta = glm::vec3(m_rollDirection.x, 0.0f, m_rollDirection.y) * rollSpeed() * dt *
                    (1.0f - m_actionTime / pr.rollTime * 0.5f);
            // Ember Trail: leaves a small fire behind every 0.1 s of rolling
            if (hasRelic(Relic::EmberTrail)) {
                m_emberTimer -= dt;
                if (m_emberTimer <= 0.0f) {
                    m_emberTimer = 0.1f;
                    game.m_hazards.push_back({m_position, 1.0f, 2.5f, false});
                }
            }
            // A light pressed in the second half comes out as the roll ends
            if (input.light && m_actionTime > pr.rollTime * 0.5f) m_comboQueued = true;
            if (m_actionTime >= pr.rollTime) {
                m_action = PlayerAction::Move;
                m_sinceRoll = 0.0f;
            }
            break;
        // Backstab: slide into place behind the victim, facing its back; Game lands the blow
        case PlayerAction::Backstab:
            delta = game.backstabStep(dt);
            game.updateBackstab();
            if (m_actionTime >= pr.backstabTime) {
                m_action = PlayerAction::Move;
                m_riposteTarget = -1;
            }
            break;
        case PlayerAction::LightAttack:
        case PlayerAction::HeavyAttack:
        case PlayerAction::Riposte: {
            // Hit detection and damage live in Game (GameCombat.cpp): they need the enemies
            game.updateAttack();
            const bool riposte = m_action == PlayerAction::Riposte;
            if (m_action == PlayerAction::LightAttack || m_action == PlayerAction::HeavyAttack || riposte) {
                const AttackDef& a = currentAttack();
                // Attacks step forward (lunge) while the blow is active
                if (!riposte && m_actionTime >= a.hitStart && m_actionTime < a.hitEnd)
                    delta = glm::vec3(std::sin(m_yaw), 0.0f, std::cos(m_yaw)) * a.lunge * dt;
            }
            break;
        }
        case PlayerAction::Skill: {
            game.updateSkill();
            const AttackDef& a = weaponDef().skill;
            if (m_action == PlayerAction::Skill && m_actionTime >= a.hitStart && m_actionTime < a.hitEnd)
                delta = glm::vec3(std::sin(m_yaw), 0.0f, std::cos(m_yaw)) * a.lunge * dt;
            break;
        }
        // Drinking: walk slowly; heal once at flaskHealAt
        case PlayerAction::Flask:
            if (glm::length(move) > 0.05f)
                delta = glm::vec3(move.x, 0.0f, move.y) * pr.blockSpeed * 0.6f * dt;
            if (!m_flaskHealed && m_actionTime >= pr.flaskHealAt) {
                m_flaskHealed = true;
                m_health = std::min(
                    maxHealth(), m_health + maxHealth() * pr.flaskHeal *
                                                (sworn(Pact::Ash) ? rules.risk.ashHeal : 1.0f) *
                                                (m_curse == Curse::Parched ? rules.risk.parchedHeal : 1.0f) *
                                                std::max(0.1f, 1.0f + bonus(Bonus::FlaskHeal)));
                game.trigger(On::Flask);
            }
            if (m_actionTime >= pr.flaskTime) m_action = PlayerAction::Move;
            break;
        // Using an item: the effect happens once at useAt / throwAt (Game::applyConsumable in GameItems.cpp)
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
        // Stunned by a blow, a broken guard or the parry's recovery: wait it out
        case PlayerAction::Hit:
            if (m_actionTime >= pr.hitStunTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::GuardBreak:
            if (m_actionTime >= pr.guardBreakTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::Parry:
            if (m_actionTime >= pr.parryTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::ParrySuccess:
            if (m_actionTime >= pr.parrySuccessTime) m_action = PlayerAction::Move;
            break;
        case PlayerAction::Dead: return;
        }
        // Gravity (a small push down keeps the capsule on slopes), then move through the collision
        m_verticalSpeed = m_grounded ? -1.0f : std::max(m_verticalSpeed - 25.0f * dt, -30.0f);
        delta.y = m_verticalSpeed * dt;
        game.moveCapsule(m_position, delta, pr.radius, m_grounded);
        game.markSeen();
    }

} // namespace hd
