#!/usr/bin/env python3
"""Checks that a character model can play the shared animations (assets/anim, the Quaternius universal rig).

    python3 tools/check_rig.py assets/game/characters/chr_knight.glb

The game plays each clip on the model by joint name, as rotations relative to the rest pose, so the model's skeleton
must keep the rig's joint names; rest rotations may differ a little (other proportions) but not by much (a bone turned
in edit mode or a re-import with another bone heuristic). Exit code 1 on problems.
"""
import json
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


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    reference = joints(load(os.path.join(ROOT, "assets", "anim", "ual1.gltf")))
    model = joints(load(sys.argv[1]))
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
    print(f"{len(model)} joints, {len(missing)} missing ({len(missing) - len(core)} finger/leaf joints, allowed)")
    for p in problems:
        print("FAIL:", p)
    if not problems:
        print("OK: the shared animations will play on this model")
    return 1 if problems else 0


sys.exit(main())
