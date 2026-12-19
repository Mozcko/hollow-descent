# src

The game's code, in two halves that never mix:

| Folder | What it is | Depends on |
|---|---|---|
| [`game/`](game/README.md) | **The rules.** Everything that decides what happens: movement, combat, AI, floors, relics, shops. No graphics, no sound, no input devices. Deterministic at 60 steps a second, fully covered by the tests in `tests/`. | glm, the engine's headless parts (random, physics queries, navmesh) |
| [`app/`](app/README.md) | **The view.** Turns the rules' state into pictures, sounds and menus, and the player's keys and pads into an `Input` for the rules. It never decides gameplay. | `game/` and the whole engine (GPU, audio, UI) |

```mermaid
flowchart LR
    Player(["Player: keyboard, mouse, gamepad"]) --> App
    subgraph app ["app/ (the view)"]
        App["HollowDescentApp"]
    end
    subgraph game ["game/ (the rules)"]
        Game["Game: the run"]
    end
    App -- "Input, 60 times a second" --> Game
    Game -- "state: hero, creatures, floor" --> App
    Game -- "Events: hit, died, chest opened..." --> App
    App --> Screen(["Screen and speakers"])
```

## One second of play

The engine calls the app at two rates. The rules always advance in fixed 1/60 s steps (so the same seed and
the same inputs always play the same), while drawing happens as fast as the screen allows and interpolates
between steps.

```mermaid
sequenceDiagram
    participant E as Engine
    participant A as App (app/core)
    participant G as Game (game/run)
    loop 60 times a second
        E->>A: onFixedUpdate
        A->>A: read stick and buttons into an Input
        A->>G: step(input)
        G->>G: hero, creatures, bolts, fire, traps, pickups
        G-->>A: events()
        A->>A: onEvent: sounds, particles, messages, menus
    end
    loop every frame
        E->>A: onUpdate(dt)
        A->>A: camera, particles, animation (between two steps)
        E->>A: onRender
        A->>A: shadows, scene, post-processing, HUD / menus
    end
```

## Where to change things

| I want to... | Go to |
|---|---|
| change a number (damage, speed, health, costs, odds) | `game/core/Rules.h` |
| change how the hero acts (roll, attack, block, items) | `game/player/` |
| change a creature, or add one | `game/enemies/` |
| change how hits, parries, bolts or fire work | `game/run/GameCombat.cpp` |
| change floor generation | `game/world/` |
| change in-game text (prologue, epitaphs, the Peddler) | `game/core/Lore.h` |
| change a sound, a particle effect or a message | `app/core/` (`App.cpp`, `AppEvents.cpp`) |
| change a model the game shows | `app/world/` |
| change an animation | `app/animation/` |
| change the HUD or a menu | `app/ui/` |
| change lighting or how a frame is drawn | `app/render/` |

Rules changes need tests in `tests/` (see the project's `CLAUDE.md`).
