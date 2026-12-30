// The Echo: a shape of memory that keeps its distance (it backs off when the player comes close) and casts
// bolts
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Echo final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                // From floor 4 a fan of bolts now and then; from floor 5 a ring of them for whoever comes
                // close, or it steps out behind the hero
                if (context.depth >= 5 && context.distance < 3.5f && ready(6.0f))
                    return attacks % 2 == 0 ? Ability::Burst : Ability::Blink;
                if (context.depth >= 4 && context.distance <= context.stats.attackRange && timer > 0.4f &&
                    attacks % 3 == 2)
                    return Ability::Volley;
                // In range and after a short pause in the current state: a bolt. Out of range it keeps
                // closing in
                if (context.distance <= context.stats.attackRange && timer > 0.4f) return Ability::Bolt;
                return std::nullopt;
            }
            bool standsGround(int depth) const override { return depth >= 5 && abilityCooldown <= 0.0f; }
        };
    } // namespace

    std::unique_ptr<Enemy> makeEcho() {
        return std::make_unique<Echo>();
    }

} // namespace hd::enemies
