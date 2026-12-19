"""clothes_kit - the heroes' clothes and hair, skinned to the universal rig.

Clothes come in zones, one file each, so armour can replace exactly what it covers and the game can hide the body
segments under them (see spawnHero in src/app/world/AppWorld.cpp):
- clothes_<outfit>_body: torso, hips and arms (seg_torso, seg_hips, seg_upperarm_*, seg_forearm_*)
- clothes_<outfit>_legs: thighs and shins (seg_thigh_*, seg_shin_*)
- clothes_<outfit>_feet: feet (seg_foot_*)
- clothes_rogue_hood: over the head (hidden under a helm)
Outfits: tunic (knight), rogue, robe (mage), barbarian (legs and feet only), and the knight's surcoat
(clothes_knight_surcoat, worn over any armour). Hair: hair_short, hair_long, hair_braid
(rigid to Head). Built 1.5-3 cm over the human male body (qwen-art briefs: F_characters.md); wide enough for the
other bodies because the segments underneath are hidden.

    blender -b --python assets-src/custom/clothes_kit.py -- OUT_DIR [NAME ...] [--preview DIR]
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools", "blender"))
import hd_build as hb  # noqa: E402
import rig_helper as rig  # noqa: E402
from mathutils import Vector  # noqa: E402

args = sys.argv[sys.argv.index("--") + 1:]
PREVIEW = None
if "--preview" in args:
    i = args.index("--preview")
    PREVIEW = args[i + 1]
    del args[i:i + 2]
OUT = args[0]
ONLY = set(args[1:])

ARM_Z = 1.425
TRUNK = ["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"]
BOTH = (("l", 1), ("r", -1))


def tube_path(part, points, colours, sides=10, caps=False):
    """A faceted tube through (point, radius_u, radius_w); for a vertical path u = x and w = y."""
    if isinstance(colours, str):
        colours = [colours] * (len(points) - 1)
    bm = part.bm
    rings = []
    for i, (p, ru, rw) in enumerate(points):
        p = Vector(p)
        a = Vector(points[max(i - 1, 0)][0])
        b = Vector(points[min(i + 1, len(points) - 1)][0])
        axis = (b - a).normalized()
        if abs(axis.z) > 0.9:
            u, w = Vector((1, 0, 0)), Vector((0, 1, 0))
        else:
            u = axis.cross(Vector((0, 0, 1))).normalized()
            w = axis.cross(u).normalized()
        rings.append([bm.verts.new(p + u * (math.cos(t) * ru) + w * (math.sin(t) * rw))
                      for t in (2 * math.pi * (k + 0.5) / sides for k in range(sides))])
    for k in range(len(rings) - 1):
        a, b = rings[k], rings[k + 1]
        faces = [bm.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i])) for i in range(sides)]
        part._paint(faces, colours[k])
    if caps:
        part._paint([bm.faces.new(list(reversed(rings[0])))], colours[0])
        part._paint([bm.faces.new(rings[-1])], colours[-1])


class Outfit:
    def __init__(self, name):
        hb.reset()
        self.name = name
        self.arm = rig.load_rig()
        self.pieces = []

    def add(self, part, **skin):
        ob = part.object()
        rig.skin(ob, self.arm, **skin)
        self.pieces.append(ob)

    def save(self):
        path = os.path.join(OUT, self.name + ".glb")
        rig.export(path, self.pieces, self.arm)
        print("wrote", path, "triangles", hb.triangles(self.pieces))
        if PREVIEW:
            import qpreview
            rig.load_rig(keep_body=True)
            qpreview.render(os.path.join(PREVIEW, self.name + ".png"))


# --- Shared shapes ----------------------------------------------------------------------------------------------
def shirt(o, cloth, hem_z=0.66, hem_flare=1.0, collar=None, trim=None, sleeve_end=0.05, cuff=None):
    """A long-sleeved top: the trunk down to hem_z, then the two sleeves (upper and fore separately skinned)."""
    rings = [(1.49, 0.095, 0.07, 0.03), (1.45, 0.2, 0.125, 0.02), (1.40, 0.212, 0.14, 0.015),
             (1.33, 0.214, 0.145, 0.01), (1.22, 0.2, 0.135, 0.01), (1.08, 0.175, 0.122, 0.015),
             (0.96, 0.2, 0.133, 0.012)]
    z = 0.96
    while z - 0.12 > hem_z - 1e-6:
        z -= 0.12
        t = (0.96 - z) / 0.3
        rings.append((z, (0.2 + 0.04 * t) * hem_flare, (0.135 + 0.035 * t) * hem_flare, 0.015))
    if rings[-1][0] > hem_z + 1e-6:
        t = (0.96 - hem_z) / 0.3
        rings.append((hem_z, (0.2 + 0.04 * t) * hem_flare, (0.135 + 0.035 * t) * hem_flare, 0.015))
    p = hb.Part(o.name + "_trunk")
    tube_path(p, [((0, yc, z), hw, hd) for z, hw, hd, yc in rings], cloth, sides=12)
    if trim:
        z, hw, hd, yc = rings[-1]
        tube_path(p, [((0, yc, z + 0.035), hw + 0.006, hd + 0.006), ((0, yc, z - 0.005), hw + 0.008, hd + 0.008)],
                  trim, sides=12)
    if collar:
        tube_path(p, [((0, 0.03, 1.47), 0.1, 0.075), ((0, 0.03, 1.51), 0.085, 0.068)], collar, sides=10)
    o.add(p, bones=TRUNK + ["thigh_l", "thigh_r"])
    for side, s in BOTH:
        up = hb.Part(f"{o.name}_upper_{side}")
        tube_path(up, [((s * 0.14, 0.055, ARM_Z + 0.005), 0.085, 0.085), ((s * 0.3, 0.06, ARM_Z), 0.07, 0.068),
                       ((s * 0.466, 0.066, ARM_Z), 0.058, 0.056)], cloth, sides=8)
        o.add(up, bones=[f"clavicle_{side}", f"upperarm_{side}", f"lowerarm_{side}"])
        fo = hb.Part(f"{o.name}_fore_{side}")
        end = 0.72
        tube_path(fo, [((s * 0.466, 0.066, ARM_Z), 0.058, 0.056), ((s * 0.6, 0.055, ARM_Z), 0.054, 0.05),
                       ((s * end, 0.04, ARM_Z), sleeve_end, sleeve_end * 0.95)], cloth, sides=8)
        if cuff:
            tube_path(fo, [((s * (end - 0.03), 0.04, ARM_Z), sleeve_end + 0.006, sleeve_end + 0.004),
                           ((s * (end + 0.003), 0.04, ARM_Z), sleeve_end + 0.008, sleeve_end + 0.006)], cuff, sides=8)
        o.add(fo, bones=[f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}"])


def belt(o, leather, buckle, z=1.0):
    p = hb.Part(o.name + "_belt")
    tube_path(p, [((0, 0.012, z - 0.025), 0.205, 0.138), ((0, 0.012, z + 0.025), 0.2, 0.135)], leather, sides=12)
    p.box((0, -0.128, z), (0.05, 0.012, 0.045), buckle)
    o.add(p, bones=["pelvis", "spine_01"])


def trousers(o, cloth, knee=None):
    """Both legs from the hips to the ankles, with the seat that joins them."""
    p = hb.Part(o.name + "_seat")
    tube_path(p, [((0, 0.012, 1.0), 0.192, 0.128), ((0, 0.012, 0.93), 0.198, 0.13), ((0, 0.015, 0.86), 0.16, 0.115)],
              cloth, sides=12, caps=True)
    o.add(p, bones=["pelvis", "thigh_l", "thigh_r"])
    for side, s in BOTH:
        x = s * 0.085
        th = hb.Part(f"{o.name}_thigh_{side}")
        tube_path(th, [((x, 0.0, 0.98), 0.105, 0.105), ((x, 0.015, 0.75), 0.088, 0.088),
                       ((x, 0.03, 0.5), 0.068, 0.068)], cloth, sides=9)
        if knee:
            th.ball((x, 0.0, 0.5), 0.07, knee, scale=(1.0, 0.9, 1.0))
        o.add(th, bones=["pelvis", f"thigh_{side}", f"calf_{side}"])
        sh = hb.Part(f"{o.name}_shin_{side}")
        tube_path(sh, [((x, 0.03, 0.5), 0.068, 0.068), ((x, 0.045, 0.32), 0.072, 0.072),
                       ((x, 0.056, 0.1), 0.055, 0.055)], cloth, sides=9)
        o.add(sh, bones=[f"thigh_{side}", f"calf_{side}", f"foot_{side}"])


def boots(o, leather, top=None, height=0.3, fur=False):
    for side, s in BOTH:
        x = s * 0.085
        p = hb.Part(f"{o.name}_boot_{side}")
        tube_path(p, [((x, 0.055, height), 0.068, 0.068), ((x, 0.056, 0.12), 0.06, 0.06),
                      ((x, 0.05, 0.06), 0.062, 0.07)], leather, sides=9)
        p.box((x, -0.012, 0.052), (0.115, 0.255, 0.1), leather, taper=0.85)
        p.box((x, -0.015, 0.013), (0.12, 0.265, 0.026), "leather_dark" if leather != "leather_dark" else "ink")
        if top:
            if fur:
                for k in range(8):
                    a = k * 2 * math.pi / 8
                    p.ball((x + math.cos(a) * 0.07, 0.055 + math.sin(a) * 0.07, height + 0.01), 0.035, top,
                           scale=(1.0, 1.0, 1.4))
            else:
                tube_path(p, [((x, 0.055, height - 0.03), 0.074, 0.074), ((x, 0.055, height + 0.01), 0.078, 0.078)],
                          top, sides=9)
        o.add(p, bones=[f"calf_{side}", f"foot_{side}", f"ball_{side}"])


# --- The outfits --------------------------------------------------------------------------------------------------
def outfit_tunic():
    """The knight's under-armour: a long white tunic, brown trousers and soft boots."""
    o = Outfit("clothes_tunic_body")
    shirt(o, "cloth_white", hem_z=0.7, collar="cloth_white", cuff="cloth_red")
    belt(o, "leather", "bronze")
    o.save()
    o = Outfit("clothes_tunic_legs")
    trousers(o, "wood")
    o.save()
    o = Outfit("clothes_tunic_feet")
    boots(o, "leather_dark", top="leather")
    o.save()


