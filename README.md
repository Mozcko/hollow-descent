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
  treasure room (golden chest), sometimes a shrine (cursed relics and pacts), a challenge room, cursed chests, a 4×4 boss room with gates; spike traps,
  one or two **things to try** in ordinary rooms (a blood basin, a cracked anvil, a caged echo…), a **champion** a stratum
  before the golden chest, breakable barrels and crates, torches and banners. A collision mesh and a navmesh. Deterministic from the run seed.
- **Combat** (`src/game/run/Game*`, headless and deterministic at 60 Hz): three-hit light combos (buffered), heavies,
  hitstop and knockback, parries that open enemies to a riposte, backstabs, roll-cancels, guard breaks.
- **Classes** are where a run starts – attributes, weapon, armour and one lasting trait: Knight (sword and shield;
  cheaper blocks), Barbarian (greataxe; more poise), Rogue (daggers; harder backstabs, cheaper rolls), Mage (staff;
  cheaper spells). Gear and levels can take any class into any build; only the race is fixed for the run.
- **Attributes & modular gear** (raised/swapped at bonfires): Vigor, Endurance, Strength, Dexterity and Intelligence.
  **24 weapons in 16 families, each with its own blows** (two in hand, rest in the bag), **9 complete modular 4-piece armor & robe sets (36 pieces) + 6 shields**
  freely swappable across any class with a live rotating 3D hero preview in the inventory.
- **Enemies**: 10 ordinary native abyss creatures (Crawler, Skitterer, Carapace, Crystal Stalker, Bone Lancer, Echo,
  Acid Spitter, Rusted Husk, Forge Golem, Hollow Shade) across stratum-aware rosters; elites (burning, armored, swift,
  explosive); 6 bosses (Shellback, Echo Matron, Gilded Stalker, Abyssal Weaver, Forge Colossus, Hollow Warden).
- **Relics**: 105 (common, rare, cursed) and 24 fusions (two relics held together make a third). Each run offers only 38 of them, drawn from its seed; every chest, shrine and
  boss offers three to choose from. Numeric relics stack with diminishing returns, a few stack linearly, abilities and
  cursed pacts are once per run.
- **Statuses**: burning, poison, frost and open wounds, that react with each other and with heavy or critical blows.
- **Consumables** (11; C / D-pad down uses the one marked in the inventory; up to 9 of each): Ember Oil, Ash Ward,
  Soul Lure, Clear Draught, Firebomb, Throwing Knife, Frost Flask (slows), Iron Elixir, Arcane Tonic, Soul Shard,
  and Venom Dart (poisons).
- **Shops**: **soul altars** and the **Peddler** (consumables, a relic, modular armor/robe pieces, weapons, tempering,
  and lore dialogue).
- **Forge** (sometimes): an anvil where souls reinforce the weapon in hand up to +5 (+12 % damage each).
- **Items** (5 Isaac-style floor items): Map, Compass, Lantern, Wayfinder Bell (shrines, tablets, boss room), and
  Pact Signet (20 % shop discount).
- **Lore & Voices**: Prologue plays automatically on first launch (`Progress` v4); **3D NPCs** (Archivist Lyra,
  Forgemaster Krag, the Peddler) with race- and depth-reactive multi-page dialogue; carved **Lore Tablets** unlocking
  a persistent 10-entry **Codex**; Custodian boss-entry lines; Animal Crossing-style procedural voice blips (`Voice.*`).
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
| Weapon skill (costs stamina) | V | LT |
| Roll | Space | B / East |
| Drink a flask | R | X / West |
| Use the marked consumable (drink, or throw where you face / at the target) | C | D-pad down |
| Interact (bonfire, chest, weapon, trapdoor) | E | A / South |
| Swap weapon | F | Y / North |
| Inventory (change gear at a bonfire) | I | D-pad up |
| Lock-on (flick the mouse / right stick to switch target) | Q / MMB | R3 |
| Map | M / Tab | Back |
| Pause | Esc | Start |

Every key and button can be changed in Settings → Controls (kept in `controls.cfg`, beside `settings.cfg`).

**If something goes wrong**, the game's folder (`~/.local/share/hollow-descent/hollow-descent` on Linux,
`%APPDATA%\hollow-descent\hollow-descent` on Windows) holds `log.txt`, `log_previous.txt` and a report per crash in
`crashes/`. They stay on your computer: attach them to an issue if you want to.

## Build and run

Needs CMake ≥ 3.25, a C++17 compiler, Ninja, `glslang`, GLM and stb (`libglm-dev libstb-dev glslang-tools` on
Ubuntu; SDL3 is used from the system or built from source by the engine).

To play, build the release version (fetches miniGameEngine v2.1.1):

```bash
cmake --preset release && cmake --build --preset release
./build-release/hollow_descent
```

To develop, the `dev` preset is a Debug build with asserts, compiled with `-O2` so it plays about as fast as release (its
window title says "debug build"; for stepping through code, configure with `-DCMAKE_CXX_FLAGS_DEBUG=-g`):

```bash
cmake --preset dev && cmake --build --preset dev
./build/hollow_descent
ctest --preset dev            # rules tests (headless) + a 120-frame smoke test
```

Settings > General > Max FPS caps the frame rate (30 to 240, or unlimited), with or without VSync.
Settings > Graphics > Performance shows the frame rate, or where the frame time goes ("Detailed"), and
`HD_BENCH=1` plays a demo run without vsync, logging the same numbers every two seconds.

To build against a local engine checkout: `cmake --preset dev -DFETCHCONTENT_SOURCE_DIR_MGE=/path/to/miniGameEngine`.

`./build-release/hd_bot 200` plays 200 runs without a window and tells where and how they end (`hd_bot runs descent skill act`).

Debug variables: `HD_DEMO=1` (plays by itself), `HD_DEPTH=n` (start on floor n), `HD_CLASS=0..3`, `HD_RACE=0..2`, `HD_FEMALE=1`, `HD_SEED=n`, `HD_WEAPON=0..10`, `HD_SHOWCASE=1`, `HD_CAPTURE=shot.png`
with `HD_CAPTURE_FRAME=n` (save a frame and quit). Headless: `SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy`.

**Packages to download.** `.github/workflows/package.yml` builds one for Windows and one for Linux (Actions → Package → Run
workflow, or a tag `v*`), tests the rules in both, and starts each package before keeping it as an artifact. By hand:
`cmake --preset package && cmake --build --preset package && cmake --install build-package --component game --prefix <folder>`.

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

All 323 3D models are generated from scratch in code (`assets-src/custom/`, audited via `tools/audit_models.py`);
character skeletons use the standalone 65-bone `tools/blender/universal_rig.glb` with the Universal Animation Library
(`assets/anim/`). Obsolete KayKit, Quaternius placeholders, and `qwen-art/` assets have been removed.
