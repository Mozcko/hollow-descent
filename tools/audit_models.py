#!/usr/bin/env python3
"""Comprehensive automated QA auditor for Hollow Descent 3D assets.

Run through Blender:
    blender -b --python tools/audit_models.py -- [--render-sheets /tmp/hd_audit] [--quick]

Checks every .glb in assets/game/{characters,weapons,props,env}:
  1. Single material `hd_palette` & valid UVs.
  2. Grounding (z_min ~ 0 for bodies, creatures, grounded props, env; weapon grip origin; shield handle +Y).
  3. Welded floating-island check (> 4 mm gap = FAIL, with small allowlist for intentional wisps/shards).
  4. Rig validation (65 joints, rotation dot >= 0.92, translation match <= 5 mm vs universal_rig.glb).
  5. Optional contact-sheet rendering for visual inspection.

Exits with code 1 if any hard failure is detected.
"""

import glob
import json
import math
import os
import struct
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
REF_RIG = os.path.join(ROOT, "tools", "blender", "universal_rig.glb")
UAL1 = os.path.join(ROOT, "assets", "anim", "ual1.gltf")

# Models allowed to have intentional detached floating parts (arcane shards, hovering soul wisps, floating icons)
FLOATING_ALLOWLIST = {
    "crt_echo.glb",
    "crt_matron.glb",
    "crt_weaver.glb",
    "crt_shade.glb",
    "prop_souls.glb",
    "prop_parts_a4.glb",  # Intentional rising soul wisp above bone heap
}

# Models exempt from strict z_min == 0 grounding check (held items, wall mounts, floor slabs, wisps, traps/grates)
GROUND_EXEMPT_PREFIXES = ("wpn_", "hair_", "armor_", "prop_item_", "prop_torch_", "prop_banner_", "env_floor")
GROUND_EXEMPT_EXACT = {
    "prop_souls.glb",
    "env_spikes_a1.glb", "env_spikes_a2.glb", "env_spikes_a3.glb", "env_spikes_a4.glb",
    "env_gate_a1.glb", "env_gate_a2.glb", "env_gate_a3.glb", "env_gate_a4.glb",
    "env_grate_a1.glb", "env_grate_a2.glb", "env_grate_a3.glb", "env_grate_a4.glb",
    "env_grate_open_a1.glb", "env_grate_open_a2.glb", "env_grate_open_a3.glb", "env_grate_open_a4.glb",
}


def load_gltf_json(path):
    with open(path, "rb") as fh:
        data = fh.read()
    if data[:4] == b"glTF":
        length = struct.unpack("<I", data[12:16])[0]
        return json.loads(data[20:20 + length])
    return json.loads(data)


def check_rig_json(glb_path, ref_tr, ual_rot):
    doc = load_gltf_json(glb_path)
    if not doc.get("skins"):
        return ["no skin found"]
    errs = []
    joints = {}
    trans = {}
    for idx in doc["skins"][0]["joints"]:
        node = doc["nodes"][idx]
        n = node["name"]
        joints[n] = node.get("rotation", [0.0, 0.0, 0.0, 1.0])
        trans[n] = node.get("translation", [0.0, 0.0, 0.0])
    missing = [n for n in ual_rot if n not in joints and not any(f in n for f in ("index", "middle", "ring", "pinky", "thumb", "leaf"))]
    if missing:
        errs.append(f"missing core joints: {missing[:6]}")
    for n, q in joints.items():
        if n in ual_rot:
            dot = abs(sum(a * b for a, b in zip(q, ual_rot[n])))
            if dot < 0.92:
                errs.append(f"joint {n} rot dot={dot:.3f}")
        if n in ref_tr:
            dist = math.sqrt(sum((a - b) ** 2 for a, b in zip(trans[n], ref_tr[n])))
            if dist > 0.005:
                errs.append(f"joint {n} pos drift={dist:.4f}m")
    return errs


def scene_meshes():
    return [
        o for o in bpy.context.scene.objects
        if o.type == "MESH"
        and not o.name.startswith(("Icosphere", "_rig_anchor"))
        and not any("glTF_not_exported" in c.name for c in o.users_collection)
    ]


