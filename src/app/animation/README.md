# src/app/animation — animated characters

| File | What it does |
|---|---|
| `Actor.h/.cpp` | One animated character: a body on the universal rig, outfit layers that follow its skeleton, rigid attachments on joints (weapons, shields), crossfades between clips, the hit flash. |
| `AnimLibrary.h/.cpp` | The shared clips (`assets/anim/`: the Universal Animation Library and our own `HD_` clips), retargeted to each skeleton by joint name, relative to the rest pose. |
| `AppAnimation.cpp` | Every frame, picks each character's clip and time from the rules' state; draws bodies between the 60 Hz steps; matches walking / jogging / sprinting to the real ground speed. |

## How a clip is chosen

The rules own the timing: an attack's clip is played at the action's time (`Player::actionTime`, or the
creature's state timer), so the swing on screen lines up with the rules' hit window (`hitStart..hitEnd`).

```mermaid
flowchart TD
    S["rules state: action / EnemyState + its timer"] --> A{"moving?"}
    A -- "Move / Chase / Wander..." --> G["gaitFor(speed): Walk, Jog or Sprint<br/>played at speed / the clip's own speed"]
    A -- "attack, roll, parry, flask..." --> C["that action's clip<br/>at its time into the action"]
    A -- "hit, stagger, parried, dead" --> R["reaction clip"]
    G --> P["Actor::play(clip, time, loop, fade)"]
    C --> P
    R --> P
    P --> U["Actor::update: crossfade, pose,<br/>place at the interpolated position"]
```

## Smooth motion

The rules move bodies 60 times a second, but the screen may refresh at any rate. Before each step the view
keeps every body's pose (`snapshotPoses`), and draws it between that pose and the new one by how far the
frame is into the next step (`time().alpha()`): `heroPose`, `enemyPose`. A jump of more than 3 m (a teleport,
a new floor) is drawn as is.

## Gaits

Each locomotion clip moves the feet at its own ground speed (walk 1.0 m/s, jog 5.8, sprint 9.0, measured
from the planted foot). Playing a clip at `speed / clip speed` keeps the feet from sliding. To add a clip,
put it in `assets/anim/` (or author an `HD_` clip) and choose it in `AppAnimation.cpp`.