def outfit_rogue():
    """Dark close-fitting clothes, a short green hood over a shadowed face."""
    o = Outfit("clothes_rogue_body")
    shirt(o, "cloth_black", hem_z=0.84, collar="leather_dark", cuff="leather_dark", sleeve_end=0.045)
    belt(o, "leather_dark", "iron")
    p = hb.Part("clothes_rogue_bandolier")  # A strap across the chest with knives
    p.box((0.0, -0.148, 1.24), (0.05, 0.012, 0.5), "leather", rot=(0, 0.75, 0))
    for k in range(3):
        p.box((-0.06 + k * 0.06, -0.158, 1.18 + k * 0.06), (0.02, 0.012, 0.09), "steel", rot=(0, 0.75, 0))
    o.add(p, bones=["spine_02", "spine_03"])
    o.save()
    o = Outfit("clothes_rogue_legs")
    trousers(o, "leather_dark", knee="leather")
    o.save()
    o = Outfit("clothes_rogue_feet")
    boots(o, "leather_dark", top="leather_dark", height=0.36)
    o.save()
    o = Outfit("clothes_rogue_hood")
    p = hb.Part("clothes_rogue_hood")
    tube_path(p, [((0, 0.045, 1.5), 0.17, 0.15), ((0, 0.03, 1.58), 0.115, 0.13), ((0, 0.015, 1.7), 0.105, 0.125),
                  ((0, 0.02, 1.8), 0.09, 0.11), ((0, 0.04, 1.86), 0.04, 0.05)], "cloth_green", sides=10, caps=True)
    p.box((0, -0.098, 1.66), (0.12, 0.02, 0.16), "ink", taper=0.85)  # The face in shadow
    p.tube((0, 0.12, 1.75), (0, 0.2, 1.55), 0.05, 0.02, "cloth_green", sides=6)  # The point falls on the back
    o.add(p, bones=["Head", "neck_01", "spine_03"])
    o.save()


