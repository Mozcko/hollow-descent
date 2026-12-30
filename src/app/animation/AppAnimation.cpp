// Animation: the hero's, the creatures' and the props' clips each frame
#include "app/core/App.h"

namespace hd::app {

    namespace {
        // Each locomotion clip's ground speed at scale 1 (m/s): how fast its planted foot slides back,
        // measured on the Universal Animation Library clips. Played at speed / this, the feet keep to the
        // ground
        constexpr float kWalkClipSpeed = 1.0f, kJogClipSpeed = 5.8f, kSprintClipSpeed = 9.0f;
        struct Gait {
            const char* clip;
            float rate; // Playback speed
        };
        // The clip for moving at `speed` m/s with a body `scale` times the rig's size
        Gait gaitFor(float speed, float scale, bool zombie = false) {
            if (zombie)
                return {"Zombie_Walk_Fwd_Loop", std::clamp(speed / (kWalkClipSpeed * scale), 0.5f, 2.4f)};
            if (speed < 2.8f * scale)
                return {"Walk_Loop", std::clamp(speed / (kWalkClipSpeed * scale), 0.5f, 2.4f)};
            if (speed < 6.6f * scale)
                return {"Jog_Fwd_Loop", std::clamp(speed / (kJogClipSpeed * scale), 0.55f, 1.3f)};
            return {"Sprint_Loop", std::clamp(speed / (kSprintClipSpeed * scale), 0.7f, 1.25f)};
        }
        // A looping clip at `phase` cycles (negative plays it backwards)
        void playGait(hd::Actor& actor, int clip, float phase, float fade) {
            const float cycle = phase - std::floor(phase);
            actor.play(clip, cycle * actor.duration(clip), true, fade);
        }
        float lerpAngle(float a, float b, float t) {
            return a + std::remainder(b - a, 2.0f * kPi) * t;
        }
        constexpr float kSnapDistance = 3.0f; // Farther in one step is a teleport: no interpolation
    } // namespace

    void HollowDescentApp::snapshotPoses() {
        m_heroPrev = {m_game->player().position(), m_game->player().yaw()};
        m_enemyPrev.resize(m_game->enemies().size());
        for (std::size_t i = 0; i < m_enemyPrev.size(); ++i)
            m_enemyPrev[i] = {m_game->enemies()[i].position, m_game->enemies()[i].yaw};
    }

    void HollowDescentApp::measureSteps() {
        const float step = hd::Game::kStep;
        const glm::vec3 d = m_game->player().position() - m_heroPrev.position;
        m_heroVelocity = glm::length(d) < kSnapDistance ? glm::vec2(d.x, d.z) / step : glm::vec2(0.0f);
        for (std::size_t i = 0; i < m_enemyViews.size() && i < m_enemyPrev.size(); ++i) {
            const glm::vec3 e = m_game->enemies()[i].position - m_enemyPrev[i].position;
            const float speed = glm::length(glm::vec2(e.x, e.z)) / step;
            EnemyView& v = m_enemyViews[i];
            v.speed +=
                ((speed < 20.0f ? speed : 0.0f) - v.speed) * 0.25f; // Pushes and corners don't flicker it
        }
    }

    auto HollowDescentApp::heroPose() const -> Pose {
        const Pose now{m_game->player().position(), m_game->player().yaw()};
        if (glm::length(now.position - m_heroPrev.position) > kSnapDistance) return now;
        const float t = time().alpha();
        return {glm::mix(m_heroPrev.position, now.position, t), lerpAngle(m_heroPrev.yaw, now.yaw, t)};
    }

    auto HollowDescentApp::enemyPose(std::size_t i) const -> Pose {
        const hd::Enemy& e = m_game->enemies()[i];
        const Pose now{e.position, e.yaw};
        if (i >= m_enemyPrev.size() || glm::length(now.position - m_enemyPrev[i].position) > kSnapDistance)
            return now;
        const float t = time().alpha();
        return {glm::mix(m_enemyPrev[i].position, now.position, t),
                lerpAngle(m_enemyPrev[i].yaw, now.yaw, t)};
    }

