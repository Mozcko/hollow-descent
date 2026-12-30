// Forge Golem: heavy stone-and-Aurelia construct alternating boulder punches and ground slams
#include "game/enemies/Enemies.h"

// On the last floor it throws its whole weight across the room
namespace hd::enemies {

    namespace {
        class Golem final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.depth >= 7 && context.distance > 4.0f && context.distance < 8.0f && ready(6.0f))
                    return Ability::Leap;
                if (context.distance <= context.stats.attackRange + 0.8f && attacks % 2 == 1 && ready(5.5f))
                    return Ability::Slam;
                return Enemy::chooseAttack(context);
            }
        };
    } // namespace

    std::unique_ptr<Enemy> makeGolem() {
        return std::make_unique<Golem>();
    }

} // namespace hd::enemies
