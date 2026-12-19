// The Hollow Warden, the act's last boss: combos; in its second phase slams every third attack, chains swings
// more often, and raises creatures as the phase begins
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Warden final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.distance < 4.5f && attacks % 3 == 2 && phase2) return Ability::Slam;
                return Enemy::chooseAttack(context);
            }
            unsigned followUpChance() const override { return phase2 ? 65u : 40u; }
            bool summonsOnPhaseTwo() const override { return true; }
        };
    } // namespace

    std::unique_ptr<Enemy> makeWarden() {
        return std::make_unique<Warden>();
    }

} // namespace hd::enemies
