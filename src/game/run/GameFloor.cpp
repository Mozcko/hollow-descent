// Floors: starting one, its enemies, traps, pickups and the boss room's gates
#include "game/run/Game.h"
#include "game/core/GameMath.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    // Starts a floor: generates its dungeon from the run seed and the depth (Dungeon::generate), creates its
    // creatures, chests, weapon / armour pickups (half of the weapon spots become armour), floor items and
    // shops, clears what the last floor left, and puts the hero at the start. Called on descending
    void Game::startFloor(int depth) {
        m_depth = depth;
        DungeonSettings settings = DungeonSettings::forDepth(depth);
        if (descends(Descent::MarkedBrood)) {
            settings.elitesFromAct = 0;
            settings.eliteChance *= 2.0f;
        }
        if (descends(Descent::CrowdedHalls)) settings.extraThreat = 2;
        settings.lessons = m_config.lessons;
        m_lesson = Lesson::Count;
        settings.doubleElites = descends(Descent::TwiceMarked);
        m_dungeon = Dungeon::generate(m_runSeed, depth, settings);
        m_challengeRoom = -1;
        m_player.m_curse = Curse::None;
        clearEnemies();
        for (const EnemySpawn& s : m_dungeon.enemies()) {
            addEnemy(s.kind, s.position, s.yaw, s.elite);
            Enemy& e = m_enemies.back();
            e.elite2 = s.elite2;
            if (e.elite2 != Elite::None) e.health = e.maxHealth *= rules.secondEliteHealth;
            e.room = s.room;
            e.lurking = s.lurking;
            if (s.champion) {
                e.champion = true;
                e.size = rules.champion.size;
                e.health = e.maxHealth *= rules.champion.health;
                e.damage *= rules.champion.damage;
            }
        }
        m_bolts.clear();
        m_newBolts.clear();
        if (depth > 1) trigger(On::Floor);
        m_hazards.clear();
        m_pickups.clear();
        m_chests.clear();
        for (const ChestSpawn& c : m_dungeon.chests()) m_chests.push_back({c.position, c.yaw, c.kind, false});
        m_weaponPickups.clear();
        m_armorPickups.clear();
        for (std::size_t i = 0; i < m_dungeon.weapons().size(); ++i) {
            const WeaponSpawn& w = m_dungeon.weapons()[i];
            mge::Pcg32 rng(mge::hash3i(int(m_runSeed), depth, int(i), 0xa77u));
            if (rng.nextFloat01() < 0.5f)
                m_armorPickups.push_back({w.position, randomArmor(rng.nextU32()), false});
            else
                m_weaponPickups.push_back({w.position, w.weapon, false});
        }
        m_items.clear();
        // A second lantern would be useless: once the hero has one, lanterns become maps
        for (const ItemSpawn& it : m_dungeon.items())
            m_items.push_back(
                {it.position, it.kind == ItemKind::Lantern && m_lantern ? ItemKind::Map : it.kind, false});
        m_mapRevealed = false;
        m_compass = false;
        m_seen.assign(std::size_t(m_dungeon.width() * m_dungeon.height()), 0);
        m_trapCooldown.assign(m_dungeon.traps().size(), 0.0f);
        m_eventUses.assign(m_dungeon.events().size(), 0);
        m_rested = false;
        m_bossFight = false;
        m_secondWindsUsed = 0;
        // The Soul Lure lasts until the floor ends
        m_player.m_soulLure = false;
        stockShops();
        if (descends(Descent::TwiceMarked)) curse(1000);
        m_player.m_position = m_dungeon.playerStart();
        m_player.m_yaw = kPi;
        m_player.m_verticalSpeed = 0.0f;
        m_player.m_grounded = true;
        m_player.m_action = PlayerAction::Move;
        m_player.m_actionTime = 0.0f;
        m_player.m_comboStep = 0;
        markSeen();
    }

    // Removes every creature (also used by the tests to set up a fight)
    void Game::clearEnemies() {
        m_enemies.clear();
        m_player.m_hitThisSwing.clear();
        m_boss = -1;
    }

    // Adds a creature: its subclass from Enemy::create, health and damage scaled by depth (Rules::scaled*),
    // x1.6 health for elites, and the Hollow Crown's harder enemies
    void Game::addEnemy(EnemyKind kind, const glm::vec3& position, float yaw, Elite elite) {
        Enemy& e = m_enemies.add(Enemy::create(kind));
        e.kind = kind;
        e.elite = elite;
        e.position = position;
        e.home = position;
        e.wanderTarget = position;
        e.yaw = yaw;
        e.maxHealth = rules.scaledHealth(kind, m_depth) * (elite != Elite::None ? 1.6f : 1.0f) *
                      (m_player.hasRelic(Relic::HollowCrown) ? 1.3f : 1.0f);
        e.health = e.maxHealth;
        e.damage = rules.scaledDamage(kind, m_depth) * (m_player.hasRelic(Relic::HollowCrown) ? 1.2f : 1.0f);
        if (isBoss(kind)) m_boss = int(m_enemies.size()) - 1;
        m_player.m_hitThisSwing.resize(m_enemies.size(), false);
    }

    // Moves the hero (debugging and tests)
    void Game::setPlayer(const glm::vec3& position, float yaw) {
        m_player.m_position = position;
        m_player.m_yaw = yaw;
        markSeen();
    }

    // The map: marks the cells around the hero, and the whole room it stands in, as seen
    void Game::markSeen() {
        const glm::ivec2 c = Dungeon::cellAt(m_player.m_position);
        auto mark = [&](const glm::ivec2& cell) {
            if (m_dungeon.floor(cell)) m_seen[std::size_t(cell.y * m_dungeon.width() + cell.x)] = 1;
        };
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx)
                if (dx == 0 || dz == 0) mark(c + glm::ivec2(dx, dz));
        if (const int r = m_dungeon.roomAt(c); r >= 0) {
            const Room& room = m_dungeon.rooms()[std::size_t(r)];
            for (int z = room.min.y - 1; z <= room.max.y; ++z)
                for (int x = room.min.x - 1; x <= room.max.x; ++x) mark({x, z});
        }
    }

    // Spike traps: while up (trapState 2) they hurt whoever stands on their 4 m tile, once per cycle
    void Game::updateTraps() {
        for (std::size_t t = 0; t < m_dungeon.traps().size(); ++t) {
            m_trapCooldown[t] = std::max(0.0f, m_trapCooldown[t] - kStep);
            if (trapState(t) != 2) continue;
            const glm::vec3 c = m_dungeon.traps()[t].center;
            auto inside = [&](const glm::vec3& p) {
                return std::abs(p.x - c.x) < 1.9f && std::abs(p.z - c.z) < 1.9f;
            };
            if (!m_player.dead() && m_trapCooldown[t] <= 0.0f && inside(m_player.m_position) &&
                !m_player.invulnerable()) {
                m_trapCooldown[t] = rules.spikePeriod - rules.spikeUp;
                m_lastHurt = "spikes";
                hitPlayer(rules.spikeDamage * (1.0f + 0.1f * float(m_depth - 1)), c, true);
                m_events.push_back({EventKind::SpikeHit, m_player.m_position});
            }
            for (std::size_t i = 0; i < m_enemies.size(); ++i) {
                Enemy& e = m_enemies[i];
                if (!e.alive() || e.spikeCooldown > 0.0f || !inside(e.position) || isBoss(e.kind)) continue;
                e.spikeCooldown = rules.spikePeriod - rules.spikeUp;
                damageEnemy(i, rules.spikeEnemyDamage, false, c);
            }
        }
    }

    // Walking over things picks them up: map / compass / lantern items, souls and heals (within 1.3 m)
    void Game::updatePickups() {
        for (FloorItem& it : m_items) {
            if (it.taken || m_player.dead() || flatDistance(it.position, m_player.m_position) > 1.3f)
                continue;
            it.taken = true;
            if (it.kind == ItemKind::Map) m_mapRevealed = true;
            if (it.kind == ItemKind::Compass) m_compass = true;
            if (it.kind == ItemKind::Lantern) m_lantern = true;
            if (it.kind == ItemKind::WayfinderBell) m_wayfinderBell = true;
            if (it.kind == ItemKind::PactSignet) m_pactSignet = true;
            m_events.push_back({EventKind::ItemTaken, it.position, int(it.kind)});
        }
        for (Pickup& p : m_pickups) {
            if (m_player.dead() || flatDistance(p.position, m_player.m_position) > 1.3f) continue;
            if (p.kind == PickupKind::Souls)
                m_player.m_souls += p.amount;
            else
                m_player.m_health = std::min(m_player.maxHealth(), m_player.m_health + float(p.amount));
            m_events.push_back(
                {EventKind::PickedUp, p.position, p.kind == PickupKind::Souls ? p.amount : -p.amount});
            p.amount = 0;
        }
        m_pickups.erase(
            std::remove_if(m_pickups.begin(), m_pickups.end(), [](const Pickup& p) { return p.amount == 0; }),
            m_pickups.end());
    }

    // The boss room: entering it closes the gates and wakes the boss; killing it opens them and offers relics
    void Game::updateBossRoom() {
        const Room& room = m_dungeon.rooms()[std::size_t(m_dungeon.bossRoom())];
        if (!m_bossFight && bossAlive() && !m_player.dead() &&
            room.containsPoint(m_player.m_position, 1.3f)) {
            m_bossFight = true;
            m_dungeon.setGatesClosed(true);
            Enemy& boss = m_enemies[std::size_t(m_boss)];
            boss.state = EnemyState::Notice;
            boss.timer = 0.0f;
            boss.memory = 100.0f;
            m_events.push_back({EventKind::GatesClosed, room.center()});
            m_events.push_back({EventKind::BossAwake, boss.position, int(boss.kind)});
        }
        if (m_bossFight && !bossAlive()) {
            m_bossFight = false;
            m_dungeon.setGatesClosed(false);
            m_events.push_back({EventKind::GatesOpened, room.center()});
            if (m_outcome == RunOutcome::Running) offerRelics(RelicSource::Boss, 50);
        }
    }

} // namespace hd
