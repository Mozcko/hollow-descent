// The relics that are data (core/Relics.h): what they add while held, and what they do when something happens
#include "game/run/Game.h"
#include "game/core/GameMath.h"

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    // Does a condition about the hero hold now? (The Foe ones: foeBonus)
    bool Player::holds(When when) const {
        const RelicRules& r = rules.relics;
        switch (when) {
        case When::Always: return true;
        case When::FullHealth: return m_health >= maxHealth() - 0.5f;
        case When::Hurt: return m_health < maxHealth() * 0.5f;
        case When::Dying: return m_health < maxHealth() * 0.25f;
        case When::NoFlasks: return m_flasks <= 0;
        case When::Rich: return m_souls >= r.rich;
        case When::Duel: return m_foesNear == 1;
        case When::Crowded: return m_foesNear >= 3;
        case When::LightLoad: return loadFactor() <= r.lightLoad;
        case When::HeavyLoad: return loadFactor() >= r.heavyLoad;
        case When::AfterKill: return m_sinceKill < r.afterKill;
        case When::AfterParry: return m_sinceParry < r.afterParry;
        case When::AfterHurt: return m_sinceHurt < r.afterHurt;
        default: return false;
        }
    }

    // Everything the relics held add to a number, their conditions met
    float Player::bonus(Bonus b) const {
        float sum = 0.0f;
        for (int i = 0; i < kRelicCount; ++i) {
            if (m_relicCopies[std::size_t(i)] == 0) continue;
            for (const RelicEffect& e : relicInfo(Relic(i)).effects)
                if (e.bonus == b && holds(e.when)) sum += e.amount * relicScale(Relic(i));
        }
        return sum;
    }

    // The damage the relics add against this creature in particular
    float Player::foeBonus(const Enemy& foe) const {
        auto fits = [&](When when) {
            switch (when) {
            case When::FoeBoss: return isBoss(foe.kind);
            case When::FoeUnhurt: return foe.health >= foe.maxHealth;
            case When::FoeHurt: return foe.health < foe.maxHealth * 0.5f;
            case When::FoeBurning: return foe.suffers(Status::Burning);
            case When::FoePoisoned: return foe.suffers(Status::Poison);
            case When::FoeChilled: return foe.suffers(Status::Frost);
            case When::FoeBleeding: return foe.suffers(Status::Bleed);
            default: return false;
            }
        };
        float sum = 0.0f;
        for (int i = 0; i < kRelicCount; ++i) {
            if (m_relicCopies[std::size_t(i)] == 0) continue;
            for (const RelicEffect& e : relicInfo(Relic(i)).effects)
                if (e.bonus == Bonus::Damage && fits(e.when)) sum += e.amount * relicScale(Relic(i));
        }
        return sum;
    }

    // Something happened: every relic waiting for it acts. `target`: the creature it happened to (-1 = none)
    void Game::trigger(On on, int target) {
        if (on == On::Kill) m_player.m_sinceKill = 0.0f;
        if (on == On::Parry) m_player.m_sinceParry = 0.0f;
        if (on == On::Hurt) m_player.m_sinceHurt = 0.0f;
        for (int i = 0; i < kRelicCount; ++i) {
            if (!m_player.hasRelic(Relic(i))) continue;
            const float scale = m_player.relicScale(Relic(i));
            for (const RelicEffect& e : relicInfo(Relic(i)).effects) {
                if (e.on != on) continue;
                if (e.chance < 1.0f && m_relicRng.nextFloat01() >= e.chance * scale) continue;
                act(e, e.chance < 1.0f ? e.amount : e.amount * scale, target);
            }
        }
    }

    void Game::act(const RelicEffect& e, float amount, int target) {
        Player& p = m_player;
        const RelicRules& r = rules.relics;
        const bool body = e.on == On::Kill && target >= 0;
        const glm::vec3 centre = body ? m_enemies[std::size_t(target)].position : p.m_position;
        switch (e.act) {
        case Do::Heal: p.m_health = std::min(p.maxHealth(), p.m_health + amount); break;
        case Do::HealShare: p.m_health = std::min(p.maxHealth(), p.m_health + p.maxHealth() * amount); break;
        case Do::Stamina: p.m_stamina = std::min(p.maxStamina(), p.m_stamina + amount); break;
        case Do::Afflict:
            if (target >= 0) applyWeaponStatus(std::size_t(target), e.status);
            break;
        case Do::AfflictNear: afflictNear(centre, rules.status.relicRadius, e.status); break;
        case Do::Shock: {
            const float damage =
                amount * (1.0f + rules.status.perDepth * float(m_depth - 1)) * p.damageMultiplier();
            m_events.push_back({EventKind::Shockwave, p.m_position});
            for (std::size_t i = 0; i < m_enemies.size(); ++i)
                if (m_enemies[i].alive() && flatDistance(m_enemies[i].position, p.m_position) <
                                                r.shockRadius + rules.stats(m_enemies[i].kind).radius)
                    damageEnemy(i, damage, true, p.m_position);
            break;
        }
        case Do::Bolts: looseBolts(centre, int(amount), body); break;
        case Do::Ward: p.m_wardTimer = std::max(p.m_wardTimer, amount); break;
        case Do::Flask: p.m_flasks = std::min(p.maxFlasks(), p.m_flasks + int(amount)); break;
        case Do::Item:
            addConsumable(Consumable(m_relicRng.nextBounded(std::uint32_t(kConsumableCount))), int(amount));
            break;
        case Do::Souls: p.m_souls += int(amount * float(m_depth)); break;
        }
    }

    // Bolts from the hero, ahead (many: all around), or from a body towards the nearest creature. They join
    // the others at the next updateBolts: a bolt that kills may loose more
    void Game::looseBolts(const glm::vec3& position, int count, bool aimed) {
        const RelicRules& r = rules.relics;
        const glm::vec3 from = position + glm::vec3(0.0f, 1.3f, 0.0f);
        const float damage = r.boltDamage * m_player.damageMultiplier(DamageType::Magic);
        float ahead = m_player.m_yaw, nearest = 12.0f;
        for (const Enemy& e : m_enemies)
            if (const float d = flatDistance(e.position, position); aimed && e.alive() && d < nearest) {
                nearest = d;
                ahead = yawOf(e.position - position);
            }
        const float gap = count > 6 ? 6.2831853f / float(count) : 0.3f;
        for (int k = 0; k < count && int(m_newBolts.size() + m_bolts.size()) < r.maxBolts; ++k) {
            const float yaw = ahead + gap * (float(k) - float(count - 1) * 0.5f);
            m_newBolts.push_back({from, glm::vec3(std::sin(yaw), 0.0f, std::cos(yaw)) * 15.0f, damage, 1.2f,
                                  true, BoltKind::Magic, m_player.weaponDef().status});
        }
        m_events.push_back({EventKind::EnemyCast, from, 1});
    }

} // namespace hd
