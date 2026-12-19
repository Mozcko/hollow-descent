// The Abyssal Weaver: broodmother boss of the Containment Galleries firing volleys and raising crawlers
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class AbyssalWeaver final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                if (summonCooldown <= 0.0f && context.livingSummons < 3) {
                    summonCooldown = phase2 ? 10.0f : 13.0f;
                    return Ability::Summon;
                }
                if (context.distance <= context.stats.attackRange && timer > 0.25f) return Ability::Volley;
                return std::nullopt;
            }
            bool summonsOnPhaseTwo() const override { return true; }
        };
    } // namespace

    std::unique_ptr<Enemy> makeAbyssalWeaver() {
        return std::make_unique<AbyssalWeaver>();
    }

} // namespace hd::enemies
