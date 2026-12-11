# CLAUDE.md – Hollow Descent

A third-person soulslike roguelike on [miniGameEngine](https://github.com/Mozcko/miniGameEngine) (C++17, SDL3 GPU).
Read `README.md` first.

- Rules (headless, deterministic, tested): `src/game/` (`Dungeon`, `Game`, `Rules`, `Progress`). View: `src/app/`.
- Build: `cmake --preset dev && cmake --build --preset dev`; tests: `ctest --preset dev`. Warning-free (`-Wall -Wextra -Wshadow`).
- Code, comments and docs in English; format with `.clang-format`.
- Roguelike, not roguelite: only options carry between runs (classes, starting acts), never power.

## Art

- **Follow `docs/ART_DIRECTION.md` for every asset**: low poly, flat shading, the 64-colour palette
  (`tools/blender/palette.py`), realistic proportions, the 4 m grid, front = −Y in Blender, pivots on the ground.
- New or imported models go through `tools/blender/stylize.py` before the game uses them.
- When working in Blender through MCP: save work files under `assets-src/custom/`, export `.glb`, run the stylizer,
  look at its preview, then commit. Humanoids reuse the Quaternius universal rig – never build a new skeleton.
- KayKit assets are being phased out (characters first); don't add new KayKit content.
