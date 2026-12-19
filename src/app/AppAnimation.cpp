// Animation: the hero's, the creatures' and the props' clips each frame
#include "app/App.h"

namespace hd::app {

    auto HollowDescentApp::attackClip(const hd::Actor& actor, const hd::Enemy& e, bool zombie) const -> int {
        auto clipOr = [&](const char* name) {
            const int c = actor.clip(name);
            return c >= 0 ? c : actor.clip("Sword_Regular_A");
        };
        switch (e.ability) {
        case Ability::Bolt:
        case Ability::Volley: return clipOr("Spell_Simple_Shoot");
        case Ability::Summon: return clipOr("Spell_Simple_Enter");
        case Ability::Slam: return clipOr("Sword_Heavy_Combo");
        case Ability::Dash: return clipOr("Sword_Dash");
        case Ability::Melee: break;
        }
        if (zombie) return clipOr("Zombie_Scratch");
        switch (e.kind) {
        case EnemyKind::Rogue:
        case EnemyKind::Stalker: return clipOr("Melee_Hook");
        case EnemyKind::Warrior:
        case EnemyKind::Warden: return clipOr("Sword_Regular_B");
        default: return clipOr("Sword_Regular_A");
        }
    }

    void HollowDescentApp::animate(float dt) {
        const Timed timed(m_perf.animateAcc);
        refreshPlayerGear();
        const hd::Rules& rules = m_game->rules;
        const hd::PlayerRules& pr = rules.player;
        const glm::vec3 position = m_game->player().position();
        const glm::vec2 velocity =
            glm::vec2(position.x - m_lastPlayer.x, position.z - m_lastPlayer.z) / std::max(dt, 1e-4f);
        m_lastPlayer = position;
        const float speed = dt > 0.0f ? glm::length(velocity) : 0.0f;
        const HeroClips& c = m_heroClips;
        const GripClips& g = m_gripClips;
        hd::Actor& p = m_player;
        auto normalized = [&](int clip, float t, float duration) {
            p.play(clip, std::clamp(t / duration, 0.0f, 1.0f) * p.duration(clip), false, 0.08f);
        };
        const float t = m_game->player().actionTime();
        switch (m_game->player().action()) {
        case PlayerAction::Move:
            if (speed > 0.6f) {
                int clip = c.run;
                const float yaw = m_game->player().yaw();
                const glm::vec2 fwd(std::sin(yaw), std::cos(yaw)), right(-std::cos(yaw), std::sin(yaw));
                const glm::vec2 dir = velocity / speed;
                if (glm::dot(dir, fwd) < -0.5f)
                    clip = c.walkBack;
                else if (glm::dot(dir, right) > 0.7f)
                    clip = c.strafeRight;
                else if (glm::dot(dir, right) < -0.7f)
                    clip = c.strafeLeft;
                m_runTime += dt * std::clamp(speed / pr.runSpeed, 0.5f, 1.3f);
                p.play(clip, m_runTime, true, 0.15f);
            } else {
                p.play(m_game->player().blocking() ? g.block : g.idle, m_clock, true, 0.2f);
            }
            break;
        case PlayerAction::Roll: normalized(c.roll, t, pr.rollTime); break;
        case PlayerAction::LightAttack:
            normalized(g.combo[std::clamp(m_game->player().comboStep(), 0, 2)], t,
                       m_game->player().currentAttack().time);
            break;
        case PlayerAction::HeavyAttack: {
            const hd::AttackDef& a = m_game->player().currentAttack();
            const Swing& s = g.heavy;
            if (s.impact < 0.0f) {
                normalized(s.clip, t, a.time);
            } else {
                // Windup up to the blow at the rules' hitStart, then the follow-through to the end
                const float clipTime =
                    t < a.hitStart ? s.start + (s.impact - s.start) * (t / a.hitStart)
                                   : s.impact + (s.end - s.impact) *
                                                    std::min(1.0f, (t - a.hitStart) / (a.time - a.hitStart));
                p.play(s.clip, clipTime, false, 0.08f);
            }
            break;
        }
        case PlayerAction::Parry: normalized(g.parry, t, pr.parryTime); break;
        case PlayerAction::Riposte: normalized(g.riposte, t, pr.riposteTime); break;
        case PlayerAction::Hit: normalized(c.hit, t, pr.hitStunTime); break;
        case PlayerAction::GuardBreak: normalized(c.blockHit, t, pr.guardBreakTime * 0.6f); break;
        case PlayerAction::Flask: normalized(c.drink, t, pr.flaskTime); break;
        case PlayerAction::UseItem: normalized(c.drink, t, m_game->rules.items.useTime); break;
        case PlayerAction::Throw: normalized(c.throwing, t, m_game->rules.items.throwTime); break;
        case PlayerAction::Dead: p.play(c.death, m_deathTimer, false, 0.1f); break;
        }
        if (m_game->player().health() < m_playerLastHealth) m_playerFlash = 1.0f;
        m_playerLastHealth = m_game->player().health();
        m_playerFlash = std::max(0.0f, m_playerFlash - dt * kFlashFade);
        p.setFlash(m_registry, glm::vec4(kPlayerFlash, kFlashStrength * m_playerFlash));
        p.update(m_registry, dt, position, m_game->player().yaw(), raceBuild(m_game->player().race()));

        while (m_enemyViews.size() < m_game->enemies().size()) addEnemyView(); // Summoned minions
        for (std::size_t i = 0; i < m_enemyViews.size(); ++i) {
            const hd::Enemy& e = m_game->enemies()[i];
            const hd::EnemyStats& stats = rules.stats(e.kind);
            EnemyView& v = m_enemyViews[i];
            hd::Actor& a = v.actor;
            if (e.health < v.lastHealth) v.flash = 1.0f;
            v.lastHealth = e.health;
            v.flash = std::max(0.0f, v.flash - dt * kFlashFade);
            a.setFlash(m_registry, glm::vec4(1.0f, 1.0f, 1.0f, kFlashStrength * v.flash));
            const int attack = attackClip(a, e, v.zombie);
            const float d = a.duration(attack);
            const bool dash = e.ability == Ability::Dash;
            const float h = dash ? 0.3f : 0.45f; // Where the blow lands in the attack clip
            auto segment = [&](float duration, float from, float to) {
                const float k = std::clamp(e.timer / std::max(duration, 1e-4f), 0.0f, 1.0f);
                a.play(attack, (from + (to - from) * k) * d, false, 0.12f);
            };
            auto named = [&](const char* clip) { return a.clip(clip); };
            switch (e.state) {
            case EnemyState::Idle:
                a.play(named(v.zombie ? "Zombie_Idle_Loop" : "Idle_Loop"), m_clock + v.idleOffset, true,
                       0.3f);
                break;
            case EnemyState::Notice:
                a.play(named(v.zombie ? "Zombie_Idle_Loop" : "Sword_Idle"), m_clock, true, 0.15f);
                break;
            case EnemyState::Wander:
            case EnemyState::Return:
                v.runTime += dt;
                a.play(named(v.zombie ? "Zombie_Walk_Fwd_Loop" : "Walk_Loop"), v.runTime, true, 0.25f);
                break;
            case EnemyState::Chase:
                v.runTime += dt * std::clamp(stats.speed / 3.5f, 0.7f, 1.2f);
                a.play(named(v.zombie ? "Zombie_Walk_Fwd_Loop" : "Jog_Fwd_Loop"), v.runTime, true, 0.2f);
                break;
            case EnemyState::Retreat:
                v.runTime += dt;
                a.play(named("Walk_Loop"), v.runTime, true, 0.2f);
                break;
            case EnemyState::Windup: {
                const float windup = m_game->windupTime(e);
                segment(windup, e.combo > 0 ? 0.2f : 0.0f, h);
                // The tell: a glint just before the blow
                if (windup - e.timer < 0.3f && v.glintedAttack != e.attacks) {
                    v.glintedAttack = e.attacks;
                    m_glint.burst(14, e.position + glm::vec3(0.0f, 1.9f * stats.scale, 0.0f) +
                                          e.forward() * 0.3f);
                    play(m_sndTell, 0.25f);
                }
                break;
            }
            case EnemyState::Strike:
                segment(dash ? 0.45f : stats.active, h, h + (dash ? 0.3f : 0.15f));
                break;
            case EnemyState::Recover: segment(stats.recover, h + 0.15f, 1.0f); break;
            case EnemyState::Stagger:
                a.play(named("Hit_Knockback"),
                       std::clamp(e.timer / stats.stagger, 0.0f, 1.0f) * a.duration(named("Hit_Knockback")),
                       false, 0.08f);
                break;
            case EnemyState::Parried:
                a.play(named("Idle_Shield_Break"),
                       std::min(e.timer * 0.4f, a.duration(named("Idle_Shield_Break")) * 0.6f), false, 0.08f);
                break;
            case EnemyState::Dead: a.play(named("Death01"), e.timer, false, 0.1f); break;
            }
            a.update(m_registry, dt, e.position, e.yaw, stats.scale);
            if (v.aura) {
                if (!e.alive() && v.auraEmitter.emitting()) v.auraEmitter.stop();
                v.auraEmitter.update(dt, e.position + glm::vec3(0.0f, 0.8f, 0.0f));
            }
        }
        const hd::Dungeon& dungeon = m_game->dungeon();
        const float k = std::min(1.0f, dt * 6.0f);
        (void)k;
        // Chests: closed, then their opening animation
        for (std::size_t i = 0; i < m_chestActors.size() && i < m_game->chests().size(); ++i) {
            const hd::Chest& chest = m_game->chests()[i];
            hd::Actor& actor = m_chestActors[i];
            if (!actor.valid()) continue;
            if (chest.opened) m_chestOpenTime[i] += dt;
            actor.play(actor.clip(chest.opened ? "Chest_Open" : "Chest_Closed"), m_chestOpenTime[i], false,
                       0.0f);
            actor.update(m_registry, dt, chest.position, chest.yaw,
                         chest.kind == hd::ChestKind::Golden ? 1.45f : 1.25f);
        }
        // The Peddler waits with folded arms, turns to whoever comes near, talks while you shop, nods on
        // a sale
        if (m_merchant.valid()) {
            const glm::vec3 at = dungeon.merchant();
            const glm::vec3 to = m_game->player().position() - at;
            const bool near = glm::length(glm::vec2(to.x, to.z)) < 7.0f;
            const float want = near ? std::atan2(to.x, to.z) : 0.0f;
            float turn = std::remainder(want - m_merchantYaw, glm::two_pi<float>());
            m_merchantYaw += turn * std::min(1.0f, dt * 4.0f);
            m_merchantNod = std::max(0.0f, m_merchantNod - dt);
            const bool talking = m_screen == Screen::Shop && m_shop == hd::Shop::Merchant;
            if (m_merchantNod > 0.0f && m_merchant.clip("Yes") >= 0)
                m_merchant.play(m_merchant.clip("Yes"), 1.0f - m_merchantNod, false);
            else
                m_merchant.play(m_merchant.clip(talking ? "Idle_Talking_Loop" : "Idle_FoldArms_Loop"),
                                m_clock, true);
            m_merchant.update(m_registry, dt, at, m_merchantYaw);
        }
        // Spikes rise and sink, gates fall and lift, the trapdoor opens
        for (std::size_t i = 0; i < m_spikes.size(); ++i) {
            if (!m_registry.valid(m_spikes[i])) continue;
            static const float heights[] = {-2.05f, -1.55f, -0.85f};
            mge::Transform& s = m_registry.get<mge::Transform>(m_spikes[i]);
            const float target = heights[m_game->trapState(i)];
            s.position.y +=
                (target - s.position.y) * std::min(1.0f, dt * (target > s.position.y ? 30.0f : 6.0f));
        }
        for (std::size_t i = 0; i < m_gates.size(); ++i) {
            mge::Transform& gate = m_registry.get<mge::Transform>(m_gates[i]);
            const float target = dungeon.gatesClosed() ? 0.0f : -4.2f;
            gate.position.y += (target - gate.position.y) * std::min(1.0f, dt * 8.0f);
        }
        const bool open = !m_game->bossAlive();
        m_registry.get<mge::Transform>(m_grateClosed).position.y = open ? -6.0f : 0.01f;
        m_registry.get<mge::Transform>(m_grateOpen).position.y = open ? 0.01f : -6.0f;
        // Items float and turn until taken
        for (std::size_t i = 0; i < m_itemViews.size() && i < m_game->items().size(); ++i) {
            if (!m_registry.valid(m_itemViews[i])) continue;
            const hd::FloorItem& it = m_game->items()[i];
            mge::Transform& tf = m_registry.get<mge::Transform>(m_itemViews[i]);
            tf.position = it.position +
                          glm::vec3(0.0f, it.taken ? -10.0f : 0.7f + 0.12f * std::sin(m_clock * 2.5f), 0.0f);
            tf.rotation = glm::angleAxis(m_clock * 1.5f, glm::vec3(0, 1, 0));
        }
        // Weapons lying on the floor, turning slowly
        while (m_weaponViews.size() < m_game->weaponPickups().size()) m_weaponViews.push_back({});
        for (std::size_t i = 0; i < m_weaponViews.size(); ++i) {
            const hd::WeaponPickup& w = m_game->weaponPickups()[i];
            WeaponView& view = m_weaponViews[i];
            const hd::WeaponId shown = w.taken ? hd::WeaponId::Count : w.weapon;
            if (shown != view.shown) {
                for (const mge::Entity e : view.entities)
                    if (m_registry.valid(e)) m_registry.destroy(e);
                view.entities.clear();
                view.shown = shown;
                if (shown != hd::WeaponId::Count) {
                    view.entities = place(weaponModel(shown), w.position, 0.0f);
                    view.holder = view.entities[0];
                }
            }
            if (view.shown != hd::WeaponId::Count && m_registry.valid(view.holder)) {
                mge::Transform& tf = m_registry.get<mge::Transform>(view.holder);
                tf.position =
                    w.position + glm::vec3(0.0f, 0.5f + 0.1f * std::sin(m_clock * 2.0f + float(i)), 0.0f);
                tf.rotation = glm::angleAxis(m_clock * 1.2f, glm::vec3(0, 1, 0)) *
                              glm::angleAxis(0.4f, glm::vec3(0, 0, 1));
            }
        }
        mge::TransformSystem::update(m_registry);
    }

} // namespace hd::app
