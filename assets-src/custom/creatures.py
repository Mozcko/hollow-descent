"""creatures - the abyss's brood on the universal rig (docs/LORE.md): never like the playable characters.

They reuse the humanoid skeleton and its animations, but not its shape: heads sunk low and forward, long arms ending
in claws, plates and crystals, no faces. Each is one skinned mesh.

    blender -b --python assets-src/custom/creatures.py -- OUT_DIR [NAME ...]   (NAME: crawler, carapace, stalker, echo, shellback,
                                                                     matron, gilded, warden)
Writes OUT_DIR/crt_<name>.glb and a preview next to it (crt_<name>_0..2.png).
"""
import math
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools", "blender"))
import hd_build as hb  # noqa: E402
import rig_helper as rig  # noqa: E402
from mathutils import Vector  # noqa: E402

args = sys.argv[sys.argv.index("--") + 1:]
OUT = args[0]
ONLY = set(args[1:])

SHOULDER_Z = 1.425  # The T-pose arms run along +-X at this height


# --- Geometry helpers -------------------------------------------------------------------------------------------
def tube_path(part, points, colours, sides=8, caps=True):
    """A faceted tube through (point, radius_u, radius_w) along a polyline; rings face along the path.
    colours: one colour or one per band."""
    if isinstance(colours, str):
        colours = [colours] * (len(points) - 1)
    bm = part.bm
    rings = []
    for i, (p, ru, rw) in enumerate(points):
        p = Vector(p)
        a = Vector(points[max(i - 1, 0)][0])
        b = Vector(points[min(i + 1, len(points) - 1)][0])
        axis = (b - a).normalized()
        ref = Vector((0, 0, 1)) if abs(axis.z) < 0.9 else Vector((0, 1, 0))
        u = axis.cross(ref).normalized()
        w = axis.cross(u).normalized()
        ring = []
        for k in range(sides):
            t = 2 * math.pi * (k + 0.5) / sides
            ring.append(bm.verts.new(p + u * (math.cos(t) * ru) + w * (math.sin(t) * rw)))
        rings.append(ring)
    for k in range(len(rings) - 1):
        a, b = rings[k], rings[k + 1]
        faces = [bm.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i])) for i in range(sides)]
        part._paint(faces, colours[k])
    if caps:
        part._paint([bm.faces.new(list(reversed(rings[0])))], colours[0])
        part._paint([bm.faces.new(rings[-1])], colours[-1])


def spike(part, base, tip, radius, colour, sides=4):
    part.tube(base, tip, radius, 0.0, colour, sides=sides)


class Creature:
    def __init__(self, name):
        hb.reset()
        self.name = name
        self.arm = rig.load_rig()
        self.pieces = []

    def add(self, part, **skin):
        ob = part.object()
        ob.name = "seg_" + part.name  # Never a bone's name: the game finds joints by name
        rig.skin(ob, self.arm, **skin)
        self.pieces.append(ob)
        return ob

    def save(self):
        path = os.path.join(OUT, f"crt_{self.name}.glb")
        rig.export(path, self.pieces, self.arm)
        print("wrote", path, "triangles", hb.triangles(self.pieces))
        import qpreview

        qpreview.render(os.path.join(OUT, f"crt_{self.name}.png"))


