"""Hollow Descent's own animation clips on the Quaternius universal rig (assets/anim/hd_clips.glb).

    blender -b --python assets-src/custom/anim_hd_clips.py [-- assets/anim/hd_clips.glb]

Clips are posed from a UAL pose plus rotations about world axes (Blender: front = -Y, up = +Z, the character's
left = +X) and keyed at a few times. The file holds the rig, a one-triangle anchor mesh (the exporter writes a
skin only for a skinned mesh) and the clips; the game retargets them by joint name like the UAL clips.

  HD_Parry  0.60 s  With a shield: drawn in, then swept across and out with the whole chest (the rules' window is
                    0.05 to 0.25 s). HD_Parry_Hit 0.50 s: the blow met, the shield thrown up, the weapon drawn back.
  HD_Parry_Blade / HD_Parry_Blade_Hit  The same with the weapon alone (daggers, claws, rapier).
  HD_Parried  1.60 s  The parried creature: its arm flung back, then reeling, open to the riposte.
  HD_<swing>, HD_2H_<swing>, HD_Dual<swing>, HD_Fist<swing>  1 s  The hero's blows (anim_swings.py).
  HD_Carry_Low / _Shoulder / _Pole / _Dual / _Staff  1 s loops: the arms that carry each kind of weapon on the move,
                    clear of the head. Only the arms are used, over the walk, jog or sprint.
  HD_Strafe_L / HD_Strafe_R  The jog's cycle with the hips turned 70 degrees toward the side it runs to and the
                    chest turned back to face forward (spread over the three spine bones): the legs run sideways,
                    the eyes stay on the target. Same length and ground speed as Jog_Fwd_Loop.
  HD_Backpedal      The jog's cycle played backwards in time, the chest leaning back instead of forward: running
                    backwards while facing the target. Same length and ground speed as Jog_Fwd_Loop.
  HD_Backstab  1.30 s  The off hand grabs, the weapon arm draws back, drives in level at 0.55 s, twists, yanks out
                    (PlayerRules::backstabTime / backstabHit).
  HD_Backstabbed 1.90 s  The victim: seized, arched by the blow at 0.55 s, down on one knee (Fixing_Kneeling at
                    1 s), held, up again (backstabTime + backstabGetUp).
  HD_Drink  1.10 s  The left hand takes the flask from the belt and brings it to the mouth, the forearm turned out
                    so the shield clears the face, the head tips back (the heal at 0.6 s), then it goes back.
Check a clip on the hero with its real gear: HD_SCREEN=8 HD_POSE=HD_Drink:0.6 HD_POSE_YAW=-90 (the inventory
preview, frozen at that moment).
"""
import math
import os
import sys

import bpy
from mathutils import Quaternion, Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
sys.path.append(os.path.join(ROOT, "tools", "blender"))
sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from pose_tools import Poser  # noqa: E402
import anim_swings  # noqa: E402
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = os.path.join(ROOT, args[0]) if args else os.path.join(ROOT, "assets", "anim", "hd_clips.glb")
FPS = 24

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=os.path.join(ROOT, "assets", "anim", "ual2.gltf"), bone_heuristic="BLENDER")
arm = bpy.data.objects["Armature"]
for o in list(bpy.data.objects):
    if o is not arm:
        bpy.data.objects.remove(o, do_unlink=True)
# The jog lives in the other file: import it too, keep its actions (they drive bones by name), drop its objects
bpy.ops.import_scene.gltf(filepath=os.path.join(ROOT, "assets", "anim", "ual1.gltf"), bone_heuristic="BLENDER")
for o in list(bpy.data.objects):
    if o is not arm:
        bpy.data.objects.remove(o, do_unlink=True)
scene = bpy.context.scene
scene.render.fps = FPS
bones = arm.pose.bones


def sample(action_name, frame):
    """Local rotations and the pelvis location of a UAL action at a frame."""
    arm.animation_data.action = bpy.data.actions[action_name]
    try:
        arm.animation_data.action_slot = bpy.data.actions[action_name].slots[0]
    except (AttributeError, IndexError):
        pass
    scene.frame_set(frame)
    pose = {pb.name: pb.rotation_quaternion.copy() for pb in bones}
    return pose, bones["pelvis"].location.copy()


def apply(pose, pelvis):
    for pb in bones:
        pb.rotation_mode = "QUATERNION"
        pb.rotation_quaternion = pose[pb.name]
    bones["pelvis"].location = pelvis
    bpy.context.view_layer.update()


