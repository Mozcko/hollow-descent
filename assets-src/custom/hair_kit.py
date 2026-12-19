"""Hair styles for Hollow Descent on the universal rig (all 3 races: human, elf, orc).

Contoured cleanly outside body_metrics.py skull bounds so NO hair pokes into eyes/face or clips
behind heavy backplates/robes. Zero floating beads or finials.

Usage:
    blender -b --python assets-src/custom/hair_kit.py -- [OUT_DIR]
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


def loft(part, rings, colour, sides=10, caps=True):
    bm = part.bm
    vrings = []
    for c, u, w, ru, rw in rings:
        c, u, w = Vector(c), Vector(u), Vector(w)
        ring = [bm.verts.new(c + u * (math.cos(2 * math.pi * (i + 0.5) / sides) * ru)
                               + w * (math.sin(2 * math.pi * (i + 0.5) / sides) * rw))
                for i in range(sides)]
        vrings.append(ring)
    for k in range(len(vrings) - 1):
        a, b = vrings[k], vrings[k + 1]
        faces = [bm.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i])) for i in range(sides)]
        part._paint(faces, colour)
    if caps:
        part._paint([bm.faces.new(list(reversed(vrings[0])))], colour)
        part._paint([bm.faces.new(vrings[-1])], colour)


def loft_arc(part, rings, colour, sides=10, a_start=0.14, a_end=math.pi - 0.14):
    """Open-front horseshoe loft wrapping ONLY back (+Y) and sides behind ears."""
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
        part._paint(faces, colour)


def scalp_cap(p, col, back_drop=1.630):
    """Ear-clearing back/side hair wrap + smooth rounded crown dome (no forehead brick shelf!).
    Fits all 6 skulls and clears armor_exile_crown and armor_arcanist_circlet completely."""
    ap = bm_spec.apothem(10)
    # Lower wrap behind ears only so Human, Elf, and Orc ears stay 100% visible
    lower_rings = [
        ((0.0, 0.024, back_drop), X, Y, 0.083 * ap, 0.088 * ap),
        ((0.0, 0.018, 1.685),     X, Y, 0.087 * ap, 0.100 * ap),
        ((0.0, 0.014, 1.736),     X, Y, 0.087 * ap, 0.104 * ap),
    ]
    loft_arc(p, lower_rings, col, sides=10, a_start=0.14, a_end=math.pi - 0.14)
    # Smooth closed upper crown dome forming a clean hairline across the forehead
    dome_rings = [
        ((0.0, 0.014, 1.728), X, Y, 0.087 * ap, 0.104 * ap),
        ((0.0, 0.016, 1.762), X, Y, 0.080 * ap, 0.096 * ap),
        ((0.0, 0.018, 1.792), X, Y, 0.064 * ap, 0.078 * ap),
        ((0.0, 0.020, 1.812), X, Y, 0.038 * ap, 0.048 * ap),
    ]
    loft(p, dome_rings, col, sides=10, caps=True)


def build_short(out_glb):
    hb.reset()
    arm = rig.load_rig()
    p = hb.Part("hair_short")
    col = "hair_brown"
    scalp_cap(p, col, back_drop=1.630)
    # Subtle swept crown tuft blended flush into dome
    p.ball((0.0, -0.004, 1.790), 0.056, col, scale=(1.15, 1.35, 0.55), detail=1)
    ob = p.object()
    rig.skin(ob, arm, rigid="Head")
    rig.export(out_glb, [ob], arm)
    print(f"[hair] hair_short: {hb.triangles([ob])} tris")


def build_long(out_glb):
    hb.reset()
    arm = rig.load_rig()
    p = hb.Part("hair_long")
    col = "hair_brown"
    scalp_cap(p, col, back_drop=1.610)
    # Contoured rear hair drape hugging back of head & neck smoothly (zero air gap!)
    loft(p, [
        ((0.0, 0.068, 1.720), X, Y, 0.084, 0.044),
        ((0.0, 0.092, 1.640), X, Y, 0.092, 0.040),
        ((0.0, 0.110, 1.565), X, Y, 0.098, 0.036),
        ((0.0, 0.122, 1.505), X, Y, 0.082, 0.028),
    ], col, sides=8, caps=True)
    # Delicate temple-hugging side locks framing the face without floating or hiding ears
    for s in (-1, 1):
        p.tube((s * 0.078, -0.008, 1.718), (s * 0.082, -0.010, 1.595), 0.020, 0.014, col, sides=6,
               squash=(0.7, 1.1))
    ob = p.object()
    rig.skin(ob, arm, rigid="Head")
    rig.export(out_glb, [ob], arm)
    print(f"[hair] hair_long: {hb.triangles([ob])} tris")


def build_braid(out_glb):
    hb.reset()
    arm = rig.load_rig()
    p = hb.Part("hair_braid")
    col = "hair_black"
    scalp_cap(p, col, back_drop=1.620)
    # Nape-anchored braid flowing cleanly down behind the neck (rigid="Head" so it never detaches)
    pts = [
        (0.0, 0.090, 1.665, 0.036),
        (0.0, 0.116, 1.605, 0.032),
        (0.0, 0.132, 1.545, 0.028),
        (0.0, 0.142, 1.490, 0.025),
        (0.0, 0.148, 1.440, 0.022),
    ]
    for (x0, y0, z0, r0), (x1, y1, z1, r1) in zip(pts, pts[1:]):
        p.tube((x0, y0, z0), (x1, y1, z1), r0, r1, col, sides=6)
    p.tube((0.0, 0.146, 1.450), (0.0, 0.150, 1.430), 0.026, 0.024, "bronze", sides=6)
    p.tube((0.0, 0.150, 1.432), (0.0, 0.154, 1.388), 0.022, 0.008, col, sides=6)
    ob = p.object()
    rig.skin(ob, arm, rigid="Head")
    rig.export(out_glb, [ob], arm)
    print(f"[hair] hair_braid: {hb.triangles([ob])} tris")


def build_topknot(out_glb):
    hb.reset()
    arm = rig.load_rig()
    p = hb.Part("hair_topknot")
    col = "hair_black"
    scalp_cap(p, col, back_drop=1.635)
    p.tube((0.0, 0.048, 1.790), (0.0, 0.072, 1.842), 0.042, 0.030, col, sides=6)
    p.tube((0.0, 0.068, 1.825), (0.0, 0.076, 1.846), 0.038, 0.035, "bronze", sides=6)
    p.tube((0.0, 0.076, 1.840), (0.0, 0.135, 1.805), 0.030, 0.012, col, sides=6)
    ob = p.object()
    rig.skin(ob, arm, rigid="Head")
    rig.export(out_glb, [ob], arm)
    print(f"[hair] hair_topknot: {hb.triangles([ob])} tris")


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    out_dir = argv[0] if argv else os.path.join(ROOT, "assets", "game", "characters")
    build_short(os.path.join(out_dir, "hair_short.glb"))
    build_long(os.path.join(out_dir, "hair_long.glb"))
    build_braid(os.path.join(out_dir, "hair_braid.glb"))
    build_topknot(os.path.join(out_dir, "hair_topknot.glb"))
