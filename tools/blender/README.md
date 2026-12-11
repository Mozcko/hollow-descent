# tools/blender – asset pipeline

Blender (4.0+) scripts, run headless. See `docs/ART_DIRECTION.md` for the rules they enforce.

| File | What |
|---|---|
| `palette.py` | The 64-colour palette (names, sRGB values, cell UVs, nearest-colour lookup) |
| `stylize.py` | Any glTF/FBX/OBJ → the game's look: decimate to a triangle budget, recolour faces to palette cells, flat shading, one material, `.glb` export (skins and animations kept), optional preview render |

```bash
blender -b --python tools/blender/stylize.py -- IN.glb OUT.glb --budget 4000 --preview OUT.png
```

Previews render with Cycles on the CPU (no GPU or display needed). Decimation uses collapse; keep ratios mild
(above ~0.4) on characters, or the facets break up.