def arms(c, sides, upper, fore, colour, claws, claw_colour, claw_len, hand_r=0.04):
    """Both arms: upper/fore are lists of (x, radius) along the T-pose arm; claws: number of claws per hand."""
    for side, s in sides:
        p = hb.Part(f"upperarm_{side}")
        tube_path(p, [((s * x, 0.02, SHOULDER_Z), r, r * 0.95) for x, r in upper], colour)
        c.add(p, bones=[f"clavicle_{side}", f"upperarm_{side}", f"lowerarm_{side}"])
        p = hb.Part(f"forearm_{side}")
        tube_path(p, [((s * x, 0.02, SHOULDER_Z), r, r * 0.95) for x, r in fore], colour)
        c.add(p, bones=[f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}"])
        p = hb.Part(f"hand_{side}")
        x0 = fore[-1][0]
        p.ball((s * (x0 + 0.03), 0.0, SHOULDER_Z), hand_r, colour, scale=(1.3, 1.0, 0.7))
        for k in range(claws):  # Claws fan forward (-Y) and out
            off = (k - (claws - 1) / 2) * 0.035
            a = (s * (x0 + 0.05), off - 0.01, SHOULDER_Z - 0.005)
            m = (s * (x0 + 0.05 + claw_len * 0.6), off - 0.04, SHOULDER_Z - 0.02)
            t = (s * (x0 + 0.05 + claw_len), off - 0.1, SHOULDER_Z - 0.06)
            p.tube(a, m, 0.014, 0.011, claw_colour, sides=4)
            p.tube(m, t, 0.011, 0.0, claw_colour, sides=4)
        c.add(p, rigid=f"hand_{side}")


def legs(c, thigh, shin, colour, toes, toe_colour, hip_x=0.09):
    """Both legs: thigh/shin are lists of (z, radius, y)."""
    for side, s in (("l", 1), ("r", -1)):
        p = hb.Part(f"thigh_{side}")
        tube_path(p, [((s * hip_x, y, z), r, r) for z, r, y in thigh], colour)
        c.add(p, bones=["pelvis", f"thigh_{side}", f"calf_{side}"])
        p = hb.Part(f"shin_{side}")
        tube_path(p, [((s * hip_x, y, z), r, r) for z, r, y in shin], colour)
        c.add(p, bones=[f"thigh_{side}", f"calf_{side}", f"foot_{side}"])
        p = hb.Part(f"foot_{side}")
        p.ball((s * hip_x, 0.02, 0.05), 0.055, colour, scale=(1.0, 1.3, 0.8))
        for k in range(toes):  # Long toes splayed forward
            off = (k - (toes - 1) / 2) * 0.05
            p.tube((s * hip_x + off, -0.02, 0.04), (s * hip_x + off * 1.6, -0.19, 0.0), 0.022, 0.006, toe_colour,
                   sides=4)
        c.add(p, bones=[f"calf_{side}", f"foot_{side}", f"ball_{side}"])


BOTH = (("l", 1), ("r", -1))


# --- The brood ----------------------------------------------------------------------------------------------------
def crawler():
    """The common brood: gaunt and pale, a blind head thrust low and forward, long arms with three claws."""
    c = Creature("crawler")
    skin, dark, bone = "skin_dead", "ash", "bone_old"
    p = hb.Part("trunk")  # A narrow, arched trunk: the chest bulges at the back
    tube_path(p, [((0, 0.02, 0.86), 0.09, 0.07), ((0, 0.04, 1.0), 0.11, 0.08), ((0, 0.07, 1.16), 0.1, 0.09),
                  ((0, 0.09, 1.3), 0.15, 0.12), ((0, 0.07, 1.42), 0.14, 0.1), ((0, 0.0, 1.47), 0.06, 0.05)],
              [dark, skin, skin, skin, skin], sides=10)
    for k in range(4):  # Ribs showing through the skin
        z = 1.18 + k * 0.055
        for s in (-1, 1):
            p.box((s * 0.07, -0.0 + k * 0.004, z), (0.1, 0.03, 0.018), bone, rot=(0, s * 0.35, 0))
    for k in range(6):  # A ridge of spines down the back
        z = 0.98 + k * 0.08
        y = 0.12 + math.sin(k / 5 * math.pi) * 0.08
        spike(p, (0, y, z), (0, y + 0.13 - k * 0.008, z + 0.06), 0.03, bone)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("head")  # Sunk low in front of the shoulders: no eyes, a split jaw full of teeth
    tube_path(p, [((0, 0.02, 1.45), 0.045, 0.045), ((0, -0.06, 1.5), 0.07, 0.07), ((0, -0.15, 1.52), 0.09, 0.085),
                  ((0, -0.25, 1.5), 0.07, 0.065), ((0, -0.31, 1.47), 0.03, 0.03)], [skin, skin, skin, skin], sides=8)
    for s in (-1, 1):  # Mandibles
        p.tube((s * 0.05, -0.2, 1.46), (s * 0.03, -0.33, 1.42), 0.02, 0.005, bone, sides=4)
    p.box((0, -0.27, 1.475), (0.08, 0.09, 0.012), "ink")  # The mouth's slit
    for k in range(5):
        p.tube((-0.03 + k * 0.015, -0.3, 1.48), (-0.03 + k * 0.015, -0.31, 1.465), 0.005, 0.0, "teeth", sides=3)
    for s in (-1, 1):  # Pits where eyes would be
        p.box((s * 0.045, -0.24, 1.53), (0.025, 0.02, 0.012), "ink")
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.12, 0.05), (0.3, 0.038), (0.47, 0.032)], [(0.47, 0.032), (0.62, 0.03), (0.78, 0.022)], skin,
         3, bone, 0.2, hand_r=0.035)
    legs(c, [(0.95, 0.07, 0.03), (0.75, 0.05, -0.02), (0.52, 0.035, -0.03)],
         [(0.52, 0.035, -0.03), (0.3, 0.04, 0.06), (0.08, 0.025, 0.07)], skin, 3, bone)
    c.save()


