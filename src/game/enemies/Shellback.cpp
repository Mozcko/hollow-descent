// The Shellback, an old Carapace (Warden of the first stratum): heavy swings, often two in a row, and every
// third attack a ground slam when the player is close
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Shellback final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                // Every third attack is a slam if the hero is within 4.5 m
                if (context.distance < 4.5f && attacks % 3 == 2) return Ability::Slam;
                return Enemy::chooseAttack(context);
            }
            // 40% (65% in the second phase) chance to chain a second swing
            unsigned followUpChance() const override { return phase2 ? 65u : 40u; }
        };
    } // namespace

    std::unique_ptr<Enemy> makeShellback() {
        return std::make_unique<Shellback>();
    }

} // namespace hd::enemies
