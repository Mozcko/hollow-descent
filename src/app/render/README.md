# src/app/render — drawing a frame

`AppRender.cpp` draws the 3D scene; the 2D on top is `ui/`.

```mermaid
flowchart TD
    A(["renderTo"]) --> PV{"class / inventory preview?"}
    PV -- yes --> RP(["renderPreview: the hero alone"])
    PV -- no --> CAM["camera matrices (with shake), lighting() per stratum"]
    CAM --> Q["every model entity into a draw queue, sorted"]
    Q --> SHD["shadow map (cascades) from the queue"]
    SHD --> CUL["cullHidden: drop what is off screen<br/>or behind the walls' occluders"]
    CUL --> LL["local lights: bonfire, nearest torches, lantern,<br/>bolts, fire, beacon, altar"]
    LL --> SC["scene: instanced batches, skinned characters,<br/>bolts, pickups, relics, particles"]
    SC --> PP["post-processing: bloom, tonemap, colour grade,<br/>vignette, FXAA"]
    PP --> DS["dungeon sight (our own pass):<br/>lifts the darks, keeps edges, more near the hero"]
    DS --> UI(["drawUi (ui/)"])
```

Performance: `HD_BENCH=1` on the release build logs fps, frame time, draws, culling every 2 s; the settings
have an FPS overlay. Culling happens after the shadows, because something off screen can still cast a
shadow into view.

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