def turn(bone, axis, degrees):
    """Rotates a bone about a world axis through its current pose (children follow)."""
    pb = bones[bone]
    local = (arm.matrix_world @ pb.matrix).to_3x3().normalized().inverted() @ Vector(axis)
    pb.rotation_quaternion = pb.rotation_quaternion @ Quaternion(local.normalized(), math.radians(degrees))
    bpy.context.view_layer.update()


def make_clip(name, keys):
    """keys: [(seconds, base pose, pelvis, [(bone, axis, degrees), ...])] keyed in order."""
    action = bpy.data.actions.new(name)
    arm.animation_data.action = action
    for seconds, pose, pelvis, turns in keys:
        apply(pose, pelvis)
        for bone, axis, degrees in turns:
            turn(bone, axis, degrees)
        frame = seconds * FPS
        for pb in bones:
            pb.keyframe_insert("rotation_quaternion", frame=frame)
        bones["pelvis"].keyframe_insert("location", frame=frame)
    return action


Z, X, Y = (0, 0, 1), (1, 0, 0), (0, 1, 0)
guard, guard_pelvis = sample("Idle_Shield_Loop", 0)
poser = Poser(arm)


def make_posed(name, keys):
    """keys: [(seconds, base pose, pelvis, pose function or None)]: like make_clip, posed with a Poser."""
    action = bpy.data.actions.new(name)
    arm.animation_data.action = action
    last = {}
    for seconds, pose, pelvis, posing in keys:
        apply(pose, pelvis)
        if posing:
            posing()
        for pb in bones:
            if pb.name in last:  # The same turn either way round: stay on the last key's side
                pb.rotation_quaternion.make_compatible(last[pb.name])
            last[pb.name] = pb.rotation_quaternion.copy()
            pb.keyframe_insert("rotation_quaternion", frame=seconds * FPS)
        bones["pelvis"].keyframe_insert("location", frame=seconds * FPS)
    return action


def turns(*steps):
    for bone, axis, degrees in steps:
        turn(bone, axis, degrees)


# --- The parry -----------------------------------------------------------------------------------------------
# With a shield: it drops in and back (the wind-up), then swings across and out, the whole chest behind it, and
# stays open. The window is 0.05 to 0.25 s (PlayerRules::parryStart / parryWindow): the arm is moving all along
def shield_coil():
    turns(("spine_01", Z, -10), ("spine_02", Z, -14), ("spine_03", Z, -12), ("spine_03", X, 8), ("Head", Z, 26))
    poser.reach("l", (0.02, -0.30, 1.12), (0.60, -0.25, 0.95))


def shield_sweep():
    turns(("spine_01", Z, 12), ("spine_02", Z, 18), ("spine_03", Z, 16), ("spine_03", X, -4), ("Head", Z, -32))
    poser.reach("l", (0.50, -0.42, 1.42), (0.70, 0.10, 1.05))


def shield_open():
    turns(("spine_01", Z, 14), ("spine_02", Z, 20), ("spine_03", Z, 18), ("Head", Z, -36))
    poser.reach("l", (0.62, -0.24, 1.38), (0.75, 0.25, 1.05))


# The blow met: thrown up and out by the shock, the weight on the back foot, and the weapon already drawn back
# for the riposte
def shield_shock():
    turns(("spine_01", Z, 14), ("spine_01", X, -8), ("spine_02", Z, 22), ("spine_03", Z, 20), ("spine_03", X, -10),
          ("Head", Z, -40))
    poser.reach("l", (0.66, -0.16, 1.66), (0.80, 0.20, 1.20))
    poser.reach("r", (-0.44, 0.10, 1.00), (-0.60, 0.60, 1.10))
    poser.aim("r", (-0.15, -0.95, 0.10))


def shield_settle():
    turns(("spine_01", Z, 6), ("spine_02", Z, 10), ("spine_03", Z, 8), ("Head", Z, -18))
    poser.reach("l", (0.48, -0.34, 1.26), (0.70, 0.15, 1.00))
    poser.reach("r", (-0.42, 0.02, 1.02), (-0.60, 0.60, 1.10))
    poser.aim("r", (-0.05, -0.98, 0.15))


make_posed("HD_Parry", [(0.0, guard, guard_pelvis, None), (0.05, guard, guard_pelvis, shield_coil),
                        (0.15, guard, guard_pelvis, shield_sweep), (0.26, guard, guard_pelvis, shield_open),
                        (0.36, guard, guard_pelvis, shield_open), (0.60, guard, guard_pelvis, None)])
