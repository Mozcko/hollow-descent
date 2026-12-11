# tools/placeholders – temporary Quaternius models

`prepare.py` (run with `blender -b --python tools/placeholders/prepare.py`) turns the Quaternius packs in
`assets-src/quaternius/` into what the game loads:

- `assets/placeholder/<name>.gltf` – bodies (human, elf, orc; male and female), monsters (imp, puglin), outfit pieces
  (ranger, peasant), hair, props and a few weapons. Meshes, skins and animations untouched; only the base colour
  texture is kept (the engine uses no normal / ORM maps), at most 1024 px, shared between models.
- `assets/anim/ual1.gltf`, `ual2.gltf` – the Universal Animation Library clips and skeleton (no mesh). These stay
  when the placeholders go: every humanoid is built on this rig.

Placeholders are **temporary** (docs/ART_DIRECTION.md): our own models replace them. Add a model by listing it in
`MODELS` and re-running the script.
