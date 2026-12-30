// Enemy AI: perception, attacks, boss abilities, summons and crowding
#include "game/run/Game.h"
#include "game/core/GameMath.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    // Wakes every calm creature (not bosses) within `radius`: they turn and come for the hero
    void Game::alertNear(const glm::vec3& position, float radius) {
        for (Enemy& o : m_enemies) {
            if (!o.alive() || o.aggressive() || o.lurking || isBoss(o.kind) ||
                flatDistance(o.position, position) > radius)
                continue;
            o.state = EnemyState::Notice;
            o.timer = 0.0f;
            o.memory = 6.0f;
            o.lastSeen = m_player.m_position;
            m_events.push_back({EventKind::EnemyNoticed, o.position + glm::vec3(0, 2.4f, 0)});
        }
    }

    // Those who wait in a room for the hero all come at once
    void Game::springAmbush(int room) {
        for (Enemy& e : m_enemies) {
            if (!e.lurking || e.room != room) continue;
            e.lurking = false;
            if (!e.alive() || e.aggressive()) continue;
            e.state = EnemyState::Notice;
            e.timer = 0.0f;
            e.memory = 6.0f;
            e.lastSeen = m_player.m_position;
            m_events.push_back({EventKind::EnemyNoticed, e.position + glm::vec3(0, 2.4f, 0)});
        }
    }

    // Queues two crawlers on either side of a caster (on the navmesh); Game::step adds them after the AI
    void Game::spawnSummons(const Enemy& caster) {
        const glm::vec3 side(std::cos(caster.yaw), 0.0f, -std::sin(caster.yaw));
        for (const float s : {-2.2f, 2.2f}) {
            const mge::NavPoint p = m_dungeon.navmesh().findNearest(caster.position + side * s, 2.0f);
            if (p.valid()) m_summonQueue.emplace_back(p.position, caster.room);
        }
        m_events.push_back({EventKind::EnemySummoned, caster.position});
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
            if (!m_player.dead()) {
                glm::vec3 d = a.position - m_player.m_position;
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

} // namespace hd
