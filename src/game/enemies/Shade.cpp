// Hollow Shade: fast shadow assassin that dashes from mid-range and chains strikes
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Shade final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.distance > 2.8f && context.distance < 8.0f && abilityCooldown <= 0.0f) {
                    abilityCooldown = 3.5f;
                    return Ability::Dash;
                }
                return Enemy::chooseAttack(context);
            }
            unsigned followUpChance() const override { return 50; }
        };
    } // namespace

    std::unique_ptr<Enemy> makeShade() {
        return std::make_unique<Shade>();
    }

} // namespace hd::enemies
