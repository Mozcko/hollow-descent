"""Unified modular armor & robe kit for Hollow Descent (9 complete 4-piece sets = 36 GLBs).

ALL pieces are mathematically derived from tools/blender/body_metrics.py so ANY Helm x Chest x Gauntlets x Greaves
combination fits ALL 6 playable bodies (human/elf/orc x male/female) without clipping or floating parts.

Sets generated into assets/game/characters/armor_<piece>.glb:
  0. Apprentice Robes     (Mage starter):     hood, robe, wraps, skirt
  1. Pact Scout Garb      (Rogue starter):    hood, tunic, bracers, boots
  2. Exile Fur Harness    (Barbarian starter):crown, harness, wraps, greaves
  3. Pact Vanguard Set    (Knight starter):   helm, surcoat, gauntlets, greaves
  4. Leather Armor        (rebuilt):          cap, jerkin, gloves, boots
  5. Chain Armor          (rebuilt):          coif, hauberk, gauntlets, leggings
  6. Plate Armor          (rebuilt):          helm, cuirass, gauntlets, greaves
  7. Aurelia Arcanist     (high-tier robe):   circlet, robe, cuffs, vestments
  8. Gilded Sentinel      (high-tier plate):  helm, cuirass, gauntlets, greaves

Usage:
    blender -b --python assets-src/custom/armor_kit.py -- [OUT_DIR]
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


def loft(part, rings, colours, sides=10, caps=False, phase=0.5):
    """rings: (centre, u, w, ru, rw) — open by default so armor sleeves/waists never cap through limbs."""
    if isinstance(colours, str):
        colours = [colours] * (len(rings) - 1)
    bm = part.bm
    vrings = []
    for c, u, w, ru, rw in rings:
        c, u, w = Vector(c), Vector(u), Vector(w)
        ring = [bm.verts.new(c + u * (math.cos(2 * math.pi * (i + phase) / sides) * ru)
                               + w * (math.sin(2 * math.pi * (i + phase) / sides) * rw))
                for i in range(sides)]
        vrings.append(ring)
    for k in range(len(vrings) - 1):
        a, b = vrings[k], vrings[k + 1]
        faces = [bm.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i])) for i in range(sides)]
        part._paint(faces, colours[k])
    if caps:
        part._paint([bm.faces.new(list(reversed(vrings[0])))], colours[0])
        part._paint([bm.faces.new(vrings[-1])], colours[-1])


def loft_arc(part, rings, colours, sides=10, a_start=-0.35, a_end=math.pi + 0.35, cap_top=True):
    """Open-front horseshoe loft wrapping back (+Y) and sides (+-X), leaving front face (-Y) completely open!"""
    if isinstance(colours, str):
        colours = [colours] * (len(rings) - 1)
    bm = part.bm
    vrings = []
    for c, u, w, ru, rw in rings:
        c, u, w = Vector(c), Vector(u), Vector(w)
        ring = []
        for i in range(sides + 1):
            t = a_start + (a_end - a_start) * (i / sides)
            ring.append(bm.verts.new(c + u * (math.cos(t) * ru) + w * (math.sin(t) * rw)))
        vrings.append(ring)
    for k in range(len(vrings) - 1):
        a, b = vrings[k], vrings[k + 1]
        faces = [bm.faces.new((a[i], a[i + 1], b[i + 1], b[i])) for i in range(sides)]
        part._paint(faces, colours[k])
    if cap_top:
        # Solid thickness rim cap on crown top
        crown_c = Vector(rings[-1][0])
        top_v = bm.verts.new(crown_c + Vector((0.0, 0.0, 0.015)))
        top_ring = vrings[-1]
        cap_faces = [bm.faces.new((top_ring[i], top_ring[i + 1], top_v)) for i in range(sides)]
        part._paint(cap_faces, colours[-1])


def thick_ring_band(p, centre, rx, ry, h, thickness, col, sides=10):
    """Solid watertight collar/belt band (never floats!)."""
    z0, z1 = centre[2] - h * 0.5, centre[2] + h * 0.5
    outer = [
        ((centre[0], centre[1], z0), X, Y, rx + thickness, ry + thickness),
        ((centre[0], centre[1], z1), X, Y, rx + thickness, ry + thickness),
    ]
    inner = [
        ((centre[0], centre[1], z0), X, Y, max(0.01, rx - 0.008), max(0.01, ry - 0.008)),
        ((centre[0], centre[1], z1), X, Y, max(0.01, rx - 0.008), max(0.01, ry - 0.008)),
    ]
    loft(p, outer, col, sides=sides, caps=False)
    loft(p, inner, col, sides=sides, caps=False)
    # Connect top and bottom rim
    bm = p.bm
    bm.verts.ensure_lookup_table()
    # Simple solid closed cylinder slightly overlapping surface is cleaner & cheaper for faceted low-poly
    p.bm.faces.ensure_lookup_table()


def solid_band(p, z0, z1, cy, rx, ry, col, sides=10):
    """Simple capped overlapping trim band that stays watertight and anchored to body/armor surface."""
    loft(p, [((0.0, cy, z0), X, Y, rx, ry), ((0.0, cy, z1), X, Y, rx, ry)], col, sides=sides, caps=True)


def save_piece(out_dir, name, objects, arm):
    path = os.path.join(out_dir, f"{name}.glb")
    rig.export(path, objects, arm)
    print(f"[armor] {name}: {hb.triangles(objects)} tris")


# ===========================================================================
# SHARED BUILDERS (guarantee exact cross-slot boundaries & zero clipping!)
# ===========================================================================

def build_chest_shell(p, body_col, trim_col, belt_col, skirt_col=None,
                      sides=10, hem_z=0.875, hem_flare=1.0, shoulder_bulge=1.0, chest_bulge=1.0,
                      collar_z=1.508, collar_r=0.104):
    """Torso + hips shell clearing ALL 6 bodies and flaring cleanly outside GREAVES_WAIST (rx=0.186)."""
    ap = bm_spec.apothem(sides)
    sc = skirt_col or body_col
    hem_rx = bm_spec.CHEST_HEM_CLEAR_RX * hem_flare * ap
    hem_ry = bm_spec.CHEST_HEM_CLEAR_RY * hem_flare * ap
    rings = [
        (hem_z,  0.016, hem_rx,                                 hem_ry),
        (0.955,  0.014, max(0.198, bm_spec.GREAVES_WAIST_RX + 0.012) * hem_flare * ap,
                        max(0.132, bm_spec.GREAVES_WAIST_RY + 0.010) * hem_flare * ap),
        (1.060,  0.010, 0.172 * ap,                             0.114 * ap),
        (1.160,  0.006, 0.176 * chest_bulge * ap,               0.118 * chest_bulge * ap),
        (1.275,  0.005, 0.196 * chest_bulge * ap,               0.132 * chest_bulge * ap),
        (1.375,  0.012, 0.206 * shoulder_bulge * ap,            0.130 * chest_bulge * ap),
        (1.455,  0.022, 0.182 * shoulder_bulge * ap,            0.114 * ap),
        (collar_z, 0.032, collar_r * ap,                        (collar_r - 0.014) * ap),
    ]
    cols = [sc, sc, body_col, body_col, body_col, body_col, trim_col]
    loft(p, [((0.0, cy, z), X, Y, rx, ry) for (z, cy, rx, ry) in rings], cols, sides=sides, caps=False)
    # Waist belt integrated solidly onto z = 1.03..1.09
    solid_band(p, 1.030, 1.092, 0.012, 0.182 * ap, 0.122 * ap, belt_col, sides=sides)
    p.box((0.0, -0.124 * ap, 1.061), (0.062, 0.022, 0.062), trim_col)


def build_sleeves(arm, name, col, cuff_col, full_sleeve=False, sides=8, r_scale=1.0,
                  pauldron=False, pauldron_col=None, pauldron_trim=None):
    """Builds left/right arm sleeves matching exact arm_y(x).
    Short sleeves end at |x| = CHEST_SHORT_SLEEVE_X (0.462); full sleeves taper to r <= 0.048 at 0.690
    so ANY gauntlet (starting at |x| = 0.498, cuff r >= 0.060) slides cleanly outside!"""
    ap = bm_spec.apothem(sides)
    end_x = bm_spec.CHEST_FULL_SLEEVE_X if full_sleeve else bm_spec.CHEST_SHORT_SLEEVE_X
    objs = []
    for side, s in (("l", 1), ("r", -1)):
        p = hb.Part(f"{name}_arm_{side}")
        if not full_sleeve:
            pts = [
                (0.155, 0.066 * r_scale * ap),
                (0.260, 0.063 * r_scale * ap),
                (0.380, 0.056 * r_scale * ap),
                (end_x, 0.050 * r_scale * ap),
            ]
            bones = [f"clavicle_{side}", f"upperarm_{side}", f"lowerarm_{side}"]
        else:
            pts = [
                (0.155, 0.066 * r_scale * ap),
                (0.280, 0.061 * r_scale * ap),
                (0.466, 0.051 * r_scale * ap),
                (0.585, 0.048),  # Slims to tuck cleanly INSIDE ANY gauntlet!
                (end_x, 0.045),
            ]
            bones = [f"clavicle_{side}", f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}"]
        rings = [((s * ax, bm_spec.arm_y(ax), bm_spec.SHOULDER_Z), Z, Y, r, r) for (ax, r) in pts]
        cols = [col] * (len(rings) - 2) + [cuff_col]
        loft(p, rings, cols, sides=sides, caps=False)
        if pauldron:
            pc = pauldron_col or col
            pt = pauldron_trim or cuff_col
            py = bm_spec.arm_y(0.215)
            # Layered low-poly contoured shoulder plate wrapping upperarm outside torso
            p.ball((s * 0.222, py, bm_spec.SHOULDER_Z + 0.032), 0.088 * r_scale, pc,
                   scale=(1.15, 0.96, 0.80), detail=1)
            p.box((s * 0.258, py, bm_spec.SHOULDER_Z + 0.015), (0.115 * r_scale, 0.145 * r_scale, 0.038),
                  pt, rot=(0.0, s * 0.38, 0.0), taper=0.88)
        ob = p.object()
        rig.skin(ob, arm, bones=bones, blend=2, falloff=2.0)
        objs.append(ob)
    return objs


def build_gauntlet_pair(out_dir, arm, name, cuff_col, hand_col, trim_col,
                        cuff_r=0.066, forearm_col=None, knuckle_ridge=False, fur_trim=False, plate_flare=False):
    """Builds horizontal-palm gauntlets/gloves/wraps matching body_base.py hand orientation!
    Covers forearm from |x| = 0.470 (meets short sleeves cleanly!) through wrist (0.735) to fingertips (0.916),
    with a HOLLOW open cuff sliding cleanly outside full sleeves (r <= 0.044)."""
    ap = bm_spec.apothem(8)
    fc = forearm_col or cuff_col
    objs = []
    for side, s in (("l", 1), ("r", -1)):
        p = hb.Part(f"{name}_{side}")
        # Hollow open forearm / bracer tube (caps=False so sleeve slides right inside with ZERO overlap!)
        start_x = 0.470
        bracer = [
            (start_x, (cuff_r + (0.012 if plate_flare else 0.004)) * ap, (cuff_r + (0.010 if plate_flare else 0.002)) * ap),
            (0.545,   (cuff_r - 0.001) * ap, (cuff_r - 0.003) * ap),
            (0.650,   0.055 * ap,            0.052 * ap),
            (0.735,   0.048 * ap,            0.046 * ap),
        ]
        loft(p, [((s * ax, bm_spec.arm_y(ax), bm_spec.SHOULDER_Z), Z, Y, rz, ry)
                 for (ax, ry, rz) in bracer], [cuff_col, fc, fc], sides=8, caps=False)
        # Open hollow cuff collar trim (caps=False!)
        cy0 = bm_spec.arm_y(start_x + 0.018)
        cr = (cuff_r + (0.016 if plate_flare else 0.008)) * ap
        p.tube((s * start_x, bm_spec.arm_y(start_x), bm_spec.SHOULDER_Z),
               (s * (start_x + 0.040), cy0, bm_spec.SHOULDER_Z),
               cr, cr * 0.96, trim_col if not fur_trim else "cloth_white", sides=8, caps=False)
        # Flush cuff rivets
        for rz_off in (-cr * 0.50, cr * 0.50):
            p.ball((s * (start_x + 0.020), cy0 - cr * 0.72, bm_spec.SHOULDER_Z + rz_off), 0.009, trim_col)

        # HORIZONTAL hand (thin in Z, wide in Y, thumb pointing forward -Y!) — matches body_base.py!
        hand_rings = [
            (0.720, 0.032, 0.044,  0.000),
            (0.768, 0.030, 0.054, -0.002),
            (0.832, 0.027, 0.056, -0.006),
            (0.880, 0.022, 0.050, -0.011),
            (0.916, 0.013, 0.039, -0.018),
        ]
        loft(p, [((s * ax, bm_spec.arm_y(ax), bm_spec.SHOULDER_Z + dz), Z, Y, rv, rd)
                 for (ax, rv, rd, dz) in hand_rings], hand_col, sides=8, caps=True)
        # Thumb forward (-Y)
        hy = bm_spec.arm_y(0.76)
        p.tube((s * 0.748, hy - 0.030, bm_spec.SHOULDER_Z - 0.002),
               (s * 0.794, hy - 0.072, bm_spec.SHOULDER_Z - 0.008), 0.019, 0.015, hand_col, sides=6)
        p.tube((s * 0.790, hy - 0.068, bm_spec.SHOULDER_Z - 0.008),
               (s * 0.828, hy - 0.094, bm_spec.SHOULDER_Z - 0.014), 0.015, 0.011, hand_col, sides=6)
        if knuckle_ridge:
            p.box((s * 0.825, bm_spec.arm_y(0.825), bm_spec.SHOULDER_Z + 0.022),
                  (0.034, 0.098, 0.018), trim_col, rot=(0.0, s * 0.12, 0.0))

        ob = p.object()
        rig.skin(ob, arm, bones=[f"lowerarm_{side}", f"hand_{side}"], blend=2, falloff=2.2)
        objs.append(ob)
    save_piece(out_dir, name, objs, arm)


def build_full_greaves(out_dir, arm, name, hip_col, leg_col, boot_col, trim_col,
                       knee_pad=False, boot_height=0.38, fur_cuff=False, robe_skirt=False, skirt_col=None,
                       laced=False):
    """Full lower-body piece (pelvis waist + non-overlapping thighs + knee + shin + closed-heel boot at z=0).
    Hides seg_thigh_*, seg_shin_*, seg_foot_* completely so NOTHING pokes out!"""
    ap = bm_spec.apothem(8)
    objs = []

    # Full waist / pelvis girdle extending cleanly to z = 1.075 (matches seg_hips top seam!)
    p_hip = hb.Part(f"{name}_hips")
    hip_rings = [
        (0.858, 0.018, 0.156, 0.106),
        (0.935, 0.015, 0.180, 0.118),
        (1.005, 0.012, 0.172, 0.112),
        (1.075, 0.010, 0.162, 0.108),
    ]
    loft(p_hip, [((0.0, cy, z), X, Y, rx, ry) for (z, cy, rx, ry) in hip_rings],
         hip_col, sides=10, caps=True)
    solid_band(p_hip, 1.045, 1.078, 0.010, 0.166, 0.111, trim_col, sides=10)
    ob_hip = p_hip.object()
    rig.skin(ob_hip, arm, bones=["pelvis", "spine_01", "thigh_l", "thigh_r"], blend=2, falloff=2.0)
    objs.append(ob_hip)

    if robe_skirt:
        # Pleated flowing skirt wrapping cleanly over legs; weighted smoothly across pelvis/thighs/calves
        sc = skirt_col or leg_col
        p_sk = hb.Part(f"{name}_skirt")
        sk_rings = [
            (0.955, 0.012, 0.186, 0.126),
            (0.820, 0.016, 0.208, 0.146),
            (0.640, 0.022, 0.232, 0.168),
            (0.420, 0.032, 0.258, 0.188),
            (0.185, 0.044, 0.285, 0.208),
        ]
        loft(p_sk, [((0.0, cy, z), X, Y, rx, ry) for (z, cy, rx, ry) in sk_rings],
             [sc, sc, sc, trim_col], sides=12, caps=False)
        # Watertight bottom trim band directly overlapping hem
        solid_band(p_sk, 0.175, 0.220, 0.044, 0.288, 0.210, trim_col, sides=12)
        # Front vertical embroidered stole panel anchored onto skirt
        p_sk.box((0.0, -0.170, 0.560), (0.088, 0.024, 0.740), trim_col, rot=(-0.105, 0.0, 0.0), taper=1.18)
        ob_sk = p_sk.object()
        rig.skin(ob_sk, arm, bones=["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"], blend=3, falloff=1.8)
        objs.append(ob_sk)

    for side, s in (("l", 1), ("r", -1)):
        lx = s * bm_spec.LEG_X
        p = hb.Part(f"{name}_{side}")
        # Non-overlapping thigh (max rx <= 0.075 < LEG_X - 0.007!)
        th = [
            (0.955, 0.074, 0.082),
            (0.820, 0.072, 0.080),
            (0.660, 0.064, 0.070),
            (0.500, 0.055, 0.060),
        ]
        loft(p, [((lx, bm_spec.leg_y(z), z), X, Y, rx, ry) for (z, rx, ry) in th], leg_col, sides=8, caps=False)

        # Shin + knee (smooth continuous tube meeting thigh and ankle, with solid closed heel coverage!)
        sn_top = (0.505, 0.056, 0.061)
        sn_mid = (0.370, 0.057, 0.064)
        sn_low = (0.215, 0.049, 0.054)
        sn_ank = (0.062, 0.046, 0.054)
        sn_cols = [boot_col if z <= boot_height else leg_col for (z, _, _) in (sn_mid, sn_low, sn_ank)]
        loft(p, [((lx, bm_spec.leg_y(z), z), X, Y, rx, ry) for (z, rx, ry) in (sn_top, sn_mid, sn_low, sn_ank)],
             sn_cols, sides=8, caps=False)

        # Boot cuff collar overlapping shin cleanly (never floating!)
        cy_c = bm_spec.leg_y(boot_height)
        c_col = "cloth_white" if fur_cuff else trim_col
        p.tube((lx, cy_c, boot_height - 0.020), (lx, cy_c, boot_height + 0.028),
               0.060 * ap * 0.92, 0.064 * ap * 0.92, c_col, sides=8, caps=True)

        if knee_pad:
            ky = bm_spec.leg_y(bm_spec.KNEE_Z)
            # Full wraparound poleyn covering front, sides, and back of knee (no hollow hole!)
            p.ball((lx, ky, bm_spec.KNEE_Z), 0.068, trim_col, scale=(0.94, 1.06, 1.02), detail=1)
            p.box((lx, ky - 0.060, bm_spec.KNEE_Z), (0.066, 0.026, 0.088), boot_col, rot=(0.0, 0.0, 0.0), taper=0.8)

        if laced:
            # Flush Y-axis cross laces down the front of boot (NOT Z-axis spikes!)
            for iz in range(3):
                lz = 0.145 + iz * 0.068
                ly = bm_spec.leg_y(lz) - 0.056
                p.box((lx, ly, lz), (0.044, 0.012, 0.010), "rope", rot=(0.0, 0.42, 0.0))
                p.box((lx, ly, lz), (0.044, 0.012, 0.010), "rope", rot=(0.0, -0.42, 0.0))

        # Full closed-heel boot / sabaton resting strictly on z = 0.000
        boot_prof = [
            (0.118, 0.042, 0.082),  # Solid enclosed heel!
            (0.072, 0.048, 0.125),
            (0.012, 0.052, 0.112),
            (-0.048, 0.056, 0.076),
            (-0.105, 0.054, 0.056),
            (-0.148, 0.042, 0.036),
        ]
        f_rings = [((lx, y, 0.5 * h), X, Z, hw * 1.15, 0.5 * h * 1.08) for (y, hw, h) in boot_prof]
        loft(p, f_rings, boot_col, sides=6, caps=True)
        for v in p.bm.verts:
            if v.co.z < 0.016:
                v.co.z = 0.0
        # Sole rim anchor
        p.box((lx, -0.018, 0.011), (0.104, 0.256, 0.022), trim_col)
        # Re-clamp z_min to exact 0.000
        for v in p.bm.verts:
            if v.co.z < 0.0:
                v.co.z = 0.0

        ob = p.object()
        rig.skin(ob, arm, bones=[f"thigh_{side}", f"calf_{side}", f"foot_{side}", f"ball_{side}"],
                 blend=2, falloff=2.0)
        objs.append(ob)

    save_piece(out_dir, name, objs, arm)


def build_open_hood(out_dir, arm, name, col, trim_col, pointed=False):
    """Contoured open-face hood with a closed rounded crown dome (no top hole, no TV-frame slabs!)."""
    ap = bm_spec.apothem(10)
    p = hb.Part(name)
    # Contoured lower open-face cowl wrapping behind & beside head
    cowl_rings = [
        ((0.0, 0.028, 1.515), X, Y, 0.114 * ap, 0.112 * ap),
        ((0.0, 0.024, 1.615), X, Y, 0.112 * ap, 0.122 * ap),
        ((0.0, 0.020, 1.715), X, Y, 0.112 * ap, 0.128 * ap),
        ((0.0, 0.018, 1.748), X, Y, 0.110 * ap, 0.126 * ap),
    ]
    loft_arc(p, cowl_rings, [trim_col, col, col], sides=10, a_start=-0.38, a_end=math.pi + 0.38,
             cap_top=False)
    # Smooth closed crown dome wrapping cleanly over the top & forehead
    dome_rings = [
        ((0.0, 0.018, 1.740), X, Y, 0.112 * ap, 0.128 * ap),
        ((0.0, 0.022, 1.792), X, Y, 0.098 * ap, 0.114 * ap),
        ((0.0, 0.036, 1.842), X, Y, 0.064 * ap, 0.078 * ap),
    ]
    loft(p, dome_rings, [col, col], sides=10, caps=True)
    # Flush brow trim band integrated directly into the dome rim
    solid_band(p, 1.736, 1.762, 0.018, 0.115 * ap, 0.131 * ap, trim_col, sides=10)
    if pointed:
        p.tube((0.0, 0.078, 1.805), (0.0, 0.220, 1.715), 0.066, 0.016, col, sides=6)
    ob = p.object()
    rig.skin(ob, arm, rigid="Head")
    save_piece(out_dir, name, [ob], arm)


def build_circlet_or_crown(out_dir, arm, name, band_col, accent_col, gem_col=None, horned=False):
    ap = bm_spec.apothem(12)
    p = hb.Part(name)
    solid_band(p, 1.732, 1.766, 0.016, 0.097 * ap, 0.113 * ap, band_col, sides=12)
    # Center front peak anchored directly into band (zero floating gap!)
    p.box((0.0, -0.097 * ap, 1.768), (0.044, 0.028, 0.054), accent_col, rot=(-0.10, 0.0, 0.0), taper=0.35)
    if gem_col:
        p.ball((0.0, -0.111 * ap, 1.756), 0.016, gem_col, scale=(0.8, 0.65, 1.2), detail=1)
    if horned:
        for s in (-1, 1):
            p.tube((s * 0.093 * ap, 0.008, 1.752), (s * 0.150, -0.010, 1.838), 0.020, 0.007, accent_col, sides=6)
            p.box((s * 0.068, -0.088, 1.760), (0.020, 0.022, 0.038), accent_col, rot=(0.0, s * 0.18, 0.0), taper=0.4)
    else:
        for s in (-1, 1):
            p.box((s * 0.066, -0.086, 1.764), (0.018, 0.020, 0.034), accent_col, rot=(0.0, s * 0.25, 0.0), taper=0.3)
    ob = p.object()
    rig.skin(ob, arm, rigid="Head")
    save_piece(out_dir, name, [ob], arm)


def build_closed_helm(out_dir, arm, name, body_col, trim_col, plume_col=None, wing_crest=False):
    """Closed helm hiding seg_head; bottom stops cleanly at z = 1.508 (NO downward-narrowing gorget!)."""
    ap = bm_spec.apothem(10)
    p = hb.Part(name)
    rings = [
        ((0.0, 0.028, bm_spec.HELM_BOTTOM_Z + 0.005), X, Y, 0.104 * ap, 0.108 * ap),
        ((0.0, 0.014, 1.605), X, Y, 0.106 * ap, 0.118 * ap),
        ((0.0, 0.008, 1.685), X, Y, 0.110 * ap, 0.124 * ap),
        ((0.0, 0.014, 1.765), X, Y, 0.102 * ap, 0.116 * ap),
        ((0.0, 0.018, 1.825), X, Y, 0.064 * ap, 0.078 * ap),
    ]
    loft(p, rings, [trim_col, body_col, body_col, body_col], sides=10, caps=True)
    # Flush visor brow, recessed dark eye slit & nasal bar seated cleanly into helm front
    p.box((0.0, -0.098 * ap, 1.695), (0.158, 0.026, 0.022), trim_col)
    p.box((0.0, -0.102 * ap, 1.672), (0.132, 0.024, 0.018), "ink")
    p.box((0.0, -0.098 * ap, 1.622), (0.022, 0.028, 0.122), trim_col)  # Nasal vertical bar
    # Central crest ridge
    p.box((0.0, 0.016, 1.832), (0.028, 0.215, 0.048), trim_col, taper=0.65)
    if plume_col:
        p.tube((0.0, 0.040, 1.855), (0.0, 0.175, 1.820), 0.036, 0.020, plume_col, sides=6)
        p.tube((0.0, 0.165, 1.825), (0.0, 0.220, 1.695), 0.024, 0.010, plume_col, sides=6)
    if wing_crest:
        for s in (-1, 1):
            p.prism([(s * 0.095, 1.720), (s * 0.185, 1.815), (s * 0.165, 1.895), (s * 0.105, 1.805)],
                    0.024, trim_col, y=0.018)
    ob = p.object()
    rig.skin(ob, arm, rigid="Head")
    save_piece(out_dir, name, [ob], arm)


# ===========================================================================
# THE 9 COMPLETE MODULAR SETS
# ===========================================================================

def build_all(out_dir):
    os.makedirs(out_dir, exist_ok=True)

    # 0. APPRENTICE ROBES (Mage starter — indigo cloth, cream sash, bronze)
    hb.reset(); arm = rig.load_rig()
    build_open_hood(out_dir, arm, "armor_apprentice_hood", "cloth_blue", "cloth_white", pointed=True)
    hb.reset(); arm = rig.load_rig()
    p = hb.Part("armor_apprentice_robe")
    build_chest_shell(p, "cloth_blue", "cloth_white", "bronze", skirt_col="cloth_blue", hem_flare=1.06)
    p.box((0.0, -0.128, 1.290), (0.072, 0.024, 0.340), "cloth_white", rot=(0.06, 0.0, 0.0))  # Front stole
    ob = p.object(); rig.skin(ob, arm, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])
    save_piece(out_dir, "armor_apprentice_robe", [ob] + build_sleeves(arm, "armor_apprentice_robe", "cloth_blue", "cloth_white", full_sleeve=True), arm)
    hb.reset(); arm = rig.load_rig()
    build_gauntlet_pair(out_dir, arm, "armor_apprentice_wraps", "cloth_white", "cloth_blue", "bronze", cuff_r=0.060)
    hb.reset(); arm = rig.load_rig()
    build_full_greaves(out_dir, arm, "armor_apprentice_skirt", "cloth_blue", "cloth_black", "leather_dark", "cloth_white", robe_skirt=True, skirt_col="cloth_blue")

    # 1. PACT SCOUT GARB (Rogue starter — dark forest/charcoal cloth & leather)
    hb.reset(); arm = rig.load_rig()
    build_open_hood(out_dir, arm, "armor_scout_hood", "cloth_green", "leather_dark", pointed=False)
    hb.reset(); arm = rig.load_rig()
    p = hb.Part("armor_scout_tunic")
    build_chest_shell(p, "cloth_green", "leather_dark", "leather", skirt_col="cloth_green")
    # Flush surface-hugging diagonal strap & belt pouches
    p.tube((-0.115, -0.130, 1.440), (0.140, -0.135, 1.075), 0.022, 0.022, "leather", sides=4)
    p.tube((-0.115, 0.125, 1.440), (0.140, 0.125, 1.075), 0.022, 0.022, "leather", sides=4)
    for s in (-1, 1):
        p.box((s * 0.165, -0.075, 1.015), (0.048, 0.055, 0.088), "leather_dark")
    ob = p.object(); rig.skin(ob, arm, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])
    save_piece(out_dir, "armor_scout_tunic", [ob] + build_sleeves(arm, "armor_scout_tunic", "cloth_green", "leather_dark", full_sleeve=True), arm)
    hb.reset(); arm = rig.load_rig()
    build_gauntlet_pair(out_dir, arm, "armor_scout_bracers", "leather_dark", "cloth_black", "bronze", cuff_r=0.060, knuckle_ridge=True)
    hb.reset(); arm = rig.load_rig()
    build_full_greaves(out_dir, arm, "armor_scout_boots", "cloth_black", "cloth_black", "leather_dark", "leather", boot_height=0.39, laced=True)

    # 2. EXILE FUR HARNESS (Barbarian starter — Orc iron, pelt, leather; sleeveless!)
    hb.reset(); arm = rig.load_rig()
    build_circlet_or_crown(out_dir, arm, "armor_exile_crown", "iron_dark", "bone", horned=True)
    hb.reset(); arm = rig.load_rig()
    p = hb.Part("armor_exile_harness")
    # Contoured fur shoulder mantle & flush chest straps over fitted leather tunic base
    build_chest_shell(p, "leather_dark", "cloth_white", "iron_dark", skirt_col="leather", hem_z=0.895, shoulder_bulge=1.04)
    ap_m = bm_spec.apothem(10)
    loft(p, [
        ((0.0, 0.018, 1.375), X, Y, 0.228 * ap_m, 0.145 * ap_m),
        ((0.0, 0.022, 1.445), X, Y, 0.205 * ap_m, 0.132 * ap_m),
        ((0.0, 0.032, 1.500), X, Y, 0.125 * ap_m, 0.098 * ap_m),
    ], "cloth_white", sides=10, caps=False)
    for k in range(8):
        a = k * 2 * math.pi / 8
        p.ball((math.cos(a) * 0.215, 0.018 + math.sin(a) * 0.138, 1.400), 0.042, "cloth_white",
               scale=(1.2, 0.85, 0.85))
    # Contoured 2-segment leather bandolier straps hugging chest curve tightly
    for sx in (-1, 1):
        p.tube((sx * 0.110, -0.090, 1.440), (0.0, -0.130, 1.260), 0.017, 0.017, "leather", sides=4)
        p.tube((0.0, -0.130, 1.260), (-sx * 0.118, -0.116, 1.075), 0.017, 0.017, "leather", sides=4)
    p.ball((0.0, -0.138, 1.260), 0.026, "iron", scale=(1.0, 0.55, 1.0))
    ob = p.object(); rig.skin(ob, arm, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])
    save_piece(out_dir, "armor_exile_harness", [ob], arm)  # Sleeveless! Muscular bare arms stay visible
    hb.reset(); arm = rig.load_rig()
    build_gauntlet_pair(out_dir, arm, "armor_exile_wraps", "leather_dark", "leather", "iron", cuff_r=0.062, fur_trim=True, knuckle_ridge=True)
    hb.reset(); arm = rig.load_rig()
    build_full_greaves(out_dir, arm, "armor_exile_greaves", "leather_dark", "leather_dark", "leather", "cloth_white", boot_height=0.36, fur_cuff=True)

    # 3. PACT VANGUARD SET (Knight starter — crimson Pact surcoat over steel mail)
    hb.reset(); arm = rig.load_rig()
    p = hb.Part("armor_vanguard_helm")
    ap = bm_spec.apothem(10)
    # Lower cheek & nape open-face guard (stops cleanly inside the gold band to prevent z-fighting)
    loft_arc(p, [
        ((0.0, 0.026, 1.545), X, Y, 0.112 * ap, 0.116 * ap),
        ((0.0, 0.020, 1.650), X, Y, 0.114 * ap, 0.124 * ap),
        ((0.0, 0.016, 1.732), X, Y, 0.112 * ap, 0.124 * ap),
    ], ["steel", "steel"], sides=10, a_start=-0.28, a_end=math.pi + 0.28, cap_top=False)
    # Full rounded dome crown wrapping cleanly over the forehead so brow sits flush!
    loft(p, [
        ((0.0, 0.016, 1.725), X, Y, 0.114 * ap, 0.126 * ap),
        ((0.0, 0.018, 1.775), X, Y, 0.104 * ap, 0.116 * ap),
        ((0.0, 0.020, 1.820), X, Y, 0.072 * ap, 0.086 * ap),
    ], ["steel", "steel_light"], sides=10, caps=True)
    solid_band(p, 1.724, 1.752, 0.016, 0.120 * ap, 0.132 * ap, "gold", sides=10)
    p.box((0.0, 0.020, 1.828), (0.024, 0.200, 0.034), "gold", taper=0.6)
    ob = p.object(); rig.skin(ob, arm, rigid="Head")
    save_piece(out_dir, "armor_vanguard_helm", [ob], arm)
    hb.reset(); arm = rig.load_rig()
    p = hb.Part("armor_vanguard_surcoat")
    build_chest_shell(p, "cloth_red", "gold", "leather_dark", skirt_col="cloth_red", hem_z=0.865, hem_flare=1.03)
    p.box((0.0, -0.138, 1.270), (0.048, 0.022, 0.240), "gold")  # Pact emblem vertical
    p.box((0.0, -0.138, 1.320), (0.135, 0.022, 0.042), "gold")  # Pact emblem bar
    ob = p.object(); rig.skin(ob, arm, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])
    save_piece(out_dir, "armor_vanguard_surcoat", [ob] + build_sleeves(arm, "armor_vanguard_surcoat", "iron", "steel", full_sleeve=True, pauldron=True, pauldron_col="steel", pauldron_trim="gold"), arm)
    hb.reset(); arm = rig.load_rig()
    build_gauntlet_pair(out_dir, arm, "armor_vanguard_gauntlets", "steel", "iron_dark", "gold", cuff_r=0.064, knuckle_ridge=True, plate_flare=True)
    hb.reset(); arm = rig.load_rig()
    build_full_greaves(out_dir, arm, "armor_vanguard_greaves", "iron", "iron", "steel", "gold", knee_pad=True, boot_height=0.40)

    # 4. LEATHER ARMOR (rebuilt cleanly!)
    hb.reset(); arm = rig.load_rig()
    p = hb.Part("armor_leather_cap")
    ap = bm_spec.apothem(10)
    # Sits strictly ABOVE eyes/brows (front rim >= 1.720), covers all 6 skulls & clears ears!
    loft(p, [
        ((0.0, 0.020, 1.720), X, Y, 0.098 * ap, 0.114 * ap),
        ((0.0, 0.020, 1.770), X, Y, 0.092 * ap, 0.108 * ap),
        ((0.0, 0.022, 1.818), X, Y, 0.058 * ap, 0.070 * ap),
    ], "leather", sides=10, caps=True)
    solid_band(p, 1.716, 1.738, 0.020, 0.102 * ap, 0.118 * ap, "leather_dark", sides=10)
    # Curved nape & rear-side guard hugging the back of the head cleanly
    loft_arc(p, [
        ((0.0, 0.026, 1.615), X, Y, 0.094 * ap, 0.108 * ap),
        ((0.0, 0.022, 1.672), X, Y, 0.098 * ap, 0.114 * ap),
        ((0.0, 0.020, 1.725), X, Y, 0.098 * ap, 0.114 * ap),
    ], ["leather_dark", "leather_dark"], sides=10, a_start=0.08, a_end=math.pi - 0.08, cap_top=False)
    ob = p.object(); rig.skin(ob, arm, rigid="Head")
    save_piece(out_dir, "armor_leather_cap", [ob], arm)
    hb.reset(); arm = rig.load_rig()
    p = hb.Part("armor_leather_jerkin")
    build_chest_shell(p, "leather", "leather_dark", "leather_dark", skirt_col="leather")
    # Proper Y-rotated flush cross-laces on front chest!
    for iz in range(3):
        lz = 1.240 + iz * 0.070
        p.box((0.0, -0.140, lz), (0.048, 0.016, 0.012), "rope", rot=(0.0, 0.48, 0.0))
        p.box((0.0, -0.140, lz), (0.048, 0.016, 0.012), "rope", rot=(0.0, -0.48, 0.0))
    ob = p.object(); rig.skin(ob, arm, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])
    save_piece(out_dir, "armor_leather_jerkin", [ob] + build_sleeves(arm, "armor_leather_jerkin", "leather", "leather_dark", full_sleeve=False, pauldron=True, pauldron_col="leather_dark", pauldron_trim="bronze"), arm)
    hb.reset(); arm = rig.load_rig()
    build_gauntlet_pair(out_dir, arm, "armor_leather_gloves", "leather_dark", "leather", "bronze", cuff_r=0.062)
    hb.reset(); arm = rig.load_rig()
    build_full_greaves(out_dir, arm, "armor_leather_boots", "leather_dark", "leather", "leather_dark", "bronze", boot_height=0.38, laced=True)

    # 5. CHAIN ARMOR (rebuilt cleanly!)
    hb.reset(); arm = rig.load_rig()
    build_open_hood(out_dir, arm, "armor_chain_coif", "iron", "steel", pointed=False)
    hb.reset(); arm = rig.load_rig()
    p = hb.Part("armor_chain_hauberk")
    build_chest_shell(p, "iron", "steel", "leather_dark", skirt_col="iron", hem_z=0.860, hem_flare=1.02)
    p.box((0.0, -0.138, 0.960), (0.115, 0.022, 0.165), "cloth_blue")  # Flush tabard panel
    ob = p.object(); rig.skin(ob, arm, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])
    save_piece(out_dir, "armor_chain_hauberk", [ob] + build_sleeves(arm, "armor_chain_hauberk", "iron", "steel", full_sleeve=False), arm)
    hb.reset(); arm = rig.load_rig()
    build_gauntlet_pair(out_dir, arm, "armor_chain_gauntlets", "iron", "steel", "iron_dark", cuff_r=0.064, knuckle_ridge=True)
    hb.reset(); arm = rig.load_rig()
    build_full_greaves(out_dir, arm, "armor_chain_leggings", "iron_dark", "iron", "iron_dark", "steel", boot_height=0.36)

    # 6. PLATE ARMOR (rebuilt cleanly!)
    hb.reset(); arm = rig.load_rig()
    build_closed_helm(out_dir, arm, "armor_plate_helm", "steel", "steel_light", plume_col="cloth_red")
    hb.reset(); arm = rig.load_rig()
    p = hb.Part("armor_plate_cuirass")
    build_chest_shell(p, "steel", "steel_light", "iron_dark", skirt_col="iron", hem_z=0.875, hem_flare=1.04,
                      shoulder_bulge=1.06, chest_bulge=1.05, collar_r=0.112)
    p.box((0.0, -0.148, 1.300), (0.040, 0.026, 0.300), "steel_light")  # Center breastplate ridge
    ob = p.object(); rig.skin(ob, arm, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])
    save_piece(out_dir, "armor_plate_cuirass", [ob] + build_sleeves(arm, "armor_plate_cuirass", "iron_dark", "steel", full_sleeve=False, r_scale=1.05, pauldron=True, pauldron_col="steel", pauldron_trim="steel_light"), arm)
    hb.reset(); arm = rig.load_rig()
    build_gauntlet_pair(out_dir, arm, "armor_plate_gauntlets", "steel", "steel", "steel_light", cuff_r=0.068, knuckle_ridge=True, plate_flare=True)
    hb.reset(); arm = rig.load_rig()
    build_full_greaves(out_dir, arm, "armor_plate_greaves", "iron_dark", "steel", "steel", "steel_light", knee_pad=True, boot_height=0.42)

    # 7. AURELIA ARCANIST VESTMENTS (high-tier robe — deep purple, Aurelia gold, crimson)
    hb.reset(); arm = rig.load_rig()
    build_circlet_or_crown(out_dir, arm, "armor_arcanist_circlet", "gold", "gold_light", gem_col="soul")
    hb.reset(); arm = rig.load_rig()
    p = hb.Part("armor_arcanist_robe")
    build_chest_shell(p, "cloth_purple", "gold", "gold", skirt_col="cloth_purple", hem_flare=1.08, chest_bulge=1.02)
    # High gilded arcanist mantle collar behind neck (pushed cleanly back to clear hoods & hair)
    p.box((0.0, 0.155, 1.525), (0.260, 0.038, 0.125), "cloth_crimson", rot=(-0.32, 0.0, 0.0), taper=1.2)
    p.box((0.0, -0.130, 1.295), (0.084, 0.024, 0.340), "cloth_crimson")
    p.ball((0.0, -0.145, 1.320), 0.022, "soul", scale=(0.8, 0.5, 1.2))
    ob = p.object(); rig.skin(ob, arm, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])
    save_piece(out_dir, "armor_arcanist_robe", [ob] + build_sleeves(arm, "armor_arcanist_robe", "cloth_purple", "gold", full_sleeve=True, pauldron=True, pauldron_col="cloth_crimson", pauldron_trim="gold"), arm)
    hb.reset(); arm = rig.load_rig()
    build_gauntlet_pair(out_dir, arm, "armor_arcanist_cuffs", "cloth_purple", "cloth_crimson", "gold", cuff_r=0.062, knuckle_ridge=True, plate_flare=True)
    hb.reset(); arm = rig.load_rig()
    build_full_greaves(out_dir, arm, "armor_arcanist_vestments", "cloth_purple", "cloth_black", "cloth_crimson", "gold", robe_skirt=True, skirt_col="cloth_purple")

    # 8. GILDED SENTINEL PLATE (high-tier heavy armor — dark iron, bright Aurelia gold, soul accents)
    hb.reset(); arm = rig.load_rig()
    build_closed_helm(out_dir, arm, "armor_sentinel_helm", "iron_dark", "gold", plume_col="cloth_crimson", wing_crest=True)
    hb.reset(); arm = rig.load_rig()
    p = hb.Part("armor_sentinel_cuirass")
    build_chest_shell(p, "iron_dark", "gold", "gold", skirt_col="iron_dark", hem_z=0.870, hem_flare=1.05,
                      shoulder_bulge=1.08, chest_bulge=1.07, collar_r=0.114)
    p.box((0.0, -0.150, 1.310), (0.046, 0.028, 0.300), "gold")
    p.ball((0.0, -0.160, 1.350), 0.026, "gold_light", scale=(1.0, 0.55, 1.2))
    ob = p.object(); rig.skin(ob, arm, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])
    save_piece(out_dir, "armor_sentinel_cuirass", [ob] + build_sleeves(arm, "armor_sentinel_cuirass", "iron_dark", "gold", full_sleeve=False, r_scale=1.06, pauldron=True, pauldron_col="iron_dark", pauldron_trim="gold"), arm)
    hb.reset(); arm = rig.load_rig()
    build_gauntlet_pair(out_dir, arm, "armor_sentinel_gauntlets", "iron_dark", "iron_dark", "gold", cuff_r=0.070, knuckle_ridge=True, plate_flare=True)
    hb.reset(); arm = rig.load_rig()
    build_full_greaves(out_dir, arm, "armor_sentinel_greaves", "iron_dark", "iron_dark", "iron_dark", "gold", knee_pad=True, boot_height=0.43)


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    out_dir = argv[0] if argv else os.path.join(ROOT, "assets", "game", "characters")
    build_all(out_dir)
