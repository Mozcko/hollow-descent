// Bone Lancer: long reach thrust creature that lunges across mid-range gaps
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Lancer final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.distance > 3.2f && context.distance < 7.0f && abilityCooldown <= 0.0f) {
                    abilityCooldown = 5.0f;
                    return Ability::Dash;
                }
                return Enemy::chooseAttack(context);
            }
        };
    } // namespace

    std::unique_ptr<Enemy> makeLancer() {
        return std::make_unique<Lancer>();
    }

} // namespace hd::enemies
