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
import body_metrics as bm_spec  # noqa: E402
import hd_build as hb  # noqa: E402
import rig_helper as rig  # noqa: E402
from mathutils import Vector  # noqa: E402

args = sys.argv[sys.argv.index("--") + 1:]
OUT = args[0]
NO_PREVIEW = "--no-preview" in args
ONLY = {a for a in args[1:] if not a.startswith("--")}

SHOULDER_Z = 1.4252  # The T-pose arms run along +-X at this height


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
        # Ground creature strictly so lowest vertex sits at z = 0.000
        z_min = min((o.matrix_world @ v.co).z for o in self.pieces for v in o.data.vertices)
        if abs(z_min) > 1e-5:
            for o in self.pieces:
                for v in o.data.vertices:
                    v.co.z -= z_min
        path = os.path.join(OUT, f"crt_{self.name}.glb")
        rig.export(path, self.pieces, self.arm)
        print("wrote", path, "triangles", hb.triangles(self.pieces))
        if not NO_PREVIEW:
            import qpreview
            qpreview.render(os.path.join(OUT, f"crt_{self.name}.png"))


def arms(c, sides, upper, fore, colour, claws, claw_colour, claw_len, hand_r=0.04):
    """Both arms aligned strictly to universal rig arm_y(x) so bones pivot inside meshes."""
    for side, s in sides:
        p = hb.Part(f"upperarm_{side}")
        tube_path(p, [((s * x, bm_spec.arm_y(x), SHOULDER_Z), r, r * 0.95) for x, r in upper], colour)
        c.add(p, bones=[f"clavicle_{side}", f"upperarm_{side}", f"lowerarm_{side}"])
        p = hb.Part(f"forearm_{side}")
        tube_path(p, [((s * x, bm_spec.arm_y(x), SHOULDER_Z), r, r * 0.95) for x, r in fore], colour)
        c.add(p, bones=[f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}"])
        p = hb.Part(f"hand_{side}")
        x0 = fore[-1][0]
        hy = bm_spec.arm_y(x0 + 0.025)
        p.ball((s * (x0 + 0.025), hy, SHOULDER_Z), hand_r, colour, scale=(1.3, 1.0, 0.7))
        for k in range(claws):  # Claws anchored inside palm fanning forward (-Y) and out
            off = (k - (claws - 1) / 2) * 0.028
            a = (s * (x0 + 0.03), hy + off * 0.7 - 0.008, SHOULDER_Z - 0.004)
            m = (s * (x0 + 0.05 + claw_len * 0.55), hy + off - 0.035, SHOULDER_Z - 0.018)
            t = (s * (x0 + 0.05 + claw_len), hy + off * 1.15 - 0.095, SHOULDER_Z - 0.055)
            p.tube(a, m, 0.014, 0.011, claw_colour, sides=4)
            p.tube(m, t, 0.011, 0.0, claw_colour, sides=4)
        c.add(p, rigid=f"hand_{side}")


def legs(c, thigh, shin, colour, toes, toe_colour, hip_x=0.082):
    """Both legs aligned to universal rig x=+-0.082 and leg_y(z); feet rest strictly on z = 0.000."""
    for side, s in (("l", 1), ("r", -1)):
        p = hb.Part(f"thigh_{side}")
        tube_path(p, [((s * hip_x, bm_spec.leg_y(z), z), r, r) for z, r, _ in thigh], colour)
        c.add(p, bones=["pelvis", f"thigh_{side}", f"calf_{side}"])
        p = hb.Part(f"shin_{side}")
        tube_path(p, [((s * hip_x, bm_spec.leg_y(z), z), r, r) for z, r, _ in shin], colour)
        c.add(p, bones=[f"thigh_{side}", f"calf_{side}", f"foot_{side}"])
        p = hb.Part(f"foot_{side}")
        ay = bm_spec.leg_y(0.063)
        p.ball((s * hip_x, ay - 0.02, 0.044), 0.060, colour, scale=(1.05, 1.45, 0.75))
        for k in range(toes):  # Toes rooted directly inside foot ball (zero air gap!)
            off = (k - (toes - 1) / 2) * 0.032
            p.tube((s * hip_x + off * 0.65, ay - 0.03, 0.038),
                   (s * hip_x + off * 1.45, ay - 0.19, 0.008), 0.024, 0.008, toe_colour, sides=4)
        for v in p.bm.verts:
            if v.co.z < 0.012:
                v.co.z = 0.0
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
    for k in range(4):  # Ribs showing outside the front skin
        z = 1.18 + k * 0.055
        for s in (-1, 1):
            p.box((s * 0.072, -0.028 - k * 0.008, z), (0.105, 0.036, 0.018), bone, rot=(0, s * 0.35, 0))
    for k in range(6):  # A ridge of spines rooted deeply inside the back
        z = 0.98 + k * 0.08
        y = 0.08 + math.sin(k / 5 * math.pi) * 0.05
        spike(p, (0, y, z), (0, y + 0.16 - k * 0.008, z + 0.06), 0.034, bone)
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
    p = hb.Part("slab")  # The left forearm's shield: seated flush against forearm bone (y ~ 0.05)
    sy = bm_spec.arm_y(0.62)
    p.box((0.62, sy - 0.075, SHOULDER_Z), (0.34, 0.09, 0.50), shell)
    p.box((0.62, sy - 0.125, SHOULDER_Z), (0.26, 0.025, 0.38), edge)
    for k in range(3):
        spike(p, (0.52 + k * 0.1, sy - 0.11, SHOULDER_Z + 0.22),
              (0.52 + k * 0.1, sy - 0.13, SHOULDER_Z + 0.33), 0.03, "bone_old")
    c.add(p, rigid="lowerarm_l")
    p = hb.Part("club")  # The right hand ends in a knot of bone enclosing the hand cleanly
    cy_club = bm_spec.arm_y(0.84)
    p.ball((-0.86, cy_club, SHOULDER_Z), 0.115, "bone_old", scale=(1.35, 1.05, 1.05))
    for a in range(5):
        t = a * 2 * math.pi / 5
        spike(p, (-0.88, cy_club + math.cos(t) * 0.07, SHOULDER_Z + math.sin(t) * 0.07),
              (-0.90, cy_club + math.cos(t) * 0.18, SHOULDER_Z + math.sin(t) * 0.18), 0.032, "bone")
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
    p = hb.Part("head")  # A long skull swept back with a muscular neck connecting trunk
    tube_path(p, [((0, 0.01, 1.43), 0.062, 0.060), ((0, -0.03, 1.52), 0.052, 0.050),
                  ((0, -0.08, 1.56), 0.048, 0.048), ((0, -0.02, 1.6), 0.07, 0.075),
                  ((0, 0.08, 1.63), 0.06, 0.06), ((0, 0.22, 1.66), 0.025, 0.025)], flesh, sides=8)
    p.box((0, -0.075, 1.6), (0.09, 0.02, 0.014), crystal)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.12, 0.045), (0.3, 0.036), (0.47, 0.03)], [(0.47, 0.03), (0.62, 0.032), (0.77, 0.024)], flesh,
         2, flesh, 0.1, hand_r=0.032)
    for side, s in BOTH:  # Crystal blades anchored flush along forearm bone axis
        p = hb.Part(f"blade_{side}")
        by = bm_spec.arm_y(0.62)
        p.tube((s * 0.50, by - 0.015, SHOULDER_Z + 0.015), (s * 0.78, by - 0.025, SHOULDER_Z + 0.030),
               0.032, 0.036, crystal, sides=4, squash=(1.0, 0.35))
        p.tube((s * 0.78, by - 0.025, SHOULDER_Z + 0.030), (s * 1.08, by - 0.035, SHOULDER_Z + 0.010),
               0.036, 0.0, crystal, sides=4, squash=(1.0, 0.35))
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
    p = hb.Part("rags")  # Tattered shroud from the shoulders to the shins, with neck collar
    tube_path(p, [((0, 0.01, 1.59), 0.11, 0.095), ((0, 0.02, 1.47), 0.20, 0.14),
                  ((0, 0.02, 1.2), 0.17, 0.12), ((0, 0.02, 0.9), 0.2, 0.15)], rags,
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
        x, z = rng.uniform(-0.20, 0.20), rng.uniform(1.22, 1.52)
        p.ball((x, 0.26, z), rng.uniform(0.055, 0.085), moss, scale=(1.0, 1.45, 0.85))
    for k in range(4):  # Horns along the shell's ridge
        z = 1.45 + k * 0.08
        spike(p, (0, 0.42 - k * 0.04, z), (0, 0.58 - k * 0.06, z + 0.2), 0.05, "bone_old", sides=5)
    for s in (-1, 1):
        p.ball((s * 0.3, 0.02, 1.45), 0.15, shell, scale=(1.2, 1.0, 0.8))
        spike(p, (s * 0.36, 0.02, 1.52), (s * 0.5, 0.06, 1.72), 0.05, "bone_old", sides=5)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("head")  # Sunk under the shell's lip: a beak and a row of red eyes
    p.ball((0, -0.12, 1.47), 0.11, flesh, scale=(1.1, 1.2, 0.8))
    p.tube((0, -0.2, 1.47), (0, -0.34, 1.39), 0.06, 0.0, "bone_old", sides=5)
    for k in range(4):
        p.box(((k - 1.5) * 0.036, -0.20, 1.515), (0.022, 0.024, 0.014), "glow_red")
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.15, 0.1), (0.3, 0.09), (0.47, 0.075)], [(0.47, 0.075), (0.6, 0.085), (0.72, 0.07)], flesh,
         0, "bone_old", 0.1, hand_r=0.07)
    for side, s in BOTH:  # Fists of stone aligned to hand_l/r bone Y
        p = hb.Part(f"fist_{side}")
        fy = bm_spec.arm_y(0.84)
        p.ball((s * 0.86, fy, SHOULDER_Z), 0.17, shell, scale=(1.2, 1.0, 1.0), detail=1)
        for a in range(4):
            t = a * math.pi / 2 + 0.4
            spike(p, (s * 0.9, fy + math.cos(t) * 0.12, SHOULDER_Z + math.sin(t) * 0.12),
                  (s * 0.95, fy + math.cos(t) * 0.24, SHOULDER_Z + math.sin(t) * 0.24), 0.04, "bone_old")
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
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r"])
    p = hb.Part("skirt")
    tube_path(p, [((0, 0.02, 0.94), 0.24, 0.18), ((0, 0.04, 0.5), 0.34, 0.28), ((0, 0.06, 0.14), 0.44, 0.38)],
              rags, sides=12, caps=False)
    for k in range(14):
        a = k * 2 * math.pi / 14
        p.box((math.cos(a) * 0.42, 0.06 + math.sin(a) * 0.36, 0.12 - rng.uniform(0, 0.04)), (0.1, 0.02, 0.11), rags,
              rot=(0, 0, a + math.pi / 2))
    c.add(p, bones=["pelvis", "spine_01", "thigh_l", "thigh_r", "calf_l", "calf_r"])
    p = hb.Part("head")  # Three masks oriented cleanly outward around one head, a wheel of shards behind it
    p.ball((0, 0.0, 1.68), 0.10, body, scale=(0.9, 1.0, 1.2))
    for a in (-0.95, 0.0, 0.95):
        dx, dy = math.sin(a) * 0.075, -math.cos(a) * 0.075
        p.box((dx, dy, 1.68), (0.11, 0.045, 0.15), mask, rot=(0.0, 0.0, a), taper=0.82)
        for s in (-1, 1):
            ex = dx + math.cos(a) * s * 0.026 + math.sin(a) * 0.02
            ey = dy - math.sin(a) * s * 0.026 - math.cos(a) * 0.02
            p.box((ex, ey, 1.70), (0.022, 0.016, 0.032), glow, rot=(0.0, 0.0, a))
    for k in range(12):
        a = k * 2 * math.pi / 12
        cx, cz = math.cos(a) * 0.28, 1.78 + math.sin(a) * 0.28
        spike(p, (cx * 0.8, 0.16, 1.78 + (cz - 1.78) * 0.8), (cx * 1.15, 0.18, 1.78 + (cz - 1.78) * 1.15), 0.025,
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
    for k in range(4):  # Gold plates seated flush into the chest
        p.box((0, -0.055 - k * 0.006, 1.12 + k * 0.08), (0.20 - k * 0.01, 0.045, 0.062), plate, rot=(0.12, 0, 0))
    for s in (-1, 1):  # Symmetric mane of Aurelia crystals rooted inside shoulders/back
        for k in range(6):
            x = s * (0.04 + (k % 3) * 0.045)
            z = 1.20 + k * 0.055
            spike(p, (x, 0.075, z), (x * 2.1, 0.32 + (k % 2) * 0.10, z + 0.14),
                  0.038, crystal if k % 2 == 0 else "gold", sides=5)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("tail")  # A crystal-tipped tail, carried low
    tube_path(p, [((0, 0.08, 0.92), 0.05, 0.05), ((0, 0.35, 0.8), 0.04, 0.04), ((0, 0.6, 0.55), 0.03, 0.03),
                  ((0, 0.8, 0.35), 0.02, 0.02)], flesh, sides=6)
    p.tube((0, 0.8, 0.35), (0, 1.05, 0.25), 0.05, 0.0, crystal, sides=4, squash=(1.0, 0.3))
    c.add(p, rigid="pelvis")
    p = hb.Part("head")  # Muscular neck joining trunk cleanly to head
    tube_path(p, [((0, 0.01, 1.43), 0.068, 0.064), ((0, -0.04, 1.52), 0.058, 0.056),
                  ((0, -0.10, 1.56), 0.052, 0.050), ((0, -0.02, 1.61), 0.08, 0.08),
                  ((0, 0.1, 1.65), 0.065, 0.065), ((0, 0.26, 1.7), 0.025, 0.025)], flesh, sides=8)
    p.box((0, -0.068, 1.61), (0.105, 0.045, 0.018), crystal)
    for s in (-1, 1):  # A crown of gold horns swept back
        spike(p, (s * 0.05, 0.02, 1.66), (s * 0.12, 0.3, 1.82), 0.03, "gold", sides=5)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.12, 0.05), (0.3, 0.04), (0.47, 0.034)], [(0.47, 0.034), (0.62, 0.036), (0.77, 0.027)], flesh,
         2, plate, 0.1, hand_r=0.035)
    for side, s in BOTH:  # Two blades per arm anchored flush to forearm bone Y
        p = hb.Part(f"blade_{side}")
        by = bm_spec.arm_y(0.62)
        for dz, ln in ((0.05, 0.36), (-0.05, 0.26)):
            p.tube((s * 0.5, by - 0.02, SHOULDER_Z + dz), (s * 0.8, by - 0.035, SHOULDER_Z + dz * 1.3), 0.035, 0.04,
                   crystal, sides=4, squash=(1.0, 0.35))
            p.tube((s * 0.8, by - 0.035, SHOULDER_Z + dz * 1.3), (s * (0.8 + ln), by - 0.045, SHOULDER_Z + dz), 0.04, 0.0,
                   crystal, sides=4, squash=(1.0, 0.35))
        p.box((s * 0.6, by, SHOULDER_Z), (0.2, 0.085, 0.085), plate)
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
    p.box((0, 0.19, 1.44), (0.05, 0.05, 0.90), "wood_dark")  # Banner pole anchored cleanly on upper back (z >= 0.99)
    p.box((0, 0.20, 1.88), (0.5, 0.04, 0.04), "wood_dark")
    hem = [(0.24 - k * 0.12, 1.04 + (k % 2) * 0.10) for k in range(5)]
    p.prism([(0.24, 1.87), (-0.24, 1.87)] + list(reversed(hem)), 0.02, cloth, y=0.22)
    p.box((0, 0.235, 1.54), (0.16, 0.02, 0.16), "gold")  # Its faded sigil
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
    p = hb.Part("blade")  # The right forearm ends in a long blade of bone bound with iron (aligned to bone Y)
    by = bm_spec.arm_y(0.75)
    p.box((-0.78, by, SHOULDER_Z), (0.28, 0.135, 0.135), dark)
    p.tube((-0.88, by, SHOULDER_Z), (-1.42, by - 0.025, SHOULDER_Z + 0.04), 0.062, 0.050, "bone", sides=4,
           squash=(1.0, 0.28))
    p.tube((-1.42, by - 0.025, SHOULDER_Z + 0.04), (-1.68, by - 0.04, SHOULDER_Z + 0.02), 0.050, 0.0, "bone", sides=4,
           squash=(1.0, 0.28))
    for k in range(3):
        p.box((-0.94 - k * 0.14, by, SHOULDER_Z), (0.03, 0.065, 0.16), "rust")
    c.add(p, rigid="lowerarm_r")
    p = hb.Part("claw")  # The left gauntlet, burst open by claws
    ly = bm_spec.arm_y(0.84)
    p.ball((0.84, ly, SHOULDER_Z), 0.072, dark, scale=(1.3, 1.0, 0.8))
    for k in range(4):
        off = (k - 1.5) * 0.038
        p.tube((0.86, ly + off * 0.7, SHOULDER_Z), (1.06, ly + off - 0.08, SHOULDER_Z - 0.05), 0.018, 0.0, "bone_old", sides=4)
    c.add(p, rigid="hand_l")
    legs(c, [(0.95, 0.1, 0.0), (0.75, 0.09, -0.01), (0.52, 0.075, -0.01)],
         [(0.52, 0.075, -0.01), (0.3, 0.08, 0.02), (0.08, 0.07, 0.03)], iron, 3, dark, hip_x=0.082)
    c.save()


