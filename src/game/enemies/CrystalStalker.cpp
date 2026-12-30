// The Crystal Stalker: fast, Aurelia blades on its forearms; quick windups (Rules.h) and the shared melee
#include "game/enemies/Enemies.h"

// From floor 3 it darts in from afar; from floor 4 it learns to hold a blow back
namespace hd::enemies {

    namespace {
        class CrystalStalker final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.depth >= 3 && context.distance > 4.0f && context.distance < 8.0f && ready(5.0f))
                    return Ability::Dash;
                if (context.depth >= 4 && context.distance < context.stats.attackRange && attacks % 3 == 2)
                    return Ability::Held;
                return Enemy::chooseAttack(context);
            }
        };
    } // namespace

    std::unique_ptr<Enemy> makeCrystalStalker() {
        return std::make_unique<CrystalStalker>();
    }

} // namespace hd::enemies
