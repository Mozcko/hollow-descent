// What creatures suffer for a while: burning, poison, frost and open wounds
#include "game/run/Game.h"

#include <algorithm>

namespace hd {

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
    }

    void Game::applyWeaponStatus(std::size_t index, Status status) {
        const StatusRules& sr = rules.status;
        const float deeper = 1.0f + sr.perDepth * float(m_depth - 1);
        switch (status) {
        case Status::Burning:
            applyStatus(index, status, sr.burnTime,
                        sr.burnDps * deeper * m_player.damageMultiplier(DamageType::Magic));
            break;
        case Status::Poison:
            applyStatus(index, status, sr.poisonTime, sr.poisonDps * deeper * m_player.damageMultiplier());
            break;
        case Status::Frost: applyStatus(index, status, sr.frostTime, 1.0f); break;
        case Status::Bleed: applyStatus(index, status, sr.bleedTime, 1.0f); break;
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