# --- 8 New Native Abyss Creatures & Bosses -------------------------------------------------------------------------
def skitterer():
    """Fast hunched insectoid broodling with chitin dorsal plates and scythe-claws."""
    c = Creature("skitterer")
    chitin, dark, glow = "slate", "iron_dark", "poison"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.04, 0.88), 0.09, 0.08), ((0, 0.06, 1.05), 0.12, 0.10),
                  ((0, 0.10, 1.24), 0.14, 0.11), ((0, 0.04, 1.40), 0.11, 0.09)], chitin, sides=8)
    for k in range(4):
        p.box((0, 0.13, 1.00 + k * 0.10), (0.24 - k * 0.02, 0.06, 0.08), dark, rot=(-0.25, 0, 0))
    for s in (-1, 1):
        spike(p, (s * 0.08, 0.10, 1.32), (s * 0.22, 0.26, 1.48), 0.028, dark, sides=4)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("head")
    tube_path(p, [((0, 0.02, 1.40), 0.055, 0.05), ((0, -0.10, 1.46), 0.085, 0.075),
                  ((0, -0.22, 1.44), 0.065, 0.055)], chitin, sides=6)
    for s in (-1, 1):
        p.tube((s * 0.045, -0.19, 1.42), (s * 0.09, -0.34, 1.36), 0.018, 0.004, "bone_old", sides=4)
        p.box((s * 0.045, -0.19, 1.48), (0.022, 0.02, 0.014), glow)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.12, 0.042), (0.30, 0.032), (0.47, 0.028)], [(0.47, 0.028), (0.64, 0.026), (0.77, 0.022)],
         chitin, 2, "bone_old", 0.24, hand_r=0.030)
    legs(c, [(0.95, 0.065, 0.0), (0.72, 0.048, 0.0), (0.50, 0.034, 0.0)],
         [(0.50, 0.034, 0.0), (0.28, 0.036, 0.0), (0.08, 0.024, 0.0)], dark, 3, "bone_old")
    c.save()


