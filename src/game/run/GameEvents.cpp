// The things to try in ordinary rooms (core/RoomEvents.h), and the champions that guard the golden chest
#include "game/run/Game.h"
#include "game/core/GameMath.h"

#include <mge/core/Random.h>

#include <algorithm>

namespace hd {

    using namespace detail;

    // The one in reach that still has something to give, or -1
    int Game::nearRoomEvent() const {
        const auto& all = m_dungeon.events();
        for (std::size_t i = 0; i < all.size(); ++i)
            if (m_eventUses[i] < roomEventInfo(all[i].kind).uses &&
                flatDistance(m_player.m_position, all[i].position) < rules.player.interactRadius + 0.4f)
                return int(i);
        return -1;
    }

    void Game::useRoomEvent(int index) {
        const RoomEventSpawn& spawn = m_dungeon.events()[std::size_t(index)];
        int& uses = m_eventUses[std::size_t(index)];
        const EventRules& er = rules.events;
        // Its own stream by floor, event and try: the same run finds the same things
        mge::Pcg32 rng(mge::hash3i(int(m_runSeed), m_depth, index * 8 + uses, 0xe7e27u));
        EventOutcome outcome = EventOutcome::Good;
        switch (spawn.kind) {
        case RoomEvent::Spring:
            m_player.m_health =
                std::min(m_player.maxHealth(), m_player.m_health + m_player.maxHealth() * er.springHeal);
            m_player.m_flasks = std::min(m_player.maxFlasks(), m_player.m_flasks + 1);
            break;
        case RoomEvent::BloodBasin: {
            const float blood = m_player.maxHealth() * er.basinBlood;
            if (m_player.m_health <= blood + 1.0f) {
                outcome = EventOutcome::Refused;
                break;
            }
            m_player.m_health -= blood;
            m_player.m_souls += er.basinSouls * (m_depth + 1) * (uses + 1); // Each time it pays more
            outcome = EventOutcome::Souls;
            break;
        }
        case RoomEvent::Urns: {
            const float roll = rng.nextFloat01();
            if (roll < 0.4f) {
                m_player.m_souls += er.urnSouls * (m_depth + 1);
                outcome = EventOutcome::Souls;
            } else if (roll < 0.7f) {
                addConsumable(Consumable(rng.nextBounded(std::uint32_t(kConsumableCount))),
                              1 + int(rng.nextBounded(2)));
                outcome = EventOutcome::Item;
            } else if (roll < 0.85f) {
                curse(std::uint32_t(500 + index * 8 + uses));
                outcome = EventOutcome::Cursed;
            } else {
                brood(spawn.position, 2);
                outcome = EventOutcome::Ambush;
            }
            break;
        }
        case RoomEvent::FallenDelver:
            if (rng.nextFloat01() < 0.5f)
                m_player.m_storedArmor.push_back(randomArmor(rng.nextU32()));
            else
                m_player.m_storedWeapons.push_back(
                    {WeaponId(rng.nextBounded(std::uint32_t(kWeaponCount))), m_depth / 3});
            outcome = EventOutcome::Item;
            if (rng.nextFloat01() < er.baitChance) { // The gear is real; so is the trap
                brood(spawn.position, 3);
                outcome = EventOutcome::Ambush;
            }
            break;
        case RoomEvent::CrackedAnvil: {
            int& level = m_player.m_weaponLevels[std::size_t(m_player.m_slot)];
            if (level >= kMaxWeaponLevel) {
                outcome = EventOutcome::Refused;
                break;
            }
            ++level;
            curse(std::uint32_t(500 + index * 8));
            outcome = EventOutcome::Cursed;
            break;
        }
        case RoomEvent::Scales: {
            std::vector<Relic> common;
            for (const Relic r : m_player.relics())
                if (relicInfo(r).rarity == Rarity::Common) common.push_back(r);
            if (common.empty()) {
                outcome = EventOutcome::Refused;
                break;
            }
            const Relic given = common[rng.nextBounded(std::uint32_t(common.size()))];
            --m_player.m_relicCopies[std::size_t(given)];
            m_player.m_health = std::min(m_player.m_health, m_player.maxHealth());
            m_player.m_flasks = std::min(m_player.m_flasks, m_player.maxFlasks());
            offerRelics(RelicSource::Challenge, 300 + index);
            break;
        }
        case RoomEvent::Nest:
            m_player.m_souls += er.nestSouls * (m_depth + 1);
            brood(spawn.position, 4);
            outcome = EventOutcome::Ambush;
            break;
        case RoomEvent::CagedEcho:
            m_mapRevealed = true;
            alertNear(spawn.position, er.echoScream);
            break;
        case RoomEvent::Count: return;
        }
        if (outcome != EventOutcome::Refused) ++uses;
        m_events.push_back({EventKind::RoomEventUsed, spawn.position, int(spawn.kind), int(outcome)});
    }

    // Small ones around a place, already awake
    void Game::brood(const glm::vec3& centre, int count) {
        const int room = m_dungeon.roomAt(Dungeon::cellAt(centre));
        for (int k = 0; k < count; ++k) {
            const float angle = 2.0f * kPi * (float(k) + 0.5f) / float(count);
            const mge::NavPoint at = m_dungeon.navmesh().findNearest(
                centre + glm::vec3(std::sin(angle), 0.0f, std::cos(angle)) * 2.4f, 2.0f);
            if (!at.valid()) continue;
            m_events.push_back({EventKind::EnemySummoned, at.position});
            m_summonQueue.emplace_back(at.position, room);
        }
    }

    // A golden chest stays shut while its champion lives
    bool Game::guarded(const Chest& chest) const {
        if (chest.kind != ChestKind::Golden) return false;
        const int room = m_dungeon.roomAt(Dungeon::cellAt(chest.position));
        return std::any_of(m_enemies.begin(), m_enemies.end(),
                           [&](const Enemy& e) { return e.champion && e.alive() && e.room == room; });
    }

    int Game::championIndex() const {
        for (std::size_t i = 0; i < m_enemies.size(); ++i)
            if (m_enemies[i].champion && m_enemies[i].alive()) return int(i);
        return -1;
    }

} // namespace hd
