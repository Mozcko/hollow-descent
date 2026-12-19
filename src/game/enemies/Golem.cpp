// Forge Golem: heavy stone-and-Aurelia construct alternating boulder punches and ground slams
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Golem final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.distance <= context.stats.attackRange + 0.8f && abilityCooldown <= 0.0f &&
                    attacks % 2 == 1) {
                    abilityCooldown = 5.5f;
                    return Ability::Slam;
                }
                return Enemy::chooseAttack(context);
            }
        };
    } // namespace

    std::unique_ptr<Enemy> makeGolem() {
        return std::make_unique<Golem>();
    }

} // namespace hd::enemies
