// The Forge Colossus: towering Aurelia forge guardian alternating slams and heavy combos
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class ForgeColossus final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (context.distance <= context.stats.attackRange + 1.0f && abilityCooldown <= 0.0f &&
                    attacks % 2 == 1) {
                    abilityCooldown = phase2 ? 3.5f : 5.0f;
                    return Ability::Slam;
                }
                return Enemy::chooseAttack(context);
            }
            unsigned followUpChance() const override { return phase2 ? 65 : 55; }
            bool summonsOnPhaseTwo() const override { return false; }
        };
    } // namespace

    std::unique_ptr<Enemy> makeForgeColossus() {
        return std::make_unique<ForgeColossus>();
    }

} // namespace hd::enemies
