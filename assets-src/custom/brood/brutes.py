"""The brutes: weight, stone and fire. Carapace, Spitter, Husk, Golem, and two elders: Shellback and Colossus."""
import random

from brood.common import *  # noqa: F401,F403


def _heavy(f, colour, k=1.0, belly=1.0):
    """A thick trunk: a barrel of a chest, a belly, no neck."""
    f.limb([((0, 0.0, 0.86), (0.17 * k, 0.13 * k)), ((0, -0.005, 0.99), (0.2 * k, 0.16 * k)),
            ((0, 0.0, 1.14), (0.22 * k, 0.17 * k)), ((0, 0.03, 1.3), (0.26 * k, 0.18 * k)),
            ((0, 0.03, 1.42), (0.23 * k, 0.15 * k)), ((0, 0.0, 1.5), (0.13 * k, 0.105 * k))], colour)
    f.ball((0.095 * k, -0.1 * k, 1.31), 0.115 * k, colour, scale=(1.05, 0.55, 0.75), mirror=True)
    f.ball((0, -0.1 * k * belly, 1.06), 0.155 * k * belly, colour, scale=(1.15, 0.6, 0.85))


def _moss(rock_colour, second, amount=0.0):
    """Stone, with moss only where water would lie."""
    def shade(p, n, colour):
        if n.z > 0.5 and noise.noise(p * 4.5) > -0.1 - amount:
            return "moss_dark" if noise.noise(p * 11) < 0.1 else "moss"
        return second if noise.noise(p * 6 + Vector((3, 1, 2))) > 0.3 else None
    return shade


def carapace():
    """The shield-bearer: squat, under a shell of slate; its left forearm is a slab, its right hand a knot of bone."""
    rng = random.Random(6)
    c, f = Creature("carapace"), flesh.Flesh("body")
    skin, shell, bone = "mud", "slate", "bone_old"
    _heavy(f, skin, 0.86)
    f.limb([((0, 0.02, 1.42), 0.11), ((0, -0.09, 1.46), 0.085), ((0, -0.15, 1.46), 0.08)], skin)
    f.ball((0, -0.15, 1.475), 0.09, skin, scale=(1.1, 1.2, 0.8))
    arms(f, skin, upper=1.45, fore=1.45, hand=1.3, shoulder=1.45)
    legs(f, skin, thigh=1.35, shin=1.5, hip=0.105, foot=1.35)
    toes(c, f, skin, bone, hip=0.105, foot=1.35)
    c.body(f.sculpt(2300, voxel=0.012, smooth=4, shade=mottled(skin, "wood_dark", "dirt", back=False)))
    g = flesh.Flesh("shell")  # Bands that overlap like a woodlouse's
    for k in range(5):
        z, out = 1.02 + k * 0.135, math.sin((k + 0.9) / 5.4 * math.pi)
        g.ball((0, 0.1 + out * 0.05, z), 0.2 + out * 0.125, shell if k % 2 else "stone_dark",
               scale=(1.02, 0.66, 0.42), rot=(-0.32, 0, 0))
    g.ball((0, 0.0, 1.575), 0.14, shell, scale=(1.3, 1.25, 0.72), rot=(0.3, 0, 0))  # The lip over its head
    c.add(g.sculpt(900, voxel=0.013, smooth=1), bones=["spine_01", "spine_02", "spine_03"], blend=2)
    p = hb.Part("ridge")
    for k in range(4):
        z = 1.12 + k * 0.125
        for s in (-1, 1):
            y = 0.3 - abs(k - 1.6) * 0.022
            horn(p, [((s * 0.09, y - 0.03, z), 0.032), ((s * 0.12, y + 0.09, z + 0.05), 0.0)], bone, 5)
    c.add(p, bones=["spine_01", "spine_02", "spine_03"])
    for side, s in SIDES:
        p = hb.Part("pauldron_" + side)
        for k in range(2):
            rock(p, (s * (0.2 + k * 0.085), 0.045, 1.52 - k * 0.028), (0.085, 0.115 - k * 0.012, 0.045),
                 shell if k else "stone_dark", rng, rot=(0, s * (0.2 + k * 0.25), 0), rough=0.12, second="stone")
        c.add(p, rigid=f"upperarm_{side}")
    p = hb.Part("face")
    horn(p, [((0, -0.22, 1.485), 0.05), ((0, -0.31, 1.455), 0.033), ((0, -0.35, 1.395), 0.0)], bone, 6)
    horn(p, [((0, -0.22, 1.42), 0.032), ((0, -0.3, 1.41), 0.0)], bone, 5)
    for s in (-1, 1):
        p.ball((s * 0.052, -0.236, 1.507), 0.015, "glow_red", scale=(1, 0.7, 0.8))
    c.add(p, rigid="Head")
    p = hb.Part("slab")  # Slates grown over each other, chipped at the edge
    y, z = arm_y(0.62) - 0.085, SHOULDER_Z
    rock(p, (0.63, y, z), (0.19, 0.045, 0.29), shell, rng, points=30, rough=0.1, second="stone_dark")
    for dx, dz, w, h in ((-0.07, 0.14, 0.1, 0.11), (0.08, 0.07, 0.1, 0.13), (-0.05, -0.08, 0.11, 0.12), (0.08, -0.16, 0.09, 0.09)):
        rock(p, (0.63 + dx, y - 0.035, z + dz), (w, 0.028, h), "stone_dark", rng, points=18, rough=0.14, second="stone")
    for k in range(3):
        horn(p, [((0.53 + k * 0.1, y, z + 0.25), 0.03), ((0.53 + k * 0.1, y - 0.02, z + 0.38 - abs(k - 1) * 0.03), 0.0)], bone)
    c.add(p, rigid="lowerarm_l")
    p = hb.Part("club")
    y = arm_y(0.84)
    rock(p, (-0.88, y, z), (0.135, 0.1, 0.1), bone, rng, points=26, rough=0.18, second="bone")
    for k in range(6):
        a, x = k * math.pi / 3, 0.86 + (k % 2) * 0.06
        d = Vector((0, math.cos(a), math.sin(a)))
        horn(p, [(Vector((-x, y, z)) + d * 0.07, 0.03), (Vector((-x - 0.02, y, z)) + d * 0.19, 0.0)], "bone")
    c.add(p, rigid="hand_r")
    return c


