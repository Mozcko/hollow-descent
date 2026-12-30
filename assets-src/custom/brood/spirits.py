"""What memory left behind: cloth, masks and empty armour. Echo, Shade, and three elders: Matron, Weaver, Warden."""
import random

from brood.common import *  # noqa: F401,F403

HANGING = ["pelvis", "spine_01", "spine_02", "spine_03"]


def _wraith(c, f, colour, k=1.0):
    """A body with little left of it: a stalk of a waist, a thin chest, legs that only have to carry cloth."""
    f.limb([((0, 0.0, 0.88), (0.09 * k, 0.07)), ((0, 0.005, 1.0), (0.056 * k, 0.05)), ((0, 0.01, 1.12), (0.062 * k, 0.056)),
            ((0, 0.02, 1.27), (0.108 * k, 0.082)), ((0, 0.02, 1.39), (0.13 * k, 0.082)), ((0, 0.01, 1.47), (0.06, 0.055))], colour)
    f.limb([((0, 0.01, 1.44), 0.05), ((0, -0.005, 1.55), 0.038), ((0, -0.01, 1.62), 0.055)], colour)
    arms(f, colour, upper=0.74 * k, fore=0.76 * k, hand=0.85, shoulder=0.8 * k)
    legs(f, colour, thigh=0.75, shin=0.75, foot=0.8)


def _mask(part, centre, size, colour, turn=0.0, second=None):
    """A mask: an oval, pointed at the chin, bulging forward; `turn` in radians around the head's axis."""
    w, h = size
    cx, cy, cz = centre
    outline = [(0.0, 1.0), (0.55, 0.88), (0.95, 0.42), (0.9, -0.1), (0.55, -0.65), (0.0, -1.0), (-0.55, -0.65),
               (-0.9, -0.1), (-0.95, 0.42), (-0.55, 0.88)]

    def at(x, y, z):  # Turned around the vertical axis at the origin
        return Vector((x * math.cos(turn) - y * math.sin(turn), x * math.sin(turn) + y * math.cos(turn), z))
    edge = [part.bm.verts.new(at(cx + x * w, cy + 0.045, cz + z * h)) for x, z in outline]
    mid = [part.bm.verts.new(at(cx + x * w * 0.62, cy - 0.012, cz + z * h * 0.66)) for x, z in outline]
    nose = part.bm.verts.new(at(cx, cy - 0.04, cz - h * 0.08))
    n = len(outline)
    for i in range(n):
        j = (i + 1) % n
        part._paint([part.bm.faces.new((edge[i], edge[j], mid[j], mid[i]))], second if second and i in (2, 3) else colour)
        part._paint([part.bm.faces.new((mid[i], mid[j], nose))], colour)
    part._paint([part.bm.faces.new(list(reversed(edge)))], colour)
    return at


def _eyes(part, at, centre, w, h, colour, slant=0.0):
    cx, cy, cz = centre
    for s in (-1, 1):
        p = at(cx + s * w, cy - 0.022, cz + h)
        part.ball(p, 0.0165, "ink", scale=(1.15, 1.0, 1.5))
        q = at(cx + s * w, cy - 0.034, cz + h + slant)
        part.ball(q, 0.0095, colour, scale=(1.0, 0.9, 1.6))


