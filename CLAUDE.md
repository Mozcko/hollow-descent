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
- **Models are made from scratch** (third-party packs are reference only): scripts in `assets-src/custom/*.py` built
  with `tools/blender/hd_build.py`, or `.blend` work files from Blender MCP sessions. Export to `assets/game/`.
- Humanoids are modelled in A-pose and skinned to the Quaternius universal rig (CC0) so the Universal Animation
  Library works on all of them – never build a new skeleton.
- KayKit assets are being phased out (characters first); don't add new KayKit content.
