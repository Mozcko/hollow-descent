// The run itself: derived stats, gear, queries and the fixed step
#include "game/Game.h"
#include "game/GameMath.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    Game::Game(std::uint32_t runSeed, RunConfig config) : m_runSeed(runSeed), m_config(config) {
        m_weapons = {classDef().weapon, WeaponId::Count};
        m_armor = classDef().armor;
        m_health = maxHealth();
        m_stamina = maxStamina();
        m_flasks = maxFlasks();
        const int act = std::clamp(config.startAct, 0, kStartingActs - 1);
        startFloor(firstDepthOfAct(act));
        // A late start catches up: relic picks and souls for levels
        m_souls = 450 * act;
        for (int i = 0; i < 2 * act; ++i) offerRelics(RelicSource::StartBoon, 100 + i);
    }

    float Game::maxHealth() const {
        const PlayerRules& pr = rules.player;
        return raceDef().health * (pr.baseHealth + pr.healthPerVigor * float(level(Stat::Vigor))) +
               30.0f * relicScale(Relic::EmberHeart);
    }

    float Game::maxStamina() const {
        return rules.player.baseStamina + rules.player.staminaPerEndurance * float(level(Stat::Endurance));
    }

    int Game::maxFlasks() const {
        if (hasRelic(Relic::VampirePact)) return 0;
        return rules.player.flasks + relicCopies(Relic::DeepFlask);
    }

    float Game::damageMultiplier(DamageType type) const {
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

    float Game::moveSpeed() const {
        const PlayerRules& pr = rules.player;
        return pr.runSpeed * raceDef().speed * (pr.lightSpeed - pr.loadSpeedLoss * loadFactor()) *
               (1.0f + 0.1f * relicScale(Relic::SwiftBoots));
    }

    int Game::levelsBought() const {
        int n = 0;
        for (const int l : m_levels) n += l;
        return n;
    }

    float Game::attributeFactor(WeaponId w) const {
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

    bool Game::meetsRequirements(WeaponId w) const {
        const WeaponScaling& ws = weaponScaling(w);
        for (std::size_t i = 0; i < 3; ++i)
            if (level(Stat(int(Stat::Strength) + int(i))) < ws.requirement[i]) return false;
        return true;
    }

    DamageType Game::weaponDamageType() const {
        return weaponDef().grip == Grip::Magic ? DamageType::Magic : DamageType::Physical;
    }

    float Game::defence() const {
        float d = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) d += armorDef(a).defence;
        return d;
    }

    float Game::poise() const {
        float p = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) p += armorDef(a).poise;
        return p * classDef().poise;
    }

    float Game::equipLoad() const {
        float w = 0.0f;
        for (const ArmorId a : m_armor)
            if (a != ArmorId::Count) w += armorDef(a).weight;
        return w;
    }

    float Game::loadFactor() const {
        return std::clamp(equipLoad() / rules.player.heavyLoad, 0.0f, 1.0f);
    }

    float Game::rollSpeed() const {
        const PlayerRules& pr = rules.player;
        return pr.rollSpeed * (pr.lightRoll - pr.loadRollLoss * loadFactor());
    }

    ArmorId Game::randomArmor(std::uint32_t seed) const {
        mge::Pcg32 rng(seed);
        const float roll = rng.nextFloat01() + 0.25f * float(actOf(m_depth));
        const int set = roll < 0.5f ? 0 : roll < 0.95f ? 1 : 2; // Leather, chain, plate
        return armorPiece(ArmorSlot(rng.nextBounded(kArmorSlotCount)), set);
    }

    bool Game::canChangeGear() const {
        return nearBonfire() && !dead() && m_action == PlayerAction::Move && !bossFight();
    }

    bool Game::equipArmor(std::size_t bagIndex) {
        if (!canChangeGear() || bagIndex >= m_storedArmor.size()) return false;
        const ArmorId piece = m_storedArmor[bagIndex];
        ArmorId& slot = m_armor[std::size_t(armorDef(piece).slot)];
        m_storedArmor.erase(m_storedArmor.begin() + std::ptrdiff_t(bagIndex));
        if (slot != ArmorId::Count) m_storedArmor.push_back(slot);
        slot = piece;
        m_events.push_back({EventKind::GearChanged, m_position});
        return true;
    }

    bool Game::unequipArmor(ArmorSlot s) {
        ArmorId& slot = m_armor[std::size_t(s)];
        if (!canChangeGear() || slot == ArmorId::Count) return false;
        m_storedArmor.push_back(slot);
        slot = ArmorId::Count;
        m_events.push_back({EventKind::GearChanged, m_position});
        return true;
    }

    bool Game::equipWeapon(std::size_t bagIndex, int hand) {
        if (!canChangeGear() || bagIndex >= m_storedWeapons.size() || hand < 0 || hand > 1) return false;
        const StoredWeapon w = m_storedWeapons[bagIndex];
        m_storedWeapons.erase(m_storedWeapons.begin() + std::ptrdiff_t(bagIndex));
        const auto h = std::size_t(hand);
        if (m_weapons[h] != WeaponId::Count) m_storedWeapons.push_back({m_weapons[h], m_weaponLevels[h]});
        m_weapons[h] = w.weapon;
        m_weaponLevels[h] = w.level;
        m_comboStep = 0;
        m_events.push_back({EventKind::GearChanged, m_position});
        return true;
    }

    bool Game::storeWeapon(int hand) {
        if (!canChangeGear() || hand < 0 || hand > 1) return false;
        const auto h = std::size_t(hand);
        if (m_weapons[h] == WeaponId::Count || m_weapons[1 - h] == WeaponId::Count) return false;
        m_storedWeapons.push_back({m_weapons[h], m_weaponLevels[h]});
        m_weapons[h] = WeaponId::Count;
        m_weaponLevels[h] = 0;
        m_slot = int(1 - h); // The other hand holds the weapon now
        m_comboStep = 0;
        m_events.push_back({EventKind::GearChanged, m_position});
        return true;
    }

    float Game::attackDamage(const AttackDef& a) const {
        return a.damage * damageMultiplier(weaponDamageType()) * attributeFactor(weapon()) *
               Rules::forgeDamage(weaponLevel());
    }

    float Game::attackCost(const AttackDef& a) const {
        return a.cost * (weaponDef().grip == Grip::Magic ? classDef().spellCost : 1.0f);
    }

    const AttackDef& Game::currentAttack() const {
        const WeaponDef& w = weaponDef();
        if (m_action == PlayerAction::LightAttack) return w.combo[std::size_t(std::clamp(m_comboStep, 0, 2))];
        return w.heavy;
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
        if (m_action == PlayerAction::Riposte) return true;
        const float end = rules.player.rollIFrameEnd + 0.12f * relicScale(Relic::FeatherStep);
        return m_action == PlayerAction::Roll && m_actionTime >= rules.player.rollIFrameStart &&
               m_actionTime < end;
    }

    bool Game::nearForge() const {
        return m_dungeon.hasForge() &&
               flatDistance(m_position, m_dungeon.forge()) < rules.player.interactRadius + 0.6f;
    }

    bool Game::upgradeWeapon() {
        int& level = m_weaponLevels[std::size_t(m_slot)];
        if (!nearForge() || dead() || level >= kMaxWeaponLevel || m_souls < upgradeCost()) return false;
        m_souls -= upgradeCost();
        ++level;
        m_events.push_back({EventKind::WeaponUpgraded, m_dungeon.forge(), level});
        return true;
    }

    bool Game::nearBonfire() const {
        return flatDistance(m_position, m_dungeon.bonfire()) < rules.player.interactRadius;
    }

    bool Game::seen(const glm::ivec2& c) const {
        if (c.x < 0 || c.y < 0 || c.x >= m_dungeon.width() || c.y >= m_dungeon.height()) return false;
        return m_seen[std::size_t(c.y * m_dungeon.width() + c.x)] != 0;
    }

    int Game::trapState(std::size_t trap) const {
        const SpikeTrap& t = m_dungeon.traps()[trap];
        const float c = std::fmod(m_time + t.phase, rules.spikePeriod);
        return c < rules.spikeWarn ? 0 : (c < rules.spikeUp ? 1 : 2);
    }

    float Game::windupTime(const Enemy& e) const {
        float t = rules.stats(e.kind).windup;
        switch (e.ability) {
        case Ability::Slam: t *= 1.15f; break;
        case Ability::Dash: t = 0.55f; break;
        case Ability::Summon: t = 1.2f; break;
        default: break;
        }
        if (e.elite == Elite::Swift) t *= 0.7f;
        if (e.combo > 0) t *= 0.6f;
        if (e.phase2) t *= 0.8f;
        return t;
    }

    Game::Interaction Game::interaction() const {
        if (dead()) return Interaction::None;
        const float r = rules.player.interactRadius;
        for (const Chest& c : m_chests)
            if (!c.opened && flatDistance(m_position, c.position) < r) return Interaction::Chest;
        for (const WeaponPickup& w : m_weaponPickups)
            if (!w.taken && flatDistance(m_position, w.position) < r * 0.8f) return Interaction::Weapon;
        for (const ArmorPickup& a : m_armorPickups)
            if (!a.taken && flatDistance(m_position, a.position) < r * 0.8f) return Interaction::Armor;
        if (nearForge()) return Interaction::Forge;
        if (nearShop(Shop::Altar)) return Interaction::Altar;
        if (nearShop(Shop::Merchant)) return Interaction::Merchant;
        if (nearBonfire()) return Interaction::Bonfire;
        if (flatDistance(m_position, m_dungeon.trapdoor()) < r && !bossAlive()) return Interaction::Descend;
        return Interaction::None;
    }

    bool Game::spend(float cost) {
        if (m_stamina <= 0.0f) {
            m_events.push_back({EventKind::NotEnoughStamina, m_position});
            return false;
        }
        m_stamina = std::max(0.0f, m_stamina - cost); // Allowed while any stamina is left (goes to 0)
        m_staminaCooldown = rules.player.staminaDelay;
        return true;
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

    void Game::step(const Input& pressed) {
        // Presses during a freeze are kept for the step after it, so no input is lost
        m_buffered.light |= pressed.light;
        m_buffered.heavy |= pressed.heavy;
        m_buffered.roll |= pressed.roll;
        m_buffered.interact |= pressed.interact;
        m_buffered.flask |= pressed.flask;
        m_buffered.swap |= pressed.swap;
        m_buffered.item |= pressed.item;
        if (m_outcome == RunOutcome::Victory) return;
        if (choosingRelic()) {
            m_buffered = {};
            return;
        }
        if (m_hitstop > 0.0f) {
            m_hitstop = std::max(0.0f, m_hitstop - kStep);
            return;
        }
        Input input = pressed;
        input.light = m_buffered.light;
        input.heavy = m_buffered.heavy;
        input.roll = m_buffered.roll;
        input.interact = m_buffered.interact;
        input.flask = m_buffered.flask;
        input.swap = m_buffered.swap;
        input.item = m_buffered.item;
        m_buffered = {};
        m_time += kStep;
        const int depthBefore = m_depth;
        updatePlayer(input);
        if (m_depth != depthBefore) return; // A new floor starts next step
        for (std::size_t i = 0; i < m_enemies.size(); ++i) m_enemies[i].update(*this, i);
        for (const auto& [position, room] : m_summonQueue) {
            addEnemy(EnemyKind::Minion, position, 0.0f);
            Enemy& s = m_enemies.back();
            s.summoned = true;
            s.room = room;
            s.state = EnemyState::Notice;
            s.memory = 8.0f;
            s.lastSeen = m_position;
        }
        m_summonQueue.clear();
        updateBolts();
        updateHazards();
        updateTraps();
        updatePickups();
        updateBossRoom();
        separate();
    }

    int Game::lockOnCandidate(float range) const {
        int best = -1;
        float bestScore = 1e9f;
        for (std::size_t i = 0; i < m_enemies.size(); ++i) {
            const Enemy& e = m_enemies[i];
            if (!e.alive()) continue;
            const float d = flatDistance(e.position, m_position);
            if (d > range || !m_dungeon.lineOfSight(m_position, e.position)) continue; // Never through walls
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