def echo():
    """The caster: the memory of someone, in rags, behind a mask with a crack where a face was."""
    c, f = Creature("echo"), flesh.Flesh("body")
    skin, glow, rags = "soul_deep", "soul", "cloth_black"
    _wraith(c, f, skin)
    fingers(c, f, skin, glow, count=4, reach=0.12, long=0.12, thick=0.8)
    c.body(f.sculpt(1900, voxel=0.009, smooth=3, shade=mottled(skin, "cloth_blue", None, back=False)))
    p = hb.Part("shroud")
    cloth(p, [(1.53, 0.075, 0.07, 0.01), (1.48, 0.17, 0.115, 0.02), (1.38, 0.2, 0.14, 0.02), (1.16, 0.17, 0.135, 0.02)],
          rags, "ink", folds=6, depth=0.12, tears=0.12, sides=24, seed=2)
    c.add(p, bones=["spine_02", "spine_03", "neck_01"])
    p = hb.Part("rags")
    cloth(p, [(1.22, 0.12, 0.1, 0.015), (0.98, 0.135, 0.115, 0.01), (0.68, 0.2, 0.17, 0.02), (0.22, 0.28, 0.25, 0.04)],
          rags, "ink", folds=7, depth=0.17, tears=0.3, sides=28, seed=3, open_front=0.35)
    c.skirt(p)
    p = hb.Part("cord")
    ring(p, [(0.98, 0.15, 0.13), (1.02, 0.145, 0.125)], "rope", sides=10, y=0.01, thickness=0.02)
    horn(p, [((0.05, -0.135, 1.0), 0.016), ((0.07, -0.16, 0.86), 0.014), ((0.06, -0.165, 0.76), 0.004)], "rope", 5)
    c.add(p, rigid="pelvis")
    p = hb.Part("heart")  # A light where the heart was, seen between the rags
    crystal(p, (0, -0.105, 1.2), (0, -0.125, 1.36), 0.032, glow, "glow_white")
    c.add(p, rigid="spine_03")
    p = hb.Part("hood")
    p.ball((0, 0.025, 1.665), 0.115, rags, scale=(0.95, 1.0, 1.15), detail=2)
    horn(p, [((0, 0.09, 1.71), 0.075), ((0, 0.19, 1.71), 0.045), ((0, 0.27, 1.64), 0.0)], rags, 7)
    ring(p, [(1.5, 0.085, 0.085), (1.6, 0.098, 0.105)], rags, sides=9, y=0.015)
    centre = (0, -0.085, 1.665)
    at = _mask(p, centre, (0.082, 0.118), "bone", second="bone_old")
    _eyes(p, at, centre, 0.034, 0.022, glow)
    for a, b in (((0.012, 0.115), (0.03, 0.06)), ((0.03, 0.06), (0.016, 0.03))):  # The crack
        p.tube(at(a[0], -0.115, 1.665 + a[1] * 0.85), at(b[0], -0.119, 1.665 + b[1]), 0.0045, 0.0045, "ink", sides=4)
    for k in range(7):  # A broken crown of shards that float
        a = k * 2 * math.pi / 7
        x, y = math.cos(a), math.sin(a)
        crystal(p, (x * 0.13, 0.01 + y * 0.13, 1.8 + (k % 2) * 0.02), (x * 0.165, 0.01 + y * 0.165, 1.93 + (k % 3) * 0.03), 0.018,
                glow, "glow_white")
    c.add(p, rigid="Head")
    for side, s in SIDES:
        p = hb.Part("sleeve_" + side)  # Strips of cloth that hang from the arms
        for k in range(4):
            x = 0.3 + k * 0.12
            y, z = arm_y(x), SHOULDER_Z
            p.tube((s * (x - 0.11), arm_y(x - 0.11), z), (s * (x + 0.05), arm_y(x + 0.05), z), 0.04, 0.05 + k * 0.004, rags, sides=7)
            blade(p, [((s * x, y + 0.02, z - 0.02), 0.03), ((s * x, y + 0.055, z - 0.1), 0.022), ((s * x, y + 0.06, z - 0.2 + k * 0.025), 0.002)],
                  rags, "ink", 0.3)
        c.add(p, bones=[f"upperarm_{side}", f"lowerarm_{side}"])
    return c


