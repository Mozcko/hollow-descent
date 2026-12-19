"""Skinning helper for Hollow Descent character pieces (bodies, armour, clothes, heads, hair).

Use it from a model script run by `blender -b --python`, after building the parts with hd_build:

    import rig_helper as rig
    arm = rig.load_rig()                      # the universal humanoid skeleton (never edit its bones)
    helm = hb.Part("armor_plate_helm") ... .object()
    rig.skin(helm, arm, rigid="Head")         # every vertex follows one bone
    greaves = ... .object()
    rig.skin(greaves, arm, bones=["thigh_l", "calf_l", "foot_l", "thigh_r", "calf_r", "foot_r"])
    rig.export(OUT_GLB, [helm, greaves], arm)

Bone names (universal humanoid rig): root, pelvis, spine_01, spine_02, spine_03, neck_01, Head,
clavicle_l/r, upperarm_l/r, lowerarm_l/r, hand_l/r, thigh_l/r, calf_l/r, foot_l/r, ball_l/r (+ fingers).
The character stands at the origin, feet on z = 0, facing -Y, about 1.8 m tall, in a T-pose.
Joint positions: run `dump_reference(path)` to list them.
"""

import json
import os
import sys

import bpy
from mathutils import Vector
from mathutils.geometry import intersect_point_line

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
BODY = os.path.join(ROOT, "tools", "blender", "universal_rig.glb")  # Standalone rig source (65 bones)
REFERENCE = os.path.join(ROOT, "assets", "game", "characters", "body_human_male.glb")

BODY_BONES = ["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "Head",
              "clavicle_l", "upperarm_l", "lowerarm_l", "hand_l",
              "clavicle_r", "upperarm_r", "lowerarm_r", "hand_r",
              "thigh_l", "calf_l", "foot_l", "ball_l",
              "thigh_r", "calf_r", "foot_r", "ball_r"]


def load_rig(keep_body=False):
    """Imports the universal rig (the same way the game's models were made) and returns the armature object.
    keep_body=True adds the game's base body (body_human_male) as a size reference (it is never exported)."""
    old = set(bpy.data.objects)  # Pieces already built stay untouched
    bpy.ops.import_scene.gltf(filepath=BODY, bone_heuristic="BLENDER")
    new = set(bpy.data.objects) - old
    arm = next(o for o in new if o.type == "ARMATURE")
    for o in new:
        if o.type == "MESH":
            bpy.data.objects.remove(o, do_unlink=True)
    if keep_body:
        # The game's own base body (assets/game/characters/body_human_male.glb), in its rest pose, as REFERENCE_*
        before = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=REFERENCE, bone_heuristic="BLENDER")
        for o in set(bpy.data.objects) - before:
            if o.type == "MESH":
                o.name = "REFERENCE_" + o.name
                mw = o.matrix_world.copy()
                o.parent = arm
                o.matrix_world = mw
                for m in list(o.modifiers):
                    if m.type == "ARMATURE":
                        m.object = arm
        for o in set(bpy.data.objects) - before:
            if o.type != "MESH":
                bpy.data.objects.remove(o, do_unlink=True)
    # The game plays its own clips: drop the imported actions
    if arm.animation_data:
        arm.animation_data.action = None
    for a in list(bpy.data.actions):
        bpy.data.actions.remove(a)
    return arm


def bone_segments(arm, names=None):
    """World-space (head, tail) of each deforming bone."""
    out = {}
    for b in arm.data.bones:
        if names is not None and b.name not in names:
            continue
        out[b.name] = (arm.matrix_world @ b.head_local, arm.matrix_world @ b.tail_local)
    return out


def _distance(p, seg):
    a, b = seg
    q, t = intersect_point_line(p, a, b)
    t = max(0.0, min(1.0, t))
    return (p - (a + (b - a) * t)).length


def skin(obj, arm, rigid=None, bones=None, blend=2, falloff=2.0):
    """Gives `obj` vertex weights and an Armature modifier.
    rigid="Head": every vertex follows that bone (helmets, hair, gauntlet plates, a pauldron).
    bones=[...]: each vertex follows its `blend` nearest bones of that list, by distance (tubes across joints).
    Without either, all the body bones are candidates."""
    if rigid is not None:
        groups = {rigid: [(v.index, 1.0) for v in obj.data.vertices]}
    else:
        segs = bone_segments(arm, bones or BODY_BONES)
        if not segs:
            raise ValueError(f"none of these bones exist: {bones}")
        groups = {}
        mw = obj.matrix_world
        for v in obj.data.vertices:
            p = mw @ v.co
            near = sorted((_distance(p, s), n) for n, s in segs.items())[:blend]
            ws = [1.0 / max(d, 1e-4) ** falloff for d, _ in near]
            total = sum(ws)
            kept = [(n, w / total) for (_, n), w in zip(near, ws) if w / total > 0.02]
            kept_total = sum(w for _, w in kept)
            for n, w in kept:
                groups.setdefault(n, []).append((v.index, w / kept_total))
    for name, items in groups.items():
        if arm.data.bones.get(name) is None:
            raise ValueError(f"no bone named {name!r} (see the list at the top of rig_helper.py)")
        vg = obj.vertex_groups.get(name) or obj.vertex_groups.new(name=name)
        for i, w in items:
            vg.add([i], w, "REPLACE")
    obj.parent = arm
    mod = obj.modifiers.new("Armature", "ARMATURE")
    mod.object = arm
    return obj


def export(path, objects, arm):
    """Exports the armature with the skinned pieces (no reference body, no animations)."""
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    for o in bpy.context.scene.objects:
        o.select_set(False)
    arm.select_set(True)
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_yup=True, use_selection=True,
                              export_skins=True, export_animations=False, export_apply=False)


def dump_reference(path):
    """Writes the rest-pose joint positions (metres, Blender axes: x right of the viewer... see 'axes')."""
    arm = load_rig()
    data = {"axes": "Blender: +Z up, the character faces -Y; _l bones are at +X (the character's left)",
            "bones": {n: {"head": [round(c, 3) for c in h], "tail": [round(c, 3) for c in t]}
                      for n, (h, t) in bone_segments(arm, BODY_BONES).items()}}
    with open(path, "w") as fh:
        json.dump(data, fh, indent=1)
    print("wrote", path)


if __name__ == "__main__" and "--dump" in sys.argv:
    dump_reference(sys.argv[sys.argv.index("--dump") + 1])
