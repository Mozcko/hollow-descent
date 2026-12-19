// The Gilded Stalker: dashes across the room from 4 to 10 m away (more often in its second phase), claws up
// close
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class GildedStalker final : public Enemy {
        protected:
            std::optional<Ability> chooseAttack(const AttackContext& context) override {
                // Too far to claw, close enough to charge: dash (every 4.5 s, 3 s in the second phase)
                if (context.distance > 4.0f && context.distance < 10.0f && abilityCooldown <= 0.0f) {
                    abilityCooldown = phase2 ? 3.0f : 4.5f;
                    return Ability::Dash;
                }
                // Otherwise the shared melee
                return Enemy::chooseAttack(context);
            }
        };
    } // namespace

    std::unique_ptr<Enemy> makeGildedStalker() {
        return std::make_unique<GildedStalker>();
    }

} // namespace hd::enemies
