// The weapon skills in play: gathering, blows, bolts (what each does is data, core/Skills.h)
#include "game/run/Game.h"
#include "game/core/GameMath.h"

#include <algorithm>
#include <cmath>

namespace hd {

    using namespace detail;

    // The skill in progress, every step
    void Game::updateSkill() {
        const SkillDef& skill = m_player.skill();
        const AttackDef& a = m_player.weaponDef().skill;
        const float t = m_player.m_actionTime;
        if (t >= a.time) {
            m_player.m_action = PlayerAction::Move;
            return;
        }
        if (t < a.hitStart) {
            if (skill.gather > 0.0f) gather(skill.gather);
            return;
        }
        if (!m_player.m_projectileFired) {
            m_player.m_projectileFired = true;
            m_events.push_back({EventKind::SkillStruck, m_player.m_position, int(a.reach * 10.0f)});
            if (skill.bolts > 0) throwSkillBolts();
            trigger(On::Skill);
        }
        if (t >= a.hitEnd) return;
        // Its window split in blows: each one may hit everybody again
        const int blow =
            std::min(skill.blows - 1, int((t - a.hitStart) / (a.hitEnd - a.hitStart) * float(skill.blows)));
        if (blow != m_player.m_skillBlow) {
            m_player.m_skillBlow = blow;
            std::fill(m_player.m_hitThisSwing.begin(), m_player.m_hitThisSwing.end(), false);
            if (blow > 0) m_events.push_back({EventKind::Attack, m_player.m_position, 0});
        }
        skillBlow();
    }

    // Everyone in reach takes the current blow once
    void Game::skillBlow() {
        const SkillDef& skill = m_player.skill();
        const AttackDef& a = m_player.weaponDef().skill;
        const float weight = movesetDef(m_player.weaponDef().family).weight * (skill.blows > 1 ? 1.0f : 1.6f);
        const Status status = skill.status != Status::Count ? skill.status : m_player.weaponDef().status;
        bool landed = false;
        for (std::size_t i = 0; i < m_enemies.size(); ++i) {
            const float reach = a.reach + rules.stats(m_enemies[i].kind).radius;
            if (!m_enemies[i].alive() || m_player.m_hitThisSwing[i] ||
                !inReach(m_player.m_position, m_player.m_yaw, m_enemies[i].position, reach, a.cone))
                continue;
            m_player.m_hitThisSwing[i] = true;
            landed = true;
            damageEnemy(i, m_player.attackDamage(a), skill.heavy, m_player.m_position, skill.critical,
                        weight);
            m_enemies[i].knockback *= skill.throwBack;
            for (int k = 0; k < skill.doses; ++k) applyWeaponStatus(i, status);
            relicsOnBlow(i, m_player.m_skillBlow == skill.blows - 1, skill.critical);
            if (skill.stuns) stun(i);
        }
        for (std::size_t b = 0; b < m_dungeon.breakables().size(); ++b) {
            const glm::vec3 p = m_dungeon.breakables()[b].position;
            if (!m_dungeon.propBroken(int(b)) &&
                inReach(m_player.m_position, m_player.m_yaw, p, a.reach + 0.9f, a.cone))
                breakProp(int(b));
        }
        if (landed) m_hitstop = std::max(m_hitstop, std::clamp(0.05f * weight, 0.03f, 0.13f));
    }

    // Drags the creatures around towards the hero, to arm's length (bosses stand their ground)
    void Game::gather(float radius) {
        for (Enemy& e : m_enemies) {
            const float near = 1.5f + rules.stats(e.kind).radius;
            const float distance = flatDistance(e.position, m_player.m_position);
            if (!e.alive() || isBoss(e.kind) || distance >= radius) continue;
            if (!m_dungeon.lineOfSight(m_player.m_position, e.position)) continue;
            e.knockback =
                distance > near ? flatDir(e.position, m_player.m_position) * 11.0f : glm::vec3(0.0f);
        }
    }

    void Game::throwSkillBolts() {
        const SkillDef& skill = m_player.skill();
        const AttackDef& heavy = m_player.weaponDef().heavy;
        const glm::vec3 from = m_player.m_position + glm::vec3(0.0f, 1.2f, 0.0f);
        const float damage = m_player.attackDamage(heavy) * skill.boltDamage;
        for (int k = 0; k < skill.bolts; ++k) {
            const float along = skill.bolts > 1 ? float(k) / float(skill.bolts - 1) - 0.5f : 0.0f;
            const float yaw = m_player.m_yaw + glm::radians(skill.fan) * along;
            const glm::vec3 direction(std::sin(yaw), 0.0f, std::cos(yaw));
            m_bolts.push_back({from + direction * 0.7f, direction * 15.0f, damage, 0.8f, true,
                               BoltKind::Magic, m_player.weaponDef().status});
        }
        m_events.push_back({EventKind::EnemyCast, from, 1});
    }

} // namespace hd
