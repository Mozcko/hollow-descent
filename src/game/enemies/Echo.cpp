// The Echo: a shape of memory that keeps its distance (it backs off when the player comes close) and casts
// bolts
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Echo final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                // In range and after a short pause in the current state: a bolt. Out of range it keeps
                // closing in
                if (context.distance <= context.stats.attackRange && timer > 0.4f) return Ability::Bolt;
                return std::nullopt;
            }
        };
    } // namespace

    std::unique_ptr<Enemy> makeEcho() {
        return std::make_unique<Echo>();
    }

} // namespace hd::enemies
