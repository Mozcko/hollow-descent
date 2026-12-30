// The Carapace: a stone shell and a slab of an arm. Slow, heavy blows (its numbers are in Rules.h: poise,
// damage)
#include "game/enemies/Enemies.h"

// It turns on whoever circles behind it, and from floor 6 rushes in behind its shell
namespace hd::enemies {

    namespace {
        class Carapace final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.distance < context.stats.attackRange + 0.6f && context.behind > 1.4f &&
                    ready(4.0f))
                    return Ability::Spin;
                if (context.depth >= 6 && context.distance > 4.0f && context.distance < 8.0f && ready(6.0f))
                    return Ability::Dash;
                return Enemy::chooseAttack(context);
            }
        };
    } // namespace

    std::unique_ptr<Enemy> makeCarapace() {
        return std::make_unique<Carapace>();
    }

} // namespace hd::enemies
