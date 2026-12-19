// Acid Spitter: ranged brood creature that lobs arcing acid bombs
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Spitter final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.distance <= context.stats.attackRange && timer > 0.35f) return Ability::Bolt;
                return std::nullopt;
            }
        };
    } // namespace

    std::unique_ptr<Enemy> makeSpitter() {
        return std::make_unique<Spitter>();
    }

} // namespace hd::enemies
