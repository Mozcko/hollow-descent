# CLAUDE.md – Hollow Descent

A third-person **soulslike roguelike** on [miniGameEngine](https://github.com/Mozcko/miniGameEngine) (C++17, SDL3 GPU),
by the same author. Read `README.md`, then `docs/ROADMAP.md` (state, decisions, known issues, next steps).

## Build, run, debug
- `cmake --preset dev && cmake --build --preset dev && ./build/hollow_descent`; tests: `ctest --preset dev`
  (doctest rules tests in `tests/` + a 120-frame offscreen smoke test). Must stay **warning-free**
  (`-Wall -Wextra -Wshadow`; `ci` preset adds `-Werror`). Format with `.clang-format`.
- `dev` is Debug (asserts, ~4x slower): measure performance on `release` (`./build-release/hollow_descent`) with
  `HD_BENCH=1` (demo run, no vsync, logs fps / frame / update / render / culling every 2 s).
- The engine comes from FetchContent `v1.3.1`, or a local checkout:
  `-DFETCHCONTENT_SOURCE_DIR_MGE=$HOME/Documents/GitHub/miniGameEngine` (keep it on the `v1.3.1` tag or newer).
  Engine changes belong in that repo (its own CLAUDE.md, PRs, CI), not here.
- Logs go to stdout (`[INFO ] [Kit] …`); filter the noise with `grep -v "Slow frame"`.
- Debug variables: `HD_DEMO=1` (plays by itself), `HD_CAPTURE=shot.png` + `HD_CAPTURE_FRAME=n` (save a frame and
  quit), `HD_SHOWCASE=1` (every enemy lined up in the boss room), `HD_SEED=n`, `HD_DEPTH=n`, `HD_CLASS=0..3`,
  `HD_RACE=0..2`, `HD_FEMALE=1`, `HD_WEAPON=0..10`, `HD_ARMOR=0..2` (a full leather, chain or plate set; `-1` none). `HD_WINDOW=WxH` (window size, to check the UI at other sizes); `HD_VISIBILITY=0..1` (the dungeon sight pass's strength); `HD_SCREEN=n` jumps to a menu. `HD_SOULS=n` starts the run with n souls, `HD_RELICS=n` with n copies of every relic but the cursed ones, `HD_ITEMS=n` with n of every consumable. Headless: `SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy`.
  Look at captures yourself before claiming a visual fix works.

## Layout
- Every folder under `src/` has a `README.md` (what it holds, how its parts talk, Mermaid diagrams): read the
  folder's README before changing it, and keep it true when the code changes.
- `src/game/` – the rules, headless and deterministic at 60 Hz (no GPU, fully tested), by system:
  `core/` (`Types.h` enums, `Rules.h` all the numbers, `Lore.h` in-game text, `GameMath.h`), `run/` (`Game`: the
  run, coordinates the hero and the world; split by area in `Game*.cpp`: floors, relics, items and shops,
  interaction, combat, enemies), `player/` (`Player`: stats, gear, inventory, its state machine), `enemies/`
  (`Enemy`, the shared AI, and one subclass per creature: its attack choice, follow-ups, summons), `world/`
  (`Dungeon`: Isaac-style floor generation, collision, navmesh), `meta/` (`Progress`: meta save, unlocks only).
  Keep files short: a new creature is a new file in `enemies/`, a new area of rules a new `run/Game*.cpp`.
- `src/app/` – the view, by system: `core/` (`App.h` the app class, `App.cpp` start-up and frame loop,
  `AppInput`, `AppEvents` messages / sounds / effects, `Settings` saved to `settings.cfg`, `Main.cpp`), `world/`
  (`AppWorld` building models, `Kit` model loading), `animation/` (`AppAnimation`, `Actor`: body + outfit layers +
  attachments, crossfades; `AnimLibrary`: shared clips retargeted by joint name), `render/` (`AppRender`), `ui/`
  (`AppHud`, `AppMenus`, `AppRunMenus` bonfire / inventory / forge / shops), `audio/` (`Music`).
- `assets/` – `game/` (our own models: all the game draws), `anim/` (Universal Animation Library clips, kept),
  `placeholder/` (Quaternius, not loaded any more: the rig's source for the Blender scripts).
- `assets-src/` – sources (Quaternius packs, our Blender work in `custom/`). `tools/` – Blender
  scripts (`blender/`), placeholder prep, `check_rig.py`.

## Rules of the project
- Roguelike, not roguelite: only options carry between runs (classes, starting acts), never power.
- Rules stay in `src/game/` and are tested; the view never decides gameplay. New rules → new tests.
- Code, comments, logs and docs in English. Conventional commits; commit only what the change touches.

## Art
- **Follow `docs/ART_DIRECTION.md`**: low poly, flat shading, the 64-colour palette (`tools/blender/palette.py`),
  realistic proportions, the 4 m grid, front = −Y in Blender, pivots on the ground.
- **Models are made from scratch** (packs are reference only) – Blender via MCP or scripts in `assets-src/custom/`.
- Humanoids are skinned to the Quaternius universal rig (import `assets/placeholder/body_elf_male.gltf` with
  "Bone Dir: Blender (best for re-importing)"; never edit, rename or re-orient bones). Check with
  `python3 tools/check_rig.py <file>`.
- The game picks our models by name: heroes are `body_<race>_<sex>` + clothes + armour (no per-class model),
  weapons `assets/game/weapons/wpn_<weapon>.glb` (`wpn_sword`, `wpn_greataxe`, … and `wpn_shield`).
- Dungeon pieces: `assets-src/custom/env_kit.py` builds `assets/game/env/env_<piece>_a<act>.glb` (floor, floor_alt,
  wall, wall_cracked, gate, pillar, column, grate, grate_open, spikes) on the 4 m grid; the game uses
  them per stratum (four, `_a1`..`_a4`, `Kit::actPiece`). Rebuild: `blender -b --python assets-src/custom/env_kit.py --
  assets/game/env`.
- Props: `assets-src/custom/props_kit.py` builds `assets/game/props/prop_*.glb` (candles, barrel, crate, coin pile,
  wall torch, banners a/b/c, bonfire, floor items, souls, consumables, chests skinned with the placeholder's clips, forge and store-room
  pieces, the soul altar and the Peddler's stall) at the sizes the game places them. `assets-src/custom/relics_kit.py` builds the 19 `prop_relic_*.glb` (they float
  over the hero during the relic choice). `assets-src/custom/strata_decor.py` builds each stratum's corner decoration
  (`prop_<logs|stone_chunks|textiles|parts>_a2..a4`; `Kit::decor` falls back to the common prop). `assets-src/custom/weapons_kit.py` builds every `wpn_*.glb` but the
  sword and kite shield (grip at the origin, blade up +Z).
- Enemies are the abyss's creatures, never people: `assets-src/custom/creatures.py` builds
  `assets/game/characters/crt_<name>.glb` (crawler, carapace, stalker, echo; bosses shellback, matron, gilded,
  warden) on the universal rig; `lookFor()` in
  `src/app/core/App.h` picks them. Never name a mesh node like a bone (the game finds joints by name).
- Heroes: `assets-src/custom/clothes_kit.py` builds `clothes_<outfit>_<zone>.glb` (zones body, legs, feet, hood;
  armour in a slot replaces the zone it covers, and clothes hide the body segments under them) and `hair_*.glb`;
  armour pieces are `armor_<set>_<piece>.glb`. See `spawnHero` in `AppWorld.cpp`.
- Sounds: `python3 assets-src/custom/sfx_kit.py assets/game/sfx` writes every effect as `sfx_<sound>_<take>.wav`
  (26 sounds, several takes each; written dry and levelled). `makeSounds` (`App.cpp`) loads them (engine synth presets
  only if a file is missing); the game picks a take, varies its pitch, pans it from where it happens and adds a stone
  reverb per stratum on the effects bus (`AppEvents.cpp`). The interface plays on the UI bus, dry.
- KayKit is gone (only `kaykit-src/` zips remain, as reference); don't add pack or placeholder content.