def shade():
    """Something that wears a mantle and has nothing under it: horns of light, two scythes, a torn hem."""
    c, f = Creature("shade"), flesh.Flesh("body")
    void, mantle, glow = "ink", "cloth_purple", "curse"
    _wraith(c, f, void, 1.05)
    c.body(f.sculpt(1500, voxel=0.009, smooth=3, shade=lambda p, n, colour: "hair_black" if n.z > 0.4 else None))
    p = hb.Part("mantle")
    cloth(p, [(1.55, 0.085, 0.08, 0.01), (1.49, 0.21, 0.14, 0.025), (1.32, 0.245, 0.175, 0.035), (1.02, 0.235, 0.18, 0.04)],
          mantle, void, folds=8, depth=0.13, tears=0.18, sides=32, seed=5, open_front=0.5)
    c.add(p, bones=["spine_01", "spine_02", "spine_03"])
    p = hb.Part("tatters")
    cloth(p, [(1.16, 0.12, 0.1, 0.02), (0.92, 0.17, 0.14, 0.02), (0.58, 0.235, 0.2, 0.05), (0.14, 0.33, 0.29, 0.09)],
          void, "hair_black", folds=9, depth=0.18, tears=0.36, sides=32, seed=6)
    c.skirt(p)
    p = hb.Part("collar")
    for k in range(7):
        a = (k - 3) * 0.55
        horn(p, [((math.sin(a) * 0.15, 0.03 + math.cos(a) * 0.09, 1.48), 0.042),
                 ((math.sin(a) * 0.21, 0.05 + math.cos(a) * 0.16, 1.62 + 0.03 * math.cos(a)), 0.028),
                 ((math.sin(a) * 0.2, 0.04 + math.cos(a) * 0.17, 1.76 + 0.05 * math.cos(a)), 0.0)], mantle if k % 2 else void)
    crystal(p, (0, -0.105, 1.3), (0, -0.15, 1.45), 0.034, glow, "glow_white")
    c.add(p, rigid="spine_03")
    p = hb.Part("head")
    p.ball((0, 0.01, 1.665), 0.1, void, scale=(0.95, 1.05, 1.15), detail=2)
    centre = (0, -0.08, 1.655)
    at = _mask(p, centre, (0.068, 0.12), "bone_old", second="bone")
    for s in (-1, 1):
        a, b, d = at(s * 0.012, -0.118, 1.66), at(s * 0.038, -0.108, 1.682), at(s * 0.062, -0.075, 1.705)
        blade(p, [(a, 0.004), (b, 0.015), (d, 0.002)], glow, thick=0.9)
        horn(p, [((s * 0.06, 0.0, 1.735), 0.03), ((s * 0.13, 0.03, 1.83), 0.022), ((s * 0.11, 0.05, 1.93), 0.014), ((s * 0.05, 0.04, 2.0), 0.0)],
             glow, 5)
    c.add(p, rigid="Head")
    for side, s in SIDES:
        p = hb.Part("scythe_" + side)
        y, z = arm_y(0.72), SHOULDER_Z
        for k in range(3):
            horn(p, [((s * (0.55 + k * 0.08), arm_y(0.6), z), 0.04), ((s * (0.6 + k * 0.08), arm_y(0.6) + 0.06, z + 0.07), 0.0)], void, 4)
        blade(p, [((s * 0.7, y, z), 0.03), ((s * 0.88, y - 0.01, z + 0.05), 0.048), ((s * 1.06, y - 0.03, z + 0.03), 0.045),
                  ((s * 1.2, y - 0.06, z - 0.06), 0.03), ((s * 1.26, y - 0.09, z - 0.19), 0.002)], glow, mantle, 0.25)
        c.add(p, rigid=f"lowerarm_{side}")
    return c


