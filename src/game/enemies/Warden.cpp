// The Hollow Warden, the act's last boss: combos; in its second phase slams every third attack, chains swings
// more often, and raises creatures as the phase begins
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Warden final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                // Each stratum's Warden knows more: from the second it leaps, from the third it holds blows
                // back and from the last it whirls
                if (context.depth >= 4 && context.distance > 5.0f && context.distance < 11.0f && ready(6.0f))
                    return Ability::Leap;
                if (context.distance < context.stats.attackRange) {
                    if (context.depth >= 7 && attacks % 4 == 3) return Ability::Spin;
                    if (context.depth >= 6 && attacks % 4 == 1) return Ability::Held;
                }
                // Second phase only: every third attack is a slam within 4.5 m
                if (context.distance < 4.5f && attacks % 3 == 2 && phase2) return Ability::Slam;
                return Enemy::chooseAttack(context);
            }
            // 40% (65% in the second phase) chance to chain a second swing
            unsigned followUpChance() const override { return phase2 ? 65u : 40u; }
            bool summonsOnPhaseTwo() const override { return true; }
        };
    } // namespace

    std::unique_ptr<Enemy> makeWarden() {
        return std::make_unique<Warden>();
    }

} // namespace hd::enemies