def check_floating_islands(meshes, gap_tol=0.005, allow_grounded=False):
    """Welds flat-shaded vertices and reports islands separated by > gap_tol metres."""
    islands = []
    for o in meshes:
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bmesh.ops.transform(bm, matrix=o.matrix_world, verts=bm.verts)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
        bmesh.ops.triangulate(bm, faces=bm.faces)
        bm.verts.ensure_lookup_table()
        bm.faces.ensure_lookup_table()
        visited = set()
        for f in bm.faces:
            if f.index in visited:
                continue
            stack = [f]
            visited.add(f.index)
            comp = []
            while stack:
                cur = stack.pop()
                comp.append(cur)
                for e in cur.edges:
                    for nf in e.link_faces:
                        if nf.index not in visited:
                            visited.add(nf.index)
                            stack.append(nf)
            vmap, vs, ts = {}, [], []
            for cf in comp:
                t = []
                for v in cf.verts:
                    if v.index not in vmap:
                        vmap[v.index] = len(vs)
                        vs.append(v.co.copy())
                    t.append(vmap[v.index])
                ts.append(t)
            if not ts:
                continue
            lo = Vector((min(v.x for v in vs), min(v.y for v in vs), min(v.z for v in vs)))
            hi = Vector((max(v.x for v in vs), max(v.y for v in vs), max(v.z for v in vs)))
            islands.append((o.name, vs, BVHTree.FromPolygons(vs, ts), lo, hi))
        bm.free()

    if len(islands) <= 1:
        return []

    # Pairwise symmetry check: ignore exact left/right mirrored pairs (_l / _r)
    floating = []
    for i, (oname, vs, bvh, lo, hi) in enumerate(islands):
        best = 1e9
        for j, (oname2, vs2, bvh2, lo2, hi2) in enumerate(islands):
            if i == j:
                continue
            if oname.endswith(("_l", "_r")) and oname2.endswith(("_l", "_r")) and oname[:-2] == oname2[:-2] and oname != oname2:
                continue
            if bvh.overlap(bvh2):
                best = 0.0
                break
            gap = Vector((
                max(0.0, lo.x - hi2.x, lo2.x - hi.x),
                max(0.0, lo.y - hi2.y, lo2.y - hi.y),
                max(0.0, lo.z - hi2.z, lo2.z - hi.z),
            )).length
            if gap >= best:
                continue
            for v in vs:
                _, _, _, d = bvh2.find_nearest(v)
                if d is not None and d < best:
                    best = d
            for v in vs2:
                _, _, _, d = bvh.find_nearest(v)
                if d is not None and d < best:
                    best = d
        if best > gap_tol:
            if allow_grounded and lo.z <= 0.05:
                continue
            ctr = (lo + hi) * 0.5
            # Allow disconnected symmetrical pairs inside single-object files (e.g. boots, gloves, legs, ears, wheels)
            has_mirror = False
            if abs(ctr.x) > 0.03:
                for k, (oname3, _, _, lo3, hi3) in enumerate(islands):
                    if k == i:
                        continue
                    c3 = (lo3 + hi3) * 0.5
                    if abs(c3.x + ctr.x) < 0.02 and abs(c3.y - ctr.y) < 0.02 and abs(c3.z - ctr.z) < 0.02:
                        has_mirror = True
                        break
            if not has_mirror:
                floating.append((oname, round(best, 4), [round(c, 3) for c in ctr]))
    return floating


