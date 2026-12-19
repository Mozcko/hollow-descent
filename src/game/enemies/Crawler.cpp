// The Crawler: blind, clawed, comes in packs. It closes in and claws (the shared melee)
#include "game/enemies/Enemies.h"

namespace hd::enemies {

    namespace {
        class Crawler final : public Enemy {};
    } // namespace

    std::unique_ptr<Enemy> makeCrawler() {
        return std::make_unique<Crawler>();
    }

} // namespace hd::enemies
