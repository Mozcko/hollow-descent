// Relics that touch the statuses, and the fusions: two relics held together make a third
#include "game/run/Game.h"
#include "game/core/GameMath.h"

#include <cmath>

namespace hd {

    using namespace detail;

    // The fusion `relic` would complete with what the hero holds (Count = none)
    Relic Player::completes(Relic relic) const {
        for (const RelicFusion& f : kFusions) {
            if (hasRelic(f.result)) continue;
            if ((relic == f.a && hasRelic(f.b)) || (relic == f.b && hasRelic(f.a))) return f.result;
        }
        return Relic::Count;
    }

    // After a new relic: one relic may complete several
    void Game::fuseRelics() {
        for (const RelicFusion& f : kFusions) {
            if (m_player.hasRelic(f.result) || !m_player.hasRelic(f.a) || !m_player.hasRelic(f.b)) continue;
            m_player.m_relicCopies[std::size_t(f.result)] = 1;
            m_events.push_back({EventKind::RelicsFused, m_player.m_position, int(f.result)});
        }
    }

    // What the hero's relics add to a blow or bolt that landed. `closing`: the last of a chain; `strong`: a
    // critical or a fully charged heavy
    void Game::relicsOnBlow(std::size_t index, bool closing, bool strong) {
        if (strong && m_player.hasRelic(Relic::CinderCore)) applyWeaponStatus(index, Status::Burning);
        if (m_player.hasRelic(Relic::VenomBlade) ||
            (m_player.hasRelic(Relic::VenomGland) && m_player.m_sinceRoll < rules.status.venomAfterRoll))
            applyWeaponStatus(index, Status::Poison);
        if (closing && m_player.hasRelic(Relic::FrostShard)) applyWeaponStatus(index, Status::Frost);
    }

    void Game::afflictNear(const glm::vec3& position, float radius, Status status) {
        for (std::size_t i = 0; i < m_enemies.size(); ++i)
            if (m_enemies[i].alive() && flatDistance(m_enemies[i].position, position) <
                                            radius + rules.stats(m_enemies[i].kind).radius)
                applyWeaponStatus(i, status);
    }

    // Echo Storm: bolts in a fan from the last blow of a chain
    void Game::looseEchoes() {
        const glm::vec3 from = m_player.m_position + glm::vec3(0.0f, 1.3f, 0.0f);
        const float damage = 14.0f * m_player.damageMultiplier(DamageType::Magic);
        for (int k = -2; k <= 2; ++k) {
            const float yaw = m_player.m_yaw + 0.3f * float(k);
            m_bolts.push_back({from, glm::vec3(std::sin(yaw), 0.0f, std::cos(yaw)) * 15.0f, damage, 1.2f,
                               true, BoltKind::Magic, m_player.weaponDef().status});
        }
        m_events.push_back({EventKind::EnemyCast, from, 1});
    }

} // namespace hd
