#!/usr/bin/env python3
"""Checks that a character model can play the shared animations (assets/anim) and matches the universal rig.

    python3 tools/check_rig.py assets/game/characters/body_human_male.glb
    python3 tools/check_rig.py --ref tools/blender/universal_rig.glb assets/game/characters/armor_plate_cuirass.glb

The game plays each clip on the model by joint name, as rotations relative to the rest pose, so the model's skeleton
must keep the rig's joint names; rest rotations may differ a little (other proportions) but not by much (a bone turned
in edit mode or a re-import with another bone heuristic). With --ref, rest joint translations are also verified
against the reference rig (tolerance 5 mm). Exit code 1 on problems.
"""
import json
import math
import os
import struct
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))


def load(path):
    with open(path, "rb") as fh:
        data = fh.read()
    if data[:4] == b"glTF":
        length = struct.unpack("<I", data[12:16])[0]
        return json.loads(data[20:20 + length])
    return json.loads(data)


def joints(doc):
    if not doc.get("skins"):
        return {}
    out = {}
    for index in doc["skins"][0]["joints"]:
        node = doc["nodes"][index]
        out[node["name"]] = node.get("rotation", [0.0, 0.0, 0.0, 1.0])
    return out


def joint_translations(doc):
    if not doc.get("skins"):
        return {}
    out = {}
    for index in doc["skins"][0]["joints"]:
        node = doc["nodes"][index]
        out[node["name"]] = node.get("translation", [0.0, 0.0, 0.0])
    return out


def main():
    args = sys.argv[1:]
    ref_path = None
    if len(args) == 3 and args[0] == "--ref":
        ref_path = args[1]
        model_path = args[2]
    elif len(args) == 1:
        model_path = args[0]
    else:
        sys.exit(__doc__)

    reference = joints(load(os.path.join(ROOT, "assets", "anim", "ual1.gltf")))
    model_doc = load(model_path)
    model = joints(model_doc)
    if not model:
        print("FAIL: no skin (the mesh must be parented to the armature with weights)")
        return 1
    problems = []
    missing = [n for n in reference if n not in model]
    core = [n for n in missing if not any(f in n for f in ("index", "middle", "ring", "pinky", "thumb", "leaf"))]
    if core:
        problems.append(f"missing joints: {', '.join(core)}")
    extra = [n for n in model if n not in reference]
    if extra:
        problems.append(f"joints the animations don't know (renamed or new): {', '.join(extra[:10])}")
    for name, q in model.items():
        if name not in reference:
            continue
        r = reference[name]
        dot = abs(sum(a * b for a, b in zip(q, r)))
        if dot < 0.92:
            problems.append(f"{name}: rest rotation is far from the rig's (|dot| {dot:.3f}) - re-import with "
                            "'Bone Dir: Blender (best for re-importing)' and don't rotate bones in edit mode")
    if ref_path is not None:
        ref_tr = joint_translations(load(ref_path))
        mod_tr = joint_translations(model_doc)
        for name, t in mod_tr.items():
            if name not in ref_tr:
                continue
            rt = ref_tr[name]
            dist = math.sqrt(sum((a - b) ** 2 for a, b in zip(t, rt)))
            if dist > 0.005:
                problems.append(f"{name}: rest translation differs from {ref_path} by {dist:.4f} m")
    print(f"{len(model)} joints, {len(missing)} missing ({len(missing) - len(core)} finger/leaf joints, allowed)")
    for p in problems:
        print("FAIL:", p)
    if not problems:
        print("OK: the shared animations will play on this model")
    return 1 if problems else 0


sys.exit(main())