def spitter():
    """Swollen acid-sac creature that lobs toxic blight pools from range."""
    c = Creature("spitter")
    flesh, sac, glow = "moss_dark", "leaf", "poison"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.02, 0.86), 0.13, 0.11), ((0, 0.0, 1.05), 0.20, 0.18),
                  ((0, -0.02, 1.24), 0.22, 0.20), ((0, 0.02, 1.44), 0.14, 0.12)], flesh, sides=10)
    # Glowing bloated acid sac on chest & back pustules
    p.ball((0, -0.12, 1.18), 0.15, glow, scale=(1.05, 0.85, 0.95), detail=1)
    for x, y, z, r in ((-0.12, 0.14, 1.28, 0.06), (0.11, 0.15, 1.22, 0.055), (0.0, 0.17, 1.35, 0.065)):
        p.ball((x, y, z), r, glow)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("head")
    p.ball((0, -0.04, 1.54), 0.12, flesh, scale=(1.1, 1.25, 0.9))
    p.tube((0, -0.12, 1.52), (0, -0.25, 1.48), 0.075, 0.052, sac, sides=6)
    p.box((0, -0.24, 1.49), (0.065, 0.025, 0.024), glow)
    for s in (-1, 1):
        p.ball((s * 0.055, -0.12, 1.58), 0.022, glow)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.14, 0.06), (0.30, 0.048), (0.47, 0.04)], [(0.47, 0.04), (0.62, 0.042), (0.76, 0.032)],
         flesh, 3, glow, 0.11, hand_r=0.042)
    legs(c, [(0.95, 0.088, 0.0), (0.74, 0.072, 0.0), (0.50, 0.052, 0.0)],
         [(0.50, 0.052, 0.0), (0.28, 0.054, 0.0), (0.08, 0.042, 0.0)], flesh, 3, sac)
    c.save()


