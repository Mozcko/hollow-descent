// Bone Lancer: long reach thrust creature that lunges across mid-range gaps
#include "game/enemies/Enemies.h"

// From floor 3 it sweeps around whoever gets inside its reach; from floor 4, thrusts held back
namespace hd::enemies {

    namespace {
        class Lancer final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.distance > 3.2f && context.distance < 7.0f && ready(5.0f)) return Ability::Dash;
                if (context.depth >= 3 && context.distance < 1.8f && ready(4.0f)) return Ability::Spin;
                if (context.depth >= 4 && context.distance < context.stats.attackRange && attacks % 3 == 2)
                    return Ability::Held;
                return Enemy::chooseAttack(context);
            }
        };
    } // namespace

    std::unique_ptr<Enemy> makeLancer() {
        return std::make_unique<Lancer>();
    }

} // namespace hd::enemies
