// Interaction with the world: collision moves for every body, and what E / A does (chests, pickups, shops...)
#include "game/run/Game.h"
#include "game/core/GameMath.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    // Moves any body (hero or creature) as a capsule through the dungeon's collision: slides along walls,
    // climbs steps up to 0.3 m. Returns true when it hit a wall
    bool Game::moveCapsule(glm::vec3& feet, const glm::vec3& delta, float radius, bool& grounded) const {
        mge::Capsule capsule;
        capsule.feet = feet;
        capsule.radius = radius;
        capsule.height = rules.player.height;
        mge::CapsuleMoveOptions options;
        options.wasGrounded = grounded;
        options.stepHeight = 0.3f;
        const mge::CapsuleMoveResult r = mge::moveCapsule(capsule, delta, m_dungeon.collider(), options);
        feet = r.feet;
        grounded = r.grounded;
        return r.hitWall;
    }

    // The interact button (E / A): does what interaction() says is nearest
    void Game::interact() {
        const float r = rules.player.interactRadius;
        switch (interaction()) {
        // Chests offer a choice of relics; golden chests and shrines draw from better pools
        case Interaction::Chest:
            for (std::size_t i = 0; i < m_chests.size(); ++i) {
                Chest& c = m_chests[i];
                if (c.opened || guarded(c) || flatDistance(m_player.m_position, c.position) >= r) continue;
                c.opened = true;
                m_events.push_back({EventKind::ChestOpened, c.position, int(c.kind)});
                if (c.kind == ChestKind::Challenge) {
                    startChallenge(m_dungeon.roomAt(Dungeon::cellAt(c.position)));
                    break;
                }
                if (c.kind == ChestKind::Cursed) { // Twice the prize, and its price
                    curse(std::uint32_t(i));
                    offerRelics(RelicSource::Treasure, int(i) + 200);
                }
                const RelicSource source = c.kind == ChestKind::Golden   ? RelicSource::Treasure
                                           : c.kind == ChestKind::Shrine ? RelicSource::Shrine
                                           : c.kind == ChestKind::Cursed ? RelicSource::Treasure
                                                                         : RelicSource::Chest;
                offerRelics(source, int(i));
                break;
            }
            break;
        case Interaction::Weapon:
            for (WeaponPickup& w : m_weaponPickups) {
                if (w.taken || flatDistance(m_player.m_position, w.position) >= r * 0.8f) continue;
                // An empty hand takes it; otherwise it goes to the bag (changed at a bonfire)
                w.taken = true;
                const int empty = m_player.m_weapons[0] == WeaponId::Count   ? 0
                                  : m_player.m_weapons[1] == WeaponId::Count ? 1
                                                                             : -1;
                if (empty >= 0) {
                    m_player.m_weapons[std::size_t(empty)] = w.weapon;
                    m_player.m_weaponLevels[std::size_t(empty)] = w.level;
                    m_player.m_slot = empty;
                    m_player.m_comboStep = 0;
                } else {
                    m_player.m_storedWeapons.push_back({w.weapon, w.level});
                }
                m_events.push_back({EventKind::WeaponTaken, w.position, int(w.weapon)});
                break;
            }
            break;
        // Armour always goes to the bag (worn at a bonfire)
        case Interaction::Armor:
            for (ArmorPickup& a : m_armorPickups) {
                if (a.taken || flatDistance(m_player.m_position, a.position) >= r * 0.8f) continue;
                a.taken = true;
                m_player.m_storedArmor.push_back(a.armor);
                m_events.push_back({EventKind::ArmorTaken, a.position, int(a.armor)});
                break;
            }
            break;
        // Forge and shops only open their menus in the view; buying goes through Game::upgradeWeapon / buy
        case Interaction::Forge: m_events.push_back({EventKind::ForgeOpened, m_dungeon.forge()}); break;
        case Interaction::Altar:
            m_events.push_back({EventKind::ShopOpened, m_dungeon.altar(), int(Shop::Altar)});
            break;
        case Interaction::Merchant:
            m_events.push_back({EventKind::ShopOpened, m_dungeon.merchant(), int(Shop::Merchant)});
            break;
        case Interaction::Lyra:
            m_events.push_back({EventKind::NpcTalked, m_dungeon.lyra(), 0}); // lore::NpcKind::Lyra
            break;
        case Interaction::Krag:
            m_events.push_back({EventKind::NpcTalked, m_dungeon.krag(), 1}); // lore::NpcKind::Krag
            break;
        case Interaction::RoomEvent: useRoomEvent(nearRoomEvent()); break;
        case Interaction::Tablet:
            if (const int idx = nearTablet(); idx >= 0) {
                const TabletSpawn& t = m_dungeon.tablets()[std::size_t(idx)];
                if (t.lesson >= 0) {
                    if (!learnt(Lesson(t.lesson))) m_lesson = Lesson(t.lesson);
                    m_events.push_back({EventKind::LessonRead, t.position, t.lesson});
                } else {
                    m_events.push_back({EventKind::TabletRead, t.position, t.codexId});
                }
            }
            break;
        case Interaction::Bonfire:
            // One rest per floor heals and refills; the bonfire is also where levels are bought (the view)
            if (!m_rested) {
                m_rested = true;
                const float rest = m_player.maxHealth() * (descends(Descent::ColdEmbers) ? 0.5f : 1.0f);
                m_player.m_health = std::min(m_player.maxHealth(), m_player.m_health + rest);
                m_player.m_flasks = m_player.maxFlasks();
            }
            m_player.m_stamina = m_player.maxStamina();
            m_events.push_back({EventKind::Rested, m_dungeon.bonfire(), m_rested ? 1 : 0});
            break;
        // The trapdoor: down to the next floor, once the boss is dead
        case Interaction::Descend:
            if (bossAlive()) {
                m_events.push_back({EventKind::NeedBoss, m_dungeon.trapdoor()});
                break;
            }
            startFloor(m_depth + 1);
            m_events.push_back({EventKind::Descended, m_player.m_position, m_depth});
            break;
        case Interaction::None: break;
        }
    }

} // namespace hd