def lancer():
    """Tall gaunt bone-armored stalker with a fused ivory rib-lance on its right arm."""
    c = Creature("lancer")
    body, bone, accent = "iron_dark", "bone", "blood"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.02, 0.86), 0.09, 0.075), ((0, 0.02, 1.12), 0.11, 0.085),
                  ((0, 0.02, 1.36), 0.15, 0.10), ((0, 0.02, 1.48), 0.08, 0.07)], body, sides=8)
    for k in range(3):
        p.box((0, -0.055, 1.14 + k * 0.10), (0.24 - k * 0.02, 0.075, 0.036), bone)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("head")
    tube_path(p, [((0, 0.02, 1.46), 0.05, 0.05), ((0, -0.02, 1.62), 0.075, 0.085),
                  ((0, 0.06, 1.76), 0.045, 0.045)], bone, sides=6)
    p.box((0, -0.08, 1.64), (0.09, 0.025, 0.018), accent)
    spike(p, (0, 0.0, 1.75), (0, 0.12, 1.98), 0.028, bone)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.13, 0.046), (0.30, 0.038), (0.47, 0.032)], [(0.47, 0.032), (0.62, 0.032), (0.76, 0.026)],
         body, 2, bone, 0.14, hand_r=0.032)
    # Long fused bone lance anchored cleanly onto lowerarm_r
    p = hb.Part("lance")
    ly = bm_spec.arm_y(0.75)
    p.tube((-0.62, ly, SHOULDER_Z), (-0.88, ly, SHOULDER_Z), 0.048, 0.055, bone, sides=6)
    p.tube((-0.88, ly, SHOULDER_Z), (-1.78, ly, SHOULDER_Z), 0.048, 0.004, bone, sides=4)
    p.box((-0.90, ly, SHOULDER_Z), (0.06, 0.12, 0.12), accent)
    c.add(p, rigid="lowerarm_r")
    legs(c, [(0.95, 0.068, 0.0), (0.74, 0.055, 0.0), (0.50, 0.038, 0.0)],
         [(0.50, 0.038, 0.0), (0.28, 0.040, 0.0), (0.08, 0.028, 0.0)], body, 2, bone)
    c.save()