def matron():
    """The Hexer: an Echo that remembers for the others. Three masks, a wheel of shards, robes down to the floor."""
    c, f = Creature("matron"), flesh.Flesh("body")
    skin, glow, robe = "soul_deep", "curse", "cloth_black"
    _wraith(c, f, skin, 1.1)
    fingers(c, f, skin, glow, count=5, reach=0.15, long=0.2, thick=0.85)
    c.body(f.sculpt(2300, voxel=0.009, smooth=3, shade=mottled(skin, "cloth_blue", None, back=False)))
    p = hb.Part("robe")
    cloth(p, [(1.17, 0.14, 0.12, 0.015), (0.98, 0.155, 0.13, 0.01), (0.7, 0.255, 0.225, 0.02), (0.36, 0.345, 0.31, 0.04), (0.03, 0.44, 0.4, 0.06)],
          robe, "ink", folds=11, depth=0.13, tears=0.06, sides=44, seed=7)
    c.skirt(p)
    p = hb.Part("under")  # A lining of the colour of its magic, open at the front
    cloth(p, [(1.0, 0.13, 0.11, 0.0), (0.6, 0.22, 0.2, 0.0), (0.05, 0.36, 0.34, 0.02)], "cloth_purple", "ink", folds=8, depth=0.12,
          tears=0.04, sides=28, seed=9)
    c.skirt(p)
    p = hb.Part("mantle")
    cloth(p, [(1.56, 0.08, 0.075, 0.01), (1.5, 0.215, 0.145, 0.02), (1.36, 0.255, 0.18, 0.03), (1.1, 0.24, 0.19, 0.03)],
          robe, "cloth_purple", folds=9, depth=0.11, tears=0.16, sides=36, seed=8, open_front=0.4)
    c.add(p, bones=["spine_01", "spine_02", "spine_03"])
    p = hb.Part("jewels")
    ring(p, [(1.0, 0.17, 0.145), (1.055, 0.16, 0.14)], "gold", sides=12, y=0.01, thickness=0.02)
    crystal(p, (0, -0.13, 0.96), (0, -0.14, 1.1), 0.032, glow, "glow_white")
    for k in range(5):  # Small masks on a cord: those it speaks for
        a = (k - 2) * 0.4
        x, y, z = math.sin(a) * 0.19, -math.cos(a) * 0.135, 1.36 - math.cos(a * 1.6) * 0.09
        rock(p, (x, y - 0.03, z), (0.026, 0.016, 0.036), "bone", random.Random(k), points=14, rough=0.08, second="bone_old")
    c.add(p, bones=["pelvis", "spine_02", "spine_03"])
    p = hb.Part("head")
    p.ball((0, 0.015, 1.68), 0.108, robe, scale=(1.0, 1.0, 1.2), detail=2)
    ring(p, [(1.49, 0.13, 0.115), (1.56, 0.1, 0.1), (1.64, 0.1, 0.1)], [robe, "ink"], sides=10, y=0.015)
    for turn, size in ((0.0, (0.084, 0.125)), (1.15, (0.07, 0.105)), (-1.15, (0.07, 0.105))):
        centre = (0, -0.1, 1.69 if not turn else 1.675)
        at = _mask(p, centre, size, "bone" if not turn else "bone_old", turn=turn, second="bone_old")
        _eyes(p, at, centre, size[0] * 0.42, 0.02, glow)
        p.box(at(0, -0.128, centre[2] - 0.062), (0.03, 0.02, 0.012 if turn < 0 else 0.022), "ink", rot=(0, 0, turn))
    for k in range(3):
        horn(p, [(((k - 1) * 0.05, 0.0, 1.78), 0.024), (((k - 1) * 0.09, 0.02, 1.9 + (k == 1) * 0.06), 0.0)], "gold")
    c.add(p, rigid="Head")
    p = hb.Part("wheel")  # Shards that turn behind its head
    for k in range(16):
        a = k * math.pi / 8
        d = Vector((math.cos(a), 0, math.sin(a)))
        hub = Vector((0, 0.17, 1.76))
        far = 0.42 if k % 2 == 0 else 0.33
        crystal(p, hub + d * 0.24, hub + d * far, 0.03 if k % 2 == 0 else 0.02, glow if k % 2 == 0 else "soul", "glow_white")
    for k in range(24):
        a, b = k * math.pi / 12, (k + 1) * math.pi / 12
        p.tube((math.cos(a) * 0.225, 0.17, 1.76 + math.sin(a) * 0.225), (math.cos(b) * 0.225, 0.17, 1.76 + math.sin(b) * 0.225), 0.012, 0.012,
               "gold", sides=4)
    c.add(p, rigid="Head")
    for side, s in SIDES:
        p = hb.Part("sleeve_" + side)
        y, z = arm_y(0.6), SHOULDER_Z
        for x0, x1, r0, r1 in ((0.2, 0.42, 0.07, 0.062), (0.4, 0.58, 0.06, 0.082), (0.56, 0.72, 0.082, 0.13)):
            p.tube((s * x0, arm_y(x0), z), (s * x1, arm_y(x1), z - (0.02 if x1 > 0.6 else 0)), r0, r1, robe, sides=9)
        for k in range(5):
            blade(p, [((s * (0.5 + k * 0.05), y, z - 0.06), 0.034), ((s * (0.52 + k * 0.05), y + 0.02, z - 0.19), 0.026),
                      ((s * (0.52 + k * 0.05), y + 0.03, z - 0.33 + abs(k - 3) * 0.035), 0.002)], robe, "cloth_purple", 0.3)
        c.add(p, bones=[f"upperarm_{side}", f"lowerarm_{side}"])
    return c


