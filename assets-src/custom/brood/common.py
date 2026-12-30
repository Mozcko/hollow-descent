"""What all the creatures are built with: a sculpted body (tools/blender/flesh.py) on the universal rig, and hard
parts on it (horns, claws, rocks, cloth, plates).

Blender axes: +Z up, the creature faces -Y, its left is at +X. The rig stands with its arms along X at SHOULDER_Z.
"""
import math
import os
import random

import bmesh
import body_metrics as metrics
import flesh
import hd_build as hb
import rig_helper as rig
from mathutils import Vector, noise

SHOULDER_Z = 1.4252
SIDES = (("l", 1), ("r", -1))
SPINE = ["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "Head"]
ARMS = [f"{b}_{s}" for s in "lr" for b in ("clavicle", "upperarm", "lowerarm", "hand")]
LEGS = [f"{b}_{s}" for s in "lr" for b in ("thigh", "calf", "foot", "ball")]
arm_y, leg_y = metrics.arm_y, metrics.leg_y


class Creature:
    def __init__(self, name):
        hb.reset()
        self.name = name
        self.arm = rig.load_rig()
        self.pieces = []

    def add(self, part, **skin):
        ob = part.object() if isinstance(part, hb.Part) else part
        ob.name = "seg_" + ob.name  # Never a bone's name: the game finds joints by name
        rig.skin(ob, self.arm, **skin)
        self.pieces.append(ob)
        return ob

    def body(self, ob):
        """The sculpted body follows every bone; three to a vertex, so joints bend round."""
        return self.add(ob, bones=SPINE + ARMS + LEGS, blend=3, falloff=3.0)

    def skirt(self, part):
        return self.add(part, bones=["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"], blend=4, falloff=1.6)

    def save(self, out, preview=True):
        low = min(v.co.z for o in self.pieces for v in o.data.vertices)
        for o in self.pieces:  # The lowest point on the ground
            for v in o.data.vertices:
                v.co.z -= low
        path = os.path.join(out, f"crt_{self.name}.glb")
        rig.export(path, self.pieces, self.arm)
        print("wrote", path, "triangles", hb.triangles(self.pieces))
        if preview:
            import qpreview
            qpreview.render(os.path.join(out, f"crt_{self.name}.png"))


# --- Flesh --------------------------------------------------------------------------------------------------------
def arms(f, colour, upper=1.0, fore=1.0, hand=1.0, shoulder=1.0):
    """Both arms, from inside the trunk to the palm; 1 = the crawler's, long and knotted."""
    z = SHOULDER_Z
    f.ball((0.17, 0.055, z), 0.078 * shoulder, colour, scale=(1.2, 1, 1), mirror=True)
    f.limb([((x, arm_y(x) + dy, z), r * w) for x, dy, r, w in (
        (0.12, 0, 0.066, upper), (0.24, 0, 0.054, upper), (0.36, 0, 0.046, upper), (0.455, 0, 0.034, upper),
        (0.49, 0.01, 0.04, fore), (0.56, 0, 0.047, fore), (0.68, 0, 0.032, fore), (0.76, 0, 0.026, fore))],
        colour, mirror=True)
    f.ball((0.805, 0.035, z), 0.042 * hand, colour, scale=(1.25, 1.1, 0.62), mirror=True)


def fingers(c, f, colour, claw, count=3, reach=0.14, long=0.15, thick=1.0, thumb=True):
    """Fingers of flesh with claws on them: `reach` metres of finger, `long` of claw."""
    z = SHOULDER_Z
    spots = [k - (count - 1) / 2 for k in range(count)]
    gap = 0.056 if count <= 3 else 0.04
    for k in spots:
        f.limb([((0.82, 0.035 + k * gap * 0.5, z), 0.018 * thick),
                ((0.82 + reach * 0.55, 0.03 + k * gap * 0.85, z + 0.012), 0.0155 * thick),
                ((0.82 + reach, 0.018 + k * gap, z - 0.004), 0.014 * thick)], colour, mirror=True, sides=6)
    if thumb:
        f.limb([((0.79, 0.01, z - 0.01), 0.017 * thick), ((0.84, -0.045, z - 0.02), 0.014 * thick)], colour,
               mirror=True, sides=6)
    x = 0.81 + reach
    for side, s in SIDES:
        p = hb.Part("claws_" + side)
        for k in spots:
            horn(p, [((s * x, 0.02 + k * gap, z), 0.016 * thick),
                     ((s * (x + long * 0.55), -0.005 + k * gap * 1.12, z - 0.012), 0.012 * thick),
                     ((s * (x + long), -0.05 + k * gap * 1.15, z - long * 0.33), 0.0)], claw)
        if thumb:
            horn(p, [((s * 0.835, -0.04, z - 0.02), 0.014 * thick), ((s * 0.885, -0.1, z - 0.045), 0.0)], claw)
        c.add(p, rigid=f"hand_{side}")


def legs(f, colour, thigh=1.0, shin=1.0, hip=0.082, foot=1.0):
    """Both legs, whole with the hips, down to a flat foot; 1 = the crawler's, lean."""
    f.ball((hip * 0.95, 0.0, 0.92), 0.086 * thigh, colour, scale=(0.95, 1.05, 1.0), mirror=True)
    f.limb([((hip * k, y, z), (rx * w, ry * w)) for k, y, z, rx, ry, w in (
        (0.9, 0.0, 0.96, 0.045, 0.055, thigh), (1.0, 0.0, 0.88, 0.07, 0.083, thigh), (1.1, -0.005, 0.8, 0.068, 0.083, thigh),
        (1.05, 0.0, 0.65, 0.054, 0.064, thigh), (1.0, 0.02, 0.52, 0.045, 0.048, (thigh + shin) / 2),
        (1.0, leg_y(0.42) + 0.02, 0.42, 0.043, 0.055, shin), (1.0, leg_y(0.28), 0.28, 0.031, 0.035, shin),
        (1.0, leg_y(0.1), 0.1, 0.031, 0.035, shin),
        (1.0, leg_y(0.1) - 0.01, 0.045, 0.036, 0.042, shin))], colour, mirror=True)
    f.limb([((hip, 0.095, 0.05), (0.034 * foot, 0.034 * foot)), ((hip + 0.003, 0.0, 0.05), (0.044 * foot, 0.036 * foot)),
            ((hip + 0.008, -0.08, 0.03), (0.052 * foot, 0.022 * foot))], colour, mirror=True)


def toes(c, f, colour, claw, hip=0.082, foot=1.0, count=3):
    spots = [k - (count - 1) / 2 for k in range(count)]
    for k in spots:
        f.limb([((hip + 0.008 + k * 0.026 * foot, -0.07, 0.03), 0.021 * foot),
                ((hip + 0.008 + k * 0.04 * foot, -0.15, 0.024), 0.018 * foot)], colour, mirror=True, sides=6)
    for side, s in SIDES:
        p = hb.Part("toes_" + side)
        for k in spots:
            x = hip + 0.008
            horn(p, [((s * (x + k * 0.038 * foot), -0.14, 0.026), 0.017 * foot),
                     ((s * (x + k * 0.046 * foot), -0.20, 0.02), 0.011 * foot),
                     ((s * (x + k * 0.05 * foot), -0.235, 0.002), 0.0)], claw)
        c.add(p, rigid=f"ball_{side}")


def mottled(base, under, spot=None, ends=None, size=7.0, back=True):
    """A colour rule for Flesh.sculpt: `under` below and along the back, some `spot`s, `ends` on hands and feet."""
    def shade(p, n, colour):
        if colour != base:
            return None
        if ends and (abs(p.x) > 0.84 or p.z < 0.07):
            return ends
        v = noise.noise(p * size)
        if back and n.y > 0.35 and p.z > 0.9 and abs(p.x) < 0.3 and v > -0.25:
            return under
        if n.z < -0.55 and p.z > 0.3:
            return under
        return spot if spot and v > 0.38 else None
    return shade


# --- Hard parts ---------------------------------------------------------------------------------------------------
def horn(part, points, colour, sides=5):
    """A bent cone through (point, radius)."""
    for (a, ra), (b, rb) in zip(points, points[1:]):
        part.tube(a, b, ra, rb, colour, sides=sides)


def blade(part, points, colour, edge=None, thick=0.3):
    """A flat blade through (point, half width): a ridge along the middle, sharp at both edges; it lies in the plane
    of its path and Z."""
    ring = []
    for i, (p, w) in enumerate(points):
        p = Vector(p)
        axis = (Vector(points[min(i + 1, len(points) - 1)][0]) - Vector(points[max(i - 1, 0)][0])).normalized()
        flat = axis.cross(Vector((0, 0, 1))).normalized()
        up = flat.cross(axis).normalized()
        ring.append([part.bm.verts.new(p + d) for d in (up * w, flat * w * thick, -up * w, -flat * w * thick)])
    for a, b in zip(ring, ring[1:]):
        for i in range(4):
            face = part.bm.faces.new((a[i], a[(i + 1) % 4], b[(i + 1) % 4], b[i]))
            part._paint([face], edge if edge and i >= 2 else colour)
    part._paint([part.bm.faces.new(list(reversed(ring[0]))), part.bm.faces.new(ring[-1])], colour)


def rock(part, centre, size, colour, rng, points=22, rough=0.22, rot=(0.0, 0.0, 0.0), second=None):
    """A chiselled block: the convex hull of points scattered around an ellipsoid; size = half extents. Some
    facets take the `second` colour."""
    bm = bmesh.new()
    turn = hb._euler(rot).to_matrix()
    for k in range(points):  # Spread evenly (a golden spiral), then disturbed
        z = 1 - 2 * (k + 0.5) / points
        a = k * 2.399963
        r = math.sqrt(1 - z * z)
        v = Vector((math.cos(a) * r, math.sin(a) * r, z)) * (1 + rng.uniform(-rough, rough * 0.6))
        # Towards a box, so that it reads as cut stone and not as a pebble
        v = Vector([math.copysign(abs(q) ** 0.72, q) for q in v])
        bm.verts.new(turn @ Vector((v.x * size[0], v.y * size[1], v.z * size[2])) + Vector(centre))
    hull = bmesh.ops.convex_hull(bm, input=bm.verts)
    bmesh.ops.delete(bm, geom=[g for g in hull["geom_interior"] if isinstance(g, bmesh.types.BMVert)],
                     context="VERTS")
    bmesh.ops.dissolve_limit(bm, angle_limit=0.16, verts=bm.verts, edges=bm.edges)
    made = {}
    for face in bm.faces:
        verts = [made.setdefault(v.index if v.index >= 0 else id(v), None) or v for v in face.verts]
        new = []
        for v in verts:
            key = tuple(round(q, 5) for q in v.co)
            if key not in made:
                made[key] = part.bm.verts.new(v.co)
            new.append(made[key])
        part._paint([part.bm.faces.new(new)], second if second and rng.random() < 0.28 else colour)
    bm.free()


def ring(part, sections, colours, sides=12, y=0.0, x=0.0, thickness=0.0, gap=None):
    """A turned plate: (z, radius across, radius deep) from the bottom up, a colour per band. With a thickness it
    is hollow and open at both ends (skirts, collars, helms)."""
    colours = [colours] * (len(sections) - 1) if isinstance(colours, str) else colours

    def loop(z, rx, ry):
        return [part.bm.verts.new((x + math.cos(t) * rx, y + math.sin(t) * ry, z))
                for t in (2 * math.pi * (k + 0.5) / sides for k in range(sides))]

    def wall(loops, cols):
        for (a, b), colour in zip(zip(loops, loops[1:]), cols):
            part._paint([part.bm.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]))
                         for i in range(sides)], colour)
    outer = [loop(*s) for s in sections]
    wall(outer, colours)
    if thickness:
        inner = [loop(z, rx - thickness, ry - thickness) for z, rx, ry in reversed(sections)]
        wall([outer[-1]] + inner + [outer[0]], [colours[-1]] + list(reversed(colours)) + [colours[0]])
    else:
        part._paint([part.bm.faces.new(list(reversed(outer[0])))], colours[0])
        part._paint([part.bm.faces.new(outer[-1])], colours[-1])


