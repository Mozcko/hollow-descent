"""body_<race>_<sex> - clean segmented base bodies on the universal rig, driven by tools/blender/body_metrics.py.

Segments: seg_head, seg_neck, seg_torso, seg_hips, seg_upperarm_*, seg_forearm_*, seg_hand_*, seg_thigh_*,
seg_shin_*, seg_foot_*. Adjacent segments share their exact boundary ring and follow universal_rig.glb bones.

Usage:
    blender -b --python assets-src/custom/body_base.py -- ALL
    blender -b --python assets-src/custom/body_base.py -- OUT.glb [PREVIEW.png] RACE SEX
"""

import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools", "blender"))

import body_metrics as bm_spec  # noqa: E402
import hd_build as hb  # noqa: E402
import rig_helper as rig  # noqa: E402
from mathutils import Vector  # noqa: E402

X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)


def loft(part, rings, colours, sides=10, caps=True, phase=0.5):
    """rings: (centre, u, w, ru, rw) - closed ring of `sides` points in (u, w) plane."""
    if isinstance(colours, str):
        colours = [colours] * (len(rings) - 1)
    bm = part.bm
    vrings = []
    for c, u, w, ru, rw in rings:
        c, u, w = Vector(c), Vector(u), Vector(w)
        ring = []
        for i in range(sides):
            t = 2.0 * math.pi * (i + phase) / sides
            ring.append(bm.verts.new(c + u * (math.cos(t) * ru) + w * (math.sin(t) * rw)))
        vrings.append(ring)
    for k in range(len(vrings) - 1):
        a, b = vrings[k], vrings[k + 1]
        faces = [bm.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i])) for i in range(sides)]
        part._paint(faces, colours[k])
    if caps:
        part._paint([bm.faces.new(list(reversed(vrings[0])))], colours[0])
        part._paint([bm.faces.new(vrings[-1])], colours[-1])


def split(rings, at):
    return rings[:at + 1], rings[at:]


