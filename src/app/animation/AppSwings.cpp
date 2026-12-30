// Which clip each family of weapons strikes with (assets-src/custom/anim_swings.py), and how a blow is timed
#include "app/core/App.h"

namespace hd::app {

    namespace {
        // Swing names without their prefix: "Over" is HD_Over in one hand and HD_2H_Over in two
        struct FamilyClips {
            std::array<const char*, 4> combo;
            const char *roll, *run, *heavy;
        };
        FamilyClips clipsOf(hd::MovesetId family) {
            using M = hd::MovesetId;
            switch (family) {
            case M::ShortSword: return {{"SlashL", "SlashR", "Thrust", "Rise"}, "SlashR", "Thrust", "Thrust"};
            case M::LongSword: return {{"SlashL", "SlashR", "Thrust"}, "Thrust", "Thrust", "Over"};
            case M::Greatsword: return {{"SlashL", "Over", "Spin"}, "Spin", "Rise", "Over"};
            case M::Paired: return {{"DualL", "DualR", "DualCross"}, "DualStab", "DualCross", "DualStab"};
            case M::Rapier: return {{"Thrust", "Thrust", "Thrust"}, "Thrust", "Thrust", "Thrust"};
            case M::Curved: return {{"SlashL", "SlashR", "Rise"}, "Spin", "SlashL", "Over"};
            case M::Axe: return {{"SlashL", "Rise", "Over"}, "Rise", "Over", "Over"};
            case M::GreatAxe: return {{"SlashL", "SlashR", "Spin"}, "Spin", "Over", "Spin"};
            case M::Blunt: return {{"Over", "SlashR", "Over"}, "Rise", "Over", "Over"};
            case M::GreatHammer: return {{"SlashL", "Over"}, "SlashR", "Over", "Over"};
            case M::Polearm: return {{"Over", "SlashR", "Thrust"}, "Spin", "Thrust", "Spin"};
            case M::Spear: return {{"Thrust", "Thrust", "Thrust"}, "Thrust", "Thrust", "Thrust"};
            case M::Scythe: return {{"SlashL", "SlashR", "Spin"}, "Spin", "SlashL", "Rise"};
            case M::Fists:
                return {{"FistL", "FistR", "FistHook", "FistUpper"}, "FistHook", "FistR", "FistUpper"};
            default: return {{"SlashL", "SlashR", "Over"}, "Thrust", "Over", "Over"};
            }
        }
        const char* skillClip(hd::WeaponId weapon, hd::MovesetId family) {
            using M = hd::MovesetId;
            if (weapon == hd::WeaponId::TwinClaws) return "DualCross";
            if (weapon == hd::WeaponId::Flail) return "Spin";
            if (weapon == hd::WeaponId::Glaive) return "SlashL";
            switch (family) {
            case M::StraightSword: return "SlashR";
            case M::ShortSword: return "SlashL";
            case M::LongSword:
            case M::Rapier:
            case M::Spear: return "Thrust";
            case M::Greatsword:
            case M::Axe:
            case M::Blunt:
            case M::GreatHammer: return "Over";
            case M::Paired: return "DualL";
            case M::Fists: return "FistR";
            default: return "Spin";
            }
        }
        // Where every one of our swings lands and has gone through, in seconds (IMPACT, FOLLOW in the script)
        constexpr float kImpact = 10.0f / 24.0f, kFollow = 13.0f / 24.0f;
    } // namespace

    void HollowDescentApp::pickSwings(GripClips& g, const hd::WeaponDef& weapon) const {
        const hd::Actor& p = m_player;
        if (weapon.grip == hd::Grip::Magic) {
            const Swing cast{p.clip("Spell_Simple_Shoot")};
            g.combo.fill(cast);
            g.roll = g.run = cast;
            g.skill = Swing{p.clip("Spell_Simple_Enter")};
            g.heavy = weapon.magicHeavy == hd::MagicHeavy::Nova ? Swing{p.clip("Spell_Simple_Enter")} : cast;
            return;
        }
        const FamilyClips names = clipsOf(weapon.family);
        auto swing = [&](const char* name) -> Swing {
            const bool two = weapon.grip == hd::Grip::TwoHanded;
            const int clip = name ? p.clip(std::string(two ? "HD_2H_" : "HD_") + name) : -1;
            if (clip < 0) return {p.clip("Sword_Regular_A")}; // Never without a clip: the library's cut
            return {clip, 0.0f, kImpact, kFollow, 1.0f};
        };
        for (std::size_t i = 0; i < g.combo.size(); ++i)
            g.combo[i] = swing(names.combo[i] ? names.combo[i] : names.combo[0]);
        g.roll = swing(names.roll);
        g.run = swing(names.run);
        g.heavy = swing(names.heavy);
        g.skill = swing(skillClip(m_gearWeapon, weapon.family));
    }

    // A skill of one blow is a swing like the others; one of several winds up once and then strikes again and
    // again, from one side and the other where the family has both
    void HollowDescentApp::playSkill(float t) {
        const hd::Player& hero = m_game->player();
        const hd::AttackDef& a = hero.weaponDef().skill;
        const int blows = hero.skill().blows;
        if (blows == 1 || m_gripClips.skill.impact < 0.0f || t < a.hitStart) {
            playSwing(m_gripClips.skill, t, a);
            return;
        }
        const float each = (a.hitEnd - a.hitStart) / float(blows);
        const int blow = std::min(blows - 1, int((t - a.hitStart) / each));
        const bool flurry = hero.skill().cone < 360.0f;
        const Swing& s = flurry && blow % 2 == 1 ? m_gripClips.combo[1] : m_gripClips.skill;
        const float into = t - a.hitStart - each * float(blow);
        // The whole turn of a spin, only the stroke of a cut
        const float from = flurry ? s.impact - 0.1f : s.impact - 0.12f, to = s.follow + 0.12f;
        if (t < a.hitEnd)
            m_player.play(s.clip, glm::mix(from, to, std::clamp(into / each, 0.0f, 1.0f)), false, 0.04f);
        else
            m_player.play(s.clip, glm::mix(to, s.end, std::min(1.0f, (t - a.hitEnd) / (a.time - a.hitEnd))),
                          false, 0.07f);
    }

    // Three stretches: the wind-up ends at the rules' hitStart, the blow goes through until hitEnd, and the
    // rest is recovery. A swing without an impact is played whole over the attack
    void HollowDescentApp::playSwing(const Swing& s, float t, const hd::AttackDef& a) {
        const float length = m_player.duration(s.clip);
        auto along = [](float from, float to, float now, float begin, float end) {
            return from + (to - from) * std::clamp((now - begin) / std::max(end - begin, 0.001f), 0.0f, 1.0f);
        };
        float clipTime;
        if (s.impact < 0.0f)
            clipTime = along(0.0f, length, t, 0.0f, a.time);
        else if (t < a.hitStart)
            clipTime = along(s.start, s.impact, t, 0.0f, a.hitStart);
        else if (t < a.hitEnd)
            clipTime = along(s.impact, s.follow, t, a.hitStart, a.hitEnd);
        else
            clipTime = along(s.follow, s.end, t, a.hitEnd, a.time);
        m_player.play(s.clip, clipTime, false, 0.07f);
    }

} // namespace hd::app
