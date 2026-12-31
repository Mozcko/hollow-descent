// What creatures suffer for a while (burning, poison, frost, open wounds) and how those react together
#include "game/run/Game.h"
#include "game/core/GameMath.h"

#include <algorithm>

namespace hd {

    using namespace detail;

    // Puts a status on a creature. A second dose of the same lasts as long and hurts as much as the stronger
    // of the two, it never adds up; wounds are what adds up: at StatusRules::bleedWounds they burst
    void Game::applyStatus(std::size_t index, Status status, float time, float power) {
        Enemy& e = m_enemies[index];
        if (!e.alive() || status == Status::Count) return;
        Enemy::Affliction& a = e.afflictions[std::size_t(status)];
        const bool fresh = a.time <= 0.0f;
        if (fresh) a.power = 0.0f;
        a.time = std::max(a.time, time);
        a.power = status == Status::Bleed ? a.power + power : std::max(a.power, power);
        if (fresh) m_events.push_back({EventKind::Afflicted, e.position, int(status)});
        if (status == Status::Bleed && a.power >= float(rules.status.bleedWounds)) {
            a = {};
            const float share = isBoss(e.kind) ? rules.status.bleedBossBurst : rules.status.bleedBurst;
            m_events.push_back({EventKind::BloodBurst, e.position});
            damageEnemy(index, e.maxHealth * share, false, e.position);
        }
        react(index);
    }

    // Two statuses that meet on a creature use each other up. What they do may set off the next creature
    // (a blast sets the poisoned alight): StatusRules::reactionsPerStep ends the chain
    void Game::react(std::size_t index) {
        Enemy& e = m_enemies[index];
        if (!e.alive() || !e.suffers(Status::Burning)) return;
        const bool blast = e.suffers(Status::Poison);
        if ((!blast && !e.suffers(Status::Frost)) || m_reactions >= rules.status.reactionsPerStep) return;
        ++m_reactions;
        const StatusRules& sr = rules.status;
        const float power =
            (1.0f + sr.perDepth * float(m_depth - 1)) * m_player.damageMultiplier(DamageType::Magic);
        const glm::vec3 centre = e.position;
        e.afflictions[std::size_t(Status::Burning)] = {};
        e.afflictions[std::size_t(blast ? Status::Poison : Status::Frost)] = {};
        m_events.push_back(
            {EventKind::Reacted, centre, int(blast ? Reaction::Blast : Reaction::Steam), int(index)});
        for (std::size_t i = 0; i < m_enemies.size(); ++i) {
            const float reach =
                (blast ? sr.blastRadius : sr.steamRadius) + rules.stats(m_enemies[i].kind).radius;
            if (!m_enemies[i].alive() || flatDistance(m_enemies[i].position, centre) >= reach) continue;
            damageEnemy(i, (blast ? sr.blastDamage : sr.steamDamage) * power, true, centre);
            if (blast && i != index)
                applyStatus(i, Status::Burning, sr.burnTime, sr.burnDps * power);
            else if (!blast)
                stun(i);
        }
    }

    // Steam blinds whoever it reaches; bosses only lose their footing a little (poise)
    void Game::stun(std::size_t index) {
        Enemy& e = m_enemies[index];
        if (!e.alive() || isBoss(e.kind) || e.state == EnemyState::Parried ||
            e.state == EnemyState::Backstabbed)
            return;
        e.state = EnemyState::Stagger;
        e.timer = 0.0f;
        e.combo = 0;
        e.path.clear();
    }

    // Before a blow lands: what the statuses make of it. Returns the damage it does now
    float Game::reactToBlow(std::size_t index, float damage, bool heavy, bool critical) {
        Enemy& e = m_enemies[index];
        const StatusRules& sr = rules.status;
        if (m_reactions >= sr.reactionsPerStep) return damage;
        if ((heavy || critical) && e.suffers(Status::Frost)) {
            ++m_reactions;
            e.afflictions[std::size_t(Status::Frost)] = {};
            damage *= 1.0f + sr.shatterDamage;
            m_events.push_back({EventKind::Reacted, e.position, int(Reaction::Shatter), int(index)});
        }
        if (critical && e.suffers(Status::Bleed)) {
            ++m_reactions;
            e.afflictions[std::size_t(Status::Bleed)] = {};
            damage += e.maxHealth * (isBoss(e.kind) ? sr.bleedBossBurst : sr.bleedBurst);
            m_player.m_health =
                std::min(m_player.maxHealth(), m_player.m_health + m_player.maxHealth() * sr.burstHeal);
            m_events.push_back({EventKind::Reacted, e.position, int(Reaction::BloodBurst), int(index)});
        }
        return damage;
    }

    void Game::applyWeaponStatus(std::size_t index, Status status) {
        const StatusRules& sr = rules.status;
        const float deeper =
            (1.0f + sr.perDepth * float(m_depth - 1)) * (1.0f + m_player.bonus(Bonus::StatusPower));
        const float longer = 1.0f + m_player.bonus(Bonus::StatusTime);
        switch (status) {
        case Status::Burning:
            applyStatus(index, status, sr.burnTime * longer,
                        sr.burnDps * deeper * m_player.damageMultiplier(DamageType::Magic));
            break;
        case Status::Poison:
            applyStatus(index, status, sr.poisonTime * longer,
                        sr.poisonDps * deeper * m_player.damageMultiplier());
            break;
        case Status::Frost: applyStatus(index, status, sr.frostTime * longer, 1.0f); break;
        case Status::Bleed: applyStatus(index, status, sr.bleedTime * longer, 1.0f); break;
        case Status::Count: break;
        }
    }

    bool Game::updateAfflictions(std::size_t index) {
        Enemy& e = m_enemies[index];
        for (int s = 0; s < kStatusCount; ++s) {
            Enemy::Affliction& a = e.afflictions[std::size_t(s)];
            if (a.time <= 0.0f) continue;
            a.time = std::max(0.0f, a.time - kStep);
            if (Status(s) == Status::Burning || Status(s) == Status::Poison) e.health -= a.power * kStep;
        }
        if (e.health > 0.0f) return true;
        killEnemy(index);
        return false;
    }

} // namespace hd