def spitter():
    """Swollen with acid: a sac for a belly, pustules on its back, a mouth that is only a funnel."""
    c, f = Creature("spitter"), flesh.Flesh("body")
    skin, sac, glow = "moss_dark", "leaf", "poison"
    _heavy(f, skin, 0.8, belly=1.0)
    f.ball((0, -0.13, 1.13), 0.185, sac, scale=(1.08, 0.92, 1.05))
    f.ball((0, 0.13, 1.36), 0.15, skin, scale=(1.3, 0.8, 0.9))
    f.limb([((0, 0.04, 1.42), 0.1), ((0, -0.04, 1.5), 0.08), ((0, -0.1, 1.54), 0.09)], skin)
    f.ball((0, -0.09, 1.555), 0.105, skin, scale=(1.15, 1.15, 0.85))
    f.ball((0, -0.12, 1.45), 0.075, sac, scale=(1.15, 1.0, 0.9))  # A throat full of it
    f.limb([((0, -0.15, 1.535), 0.066), ((0, -0.23, 1.515), 0.052), ((0, -0.29, 1.5), 0.066)], skin)
    for x, y, z, r in ((-0.13, 0.17, 1.3, 0.06), (0.1, 0.19, 1.24, 0.055), (0.0, 0.23, 1.4, 0.07), (0.15, 0.15, 1.42, 0.05),
                       (-0.09, 0.2, 1.46, 0.045), (-0.03, 0.16, 1.13, 0.045)):
        f.ball((x, y, z), r, skin)
    arms(f, skin, upper=1.1, fore=1.2, hand=1.25)
    fingers(c, f, skin, "leaf_dark", count=3, reach=0.13, long=0.08, thick=1.25)
    legs(f, skin, thigh=1.22, shin=1.2, foot=1.3)
    toes(c, f, skin, "leaf_dark", foot=1.3)

    def shade(p, n, colour):
        v = noise.noise(p * 8)
        if colour == sac:
            return "leaf_dark" if v > 0.28 else None
        if n.z < -0.5 and p.z > 0.2:
            return "leaf_dark"
        return "moss" if v > 0.3 else None
    c.body(f.sculpt(3000, voxel=0.011, smooth=4, shade=shade))
    p = hb.Part("glow")  # The acid shows where the skin is thinnest
    for x, y, z, r in ((-0.13, 0.215, 1.31, 0.034), (0.1, 0.235, 1.24, 0.03), (0.0, 0.285, 1.41, 0.04), (0.17, 0.19, 1.43, 0.026),
                       (-0.09, 0.235, 1.475, 0.024), (0.0, -0.285, 1.12, 0.062), (0.095, -0.255, 1.19, 0.034),
                       (-0.09, -0.262, 1.05, 0.036), (-0.105, -0.235, 1.2, 0.024), (0.08, -0.262, 1.03, 0.022)):
        p.ball((x, y, z), r, glow)
    c.add(p, bones=["spine_01", "spine_02", "spine_03"])
    p = hb.Part("mouth")
    p.tube((0, -0.27, 1.505), (0, -0.305, 1.497), 0.03, 0.052, glow, sides=8)
    for k in range(8):
        a = k * math.pi / 4
        d = Vector((math.cos(a), 0, math.sin(a)))
        horn(p, [(Vector((0, -0.285, 1.5)) + d * 0.056, 0.013), (Vector((0, -0.345, 1.488)) + d * 0.05, 0.0)], "bone_old", 4)
    for s in (-1, 1):
        for k in range(2):
            p.ball((s * (0.062 + k * 0.032), -0.183 + k * 0.035, 1.59 + k * 0.022), 0.02 - k * 0.005, glow)
    c.add(p, rigid="Head")
    return c