def outfit_robe():
    """The mage's robe: blue to the ankles with gold trim, wide sleeves, a hood down on the back."""
    o = Outfit("clothes_robe_body")
    shirt(o, "cloth_blue", hem_z=0.84, collar="gold", sleeve_end=0.085, cuff="gold")
    belt(o, "rope", "gold", z=1.02)
    p = hb.Part("clothes_robe_hood")
    p.ball((0, 0.17, 1.44), 0.13, "cloth_blue", scale=(1.15, 0.6, 0.9))
    p.ball((0, 0.2, 1.44), 0.095, "cloth_purple", scale=(1.05, 0.45, 0.75))
    o.add(p, bones=["spine_03", "neck_01"])
    o.save()
    o = Outfit("clothes_robe_legs")  # The robe's long skirt (the legs underneath are hidden)
    p = hb.Part("clothes_robe_skirt")
    tube_path(p, [((0, 0.015, 0.9), 0.215, 0.15), ((0, 0.02, 0.6), 0.25, 0.19), ((0, 0.03, 0.3), 0.28, 0.22),
                  ((0, 0.04, 0.09), 0.3, 0.24)], "cloth_blue", sides=12, caps=False)
    tube_path(p, [((0, 0.04, 0.13), 0.305, 0.245), ((0, 0.04, 0.08), 0.308, 0.248)], "gold", sides=12)
    o.add(p, bones=["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"])
    o.save()
    o = Outfit("clothes_robe_feet")
    boots(o, "leather", height=0.16)
    o.save()


