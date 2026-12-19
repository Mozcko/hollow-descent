// Hollow Descent: the playable view. The rules live in hd::Game (headless, tested); this file draws them with
// our own models – the dungeon of four strata, the heroes, the abyss's creatures, props and weapons – a
// third-person camera with lock-on, torches, a bonfire and the trapdoor's beacon, post-processing,
// synthesized sounds, the HUD with an Isaac-style minimap, and the menus (class select, relic choice,
// bonfire).
//
// Keyboard + mouse: WASD move, mouse look, LMB light (combo), RMB heavy, Shift block, Shift + LMB parry,
// Space roll, R flask, E interact, F swap weapon, I inventory, Q / MMB lock-on (flick to switch), M map,
// Esc pause.
// Gamepad: left stick move, right stick look, RB light, RT heavy, LB block, LB + RB parry, B roll, X flask, A
// interact, Y swap, R3 lock-on, D-pad up inventory, Back map, Start pause. Debug: HD_DEMO=1 plays by itself;
// HD_CAPTURE=file.png saves frame HD_CAPTURE_FRAME (default 90) and quits; HD_DEPTH=n starts on floor n;
// HD_CLASS=0..3 picks the class; HD_SEED=n the run; HD_WEAPON=0..10 the weapon; HD_ARMOR=0..2 a full set
// (leather, chain, plate; -1 none); HD_RACE=0..2 (human, elf, orc) and HD_FEMALE=1 the look; HD_SHOWCASE=1
// lines up every enemy in the boss room; HD_SCREEN=n opens a menu (Screen order); HD_UNLOCK=1 unlocks every
// class and act (not saved); HD_WINDOW=WxH sets the window size; HD_SOULS=n starts with n souls; HD_RELICS=n
// with n copies of every non-cursed relic.
#include "app/core/App.h"

mge::Application* mge::createApplication() {
    return new hd::app::HollowDescentApp();
}