def husk():
    """A burnt vessel about to burst: a crust of char, split, with the fire showing through."""
    rng = random.Random(21)
    c, f = Creature("husk"), flesh.Flesh("body")
    char, crust, core, fire = "ash", "ink", "ember", "flame"
    f.limb([((0, 0.0, 0.87), (0.13, 0.1)), ((0, 0.01, 0.99), (0.115, 0.095)), ((0, 0.01, 1.14), (0.155, 0.13)),
            ((0, 0.03, 1.3), (0.19, 0.15)), ((0, 0.03, 1.42), (0.17, 0.12)), ((0, 0.0, 1.5), (0.09, 0.08))], char)
    f.limb([((0, 0.0, 1.46), 0.075), ((0, -0.04, 1.55), 0.062), ((0, -0.06, 1.62), 0.082)], char)
    f.ball((0, -0.055, 1.63), 0.095, char, scale=(0.95, 1.05, 1.1))
    arms(f, char, upper=1.05, fore=1.15, hand=1.15)
    fingers(c, f, char, crust, count=3, reach=0.12, long=0.1, thick=1.15)
    legs(f, char, thigh=1.1, shin=1.1, foot=1.1)
    toes(c, f, char, crust, foot=1.1)

    def shade(p, n, colour):  # Cracks: thin bands between the plates of the crust, brighter near the heart
        v = abs(noise.noise(p * 5.5))
        near = max(0.0, 1.0 - (p - Vector((0, 0.0, 1.27))).length / 0.62)
        if v < 0.025 + near * 0.055:
            return fire if near > 0.6 and v < 0.035 else core
        return crust if noise.noise(p * 9) > 0.12 else None
    c.body(f.sculpt(3400, voxel=0.0105, smooth=3, shade=shade))
    p = hb.Part("heart")  # Its chest has already given way
    p.ball((0, -0.085, 1.27), 0.1, core, scale=(0.9, 0.6, 1.3))
    p.ball((0, -0.115, 1.27), 0.066, fire, scale=(0.8, 0.7, 1.4))
    for s in (-1, 1):
        for k in range(4):
            z = 1.15 + k * 0.075
            horn(p, [((s * 0.15, -0.055, z + 0.02), 0.026), ((s * 0.105, -0.145, z), 0.022), ((s * 0.03, -0.185, z - 0.015), 0.0)],
                 crust, 5)
    c.add(p, bones=["spine_01", "spine_02", "spine_03"])
    p = hb.Part("crust")
    for x, y, z, w in ((-0.12, 0.15, 1.36, 0.09), (0.1, 0.16, 1.28, 0.085), (-0.03, 0.165, 1.17, 0.075), (0.05, 0.13, 1.45, 0.08)):
        rock(p, (x, y, z), (w, 0.045, w * 0.9), crust, rng, points=16, second=char)
        horn(p, [((x, y + 0.02, z), 0.034), ((x * 1.4, y + 0.15, z + 0.1), 0.0)], char)
    c.add(p, bones=["spine_01", "spine_02", "spine_03"])
    for side, s in SIDES:
        p = hb.Part("shoulder_" + side)
        rock(p, (s * 0.22, 0.045, 1.49), (0.095, 0.095, 0.05), crust, rng, points=18, second=char, rot=(0, s * 0.3, 0))
        horn(p, [((s * 0.22, 0.05, 1.51), 0.036), ((s * 0.29, 0.09, 1.65), 0.0)], core)
        c.add(p, rigid=f"upperarm_{side}")
        p = hb.Part("fore_" + side)
        rock(p, (s * 0.58, arm_y(0.58), SHOULDER_Z + 0.012), (0.095, 0.058, 0.056), crust, rng, points=18, second=char)
        c.add(p, rigid=f"lowerarm_{side}")
    p = hb.Part("face")  # A cracked pot of a head, open at the top, burning
    for s in (-1, 1):
        blade(p, [((s * 0.018, -0.158, 1.635), 0.008), ((s * 0.05, -0.14, 1.655), 0.017), ((s * 0.08, -0.1, 1.675), 0.003)],
              fire, thick=0.9)
    for k in range(5):
        p.tube((-0.04 + k * 0.02, -0.128 - 0.008 * (2 - abs(k - 2)), 1.59), (-0.04 + k * 0.02, -0.15, 1.56 - (k % 2) * 0.012),
               0.009, 0.004, core, sides=4)
    for k in range(7):
        a = k * 2 * math.pi / 7
        x, y = math.cos(a), math.sin(a)
        horn(p, [((x * 0.065, -0.05 + y * 0.07, 1.69), 0.034), ((x * 0.085, -0.05 + y * 0.09, 1.78 + (k % 3) * 0.025), 0.0)],
             crust if k % 2 else char)
    for x, h in ((0.0, 0.2), (0.03, 0.13), (-0.03, 0.15)):
        horn(p, [((x, -0.045, 1.7), 0.036), ((x * 1.5, -0.03, 1.7 + h * 0.5), 0.028), ((x * 1.2, 0.0, 1.7 + h), 0.0)],
             fire if x == 0 else core)
    c.add(p, rigid="Head")
    return c


