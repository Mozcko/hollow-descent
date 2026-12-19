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
    SC --> PP["post-processing: bloom, tonemap, colour grade,<br/>vignette, palette dithering, FXAA"]
    PP --> UI(["drawUi (ui/)"])
```

Performance: `HD_BENCH=1` on the release build logs fps, frame time, draws, culling every 2 s; the settings
have an FPS overlay. Culling happens after the shadows, because something off screen can still cast a
shadow into view.