make_posed("HD_Parry_Hit", [(0.0, guard, guard_pelvis, shield_sweep), (0.06, guard, guard_pelvis, shield_shock),
                            (0.20, guard, guard_pelvis, shield_shock), (0.38, guard, guard_pelvis, shield_settle),
                            (0.50, guard, guard_pelvis, None)])

# With the weapon alone (daggers, claws, rapier): the blade beats the blow aside, from low left to high right
ready, ready_pelvis = sample("Sword_Idle", 0)


def blade_coil():
    turns(("spine_02", Z, 16), ("spine_03", Z, 14), ("Head", Z, -24))
    poser.reach("r", (0.10, -0.34, 1.08), (-0.45, -0.20, 0.85))
    poser.aim("r", (0.70, -0.45, 0.35))


def blade_sweep():
    turns(("spine_02", Z, -14), ("spine_03", Z, -14), ("Head", Z, 22))
    poser.reach("r", (-0.44, -0.40, 1.42), (-0.75, 0.10, 1.05))
    poser.aim("r", (0.35, -0.50, 0.80))


def blade_shock():
    turns(("spine_01", X, -8), ("spine_02", Z, -18), ("spine_03", Z, -18), ("spine_03", X, -8), ("Head", Z, 30))
    poser.reach("r", (-0.58, -0.18, 1.62), (-0.80, 0.25, 1.15))
    poser.aim("r", (-0.35, -0.25, 0.90))
    poser.reach("l", (0.40, -0.30, 1.05), (0.65, 0.20, 0.95))


make_posed("HD_Parry_Blade", [(0.0, ready, ready_pelvis, None), (0.05, ready, ready_pelvis, blade_coil),
                              (0.15, ready, ready_pelvis, blade_sweep), (0.34, ready, ready_pelvis, blade_sweep),
                              (0.60, ready, ready_pelvis, None)])
make_posed("HD_Parry_Blade_Hit", [(0.0, ready, ready_pelvis, blade_sweep), (0.06, ready, ready_pelvis, blade_shock),
                                  (0.22, ready, ready_pelvis, blade_shock), (0.50, ready, ready_pelvis, None)])


# The parried creature: its arm thrown up and back, the chest wide open, then it sags, reeling, until it recovers
def flung():
    turns(("spine_01", X, -16), ("spine_02", X, -14), ("spine_02", Z, -22), ("spine_03", X, -12), ("Head", X, -20))
    poser.reach("r", (-0.55, 0.30, 1.75), (-0.80, 0.40, 1.30))
    poser.reach("l", (0.62, 0.05, 1.30), (0.70, 0.50, 1.10))


def reeling(sway):
    def pose():
        turns(("spine_01", X, 10), ("spine_02", X, 12), ("spine_02", Y, sway), ("spine_03", X, 10), ("Head", X, 18),
              ("Head", Y, sway))
        poser.reach("r", (-0.42, -0.12, 0.78), (-0.65, 0.40, 1.00))
        poser.reach("l", (0.42, -0.10, 0.80), (0.65, 0.40, 1.00))
    return pose


_stand, _stand_pelvis = sample("Idle_Loop", 0)
_low = _stand_pelvis.copy()
make_posed("HD_Parried", [(0.0, _stand, _low, None), (0.08, _stand, _low, flung), (0.30, _stand, _low, flung),
                          (0.60, _stand, _low, reeling(6)), (0.95, _stand, _low, reeling(-6)),
                          (1.30, _stand, _low, reeling(4)), (1.60, _stand, _low, None)])


# --- Carrying a weapon on the move -----------------------------------------------------------------------------
# Only the arms of these are used, over the legs and chest of the walk, jog or sprint (Actor::playArms). Each keeps
# the weapon clear of the head whatever its length; `sway` moves it a little with the steps
def carry(name, pose, reaches):
    apply(ready, ready_pelvis)
    keys = []
    for i, sway in enumerate((0.0, 1.0, 0.0, -1.0, 0.0)):
        keys.append((i * 0.25, _stand, _stand_pelvis, lambda s=sway: pose(s)))
    make_posed(name, keys)
    apply(_stand, _stand_pelvis)
    pose(0.0)
    for side, length, back in reaches:
        print(f"[hd_clips] {name} {side}: head clearance {poser.clearance(side, length, back):.2f} m")


def carry_low(s):  # One hand: at the hip, the blade trailing behind
    poser.reach("r", (-0.42, 0.06 + 0.03 * s, 0.92), (-0.62, 0.60, 1.10))
    poser.aim("r", (-0.30, 0.85, -0.38 + 0.04 * s))


