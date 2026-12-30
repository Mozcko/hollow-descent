"""The beasts: what hunts on claws and blades. Crawler, Skitterer, Stalker, Lancer, and the Stalker's elder."""
import random

from brood.common import *  # noqa: F401,F403


def crawler():
    """The common brood: gaunt and pale, a blind head thrust low and forward, long arms with three claws."""
    c, f = Creature("crawler"), flesh.Flesh("body")
    skin, dark, bone = "skin_dead", "ash", "bone_old"
    # A starved waist, a deep ribcage, a hump that carries the head forward
    f.limb([((0, 0.0, 0.88), (0.115, 0.085)), ((0, 0.035, 0.98), (0.085, 0.062)), ((0, 0.055, 1.08), (0.08, 0.06)),
            ((0, 0.05, 1.2), (0.135, 0.11)), ((0, 0.06, 1.32), (0.165, 0.135)), ((0, 0.05, 1.42), (0.145, 0.11)),
            ((0, -0.01, 1.49), (0.075, 0.07))], skin)
    f.ball((0, 0.13, 1.38), 0.13, skin, scale=(1.25, 0.8, 0.95))
    for k in range(5):  # Ribs that press through the skin
        z, r = 1.16 + k * 0.05, 0.128 + 0.028 * math.sin(k / 4 * math.pi)
        f.limb([((0.02, -0.05 - r * 0.42, z - 0.03), 0.012), ((r * 0.75, -0.02 - r * 0.2, z - 0.012), 0.014),
                ((r * 1.03, 0.06, z + 0.02), 0.014), ((r * 0.6, 0.15, z + 0.045), 0.012)], bone, mirror=True, sides=6)
    f.ball((0.085, -0.02, 0.95), 0.06, skin, scale=(0.8, 1.0, 1.3), mirror=True)  # Hip bones
    # A long skull without eyes, its jaw split in two
    f.limb([((0, 0.03, 1.43), 0.085), ((0, -0.06, 1.5), 0.062), ((0, -0.13, 1.535), 0.06), ((0, -0.2, 1.56), 0.075)],
           skin)
    f.ball((0, -0.2, 1.575), 0.098, skin, scale=(0.92, 1.45, 0.82))
    f.limb([((0, -0.24, 1.57), (0.07, 0.055)), ((0, -0.34, 1.535), (0.052, 0.036)), ((0, -0.39, 1.515), (0.036, 0.024))],
           skin)
    f.limb([((0.052, -0.17, 1.52), 0.03), ((0.052, -0.27, 1.475), 0.026), ((0.024, -0.36, 1.45), 0.02)], skin, mirror=True)
    f.limb([((0.075, -0.13, 1.6), 0.02), ((0.078, -0.24, 1.6), 0.018), ((0.045, -0.32, 1.57), 0.012)], skin, mirror=True,
           sides=6)
    arms(f, skin)
    fingers(c, f, skin, bone)
    legs(f, skin)
    toes(c, f, skin, bone)
    c.body(f.sculpt(3300, voxel=0.009, smooth=3, shade=mottled(skin, dark, "skin_drowned", ends=dark)))
    p = hb.Part("spines")
    for k in range(7):
        t = k / 6
        z, y, out = 1.0 + t * 0.46, 0.1 + 0.125 * math.sin(t * math.pi * 0.86 + 0.12), 0.07 + 0.09 * math.sin(t * math.pi)
        horn(p, [((0, y - 0.02, z), 0.026), ((0, y + out * 0.6, z + out * 0.25), 0.016),
                 ((0, y + out, z + out * 0.75), 0.0)], bone)
    c.add(p, bones=SPINE)
    p = hb.Part("skull")
    p.ball((0, -0.3, 1.5), 0.05, "ink", scale=(0.95, 1.5, 0.55))
    for s in (-1, 1):
        p.ball((s * 0.05, -0.285, 1.578), 0.02, "ink", scale=(0.7, 1.2, 0.8))  # A pit where an eye would be
        for k in range(5):
            t = k / 4
            x, y = s * (0.052 - 0.028 * t), -0.25 - 0.135 * t
            p.tube((x, y, 1.52 - 0.012 * t), (x * 1.02, y - 0.008, 1.475 - 0.012 * t), 0.0085, 0.0, "teeth", sides=4)
        horn(p, [((s * 0.022, -0.35, 1.455), 0.015), ((s * 0.012, -0.4, 1.47), 0.011), ((s * 0.008, -0.42, 1.505), 0.0)],
             bone, 4)
    c.add(p, rigid="Head")
    return c


