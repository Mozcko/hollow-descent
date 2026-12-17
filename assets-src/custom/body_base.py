"""body_<race>_<sex> - the segmented base bodies on the universal rig (one script for all six).

Each limb and the trunk are lofted from rings (faceted, flat shaded) and cut into the segments the game hides under
armour: seg_head, seg_neck, seg_torso, seg_hips, seg_upperarm_*, seg_forearm_*, seg_hand_*, seg_thigh_*, seg_shin_*,
seg_foot_*. Neighbouring segments share their boundary ring, so they meet without gaps and bend together.

    blender -b --python assets-src/custom/body_base.py -- OUT.glb PREVIEW.png RACE SEX
    RACE: human | elf | orc, SEX: male | female
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools", "blender"))
sys.path.insert(0, os.path.join(HERE, "..", "..", "qwen-art", "lib"))
import hd_build as hb  # noqa: E402
import rig_helper as rig  # noqa: E402
from mathutils import Vector  # noqa: E402

args = sys.argv[sys.argv.index("--") + 1:]
out, preview, race, sex = args[:4]
female = sex == "female"

# --- Build parameters ---------------------------------------------------------------------------------------------
SKIN = {"human": "skin", "elf": "skin_pale", "orc": "moss"}[race]
SKIN_SHADE = {"human": "skin_dark", "elf": "skin", "orc": "moss_dark"}[race]  # Mouth, nails
BROW = {"human": "hair_brown", "elf": "hair_blond", "orc": "hair_black"}[race]
CLOTH = "leather_dark"
LIMB = {"human": 1.0, "elf": 0.9, "orc": 1.15}[race] * (0.88 if female else 1.0)  # Limb thickness
WIDE = {"human": 1.0, "elf": 0.92, "orc": 1.12}[race]  # Shoulder and chest width
FACE_W = {"human": 1.0, "elf": 0.9, "orc": 1.1}[race] * (0.94 if female else 1.0)
JAW = {"human": 1.0, "elf": 0.85, "orc": 1.3}[race] * (0.85 if female else 1.0)


# --- Lofting ------------------------------------------------------------------------------------------------------
def loft(part, rings, colours, sides=8, caps=True, phase=0.5):
    """rings: (centre, u, w, ru, rw) - a ring of `sides` points around centre in the (u, w) plane.
    colours: one colour, or one per band between consecutive rings."""
    if isinstance(colours, str):
        colours = [colours] * (len(rings) - 1)
    bm = part.bm
    vrings = []
    for c, u, w, ru, rw in rings:
        c, u, w = Vector(c), Vector(u), Vector(w)
        ring = []
        for i in range(sides):
            t = 2 * math.pi * (i + phase) / sides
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
    """Splits a ring list into two lists that share ring `at`."""
    return rings[:at + 1], rings[at:]


X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)

hb.reset()
arm = rig.load_rig()
pieces = []


def finish(part, **skin_args):
    ob = part.object()
    rig.skin(ob, arm, **skin_args)
    pieces.append(ob)
    return ob


# --- Trunk: hips + torso (vertical rings: z, half width, half depth, y of the centre) ----------------------------
sh = (0.165 if female else 0.19) * WIDE  # Half width at the shoulders
waist = (0.125 if female else 0.15) * WIDE
hip = (0.19 if female else 0.18) * (WIDE if race == "orc" else 1.0)
chest_d = 0.115 * (1.08 if race == "orc" else 1.0) * (0.95 if race == "elf" else 1.0)
trunk = [
    (0.855, 0.075, 0.065, 0.015),
    (0.90, hip * 0.88, 0.10, 0.012),
    (0.96, hip, 0.112, 0.012),
    (1.02, hip * 0.94, 0.108, 0.012),
    (1.08, waist, 0.10, 0.015),  # Waist: hips | torso boundary
    (1.16, waist * 1.04, chest_d * 0.92, 0.012),
    (1.25, sh * 0.93, chest_d, 0.006),
    (1.33, sh * 1.0, chest_d * 1.03, 0.008),
    (1.40, sh, chest_d * 0.92, 0.02),
    (1.455, sh * 0.9, chest_d * 0.75, 0.03),  # Trapezius slope over the arm roots
    (1.50, 0.08 * WIDE, 0.06, 0.035),
]
rings = [((0, yc, z), X, Y, hw, hd) for z, hw, hd, yc in trunk]
hips_r, torso_r = split(rings, 4)
p = hb.Part("seg_hips")
loft(p, hips_r, [CLOTH, CLOTH, CLOTH, SKIN], sides=12)
finish(p, bones=["pelvis", "spine_01", "thigh_l", "thigh_r"])

p = hb.Part("seg_torso")
torso_cols = [SKIN] * (len(torso_r) - 1)
if female:
    torso_cols[1] = torso_cols[2] = CLOTH  # A band over the chest
loft(p, torso_r, torso_cols, sides=12)
if female:
    for s in (-1, 1):
        p.ball((s * 0.058 * WIDE, -0.078, 1.285), 0.05, CLOTH, scale=(1.0, 0.6, 0.8))
finish(p, bones=["spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])

# --- Neck --------------------------------------------------------------------------------------------------------
nr = 0.05 * (1.25 if race == "orc" else 0.92 if race == "elf" else 1.0) * (0.9 if female else 1.0)
p = hb.Part("seg_neck")
loft(p, [((0, 0.035, 1.43), X, Y, nr * 1.15, nr), ((0, 0.025, 1.54), X, Y, nr, nr * 0.95),
         ((0, 0.015, 1.62), X, Y, nr * 0.95, nr * 0.9)], SKIN, sides=8)
finish(p, bones=["neck_01", "Head", "spine_03"])

# --- Head (z, half width, half depth, y of the centre) ------------------------------------------------------------
fw = FACE_W
chin_z = 1.545 if race == "elf" else 1.555
head = [
    (chin_z, 0.03 * JAW, 0.03, -0.06),
    (1.585, 0.058 * fw * JAW, 0.062, -0.03),
    (1.625, 0.07 * fw * (1.05 if race == "orc" else 1.0), 0.088, -0.006),
    (1.665, 0.077 * fw, 0.097, 0.004),
    (1.705, 0.08 * fw, 0.1, 0.01),
    (1.745, 0.076 * fw, 0.096, 0.016),
    (1.778, 0.062 * fw, 0.08, 0.02),
    (1.80, 0.034 * fw, 0.045, 0.022),
]
p = hb.Part("seg_head")
loft(p, [((0, yc, z), X, Y, hw, hd) for z, hw, hd, yc in head], SKIN, sides=10)


def face_y(x, z):
    """The front of the head's surface at (x, z): where to sit the eyes, nose and mouth."""
    for (z0, w0, d0, y0), (z1, w1, d1, y1) in zip(head, head[1:]):
        if z0 <= z <= z1:
            t = (z - z0) / (z1 - z0)
            w, d, yc = w0 + (w1 - w0) * t, d0 + (d1 - d0) * t, y0 + (y1 - y0) * t
            return yc - d * math.sqrt(max(0.0, 1 - (x / w) ** 2))
    raise ValueError(z)


