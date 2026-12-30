// Hollow Shade: fast shadow assassin that dashes from mid-range and chains strikes
#include "game/enemies/Enemies.h"

// Hurt, it stops dashing and comes out behind the hero instead
namespace hd::enemies {

    namespace {
        class Shade final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.distance > 2.8f && context.distance < 8.0f && ready(3.5f))
                    return health < maxHealth * 0.6f ? Ability::Blink : Ability::Dash;
                return Enemy::chooseAttack(context);
            }
            unsigned followUpChance() const override { return 50; }
        };
    } // namespace

    std::unique_ptr<Enemy> makeShade() {
        return std::make_unique<Shade>();
    }

} // namespace hd::enemies
