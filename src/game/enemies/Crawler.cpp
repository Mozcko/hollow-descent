// The Crawler: blind, clawed, comes in packs. It closes in and claws (the shared melee)
#include "game/enemies/Enemies.h"

// From floor 2 it pounces across a few metres
namespace hd::enemies {

    namespace {
        class Crawler final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.depth >= 2 && context.distance > 3.0f && context.distance < 6.0f && ready(6.0f))
                    return Ability::Leap;
                return Enemy::chooseAttack(context);
            }
        };
    } // namespace

    std::unique_ptr<Enemy> makeCrawler() {
        return std::make_unique<Crawler>();
    }

} // namespace hd::enemies