eye_z, eye_x = 1.678, 0.032 * fw
for s in (-1, 1):
    y = face_y(eye_x, eye_z)
    p.box((s * eye_x, y + 0.002, eye_z), (0.026, 0.008, 0.014), "eye_white")
    p.box((s * eye_x, y - 0.002, eye_z), (0.01, 0.004, 0.012), "eye_dark")
    brow_z = eye_z + (0.014 if race == "orc" else 0.02)
    p.box((s * eye_x, face_y(eye_x, brow_z) - 0.004, brow_z), (0.034, 0.012, 0.008), BROW,
          rot=(0, s * (0.12 if race == "orc" else -0.1), 0))
# Nose: a wedge down the middle of the face
nose_w = 0.034 if race == "orc" else 0.02
ny = face_y(0, 1.65)
p.box((0, ny - 0.014, 1.648), (nose_w, 0.03, 0.04), SKIN, rot=(-0.25, 0, 0), taper=0.5)
# Mouth
mz = 1.603
p.box((0, face_y(0, mz) - 0.001, mz), (0.04 * JAW, 0.008, 0.006), SKIN_SHADE)
if race == "orc":
    p.box((0, face_y(0, 1.69) - 0.006, 1.69), (0.12, 0.02, 0.016), SKIN)  # Low heavy brow
    for s in (-1, 1):  # Lower tusks
        tx = 0.026
        p.box((s * tx, face_y(tx, 1.6) - 0.004, 1.607), (0.011, 0.011, 0.03), "teeth", taper=0.3)
# Ears
for s in (-1, 1):
    ex = 0.077 * fw
    if race == "elf":
        p.box((s * (ex + 0.006), 0.028, 1.705), (0.01, 0.028, 0.12), SKIN, rot=(-0.95, s * 0.25, 0), taper=0.15)
    else:
        p.box((s * (ex + 0.004), 0.012, 1.665), (0.014, 0.03, 0.05 if race == "human" else 0.045), SKIN,
              rot=(0, s * 0.15, 0), taper=0.8)
finish(p, rigid="Head")