def carapace():
    """The shield-bearer: a squat thing under a stone shell, its left forearm grown into a slab."""
    c = Creature("carapace")
    flesh, shell, edge = "mud", "slate", "stone_dark"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.0, 0.85), 0.14, 0.11), ((0, 0.0, 1.0), 0.18, 0.14), ((0, 0.02, 1.18), 0.22, 0.16),
                  ((0, 0.04, 1.36), 0.25, 0.16), ((0, 0.02, 1.46), 0.16, 0.1)], flesh, sides=10)
    p.ball((0, 0.12, 1.22), 0.34, shell, scale=(1.05, 0.6, 1.0), detail=2)  # The back shell
    for k in range(4):  # Ridges across the shell
        z = 1.0 + k * 0.13
        p.box((0, 0.31 - abs(k - 1.5) * 0.02, z), (0.5 - abs(k - 1.5) * 0.08, 0.05, 0.04), edge)
    for s in (-1, 1):
        p.ball((s * 0.24, 0.02, 1.43), 0.12, shell, scale=(1.2, 1.0, 0.7))  # Shoulder plates
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])
    p = hb.Part("head")  # Barely a head: a beaked lump under the shell's lip
    p.ball((0, -0.08, 1.48), 0.1, flesh, scale=(1.0, 1.2, 0.8))
    p.tube((0, -0.16, 1.48), (0, -0.27, 1.42), 0.05, 0.0, "bone_old", sides=5)
    p.ball((0, 0.0, 1.56), 0.13, shell, scale=(1.2, 1.1, 0.5))
    for s in (-1, 1):
        p.box((s * 0.05, -0.17, 1.51), (0.025, 0.01, 0.012), "glow_red")
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.15, 0.08), (0.3, 0.07), (0.47, 0.06)], [(0.47, 0.06), (0.62, 0.065), (0.76, 0.05)], flesh,
         2, "bone_old", 0.12, hand_r=0.06)
    p = hb.Part("slab")  # The left forearm's shield: a slab of shell
    p.box((0.62, -0.08, SHOULDER_Z), (0.34, 0.07, 0.5), shell)
    p.box((0.62, -0.12, SHOULDER_Z), (0.26, 0.02, 0.38), edge)
    for k in range(3):
        spike(p, (0.52 + k * 0.1, -0.11, SHOULDER_Z + 0.22), (0.52 + k * 0.1, -0.13, SHOULDER_Z + 0.33), 0.03,
              "bone_old")
    c.add(p, rigid="lowerarm_l")
    p = hb.Part("club")  # The right hand ends in a knot of bone
    p.ball((-0.86, 0.0, SHOULDER_Z), 0.1, "bone_old", scale=(1.3, 1.0, 1.0))
    for a in range(5):
        t = a * 2 * math.pi / 5
        spike(p, (-0.88, math.cos(t) * 0.07, SHOULDER_Z + math.sin(t) * 0.07),
              (-0.9, math.cos(t) * 0.17, SHOULDER_Z + math.sin(t) * 0.17), 0.03, "bone")
    c.add(p, rigid="hand_r")
    legs(c, [(0.95, 0.1, 0.0), (0.75, 0.09, -0.01), (0.52, 0.07, -0.01)],
         [(0.52, 0.07, -0.01), (0.3, 0.075, 0.02), (0.08, 0.06, 0.03)], flesh, 3, "bone_old", hip_x=0.11)
    c.save()


