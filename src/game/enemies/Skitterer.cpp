// Skitterer: frail, frantic claw creature that chains rapid follow-up attacks
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Skitterer final : public Enemy {
        protected:
            unsigned followUpChance() const override { return 45; }
        };
    } // namespace

    std::unique_ptr<Enemy> makeSkitterer() {
        return std::make_unique<Skitterer>();
    }

} // namespace hd::enemies
