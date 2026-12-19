#pragma once

#include "game/enemies/Enemy.h"

#include <memory>

// One subclass of Enemy per creature (each in its own file here); Enemy::create picks them by kind
namespace hd::enemies {

    // The brood
    std::unique_ptr<Enemy> makeCrawler();
    std::unique_ptr<Enemy> makeSkitterer();
    std::unique_ptr<Enemy> makeCarapace();
    std::unique_ptr<Enemy> makeCrystalStalker();
    std::unique_ptr<Enemy> makeLancer();
    std::unique_ptr<Enemy> makeEcho();
    std::unique_ptr<Enemy> makeSpitter();
    std::unique_ptr<Enemy> makeHusk();
    std::unique_ptr<Enemy> makeGolem();
    std::unique_ptr<Enemy> makeShade();
    // The Wardens & elders of the strata
    std::unique_ptr<Enemy> makeShellback();
    std::unique_ptr<Enemy> makeEchoMatron();
    std::unique_ptr<Enemy> makeGildedStalker();
    std::unique_ptr<Enemy> makeAbyssalWeaver();
    std::unique_ptr<Enemy> makeForgeColossus();
    std::unique_ptr<Enemy> makeWarden();

} // namespace hd::enemies
