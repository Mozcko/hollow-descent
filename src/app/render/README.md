# src/app/render — drawing a frame

`AppRender.cpp` draws the 3D scene, `AppCulling.cpp` decides what isn't drawn, `AppAtmosphere.cpp` has its air (mist, rim light) and the walls cut out of the
camera's way; the 2D on top is `ui/`.

```mermaid
flowchart TD
    A(["renderTo"]) --> PV{"class / inventory preview?"}
    PV -- yes --> RP(["renderPreview: the hero alone"])
    PV -- no --> CAM["camera matrices (with shake), lighting() per stratum"]
    CAM --> Q["every model entity into a draw queue, sorted,<br/>without the characters far from the view"]
    Q --> SHD["renderShadows: the cascades, casters in instanced batches"]
    SHD --> CUT["cutaways: walls between the camera and the hero, drawn low"]
    CUT --> CUL["cullHidden: drop what is off screen<br/>or behind the walls' occluders"]
    CUL --> LL["local lights: bonfire, nearest torches, lantern,<br/>bolts, fire, beacon, altar; the mist they light"]
    LL --> SC["scene: instanced batches, skinned characters,<br/>bolts, pickups, relics, particles"]
    SC --> RIM["rim light (our own HDR pass)"]
    RIM --> PP["post-processing: contact shadows (SSAO), bloom, tonemap, colour grade,<br/>vignette, FXAA"]
    PP --> DS["dungeon sight (our own pass):<br/>lifts the darks, keeps edges, more near the hero"]
    DS --> UI(["drawUi (ui/)"])
```

Performance: `HD_BENCH=1` on the release build logs fps, frame time, draws, culling every 2 s; the settings
have an FPS overlay. Culling happens after the shadows, because something off screen can still cast a
shadow into view.

Characters (`AppCulling.cpp`) are culled by a sphere around each one, in two steps. Those outside the view by more than
their shadow's reach (`nearView`) are neither posed (`Actor::advance` only moves them) nor drawn at all; those that are
near but off screen or behind a wall still cast their shadow, and are left out of the scene. The view ends where the fog
hides everything (`kSightReach`), and so do the shadows. `hideActors` sets the skin matrices aside, `showActors` puts them back.

## The weapon's trail

`AppTrails.cpp`: while a blow goes through, the place of the weapon's edge is kept for 0.13 s (after the poses, in
`animate`) and drawn as one smooth, unlit, transparent ribbon (`mge::DynamicMesh`), tinted by the weapon's status.

## Atmosphere

- **Mist** (`mist()`): the engine's volumetric fog, lying on the floor and lit by torches, fire and moonlight; a
  colour and a density per stratum. **Settings → Graphics → Mist.**
- **Contact shadows**: the engine's SSAO, set in `applyGraphics`. **Settings → Graphics → Contact shadows.**
- **Rim light** (`shaders/character_rim.frag`, `updateRim`): a thin light on the upper outline of the hero and the five
  nearest creatures, so dark bodies stand out from dark stone. It finds the outline in the depth buffer, only
  around the characters it is told about: walls and props get none.
- **Cutaways** (`updateCutaways`, `applyCutaways`): the walls and pillars between the camera and the hero shrink to a
  stump, with the wall pieces beside them in the same line. It happens to the draw queue after the shadow map, so
  they still cast their whole shadow and the light doesn't change; their occluders are skipped, because they no
  longer hide anything.

## Dungeon sight

`shaders/dungeon_sight.frag` is the game's own post pass (compiled by `mge_add_shaders` in `CMakeLists.txt`,
registered in `core/App.cpp`, its parameters set every frame by `updateSight` in `AppRender.cpp`). It keeps the
dark strata readable without flattening them:

1. a toe lift: a gamma curve that raises dark tones a lot and bright ones barely (pure black stays black),
   stronger around the hero and a little stronger in deeper strata;
2. local detail: brightness against its blurred surroundings, added back only in the dark, so walls and bodies
   keep their edges where the light falls off;
3. a faint floor under the blacks in the stratum's colour, so silhouettes stand out.

The player sets how much with **Settings → Graphics → Visibility** (`Settings::visibility`, 0 turns the pass
off); `HD_VISIBILITY=0..1` sets it for captures. The hero also carries a light (stronger with the lantern).
