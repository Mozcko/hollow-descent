#include "game/run/Bot.h"

#include "game/core/GameMath.h"

#include <mge/core/Random.h>

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    bool Bot::answers(const Enemy& enemy, int index) const {
        return float(mge::hash2i(index, enemy.attacks, 0xb07u) % 1000u) < m_skill * 1000.0f;
    }

    // The way to a goal along the navmesh, asked again six times a second
    glm::vec2 Bot::towards(const Game& game, const glm::vec3& goal) {
        const glm::vec3 me = game.player().position();
        if (m_tick - m_pathTick >= 10 || flatDistance(goal, m_pathGoal) > 2.0f ||
            flatDistance(m_next, me) < 0.4f) {
            m_pathTick = m_tick;
            m_pathGoal = goal;
            m_next = goal;
            const mge::NavPath path = game.dungeon().navmesh().findPath(me, goal);
            for (std::size_t i = 1; i < path.points.size(); ++i)
                if (flatDistance(path.points[i], me) > 0.5f) {
                    m_next = path.points[i];
                    break;
                }
        }
        const glm::vec2 to(m_next.x - me.x, m_next.z - me.z);
        return glm::length(to) > 0.1f ? glm::normalize(to) : glm::vec2(0.0f);
    }

    // The bonfire while there is something to do there, then every chest, then the boss and the way down
    glm::vec3 Bot::objective(const Game& game) {
        const Player& p = game.player();
        const Dungeon& d = game.dungeon();
        const bool hurt = p.health() < p.maxHealth() * 0.6f && p.flasks() == 0;
        if ((!game.restedHere() && hurt) || p.souls() >= p.nextLevelCost() + 50 * game.depth())
            return d.bonfire();
        float best = 1e9f;
        glm::vec3 goal = d.trapdoor();
        if (m_floorTick < 60 * 60 * 6) // Not for ever: something may be out of reach
            for (const Chest& c : game.chests()) {
                const bool risky = c.kind == ChestKind::Challenge && p.health() < p.maxHealth() * 0.8f;
                const float distance = flatDistance(c.position, p.position());
                if (c.opened || risky || (game.guarded(c) && m_given >= 0) || distance >= best) continue;
                best = distance;
                goal = c.position;
            }
        return goal;
    }

    Input Bot::fight(const Game& game, int target) {
        Input input;
        const Player& p = game.player();
        const Enemy& e = game.enemies()[std::size_t(target)];
        const EnemyStats& stats = game.rules.stats(e.kind);
        const glm::vec3 me = p.position();
        const float distance = flatDistance(me, e.position);
        const glm::vec2 to(e.position.x - me.x, e.position.z - me.z);
        const glm::vec2 facing = distance > 0.01f ? to / distance : glm::vec2(0.0f, 1.0f);
        input.lockOn = true;
        input.lockYaw = std::atan2(to.x, to.y);

        // Blows about to land, from anyone near
        for (std::size_t i = 0; i < game.enemies().size(); ++i) {
            const Enemy& o = game.enemies()[i];
            if (!o.alive() || !o.attacking() || !answers(o, int(i))) continue;
            const EnemyStats& other = game.rules.stats(o.kind);
            const float away = flatDistance(me, o.position);
            const float left = game.windupTime(o) - o.timer;
            const float area = areaOf(o.ability, other);
            const glm::vec3 out = flatDir(o.position, me);
            if (o.ability == Ability::Leap && o.state == EnemyState::Strike) {
                input.move = {out.z, -out.x}; // Out from under it
                return input;
            }
            if (o.state != EnemyState::Windup || o.ability == Ability::Leap) continue;
            const float reach = area > 0.0f                  ? area + 0.6f
                                : o.ability == Ability::Dash ? 6.0f
                                                             : other.attackRange + 0.9f;
            if (other.ranged || away > reach) continue;
            if (left > 0.08f && left < 0.2f && area <= 0.0f && p.canParry() && int(i) == target &&
                o.attacks % 2 == 0) {
                input.block = input.light = true;
                return input;
            }
            if (left < 0.14f) {
                input.roll = true;
                input.move = area > 0.0f ? glm::vec2(out.x, out.z) : glm::vec2(out.z, -out.x);
                return input;
            }
        }
        // Bolts on their way
        for (const Bolt& b : game.bolts()) {
            if (b.fromPlayer || flatDistance(b.position, me) > 2.2f || m_tick % 100 > m_skill * 100) continue;
            input.roll = true;
            input.move = glm::normalize(glm::vec2(b.velocity.z, -b.velocity.x) + glm::vec2(0.001f));
            return input;
        }
        const bool weak = p.health() < p.maxHealth() * 0.45f;
        if (weak && p.flasks() > 0) {
            if (distance > 3.5f || !e.attacking()) {
                input.flask = m_tick % 20 == 0;
            }
            input.move = -facing;
            return input;
        }
        const bool magic = p.weaponDef().grip == Grip::Magic;
        const float reach = magic ? 6.5f : p.weaponDef().combo[0].reach + stats.radius - 0.2f;
        const bool clear = game.dungeon().lineOfSight(me, e.position);
        if (distance < reach && clear) {
            const bool opening = !e.attacking() || e.state == EnemyState::Strike;
            if (p.stamina() > p.maxStamina() * 0.3f && (opening || magic)) {
                if (p.stamina() > p.maxStamina() * 0.7f && m_tick % 90 == 0)
                    input.skill = true;
                else if (e.suffers(Status::Frost) && m_tick % 40 == 0)
                    input.heavy = true;
                else
                    input.light = m_tick % 8 == 0;
            } else {
                input.move = magic || p.stamina() < 10.0f ? -facing : glm::vec2(facing.y, -facing.x);
            }
            if (magic && distance < 3.0f) input.move = -facing;
        } else {
            input.move = towards(game, e.position);
        }
        return input;
    }

    Input Bot::think(const Game& game) {
        ++m_tick;
        if (game.depth() != m_depth) {
            m_depth = game.depth();
            m_floorTick = 0;
            m_target = m_given = -1;
        }
        ++m_floorTick;
        const Player& p = game.player();
        const glm::vec3 me = p.position();
        int nearest = -1;
        float best = 12.0f;
        for (std::size_t i = 0; i < game.enemies().size(); ++i) {
            const Enemy& e = game.enemies()[i];
            const float distance = flatDistance(e.position, me);
            if (!e.alive() || distance >= best || (int(i) == m_given && m_tick < m_givenUntil) ||
                (isBoss(e.kind) && !game.bossFight()))
                continue;
            if (!e.aggressive() && !game.dungeon().lineOfSight(me, e.position)) continue;
            best = distance;
            nearest = int(i);
        }
        if (nearest >= 0) {
            m_stuck = 0;
            // One it can't reach or hurt is left alone for a while
            const float health = game.enemies()[std::size_t(nearest)].health;
            if (nearest != m_target || health < m_targetHealth) {
                m_target = nearest;
                m_targetHealth = health;
                m_targetTick = m_tick;
            } else if (m_tick - m_targetTick > 60 * 15) {
                m_given = nearest;
                m_givenUntil = m_tick + 60 * 15;
                m_target = -1;
            }
            return fight(game, nearest);
        }
        Input input;
        if (p.health() < p.maxHealth() * 0.5f && p.flasks() > 0 && m_tick % 30 == 0) {
            input.flask = true;
            return input;
        }
        const glm::vec3 goal = objective(game);
        input.move = towards(game, goal);
        const auto can = game.interaction();
        const bool wanted =
            can == Game::Interaction::Chest || can == Game::Interaction::RoomEvent ||
            (can == Game::Interaction::Bonfire && flatDistance(goal, game.dungeon().bonfire()) < 0.1f) ||
            (can == Game::Interaction::Descend && flatDistance(goal, game.dungeon().trapdoor()) < 0.1f);
        if (wanted && m_tick % 20 == 0) input.interact = true;
        // Against something that won't let it by: break it, or roll out
        if (m_tick % 30 == 0) {
            m_stuck = flatDistance(me, m_lastPlace) < 0.3f && !wanted ? m_stuck + 1 : 0;
            m_lastPlace = me;
        }
        // Around a pillar it pushes straight against: a second to one side, by chance
        if (m_stuck >= 2 && m_tick > m_asideUntil) {
            m_asideUntil = m_tick + 60;
            const float side = mge::hash2i(m_tick, 7, 0x51deu) % 2u == 0 ? 1.0f : -1.0f;
            m_aside = glm::vec2(-input.move.y, input.move.x) * side - input.move * 0.3f;
        }
        if (m_tick < m_asideUntil) input.move = m_aside;
        if (m_stuck >= 2 && m_tick % 30 == 10) input.light = true;
        if (m_stuck >= 4 && m_tick % 30 == 20) {
            input.roll = true;
            const float angle = float(mge::hash2i(m_tick, 3, 0x57u) % 628u) * 0.01f;
            input.move = {std::sin(angle), std::cos(angle)};
        }
        return input;
    }

    void Bot::manage(Game& game) {
        while (game.choosingRelic()) {
            const std::array<Offer, 3>& choice = game.relicChoice();
            int pick = 0;
            float best = -1.0f;
            for (int i = 0; i < 3; ++i) {
                const Offer& o = choice[std::size_t(i)];
                float worth = 1.0f + 0.1f * float(mge::hash2i(m_tick, i, 0x91u) % 10u);
                if (o.kind == OfferKind::WeaponUpgrade) worth += 4.0f;
                if (o.kind == OfferKind::Relic) {
                    const Rarity rarity = relicInfo(o.relic).rarity;
                    worth += rarity == Rarity::Rare ? 4.0f : rarity == Rarity::Common ? 2.0f : 0.0f;
                    if (game.player().completes(o.relic) != Relic::Count) worth += 20.0f;
                }
                if (worth > best) {
                    best = worth;
                    pick = i;
                }
            }
            game.chooseRelic(pick);
        }
        // Vigor first, then what the weapon asks for
        if (!game.nearBonfire()) return;
        const WeaponScaling& ws = weaponScaling(game.player().weapon());
        int main = 0;
        for (int i = 1; i < 3; ++i)
            if (ws.scaling[std::size_t(i)] > ws.scaling[std::size_t(main)]) main = i;
        for (int guard = 0; guard < 20; ++guard) {
            const Stat stat =
                game.player().levelsBought() % 2 == 0 ? Stat::Vigor : Stat(int(Stat::Strength) + main);
            if (!game.levelUp(stat)) break;
        }
    }

} // namespace hd