def stalker():
    """The ambusher: lean and black, Aurelia crystals grown into blades along both forearms."""
    rng = random.Random(4)
    c = Creature("stalker")
    flesh, crystal, glow = "ink", "gold_light", "gold"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.02, 0.86), 0.08, 0.07), ((0, 0.02, 1.02), 0.09, 0.07), ((0, 0.04, 1.2), 0.12, 0.09),
                  ((0, 0.04, 1.36), 0.15, 0.1), ((0, 0.01, 1.46), 0.07, 0.06)], flesh, sides=8)
    for _ in range(7):  # Crystals breaking out of the back
        x, z = rng.uniform(-0.1, 0.1), rng.uniform(1.05, 1.4)
        spike(p, (x, 0.08, z), (x * 2.2, 0.28 + rng.uniform(0, 0.1), z + rng.uniform(0.04, 0.16)),
              rng.uniform(0.025, 0.04), rng.choice([crystal, glow]), sides=5)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("head")  # A long skull swept back, one glowing slit
    tube_path(p, [((0, -0.08, 1.56), 0.04, 0.04), ((0, -0.02, 1.6), 0.07, 0.075), ((0, 0.08, 1.63), 0.06, 0.06),
                  ((0, 0.22, 1.66), 0.025, 0.025)], flesh, sides=8)
    p.box((0, -0.075, 1.6), (0.09, 0.02, 0.014), crystal)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.12, 0.045), (0.3, 0.036), (0.47, 0.03)], [(0.47, 0.03), (0.62, 0.032), (0.77, 0.024)], flesh,
         2, flesh, 0.1, hand_r=0.032)
    for side, s in BOTH:  # Crystal blades from elbow to past the fist
        p = hb.Part(f"blade_{side}")
        p.tube((s * 0.5, -0.03, SHOULDER_Z + 0.03), (s * 0.78, -0.05, SHOULDER_Z + 0.05), 0.03, 0.035, crystal,
               sides=4, squash=(1.0, 0.3))
        p.tube((s * 0.78, -0.05, SHOULDER_Z + 0.05), (s * 1.08, -0.06, SHOULDER_Z + 0.02), 0.035, 0.0, crystal,
               sides=4, squash=(1.0, 0.3))
        c.add(p, rigid=f"lowerarm_{side}")
    legs(c, [(0.95, 0.06, 0.02), (0.75, 0.05, -0.02), (0.52, 0.035, -0.02)],
         [(0.52, 0.035, -0.02), (0.3, 0.04, 0.05), (0.08, 0.025, 0.06)], flesh, 2, crystal)
    c.save()


def echo():
    """The caster: a thin shape of memory in rags, a hollow mask where the face should be."""
    rng = random.Random(9)
    c = Creature("echo")
    body, glow, rags = "soul_deep", "soul", "cloth_black"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.0, 0.9), 0.08, 0.06), ((0, 0.0, 1.1), 0.08, 0.06), ((0, 0.0, 1.3), 0.12, 0.08),
                  ((0, 0.0, 1.45), 0.06, 0.05)], body, sides=8)
    p.ball((0, -0.04, 1.28), 0.05, glow)  # A light where the heart was
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("rags")  # Tattered shroud from the shoulders to the shins
    tube_path(p, [((0, 0.02, 1.47), 0.2, 0.14), ((0, 0.02, 1.2), 0.17, 0.12), ((0, 0.02, 0.9), 0.2, 0.15)], rags,
              sides=10, caps=False)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r"])
    p = hb.Part("skirt")
    tube_path(p, [((0, 0.02, 0.92), 0.2, 0.15), ((0, 0.02, 0.6), 0.25, 0.2), ((0, 0.04, 0.32), 0.3, 0.24)], rags,
              sides=10, caps=False)
    for k in range(10):  # Torn strips at the hem
        a = k * 2 * math.pi / 10
        x, y = math.cos(a) * 0.28, 0.04 + math.sin(a) * 0.22
        p.box((x, y, 0.27 - rng.uniform(0, 0.1)), (0.08, 0.02, 0.14), rags, rot=(0, 0, a + math.pi / 2))
    c.add(p, bones=["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"])
    p = hb.Part("head")  # A cracked white mask with no features but two holes of light
    p.ball((0, 0.0, 1.66), 0.1, body, scale=(0.9, 1.0, 1.15))
    p.ball((0, -0.05, 1.66), 0.1, "bone", scale=(0.85, 0.45, 1.1))
    for s in (-1, 1):
        p.ball((s * 0.035, -0.095, 1.68), 0.018, glow, scale=(1.0, 0.5, 1.4))
    for k in range(5):  # A broken crown of floating shards
        a = k * 2 * math.pi / 5
        spike(p, (math.cos(a) * 0.12, math.sin(a) * 0.12, 1.8), (math.cos(a) * 0.16, math.sin(a) * 0.16, 1.95),
              0.02, glow)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.12, 0.035), (0.3, 0.03), (0.47, 0.025)], [(0.47, 0.025), (0.62, 0.024), (0.76, 0.018)], body,
         4, glow, 0.16, hand_r=0.03)
    legs(c, [(0.95, 0.05, 0.0), (0.75, 0.04, 0.0), (0.52, 0.03, 0.0)],
         [(0.52, 0.03, 0.0), (0.3, 0.03, 0.02), (0.08, 0.02, 0.02)], body, 0, glow)
    c.save()