def carry_shoulder(s):  # Great weapons: on the shoulder, the head of the weapon behind
    poser.reach("r", (-0.36, -0.26, 1.20 + 0.02 * s), (-0.62, 0.05, 0.85))
    poser.aim("r", (-0.22, 0.80, 0.52 + 0.03 * s))


def carry_pole(s):  # Spears and halberds: level at the side, the point ahead
    poser.reach("r", (-0.42, 0.02, 0.90 + 0.02 * s), (-0.62, 0.60, 1.10))
    poser.aim("r", (-0.10, -0.96, 0.16 + 0.03 * s))


def carry_dual(s):  # A blade in each hand, both trailing
    carry_low(s)
    poser.reach("l", (0.42, 0.06 - 0.03 * s, 0.92), (0.62, 0.60, 1.10))
    poser.aim("l", (0.30, 0.85, -0.38 - 0.04 * s))


def carry_staff(s):  # Upright, well out to the side
    poser.reach("r", (-0.46, -0.20 + 0.02 * s, 1.02), (-0.66, 0.40, 0.95))
    poser.aim("r", (-0.28, -0.22 + 0.03 * s, 0.93))


carry("HD_Carry_Low", carry_low, [("r", 1.3, 0.3)])
carry("HD_Carry_Shoulder", carry_shoulder, [("r", 1.8, 0.5)])
carry("HD_Carry_Pole", carry_pole, [("r", 2.0, 1.0)])
carry("HD_Carry_Dual", carry_dual, [("r", 0.8, 0.2), ("l", 0.8, 0.2)])
carry("HD_Carry_Staff", carry_staff, [("r", 1.4, 1.0)])

# --- The blows: anim_swings.py ---
anim_swings.build(make_posed, poser, _stand, _stand_pelvis)

# Locomotion while facing a target, built frame by frame from the jog
jog = bpy.data.actions["Jog_Fwd_Loop"]
first, last = int(jog.frame_range[0]), int(jog.frame_range[1])
jog_frames = [sample("Jog_Fwd_Loop", f) for f in range(first, last + 1)]
cycle = (last - first) / FPS  # Seconds; the last frame equals the first (a loop)


def from_jog(name, turns, backwards=False):
    keys = []
    for i, (pose, pelvis) in enumerate(jog_frames):
        source = jog_frames[len(jog_frames) - 1 - i] if backwards else (pose, pelvis)
        keys.append((i / FPS, source[0], source[1], turns))
    make_clip(name, keys)


def strafe(side):  # +1 = to the character's left (+X in Blender), -1 = right
    hips = 70 * side
    return [("pelvis", Z, hips), ("spine_01", Z, -hips * 0.35), ("spine_02", Z, -hips * 0.35),
            ("spine_03", Z, -hips * 0.3)]


from_jog("HD_Strafe_L", strafe(+1))
from_jog("HD_Strafe_R", strafe(-1))
# The jog leans forward; backwards it should lean back a little (X: the character's left axis, + tips it back)
from_jog("HD_Backpedal", [("spine_01", X, -14), ("spine_02", X, -6), ("Head", X, 8)], backwards=True)
print("[hd_clips] jog cycle", cycle, "s,", len(jog_frames), "frames")

# The backstab: the off hand grabs the shoulder, the weapon arm draws back, drives in at 0.55 s (the blow,
# PlayerRules::backstabHit), twists, and yanks out with a shove; 1.3 s in all (backstabTime). On the sword idle.
idle, idle_pelvis = sample("Sword_Idle", 0)
reach = [("spine_02", Z, -14), ("spine_03", Z, -8), ("upperarm_l", X, -30), ("lowerarm_l", X, -30),
         ("upperarm_r", X, 35), ("lowerarm_r", X, -70), ("hand_r", X, 60)]
drive = [("spine_02", Z, 16), ("spine_03", Z, 8), ("spine_03", X, 14), ("upperarm_l", X, -12), ("lowerarm_l", X, -30),
         ("upperarm_r", X, -85), ("lowerarm_r", X, 40), ("hand_r", X, 55), ("hand_r", Y, 35), ("Head", X, 8)]
twist = drive + [("hand_r", Y, 45), ("spine_03", X, 6)]
yank = [("spine_02", Z, -12), ("spine_03", X, -4), ("upperarm_l", X, -45), ("lowerarm_l", X, 5),
        ("upperarm_r", X, 25), ("lowerarm_r", X, -50), ("hand_r", X, 45)]