def husk():
    """Charred cracked vessel bursting with glowing magma fissures that detonates on death."""
    c = Creature("husk")
    char, core, flame = "ash", "ember", "flame"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.02, 0.86), 0.12, 0.10), ((0, 0.01, 1.06), 0.16, 0.14),
                  ((0, 0.01, 1.28), 0.19, 0.16), ((0, 0.02, 1.46), 0.12, 0.10)], char, sides=8)
    p.ball((0, -0.05, 1.24), 0.11, core, scale=(1.0, 0.85, 1.2))
    # Charred ribs framing the glowing core
    for k in range(3):
        rz = 1.16 + k * 0.08
        for s in (-1, 1):
            p.box((s * 0.10, -0.08, rz), (0.10, 0.05, 0.026), char, rot=(0, s * 0.25, 0))
    p.box((0, -0.14, 1.26), (0.035, 0.04, 0.24), flame)
    p.box((0, 0.13, 1.22), (0.045, 0.04, 0.26), core)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("head")
    # Dark armored neck joining trunk cleanly to the helm head (no floating gap!)
    tube_path(p, [((0, 0.02, 1.44), 0.095, 0.085), ((0, 0.01, 1.54), 0.082, 0.078),
                  ((0, 0.00, 1.62), 0.088, 0.084)], char, sides=8)
    p.ball((0, 0.0, 1.62), 0.11, char, scale=(0.95, 1.05, 1.15))
    p.box((0, -0.090, 1.63), (0.098, 0.028, 0.026), flame)
    for k in range(5):
        a = k * 2 * math.pi / 5
        spike(p, (math.cos(a) * 0.06, math.sin(a) * 0.06, 1.67),
              (math.cos(a) * 0.12, math.sin(a) * 0.12, 1.88), 0.030, core if k % 2 else char)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.14, 0.055), (0.30, 0.046), (0.47, 0.040)], [(0.47, 0.040), (0.62, 0.042), (0.76, 0.032)],
         char, 3, core, 0.14, hand_r=0.042)
    legs(c, [(0.95, 0.082, 0.0), (0.74, 0.068, 0.0), (0.50, 0.048, 0.0)],
         [(0.50, 0.048, 0.0), (0.28, 0.050, 0.0), (0.08, 0.038, 0.0)], char, 3, core)
    c.save()


