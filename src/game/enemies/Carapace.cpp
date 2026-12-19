// The Carapace: a stone shell and a slab of an arm. Slow, heavy blows (its numbers are in Rules.h: poise,
// damage)
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Carapace final : public Enemy {};
    } // namespace

    std::unique_ptr<Enemy> makeCarapace() {
        return std::make_unique<Carapace>();
    }

} // namespace hd::enemies
