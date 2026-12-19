# src/app — the view

Everything the player sees and hears, built on miniGameEngine: models, animation, lighting, particles,
sound, music, the HUD and the menus. It reads the rules (`game/`) and sends them an `Input`; **it never
decides gameplay** (if something changes what happens in a fight, it belongs in `game/`).

`HollowDescentApp` (declared in `core/App.h`) is one class split over files by area:

| Folder | Holds |
|---|---|
| [`core/`](core/README.md) | The app class, start-up and the frame loop, input bindings, turning rules events into feedback, settings. |
| [`world/`](world/README.md) | Building the floor's and the characters' models; the model library (`Kit`). |
| [`animation/`](animation/README.md) | Animated characters (`Actor`), the shared clip library (`AnimLibrary`), choosing clips from the rules' state. |
| [`render/`](render/README.md) | Drawing a frame: lighting, shadows, culling, local lights, the scene. |
| [`ui/`](ui/README.md) | The HUD and every menu. |
| [`audio/`](audio/README.md) | The music. (Sound effects are set up in `core/App.cpp`, `makeSounds`.) |

## The three engine callbacks

```mermaid
flowchart TD
    subgraph fixed ["onFixedUpdate: 60 times a second (core/App.cpp)"]
        F1["snapshot poses (for interpolation)"] --> F2["Input from stick, buttons, lock-on"]
        F2 --> F3["Game::step"]
        F3 --> F4["measure speeds (animation)"]
        F4 --> F5["onEvent for each rules event (core/AppEvents.cpp)"]
    end
    subgraph update ["onUpdate: every frame"]
        U1["pause and menu keys, presses kept for the next step"] --> U2["lock-on, camera"]
        U2 --> U3["health-bar ghosts, particles, torches"]
        U3 --> U4["animate (animation/)"]
    end
    subgraph render ["onRender: every frame"]
        R1["renderTo (render/)"] --> R2["drawUi (ui/)"]
    end
    fixed --> update --> render
```