# --- Their elders: the bosses (the game scales them up) ----------------------------------------------------------
def shellback():
    """The Brute: an old Carapace whose shell has grown over its head, both fists grown into boulders."""
    rng = random.Random(11)
    c = Creature("shellback")
    flesh, shell, edge, moss = "dirt", "stone_dark", "stone", "moss_dark"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.0, 0.85), 0.17, 0.13), ((0, 0.0, 1.0), 0.21, 0.16), ((0, 0.02, 1.18), 0.25, 0.18),
                  ((0, 0.04, 1.36), 0.28, 0.18), ((0, 0.02, 1.46), 0.18, 0.12)], flesh, sides=10)
    p.ball((0, 0.26, 1.38), 0.42, shell, scale=(1.05, 0.6, 1.05), detail=2)  # The shell, up over the head
    for k in range(5):  # Plates and moss on the hump
        z = 1.05 + k * 0.14
        p.box((0, 0.5 - abs(k - 2) * 0.05, z), (0.56 - abs(k - 2) * 0.1, 0.06, 0.05), edge)
    for _ in range(9):
        x, z = rng.uniform(-0.3, 0.3), rng.uniform(1.2, 1.7)
        p.ball((x, 0.48, z), rng.uniform(0.04, 0.07), moss, scale=(1.0, 0.5, 0.7))
    for k in range(4):  # Horns along the shell's ridge
        z = 1.45 + k * 0.08
        spike(p, (0, 0.42 - k * 0.04, z), (0, 0.58 - k * 0.06, z + 0.2), 0.05, "bone_old", sides=5)
    for s in (-1, 1):
        p.ball((s * 0.3, 0.02, 1.45), 0.15, shell, scale=(1.2, 1.0, 0.8))
        spike(p, (s * 0.36, 0.02, 1.52), (s * 0.5, 0.06, 1.72), 0.05, "bone_old", sides=5)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])
    p = hb.Part("head")  # Sunk under the shell's lip: a beak and a row of red eyes
    p.ball((0, -0.12, 1.47), 0.11, flesh, scale=(1.1, 1.2, 0.8))
    p.tube((0, -0.2, 1.47), (0, -0.34, 1.39), 0.06, 0.0, "bone_old", sides=5)
    for k in range(4):
        p.box(((k - 1.5) * 0.04, -0.21, 1.52), (0.022, 0.01, 0.014), "glow_red")
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.15, 0.1), (0.3, 0.09), (0.47, 0.075)], [(0.47, 0.075), (0.6, 0.085), (0.72, 0.07)], flesh,
         0, "bone_old", 0.1, hand_r=0.07)
    for side, s in BOTH:  # Fists of stone
        p = hb.Part(f"fist_{side}")
        p.ball((s * 0.86, 0.0, SHOULDER_Z), 0.17, shell, scale=(1.2, 1.0, 1.0), detail=1)
        for a in range(4):
            t = a * math.pi / 2 + 0.4
            spike(p, (s * 0.9, math.cos(t) * 0.12, SHOULDER_Z + math.sin(t) * 0.12),
                  (s * 0.95, math.cos(t) * 0.24, SHOULDER_Z + math.sin(t) * 0.24), 0.04, "bone_old")
        c.add(p, rigid=f"hand_{side}")
    legs(c, [(0.95, 0.12, 0.0), (0.75, 0.11, -0.01), (0.52, 0.085, -0.01)],
         [(0.52, 0.085, -0.01), (0.3, 0.09, 0.02), (0.08, 0.075, 0.03)], flesh, 3, "bone_old", hip_x=0.12)
    c.save()


