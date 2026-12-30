// Acid Spitter: ranged brood creature that lobs arcing acid bombs
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Spitter final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                // From floor 5, every third time it covers the ground around the hero
                if (context.distance <= context.stats.attackRange && timer > 0.35f)
                    return context.depth >= 5 && attacks % 3 == 2 ? Ability::Volley : Ability::Bolt;
                return std::nullopt;
            }
        };
    } // namespace

    std::unique_ptr<Enemy> makeSpitter() {
        return std::make_unique<Spitter>();
    }

} // namespace hd::enemies
