// Danger the player chose: challenge rooms, cursed chests, shrine pacts (numbers in core/Risk.h)
#include "game/run/Game.h"
#include "game/core/GameMath.h"
#include "game/world/Encounters.h"

#include <mge/core/Random.h>

#include <algorithm>

namespace hd {

    using namespace detail;

    // Opening the chest of a challenge room shuts its gates: waves come until none is left, then the prize
    void Game::startChallenge(int room) {
        m_challengeRoom = room;
        m_challengeWave = 0;
        m_challengeTimer = rules.risk.wavePause;
        m_dungeon.setGatesClosed(true, room);
        m_events.push_back({EventKind::GatesClosed, m_dungeon.rooms()[std::size_t(room)].center()});
        m_events.push_back({EventKind::ChallengeWave, m_player.m_position, 0});
    }

    void Game::updateChallenge() {
        if (m_challengeRoom < 0 || m_player.dead()) return;
        const bool fighting = std::any_of(m_enemies.begin(), m_enemies.end(),
                                          [&](const Enemy& e) { return e.alive() && e.challenger; });
        if (fighting) return;
        m_challengeTimer -= kStep;
        if (m_challengeTimer > 0.0f) return;
        m_challengeTimer = rules.risk.wavePause;
        if (m_challengeWave < rules.risk.challengeWaves) {
            sendWave();
            return;
        }
        m_dungeon.setGatesClosed(false, m_challengeRoom);
        m_events.push_back(
            {EventKind::GatesOpened, m_dungeon.rooms()[std::size_t(m_challengeRoom)].center()});
        m_events.push_back({EventKind::ChallengeWon, m_player.m_position});
        m_challengeRoom = -1;
        offerRelics(RelicSource::Challenge, 70);
    }

    // The next wave steps out around the hero, already awake
    void Game::sendWave() {
        ++m_challengeWave;
        const Room& room = m_dungeon.rooms()[std::size_t(m_challengeRoom)];
        mge::Pcg32 rng(mge::hash3i(int(m_runSeed), m_depth, m_challengeWave, 0xc4a11u));
        const int budget = rules.risk.challengeBudget + rules.risk.waveBudget * m_challengeWave;
        EncounterPlan plan = planEncounter(rng, m_depth, budget);
        if (plan.kinds.size() == 1) plan.kinds.push_back(EnemyKind::Minion); // Never a duel
        const float turn = rng.nextFloat01() * 2.0f * kPi;
        for (std::size_t k = 0; k < plan.kinds.size(); ++k) {
            const float angle = turn + 2.0f * kPi * float(k) / float(plan.kinds.size());
            glm::vec3 p = room.center() + glm::vec3(std::sin(angle), 0.0f, std::cos(angle)) * 4.2f;
            for (int tries = 0; tries < 12 && !m_dungeon.freeSpot(p, 0.6f); ++tries) {
                const float a = rng.nextFloat01() * 2.0f * kPi, d = 2.5f + rng.nextFloat01() * 2.5f;
                p = room.center() + glm::vec3(std::sin(a), 0.0f, std::cos(a)) * d;
            }
            const mge::NavPoint at = m_dungeon.navmesh().findNearest(p, 3.0f);
            if (!at.valid()) continue;
            addEnemy(plan.kinds[k], at.position, yawOf(m_player.m_position - at.position));
            Enemy& e = m_enemies.back();
            e.room = m_challengeRoom;
            e.challenger = true;
            e.state = EnemyState::Notice;
            e.memory = 1000.0f; // There is nowhere to lose it
            e.lastSeen = m_player.m_position;
            m_events.push_back({EventKind::EnemySummoned, at.position});
        }
        m_events.push_back({EventKind::ChallengeWave, m_player.m_position, m_challengeWave});
    }

    // A curse until the next floor (another one replaces it)
    void Game::curse(std::uint32_t salt) {
        mge::Pcg32 rng(mge::hash3i(int(m_runSeed), m_depth, int(salt), 0xc0125eu));
        m_player.m_curse = Curse(1 + rng.nextBounded(std::uint32_t(Curse::Count) - 1));
        m_events.push_back({EventKind::Cursed, m_player.m_position, int(m_player.m_curse)});
    }

    void Game::takePact(Pact p) {
        m_events.push_back({EventKind::PactSworn, m_player.m_position, int(p)});
        if (p == Pact::Toll) { // Paid and gone: it may be offered again
            const int relics = m_player.m_souls >= rules.risk.tollSouls ? 2 : 1;
            m_player.m_souls = 0;
            for (int k = 0; k < relics; ++k) offerRelics(RelicSource::Challenge, 90 + k);
            return;
        }
        m_player.m_pacts[std::size_t(p)] = true;
        m_player.m_health = std::min(m_player.m_health, m_player.maxHealth());
        m_player.m_stamina = std::min(m_player.m_stamina, m_player.maxStamina());
        m_player.m_flasks = std::min(m_player.m_flasks, m_player.maxFlasks());
    }

} // namespace hd