def skitterer():
    """The fast one: small and bent, plates of chitin down its back, a head of mandibles, two scythes for hands."""
    c, f = Creature("skitterer"), flesh.Flesh("body")
    skin, plate, bone = "slate", "iron_dark", "bone_old"
    f.limb([((0, 0.0, 0.88), (0.1, 0.085)), ((0, 0.05, 0.98), (0.065, 0.06)), ((0, 0.09, 1.1), (0.1, 0.095)),
            ((0, 0.12, 1.24), (0.135, 0.12)), ((0, 0.1, 1.37), (0.13, 0.105)), ((0, 0.02, 1.45), (0.08, 0.07))], skin)
    f.limb([((0, 0.05, 1.42), 0.07), ((0, -0.06, 1.47), 0.05), ((0, -0.13, 1.48), 0.055)], skin)
    f.ball((0, -0.17, 1.485), 0.088, skin, scale=(1.05, 1.25, 0.72))
    f.ball((0.1, 0.075, 1.41), 0.065, skin, scale=(1.3, 1, 0.9), mirror=True)  # Joins the arms to the trunk
    arms(f, skin, upper=0.78, fore=0.82, hand=0.85, shoulder=0.85)
    legs(f, skin, thigh=0.86, shin=0.85)
    f.limb([((0.082, 0.05, 0.5), 0.03), ((0.09, -0.035, 0.53), 0.022)], skin, mirror=True, sides=6)  # Spurs at the knees
    toes(c, f, skin, bone, count=2)
    c.body(f.sculpt(2300, voxel=0.009, smooth=3, shade=mottled(skin, plate, "stone_dark", ends=plate, back=False)))
    p = hb.Part("plates")  # Overlapping, each hooked at the end
    for k in range(6):
        t = k / 5
        z, y, w = 0.98 + t * 0.47, 0.13 + 0.105 * math.sin(t * 2.6 + 0.25), 0.1 + 0.075 * math.sin(t * math.pi)
        colour = plate if k % 2 else "slate"
        for s in (-1, 1):
            outer = [(0, y + 0.03, z + 0.06), (s * w, y - 0.035, z + 0.03), (s * w * 1.12, y - 0.01, z - 0.045),
                     (0, y + 0.075, z - 0.035)]
            hull = [Vector(q) for q in outer] + [Vector(q) + Vector((0, -0.05, 0.01)) for q in outer]
            v = [p.bm.verts.new(q) for q in hull]
            made = bmesh.ops.convex_hull(p.bm, input=v)
            p._paint([g for g in made["geom"] if isinstance(g, bmesh.types.BMFace)], colour)
        horn(p, [((0, y + 0.04, z - 0.02), 0.026), ((0, y + 0.13, z - 0.015), 0.0)], bone, 4)
    c.add(p, bones=SPINE)
    p = hb.Part("face")
    for s in (-1, 1):
        horn(p, [((s * 0.05, -0.23, 1.46), 0.022), ((s * 0.105, -0.31, 1.435), 0.017), ((s * 0.075, -0.4, 1.42), 0.011),
                 ((s * 0.02, -0.43, 1.415), 0.0)], bone)
        horn(p, [((s * 0.03, -0.25, 1.445), 0.014), ((s * 0.04, -0.32, 1.41), 0.009), ((s * 0.01, -0.35, 1.4), 0.0)],
             bone, 4)
        for k in range(3):
            p.ball((s * (0.035 + k * 0.022), -0.255 + k * 0.022, 1.505 + k * 0.008), 0.013 - k * 0.002, "poison")
        horn(p, [((s * 0.05, -0.16, 1.54), 0.012), ((s * 0.1, -0.1, 1.64), 0.007), ((s * 0.17, 0.02, 1.68), 0.0)],
             plate, 4)
    c.add(p, rigid="Head")
    for side, s in SIDES:
        p = hb.Part("scythe_" + side)
        z = SHOULDER_Z
        blade(p, [((s * 0.76, 0.035, z), 0.022), ((s * 0.9, 0.03, z + 0.035), 0.036), ((s * 1.06, 0.0, z + 0.02), 0.032),
                  ((s * 1.17, -0.045, z - 0.05), 0.02), ((s * 1.22, -0.08, z - 0.14), 0.002)], bone, "bone", 0.4)
        horn(p, [((s * 0.8, 0.02, z - 0.015), 0.014), ((s * 0.87, -0.04, z - 0.05), 0.0)], bone, 4)
        c.add(p, rigid=f"hand_{side}")
    return c