def _stones(c, rng, k, skins, trim, glow):
    """Limbs of stacked blocks, each on its own bone, with the light of what moves them in the joints."""
    main, dark = skins
    for side, s in SIDES:
        z = SHOULDER_Z
        p = hb.Part("arm_" + side)
        rock(p, (s * 0.235, 0.05, z + 0.035), (0.125 * k, 0.125 * k, 0.115 * k), main, rng, second=dark)
        rock(p, (s * 0.36, arm_y(0.36), z), (0.09, 0.08 * k, 0.08 * k), dark, rng, second=main)
        p.ball((s * 0.465, arm_y(0.465), z), 0.055 * k, glow)
        c.add(p, rigid=f"upperarm_{side}")
        p = hb.Part("fore_" + side)
        rock(p, (s * 0.59, arm_y(0.59), z), (0.115, 0.1 * k, 0.1 * k), main, rng, points=26, second=dark)
        p.tube((s * 0.68, arm_y(0.68), z), (s * 0.745, arm_y(0.745), z), 0.095 * k, 0.1 * k, trim, sides=8)
        c.add(p, rigid=f"lowerarm_{side}")
        p = hb.Part("thigh_" + side)
        rock(p, (s * 0.115, 0.0, 0.76), (0.095 * k, 0.11 * k, 0.17), main, rng, points=26, second=dark)
        p.ball((s * 0.105, 0.01, 0.55), 0.06 * k, glow)
        c.add(p, rigid=f"thigh_{side}")
        p = hb.Part("shin_" + side)
        rock(p, (s * 0.105, leg_y(0.33), 0.32), (0.09 * k, 0.1 * k, 0.185), dark, rng, points=26, second=main)
        rock(p, (s * 0.105, leg_y(0.4) - 0.075, 0.47), (0.06 * k, 0.045, 0.075), trim, rng, points=16, rough=0.1)
        c.add(p, rigid=f"calf_{side}")
        p = hb.Part("foot_" + side)
        rock(p, (s * 0.11, 0.0, 0.07), (0.1 * k, 0.15 * k, 0.075), main, rng, points=24, rough=0.14, second=dark)
        c.add(p, rigid=f"foot_{side}")