def golem():
    """Hulking faceted Aurelia-stone slag sentinel with sculpted chest core & octagonal boulder fists."""
    c = Creature("golem")
    stone, dark, trim, core = "stone", "stone_dark", "bronze", "gold_light"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.02, 0.88), 0.18, 0.14), ((0, 0.02, 1.06), 0.21, 0.16),
                  ((0, 0.01, 1.28), 0.29, 0.20), ((0, 0.02, 1.48), 0.25, 0.18),
                  ((0, 0.02, 1.56), 0.12, 0.10)], [dark, stone, stone, dark], sides=8)
    # Beveled chest furnace core
    p.tube((0, -0.14, 1.28), (0, -0.21, 1.28), 0.11, 0.095, trim, sides=6)
    p.ball((0, -0.20, 1.28), 0.070, core, scale=(1.0, 0.55, 1.0))
    for s in (-1, 1):
        p.ball((s * 0.27, 0.04, 1.44), 0.14, dark, scale=(1.15, 0.95, 0.82), detail=1)
        p.box((s * 0.28, 0.04, 1.51), (0.18, 0.18, 0.04), trim, rot=(0, s * 0.35, 0))
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("head")
    tube_path(p, [((0, 0.02, 1.52), 0.09, 0.09), ((0, 0.0, 1.64), 0.12, 0.12),
                  ((0, 0.0, 1.76), 0.085, 0.085)], stone, sides=6)
    p.box((0, -0.098, 1.66), (0.115, 0.028, 0.028), core)
    p.box((0, 0.0, 1.76), (0.06, 0.19, 0.055), trim)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.16, 0.092), (0.31, 0.082), (0.47, 0.068)], [(0.47, 0.068), (0.62, 0.076), (0.74, 0.068)],
         dark, 0, trim, 0.1, hand_r=0.068)
    for side, s in BOTH:
        p = hb.Part(f"maul_{side}")
        fy = bm_spec.arm_y(0.84)
        p.ball((s * 0.86, fy, SHOULDER_Z), 0.155, stone, scale=(1.25, 1.0, 1.0), detail=1)
        p.tube((s * 0.74, fy, SHOULDER_Z), (s * 0.82, fy, SHOULDER_Z), 0.11, 0.12, trim, sides=6)
        c.add(p, rigid=f"hand_{side}")
    legs(c, [(0.95, 0.11, 0.0), (0.74, 0.095, 0.0), (0.50, 0.078, 0.0)],
         [(0.50, 0.078, 0.0), (0.28, 0.082, 0.0), (0.08, 0.070, 0.0)], dark, 3, trim, hip_x=0.092)
    c.save()


