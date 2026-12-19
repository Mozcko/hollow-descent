# tools/blender – asset pipeline

Blender (4.0+) scripts, run headless. See `docs/ART_DIRECTION.md` for the rules they enforce.

| File | What |
|---|---|
| `palette.py` | The 64-colour palette (names, sRGB values, cell UVs, nearest-colour lookup) |
| `universal_rig.glb` | Standalone 65-bone humanoid skeleton rest pose used by all characters and creatures |
| `body_metrics.py` | Single source of truth for humanoid coordinates, ring tables, and modular armor/robe clearance bounds |
| `rig_helper.py` | Rig import (`universal_rig.glb`) and vertex skinning helpers (automatic weight normalization) |
| `hd_build.py` | Modelling from scratch: palette-coloured low-poly primitives, glb export, preview render |
| `qpreview.py` | Multi-angle Cycles contact-sheet renderer |
| `stylize.py` | Legacy glTF/FBX/OBJ palette converter |

Audit all 211 shipped GLBs (rig rest poses, materials, UVs, grounding, floating islands, shield handles, footprints):
```bash
blender -b --python tools/audit_models.py -- --render-sheets /tmp/hd_audit
```

Previews render with Cycles on the CPU (no GPU or display needed). Decimation uses collapse; keep ratios mild
(above ~0.4) on characters, or the facets break up.