def golem():
    """A sentinel of stone: blocks that no mortar holds, only the Aurelia that burns in its joints and chest."""
    rng = random.Random(31)
    c = Creature("golem")
    stone, dark, trim, glow = "stone", "stone_dark", "bronze", "gold_light"
    p = hb.Part("hips")
    rock(p, (0, 0.01, 0.94), (0.2, 0.15, 0.105), dark, rng, second=stone)
    p.ball((0, 0.01, 1.06), 0.115, glow, scale=(1.1, 0.85, 0.7))
    c.add(p, rigid="pelvis")
    p = hb.Part("chest")
    rock(p, (0, 0.03, 1.31), (0.275, 0.19, 0.2), stone, rng, points=34, rough=0.13, second="stone_light")
    for s in (-1, 1):
        rock(p, (s * 0.13, -0.115, 1.38), (0.115, 0.07, 0.085), dark, rng, points=18, second=stone, rot=(0, s * 0.2, 0))
        rock(p, (s * 0.15, 0.17, 1.42), (0.13, 0.095, 0.11), dark, rng, points=20, second="moss_dark")
        rock(p, (s * 0.12, -0.1, 1.17), (0.09, 0.055, 0.055), dark, rng, points=14, second=stone)
    p.tube((0, -0.1, 1.275), (0, -0.205, 1.275), 0.095, 0.08, trim, sides=8)
    p.ball((0, -0.2, 1.275), 0.06, glow, scale=(1, 0.5, 1))
    c.add(p, rigid="spine_03")
    p = hb.Part("head")  # Small, and set low between the shoulders
    p.ball((0, 0.0, 1.535), 0.07, glow)
    rock(p, (0, -0.035, 1.64), (0.1, 0.105, 0.095), stone, rng, points=22, rough=0.12, second="stone_light")
    rock(p, (0, -0.085, 1.7), (0.105, 0.065, 0.035), dark, rng, points=16, rough=0.12, rot=(0.2, 0, 0))
    rock(p, (0, -0.095, 1.585), (0.07, 0.05, 0.035), dark, rng, points=14, rough=0.12)
    for s in (-1, 1):
        p.box((s * 0.04, -0.137, 1.648), (0.036, 0.03, 0.02), glow)
    c.add(p, rigid="Head")
    _stones(c, rng, 1.0, (stone, dark), trim, glow)
    for side, s in SIDES:
        p = hb.Part("fist_" + side)
        y, z = arm_y(0.84), SHOULDER_Z
        rock(p, (s * 0.88, y, z), (0.155, 0.145, 0.145), stone, rng, points=30, rough=0.16, second=dark)
        for k in range(3):
            rock(p, (s * 0.98, y - 0.05, z + (k - 1) * 0.088), (0.06, 0.075, 0.042), dark, rng, points=14, rough=0.12, second=stone)
        c.add(p, rigid=f"hand_{side}")
    return c