def outfit_barbarian():
    """Bare-chested: hide trousers, a heavy belt with a bronze plate, fur-topped boots."""
    o = Outfit("clothes_barbarian_legs")
    trousers(o, "leather")
    belt(o, "leather_dark", "bronze", z=0.99)
    p = hb.Part("clothes_barbarian_loin")
    p.prism([(-0.1, 0.97), (0.1, 0.97), (0.08, 0.7), (-0.08, 0.7)], 0.015, "hair_brown", y=-0.145)
    p.prism([(-0.12, 0.97), (0.12, 0.97), (0.1, 0.72), (-0.1, 0.72)], 0.015, "hair_brown", y=0.17)
    o.add(p, bones=["pelvis", "thigh_l", "thigh_r"])
    o.save()
    o = Outfit("clothes_barbarian_feet")
    boots(o, "leather_dark", top="hair_brown", height=0.34, fur=True)
    o.save()


def outfit_surcoat():
    """The knight's red surcoat over its armour: sleeveless, a gold cross on the chest, split flaps to the knees,
    a gold hem, a belt and a cape. Sized over the plate cuirass (x +-0.196, y -0.16..0.183), worn in every case."""
    o = Outfit("clothes_knight_surcoat")
    p = hb.Part("clothes_knight_surcoat_body")
    rings = [(1.5, 0.1, 0.085, 0.03), (1.46, 0.19, 0.17, 0.02), (1.38, 0.215, 0.195, 0.012),
             (1.2, 0.212, 0.19, 0.012), (1.04, 0.2, 0.18, 0.012), (0.9, 0.22, 0.19, 0.012)]
    tube_path(p, [((0, yc, z), hw, hd) for z, hw, hd, yc in rings], "cloth_red", sides=12)
    p.box((0, -0.18, 1.24), (0.05, 0.01, 0.24), "gold")  # The cross
    p.box((0, -0.181, 1.28), (0.16, 0.01, 0.05), "gold")
    tube_path(p, [((0, 0.012, 0.955), 0.225, 0.195), ((0, 0.012, 1.0), 0.222, 0.192)], "leather", sides=12)
    p.box((0, -0.185, 0.977), (0.05, 0.012, 0.045), "gold")  # Buckle
    o.add(p, bones=TRUNK)
    for side, s in BOTH:  # Flaps: front and back halves follow each thigh
        p = hb.Part(f"clothes_knight_surcoat_flaps_{side}")
        x0, x1 = s * 0.008, s * 0.2
        lo, hi = sorted((x0, x1))
        for y in (-0.19, 0.2):
            p.prism([(lo, 0.5), (hi, 0.52), (hi + s * 0.01 if s > 0 else hi, 0.91), (lo, 0.91)]
                    if s > 0 else [(lo, 0.52), (hi, 0.5), (hi, 0.91), (lo - 0.01, 0.91)], 0.012, "cloth_red", y=y)
            p.box(((lo + hi) / 2, y, 0.52), (0.195, 0.016, 0.04), "gold")  # Hem
        o.add(p, bones=["pelvis", f"thigh_{side}"])
    p = hb.Part("clothes_knight_surcoat_cape")
    p.prism([(-0.2, 1.46), (0.2, 1.46), (0.27, 1.0), (0.3, 0.52), (-0.3, 0.52), (-0.27, 1.0)], 0.014,
            "cloth_crimson", y=0.245)
    p.box((0, 0.24, 1.46), (0.42, 0.04, 0.04), "gold")  # Where it clasps at the shoulders
    o.add(p, bones=["spine_03", "spine_02", "spine_01"])
    o.save()