    // The clip a creature attacks with, by its kind and ability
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
        case Ability::Leap: return clipOr("HD_2H_Over");
        case Ability::Spin: return clipOr("HD_2H_Spin");
        case Ability::Blink:
        case Ability::Burst: return clipOr("Spell_Simple_Enter");
        case Ability::Held:
        case Ability::Melee: break;
        }
        if (zombie) return clipOr("Zombie_Scratch");
        switch (e.kind) {
        case EnemyKind::Rogue:
        case EnemyKind::Stalker:
        case EnemyKind::Skitterer:
        case EnemyKind::Shade: return clipOr("Melee_Hook");
        case EnemyKind::Warrior:
        case EnemyKind::Lancer:
        case EnemyKind::Husk:
        case EnemyKind::Warden: return clipOr("Sword_Regular_B");
        case EnemyKind::Golem:
        case EnemyKind::ForgeColossus: return clipOr("Sword_Heavy_Combo");
        default: return clipOr("Sword_Regular_A");
        }
    }

    // A ring of embers on the ground shows how far a blow about to land will reach: around the creature, or
    // where its leap comes down
    void HollowDescentApp::warnArea(EnemyView& v, const hd::Enemy& e, float dt) {
        const bool leaping = e.ability == Ability::Leap && e.state == EnemyState::Strike;
        const float radius = hd::areaOf(e.ability, m_game->rules.stats(e.kind));
        if (radius <= 0.0f || !(leaping || (e.state == EnemyState::Windup && e.ability != Ability::Leap))) {
            v.warning = 0.0f;
            return;
        }
        glm::vec3 centre = leaping ? e.leapTo : e.position;
        if (e.ability == Ability::Slam) centre += e.forward() * 1.2f;
        for (v.warning += dt * 40.0f * radius; v.warning >= 1.0f; v.warning -= 1.0f) {
            const float angle = float(m_warnStep++) * 2.39996f; // The golden angle: evenly spread
            m_warn.burst(1, centre + glm::vec3(std::sin(angle), 0.03f, std::cos(angle)) * radius);
        }
    }

    // Every frame: chooses each character's clip from the rules' state (action and time into it) and poses
    // it. Attacks are played by time into the action, so the swing on screen matches the rules' hit window
    void HollowDescentApp::animate(float dt) {
        const Timed timed(m_perf.animateAcc);
        refreshPlayerGear();
        const hd::Rules& rules = m_game->rules;
        const hd::PlayerRules& pr = rules.player;
        const Pose pose = heroPose();
        const glm::vec2 velocity = m_heroVelocity;
        m_heroSpeed += (glm::length(velocity) - m_heroSpeed) * std::min(1.0f, dt * 12.0f);
        const float speed = m_heroSpeed;
        const HeroClips& c = m_heroClips;
        const GripClips& g = m_gripClips;
        hd::Actor& p = m_player;
        auto normalized = [&](int clip, float t, float duration) {
            p.play(clip, std::clamp(t / duration, 0.0f, 1.0f) * p.duration(clip), false, 0.08f);
        };
        // The legs: walk, jog, sprint, strafe or backpedal by the hero's ground velocity (false when
        // standing)
        auto locomote = [&]() -> bool {
            if (!(speed > 0.6f && glm::length(velocity) > 0.1f)) return false;
            // Forward: walk, jog or sprint by speed, at the rate that keeps the feet on the ground.
            // Facing a target (lock-on, shield up) the hero also moves sideways and backwards: the strafe
            // and backpedal clips (jog-paced: HD_ clips built from the jog), slow backing off plays the
            // walk in reverse
            const float yaw = pose.yaw;
            const glm::vec2 fwd(std::sin(yaw), std::cos(yaw)), right(-std::cos(yaw), std::sin(yaw));
            const glm::vec2 dir = glm::normalize(velocity);
            const float build = raceBuild(m_game->player().race()).y;
            Gait gait = gaitFor(speed, build);
            const bool backwards = glm::dot(dir, fwd) < -0.5f;
            const bool sideways = !backwards && std::abs(glm::dot(dir, right)) > 0.7f;
            int clip = p.clip(gait.clip);
            if (sideways && gait.clip == std::string_view("Sprint_Loop")) {
                gait = {"Jog_Fwd_Loop", std::clamp(speed / (kJogClipSpeed * build), 0.55f, 1.3f)};
                clip = p.clip(gait.clip);
            }
            const float jogRate = std::clamp(speed / (kJogClipSpeed * build), 0.45f, 1.3f);
            bool reverse = backwards;
            if (sideways) {
                clip = glm::dot(dir, right) > 0.0f ? c.strafeRight : c.strafeLeft;
                gait.rate = jogRate;
            } else if (backwards && speed >= 2.0f * build) {
                clip = c.backpedal;
                gait.rate = jogRate;
                reverse = false; // The clip already runs backwards
            }
            const float before = m_runTime;
            m_runTime += (reverse ? -dt : dt) * gait.rate / std::max(p.duration(clip), 0.1f);
            playGait(p, clip, m_runTime, 0.15f);
            // Footfalls: where each clip's feet touch down, in cycles (measured on the clips)
            const bool walking = clip == p.clip("Walk_Loop");
            const std::array<float, 2> feet = walking               ? std::array<float, 2>{0.47f, 0.97f}
                                              : clip == c.backpedal ? std::array<float, 2>{0.32f, 0.82f}
                                                                    : std::array<float, 2>{0.0f, 0.5f};
            const float lo = std::min(before, m_runTime), hi = std::max(before, m_runTime);
            for (const float f : feet)
                if (f + std::floor(hi - f) > lo) footstep(speed);
            return true;
        };
        // The upper body over the legs: a flinch when struck without being stunned (blocking, or armoured
        // through an attack), else whatever the action asks below (or nothing)
        const bool struck = m_game->player().health() < m_playerLastHealth;
        if (struck && m_game->player().action() != PlayerAction::Hit) m_heroFlinch = 0.35f;
        m_heroFlinch = std::max(0.0f, m_heroFlinch - dt);
        const int flinchClip = p.clip("Hit_Chest");
        bool upper = false;
        auto playUpper = [&](int clip, float time, bool loop) {
            p.playUpper(clip, time, loop, 1.0f, 0.12f);
            upper = true;
        };
        bool carrying = false; // On the move with the weapon at rest: held clear of the head
        const float t = m_game->player().actionTime();
        switch (m_game->player().action()) {
        case PlayerAction::Move:
            if (locomote()) {
                // Moving with the shield up: the guard on the arms, the legs keep walking
                if (m_game->player().blocking())
                    playUpper(g.block, m_clock, true);
                else
                    carrying = true;
            } else {
                p.play(m_game->player().blocking() ? g.block : g.idle, m_clock, true, 0.2f);
            }
            break;
        case PlayerAction::Roll: normalized(c.roll, t, pr.rollTime); break;
        // The backstab's thrust is timed to the rules: our clip lands at backstabHit by construction
        case PlayerAction::Backstab: normalized(c.backstab, t, pr.backstabTime); break;
        case PlayerAction::LightAttack:
            playSwing(m_game->player().move() == hd::Move::Roll ? g.roll
                      : m_game->player().move() == hd::Move::Run
                          ? g.run
                          : g.combo[std::size_t(std::clamp(m_game->player().comboStep(), 0, 3))],
                      t, m_game->player().currentAttack());
            break;
        case PlayerAction::HeavyAttack: playSwing(g.heavy, t, m_game->player().currentAttack()); break;
        case PlayerAction::Skill: playSkill(t); break;
        case PlayerAction::Parry: p.play(g.parry, std::min(t, pr.parryTime), false, 0.04f); break;
        case PlayerAction::ParrySuccess: p.play(g.parryHit, t, false, 0.03f); break;
        case PlayerAction::Riposte: normalized(g.riposte, t, pr.riposteTime); break;
        case PlayerAction::Hit: normalized(c.hit, t, pr.hitStunTime); break;
        case PlayerAction::GuardBreak: normalized(c.blockHit, t, pr.guardBreakTime * 0.6f); break;
        // Drinking walks slowly (the rules allow it): the legs walk, the arms drink
        case PlayerAction::Flask:
        case PlayerAction::UseItem: {
            const float length =
                m_game->player().action() == PlayerAction::Flask ? pr.flaskTime : m_game->rules.items.useTime;
            const float drinkTime = std::clamp(t / length, 0.0f, 1.0f) * p.duration(c.drink);
            if (locomote())
                playUpper(c.drink, drinkTime, false);
            else
                p.play(c.drink, drinkTime, false, 0.08f);
            break;
        }
        case PlayerAction::Throw: normalized(c.throwing, t, m_game->rules.items.throwTime); break;
        case PlayerAction::Dead: p.play(c.death, m_deathTimer, false, 0.1f); break;
        }
        if (!upper) {
            if (m_heroFlinch > 0.0f && flinchClip >= 0)
                p.playUpper(flinchClip, (0.35f - m_heroFlinch) * 1.4f, false, 0.6f, 0.06f);
            else
                p.playUpper(-1, 0.0f, false, 0.0f, 0.15f);
        }
        p.playArms(carrying ? g.carry : -1, m_runTime, g.carryBoth, carrying ? 0.18f : 0.08f);
        // The flask shows in the hand only while drinking it
        const bool drinking = m_game->player().action() == PlayerAction::Flask;
        if (drinking && m_heldFlask.empty())
            m_heldFlask = p.attach(m_registry, m_kit.model("prop_hand_flask"), "hand_l", flaskGrip());
        else if (!drinking && !m_heldFlask.empty())
            hd::Actor::detach(m_registry, m_heldFlask);
        if (m_game->player().health() < m_playerLastHealth) m_playerFlash = 1.0f;
        m_playerLastHealth = m_game->player().health();
        m_playerFlash = std::max(0.0f, m_playerFlash - dt * kFlashFade);
        p.setFlash(m_registry, glm::vec4(kPlayerFlash, kFlashStrength * m_settings.flashes * m_playerFlash));
        p.update(m_registry, dt, pose.position, pose.yaw, raceBuild(m_game->player().race()));

        while (m_enemyViews.size() < m_game->enemies().size()) addEnemyView(); // Summoned minions
        for (std::size_t i = 0; i < m_enemyViews.size(); ++i) {
            const hd::Enemy& e = m_game->enemies()[i];
            const hd::EnemyStats& stats = rules.stats(e.kind);
            EnemyView& v = m_enemyViews[i];
            hd::Actor& a = v.actor;
            if (e.health < v.lastHealth) {
                v.flash = 1.0f;
                if (e.state != EnemyState::Stagger && e.alive()) v.flinch = 0.35f; // Struck but not staggered
            }
            v.lastHealth = e.health;
            v.flinch = std::max(0.0f, v.flinch - dt);
            if (const int flinch = a.clip("Hit_Chest"); v.flinch > 0.0f && flinch >= 0)
                // Through its own attack only a little, so the tell stays readable
                a.playUpper(flinch, (0.35f - v.flinch) * 1.4f, false, e.attacking() ? 0.3f : 0.65f, 0.06f);
            else
                a.playUpper(-1, 0.0f, false, 0.0f, 0.15f);
            v.flash = std::max(0.0f, v.flash - dt * kFlashFade);
            a.setFlash(m_registry,
                       glm::vec4(1.0f, 1.0f, 1.0f, kFlashStrength * m_settings.flashes * v.flash));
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
                a.play(named(e.lurking  ? "Crouch_Idle_Loop"
                             : v.zombie ? "Zombie_Idle_Loop"
                                        : "Idle_Loop"),
                       m_clock + v.idleOffset, true, 0.3f);
                break;
            case EnemyState::Notice:
                a.play(named(v.zombie ? "Zombie_Idle_Loop" : "Sword_Idle"), m_clock, true, 0.15f);
                break;
            case EnemyState::Wander:
            case EnemyState::Return:
            case EnemyState::Chase:
            case EnemyState::Retreat: {
                // The gait for how fast it really moves (blocked by a wall or a crowd: it stands and waits)
                if (v.speed < 0.3f) {
                    a.play(named(v.zombie ? "Zombie_Idle_Loop" : "Sword_Idle"), m_clock, true, 0.25f);
                    break;
                }
                const Gait gait = gaitFor(v.speed, stats.scale * e.size, v.zombie);
                const int clip = named(gait.clip);
                const bool backwards = e.state == EnemyState::Retreat;
                const float before = v.runTime;
                v.runTime += (backwards ? -dt : dt) * gait.rate / std::max(a.duration(clip), 0.1f);
                playGait(a, clip, v.runTime, 0.2f);
                creatureFootfall(e, before, v.runTime,
                                 gait.clip != std::string_view("Jog_Fwd_Loop") &&
                                     gait.clip != std::string_view("Sprint_Loop"));
                break;
            }
            case EnemyState::Windup: {
                const float windup = m_game->windupTime(e);
                segment(windup, e.combo > 0 ? 0.2f : 0.0f, h);
                // The tell: a glint just before the blow
                if (windup - e.timer < 0.3f && v.glintedAttack != e.attacks) {
                    v.glintedAttack = e.attacks;
                    m_glint.burst(14, e.position + glm::vec3(0.0f, 1.9f * stats.scale * e.size, 0.0f) +
                                          e.forward() * 0.3f);
                    play(m_sndTell, 0.35f, e.position);
                }
                break;
            }
            case EnemyState::Strike:
                segment(dash                         ? 0.45f
                        : e.ability == Ability::Leap ? rules.leapTime
                                                     : stats.active,
                        h, h + (dash ? 0.3f : 0.15f));
                break;
            case EnemyState::Recover: segment(stats.recover, h + 0.15f, 1.0f); break;
            case EnemyState::Stagger:
                a.play(named("Hit_Knockback"),
                       std::clamp(e.timer / stats.stagger, 0.0f, 1.0f) * a.duration(named("Hit_Knockback")),
                       false, 0.08f);
                break;
            // Held through the hero's backstab: arched by the blow, down on one knee, up again
            case EnemyState::Backstabbed: {
                const int clip = named("HD_Backstabbed");
                if (clip >= 0)
                    a.play(clip, std::min(e.timer, a.duration(clip)), false, 0.08f);
                else
                    a.play(named("Hit_Knockback"), std::min(e.timer, a.duration(named("Hit_Knockback"))),
                           false, 0.08f);
                break;
            }
            case EnemyState::Parried:
                if (const int reel = named("HD_Parried"); reel >= 0)
                    a.play(reel, std::min(e.timer, a.duration(reel)), false, 0.04f);
                else
                    a.play(named("Hit_Knockback"), std::min(e.timer, a.duration(named("Hit_Knockback"))),
                           false, 0.08f);
                break;
            case EnemyState::Dead: a.play(named("Death01"), e.timer, false, 0.1f); break;
            }
            creatureSounds(v, e, dt);
            Pose drawn = enemyPose(i);
            if (e.ability == Ability::Leap && e.state == EnemyState::Strike) // The arc of the jump
                drawn.position.y +=
                    1.7f * std::sin(std::clamp(e.timer / rules.leapTime, 0.0f, 1.0f) * glm::pi<float>());
            warnArea(v, e, dt);
            // Out of view its pose is never seen: only its place, crossfades, sounds and timers go on
            if (nearView(boundsOf(drawn.position, stats.scale * e.size)))
                a.update(m_registry, dt, drawn.position, drawn.yaw, stats.scale * e.size);
            else
                a.advance(m_registry, dt, drawn.position, drawn.yaw, glm::vec3(stats.scale * e.size));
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
                         chest.kind == hd::ChestKind::Golden || chest.kind == hd::ChestKind::Challenge
                             ? 1.45f
                             : 1.25f);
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
        // Archivist Lyra & Forgemaster Krag: idle softly and turn toward the player when nearby
        auto updateNpc = [&](hd::Actor& npc, bool present, const glm::vec3& at, float& yaw, hd::Race race,
                             const char* idleClip) {
            if (!present || !npc.valid()) return;
            const glm::vec3 to = m_game->player().position() - at;
            const bool near = glm::length(glm::vec2(to.x, to.z)) < 7.0f;
            const float want = near ? std::atan2(to.x, to.z) : 0.0f;
            const float turn = std::remainder(want - yaw, glm::two_pi<float>());
            yaw += turn * std::min(1.0f, dt * 4.0f);
            const bool talking = m_screen == Screen::Dialogue;
            const int clip = npc.clip(talking && near ? "Idle_Talking_Loop" : idleClip);
            npc.play(clip >= 0 ? clip : npc.clip("Idle_Loop"), m_clock, true);
            npc.update(m_registry, dt, at, yaw, raceBuild(race));
        };
        updateNpc(m_lyra, dungeon.hasLyra(), dungeon.lyra(), m_lyraYaw, Race::Elf, "Idle_Loop");
        updateNpc(m_krag, dungeon.hasKrag(), dungeon.krag(), m_kragYaw, Race::Orc, "Idle_FoldArms_Loop");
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
            const float target = dungeon.gatesClosed(dungeon.gates()[i].room) ? 0.0f : -4.2f;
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
        updateTrails(dt);
    }

} // namespace hd::app