def shellback():
    """The Brute: an old Carapace whose shell has grown up over its head like a hill, moss and all; fists of rock."""
    rng = random.Random(11)
    c, f = Creature("shellback"), flesh.Flesh("body")
    skin, stone, bone = "dirt", "stone_dark", "bone_old"
    _heavy(f, skin, 1.16)
    f.limb([((0, 0.02, 1.42), 0.14), ((0, -0.09, 1.47), 0.11), ((0, -0.2, 1.47), 0.1)], skin)
    f.ball((0, -0.2, 1.48), 0.115, skin, scale=(1.1, 1.2, 0.8))
    f.limb([((0.07, -0.2, 1.41), 0.05), ((0.06, -0.3, 1.375), 0.042), ((0, -0.33, 1.37), 0.04)], skin, mirror=True)
    arms(f, skin, upper=2.05, fore=2.2, hand=1.6, shoulder=1.9)
    legs(f, skin, thigh=1.68, shin=2.1, hip=0.12, foot=1.8)
    toes(c, f, skin, bone, hip=0.12, foot=1.8)
    c.body(f.sculpt(3200, voxel=0.013, smooth=4, shade=mottled(skin, "wood_dark", "mud", size=5.0, back=False)))
    g = flesh.Flesh("shell")
    g.ball((0, 0.2, 1.42), 0.43, stone, scale=(1.05, 0.68, 1.06))  # The dome
    for z, count, around, up in ((1.16, 5, 0.37, 0.13), (1.36, 6, 0.43, 0.14), (1.56, 5, 0.4, 0.14), (1.74, 3, 0.25, 0.13)):
        for k in range(count):
            a = (k - (count - 1) / 2) / (count - 1) * 2.7
            g.ball((math.sin(a) * around, 0.2 + math.cos(a) * around * 0.66, z), 0.165, rng.choice([stone, stone, "stone"]),
                   scale=(0.95, 0.42, up / 0.165), rot=(-0.3, 0, -a))
    g.ball((0, -0.06, 1.72), 0.17, stone, scale=(1.5, 1.05, 0.5), rot=(0.25, 0, 0))  # Its lip, over the head
    g.ball((0.3, 0.04, 1.56), 0.14, stone, scale=(1.2, 1.1, 0.7), rot=(0, 0.45, 0), mirror=True)
    c.add(g.sculpt(2300, voxel=0.015, smooth=1, shade=_moss(stone, "slate"), symmetric=False),
          bones=["spine_02", "spine_03"], blend=2)
    p = hb.Part("horns")
    for k in range(5):
        t = k / 4
        z, y = 1.3 + t * 0.52, 0.51 - 0.24 * t * t
        horn(p, [((0, y - 0.06, z), 0.062), ((0, y + 0.08, z + 0.07), 0.037), ((0, y + 0.13, z + 0.2), 0.0)], bone, 6)
    for s in (-1, 1):
        horn(p, [((s * 0.36, 0.05, 1.6), 0.055), ((s * 0.48, 0.05, 1.69), 0.036), ((s * 0.52, 0.01, 1.84), 0.0)], bone, 6)
        horn(p, [((s * 0.27, 0.16, 1.74), 0.045), ((s * 0.35, 0.2, 1.89), 0.0)], bone, 6)
    c.add(p, bones=["spine_02", "spine_03"])
    p = hb.Part("face")
    horn(p, [((0, -0.27, 1.5), 0.062), ((0, -0.38, 1.475), 0.042), ((0, -0.43, 1.40), 0.0)], bone, 6)
    horn(p, [((0, -0.3, 1.385), 0.04), ((0, -0.375, 1.40), 0.0)], bone, 5)
    for s in (-1, 1):
        for k in range(2):
            p.ball((s * (0.055 + k * 0.038), -0.305 + k * 0.03, 1.525 + k * 0.012), 0.017 - 0.003 * k, "glow_red", scale=(1, 0.7, 0.8))
        horn(p, [((s * 0.06, -0.29, 1.38), 0.026), ((s * 0.1, -0.38, 1.4), 0.018), ((s * 0.105, -0.42, 1.49), 0.0)], "bone", 5)
    c.add(p, rigid="Head")
    for side, s in SIDES:
        p = hb.Part("fist_" + side)
        y, z = arm_y(0.84), SHOULDER_Z
        rock(p, (s * 0.89, y, z), (0.185, 0.165, 0.165), stone, rng, points=34, rough=0.16, second="slate")
        for k in range(4):
            rock(p, (s * (0.97 - (k % 2) * 0.12), y + rng.uniform(-0.1, 0.1), z + rng.uniform(-0.11, 0.11)), (0.1, 0.1, 0.09), stone,
                 rng, points=16, second="stone")
        for k in range(5):
            a = k * 2 * math.pi / 5 + 0.3
            d = Vector((0.45 * s, math.cos(a), math.sin(a))).normalized()
            b = Vector((s * 0.92, y, z))
            horn(p, [(b + d * 0.12, 0.042), (b + d * 0.29, 0.0)], bone, 5)
        c.add(p, rigid=f"hand_{side}")
    return c


