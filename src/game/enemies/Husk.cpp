// Rusted Husk: armored relic hulk swinging heavy cleaves with occasional follow-ups
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Husk final : public Enemy {
        protected:
            unsigned followUpChance() const override { return 35; }
        };
    } // namespace

    std::unique_ptr<Enemy> makeHusk() {
        return std::make_unique<Husk>();
    }

} // namespace hd::enemies