def matron():
    """The Hexer: the Echo that remembers for the others - three masks, a wheel of shards, long fingers."""
    rng = random.Random(13)
    c = Creature("matron")
    body, glow, rags, mask = "soul_deep", "curse", "cloth_black", "bone"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.0, 0.9), 0.08, 0.06), ((0, 0.0, 1.1), 0.09, 0.07), ((0, 0.0, 1.3), 0.13, 0.09),
                  ((0, 0.0, 1.45), 0.07, 0.05)], body, sides=8)
    p.ball((0, -0.05, 1.28), 0.06, glow)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("robe")  # A long, flared shroud to the floor, with a high collar
    tube_path(p, [((0, 0.02, 1.62), 0.16, 0.13), ((0, 0.02, 1.47), 0.24, 0.17), ((0, 0.02, 1.2), 0.2, 0.14),
                  ((0, 0.02, 0.92), 0.24, 0.18)], [rags, rags, rags], sides=12, caps=False)
    c.add(p, bones=["spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r"])
    p = hb.Part("skirt")
    tube_path(p, [((0, 0.02, 0.94), 0.24, 0.18), ((0, 0.04, 0.5), 0.34, 0.28), ((0, 0.06, 0.12), 0.44, 0.38)],
              rags, sides=12, caps=False)
    for k in range(14):
        a = k * 2 * math.pi / 14
        p.box((math.cos(a) * 0.42, 0.06 + math.sin(a) * 0.36, 0.08 - rng.uniform(0, 0.06)), (0.1, 0.02, 0.12), rags,
              rot=(0, 0, a + math.pi / 2))
    c.add(p, bones=["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"])
    p = hb.Part("head")  # Three masks around one head, a wheel of shards behind it
    p.ball((0, 0.0, 1.68), 0.1, body, scale=(0.9, 1.0, 1.2))
    for k, a in enumerate((-0.9, 0.0, 0.9)):
        dx, dy = math.sin(a) * 0.07, -math.cos(a) * 0.07
        p.ball((dx, dy, 1.68), 0.085, mask, scale=(0.8, 0.4, 1.1))
        for s in (-1, 1):
            ex = dx + math.cos(a) * s * 0.03
            ey = dy - math.cos(a) * 0.03 + math.sin(a) * s * 0.03
            p.ball((ex, ey, 1.7), 0.014, glow, scale=(1.0, 0.6, 1.4))
    for k in range(12):
        a = k * 2 * math.pi / 12
        cx, cz = math.cos(a) * 0.3, 1.72 + math.sin(a) * 0.3
        spike(p, (cx * 0.8, 0.14, 1.72 + (cz - 1.72) * 0.8), (cx * 1.15, 0.16, 1.72 + (cz - 1.72) * 1.15), 0.025,
              glow if k % 2 else "soul")
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.12, 0.035), (0.3, 0.03), (0.47, 0.026)], [(0.47, 0.026), (0.62, 0.024), (0.76, 0.018)], body,
         5, glow, 0.26, hand_r=0.03)
    legs(c, [(0.95, 0.05, 0.0), (0.75, 0.04, 0.0), (0.52, 0.03, 0.0)],
         [(0.52, 0.03, 0.0), (0.3, 0.03, 0.02), (0.08, 0.02, 0.02)], body, 0, glow)
    c.save()


