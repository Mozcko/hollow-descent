// Rusted Husk: armored relic hulk swinging heavy cleaves with occasional follow-ups
#include "game/enemies/Enemies.h"

// From floor 6 it holds every third cleave back, and on the last floor it whirls
namespace hd::enemies {

    namespace {
        class Husk final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.distance < context.stats.attackRange) {
                    if (context.depth >= 7 && ready(6.0f)) return Ability::Spin;
                    if (context.depth >= 6 && attacks % 3 == 2) return Ability::Held;
                }
                return Enemy::chooseAttack(context);
            }
            unsigned followUpChance() const override { return 35; }
        };
    } // namespace

    std::unique_ptr<Enemy> makeHusk() {
        return std::make_unique<Husk>();
    }

} // namespace hd::enemies
