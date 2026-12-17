# Hollow Descent

A third-person **soulslike roguelike** dungeon crawler built on [miniGameEngine](https://github.com/Mozcko/miniGameEngine)
(C++17, SDL3 GPU), with [KayKit](https://kaylousberg.itch.io/) models by Kay Lousberg (CC0).

Descend seven procedurally generated floors in four strata, from the Barracks of the Pact down to the Hollow Heart. Like The Binding of Isaac, every floor ends in a boss
room: its gates close behind you, and when the boss falls a trapdoor opens in the middle of the room (marked on the
minimap and by a column of blue light). Combat is stamina-driven: light combos, heavies, shield blocks and parries
with ripostes, backstabs, a dodge roll with invulnerability frames, a few healing flasks. Death is permanent.
Nothing carries over between runs except *options*: new classes and later starting acts.

## Features

- **Floors** (`src/game/Dungeon.*`): rooms and corridors on a 4 m grid (the KayKit tile size); a bonfire room, a
  treasure room (golden chest), sometimes a shrine (cursed relics), a 4×4 boss room with gates; spike traps,
  breakable barrels and crates, torches and banners. A collision mesh and a navmesh. Deterministic from the run seed.
- **Combat** (`src/game/Game.*`, headless and deterministic at 60 Hz): three-hit light combos (buffered), heavies,
  hitstop and knockback, parries that open enemies to a riposte, backstabs, roll-cancels, guard breaks.
- **Classes** are where a run starts – attributes, weapon, armour and one lasting trait: Knight (sword and shield;
  cheaper blocks), Barbarian (greataxe; more poise), Rogue (daggers; harder backstabs, cheaper rolls), Mage (staff;
  cheaper spells). Gear and levels can take any class into any build; only the race is fixed for the run.
- **Attributes** (raised at bonfires): Vigor (health), Endurance (stamina), Strength, Dexterity and Intelligence.
  Each weapon asks for some and scales with its own mix: below a requirement it hits weaker. Eleven weapons (sword,
  axe, mace, greataxe, greatsword, warhammer, halberd, spear, daggers, staff, wand), two in hand, more in the bag.
- **Enemies**: skeleton minions, warriors, rogues and mages; elites (burning, armored, swift, explosive); four
  bosses (Bone Brute, Grave Hexer, Shade Stalker, the Hollow Warden with a second phase).
- **Relics**: 19 (common, rare, cursed); every chest, shrine and boss offers three to choose from.
- **Forge** (sometimes): an anvil where souls reinforce the weapon in hand up to +5 (+12 % damage each).
- **Items** (Isaac-style, sometimes): the Map (reveals the floor), the Compass (special rooms and chests), the
  Lantern (for the run: a brighter light and the traps on the map).
- **Unlocks** (`src/game/Progress.*`): Barbarian (Act I's Warden), Rogue (depth 5), Mage (Act II's Warden), and
  starting in an act you have cleared.
- **View** (`src/app/`): KayKit characters with their animations and weapons, third-person camera with lock-on,
  attack tells, sun shadows, torch lights, particles, post-processing, synthesized sounds, HUD, minimap, menus.

## Placeholder characters (temporary)

Until our own models exist, characters are Quaternius placeholders (CC0) on the universal humanoid rig, animated by
the Universal Animation Library (`tools/placeholders/`): pick a race (human, elf, orc) and a body on the class
screen; the class sets the outfit and the weapon. Enemies are orcs, elves, imps, puglins and shambling hollows built
from the same pieces. `HD_SHOWCASE=1` lines up every enemy in the boss room.

## Controls

| Action | Keyboard / mouse | Gamepad |
|---|---|---|
| Move / look | WASD / mouse | Left / right stick |
| Light attack (combo) / heavy | LMB / RMB (J / K) | RB / RT |
| Block (hold) | Left Shift (L) | LB |
| Parry (just before a hit; a miss leaves you open) | Left Shift + LMB | LB + RB |
| Roll | Space | B / East |
| Drink a flask | R | X / West |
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
cmake --preset dev            # fetches miniGameEngine v1.2.0
cmake --build --preset dev
./build/hollow_descent
ctest --preset dev            # rules tests (headless) + a 120-frame smoke test
```

To build against a local engine checkout: `cmake --preset dev -DFETCHCONTENT_SOURCE_DIR_MGE=/path/to/miniGameEngine`.

Debug variables: `HD_DEMO=1` (plays by itself), `HD_DEPTH=n` (start on floor n), `HD_CLASS=0..3`, `HD_RACE=0..2`, `HD_FEMALE=1`, `HD_SEED=n`, `HD_WEAPON=0..10`, `HD_SHOWCASE=1`, `HD_CAPTURE=shot.png`
with `HD_CAPTURE_FRAME=n` (save a frame and quit). Headless: `SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy`.

## Layout

| Path | What |
|---|---|
| `src/game/` | The rules (`hd_logic`, no window or GPU): dungeon, combat, AI, run, progress |
| `src/app/` | The game: `Kit` (KayKit models), `Actor` (animated characters), `Main.cpp` (view, HUD, menus) |
| `tests/` | doctest unit tests for the rules |
| `assets/kaykit/` | The KayKit models in use (CC0); `scripts/fetch-kaykit.sh` re-downloads them |

## Credits

3D models: KayKit Dungeon Remastered, Character Pack: Adventurers, Character Pack: Skeletons, Fantasy Weapons
Bits, RPG Tools Bits and Resource Bits by [Kay Lousberg](https://kaylousberg.com), CC0 (`assets/kaykit/LICENSE*.txt`).
The last three come from itch.io; their original zips are in `kaykit-src/`.
