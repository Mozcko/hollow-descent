// The Crystal Stalker: fast, Aurelia blades on its forearms; quick windups (Rules.h) and the shared melee
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class CrystalStalker final : public Enemy {};
    } // namespace

    std::unique_ptr<Enemy> makeCrystalStalker() {
        return std::make_unique<CrystalStalker>();
    }

} // namespace hd::enemies