def _hunter(name, triangles, flesh_colour, sheen, big):
    """The body of the Stalkers: lean and black, wide at the shoulders, a long skull swept back."""
    c, f = Creature(name), flesh.Flesh("body")
    k = 1.16 if big else 1.0
    f.limb([((0, 0.0, 0.88), (0.1 * k, 0.08)), ((0, 0.015, 1.0), (0.074 * k, 0.062)), ((0, 0.02, 1.1), (0.085 * k, 0.072)),
            ((0, 0.03, 1.24), (0.135 * k, 0.1)), ((0, 0.04, 1.37), (0.16 * k, 0.105)), ((0, 0.02, 1.46), (0.085 * k, 0.07))],
           flesh_colour)
    f.ball((0.066 * k, -0.026, 1.345), 0.078 * k, flesh_colour, scale=(1.2, 0.5, 0.62), mirror=True)  # Chest
    f.ball((0.11 * k, 0.1, 1.33), 0.075 * k, flesh_colour, scale=(0.9, 0.6, 1.3), mirror=True)  # Shoulder blades
    for n in range(3):
        f.ball((0.035, -0.048, 1.04 + n * 0.055), 0.03, flesh_colour, scale=(1.0, 0.6, 0.8), mirror=True)
    f.limb([((0, 0.02, 1.44), 0.066 * k), ((0, -0.04, 1.52), 0.05 * k), ((0, -0.075, 1.575), 0.054 * k)], flesh_colour)
    f.limb([((0, -0.155, 1.545), (0.034, 0.026)), ((0, -0.1, 1.585), (0.062 * k, 0.056)), ((0, -0.01, 1.62), (0.074 * k, 0.066)),
            ((0, 0.1, 1.65), (0.058 * k, 0.05)), ((0, 0.22, 1.68), (0.03, 0.026))], flesh_colour)
    arms(f, flesh_colour, upper=0.98 * k, fore=1.02 * k, shoulder=1.0 * k)
    fingers(c, f, flesh_colour, "gold" if big else "gold_light", count=3, reach=0.11, long=0.11)
    legs(f, flesh_colour, thigh=1.0 * k, shin=0.95 * k)
    toes(c, f, flesh_colour, "gold" if big else "gold_light", count=2 if not big else 3)

    def shade(p, n, colour):
        v = noise.noise(p * 6)
        if n.z > 0.35 and v > 0.0 or v > 0.42:  # A cold sheen where the light falls, or it is only a hole
            return sheen
        return None
    c.body(f.sculpt(triangles, voxel=0.0095, smooth=3, shade=shade))
    return c