# --- Arms (along ±X at z 1.425; rings: x, vertical half size, depth half size, y) ---------------------------------
L = LIMB
arm_rings = [
    (0.13, 0.055, 0.06, 0.05),
    (0.21, 0.058, 0.058, 0.055),
    (0.30, 0.052, 0.05, 0.06),
    (0.40, 0.047, 0.045, 0.065),
    (0.466, 0.04, 0.042, 0.068),  # Elbow: upper arm | forearm
    (0.53, 0.044, 0.046, 0.062),
    (0.63, 0.036, 0.04, 0.05),
    (0.74, 0.026, 0.034, 0.038),
]
hand = [  # x, vertical half size, depth half size, y, z offset
    (0.725, 0.024, 0.034, 0.038, 0.0),
    (0.765, 0.022, 0.045, 0.036, -0.002),
    (0.83, 0.019, 0.047, 0.034, -0.006),
    (0.875, 0.015, 0.043, 0.034, -0.012),
    (0.905, 0.008, 0.035, 0.034, -0.02),
]
for side, s in (("l", 1), ("r", -1)):
    rings = [((s * x, y, 1.425), Z, Y, rv * L * (WIDE if x < 0.25 else 1.0), rd * L) for x, rv, rd, y in arm_rings]
    up, fore = split(rings, 4)
    p = hb.Part(f"seg_upperarm_{side}")
    loft(p, up, SKIN, sides=8)
    finish(p, bones=[f"clavicle_{side}", f"upperarm_{side}", f"lowerarm_{side}"])
    p = hb.Part(f"seg_forearm_{side}")
    loft(p, fore, SKIN, sides=8)
    finish(p, bones=[f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}"])
    p = hb.Part(f"seg_hand_{side}")
    hs = 0.92 if female else 1.0
    loft(p, [((s * x, y, 1.425 + dz), Z, Y, rv * hs * L ** 0.5, rd * hs * L ** 0.5) for x, rv, rd, y, dz in hand],
         SKIN, sides=8)
    # Thumb: forward (-Y) from the base of the palm
    loft(p, [((s * 0.75, -0.0, 1.42), X, Z, 0.014 * hs, 0.012 * hs), ((s * 0.79, -0.04, 1.415), X, Z, 0.012 * hs,
             0.01 * hs), ((s * 0.825, -0.058, 1.41), X, Z, 0.008 * hs, 0.007 * hs)], SKIN, sides=6)
    finish(p, rigid=f"hand_{side}")

# --- Legs (vertical rings: z, half width, half depth, y) -----------------------------------------------------------
leg_rings = [
    (1.0, 0.09, 0.095, 0.0),
    (0.92, 0.092, 0.092, -0.002),
    (0.84, 0.084, 0.084, 0.002),  # Bottom of the underwear
    (0.72, 0.074, 0.074, 0.01),
    (0.60, 0.062, 0.064, 0.02),
    (0.50, 0.05, 0.052, 0.03),  # Knee: thigh | shin
    (0.42, 0.054, 0.058, 0.04),
    (0.32, 0.054, 0.06, 0.05),  # Calf
    (0.18, 0.036, 0.04, 0.05),
    (0.07, 0.034, 0.038, 0.055),
]
foot = [  # y, half width, half height (the sole sits on z = 0)
    (0.105, 0.032, 0.035),
    (0.075, 0.04, 0.07),
    (0.02, 0.046, 0.068),
    (-0.04, 0.05, 0.042),
    (-0.09, 0.05, 0.027),
    (-0.13, 0.04, 0.016),
]
for side, s in (("l", 1), ("r", -1)):
    lx = s * 0.085 * (1.04 if hip > 0.17 else 1.0)
    rings = [((lx + s * (0.0 if z < 0.9 else 0.004), y, z), X, Y, hw * L, hd * L) for z, hw, hd, y in leg_rings]
    th, sn = split(rings, 5)
    p = hb.Part(f"seg_thigh_{side}")
    loft(p, th, [CLOTH, CLOTH] + [SKIN] * (len(th) - 3), sides=8)
    finish(p, bones=["pelvis", f"thigh_{side}", f"calf_{side}"])
    p = hb.Part(f"seg_shin_{side}")
    loft(p, sn, SKIN, sides=8)
    finish(p, bones=[f"thigh_{side}", f"calf_{side}", f"foot_{side}"])
    p = hb.Part(f"seg_foot_{side}")
    fs = (0.9 if female else 1.0) * L ** 0.5
    # Sections are boxes (4 sides, rotated 45 degrees) scaled to sit flat on the ground
    loft(p, [((s * 0.082, y, hh * fs), X, Z, hw * fs * 1.414, hh * fs * 1.414) for y, hw, hh in foot], SKIN,
         sides=4, phase=0.5)
    finish(p, bones=[f"calf_{side}", f"foot_{side}", f"ball_{side}"])

print("triangles", hb.triangles(pieces))
rig.export(out, pieces, arm)

import qpreview  # noqa: E402

qpreview.render(preview)
