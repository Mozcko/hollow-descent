# Hollow Descent – Art direction

The one rule: **everything in the game looks like it was made by the same hand.** Low poly, faceted, a fixed
palette, readable silhouettes. Mood comes from light, fog and post-processing – not from texture detail.

**Models are made from scratch**, in Blender scripts (`assets-src/custom/`). Obsolete KayKit, Quaternius placeholder
bodies (`assets/placeholder/`), and `qwen-art/` drafts have been removed. Humanoids share the standalone 65-bone
skeleton (`tools/blender/universal_rig.glb`) and `tools/blender/body_metrics.py` single-source-of-truth dimensions,
animated by the Universal Animation Library (`assets/anim/`). Verify all models with `tools/audit_models.py`.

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

## Interface

**Light while playing, stone when a menu opens.** The world is the picture; the interface only speaks up when the
fight stops.

- **Playing:** no panels. Thin two-tone bars with a gold edge, small icon slots, text with a soft shadow, and dark
  bands that fade out at both ends behind prompts and messages.
- **Menus:** slabs of near-black carved stone with cut corners, an iron rim and a thin gold line inside. Rows are
  darker slots cut into them.
- **One chosen thing:** it glows like an ember, with gold lines and light text. Mouse, keyboard and gamepad move the
  same choice, so there are never two.
- **The gold lozenge** is the interface's mark: it ends the bars, marks the choice, is the thumb of the sliders, the
  hero on the map and the lock-on.
- **Type:** Cinzel for names and headings, EB Garamond for everything else (both under the OFL, licences in
  `assets/fonts/`). Sentence case: Cinzel already gives small capitals.
- **Icons are our models**, rendered by `assets-src/custom/ui_kit.py`: never drawn by hand, so they match what is
  picked up. Run it again after changing a relic, an item, a weapon or an armour piece.
- **Colours** are in `src/app/ui/UiSkin.h` (`hd::ink`). Gold is for headings and prices, blue only for rare, purple
  only for cursed, red only for health and for what can't be paid.

| | Colour |
|---|---|
| Slab, top to bottom | `#323239` → `#25252b` |
| Row | `#19191e` |
| Iron rim | `#7c797f` → `#424046` |
| Gold: headings, line | `#e6d4a3`, `#b08d4a` |
| Ember | `#803a1b` → `#38241f` |
| Text, muted | `#e0d6c4`, `#a3998a` |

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

Bodies of flesh are sculpted with `tools/blender/flesh.py`: rough limbs and masses are melted into one skin, then
reduced to large flat facets, so hips, shoulders and necks are whole. Hard parts (horns, claws, plates, rocks, cloth) go
on top as separate pieces, `assets-src/custom/brood/common.py`. A creature must be known by its silhouette alone.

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