# --- Hair -----------------------------------------------------------------------------------------------------------
def hair(name, colour, build):
    o = Outfit(name)
    p = hb.Part(name)
    build(p, colour)
    o.add(p, rigid="Head")
    o.save()


def cap(p, colour):
    """Close-cropped: a faceted cap over the skull, above the brow and ears."""
    p.ball((0, 0.022, 1.738), 0.1, colour, scale=(0.9, 1.06, 0.8), detail=2)
    for s in (-1, 1):  # Sideburns
        p.box((s * 0.074, 0.0, 1.66), (0.014, 0.03, 0.06), colour)


def long_hair(p, colour):
    cap(p, colour)
    p.ball((0, -0.045, 1.775), 0.06, colour, scale=(1.4, 0.6, 0.45))  # The parting falls to both sides
    tube_path(p, [((0, 0.06, 1.76), 0.095, 0.075), ((0, 0.075, 1.6), 0.105, 0.075), ((0, 0.085, 1.45), 0.115, 0.06)],
              colour, sides=10, caps=True)
    for s in (-1, 1):  # Locks in front of the ears
        p.tube((s * 0.082, -0.01, 1.74), (s * 0.095, 0.0, 1.5), 0.025, 0.018, colour, sides=5)


def braid(p, colour):
    p.box((0, 0.02, 1.79), (0.05, 0.2, 0.04), colour)  # Crest over shaved sides
    p.ball((0, 0.06, 1.77), 0.05, colour, scale=(0.7, 1.2, 0.8))
    z, y = 1.7, 0.11
    for k in range(6):  # The braid, bead by bead down the back
        p.ball((0, y + k * 0.004, z - k * 0.055), 0.026 - k * 0.002, colour, scale=(1.0, 0.85, 1.2))
    p.tube((0, y + 0.03, z - 0.34), (0, y + 0.03, z - 0.4), 0.02, 0.0, "bronze", sides=5)


BUILDS = {
    "tunic": outfit_tunic, "rogue": outfit_rogue, "robe": outfit_robe, "barbarian": outfit_barbarian,
    "surcoat": outfit_surcoat,
    "hair_short": lambda: hair("hair_short", "hair_brown", cap),
    "hair_long": lambda: hair("hair_long", "hair_black", long_hair),
    "hair_braid": lambda: hair("hair_braid", "hair_red", braid),
}
for name, build in BUILDS.items():
    if not ONLY or name in ONLY:
        build()