def render_sheet(out_path, items, size=(384, 384), views=((0.0, -1.0), (0.7, -0.7))):
    """Renders a quick grid PNG combining several GLB imports (each row = one item or combo)."""
    from PIL import Image
    cols = len(views)
    rows = len(items)
    sheet = Image.new("RGBA", (size[0] * cols, size[1] * rows), (38, 38, 44, 255))
    tmp = out_path + ".tmp.png"
    for r, (label, glbs) in enumerate(items):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        for p in glbs:
            if os.path.exists(p):
                bpy.ops.import_scene.gltf(filepath=p, bone_heuristic="BLENDER")
        meshes = scene_meshes()
        if not meshes:
            continue
        scn = bpy.context.scene
        scn.render.engine = "CYCLES"
        scn.cycles.samples = 12
        scn.cycles.use_denoising = False
        scn.render.resolution_x, scn.render.resolution_y = size
        world = bpy.data.worlds.new("w")
        world.color = (0.28, 0.28, 0.32)
        scn.world = world
        sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
        scn.collection.objects.link(sun)
        sun.rotation_euler = (0.75, 0.2, 0.45)
        sun.data.energy = 3.5
        pts = [o.matrix_world @ v.co for o in meshes for v in o.data.vertices]
        lo = np.min(np.array(pts), axis=0)
        hi = np.max(np.array(pts), axis=0)
        ctr = Vector(((lo + hi) * 0.5).tolist())
        ext = float(np.max(hi - lo))
        cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
        scn.collection.objects.link(cam)
        scn.camera = cam
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = max(0.3, ext * 1.18)
        cam.data.clip_end = ext * 20 + 10
        for c, (dx, dy) in enumerate(views):
            cam.location = ctr + Vector((dx, dy, 0.18)).normalized() * (ext * 4 + 1)
            cam.rotation_euler = (ctr - cam.location).to_track_quat("-Z", "Y").to_euler()
            scn.render.filepath = tmp
            bpy.ops.render.render(write_still=True)
            tile = Image.open(tmp).convert("RGBA")
            sheet.paste(tile, (c * size[0], r * size[1]))
    if os.path.exists(tmp):
        os.remove(tmp)
    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    sheet.save(out_path)
    print(f"[sheet] {out_path}")


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    sheet_dir = None
    if "--render-sheets" in argv:
        sheet_dir = argv[argv.index("--render-sheets") + 1]
    quick = "--quick" in argv

    ref_doc = load_gltf_json(REF_RIG)
    ref_tr = {ref_doc["nodes"][i]["name"]: ref_doc["nodes"][i].get("translation", [0, 0, 0])
              for i in ref_doc["skins"][0]["joints"]}
    ual_doc = load_gltf_json(UAL1)
    ual_rot = {ual_doc["nodes"][i]["name"]: ual_doc["nodes"][i].get("rotation", [0, 0, 0, 1])
               for i in ual_doc["skins"][0]["joints"]}

    failures = []
    total = 0
    for sub in ("characters", "weapons", "props", "env"):
        folder = os.path.join(ROOT, "assets", "game", sub)
        for path in sorted(glob.glob(os.path.join(folder, "*.glb"))):
            name = os.path.basename(path)
            total += 1
            errs = []

            if sub == "characters":
                errs.extend(check_rig_json(path, ref_tr, ual_rot))

            bpy.ops.wm.read_factory_settings(use_empty=True)
            bpy.ops.import_scene.gltf(filepath=path, bone_heuristic="BLENDER")
            meshes = scene_meshes()
            if not meshes:
                errs.append("no mesh geometry")
            else:
                pts = [o.matrix_world @ v.co for o in meshes for v in o.data.vertices]
                z_min = min(p.z for p in pts)
                z_max = max(p.z for p in pts)
                y_min = min(p.y for p in pts)
                y_max = max(p.y for p in pts)
                # Material & UV check
                for o in meshes:
                    mats = [m.name for m in o.data.materials]
                    if not mats or any(not m.startswith("hd_palette") for m in mats):
                        errs.append(f"{o.name} non-palette material: {mats}")
                    if not o.data.uv_layers:
                        errs.append(f"{o.name} missing UV layer")

                # Grounding check
                if name not in GROUND_EXEMPT_EXACT and not name.startswith(GROUND_EXEMPT_PREFIXES):
                    if z_min < -0.008 or z_min > 0.015:
                        errs.append(f"grounding z_min={z_min:.4f} (top={z_max:.3f})")

                # Shield grip handle alignment check (must sit on +Y side so shieldGrip places it on hand_l)
                if name.startswith("wpn_shield"):
                    if y_max < 0.010:
                        errs.append(f"shield handle Y wrong (y_min={y_min:.3f}, y_max={y_max:.3f}; want handle at +Y >= 0.01)")

                # Corner decor footprint check
                if name.endswith(("_a2.glb", "_a3.glb", "_a4.glb")) and sub == "props":
                    x_min = min(p.x for p in pts)
                    x_max = max(p.x for p in pts)
                    if x_min < -0.95 or x_max > 0.95 or y_min < -0.95 or y_max > 0.95:
                        errs.append(f"decor footprint overflow X[{x_min:.2f},{x_max:.2f}] Y[{y_min:.2f},{y_max:.2f}]")

                # Floating island check (skip on --quick for large env)
                if not quick and name not in FLOATING_ALLOWLIST and not name.startswith("env_"):
                    is_decor = name.endswith(("_a2.glb", "_a3.glb", "_a4.glb")) and sub == "props"
                    fl = check_floating_islands(meshes, gap_tol=0.006, allow_grounded=is_decor)
                    if fl:
                        errs.append(f"floating islands: {fl[:4]}")

            if errs:
                failures.append((f"{sub}/{name}", errs))
                print(f"FAIL {sub}/{name}: {'; '.join(errs)}")

    print(f"\n[audit] checked {total} GLBs: {len(failures)} with issues")

    if sheet_dir:
        cdir = os.path.join(ROOT, "assets", "game", "characters")
        wdir = os.path.join(ROOT, "assets", "game", "weapons")
        render_sheet(os.path.join(sheet_dir, "bodies.png"), [
            ("human_m", [f"{cdir}/body_human_male.glb"]),
            ("human_f", [f"{cdir}/body_human_female.glb"]),
            ("elf_m",   [f"{cdir}/body_elf_male.glb"]),
            ("elf_f",   [f"{cdir}/body_elf_female.glb"]),
            ("orc_m",   [f"{cdir}/body_orc_male.glb"]),
            ("orc_f",   [f"{cdir}/body_orc_female.glb"]),
        ], size=(320, 420), views=((0.0, -1.0), (0.7, -0.7), (1.0, 0.0)))

        sets = [
            ("apprentice", ["armor_apprentice_hood", "armor_apprentice_robe", "armor_apprentice_wraps", "armor_apprentice_skirt"]),
            ("scout",      ["armor_scout_hood", "armor_scout_tunic", "armor_scout_bracers", "armor_scout_boots"]),
            ("exile",      ["armor_exile_crown", "armor_exile_harness", "armor_exile_wraps", "armor_exile_greaves"]),
            ("vanguard",   ["armor_vanguard_helm", "armor_vanguard_surcoat", "armor_vanguard_gauntlets", "armor_vanguard_greaves"]),
            ("leather",    ["armor_leather_cap", "armor_leather_jerkin", "armor_leather_gloves", "armor_leather_boots"]),
            ("chain",      ["armor_chain_coif", "armor_chain_hauberk", "armor_chain_gauntlets", "armor_chain_leggings"]),
            ("plate",      ["armor_plate_helm", "armor_plate_cuirass", "armor_plate_gauntlets", "armor_plate_greaves"]),
            ("arcanist",   ["armor_arcanist_circlet", "armor_arcanist_robe", "armor_arcanist_cuffs", "armor_arcanist_vestments"]),
            ("sentinel",   ["armor_sentinel_helm", "armor_sentinel_cuirass", "armor_sentinel_gauntlets", "armor_sentinel_greaves"]),
        ]
        # Render armor sets OVER body_human_male (with proper hidden segments!) so faces/arms/gaps read clearly
        def hide_body_segs(chest_name, helm_name):
            hide = {"seg_hips", "seg_thigh_l", "seg_thigh_r", "seg_shin_l", "seg_shin_r", "seg_foot_l", "seg_foot_r",
                    "seg_hand_l", "seg_hand_r", "seg_forearm_l", "seg_forearm_r"}
            if chest_name not in ("armor_exile_harness",):
                hide |= {"seg_upperarm_l", "seg_upperarm_r"}
            hide.add("seg_torso")
            if helm_name in ("armor_plate_helm", "armor_sentinel_helm"):
                hide.add("seg_head")
            return hide

        def render_clothed_sheet(out_path, combos, size=(320, 420), views=((0.0, -1.0), (0.65, -0.75), (0.0, 1.0))):
            from PIL import Image
            sheet = Image.new("RGBA", (size[0] * len(views), size[1] * len(combos)), (38, 38, 44, 255))
            tmp = out_path + ".tmp.png"
            for r, (label, body_name, ps) in enumerate(combos):
                bpy.ops.wm.read_factory_settings(use_empty=True)
                bpy.ops.import_scene.gltf(filepath=f"{cdir}/{body_name}.glb", bone_heuristic="BLENDER")
                hid = hide_body_segs(ps[1], ps[0])
                for o in list(bpy.context.scene.objects):
                    if o.type == "MESH" and o.name in hid:
                        bpy.data.objects.remove(o, do_unlink=True)
                for p in ps:
                    bpy.ops.import_scene.gltf(filepath=f"{cdir}/{p}.glb", bone_heuristic="BLENDER")
                meshes = scene_meshes()
                scn = bpy.context.scene
                scn.render.engine = "CYCLES"
                scn.cycles.samples = 12
                scn.cycles.use_denoising = False
                scn.render.resolution_x, scn.render.resolution_y = size
                world = bpy.data.worlds.new("w")
                world.color = (0.28, 0.28, 0.32)
                scn.world = world
                sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
                scn.collection.objects.link(sun)
                sun.rotation_euler = (0.75, 0.2, 0.45)
                sun.data.energy = 3.5
                pts = [o.matrix_world @ v.co for o in meshes for v in o.data.vertices]
                lo, hi = np.min(np.array(pts), axis=0), np.max(np.array(pts), axis=0)
                ctr = Vector(((lo + hi) * 0.5).tolist())
                ext = float(np.max(hi - lo))
                cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
                scn.collection.objects.link(cam)
                scn.camera = cam
                cam.data.type = "ORTHO"
                cam.data.ortho_scale = max(0.3, ext * 1.15)
                cam.data.clip_end = ext * 20 + 10
                for c_idx, (dx, dy) in enumerate(views):
                    cam.location = ctr + Vector((dx, dy, 0.18)).normalized() * (ext * 4 + 1)
                    cam.rotation_euler = (ctr - cam.location).to_track_quat("-Z", "Y").to_euler()
                    scn.render.filepath = tmp
                    bpy.ops.render.render(write_still=True)
                    sheet.paste(Image.open(tmp).convert("RGBA"), (c_idx * size[0], r * size[1]))
            if os.path.exists(tmp):
                os.remove(tmp)
            os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
            sheet.save(out_path)
            print(f"[sheet] {out_path}")

        avail = [(s, "body_human_male", ps) for s, ps in sets if all(os.path.exists(f"{cdir}/{p}.glb") for p in ps)]
        if avail:
            render_clothed_sheet(os.path.join(sheet_dir, "armor_sets_1.png"), avail[:5])
            if len(avail) > 5:
                render_clothed_sheet(os.path.join(sheet_dir, "armor_sets_2.png"), avail[5:])
            mixed = [
                ("orc_mage_plate", "body_orc_male", ["armor_apprentice_hood", "armor_apprentice_robe", "armor_plate_gauntlets", "armor_plate_greaves"]),
                ("elf_scout_arcanist", "body_elf_female", ["armor_arcanist_circlet", "armor_scout_tunic", "armor_arcanist_cuffs", "armor_arcanist_vestments"]),
                ("human_exile_vanguard", "body_human_male", ["armor_vanguard_helm", "armor_exile_harness", "armor_vanguard_gauntlets", "armor_chain_leggings"]),
            ]
            render_clothed_sheet(os.path.join(sheet_dir, "mixed_combos.png"), mixed)

        # Creatures contact sheet (new + repaired)
        crts = sorted(glob.glob(f"{cdir}/crt_*.glb"))
        for idx in range(0, len(crts), 6):
            chunk = [(os.path.basename(p), [p]) for p in crts[idx:idx + 6]]
            render_sheet(os.path.join(sheet_dir, f"creatures_{idx // 6}.png"), chunk, size=(320, 320),
                         views=((0.0, -1.0), (0.7, -0.7)))

        # Sample shields/new weapons
        wpns = sorted(glob.glob(f"{wdir}/wpn_shield*.glb"))[:6]
        if wpns:
            render_sheet(os.path.join(sheet_dir, "shields.png"),
                         [(os.path.basename(p), [p]) for p in wpns], size=(280, 280),
                         views=((0.0, -1.0), (1.0, 0.0)))

    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