def gilded():
    """The Stalker boss: a Crystal Stalker gone gold with Aurelia - a crystal mane, four blades and a tail."""
    rng = random.Random(17)
    c = Creature("gilded")
    flesh, plate, crystal = "ink", "bronze", "gold_light"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.02, 0.86), 0.09, 0.08), ((0, 0.02, 1.02), 0.1, 0.08), ((0, 0.04, 1.2), 0.13, 0.1),
                  ((0, 0.04, 1.36), 0.17, 0.11), ((0, 0.01, 1.46), 0.08, 0.06)], flesh, sides=8)
    for k in range(4):  # Gold plates over the chest
        p.box((0, -0.08 + k * 0.004, 1.12 + k * 0.08), (0.2 - k * 0.01, 0.03, 0.06), plate, rot=(0.15, 0, 0))
    for _ in range(14):  # The mane of crystals
        x, z = rng.uniform(-0.14, 0.14), rng.uniform(1.15, 1.5)
        spike(p, (x, 0.09, z), (x * 2.4, 0.34 + rng.uniform(0, 0.16), z + rng.uniform(0.08, 0.24)),
              rng.uniform(0.03, 0.05), rng.choice([crystal, "gold"]), sides=5)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("tail")  # A crystal-tipped tail, carried low
    tube_path(p, [((0, 0.1, 0.92), 0.05, 0.05), ((0, 0.35, 0.8), 0.04, 0.04), ((0, 0.6, 0.55), 0.03, 0.03),
                  ((0, 0.8, 0.35), 0.02, 0.02)], flesh, sides=6)
    p.tube((0, 0.8, 0.35), (0, 1.05, 0.25), 0.05, 0.0, crystal, sides=4, squash=(1.0, 0.3))
    c.add(p, rigid="pelvis")
    p = hb.Part("head")
    tube_path(p, [((0, -0.1, 1.56), 0.045, 0.045), ((0, -0.02, 1.61), 0.08, 0.08), ((0, 0.1, 1.65), 0.065, 0.065),
                  ((0, 0.26, 1.7), 0.025, 0.025)], flesh, sides=8)
    p.box((0, -0.09, 1.61), (0.1, 0.02, 0.016), crystal)
    for s in (-1, 1):  # A crown of gold horns swept back
        spike(p, (s * 0.05, 0.02, 1.66), (s * 0.12, 0.3, 1.82), 0.03, "gold", sides=5)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.12, 0.05), (0.3, 0.04), (0.47, 0.034)], [(0.47, 0.034), (0.62, 0.036), (0.77, 0.027)], flesh,
         2, plate, 0.1, hand_r=0.035)
    for side, s in BOTH:  # Two blades per arm, one over and one under
        p = hb.Part(f"blade_{side}")
        for dz, ln in ((0.05, 0.36), (-0.05, 0.26)):
            p.tube((s * 0.5, -0.03, SHOULDER_Z + dz), (s * 0.8, -0.05, SHOULDER_Z + dz * 1.3), 0.035, 0.04,
                   crystal, sides=4, squash=(1.0, 0.3))
            p.tube((s * 0.8, -0.05, SHOULDER_Z + dz * 1.3), (s * (0.8 + ln), -0.06, SHOULDER_Z + dz), 0.04, 0.0,
                   crystal, sides=4, squash=(1.0, 0.3))
        p.box((s * 0.6, 0.0, SHOULDER_Z), (0.2, 0.08, 0.08), plate)
        c.add(p, rigid=f"lowerarm_{side}")
    legs(c, [(0.95, 0.07, 0.02), (0.75, 0.06, -0.02), (0.52, 0.04, -0.02)],
         [(0.52, 0.04, -0.02), (0.3, 0.045, 0.05), (0.08, 0.03, 0.06)], flesh, 3, crystal)
    c.save()