def cloth(part, sections, colour, dark, folds=7, depth=0.12, tears=0.1, sides=28, seed=1, open_front=0.0):
    """Hanging cloth with folds: (z, radius across, radius deep, y) from the top down. The folds deepen towards the
    hem, which is torn by up to `tears` metres. It has a thickness, so it can be seen from both sides."""
    rng = random.Random(seed)
    torn = [rng.uniform(0.0, 1.0) * (1.0 if k % 2 else 0.35) * tears for k in range(sides)]

    def loops(inset):
        out = []
        for i, (z, rx, ry, y) in enumerate(sections):
            t = i / (len(sections) - 1)
            row = []
            for k in range(sides):
                a = 2 * math.pi * k / sides - math.pi / 2  # The first at the front
                wave = 1 + depth * t * math.cos(a * folds + seed) + depth * 0.4 * t * math.cos(a * (folds * 2 + 1))
                away = abs((k + sides / 2) % sides - sides / 2) / (sides / 2)  # 0 at the front .. 1 behind
                lift = torn[k] * (1.0 if i == len(sections) - 1 else 0.0) + open_front * t * max(0.0, 0.35 - away)
                row.append(part.bm.verts.new((math.cos(a) * (rx * wave - inset), y + math.sin(a) * (ry * wave - inset),
                                              z + lift)))
            out.append(row)
        return out
    outer, inner = loops(0.0), loops(0.014)

    def quad(a, b, c, d, paint):
        part._paint([part.bm.faces.new(v) for v in ((a, b, c), (a, c, d))], paint)
    for i in range(len(sections) - 1):
        for k in range(sides):
            j = (k + 1) % sides
            hollow = math.cos((2 * math.pi * (k + 0.5) / sides - math.pi / 2) * folds + seed) < -0.25
            quad(outer[i][k], outer[i + 1][k], outer[i + 1][j], outer[i][j], dark if hollow and i else colour)
            quad(inner[i][j], inner[i + 1][j], inner[i + 1][k], inner[i][k], dark)
    for k in range(sides):
        j = (k + 1) % sides
        quad(outer[0][j], inner[0][j], inner[0][k], outer[0][k], colour)
        quad(outer[-1][k], inner[-1][k], inner[-1][j], outer[-1][j], dark)


def crystal(part, base, tip, radius, colour, light):
    """A faceted crystal: it widens, then ends in a point."""
    a, b = Vector(base), Vector(tip)
    neck = a.lerp(b, 0.62)
    part.tube(a, neck, radius * 0.72, radius, colour, sides=5)
    part.tube(neck, b, radius, 0.0, light, sides=5)


__all__ = [n for n in dir() if not n.startswith("_")]