def shade():
    """Elusive abyssal void-mantle silhouette with draped shoulder cowl, torn hem & shadow-scythes."""
    c = Creature("shade")
    void, cloth, glow = "ink", "cloth_purple", "curse"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.02, 0.88), 0.10, 0.08), ((0, 0.02, 1.18), 0.14, 0.10),
                  ((0, 0.02, 1.50), 0.14, 0.10)], void, sides=8)
    p.ball((0, -0.08, 1.30), 0.055, glow)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("mantle")
    tube_path(p, [((0, 0.02, 1.60), 0.12, 0.10), ((0, 0.03, 1.44), 0.23, 0.16),
                  ((0, 0.05, 1.05), 0.26, 0.19), ((0, 0.07, 0.44), 0.34, 0.25)], cloth, sides=10, caps=False)
    for k in range(10):
        a = k * 2 * math.pi / 10
        p.box((math.cos(a) * 0.32, 0.07 + math.sin(a) * 0.24, 0.36 - (k % 2) * 0.08), (0.09, 0.025, 0.18),
              void if k % 2 else cloth, rot=(0, 0, a + math.pi / 2))
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "thigh_l", "thigh_r"])
    p = hb.Part("head")
    p.ball((0, 0.0, 1.66), 0.105, void, scale=(0.9, 1.0, 1.15))
    p.box((0, -0.09, 1.67), (0.12, 0.03, 0.14), "bone", taper=0.72)
    for s in (-1, 1):
        p.box((s * 0.032, -0.105, 1.68), (0.024, 0.015, 0.022), glow)
        spike(p, (s * 0.06, 0.0, 1.74), (s * 0.14, 0.06, 1.94), 0.026, glow)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.13, 0.038), (0.30, 0.032), (0.47, 0.028)], [(0.47, 0.028), (0.62, 0.026), (0.76, 0.020)],
         void, 2, glow, 0.16, hand_r=0.032)
    for side, s in BOTH:
        p = hb.Part(f"scythe_{side}")
        sy = bm_spec.arm_y(0.75)
        p.tube((s * 0.56, sy, SHOULDER_Z), (s * 0.96, sy - 0.04, SHOULDER_Z + 0.02), 0.028, 0.022, glow,
               sides=4, squash=(1.0, 0.25))
        p.tube((s * 0.96, sy - 0.04, SHOULDER_Z + 0.02), (s * 1.18, sy - 0.18, SHOULDER_Z - 0.06), 0.026, 0.0,
               cloth, sides=4, squash=(1.0, 0.25))
        c.add(p, rigid=f"lowerarm_{side}")
    legs(c, [(0.95, 0.055, 0.0), (0.74, 0.045, 0.0), (0.50, 0.034, 0.0)],
         [(0.50, 0.034, 0.0), (0.28, 0.032, 0.0), (0.08, 0.025, 0.0)], void, 0, glow)
    c.save()


def colossus():
    """Boss: The Forge Colossus — sculpted bronze furnace titan with chimney shoulders & welded octagonal maul."""
    c = Creature("colossus")
    iron, bronze, magma = "iron_dark", "bronze", "ember"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.02, 0.88), 0.20, 0.15), ((0, 0.02, 1.06), 0.23, 0.18),
                  ((0, 0.01, 1.30), 0.32, 0.23), ((0, 0.02, 1.50), 0.28, 0.20),
                  ((0, 0.02, 1.59), 0.14, 0.12)], [iron, iron, iron, bronze], sides=10)
    # Furnace grate embedded in chest
    p.box((0, -0.19, 1.28), (0.28, 0.08, 0.30), bronze)
    for iz in range(3):
        p.box((0, -0.225, 1.20 + iz * 0.08), (0.20, 0.035, 0.034), magma)
    # Broad armored pauldrons & twin smokestacks
    for s in (-1, 1):
        p.ball((s * 0.29, 0.03, 1.44), 0.16, bronze, scale=(1.15, 0.95, 0.85), detail=1)
        p.tube((s * 0.26, 0.10, 1.46), (s * 0.32, 0.14, 1.92), 0.095, 0.072, bronze, sides=8)
        p.tube((s * 0.32, 0.14, 1.88), (s * 0.32, 0.14, 1.97), 0.068, 0.068, magma, sides=8)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("head")
    tube_path(p, [((0, 0.02, 1.54), 0.10, 0.10), ((0, -0.01, 1.66), 0.135, 0.135),
                  ((0, -0.01, 1.79), 0.095, 0.095)], bronze, sides=6)
    p.box((0, -0.120, 1.68), (0.132, 0.030, 0.032), "flame")
    for s in (-1, 1):
        spike(p, (s * 0.10, 0.0, 1.74), (s * 0.24, -0.04, 1.98), 0.042, iron)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.17, 0.095), (0.31, 0.085), (0.47, 0.075)], [(0.47, 0.075), (0.62, 0.085), (0.76, 0.072)],
         iron, 0, bronze, 0.1, hand_r=0.072)
    p = hb.Part("forge_maul")
    fy = bm_spec.arm_y(0.84)
    p.tube((-0.74, fy, SHOULDER_Z), (-1.04, fy, SHOULDER_Z), 0.15, 0.18, bronze, sides=8)
    p.tube((-1.00, fy, SHOULDER_Z), (-1.08, fy, SHOULDER_Z), 0.16, 0.14, magma, sides=8)
    c.add(p, rigid="hand_r")
    p = hb.Part("shield_arm")
    ly = bm_spec.arm_y(0.82)
    p.tube((0.76, ly, SHOULDER_Z), (0.94, ly, SHOULDER_Z), 0.16, 0.19, iron, sides=6)
    p.tube((0.91, ly, SHOULDER_Z), (0.97, ly, SHOULDER_Z), 0.14, 0.11, bronze, sides=6)
    c.add(p, rigid="hand_l")
    legs(c, [(0.95, 0.11, 0.0), (0.74, 0.10, 0.0), (0.50, 0.085, 0.0)],
         [(0.50, 0.085, 0.0), (0.28, 0.088, 0.0), (0.08, 0.074, 0.0)], iron, 3, bronze, hip_x=0.098)
    c.save()