def stalker():
    """The ambusher: lean and black, Aurelia crystals grown out of its back and into blades along both forearms."""
    rng = random.Random(4)
    c = _hunter("stalker", 2700, "ink", "hair_black", False)
    p = hb.Part("crystals")
    for x, z, out in ((0, 1.42, 0.3), (0.07, 1.36, 0.26), (-0.075, 1.33, 0.24), (0.02, 1.25, 0.27), (-0.03, 1.16, 0.2),
                      (0.1, 1.24, 0.17), (-0.11, 1.22, 0.16), (0.03, 1.08, 0.13)):
        crystal(p, (x, 0.09 if z > 1.2 else 0.055, z), (x * 2.3 + rng.uniform(-0.02, 0.02), 0.1 + out, z + out * 0.62), 0.022 + out * 0.055,
                "gold", "gold_light")
    c.add(p, bones=["spine_01", "spine_02", "spine_03"])
    p = hb.Part("eyes")
    for s in (-1, 1):
        blade(p, [((s * 0.022, -0.146, 1.578), 0.006), ((s * 0.056, -0.112, 1.6), 0.01), ((s * 0.076, -0.05, 1.622), 0.002)],
              "gold_light", thick=0.8)
    c.add(p, rigid="Head")
    for side, s in SIDES:
        p = hb.Part("blade_" + side)
        y, z = arm_y(0.6), SHOULDER_Z
        blade(p, [((s * 0.5, y - 0.02, z + 0.03), 0.02), ((s * 0.66, y - 0.03, z + 0.075), 0.05),
                  ((s * 0.9, y - 0.045, z + 0.085), 0.045), ((s * 1.14, y - 0.06, z + 0.04), 0.002)], "gold", "gold_light", 0.26)
        for x in (0.52, 0.58, 0.64):
            crystal(p, (s * x, y + 0.02, z + 0.02), (s * (x + 0.02), y + 0.09, z + 0.1), 0.018, "gold", "gold_light")
        c.add(p, rigid=f"lowerarm_{side}")
    return c


def gilded():
    """The Stalkers' elder, gone gold with Aurelia: a mane of crystal, a mask, two blades on each arm, a tail."""
    c = _hunter("gilded", 3900, "ink", "hair_black", True)
    p = hb.Part("mane")
    for row in range(5):
        for k in range(5 - row % 2):
            a = (k - (4 - row % 2) / 2) * 0.42
            z, out = 1.13 + row * 0.077, 0.2 + row * 0.055 - abs(a) * 0.07
            base = (math.sin(a) * (0.09 + row * 0.018), 0.04 + row * 0.008 + math.cos(a) * 0.035, z)
            crystal(p, base, (base[0] + math.sin(a) * out * 0.95, base[1] + out, z + out * 0.75), 0.03 + out * 0.04,
                    "gold" if (row + k) % 2 else "bronze", "gold_light")
    c.add(p, bones=["spine_01", "spine_02", "spine_03"])
    p = hb.Part("plates")  # Gold run over its chest and shoulders, and set
    for k in range(4):
        w = 0.1 + k * 0.018
        for s in (-1, 1):
            rock(p, (s * w * 0.5, -0.075 - k * 0.008, 1.08 + k * 0.077), (w * 0.52, 0.026, 0.036), "gold",
                 random.Random(k), points=14, rough=0.08, rot=(0.15, 0, s * 0.3), second="bronze")
    c.add(p, bones=["spine_01", "spine_02", "spine_03"])
    for side, s in SIDES:
        p = hb.Part("pauldron_" + side)
        for k in range(3):
            rock(p, (s * (0.2 + k * 0.06), 0.05, SHOULDER_Z + 0.075 - k * 0.018), (0.062, 0.09 - k * 0.012, 0.032), "gold",
                 random.Random(20 + k), points=16, rough=0.1, rot=(0, s * (0.25 + k * 0.2), 0), second="bronze")
            horn(p, [((s * (0.2 + k * 0.06), 0.05, SHOULDER_Z + 0.09 - k * 0.015), 0.026),
                     ((s * (0.27 + k * 0.08), 0.08, SHOULDER_Z + 0.24 - k * 0.05), 0.0)], "gold_light")
        c.add(p, rigid=f"upperarm_{side}")
        p = hb.Part("blades_" + side)
        y, z = arm_y(0.6), SHOULDER_Z
        for dz, reach, w in ((0.055, 1.3, 0.056), (-0.06, 1.16, 0.042)):
            blade(p, [((s * 0.5, y - 0.02, z + dz * 0.6), 0.024), ((s * 0.68, y - 0.03, z + dz * 1.5), w),
                      ((s * 0.98, y - 0.05, z + dz * 1.6), w * 0.9), ((s * reach, y - 0.075, z + dz * 0.7), 0.002)],
                  "gold", "gold_light", 0.26)
        rock(p, (s * 0.6, y, z), (0.115, 0.062, 0.062), "bronze", random.Random(5), points=20, rough=0.08, second="gold")
        c.add(p, rigid=f"lowerarm_{side}")
        p = hb.Part("greave_" + side)
        rock(p, (s * 0.09, -0.012, 0.52), (0.05, 0.045, 0.075), "gold", random.Random(8), points=16, rough=0.1, second="bronze")
        horn(p, [((s * 0.09, -0.03, 0.55), 0.024), ((s * 0.1, -0.1, 0.65), 0.0)], "gold_light")
        c.add(p, rigid=f"calf_{side}")
    p = hb.Part("mask")
    rock(p, (0, -0.128, 1.59), (0.062, 0.042, 0.066), "gold", random.Random(3), points=22, rough=0.05, rot=(0.35, 0, 0),
         second="gold_light")
    for s in (-1, 1):
        blade(p, [((s * 0.016, -0.176, 1.592), 0.006), ((s * 0.05, -0.155, 1.612), 0.011), ((s * 0.066, -0.12, 1.625), 0.002)],
              "ember", thick=0.9)
        for k in range(3):  # Horns swept back
            horn(p, [((s * (0.03 + k * 0.022), -0.05 + k * 0.05, 1.655 - k * 0.012), 0.024),
                     ((s * (0.07 + k * 0.045), 0.08 + k * 0.05, 1.78 - k * 0.04), 0.016),
                     ((s * (0.09 + k * 0.07), 0.25 + k * 0.02, 1.87 - k * 0.07), 0.0)], "gold" if k else "gold_light")
    c.add(p, rigid="Head")
    p = hb.Part("tail")  # Carried low, in links, with a blade at the end
    path = [(0, 0.06, 0.93), (0, 0.2, 0.9), (0, 0.36, 0.8), (0, 0.5, 0.66), (0, 0.64, 0.53), (0, 0.79, 0.45)]
    for k, (a, b) in enumerate(zip(path, path[1:])):
        r = 0.058 - k * 0.008
        p.tube(a, b, r * 1.12, r * 0.82, "ink" if k % 2 else "hair_black", sides=7)
        mid = Vector(a).lerp(Vector(b), 0.4)
        crystal(p, mid, mid + Vector((0, 0.05, 0.12 - k * 0.012)), 0.02, "gold", "gold_light")
    blade(p, [((0, 0.77, 0.455), 0.025), ((0, 0.88, 0.43), 0.07), ((0, 1.1, 0.43), 0.002)], "gold", "gold_light", 0.25)
    c.add(p, rigid="pelvis")
    return c