def colossus():
    """The Forge Colossus: a furnace that walks. Iron and bronze plates over fire, chimneys, a hammer for an arm."""
    rng = random.Random(41)
    c = Creature("colossus")
    iron, bronze, magma, fire = "iron_dark", "bronze", "ember", "flame"
    p = hb.Part("hips")
    ring(p, [(0.84, 0.17, 0.14), (0.9, 0.225, 0.18), (0.99, 0.225, 0.18), (1.03, 0.19, 0.155)], [iron, bronze, iron], y=0.01)
    ring(p, [(1.02, 0.165, 0.135), (1.14, 0.18, 0.145)], magma, y=0.01)
    for k in range(5):  # Plates over the thighs
        a = (k - 2) * 0.62
        p.box((math.sin(a) * 0.22, -math.cos(a) * 0.17, 0.82), (0.115, 0.03, 0.17), iron if k % 2 else bronze, rot=(0, 0, a), taper=0.8)
    c.add(p, rigid="pelvis")
    p = hb.Part("furnace")
    ring(p, [(1.09, 0.2, 0.165), (1.16, 0.285, 0.21), (1.33, 0.335, 0.235), (1.45, 0.32, 0.22), (1.54, 0.2, 0.165)],
         [bronze, iron, iron, bronze], sides=12, y=0.02)
    p.tube((0, -0.12, 1.29), (0, -0.245, 1.29), 0.16, 0.15, bronze, sides=10)  # The mouth of the furnace
    p.tube((0, -0.2, 1.29), (0, -0.25, 1.29), 0.122, 0.122, fire, sides=10)
    for k in range(4):
        p.box(((k - 1.5) * 0.062, -0.258, 1.29), (0.02, 0.026, 0.24 - abs(k - 1.5) * 0.05), iron)
    p.box((0, -0.262, 1.29), (0.25, 0.022, 0.02), iron)
    for k in range(12):  # Rivets along the plate's edge
        a = k * math.pi / 6 + 0.26
        p.ball((math.cos(a) * 0.318, 0.02 + math.sin(a) * 0.222, 1.42), 0.017, bronze)
    for s in (-1, 1):
        for a, b, ra, rb, colour in (((0.17, 0.2, 1.4), (0.19, 0.24, 1.72), 0.08, 0.07, iron),
                                     ((0.19, 0.24, 1.7), (0.193, 0.247, 1.76), 0.09, 0.09, bronze),
                                     ((0.193, 0.247, 1.76), (0.2, 0.26, 1.93), 0.066, 0.072, iron),
                                     ((0.2, 0.26, 1.91), (0.202, 0.263, 1.96), 0.088, 0.088, bronze),
                                     ((0.202, 0.263, 1.95), (0.203, 0.265, 1.975), 0.066, 0.066, magma)):
            p.tube((s * a[0], a[1], a[2]), (s * b[0], b[1], b[2]), ra, rb, colour, sides=8)
        p.tube((s * 0.09, 0.24, 1.18), (s * 0.1, 0.27, 1.44), 0.036, 0.036, "rust", sides=6)  # Pipes
    for k in range(3):
        p.box((0, 0.245, 1.2 + k * 0.075), (0.14, 0.03, 0.032), magma)
    c.add(p, rigid="spine_03")
    p = hb.Part("head")  # A helm like a kiln's hood, with horns of iron
    ring(p, [(1.52, 0.1, 0.1), (1.57, 0.14, 0.14), (1.7, 0.135, 0.14), (1.77, 0.09, 0.1), (1.8, 0.03, 0.05)],
         [iron, bronze, iron, bronze], sides=8, y=-0.02)
    p.box((0, -0.152, 1.655), (0.17, 0.03, 0.03), fire)
    p.box((0, -0.16, 1.61), (0.032, 0.03, 0.1), bronze)
    for s in (-1, 1):
        for k in range(3):
            p.box((s * 0.055, -0.15, 1.612 - k * 0.022), (0.05, 0.02, 0.01), magma)
        horn(p, [((s * 0.12, -0.02, 1.7), 0.045), ((s * 0.24, -0.04, 1.76), 0.036), ((s * 0.28, -0.1, 1.9), 0.0)], iron, 6)
    c.add(p, rigid="Head")
    _stones(c, rng, 1.12, (iron, "iron"), bronze, magma)
    for side, s in SIDES:
        p = hb.Part("pauldron_" + side)
        for k in range(3):
            rock(p, (s * (0.25 + k * 0.05), 0.045, 1.56 - k * 0.065), (0.15 - k * 0.012, 0.165 - k * 0.01, 0.055), bronze if k % 2 == 0 else iron,
                 rng, points=24, rough=0.07, rot=(0, s * (0.3 + k * 0.16), 0), second="rust")
        for k in range(3):
            horn(p, [((s * 0.3, -0.06 + k * 0.1, 1.59), 0.03), ((s * 0.37, -0.075 + k * 0.12, 1.7), 0.0)], iron)
        c.add(p, rigid=f"upperarm_{side}")
    y, z = arm_y(0.84), SHOULDER_Z
    p = hb.Part("hammer")
    p.tube((-0.74, y, z), (-0.86, y, z), 0.115, 0.13, iron, sides=8)
    p.box((-0.98, y - 0.02, z), (0.25, 0.42, 0.27), bronze, taper=0.94)
    for e in (-1, 1):
        p.box((-0.98, y - 0.02 + e * 0.225, z), (0.28, 0.06, 0.3), iron)
        p.box((-0.98, y - 0.02 + e * 0.262, z), (0.2, 0.024, 0.2), magma)
    for e in (-1, 1):
        p.box((-0.98, y - 0.02 + e * 0.1, z), (0.262, 0.035, 0.285), "rust")
    p.box((-1.112, y - 0.02, z), (0.02, 0.12, 0.12), fire)
    c.add(p, rigid="hand_r")
    p = hb.Part("fist")  # The left hand is a clamp for hot iron
    p.tube((0.74, y, z), (0.87, y, z), 0.12, 0.14, iron, sides=8)
    p.ball((0.9, y, z), 0.085, magma)
    for k in range(4):
        a = k * math.pi / 2 + math.pi / 4
        d = Vector((0, math.cos(a), math.sin(a)))
        b = Vector((0.86, y, z))
        horn(p, [(b + d * 0.115, 0.048), (b + d * 0.15 + Vector((0.12, 0, 0)), 0.044), (b + d * 0.055 + Vector((0.25, 0, 0)), 0.012)],
             bronze if k % 2 else iron, 6)
    c.add(p, rigid="hand_l")
    return c
