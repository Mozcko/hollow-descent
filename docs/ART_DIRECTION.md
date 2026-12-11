# Hollow Descent – Art direction

The one rule: **everything in the game looks like it was made by the same hand.** Low poly, faceted, a fixed
palette, readable silhouettes. Mood comes from light, fog and post-processing – not from texture detail.

**Models are made from scratch**, in Blender, by Claude (headless scripts here, or interactively through Blender MCP).
Third-party packs are **reference only** (shapes, ideas, proportions) – with one exception: the Quaternius universal
humanoid rig and its Universal Animation Library (CC0), which our own character meshes are skinned to, so every
humanoid shares one skeleton and hundreds of clips. KayKit is being phased out.

**Placeholders.** While our models are made, Quaternius bodies, outfits, monsters and props stand in
(`assets/placeholder/`, prepared by `tools/placeholders/prepare.py`). They are on the same rig, so replacing one is a
data change, not a code change. Don't build new content on them.

## Look

- **Low poly, faceted.** Flat shading (one normal per face). No normal maps, no roughness/metal maps, no baked AO.
- **One texture for the whole game:** `palette.png`, a 256 × 256 grid of 64 colours (`tools/blender/palette.py`).
  Every face samples the centre of one cell. New colours are added to the palette, never painted on a model.
- **Value over hue.** Stone, iron and bone carry the world; saturated colours are rare and meaningful: faction cloth,
  blood, embers, souls (blue), curses (purple), gold.
- **Glow** colours (`ember`, `flame`, `soul`, `curse`, `glow_*`) are bright on purpose: bloom makes them light up.

## Proportions and scale

- Units: **metres**. Humanoids are **realistic proportions** (Quaternius "Regular" body, about 1.8 m and 7 heads tall).
  No chibi or big-head characters – that is why KayKit characters are being phased out.
- Bosses and big enemies are the same humanoid scaled 1.3–1.8×, or bulkier silhouettes; never cartoon shapes.
- Architecture is modular on the **4 m grid** of the dungeon: floor tiles 4 × 4 m, walls 4 m wide × 4 m high × 1 m thick,
  pillars 1.5 m. Props are life-size.

## Orientation, pivots, export

- **Front = −Y in Blender** (the front view looks at the model's face). The glTF exporter turns it into +Z, the game's
  forward. Up = +Z in Blender (+Y in glTF).
- Pivot: characters and props at the **centre of the feet / base, on the ground (z = 0)**. Weapons at the grip.
  Wall pieces at the centre of the wall's footprint.
- Export **binary glTF (.glb)**, +Y up, transforms applied, no cameras or lights, one material (the palette).

## Triangle budgets

| Asset | Triangles |
|---|---|
| Player character (body + outfit) | 3 000 – 6 000 |
| Ordinary enemy | 2 000 – 5 000 |
| Boss | 5 000 – 12 000 |
| Weapon, shield | 100 – 600 |
| Small prop (bottle, candle, coin pile) | 50 – 400 |
| Large prop (barrel, chest, anvil, table) | 200 – 1 500 |
| Architecture piece (wall, pillar, stairs) | 200 – 2 000 |

Fewer is better as long as the silhouette reads. Facets are part of the style: don't add bevels for smoothness.

## Characters, rigs and animation

- All humanoids (player, enemies, NPCs) use **one skeleton: the Quaternius universal humanoid rig**, so every clip of
  the Universal Animation Library works on everything. Bone names are not changed.
- Weapons are separate models attached to the hand bones by the game (not merged into the character).
- Enemy variety comes from combination – body, outfit pieces, palette colours, scale, weapon, animation set and AI
  archetype – not from one-off models. Non-humanoid creatures are rare and need their own rig and clips.
- Silhouette first: each archetype must be recognisable as a black shape at 20 m.

| Archetype | Silhouette |
|---|---|
| Shield-bearer | Wide, a big shield in front |
| Flanker / assassin | Thin, hunched, two short blades |
| Charger / brute | Heavy shoulders, two-handed weapon |
| Caster / summoner | Long robe, staff above the head |
| Marksman | Upright, crossbow or bow, quiver |
| Bomber | Round, carries a lantern or a barrel |
| Undead (any) | Same as the living, with `skin_dead` / `skin_drowned` and torn cloth |

## Palette

64 swatches in eight families: stone and architecture, wood and leather, metal, faction cloth, flesh / bone / the
dead, hair and eyes, light and magic, nature and misc. The list (names and sRGB values) is in
`tools/blender/palette.py`; use the names when describing a model ("cape: cloth_crimson, trim: gold").

## Pipeline

```
assets-src/custom/<name>.py     the model as a Blender script (tools/blender/hd_build.py primitives) – reproducible
assets-src/custom/<name>.blend  or a work file made interactively through Blender MCP
        │  export .glb (palette material, flat shading, +Y up)
        ▼
assets/game/<kind>/<name>.glb   what the game loads
```

`tools/blender/hd_build.py` gives palette-coloured low-poly primitives (tapered tubes, boxes, balls, extruded
outlines) and a preview render. `tools/blender/stylize.py` converts third-party models to the palette; it is for
checks and placeholders, not for shipping assets.

Naming: `snake_case`, prefixed by kind – `chr_` characters, `enm_` enemies, `wpn_` weapons, `prop_` props,
`env_` architecture, `fx_` effect meshes. Example: `enm_drowned_knight.glb`.

## Checklist for a new asset (also for Claude working in Blender)

1. Read this file; pick the budget row and the palette colours by name.
2. Model low poly with flat faces; keep the silhouette strong; front faces −Y; pivot on the ground.
3. Humanoids are modelled in **A-pose** on the universal rig's proportions and skinned to that rig – never a new
   skeleton.
4. Prefer a script in `assets-src/custom/<name>.py` (built with `hd_build.py`): it can be re-run and tweaked. Work
   files from MCP sessions go there too (`.blend`).
5. Export `.glb` to `assets/game/<kind>/<name>.glb` and render a preview
   (`blender -b --python assets-src/custom/<name>.py -- OUT.glb PREVIEW.png`).
6. Check the preview against this guide (silhouette, palette, scale against a 1.8 m human) before committing.