def weaver():
    """The Abyssal Weaver: a queen of the brood. Four legs of chitin rise from her back, over a gown of plates."""
    c, f = Creature("weaver"), flesh.Flesh("body")
    skin, gown, trim, glow = "ink", "cloth_purple", "gold", "soul"
    _wraith(c, f, skin, 1.18)
    fingers(c, f, skin, glow, count=4, reach=0.14, long=0.2, thick=0.9)
    c.body(f.sculpt(2300, voxel=0.009, smooth=3, shade=lambda p, n, colour: gown if n.z > 0.3 or n.y < -0.75 and p.z > 1.05 else None))
    p = hb.Part("gown")
    cloth(p, [(1.06, 0.12, 0.105, 0.01), (0.94, 0.17, 0.15, 0.01), (0.66, 0.27, 0.24, 0.03), (0.34, 0.35, 0.33, 0.06), (0.04, 0.42, 0.42, 0.1)],
          gown, "ink", folds=8, depth=0.1, tears=0.05, sides=36, seed=12)
    c.skirt(p)
    p = hb.Part("plates")  # Chitin over the gown, in rows like scales
    for row in range(4):
        count = 9
        for k in range(count):
            a = (k + 0.5 * (row % 2)) * 2 * math.pi / count
            t = row / 3
            z, r = 0.93 - row * 0.15, 0.185 + t * 0.12
            d = Vector((math.sin(a), -math.cos(a), 0))
            top, low = d * r, d * (r + 0.085)
            y = 0.015 + t * 0.035
            blade(p, [((top.x, y + top.y, z), 0.045), ((low.x * 0.98, y + low.y * 0.98, z - 0.1), 0.05), ((low.x, y + low.y, z - 0.2), 0.002)],
                  trim if row == 0 else ("ink" if (k + row) % 2 else gown), "bronze" if row == 0 else "ink", 1.0)
    c.skirt(p)
    p = hb.Part("bodice")
    ring(p, [(1.0, 0.11, 0.1), (1.05, 0.105, 0.095)], trim, sides=12, y=0.01)
    for k in range(4):
        z, w = 1.12 + k * 0.07, 0.075 + k * 0.018
        for s in (-1, 1):
            horn(p, [((s * 0.012, -0.075 - k * 0.007, z - 0.02), 0.018), ((s * w, -0.06 - k * 0.004, z + 0.012), 0.023), ((s * (w + 0.05), 0.0, z + 0.05), 0.0)],
                 trim if k == 3 else gown, 5)
    crystal(p, (0, -0.1, 1.2), (0, -0.12, 1.36), 0.036, glow, "glow_white")
    c.add(p, bones=["spine_01", "spine_02", "spine_03"])
    p = hb.Part("legs")  # The four that spin, folded over her shoulders
    for s in (-1, 1):
        for k, (up, out, reach) in enumerate(((0.62, 0.42, 0.1), (0.34, 0.6, 0.0))):
            root = Vector((s * 0.06, 0.09, 1.36 - k * 0.12))
            knee = root + Vector((s * out, 0.24, up))
            shin = knee + Vector((s * (0.2 + k * 0.05), -0.2, -0.2))
            tip = shin + Vector((s * (0.02 + reach), -0.24, -0.36))
            horn(p, [(root, 0.042), (root.lerp(knee, 0.5) + Vector((0, 0.05, 0.03)), 0.034), (knee, 0.03)], "ink", 6)
            p.ball(knee, 0.044, trim)
            horn(p, [(knee, 0.032), (shin, 0.028), (tip, 0.0)], gown, 6)
            horn(p, [(knee, 0.024), (knee + Vector((s * 0.05, 0.05, 0.13)), 0.0)], trim, 5)
            p.ball(shin, 0.03, glow)
    c.add(p, rigid="spine_03")
    p = hb.Part("head")
    p.ball((0, 0.02, 1.67), 0.1, "ink", scale=(0.95, 1.15, 1.15), detail=2)
    centre = (0, -0.085, 1.66)
    at = _mask(p, centre, (0.072, 0.125), "bone", second="bone")
    for s in (-1, 1):
        for x, z, r in ((0.024, 1.69, 0.015), (0.05, 1.705, 0.012), (0.03, 1.735, 0.01), (0.054, 1.675, 0.008)):
            p.ball(at(s * x, -0.112 + x * 0.35, z), r, glow)
        horn(p, [((s * 0.022, -0.1, 1.58), 0.014), ((s * 0.04, -0.14, 1.54), 0.011), ((s * 0.012, -0.165, 1.505), 0.0)], "ink", 4)
        for k in range(3):  # A crown that is part of her
            horn(p, [((s * (0.02 + k * 0.032), -0.01 + k * 0.03, 1.765 - k * 0.015), 0.024),
                     ((s * (0.05 + k * 0.07), 0.02 + k * 0.04, 1.88 - k * 0.02), 0.018), ((s * (0.045 + k * 0.095), 0.0 + k * 0.03, 2.03 - k * 0.05), 0.0)],
                 trim, 5)
    c.add(p, rigid="Head")
    for side, s in SIDES:
        p = hb.Part("shoulder_" + side)
        for k in range(3):
            rock(p, (s * (0.18 + k * 0.055), 0.05, 1.485 - k * 0.018), (0.062, 0.075 - k * 0.008, 0.026), trim if k == 0 else gown, random.Random(k + 1),
                 points=16, rough=0.08, rot=(0, s * (0.2 + k * 0.2), 0), second="bronze" if k == 0 else "ink")
            horn(p, [((s * (0.19 + k * 0.055), 0.06, 1.5 - k * 0.018), 0.022), ((s * (0.25 + k * 0.07), 0.09, 1.63 - k * 0.05), 0.0)], trim)
        c.add(p, rigid=f"upperarm_{side}")
        p = hb.Part("bracer_" + side)
        for k in range(3):
            x = 0.53 + k * 0.075
            p.tube((s * x, arm_y(x), SHOULDER_Z), (s * (x + 0.06), arm_y(x + 0.06), SHOULDER_Z), 0.036, 0.046, trim if k == 2 else gown, sides=7)
        c.add(p, rigid=f"lowerarm_{side}")
    return c


