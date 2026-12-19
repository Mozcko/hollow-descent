// The Echo Matron: bolts, then volleys (always volleys in her second phase), and crawlers raised every 14 s
// (at most four alive), and two more when the second phase begins
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class EchoMatron final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                // Summon first whenever it is ready (every 14 s) and fewer than four summoned creatures live
                if (summonCooldown <= 0.0f && context.livingSummons < 4) {
                    summonCooldown = 14.0f;
                    return Ability::Summon;
                }
                // Then alternate bolt and volley (only volleys in the second phase)
                if (context.distance <= context.stats.attackRange && timer > 0.3f)
                    return attacks % 2 == 1 || phase2 ? Ability::Volley : Ability::Bolt;
                return std::nullopt;
            }
            bool summonsOnPhaseTwo() const override { return true; }
        };
    } // namespace

    std::unique_ptr<Enemy> makeEchoMatron() {
        return std::make_unique<EchoMatron>();
    }

} // namespace hd::enemies
