"""Hollow Descent's own animation clips on the Quaternius universal rig (assets/anim/hd_clips.glb).

    blender -b --python assets-src/custom/anim_hd_clips.py [-- assets/anim/hd_clips.glb]

Clips are posed from a UAL pose plus rotations about world axes (Blender: front = -Y, up = +Z, the character's
left = +X) and keyed at a few times. The file holds the rig, a one-triangle anchor mesh (the exporter writes a
skin only for a skinned mesh) and the clips; the game retargets them by joint name like the UAL clips.

  HD_Parry  0.60 s  From the shield guard, a short inward feint, then the left forearm sweeps out and forward
                    with a twist of the chest (the deflection at 0.18 s), held, then back to the guard. Also the
                    rogue's bare-handed parry.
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
feint = [("spine_03", Z, -8), ("upperarm_l", Z, -10), ("lowerarm_l", Z, -12)]
deflect = [("spine_02", Z, 10), ("spine_03", Z, 14), ("upperarm_l", Z, 18), ("upperarm_l", X, -28),
           ("lowerarm_l", Z, 46), ("hand_l", Y, -20), ("Head", Z, -10)]
hold = [(b, a, d * 0.92) for b, a, d in deflect]
make_clip("HD_Parry", [(0.0, guard, guard_pelvis, []), (0.06, guard, guard_pelvis, feint),
                               (0.18, guard, guard_pelvis, deflect), (0.30, guard, guard_pelvis, hold),
                               (0.60, guard, guard_pelvis, [])])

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
