// The run itself: derived stats, gear, queries and the fixed step
#include "game/run/Game.h"
#include "game/core/GameMath.h"

#include <mge/core/Random.h>
#include <mge/core/ai/Perception.h>
#include <mge/physics/CapsuleCharacterController.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    // A new run: the class's starting weapon and armour, full health / stamina / flasks, and the first floor
    // of the chosen act. Everything random in the run comes from `runSeed`, so the same seed plays the same.
    Game::Game(std::uint32_t runSeed, RunConfig config)
        : m_runSeed(runSeed), m_config(config), m_player(config.playerClass, config.race) {
        drawRunRelics();
        m_relicRng = mge::Pcg32(mge::hash3i(int(m_runSeed), 1, 0, 0x9e11c5u), 23);
        m_player.m_weapons = {m_player.classDef().weapon, WeaponId::Count};
        m_player.m_armor = m_player.classDef().armor;
        m_player.m_fewerFlasks = descends(Descent::DrySeason) ? 1 : 0;
        m_player.m_health = m_player.maxHealth();
        m_player.m_stamina = m_player.maxStamina();
        m_player.m_flasks = m_player.maxFlasks();
        const int act = std::clamp(config.startAct, 0, kStartingActs - 1);
        startFloor(firstDepthOfAct(act));
        // A late start catches up: relic picks and souls for levels
        m_player.m_souls = 450 * act;
        for (int i = 0; i < 2 * act; ++i) offerRelics(RelicSource::StartBoon, 100 + i);
    }

    // A random modular armour/robe piece or shield for a chest, shop or drop: ALL 9 sets are obtainable
    // cross-class, with heavier & Aurelia high-tier sets becoming likelier deeper down.
    ArmorId Game::randomArmor(std::uint32_t seed) const {
        mge::Pcg32 rng(seed);
        const ArmorSlot slot = ArmorSlot(rng.nextBounded(kArmorSlotCount));
        if (slot == ArmorSlot::Shield) {
            const float r = rng.nextFloat01() + 0.2f * float(actOf(m_depth));
            const int s = r < 0.22f ? 0 : r < 0.42f ? 1 : r < 0.62f ? 2 : r < 0.80f ? 3 : r < 0.94f ? 4 : 5;
            return armorPiece(ArmorSlot::Shield, s);
        }
        const float r = rng.nextFloat01() + 0.22f * float(actOf(m_depth));
        // Tier pools: early robes/light/starter sets (0..4), mid chain/vanguard (3,5), high
        // plate/arcanist/sentinel (6..8)
        static constexpr int kEarly[] = {0, 1, 2, 4};
        static constexpr int kMid[] = {3, 5};
        static constexpr int kHigh[] = {6, 7, 8};
        const int set = r < 0.50f   ? kEarly[rng.nextBounded(4)]
                        : r < 0.86f ? kMid[rng.nextBounded(2)]
                                    : kHigh[rng.nextBounded(3)];
        return armorPiece(slot, set);
    }

    // Gear only changes at a bonfire, standing still, outside a boss fight (an owner's decision)
    bool Game::canChangeGear() const {
        return nearBonfire() && !m_player.dead() && m_player.m_action == PlayerAction::Move && !bossFight();
    }

    // Wears a piece from the bag; the piece it replaces goes into the bag
    bool Game::equipArmor(std::size_t bagIndex) {
        if (!canChangeGear() || bagIndex >= m_player.m_storedArmor.size()) return false;
        const ArmorId piece = m_player.m_storedArmor[bagIndex];
        ArmorId& slot = m_player.m_armor[std::size_t(armorDef(piece).slot)];
        m_player.m_storedArmor.erase(m_player.m_storedArmor.begin() + std::ptrdiff_t(bagIndex));
        if (slot != ArmorId::Count) m_player.m_storedArmor.push_back(slot);
        slot = piece;
        m_events.push_back({EventKind::GearChanged, m_player.m_position});
        return true;
    }

    // Takes a worn piece off into the bag
    bool Game::unequipArmor(ArmorSlot s) {
        ArmorId& slot = m_player.m_armor[std::size_t(s)];
        if (!canChangeGear() || slot == ArmorId::Count) return false;
        m_player.m_storedArmor.push_back(slot);
        slot = ArmorId::Count;
        m_events.push_back({EventKind::GearChanged, m_player.m_position});
        return true;
    }

    // Puts a weapon from the bag into a hand (0 or 1); what was there goes into the bag
    bool Game::equipWeapon(std::size_t bagIndex, int hand) {
        if (!canChangeGear() || bagIndex >= m_player.m_storedWeapons.size() || hand < 0 || hand > 1)
            return false;
        const StoredWeapon w = m_player.m_storedWeapons[bagIndex];
        m_player.m_storedWeapons.erase(m_player.m_storedWeapons.begin() + std::ptrdiff_t(bagIndex));
        const auto h = std::size_t(hand);
        if (m_player.m_weapons[h] != WeaponId::Count)
            m_player.m_storedWeapons.push_back({m_player.m_weapons[h], m_player.m_weaponLevels[h]});
        m_player.m_weapons[h] = w.weapon;
        m_player.m_weaponLevels[h] = w.level;
        m_player.m_comboStep = 0;
        m_events.push_back({EventKind::GearChanged, m_player.m_position});
        return true;
    }

    // Puts a hand's weapon into the bag; the last weapon in hand can't be stored
    bool Game::storeWeapon(int hand) {
        if (!canChangeGear() || hand < 0 || hand > 1) return false;
        const auto h = std::size_t(hand);
        if (m_player.m_weapons[h] == WeaponId::Count || m_player.m_weapons[1 - h] == WeaponId::Count)
            return false;
        m_player.m_storedWeapons.push_back({m_player.m_weapons[h], m_player.m_weaponLevels[h]});
        m_player.m_weapons[h] = WeaponId::Count;
        m_player.m_weaponLevels[h] = 0;
        m_player.m_slot = int(1 - h); // The other hand holds the weapon now
        m_player.m_comboStep = 0;
        m_events.push_back({EventKind::GearChanged, m_player.m_position});
        return true;
    }

    bool Game::bossAlive() const {
        return m_boss >= 0 && m_enemies[std::size_t(m_boss)].alive();
    }

    bool Game::nearForge() const {
        return m_dungeon.hasForge() &&
               flatDistance(m_player.m_position, m_dungeon.forge()) < rules.player.interactRadius + 0.6f;
    }

    // Forge: raises the active weapon's level by one for souls (Rules::forgeDamage gives the damage per
    // level)
    bool Game::upgradeWeapon() {
        int& level = m_player.m_weaponLevels[std::size_t(m_player.m_slot)];
        if (!nearForge() || m_player.dead() || level >= kMaxWeaponLevel || m_player.m_souls < upgradeCost())
            return false;
        m_player.m_souls -= upgradeCost();
        ++level;
        m_events.push_back({EventKind::WeaponUpgraded, m_dungeon.forge(), level});
        return true;
    }

    bool Game::nearBonfire() const {
        return flatDistance(m_player.m_position, m_dungeon.bonfire()) < rules.player.interactRadius;
    }

    bool Game::nearLyra() const {
        return m_dungeon.hasLyra() &&
               flatDistance(m_player.m_position, m_dungeon.lyra()) < rules.player.interactRadius + 0.5f;
    }

    bool Game::nearKrag() const {
        return m_dungeon.hasKrag() &&
               flatDistance(m_player.m_position, m_dungeon.krag()) < rules.player.interactRadius + 0.5f;
    }

    int Game::nearTablet() const {
        const float r = rules.player.interactRadius + 0.4f;
        const auto& tabs = m_dungeon.tablets();
        for (std::size_t i = 0; i < tabs.size(); ++i)
            if (flatDistance(m_player.m_position, tabs[i].position) < r) return int(i);
        return -1;
    }

    // The map: has the hero seen this cell of the dungeon grid?
    bool Game::seen(const glm::ivec2& c) const {
        if (c.x < 0 || c.y < 0 || c.x >= m_dungeon.width() || c.y >= m_dungeon.height()) return false;
        return m_seen[std::size_t(c.y * m_dungeon.width() + c.x)] != 0;
    }

    // Spike traps cycle on a timer: 0 = down, 1 = warning (rattling), 2 = up and hurting
    int Game::trapState(std::size_t trap) const {
        const SpikeTrap& t = m_dungeon.traps()[trap];
        const float c = std::fmod(m_time + t.phase, rules.spikePeriod);
        return c < rules.spikeWarn ? 0 : (c < rules.spikeUp ? 1 : 2);
    }

    // How long a creature's tell lasts before the blow: its kind's windup, changed by the ability (slams are
    // slower, dashes and summons fixed), and shorter for Swift elites, follow-up swings and second phases.
    // Raise these to make fights easier to read
    float Game::windupTime(const Enemy& e) const {
        float t = rules.stats(e.kind).windup;
        switch (e.ability) {
        case Ability::Slam: t *= 1.15f; break;
        case Ability::Dash: t = 0.55f; break;
        case Ability::Summon: t = 1.2f; break;
        case Ability::Held: t *= 1.75f; break;
        case Ability::Spin: t *= 1.25f; break;
        case Ability::Leap: t = std::max(t, 0.6f); break;
        case Ability::Blink: t = 0.55f; break;
        case Ability::Burst: t = 0.9f; break;
        default: break;
        }
        if (e.is(Elite::Swift)) t *= 0.7f;
        if (e.combo > 0) t *= 0.6f;
        if (e.phase2) t *= 0.8f;
        return t;
    }

    // What the interact button would do right now, nearest kinds first (the HUD shows the prompt)
    Game::Interaction Game::interaction() const {
        if (m_player.dead()) return Interaction::None;
        const float r = rules.player.interactRadius;
        for (const Chest& c : m_chests)
            if (!c.opened && !guarded(c) && flatDistance(m_player.m_position, c.position) < r)
                return Interaction::Chest;
        for (const WeaponPickup& w : m_weaponPickups)
            if (!w.taken && flatDistance(m_player.m_position, w.position) < r * 0.8f)
                return Interaction::Weapon;
        for (const ArmorPickup& a : m_armorPickups)
            if (!a.taken && flatDistance(m_player.m_position, a.position) < r * 0.8f)
                return Interaction::Armor;
        if (nearForge()) return Interaction::Forge;
        if (nearShop(Shop::Altar)) return Interaction::Altar;
        if (nearShop(Shop::Merchant)) return Interaction::Merchant;
        if (nearBonfire()) return Interaction::Bonfire;
        if (nearLyra()) return Interaction::Lyra;
        if (nearKrag()) return Interaction::Krag;
        if (nearRoomEvent() >= 0) return Interaction::RoomEvent;
        if (nearTablet() >= 0) return Interaction::Tablet;
        if (flatDistance(m_player.m_position, m_dungeon.trapdoor()) < r && !bossAlive())
            return Interaction::Descend;
        return Interaction::None;
    }

    // Pays stamina for an action. Any stamina left is enough (the bar may go to 0), then it waits
    // staminaDelay before regenerating
    bool Game::spend(float cost) {
        if (m_player.m_stamina <= 0.0f) {
            m_events.push_back({EventKind::NotEnoughStamina, m_player.m_position});
            return false;
        }
        m_player.m_stamina =
            std::max(0.0f, m_player.m_stamina - cost); // Allowed while any stamina is left (goes to 0)
        m_player.m_staminaCooldown = rules.player.staminaDelay;
        return true;
    }

    // Buys one level in an attribute at a bonfire; gaining Vigor also fills the new health
    bool Game::levelUp(Stat stat) {
        if (!nearBonfire() || m_player.dead() || m_player.m_souls < m_player.nextLevelCost()) return false;
        m_player.m_souls -= m_player.nextLevelCost();
        const float healthBefore = m_player.maxHealth();
        ++m_player.m_levels[std::size_t(stat)];
        m_player.m_health += m_player.maxHealth() - healthBefore;
        m_player.m_stamina = m_player.maxStamina();
        m_events.push_back({EventKind::LeveledUp, m_player.m_position, int(stat)});
        return true;
    }

    // One fixed 60 Hz step of the whole run, in order: the hero, every creature, queued summons, bolts,
    // hazards, traps, pickups, the boss room, and pushing bodies apart. Nothing moves while a relic is being
    // chosen or during hitstop (the brief freeze on a heavy hit)
    void Game::step(const Input& pressed) {
        // Presses during a freeze are kept for the step after it, so no input is lost
        m_buffered.light |= pressed.light;
        m_buffered.heavy |= pressed.heavy;
        m_buffered.roll |= pressed.roll;
        m_buffered.skill |= pressed.skill;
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
        input.skill = m_buffered.skill;
        input.interact = m_buffered.interact;
        input.flask = m_buffered.flask;
        input.swap = m_buffered.swap;
        input.item = m_buffered.item;
        m_buffered = {};
        m_time += kStep;
        m_reactions = 0;
        m_player.m_foesNear = int(std::count_if(m_enemies.begin(), m_enemies.end(), [&](const Enemy& e) {
            return e.alive() && flatDistance(e.position, m_player.m_position) < rules.relics.near;
        }));
        const int depthBefore = m_depth;
        m_player.update(*this, input);
        if (m_depth != depthBefore) return; // A new floor starts next step
        for (std::size_t i = 0; i < m_enemies.size(); ++i) m_enemies[i].update(*this, i);
        for (const auto& [position, room] : m_summonQueue) {
            addEnemy(EnemyKind::Minion, position, 0.0f);
            Enemy& s = m_enemies.back();
            s.summoned = true;
            s.room = room;
            s.state = EnemyState::Notice;
            s.memory = 8.0f;
            s.lastSeen = m_player.m_position;
        }
        // Summons are added after the enemy loop (adding during it would move the list under its feet)
        m_summonQueue.clear();
        updateBolts();
        updateHazards();
        updateTraps();
        updatePickups();
        updateBossRoom();
        updateChallenge();
        separate();
    }

    // The enemy to lock on to: the nearest, preferring those in front (each radian off-centre counts as 3 m)
    int Game::lockOnCandidate(float range) const {
        int best = -1;
        float bestScore = 1e9f;
        for (std::size_t i = 0; i < m_enemies.size(); ++i) {
            const Enemy& e = m_enemies[i];
            if (!e.alive()) continue;
            const float d = flatDistance(e.position, m_player.m_position);
            if (d > range || !m_dungeon.lineOfSight(m_player.m_position, e.position))
                continue; // Never through walls
            const float angle = std::abs(wrapAngle(yawOf(e.position - m_player.m_position) - m_player.m_yaw));
            const float score = d + angle * 3.0f;
            if (score < bestScore) {
                bestScore = score;
                best = int(i);
            }
        }
        return best;
    }

} // namespace hd