def build_body(race, sex, out_glb, preview_png=None):
    female = sex == "female"
    bp = bm_spec.body_params(race, female)

    skin_col = {"human": "skin", "elf": "skin_pale", "orc": "moss"}[race]
    skin_shade = {"human": "skin_dark", "elf": "skin", "orc": "moss_dark"}[race]
    brow_col = {"human": "hair_brown", "elf": "hair_blond", "orc": "hair_black"}[race]
    cloth = "leather_dark"
    cloth_trim = "iron_dark"

    hb.reset()
    arm = rig.load_rig()
    pieces = []

    def finish(part, **skin_args):
        ob = part.object()
        rig.skin(ob, arm, **skin_args)
        pieces.append(ob)
        return ob

    # --- Trunk (hips + torso): smooth anatomical curve from pelvis (0.86) to collarbone (1.50) ----------
    # Ring index 3 is z = 1.075 (exact waist split between seg_hips and seg_torso)
    tr = bm_spec.torso_rings(race, female)
    t_rings = [((0.0, cy, z), X, Y, rx, ry) for (z, cy, rx, ry) in tr]
    hips_r, torso_r = split(t_rings, 3)

    p = hb.Part("seg_hips")
    loft(p, hips_r, [cloth, cloth, cloth_trim], sides=12, caps=True)
    finish(p, bones=["pelvis", "spine_01", "thigh_l", "thigh_r"])

    p = hb.Part("seg_torso")
    t_cols = [skin_col] * (len(torso_r) - 1)
    if female:
        t_cols[1] = t_cols[2] = cloth  # Modest fitted linen bandeau across chest
    loft(p, torso_r, t_cols, sides=12, caps=True)

    # Smooth contoured bust for female bodies (organic silhouette blended into chest loft)
    if female:
        chest_z = 1.300
        chest_front = -(0.110 * bp["d"] * bp["chest_m"] - 0.006)
        bx = 0.056 * bp["w"] * bp["chest_m"]
        br = 0.050 * bp["w"] * bp["chest_m"]
        for s in (-1, 1):
            p.ball((s * bx, chest_front + 0.022, chest_z), br, cloth, scale=(1.15, 0.55, 0.92), detail=1)
    # Subtle shoulder deltoid caps blending torso into upperarm roots cleanly
    sh_rx = tr[6][2]
    for s in (-1, 1):
        p.ball((s * (sh_rx * 0.90), 0.052, bm_spec.SHOULDER_Z + 0.004), 0.056 * bp["limb"], skin_col,
               scale=(0.88, 0.92, 0.96), detail=1)
    finish(p, bones=["spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])

    # --- Neck (cleanly tucked into torso top and head chin) ----------------------------------------------
    nr = 0.048 * bp["neck"]
    p = hb.Part("seg_neck")
    loft(p, [
        ((0.0, 0.036, 1.455), X, Y, nr * 1.18, nr * 1.02),
        ((0.0, 0.028, 1.535), X, Y, nr * 0.98, nr * 0.94),
        ((0.0, 0.018, 1.615), X, Y, nr * 0.92, nr * 0.90),
    ], skin_col, sides=8, caps=True)
    finish(p, bones=["neck_01", "Head", "spine_03"])

    # --- Head --------------------------------------------------------------------------------------------
    fw = bp["head"]
    jaw = (1.12 if race == "orc" else 0.94 if race == "elf" else 1.00) * (0.92 if female else 1.00)
    chin_z = 1.556 if race == "elf" else 1.555
    head = [
        (chin_z, 0.030 * fw * jaw, 0.032 * fw, -0.056),
        (1.588,  0.056 * fw * jaw, 0.062 * fw, -0.026),
        (1.628,  0.069 * fw,       0.086 * fw, -0.004),
        (1.668,  0.075 * fw,       0.095 * fw,  0.006),
        (1.708,  0.078 * fw,       0.098 * fw,  0.012),
        (1.748,  0.074 * fw,       0.094 * fw,  0.018),
        (1.778,  0.058 * fw,       0.076 * fw,  0.020),
        (1.795,  0.030 * fw,       0.042 * fw,  0.022),
    ]
    p = hb.Part("seg_head")
    loft(p, [((0.0, yc, z), X, Y, hw, hd) for z, hw, hd, yc in head], skin_col, sides=10, caps=True)

    # Multiply depth by cos(pi/10) so features sit flush on the flat 10-sided front facet
    face_ap = math.cos(math.pi / 10.0)

    def face_y(x, z):
        for (z0, w0, d0, y0), (z1, w1, d1, y1) in zip(head, head[1:]):
            if z0 <= z <= z1:
                t = (z - z0) / (z1 - z0)
                w, d, yc = w0 + (w1 - w0) * t, d0 + (d1 - d0) * t, y0 + (y1 - y0) * t
                return yc - d * face_ap * math.sqrt(max(0.0, 1.0 - (x / w) ** 2))
        return -0.08

    eye_z, eye_x = 1.678, 0.030 * fw
    for s in (-1, 1):
        ey = face_y(eye_x, eye_z)
        p.box((s * eye_x, ey + 0.0025, eye_z), (0.024, 0.007, 0.013), "eye_white")
        p.box((s * eye_x, ey - 0.0005, eye_z), (0.010, 0.004, 0.011), "eye_dark")
        brow_z = eye_z + (0.014 if race == "orc" else 0.019)
        p.box((s * eye_x, face_y(eye_x, brow_z) + 0.001, brow_z), (0.030, 0.008, 0.008), brow_col,
              rot=(0.0, s * (0.10 if race == "orc" else -0.06), 0.0))

    # Nose (base embedded cleanly into flat face facet)
    nose_w = 0.028 if race == "orc" else 0.018
    ny = face_y(0.0, 1.652)
    p.box((0.0, ny - 0.003, 1.648), (nose_w, 0.022, 0.034), skin_col, rot=(-0.22, 0.0, 0.0), taper=0.55)
    # Mouth
    mz = 1.606
    p.box((0.0, face_y(0.0, mz) + 0.002, mz), (0.036 * jaw, 0.006, 0.006), skin_shade)
    if race == "orc":
        p.box((0.0, face_y(0.0, 1.692) + 0.004, 1.692), (0.084 * fw, 0.012, 0.013), skin_col)
        for s in (-1, 1):
            tx = 0.024 * fw
            p.box((s * tx, face_y(tx, 1.602) + 0.001, 1.609), (0.010, 0.009, 0.024), "teeth", taper=0.35)
    # Ears (compact & natural)
    for s in (-1, 1):
        ex = 0.074 * fw
        if race == "elf":
            p.box((s * (ex + 0.006), 0.026, 1.696), (0.010, 0.024, 0.095), skin_col,
                  rot=(-0.92, s * 0.28, 0.0), taper=0.18)
        else:
            p.box((s * (ex + 0.003), 0.014, 1.668), (0.013, 0.026, 0.044), skin_col,
                  rot=(0.0, s * 0.12, 0.0), taper=0.8)
    finish(p, rigid="Head")

    # --- Arms (EXACT bone centerline arm_y(x) at z = SHOULDER_Z) -----------------------------------------
    up_r = bm_spec.arm_upper_rings(race, female)
    fo_r = bm_spec.arm_fore_rings(race, female)
    hs = (0.90 if female else 1.00) * math.sqrt(bp["limb"])
    hand_rings = [
        (0.720, 0.022, 0.032, 0.000),
        (0.765, 0.020, 0.044, -0.002),
        (0.825, 0.018, 0.046, -0.006),
        (0.872, 0.014, 0.042, -0.011),
        (0.902, 0.008, 0.032, -0.017),
    ]
    for side, s in (("l", 1), ("r", -1)):
        p = hb.Part(f"seg_upperarm_{side}")
        loft(p, [((s * ax, bm_spec.arm_y(ax), bm_spec.SHOULDER_Z), Z, Y, rz, ry)
                 for (ax, ry, rz) in up_r], skin_col, sides=8, caps=True)
        finish(p, bones=[f"clavicle_{side}", f"upperarm_{side}", f"lowerarm_{side}"])

        p = hb.Part(f"seg_forearm_{side}")
        loft(p, [((s * ax, bm_spec.arm_y(ax), bm_spec.SHOULDER_Z), Z, Y, rz, ry)
                 for (ax, ry, rz) in fo_r], skin_col, sides=8, caps=True)
        finish(p, bones=[f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}"])

        p = hb.Part(f"seg_hand_{side}")
        loft(p, [((s * ax, bm_spec.arm_y(ax), bm_spec.SHOULDER_Z + dz), Z, Y, rv * hs, rd * hs)
                 for (ax, rv, rd, dz) in hand_rings], skin_col, sides=8, caps=True)
        # Thumb pointing forward (-Y) along horizontal palm
        hy = bm_spec.arm_y(0.76)
        loft(p, [
            ((s * 0.748, hy - 0.032, bm_spec.SHOULDER_Z - 0.002), X, Z, 0.013 * hs, 0.011 * hs),
            ((s * 0.788, hy - 0.068, bm_spec.SHOULDER_Z - 0.008), X, Z, 0.011 * hs, 0.009 * hs),
            ((s * 0.822, hy - 0.088, bm_spec.SHOULDER_Z - 0.014), X, Z, 0.008 * hs, 0.006 * hs),
        ], skin_col, sides=6, caps=True)
        finish(p, rigid=f"hand_{side}")

    # --- Legs (EXACT bone centerline x = ±LEG_X, leg_y(z); zero thigh overlap!) --------------------------
    th_r = bm_spec.thigh_rings(race, female)
    sh_r = bm_spec.shin_rings(race, female)
    fw_s = bp["foot_w"]
    fh_s = bp["foot_h"]
    # Foot profile (y, half_width, height_from_ground); sole sits strictly at z = 0.000
    foot_prof = [
        (0.100, 0.029, 0.056),
        (0.068, 0.036, 0.095),
        (0.018, 0.042, 0.088),
        (-0.040, 0.046, 0.062),
        (-0.092, 0.045, 0.044),
        (-0.132, 0.036, 0.028),
    ]
    for side, s in (("l", 1), ("r", -1)):
        lx = s * bm_spec.LEG_X
        p = hb.Part(f"seg_thigh_{side}")
        loft(p, [((lx, bm_spec.leg_y(z), z), X, Y, rx, ry) for (z, rx, ry) in th_r],
             [cloth, skin_col, skin_col], sides=8, caps=True)
        finish(p, bones=["pelvis", f"thigh_{side}", f"calf_{side}"])

        p = hb.Part(f"seg_shin_{side}")
        loft(p, [((lx, bm_spec.leg_y(z), z), X, Y, rx, ry) for (z, rx, ry) in sh_r],
             skin_col, sides=8, caps=True)
        finish(p, bones=[f"thigh_{side}", f"calf_{side}", f"foot_{side}"])

        p = hb.Part(f"seg_foot_{side}")
        # Grounded rounded-top foot: flat sole at z = 0.000
        f_rings = []
        for y, hw, h_top in foot_prof:
            f_rings.append(((lx, y, 0.5 * h_top * fh_s), X, Z, hw * fw_s * 1.15, 0.5 * h_top * fh_s * 1.08))
        loft(p, f_rings, skin_col, sides=6, caps=True, phase=0.5)
        # Flatten sole verts to exact z = 0.0
        for v in p.bm.verts:
            if v.co.z < 0.014 * fh_s:
                v.co.z = 0.0
        finish(p, bones=[f"calf_{side}", f"foot_{side}", f"ball_{side}"])

    # Clamp feet strictly so z_min == 0.000 exactly
    z_min = min((o.matrix_world @ v.co).z for o in pieces for v in o.data.vertices)
    if abs(z_min) > 1e-5:
        for o in pieces:
            for v in o.data.vertices:
                v.co.z -= z_min

    print(f"[body] {race}_{sex}: {hb.triangles(pieces)} tris")
    rig.export(out_glb, pieces, arm)
    if preview_png:
        import qpreview  # noqa: E402
        qpreview.render(preview_png)


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if not argv or argv[0] == "ALL":
        out_dir = os.path.join(ROOT, "assets", "game", "characters")
        for r, fem in bm_spec.ALL_VARIANTS:
            sx = "female" if fem else "male"
            build_body(r, sx, os.path.join(out_dir, f"body_{r}_{sx}.glb"))
    else:
        out, *rest = argv
        if len(rest) == 2:
            preview, (race, sex) = None, rest
        else:
            preview, race, sex = rest[:3]
        build_body(race, sex, out, preview)