def lancer():
    """Tall and gaunt, its bones outside: ribs like a cuirass, a crested skull, the right arm grown into a lance."""
    c, f = Creature("lancer"), flesh.Flesh("body")
    skin, bone = "iron_dark", "bone"
    f.limb([((0, 0.0, 0.88), (0.1, 0.08)), ((0, 0.01, 1.0), (0.064, 0.055)), ((0, 0.02, 1.12), (0.08, 0.066)),
            ((0, 0.03, 1.26), (0.12, 0.09)), ((0, 0.03, 1.38), (0.14, 0.095)), ((0, 0.01, 1.47), (0.07, 0.06))], skin)
    f.limb([((0, 0.02, 1.44), 0.058), ((0, 0.0, 1.55), 0.046), ((0, -0.01, 1.61), 0.05)], skin)
    arms(f, skin, upper=0.85, fore=0.9, hand=0.9, shoulder=0.92)
    fingers(c, f, skin, "bone_old", count=3, reach=0.12, long=0.1)
    legs(f, skin, thigh=0.92, shin=0.92)
    toes(c, f, skin, "bone_old")
    c.body(f.sculpt(2300, voxel=0.0095, smooth=3, shade=mottled(skin, "ink", "hair_black", size=5.0, back=False)))
    p = hb.Part("ribs")
    for k in range(5):
        z, r = 1.13 + k * 0.062, 0.098 + 0.045 * math.sin((k + 1) / 6 * math.pi)
        for s in (-1, 1):
            horn(p, [((0, 0.075 + r * 0.3, z + 0.05), 0.016), ((s * r * 0.95, 0.065, z + 0.03), 0.02),
                     ((s * r * 0.98, -0.02, z), 0.02), ((s * r * 0.38, -0.05 - r * 0.38, z - 0.025), 0.013)], bone, 5)
    horn(p, [((0, -0.07, 1.09), 0.03), ((0, -0.095, 1.25), 0.046), ((0, -0.08, 1.4), 0.034)], "bone_old", 5)
    for k in range(6):
        z = 1.02 + k * 0.075
        horn(p, [((0, 0.07 + 0.03 * math.sin(k * 0.6), z), 0.024), ((0, 0.16, z + 0.02), 0.0)], "bone_old", 4)
    c.add(p, bones=["spine_01", "spine_02", "spine_03"])
    p = hb.Part("skull")  # Narrow, a beak before and a crest behind
    p.tube((0, -0.035, 1.59), (0, -0.025, 1.7), 0.07, 0.074, bone, sides=8, squash=(0.9, 1.1))
    p.tube((0, -0.025, 1.7), (0, 0.01, 1.76), 0.074, 0.04, bone, sides=8, squash=(0.9, 1.1))
    horn(p, [((0, -0.07, 1.645), 0.046), ((0, -0.15, 1.59), 0.03), ((0, -0.2, 1.52), 0.0)], bone, 6)
    for s in (-1, 1):
        p.ball((s * 0.04, -0.098, 1.672), 0.021, "ink", scale=(0.9, 0.7, 0.75))
        p.ball((s * 0.04, -0.107, 1.672), 0.0095, "glow_red")
        horn(p, [((s * 0.05, -0.03, 1.6), 0.02), ((s * 0.055, -0.1, 1.55), 0.014), ((s * 0.03, -0.15, 1.525), 0.0)],
             "bone_old", 4)
    blade(p, [((0, 0.0, 1.735), 0.03), ((0, 0.1, 1.83), 0.05), ((0, 0.2, 1.95), 0.032), ((0, 0.24, 2.04), 0.002)], bone,
          "bone_old", 0.35)
    c.add(p, rigid="Head")
    p = hb.Part("lance")
    y, z = arm_y(0.72), SHOULDER_Z
    for k in range(5):  # Bones twisted into each other, then one long point
        a = k * 2 * math.pi / 5
        d = Vector((0, math.cos(a), math.sin(a)))
        e = Vector((0, math.cos(a + 1.3), math.sin(a + 1.3)))
        horn(p, [(Vector((-0.5, y, z)) + d * 0.035, 0.018), (Vector((-0.74, y, z)) + d * 0.056, 0.027),
                 (Vector((-0.98, y, z)) + e * 0.036, 0.024), (Vector((-1.22, y, z)) + e * 0.012, 0.012)], bone if k % 2 else "bone_old", 5)
    horn(p, [((-0.9, y, z), 0.036), ((-1.25, y, z), 0.032), ((-1.55, y - 0.01, z), 0.021), ((-1.82, y - 0.02, z), 0.0)], bone, 6)
    for k, x in enumerate((0.98, 1.12, 1.26)):  # Barbs, and what they last went through
        for s in (-1, 1):
            horn(p, [((-x, y, z + s * 0.02), 0.014), ((-x + 0.07, y, z + s * (0.085 - k * 0.012)), 0.0)], "bone_old", 4)
    p.tube((-1.5, y - 0.009, z), (-1.64, y - 0.013, z), 0.0255, 0.0185, "blood", sides=6)
    c.add(p, rigid="lowerarm_r")
    for side, s in SIDES:
        p = hb.Part("knee_" + side)
        horn(p, [((s * 0.084, 0.03, 0.46), 0.03), ((s * 0.084, -0.015, 0.52), 0.038), ((s * 0.084, -0.06, 0.6), 0.0)], bone, 5)
        c.add(p, rigid=f"calf_{side}")
        p = hb.Part("shoulder_" + side)
        horn(p, [((s * 0.17, 0.05, 1.45), 0.05), ((s * 0.26, 0.055, 1.505), 0.034), ((s * 0.36, 0.07, 1.6), 0.0)], bone, 6)
        c.add(p, rigid=f"upperarm_{side}")
    return c
