# CLAUDE.md – Hollow Descent

A third-person **soulslike roguelike** on [miniGameEngine](https://github.com/Mozcko/miniGameEngine) (C++17, SDL3 GPU),
by the same author. Read `README.md`, then `docs/ROADMAP.md` (state, decisions, known issues, next steps).

## Build, run, debug
- `cmake --preset dev && cmake --build --preset dev && ./build/hollow_descent`; tests: `ctest --preset dev`
  (doctest rules tests in `tests/` + a 120-frame offscreen smoke test). Must stay **warning-free**
  (`-Wall -Wextra -Wshadow`; `ci` preset adds `-Werror`). Format with `.clang-format`.
- `dev` is Debug with asserts, at `-O2` (nearly as fast as release; the window title says so), and the owner plays it: measure performance on `release` (`./build-release/hollow_descent`) with
  `HD_BENCH=1` (demo run, no vsync unless capped with `MGE_MAX_FPS=n`, logs game time against real time, fps / frame / update / render / culling every 2 s).
- Packages (Windows and Linux): the `package` preset (`HD_PACKAGE`: only the `assets/` beside the executable) and
  `.github/workflows/package.yml`; `packaging/PLAY.txt` is what a tester reads.
- The engine comes from FetchContent `v2.1.1`, or a local checkout:
  `-DFETCHCONTENT_SOURCE_DIR_MGE=$HOME/Documents/GitHub/miniGameEngine` (keep it on the `v2.1.1` tag or newer).
  Engine changes belong in that repo (its own CLAUDE.md, PRs, CI), not here.
- Logs go to stdout (`[INFO ] [Kit] …`); filter the noise with `grep -v "Slow frame"`.
- Debug variables: `HD_DEMO=1` (plays by itself), `HD_CAPTURE=shot.png` + `HD_CAPTURE_FRAME=n` (save a frame and
  quit), `HD_SHOWCASE=1` (all 16 native abyss enemies lined up in the boss room), `HD_SEED=n`, `HD_DEPTH=n`, `HD_CLASS=0..3`,
  `HD_RACE=0..2`, `HD_FEMALE=1`, `HD_WEAPON=0..23`, `HD_ARMOR=0..8` (a full modular armor or robe set; `-1` none). `HD_WINDOW=WxH` (window size, to check the UI at other sizes); `HD_SETTINGS=file` (debug runs load a copy of a settings file, never saved: bench with the owner's settings); `HD_POSE=clip:seconds` (+ `HD_POSE_YAW=deg`, `clip:seconds+HD_Carry_Low` to add a carry pose, with `HD_SCREEN=8`: the inventory preview frozen at that moment of a clip, real gear, no menu); `HD_VISIBILITY=0..1` (the dungeon sight pass's strength); `HD_SCREEN=n` jumps to a menu; `HD_KEYS="Down Return"` presses those keys (SDL names) from frame 20, 8 frames apart; `HD_NOUI=1` hides the whole interface. `HD_SOULS=n` starts the run with n souls, `HD_RELICS=n` with n copies of every relic but the cursed ones, `HD_ITEMS=n` with n of every consumable. `HD_ROOM=n` starts by the first room of that `RoomType` (3 shrine, 8 challenge), `HD_CHEST=n` by a chest of that `ChestKind` (3 cursed), `HD_CURSE=n`, `HD_LESSON=0..3` before a lesson's tablet, `HD_EVENT=0..7` before that room event if the floor has it, `HD_DESCENT=0..8`. `./build-release/hd_bot 120 [descent] [skill]` plays runs without a window and reports where they end (about 25 s): run it when difficulty changes. Headless: `SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy`.
  Look at captures yourself before claiming a visual fix works.

## Layout
- Every folder under `src/` has a `README.md` (what it holds, how its parts talk, Mermaid diagrams): read the
  folder's README before changing it, and keep it true when the code changes.
- `src/game/` – the rules, headless and deterministic at 60 Hz (no GPU, fully tested), by system:
  `core/` (`Types.h` enums, `Rules.h` all the numbers, `Weapons.h` the weapons and their 16 families (movesets), `Skills.h` the weapon skills, `Relics.h` the relics as data (a new one is an enum name, a row and a model), `Risk.h` curses, pacts and descent levels, `RoomEvents.h` things to try in rooms, `Lessons.h` the first floor's lessons, `Lore.h` in-game text, `GameMath.h`), `run/` (`Game`: the
  run, coordinates the hero and the world; split by area in `Game*.cpp`: floors, relics, items and shops,
  interaction, combat, enemies), `player/` (`Player`: stats, gear, inventory, its state machine), `enemies/`
  (`Enemy`, the shared AI, and one subclass per creature: its attack choice, follow-ups, summons), `world/`
  (`Dungeon`: Isaac-style floor generation, collision, navmesh), `meta/` (`Progress`: meta save, unlocks only).
  Keep files short: a new creature is a new file in `enemies/`, a new area of rules a new `run/Game*.cpp`.
- `src/app/` – the view, by system: `core/` (`App.h` the app class, `App.cpp` start-up and frame loop,
  `AppInput`, `AppEvents` messages / sounds / effects, `Settings` saved to `settings.cfg`, `Main.cpp`), `world/`
  (`AppWorld` building models, `Kit` model loading), `animation/` (`AppAnimation`, `AppSwings` each family's blows, `Actor`: body + outfit layers +
  attachments, crossfades; `AnimLibrary`: shared clips retargeted by joint name), `render/` (`AppRender`, `AppTrails` the weapon's ribbon, `AppAtmosphere` mist / rim light / cutaway walls), `ui/`
  (`UiSkin` fonts / slabs / icons, `AppWidgets`, `AppHud`, `AppMenus`, `AppSettingsMenu`, `AppRunMenus` bonfire / inventory / forge / shops), `audio/` (`Music`, `Voice` Animalese typewriter blips).
- `assets/` – `game/` (323 code-generated GLBs: everything the game draws), `anim/` (Universal Animation Library clips + `hd_clips.glb`).
- `assets-src/custom/` – Blender generator scripts for every model and SFX. `tools/` – `blender/` (`universal_rig.glb`, `body_metrics.py`, `hd_build.py`, `flesh.py` (sculpted bodies), `palette.py`, `rig_helper.py`, `qpreview.py`), `check_rig.py`, `audit_models.py`. KayKit, Quaternius placeholders, and `qwen-art/` have been removed.

## Rules of the project
- Roguelike, not roguelite: only options carry between runs (classes, starting acts), never power.
- Rules stay in `src/game/` and are tested; the view never decides gameplay. New rules → new tests.
- Code, comments, logs and docs in English. Conventional commits; commit only what the change touches.

## Art
- **Follow `docs/ART_DIRECTION.md`**: low poly, flat shading, the 64-colour palette (`tools/blender/palette.py`),
  realistic proportions, the 4 m grid, front = −Y in Blender, pivots on the ground.
- **Models are made from scratch** (packs are reference only) – Blender via MCP or scripts in `assets-src/custom/`.
- Humanoids are skinned to the standalone 65-bone universal rig (`tools/blender/universal_rig.glb`, imported via `tools/blender/rig_helper.py`; never edit, rename or re-orient bones). Check with `python3 tools/check_rig.py <file> --ref tools/blender/universal_rig.glb` and audit all 323 GLBs with `blender -b --python tools/audit_models.py`.
- The game picks our models by name: heroes are `body_<race>_<sex>` + modular `armor_<piece>` + `hair_*`,
  weapons `assets/game/weapons/wpn_<weapon>.glb` (24 weapons + 6 shields).
- Dungeon pieces: `assets-src/custom/env_kit.py` builds `assets/game/env/env_<piece>_a<act>.glb` (floor, floor_alt,
  wall, wall_cracked, gate, pillar, column, grate, grate_open, spikes) on the 4 m grid; the game uses
  them per stratum (four, `_a1`..`_a4`, `Kit::actPiece`). Rebuild: `blender -b --python assets-src/custom/env_kit.py --
  assets/game/env`.
- Props: `assets-src/custom/props_kit.py` builds `assets/game/props/prop_*.glb` (candles, barrel, crate, coin pile,
  wall torch, banners a/b/c, bonfire, floor items, souls, 11 consumables, `prop_hand_flask` (held while drinking), `prop_lore_tablet`, the 8 room events (`prop_event_*`), chests skinned with clips, forge and store-room
  pieces, the soul altar and the Peddler's stall). `assets-src/custom/relics_kit.py` builds the 129 `prop_relic_*.glb` (105 relics and 24 fusions; those that are data are in the package `relics/`, by rarity). `assets-src/custom/strata_decor.py` builds each stratum's corner decoration (`prop_<logs|stone_chunks|textiles|parts>_a2..a4`; `Kit::decor` falls back to the common prop). `assets-src/custom/weapons_kit.py` builds all 30 `wpn_*.glb` (24 weapons + 6 shields, grip at the origin).
- Enemies are the abyss's creatures, never people: `assets-src/custom/creatures.py` (from the package `brood/`: `common.py` limbs, claws, rocks and cloth, `beasts.py`, `brutes.py`, `spirits.py`) builds all 16
  `assets/game/characters/crt_*.glb` (10 ordinary: crawler, skitterer, carapace, stalker, lancer, echo, spitter, husk, golem, shade; 6 bosses: shellback, matron, gilded, weaver, colossus, warden) on the universal rig; `lookFor()` in `src/app/core/App.h` picks them. Never name a mesh node like a bone.
- Heroes: `assets-src/custom/body_base.py` builds the 6 `body_*.glb`, `hair_kit.py` builds 4 `hair_*.glb`, and `armor_kit.py` builds all 9 modular 4-piece armor & robe sets (36 `armor_*.glb`s) derived from `tools/blender/body_metrics.py` so every combination works cross-class on every race/sex with zero clipping. See `spawnHero` in `AppWorld.cpp`.
- Interface: the rules are in `docs/ART_DIRECTION.md` ("Interface"): light while playing, stone in the menus. `python3 assets-src/custom/ui_kit.py` builds `assets/game/ui/` (slabs, and the icons rendered from our models: run it again when a relic, item, weapon or armour model changes); the fonts are in `assets/fonts/`.
- Sounds: `python3 assets-src/custom/sfx_kit.py assets/game/sfx` writes every effect as `sfx_<sound>_<take>.wav`
  (33 event sounds, footsteps per surface, ambience beds and distant one-shots per stratum, creature voices in
  three families and their footfalls; written dry and
  levelled; footsteps and ambience are played by `src/app/audio/AppSoundscape.cpp`). `makeSounds` (`App.cpp`) loads them (engine synth presets
  only if a file is missing); the game picks a take, varies its pitch, pans it from where it happens and adds a stone
  reverb per stratum on the effects bus (`AppEvents.cpp`). The interface plays on the UI bus, dry. Animal Crossing-style
  voice blips live in `src/app/audio/Voice.*`.
- KayKit, Quaternius placeholders, and `qwen-art/` are completely removed; don't add pack or placeholder content.
