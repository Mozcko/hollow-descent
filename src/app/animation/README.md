# src/app/animation — animated characters

| File | What it does |
|---|---|
| `Actor.h/.cpp` | One animated character: a body on the universal rig, outfit layers that follow its skeleton, rigid attachments on joints (weapons, shields), crossfades between clips (eased; a change mid-crossfade starts from the pose on screen), an upper-body layer (`playUpper`: from the spine up, softened at the waist) over the main clip, the hit flash. Out of view only `advance` runs (place and crossfades, no pose). |
| `AnimLibrary.h/.cpp` | The shared clips (`assets/anim/`: the Universal Animation Library and our own `HD_` clips), retargeted to each skeleton by joint name, relative to the rest pose. |
| `AppSwings.cpp` | The clips each weapon family strikes with (`assets-src/custom/anim_swings.py`), and `playSwing`: the clip's blow lands at the rules' `hitStart` and has gone through at `hitEnd`, whatever the weapon's speed. |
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
from the planted foot). Playing a clip at `speed / clip speed` keeps the feet from sliding.
Facing a target (lock-on or the shield up) the hero can move sideways or backwards without turning: then
`HD_Strafe_L` / `HD_Strafe_R` (the jog with the hips turned toward the side and the chest kept to the front) or
`HD_Backpedal` (the jog backwards in time, leaning back) play at the jog's rate; slow backing off plays the walk
in reverse. All three are built from the jog by `assets-src/custom/anim_hd_clips.py`, which also poses
`HD_Backstab` (grab, draw back, the thrust at `backstabHit`, twist, yank; 1.3 s = `backstabTime`),
`HD_Backstabbed` (the victim arched by the blow, down on one knee, up again; 1.9 s) and `HD_Drink` (the flask from
the belt to the mouth with the shield turned aside, the heal at `flaskHealAt`; 1.1 s = `flaskTime`). While the
hero drinks, `prop_hand_flask` rides its left hand. The parry is ours too: `HD_Parry` (swept across during the window),
`HD_Parry_Hit` (the blow met: `PlayerAction::ParrySuccess`), their `_Blade` versions for weapons that parry without a shield,
and `HD_Parried` on the creature. While moving, `HD_Carry_Low` / `_Shoulder` / `_Pole` / `_Dual` / `_Staff` (by weapon:
`carryClip` in `AppWorld.cpp`) go on the arms alone (`Actor::playArms`), so no weapon crosses the head;
`tools/blender/pose_tools.py` poses them by where the hand is and where the blade points. `HD_POSE=clip:seconds+carry`
shows one over another clip. `HD_POSE=clip:seconds` (+ `HD_POSE_YAW=degrees`) freezes
the inventory preview at that moment of a clip, with the real gear, to check a pose. To add a clip,
put it in `assets/anim/` (or author an `HD_` clip) and choose it in `AppAnimation.cpp`.