def weaver():
    """Boss: The Abyssal Weaver — regal chitin-and-crystal brood sovereign with connected waist & dorsal spines."""
    c = Creature("weaver")
    chitin, trim, crystal = "cloth_purple", "gold", "soul"
    p = hb.Part("trunk")
    tube_path(p, [((0, 0.02, 0.88), 0.15, 0.12), ((0, 0.02, 1.18), 0.17, 0.13),
                  ((0, 0.02, 1.48), 0.21, 0.14)], chitin, sides=10)
    p.ball((0, -0.09, 1.28), 0.075, crystal, scale=(0.8, 0.55, 1.3))
    for s in (-1, 1):
        p.ball((s * 0.20, 0.03, 1.44), 0.10, trim, scale=(1.15, 0.9, 0.72), detail=1)
    for k in range(6):
        a = (k - 2.5) * 0.42
        spike(p, (math.sin(a) * 0.14, 0.10, 1.42), (math.sin(a) * 0.44, 0.26, 1.88 + abs(k - 2.5) * 0.05),
              0.036, crystal if k % 2 == 0 else trim, sides=5)
    c.add(p, bones=["pelvis", "spine_01", "spine_02", "spine_03", "neck_01"])
    p = hb.Part("skirt")  # Seamless waist fit + gold girdle + flared armored dress
    tube_path(p, [((0, 0.02, 0.96), 0.155, 0.125), ((0, 0.03, 0.74), 0.24, 0.19),
                  ((0, 0.04, 0.46), 0.34, 0.27), ((0, 0.05, 0.14), 0.42, 0.34)],
              [trim, chitin, chitin], sides=12, caps=False)
    c.add(p, bones=["pelvis", "spine_01", "thigh_l", "thigh_r", "calf_l", "calf_r"])
    p = hb.Part("head")
    p.ball((0, 0.0, 1.66), 0.11, chitin, scale=(0.95, 1.05, 1.22))
    p.box((0, -0.10, 1.67), (0.14, 0.04, 0.16), "bone", taper=0.72)
    for k in range(3):
        p.ball(((k - 1) * 0.04, -0.115, 1.70 - abs(k - 1) * 0.02), 0.018, crystal)
    for s in (-1, 1):
        spike(p, (s * 0.08, 0.0, 1.74), (s * 0.22, 0.08, 2.02), 0.032, trim)
    c.add(p, bones=["neck_01", "Head"])
    arms(c, BOTH, [(0.14, 0.042), (0.30, 0.034), (0.47, 0.028)], [(0.47, 0.028), (0.62, 0.028), (0.76, 0.022)],
         chitin, 4, crystal, 0.24, hand_r=0.036)
    legs(c, [(0.95, 0.065, 0.0), (0.74, 0.052, 0.0), (0.50, 0.038, 0.0)],
         [(0.50, 0.038, 0.0), (0.28, 0.040, 0.0), (0.08, 0.030, 0.0)], chitin, 0, crystal)
    c.save()


BUILDS = (
    ("crawler", crawler), ("carapace", carapace), ("stalker", stalker), ("echo", echo),
    ("shellback", shellback), ("matron", matron), ("gilded", gilded), ("warden", warden),
    ("skitterer", skitterer), ("spitter", spitter), ("lancer", lancer), ("husk", husk),
    ("golem", golem), ("shade", shade), ("colossus", colossus), ("weaver", weaver),
)
for name, build in BUILDS:
    if not ONLY or name in ONLY:
        build()