def warden():
    """The Warden: a Pact soldier's armour, with nobody in it. The post is still kept. A banner on its back, a red
    light behind the visor, and a blade of bone and iron where the right hand was."""
    rng = random.Random(51)
    c = Creature("warden")
    iron, dark, red, glow, bone = "iron", "iron_dark", "cloth_crimson", "glow_red", "bone_old"
    f = flesh.Flesh("body")  # Mail and dark under the plates
    f.limb([((0, 0.0, 0.87), (0.15, 0.12)), ((0, 0.0, 1.05), (0.14, 0.115)), ((0, 0.01, 1.3), (0.2, 0.14)), ((0, 0.01, 1.43), (0.17, 0.115)),
            ((0, 0.0, 1.58), (0.07, 0.07))], "ink")
    arms(f, "ink", upper=1.2, fore=1.15, hand=1.2, shoulder=1.2)
    fingers(c, f, dark, bone, count=4, reach=0.13, long=0.12, thick=1.2)
    legs(f, "ink", thigh=1.2, shin=1.2, foot=1.2)
    c.body(f.sculpt(1700, voxel=0.012, smooth=3, shade=lambda p, n, colour: "hair_black" if noise.noise(p * 14) > 0 else None))
    p = hb.Part("cuirass")
    ring(p, [(1.05, 0.165, 0.135), (1.12, 0.185, 0.15), (1.28, 0.245, 0.185), (1.4, 0.24, 0.175), (1.49, 0.15, 0.12)],
         [dark, iron, iron, dark], sides=14, y=0.005, thickness=0.02)
    horn(p, [((0, -0.14, 1.07), 0.022), ((0, -0.188, 1.27), 0.03), ((0, -0.165, 1.43), 0.02)], "steel", 4)
    for a, b in (((0.03, 1.4), (0.085, 1.3)), ((0.085, 1.3), (0.05, 1.22)), ((0.05, 1.22), (0.1, 1.12))):  # What killed him
        ya, yb = -0.182 + a[0] * 0.25, -0.18 + b[0] * 0.25
        p.tube((a[0], ya, a[1]), (b[0], yb, b[1]), 0.013, 0.013, glow, sides=4)
    for k in range(3):
        ring(p, [(1.06 - k * 0.055, 0.178 + k * 0.01, 0.146 + k * 0.01), (1.0 - k * 0.055, 0.195 + k * 0.012, 0.16 + k * 0.012)],
             iron if k % 2 else dark, sides=14, y=0.005, thickness=0.018)
    ring(p, [(1.46, 0.125, 0.115), (1.56, 0.135, 0.13)], "rust", sides=10, thickness=0.02)
    c.add(p, bones=["spine_01", "spine_02", "spine_03"])
    p = hb.Part("tabard")
    cloth(p, [(1.0, 0.2, 0.17, 0.005), (0.8, 0.225, 0.19, 0.005), (0.4, 0.27, 0.23, 0.02)], red, "blood", folds=7, depth=0.13, tears=0.24, sides=28,
          seed=15)
    c.skirt(p)
    p = hb.Part("belt")
    ring(p, [(0.94, 0.215, 0.18), (1.0, 0.212, 0.178)], "leather_dark", sides=14, y=0.005, thickness=0.02)
    rock(p, (0, -0.18, 0.97), (0.05, 0.022, 0.045), "gold", rng, points=14, rough=0.06)
    c.add(p, rigid="pelvis")
    p = hb.Part("banner")  # It still carries the colours of the Pact
    p.tube((0, 0.23, 1.02), (0, 0.23, 2.12), 0.02, 0.018, "wood_dark", sides=6)
    p.tube((-0.27, 0.23, 2.0), (0.27, 0.23, 2.0), 0.014, 0.014, "wood_dark", sides=6)
    horn(p, [((0, 0.23, 2.1), 0.032), ((0, 0.23, 2.16), 0.03), ((0, 0.23, 2.3), 0.0)], "steel", 4)
    for z in (1.12, 1.4):
        p.box((0, 0.2, z), (0.07, 0.09, 0.045), dark)
    hem = [0.0, 0.16, 0.05, 0.22, 0.09, 0.27, 0.03]
    for k in range(6):  # Six strips, so that it waves
        x0, x1 = -0.24 + k * 0.08, -0.16 + k * 0.08
        rows = [(1.99, 0.0), (1.75, 0.018), (1.5, 0.03), (1.2, 0.05)]

        def point(x, i, j):
            z = rows[i][0] + (hem[j] if i == 3 else 0.0)
            return (x, 0.247 + rows[i][1] * (0.3 + 0.7 * math.sin(j * 1.9 + i * 0.8)) * abs(j - 3) / 3, z)
        for i in range(3):
            quad = [point(x0, i, k), point(x1, i, k + 1), point(x1, i + 1, k + 1), point(x0, i + 1, k)]
            front = [p.bm.verts.new(q) for q in quad]
            back = [p.bm.verts.new((q[0], q[1] + 0.012, q[2])) for q in quad]
            sigil = "gold" if i == 1 and k in (2, 3) else (red if (k + i) % 3 else "blood")
            p._paint([p.bm.faces.new(front), p.bm.faces.new(list(reversed(back)))], sigil)
            for j in range(4):
                m = (j + 1) % 4
                p._paint([p.bm.faces.new((front[m], front[j], back[j], back[m]))], red)
    c.add(p, rigid="spine_03")
    p = hb.Part("helm")
    ring(p, [(1.53, 0.1, 0.11), (1.6, 0.13, 0.145), (1.665, 0.135, 0.15)], [dark, iron], sides=10, y=-0.01, thickness=0.02)
    ring(p, [(1.695, 0.136, 0.152), (1.78, 0.122, 0.138), (1.84, 0.075, 0.09), (1.86, 0.03, 0.04)], [iron, iron, dark], sides=10, y=-0.01)
    ring(p, [(1.655, 0.112, 0.127), (1.705, 0.112, 0.127)], "ink", sides=10, y=-0.01)
    for s in (-1, 1):
        p.ball((s * 0.045, -0.128, 1.68), 0.017, glow, scale=(1.5, 0.7, 0.7))
    p.box((0, -0.158, 1.66), (0.026, 0.03, 0.2), "steel")
    for k in range(3):
        for s in (-1, 1):
            p.box((s * 0.05, -0.143, 1.625 - k * 0.022), (0.035, 0.02, 0.009), "ink", rot=(0, 0, s * 0.3))
    for s in (-1, 1):  # Not part of the helm
        horn(p, [((s * 0.1, 0.0, 1.76), 0.042), ((s * 0.21, -0.01, 1.82), 0.034), ((s * 0.27, -0.05, 1.93), 0.022), ((s * 0.25, -0.11, 2.05), 0.0)], bone, 6)
    c.add(p, rigid="Head")
    for side, s in SIDES:
        z = SHOULDER_Z
        p = hb.Part("pauldron_" + side)
        for k in range(4):
            rock(p, (s * (0.215 + k * 0.05), 0.045, 1.535 - k * 0.04), (0.105 - k * 0.006, 0.135 - k * 0.008, 0.042), iron if k % 2 == 0 else dark, rng,
                 points=24, rough=0.05, rot=(0, s * (0.2 + k * 0.17), 0), second="rust" if k == 2 else None)
        horn(p, [((s * 0.24, 0.05, 1.56), 0.04), ((s * 0.33, 0.07, 1.73), 0.0)], bone)
        p.tube((s * 0.36, arm_y(0.36), z), (s * 0.44, arm_y(0.44), z), 0.068, 0.062, iron, sides=8)
        c.add(p, rigid=f"upperarm_{side}")
        p = hb.Part("vambrace_" + side)
        rock(p, (s * 0.475, arm_y(0.475) + 0.005, z), (0.055, 0.075, 0.07), dark, rng, points=18, rough=0.06)
        p.tube((s * 0.51, arm_y(0.51), z), (s * 0.7, arm_y(0.7), z), 0.062, 0.068, iron, sides=8)
        p.tube((s * 0.69, arm_y(0.69), z), (s * 0.77, arm_y(0.77), z), 0.074, 0.085, dark, sides=8)
        c.add(p, rigid=f"lowerarm_{side}")
        p = hb.Part("cuisse_" + side)
        rock(p, (s * 0.088, -0.01, 0.76), (0.09, 0.105, 0.14), dark, rng, points=24, rough=0.06, second=iron)
        c.add(p, rigid=f"thigh_{side}")
        p = hb.Part("greave_" + side)
        rock(p, (s * 0.085, leg_y(0.5) - 0.02, 0.51), (0.066, 0.075, 0.07), iron, rng, points=18, rough=0.06)
        horn(p, [((s * 0.085, -0.05, 0.52), 0.03), ((s * 0.085, -0.11, 0.57), 0.0)], "steel", 4)
        ring(p, [(0.09, 0.062, 0.07), (0.2, 0.06, 0.066), (0.36, 0.075, 0.085), (0.46, 0.068, 0.075)], [dark, iron, iron], sides=9,
             x=s * 0.084, y=leg_y(0.28))
        c.add(p, rigid=f"calf_{side}")
        p = hb.Part("sabaton_" + side)
        for k in range(4):
            rock(p, (s * 0.088, 0.07 - k * 0.065, 0.06 - k * 0.009), (0.06 - k * 0.004, 0.055, 0.052 - k * 0.008), iron if k % 2 else dark, rng, points=16,
                 rough=0.05)
        c.add(p, rigid=f"foot_{side}")
    p = hb.Part("blade")
    y, z = arm_y(0.75), SHOULDER_Z
    blade(p, [((-0.74, y, z), 0.05), ((-0.9, y, z + 0.01), 0.085), ((-1.2, y - 0.01, z + 0.03), 0.075), ((-1.5, y - 0.025, z + 0.03), 0.06),
              ((-1.76, y - 0.04, z + 0.0), 0.002)], "bone", bone, 0.24)
    for k in range(4):
        x = 0.86 + k * 0.12
        p.box((-x, y - 0.004, z + 0.012 + k * 0.005), (0.035, 0.056, 0.185 - k * 0.008), "rust" if k % 2 else dark)
        horn(p, [((-x - 0.05, y, z - 0.055), 0.024), ((-x + 0.01, y, z - 0.15 + k * 0.012), 0.0)], bone, 4)
    c.add(p, rigid="lowerarm_r")
    return c
