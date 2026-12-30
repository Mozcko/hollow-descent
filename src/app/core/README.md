# src/app/core — the app and its loop

| File | What it does |
|---|---|
| `App.h` | The `HollowDescentApp` class (every member, grouped by area), the `Screen` enum, small view types, the creatures' looks (`lookFor`) and the UI size presets. |
| `App.cpp` | Start-up (`onInit`: debug variables, renderers, models, camera, particles, sounds), the fixed step, the per-frame update, music choice, new runs, slow motion, screen jumps, captures. |
| `AppReports.cpp` | What a tester can send: `log.txt` (and the one before), crash reports in `crashes/`, all in the player's folder. |
| `AppInput.cpp` | Key / mouse / gamepad bindings, lock-on (pick, flick, drop), the demo (`HD_DEMO`, played by the rules' `Bot`). |
| `AppEvents.cpp` | `onEvent`: each rules `Event` becomes its sound, particles, shake, message or menu. |
| `Settings.h/.cpp` | The player's settings, saved to `settings.cfg` (graphics presets, display, audio, controls, UI size). |
| `Main.cpp` | Creates the app. |

## From a rules event to feedback

```mermaid
flowchart LR
    G["Game pushes Event<br/>(kind, position, value)"] --> O["onEvent (AppEvents.cpp)"]
    O --> S["play a sound<br/>(one of several takes)"]
    O --> P["particles: sparks, glints, dust..."]
    O --> SH["camera shake, slow motion"]
    O --> M["message or banner"]
    O --> SC["open a menu: bonfire, forge, shop, death..."]
    O --> SV["save progress (bosses, depth)"]
```

To give something new its feedback: push an `Event` from the rules (`game/run/`), then add its `case` in
`onEvent`. Sounds: takes `sfx_*.wav` from `assets-src/custom/sfx_kit.py`, loaded in `makeSounds` as `Sound`s
(takes + bus). `play(sound, gain)` picks a take and varies its pitch and level; `play(sound, gain, where)` also pans
and attenuates it from the camera. `setRoomReverb` puts each stratum's stone reverb on the effects bus.

## Debug variables

`HD_DEMO`, `HD_CAPTURE` / `HD_CAPTURE_FRAME`, `HD_SCREEN`, `HD_SEED`, `HD_WINDOW`... are read in `onInit`
(the full list is in the project's `CLAUDE.md`). Debug runs never touch the player's saved files.
