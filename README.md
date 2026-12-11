# Hollow Descent

A third-person **soulslike roguelike** dungeon crawler built on [miniGameEngine](https://github.com/Mozcko/miniGameEngine)
(C++17, SDL3 GPU), with [KayKit](https://kaylousberg.itch.io/) models by Kay Lousberg (CC0).

Descend nine procedurally generated floors in three acts. Every third floor a Warden guards the way down.
Combat is stamina-driven: light and heavy attacks, a shield block that can be broken, a dodge roll with
invulnerability frames, and a few healing flasks. Death is permanent: the run ends and the souls you carried stay
behind as an **echo** on the floor where you fell. Reach that depth in your next run to take them back.

## Features

- **Procedural floors** (`src/game/Dungeon.*`): rooms and corridors on a 4 m grid (KayKit tile size), the start room
  with a bonfire, the exit farthest away, a 4×4 arena for the boss floors, pillars, props, torches and banners,
  a collision mesh and a navmesh, all deterministic from the run seed.
- **Combat and AI** (`src/game/Game.*`): headless and deterministic at 60 Hz. Skeleton minions, warriors (with poise),
  rogues, mages that keep their distance and cast bolts you can roll through, and the Hollow Warden (combos).
  Enemies notice you by sight and sound, alert their friends, chase along the navmesh and go home when they
  lose you.
- **The run**: one rest per floor at the bonfire (full heal, flasks refilled), level ups with souls (Vigor, Endurance,
  Strength), chests with relics (Ember Heart, Whetstone, Iron Skin, Swift Boots, Blood Fang, Soul Siphon,
  Deep Flask, Feather Step), enemy scaling with depth.
- **Meta progress** (`src/game/Progress.*`): runs, best depth, victories, kills, and the echo, in a checksummed save file.
- **View** (`src/app/`): KayKit Knight and skeletons with their own animations (crossfades, weapons on the hand
  bones), third-person camera with lock-on, sun shadows, torch and bonfire lights, particles, ACES/bloom/vignette
  post-processing, synthesized sounds, HUD, boss bar, menus.

## Controls

| Action | Keyboard / mouse | Gamepad |
|---|---|---|
| Move / look | WASD / mouse | Left / right stick |
| Light / heavy attack | LMB / RMB (J / K) | RB / RT |
| Block (hold) | Left Shift (L) | LB |
| Roll | Space | B / East |
| Drink a flask | R | X / West |
| Interact (bonfire, chest, descend) | E | A / South |
| Lock-on | Q / MMB | R3 |
| Pause | Esc | Start |

## Build and run

Needs CMake ≥ 3.25, a C++17 compiler, Ninja, `glslang`, GLM and stb (`libglm-dev libstb-dev glslang-tools` on
Ubuntu; SDL3 is used from the system or built from source by the engine).

```bash
cmake --preset dev            # fetches miniGameEngine v1.2.0
cmake --build --preset dev
./build/hollow_descent
ctest --preset dev            # rules tests (headless) + a 120-frame smoke test
```

To build against a local engine checkout: `cmake --preset dev -DFETCHCONTENT_SOURCE_DIR_MGE=/path/to/miniGameEngine`.

Debug variables: `HD_DEMO=1` (plays by itself), `HD_DEPTH=n` (start on floor n), `HD_CAPTURE=shot.png`
with `HD_CAPTURE_FRAME=n` (save a frame and quit). Headless: `SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy`.

## Layout

| Path | What |
|---|---|
| `src/game/` | The rules (`hd_logic`, no window or GPU): dungeon, combat, AI, run, progress |
| `src/app/` | The game: `Kit` (KayKit models), `Actor` (animated characters), `Main.cpp` (view, HUD, menus) |
| `tests/` | doctest unit tests for the rules |
| `assets/kaykit/` | The KayKit models in use (CC0); `scripts/fetch-kaykit.sh` re-downloads them |

## Credits

3D models: KayKit Dungeon Remastered, Character Pack: Adventurers and Character Pack: Skeletons by
[Kay Lousberg](https://kaylousberg.com), CC0 (`assets/kaykit/LICENSE.txt`).
