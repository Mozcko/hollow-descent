# Hollow Descent

A third-person **soulslike roguelike** dungeon crawler built on [miniGameEngine](https://github.com/Mozcko/miniGameEngine)
(C++17, SDL3 GPU), with our own low-poly models (Blender scripts in `assets-src/custom/`).

Descend seven procedurally generated floors in four strata, from the Barracks of the Pact down to the Hollow Heart. Like The Binding of Isaac, every floor ends in a boss
room: its gates close behind you, and when the boss falls a trapdoor opens in the middle of the room (marked on the
minimap and by a column of blue light). Combat is stamina-driven: light combos, heavies, shield blocks and parries
with ripostes, backstabs, a dodge roll with invulnerability frames, a few healing flasks. Death is permanent.
Nothing carries over between runs except *options*: new classes and later starting acts.

## Features

- **Floors** (`src/game/world/Dungeon.*`): rooms and corridors on a 4 m grid; a bonfire room, a
  treasure room (golden chest), sometimes a shrine (cursed relics), a 4×4 boss room with gates; spike traps,
  breakable barrels and crates, torches and banners. A collision mesh and a navmesh. Deterministic from the run seed.
- **Combat** (`src/game/run/Game*`, headless and deterministic at 60 Hz): three-hit light combos (buffered), heavies,
  hitstop and knockback, parries that open enemies to a riposte, backstabs, roll-cancels, guard breaks.
- **Classes** are where a run starts – attributes, weapon, armour and one lasting trait: Knight (sword and shield;
  cheaper blocks), Barbarian (greataxe; more poise), Rogue (daggers; harder backstabs, cheaper rolls), Mage (staff;
  cheaper spells). Gear and levels can take any class into any build; only the race is fixed for the run.
- **Attributes** (raised at bonfires): Vigor (health), Endurance (stamina), Strength, Dexterity and Intelligence.
  Each weapon asks for some and scales with its own mix: below a requirement it hits weaker. Eleven weapons (sword,
  axe, mace, greataxe, greatsword, warhammer, halberd, spear, daggers, staff, wand), two in hand, more in the bag.
- **Enemies**: skeleton minions, warriors, rogues and mages; elites (burning, armored, swift, explosive); four
  bosses (Bone Brute, Grave Hexer, Shade Stalker, the Hollow Warden with a second phase).
- **Relics**: 19 (common, rare, cursed); every chest, shrine and boss offers three to choose from. Numeric
  relics stack with diminishing returns (each copy closes a share of the gap to a cap), a few stack
  linearly (+30 health, +1 flask, one more Second Wind), abilities and cursed pacts are once per run.
- **Consumables** (C / D-pad down uses the one marked in the inventory; up to 9 of each): Ember Oil, Ash Ward,
  Soul Lure and Clear Draught (timed buffs), firebombs (thrown in an arc, burst and burn) and throwing knives.
  Chests sometimes offer a few of them, or a free +1 on the weapon in hand.
- **Shops**: some floors have a **soul altar** (two relics and a few consumables, each sold once) and some the
  **Peddler**, a Pact quartermaster who lost his name but not his trade (consumables, a relic, and tempering for a
  quarter more than the forge). Stock changes every floor; prices grow with the depth.
- **Forge** (sometimes): an anvil where souls reinforce the weapon in hand up to +5 (+12 % damage each).
- **Items** (Isaac-style, sometimes): the Map (reveals the floor), the Compass (special rooms and chests), the
  Lantern (for the run: a brighter light and the traps on the map).
- **Unlocks** (`src/game/meta/Progress.*`): Barbarian (Act I's Warden), Rogue (depth 5), Mage (Act II's Warden), and
  starting in an act you have cleared.
- **View** (`src/app/`): heroes, the abyss's creatures and their weapons on one shared rig and animation library,
  third-person camera with lock-on,
  attack tells, sun shadows, torch lights, particles, post-processing, synthesized sounds, HUD, minimap, menus.

## Characters

Heroes and creatures share the universal humanoid rig (from Quaternius, CC0) and the Universal Animation Library.
Pick a race (human, elf, orc) and a body on the class screen; the class sets the clothes and the weapon, and every
armour piece you equip is worn over them. Enemies are the abyss's creatures. `HD_SHOWCASE=1` lines up every enemy
in the boss room.

## Controls

| Action | Keyboard / mouse | Gamepad |
|---|---|---|
| Move / look | WASD / mouse | Left / right stick |
| Light attack (combo) / heavy | LMB / RMB (J / K) | RB / RT |
| Block (hold) | Left Shift (L) | LB |
| Parry (just before a hit; a miss leaves you open) | Left Shift + LMB | LB + RB |
| Roll | Space | B / East |
| Drink a flask | R | X / West |
| Use the marked consumable (drink, or throw where you face / at the target) | C | D-pad down |
| Interact (bonfire, chest, weapon, trapdoor) | E | A / South |
| Swap weapon | F | Y / North |
| Inventory (change gear at a bonfire) | I | D-pad up |
| Lock-on (flick the mouse / right stick to switch target) | Q / MMB | R3 |
| Map | M / Tab | Back |
| Pause | Esc | Start |

## Build and run

Needs CMake ≥ 3.25, a C++17 compiler, Ninja, `glslang`, GLM and stb (`libglm-dev libstb-dev glslang-tools` on
Ubuntu; SDL3 is used from the system or built from source by the engine).

```bash
cmake --preset dev            # fetches miniGameEngine v1.3.1
cmake --build --preset dev
./build/hollow_descent
ctest --preset dev            # rules tests (headless) + a 120-frame smoke test
```

`dev` is a Debug build (asserts on, several times slower). To play, use the release build:
`cmake --preset release && cmake --build --preset release && ./build-release/hollow_descent`.
Settings > Graphics > Performance shows the frame rate, or where the frame time goes ("Detailed"), and
`HD_BENCH=1` plays a demo run without vsync, logging the same numbers every two seconds.

To build against a local engine checkout: `cmake --preset dev -DFETCHCONTENT_SOURCE_DIR_MGE=/path/to/miniGameEngine`.

Debug variables: `HD_DEMO=1` (plays by itself), `HD_DEPTH=n` (start on floor n), `HD_CLASS=0..3`, `HD_RACE=0..2`, `HD_FEMALE=1`, `HD_SEED=n`, `HD_WEAPON=0..10`, `HD_SHOWCASE=1`, `HD_CAPTURE=shot.png`
with `HD_CAPTURE_FRAME=n` (save a frame and quit). Headless: `SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy`.

## Layout

The code is organised by system, and every folder under `src/` has a README with diagrams: start at
[`src/README.md`](src/README.md).

| Path | What |
|---|---|
| `src/game/` | The rules (`hd_logic`, no window or GPU): `core` (types, numbers, lore), `run`, `player`, `enemies`, `world` (dungeon), `meta` (progress) |
| `src/app/` | The view: `core` (app, loop, input, events, settings), `world` (models), `animation`, `render`, `ui` (HUD, menus), `audio` |
| `tests/` | doctest unit tests for the rules |
| `assets/game/` | Our own models (characters, creatures, weapons, props, dungeon pieces), built by `assets-src/custom/` |

## Credits

3D models: our own; the rig and animations come from Quaternius (CC0, `assets/placeholder/`, `assets/anim/`). Earlier versions used
KayKit packs by [Kay Lousberg](https://kaylousberg.com) (CC0); their zips stay in `kaykit-src/` as reference.