def warden():
    """The Warden of each stratum: the armour of a Pact soldier, emptied and filled by the brood. A red light in
    the helm, the banner it still guards on its back, a long blade of bone and iron for a right arm."""
    c = Creature("warden")
    iron, dark, cloth, glow = "iron", "iron_dark", "cloth_crimson", "glow_red"
    p = hb.Part("trunk")  # A cuirass with nothing in it but dark
    tube_path(p, [((0, 0.0, 0.86), 0.16, 0.12), ((0, 0.0, 1.0), 0.17, 0.13), ((0, 0.0, 1.18), 0.21, 0.15),
                  ((0, 0.0, 1.36), 0.24, 0.16), ((0, 0.0, 1.46), 0.15, 0.11)], [dark, iron, iron, iron], sides=10)
    p.box((0, -0.15, 1.24), (0.05, 0.04, 0.3), "rust")  # A split down the breastplate, light inside
    p.box((0, -0.14, 1.24), (0.025, 0.04, 0.26), glow)
    for s in (-1, 1):  # Layered pauldrons
        for k in range(3):
            p.ball((s * (0.27 + k * 0.03), 0.0, 1.47 - k * 0.07), 0.13 - k * 0.02, iron if k % 2 == 0 else dark,
                   scale=(1.2, 1.1, 0.5))
    p.box((0, 0.2, 1.1), (0.05, 0.05, 1.5), "wood_dark")  # The banner's pole, strapped to the back
    p.box((0, 0.2, 1.86), (0.5, 0.04, 0.04), "wood_dark")
    hem = [(0.24 - k * 0.12, 0.95 + (k % 2) * 0.12) for k in range(5)]
    p.prism([(0.24, 1.85), (-0.24, 1.85)] + list(reversed(hem)), 0.02, cloth, y=0.24)
    p.box((0, 0.255, 1.5), (0.16, 0.02, 0.16), "gold")  # Its faded sigil
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "clavicle_l", "clavicle_r"])
    p = hb.Part("skirt")  # Mail and torn cloth over the legs
    tube_path(p, [((0, 0.0, 0.92), 0.19, 0.14), ((0, 0.0, 0.62), 0.24, 0.18)], dark, sides=10, caps=False)
    for k in range(8):
        a = k * 2 * math.pi / 8
        p.box((math.cos(a) * 0.23, math.sin(a) * 0.17, 0.6), (0.09, 0.02, 0.16), cloth, rot=(0, 0, a + math.pi / 2))
    c.add(p, bones=["pelvis", "thigh_l", "thigh_r"])
    p = hb.Part("head")  # An empty great helm, horned, a red light in the slit
    tube_path(p, [((0, 0.0, 1.5), 0.1, 0.1), ((0, 0.0, 1.62), 0.13, 0.13), ((0, 0.0, 1.78), 0.12, 0.12),
                  ((0, 0.0, 1.84), 0.06, 0.06)], iron, sides=8)
    p.box((0, -0.12, 1.67), (0.15, 0.03, 0.025), "ink")
    p.box((0, -0.115, 1.67), (0.1, 0.03, 0.015), glow)
    for s in (-1, 1):
        p.tube((s * 0.11, 0.0, 1.74), (s * 0.24, -0.04, 1.86), 0.035, 0.02, "bone_old", sides=5)
        p.tube((s * 0.24, -0.04, 1.86), (s * 0.26, -0.1, 2.02), 0.02, 0.0, "bone_old", sides=5)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.15, 0.075), (0.3, 0.065), (0.47, 0.055)], [(0.47, 0.055), (0.62, 0.06), (0.76, 0.05)],
         iron, 0, dark, 0.1, hand_r=0.055)
    p = hb.Part("blade")  # The right forearm ends in a long blade of bone bound with iron
    p.box((-0.68, 0.0, SHOULDER_Z), (0.2, 0.13, 0.13), dark)
    p.tube((-0.8, 0.0, SHOULDER_Z), (-1.4, -0.03, SHOULDER_Z + 0.04), 0.06, 0.05, "bone", sides=4,
           squash=(1.0, 0.25))
    p.tube((-1.4, -0.03, SHOULDER_Z + 0.04), (-1.68, -0.05, SHOULDER_Z + 0.02), 0.05, 0.0, "bone", sides=4,
           squash=(1.0, 0.25))
    for k in range(3):
        p.box((-0.9 - k * 0.15, 0.0, SHOULDER_Z), (0.03, 0.06, 0.16), "rust")
    c.add(p, rigid="lowerarm_r")
    p = hb.Part("claw")  # The left gauntlet, burst open by claws
    p.ball((0.84, 0.0, SHOULDER_Z), 0.07, dark, scale=(1.3, 1.0, 0.8))
    for k in range(4):
        off = (k - 1.5) * 0.04
        p.tube((0.88, off, SHOULDER_Z), (1.06, off - 0.08, SHOULDER_Z - 0.05), 0.018, 0.0, "bone_old", sides=4)
    c.add(p, rigid="hand_l")
    legs(c, [(0.95, 0.1, 0.0), (0.75, 0.09, -0.01), (0.52, 0.075, -0.01)],
         [(0.52, 0.075, -0.01), (0.3, 0.08, 0.02), (0.08, 0.07, 0.03)], iron, 0, dark, hip_x=0.11)
    c.save()


BUILDS = (("crawler", crawler), ("carapace", carapace), ("stalker", stalker), ("echo", echo),
          ("shellback", shellback), ("matron", matron), ("gilded", gilded), ("warden", warden))
for name, build in BUILDS:
    if not ONLY or name in ONLY:
        build()