make_clip("HD_Backstab", [(0.0, idle, idle_pelvis, []), (0.22, idle, idle_pelvis, reach),
                          (0.42, idle, idle_pelvis, [(b, a, d * 1.15) for b, a, d in reach]),
                          (0.55, idle, idle_pelvis, drive), (0.80, idle, idle_pelvis, twist),
                          (1.02, idle, idle_pelvis, yank), (1.30, idle, idle_pelvis, [])])

# The victim: seized, arched by the blow at 0.55 s, slumps to its knees, held, gets up by 1.9 s (backstabTime +
# backstabGetUp). On the plain idle and the kneel.
stand, stand_pelvis = sample("Idle_Loop", 0)
kneel, kneel_pelvis = sample("Fixing_Kneeling", 24)  # 1 s in: down on one knee
seized = [("spine_02", X, -8), ("Head", X, -12), ("upperarm_l", X, -15), ("upperarm_r", X, -15)]
arched = [("spine_01", X, -18), ("spine_02", X, -18), ("spine_03", X, -14), ("Head", X, -28),
          ("upperarm_l", Y, 35), ("upperarm_r", Y, -35), ("lowerarm_l", X, -40), ("lowerarm_r", X, -40)]
slump = [("spine_02", X, 6), ("Head", X, 15)]
make_clip("HD_Backstabbed", [(0.0, stand, stand_pelvis, []), (0.25, stand, stand_pelvis, seized),
                             (0.55, stand, stand_pelvis, arched), (0.72, stand, stand_pelvis, arched),
                             (1.00, kneel, kneel_pelvis, slump), (1.35, kneel, kneel_pelvis, slump),
                             (1.90, stand, stand_pelvis, [])])

# The flask: the left hand takes it from the belt, brings it up, the head tips back to drink (the heal at
# 0.6 s, PlayerRules::flaskHealAt), then it goes back; 1.1 s (flaskTime). Upper body only while walking.
take = [("upperarm_l", X, 18), ("lowerarm_l", X, -45), ("spine_02", Z, 8), ("Head", X, 18)]
# The forearm turns out so the shield on its back swings aside, clear of the face
lift = [("upperarm_l", X, -45), ("upperarm_l", Y, -25), ("lowerarm_l", X, -110), ("lowerarm_l", Z, 70),
        ("hand_l", X, -20), ("Head", X, 4)]
sip = [("upperarm_l", X, -52), ("upperarm_l", Y, -30), ("lowerarm_l", X, -125), ("lowerarm_l", Z, 80),
       ("hand_l", X, -35), ("spine_03", X, -10), ("Head", X, -30)]
lower = [("upperarm_l", X, -15), ("lowerarm_l", X, -80), ("Head", X, 5)]
make_clip("HD_Drink", [(0.0, idle, idle_pelvis, []), (0.20, idle, idle_pelvis, take),
                       (0.40, idle, idle_pelvis, lift), (0.55, idle, idle_pelvis, sip),
                       (0.78, idle, idle_pelvis, [(b, a, d * 1.08) for b, a, d in sip]),
                       (0.95, idle, idle_pelvis, lower), (1.10, idle, idle_pelvis, [])])

# Only our clips go into the file
for a in list(bpy.data.actions):
    if not a.name.startswith("HD_"):
        bpy.data.actions.remove(a)
arm.animation_data.action = None
for pb in bones:
    pb.rotation_quaternion = (1, 0, 0, 0)
    pb.location = (0, 0, 0)
# The anchor: one tiny triangle on the pelvis, so the exporter writes the skin
mesh = bpy.data.meshes.new("HD_Anchor")
mesh.from_pydata([(0, 0, 0.9), (0.01, 0, 0.9), (0, 0, 0.91)], [], [(0, 1, 2)])
anchor = bpy.data.objects.new("HD_Anchor", mesh)
scene.collection.objects.link(anchor)
anchor.parent = arm
anchor.vertex_groups.new(name="pelvis").add([0, 1, 2], 1.0, "REPLACE")
anchor.modifiers.new("Armature", "ARMATURE").object = arm
for track in list(arm.animation_data.nla_tracks):
    arm.animation_data.nla_tracks.remove(track)

bpy.ops.object.select_all(action="DESELECT")
arm.select_set(True)
anchor.select_set(True)
os.makedirs(os.path.dirname(OUT), exist_ok=True)
bpy.ops.export_scene.gltf(filepath=OUT, export_format="GLB", use_selection=True, export_yup=True,
                          export_skins=True, export_animations=True, export_animation_mode="ACTIONS",
                          export_cameras=False, export_lights=False, export_materials="NONE")
print("[hd_clips]", OUT, [a.name for a in bpy.data.actions])
