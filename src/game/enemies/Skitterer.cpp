// Skitterer: frail, frantic claw creature that chains rapid follow-up attacks
#include "game/enemies/Enemies.h"

// From floor 3 it opens by leaping on the hero
namespace hd::enemies {

    namespace {
        class Skitterer final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.depth >= 3 && context.distance > 2.5f && context.distance < 6.5f && ready(5.0f))
                    return Ability::Leap;
                return Enemy::chooseAttack(context);
            }
            unsigned followUpChance() const override { return 45; }
        };
    } // namespace

    std::unique_ptr<Enemy> makeSkitterer() {
        return std::make_unique<Skitterer>();
    }

} // namespace hd::enemies
