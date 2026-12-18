"""strata_decor - each stratum's own corner decoration: prop_<piece>_a<act>.glb for strata 2-4 (the first stratum,
the Barracks of the Pact, keeps the base prop_logs, prop_stone_chunks, prop_textiles and prop_parts).

The game puts them in room corners with a 1.7 x 1.7 m collision box, 1.5 m tall (Dungeon.cpp "Stores of the dead"),
so each fits about 1.6 m square, the origin on the floor at its centre. Kit::decor picks the stratum's variant.
- a2, the Containment Galleries: a broken cage, rubble with chains, a clutch of eggs, shed carapaces
- a3, the Aurelia Forges: a crucible on coal, a slag heap, a fallen gilded statue, ingot moulds and gears
- a4, the Hollow Heart: a giant ribcage, curse crystals, a pulsing pod, a bone heap

    blender -b --python assets-src/custom/strata_decor.py -- OUT_DIR [NAME ...] [--lineup PNG]
"""
import math
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools", "blender"))
import bpy  # noqa: E402
import hd_build as hb  # noqa: E402

args = sys.argv[sys.argv.index("--") + 1:]
LINEUP = None
if "--lineup" in args:
    i = args.index("--lineup")
    LINEUP = args[i + 1]
    del args[i:i + 2]
OUT = args[0]
ONLY = set(args[1:])


def rubble(p, rng, n, spread, colours, size=(0.05, 0.11)):
    for _ in range(n):
        a = rng.uniform(0, 2 * math.pi)
        d = rng.uniform(spread * 0.6, spread)
        p.ball((math.cos(a) * d, math.sin(a) * d, 0.04), rng.uniform(*size), rng.choice(colours),
               scale=(1.2, 1.0, 0.6), detail=0)


def chain(p, a, b, links, colour="iron_dark"):
    for k in range(links):
        t0, t1 = k / links, (k + 0.8) / links
        p0 = tuple(a[i] + (b[i] - a[i]) * t0 for i in range(3))
        p1 = tuple(a[i] + (b[i] - a[i]) * t1 for i in range(3))
        p.tube(p0, p1, 0.025, 0.025, colour, sides=4, twist=0.5 * (k % 2))


# --- a2: the Containment Galleries ---------------------------------------------------------------------------------
def cage_broken():
    """A creature cage, its door torn off and two bars bent outward; chains from the top."""
    p = hb.Part("prop_logs_a2")
    p.box((0, 0, 0.05), (1.4, 1.4, 0.1), "iron_dark")
    p.box((0, 0, 1.38), (1.4, 1.4, 0.08), "iron_dark")
    for k in range(16):
        side, t = divmod(k, 4)
        u = -0.6 + t * 0.4
        x, y = [(u, -0.65), (0.65, u), (-u, 0.65), (-0.65, -u)][side]
        if side == 0 and t in (1, 2):  # The bent ones on the front
            mid = (x * 1.5, -1.0, 0.7)
            p.tube((x, y, 0.1), mid, 0.025, 0.025, "rust", sides=5)
            p.tube(mid, (x, y, 1.34), 0.025, 0.025, "rust", sides=5)
        else:
            p.tube((x, y, 0.1), (x, y, 1.34), 0.025, 0.025, "iron", sides=5)
    door = [(0.75, -0.95), (1.25, -0.6)]  # Torn door on the floor
    p.box((1.0, -0.78, 0.04), (0.65, 0.5, 0.05), "iron_dark", rot=(0, 0, 0.6))
    for k in range(3):
        p.box((door[0][0] + 0.1 + k * 0.15, door[0][1] + 0.12 + k * 0.1, 0.08), (0.03, 0.5, 0.03), "iron",
              rot=(0, 0, 0.6))
    chain(p, (0.2, 0.1, 1.34), (0.1, 0.2, 0.3), 9)
    p.ball((0.1, 0.2, 0.25), 0.07, "iron_dark")  # A broken shackle
    p.ball((-0.3, 0.2, 0.08), 0.14, "bone_old", scale=(1.3, 0.8, 0.5))  # Something it left behind
    return p


def chained_rubble():
    """Collapsed masonry with a wall ring, a chain and a shackle; claw marks across the top block."""
    rng = random.Random(41)
    p = hb.Part("prop_stone_chunks_a2")
    blocks = [((-0.3, -0.1, 0.25), (0.75, 0.6, 0.5)), ((0.35, 0.25, 0.22), (0.6, 0.55, 0.44)),
              ((0.0, 0.1, 0.7), (0.55, 0.5, 0.4))]
    for (x, y, z), size in blocks:
        p.box((x, y, z), size, rng.choice(["stone_dark", "slate"]), rot=(0, rng.uniform(-0.1, 0.1),
                                                                         rng.uniform(-0.4, 0.4)), taper=0.9)
    for k in range(3):  # Claw marks
        p.box((-0.12 + k * 0.08, -0.155, 0.75), (0.02, 0.01, 0.3), "ink", rot=(0, 0.4, 0))
    p.tube((0.0, -0.16, 0.55), (0.0, -0.2, 0.55), 0.06, 0.06, "iron_dark", sides=6)  # The ring
    chain(p, (0.0, -0.22, 0.52), (0.5, -0.55, 0.04), 7)
    p.tube((0.55, -0.6, 0.06), (0.65, -0.6, 0.06), 0.07, 0.07, "rust", sides=8)  # Open shackle
    rubble(p, rng, 10, 0.75, ["stone", "stone_dark"])
    return p


def egg_clutch():
    """A clutch of pale eggs in a nest of webbing, one hatched, a sickly glow between them."""
    rng = random.Random(43)
    p = hb.Part("prop_textiles_a2")
    p.ball((0, 0, 0.0), 0.75, "ash", scale=(1.0, 1.0, 0.22), detail=1)
    eggs = [(-0.3, -0.2, 0.42), (0.25, -0.25, 0.38), (0.0, 0.25, 0.48), (-0.35, 0.35, 0.33), (0.4, 0.3, 0.36)]
    for i, (x, y, h) in enumerate(eggs):
        if i == 1:  # Hatched: the broken bottom half and shell shards
            p.tube((x, y, 0.08), (x, y, 0.28), 0.14, 0.18, "bone_old", sides=8)
            p.ball((x, y, 0.2), 0.12, "poison", scale=(1.0, 1.0, 0.3))
            for k in range(3):
                p.prism([(0, 0), (0.08, 0.02), (0.05, 0.1)], 0.01, "bone_old", y=y - 0.3 - k * 0.05)
            continue
        p.ball((x, y, h * 0.55), h * 0.45, "bone_old", scale=(0.75, 0.75, 1.15))
        p.ball((x + 0.05, y - 0.08, h * 0.6), 0.04, "soul_deep")  # A vein
    for _ in range(8):  # Web strands
        a = rng.uniform(0, 2 * math.pi)
        p.tube((math.cos(a) * 0.7, math.sin(a) * 0.7, 0.05), (math.cos(a) * 0.2, math.sin(a) * 0.2, 0.5), 0.008,
               0.008, "stone_pale", sides=3)
    p.ball((0, 0, 0.15), 0.08, "poison")
    return p


def husks():
    """Shed carapaces: big cracked shell plates, a curled leg, a hollow head shell."""
    rng = random.Random(47)
    p = hb.Part("prop_parts_a2")
    for k in range(4):
        a = k * 1.6 + 0.3
        x, y = math.cos(a) * 0.35, math.sin(a) * 0.3
        p.ball((x, y, 0.12), 0.32 - k * 0.03, rng.choice(["iron_dark", "slate"]), scale=(1.3, 0.9, 0.45))
        p.ball((x, y - 0.02, 0.17), 0.22 - k * 0.03, "ink", scale=(1.25, 0.85, 0.3))  # The hollow inside
    p.ball((0.05, 0.05, 0.55), 0.26, "slate", scale=(1.0, 0.85, 0.75))  # Head shell on top
    for s in (-1, 1):
        p.ball((0.05 + s * 0.1, -0.15, 0.6), 0.05, "ink")
        p.tube((0.05 + s * 0.12, 0.1, 0.75), (0.05 + s * 0.3, 0.25, 1.25), 0.04, 0.0, "slate", sides=5)  # Horns
    pts = [(0.6, -0.4, 0.05), (0.75, -0.35, 0.35), (0.6, -0.5, 0.55), (0.45, -0.6, 0.45)]
    for a, b in zip(pts, pts[1:]):  # A curled leg
        p.tube(a, b, 0.04, 0.03, "iron_dark", sides=5)
    return p


# --- a3: the Aurelia Forges ------------------------------------------------------------------------------------------
def crucible():
    """A crucible of molten gold on a heap of coal, a long pouring iron leaning on it."""
    rng = random.Random(51)
    p = hb.Part("prop_logs_a3")
    p.ball((0, 0, 0.0), 0.75, "ink", scale=(1.0, 1.0, 0.4), detail=1)
    for _ in range(14):
        a, d = rng.uniform(0, 2 * math.pi), rng.uniform(0.2, 0.7)
        p.ball((math.cos(a) * d, math.sin(a) * d, 0.2 - d * 0.2), 0.08, rng.choice(["ink", "ink", "ember"]),
               detail=0)
    p.tube((0, 0, 0.25), (0, 0, 0.85), 0.28, 0.36, "iron_dark", sides=10)
    p.tube((0, 0, 0.84), (0, 0, 0.88), 0.38, 0.38, "rust", sides=10)
    p.tube((0, 0, 0.8), (0, 0, 0.83), 0.33, 0.33, "gold_light", sides=10)  # Molten gold
    p.ball((0.1, -0.05, 0.83), 0.08, "flame", scale=(1.0, 1.0, 0.3))
    p.tube((0.5, 0.5, 0.0), (0.2, 0.15, 1.45), 0.025, 0.025, "iron", sides=5)  # The pouring iron
    p.tube((0.2, 0.15, 1.45), (0.1, 0.05, 1.5), 0.05, 0.05, "wood_dark", sides=5)
    return p


def slag_heap():
    """Cooled slag with molten seams still glowing, a cracked mould on top."""
    rng = random.Random(53)
    p = hb.Part("prop_stone_chunks_a3")
    for k in range(5):
        a = k * 1.25
        p.ball((math.cos(a) * 0.35, math.sin(a) * 0.3, 0.2), rng.uniform(0.28, 0.38), "stone_dark",
               scale=(1.1, 1.0, 0.75), detail=1)
    p.ball((0, 0, 0.45), 0.35, "ash", scale=(1.0, 1.0, 0.8), detail=1)
    for k in range(4):  # Seams
        a = k * 1.6 + 0.4
        p.box((math.cos(a) * 0.32, math.sin(a) * 0.32, 0.35), (0.04, 0.3, 0.03), "ember", rot=(0.4, 0, a))
    p.box((0.05, 0.0, 0.82), (0.5, 0.25, 0.12), "iron_dark", rot=(0, 0.15, 0.3))  # Mould
    p.box((0.05, 0.0, 0.88), (0.4, 0.15, 0.02), "gold", rot=(0, 0.15, 0.3))
    rubble(p, rng, 8, 0.75, ["stone_dark", "ash"])
    return p


def fallen_statue():
    """A gilded statue's head and an open hand fallen from a plinth, gold leaf peeling off the bronze."""
    p = hb.Part("prop_textiles_a3")
    p.box((0.35, 0.35, 0.25), (0.7, 0.7, 0.5), "stone_light", taper=0.9)  # Plinth
    p.box((0.35, 0.35, 0.53), (0.8, 0.8, 0.07), "stone_pale")
    p.box((0.35, 0.35, 0.7), (0.35, 0.3, 0.3), "bronze")  # The feet left standing
    # The head, on its side
    p.ball((-0.35, -0.2, 0.34), 0.34, "gold", scale=(0.85, 1.0, 1.0), detail=1)
    p.box((-0.35, -0.54, 0.36), (0.1, 0.08, 0.16), "gold", taper=0.6)  # Nose
    for s in (-1, 1):
        p.box((-0.35 + s * 0.12, -0.5, 0.46), (0.1, 0.04, 0.035), "ink")  # Closed eyes
    p.ball((-0.15, -0.3, 0.55), 0.12, "bronze", scale=(1.2, 1.0, 0.4))  # Peeled leaf
    p.tube((-0.35, -0.2, 0.68), (-0.35, -0.2, 0.74), 0.2, 0.22, "gold_light", sides=8)  # Crown band
    # The hand, palm up
    p.box((0.45, -0.45, 0.1), (0.4, 0.32, 0.18), "gold")
    for k in range(4):
        p.tube((0.3 + k * 0.1, -0.55, 0.15), (0.3 + k * 0.1, -0.78, 0.25), 0.04, 0.035, "gold", sides=5)
    p.tube((0.7, -0.4, 0.15), (0.82, -0.6, 0.3), 0.045, 0.04, "gold", sides=5)
    return p


def moulds_gears():
    """Ingot moulds stacked askew, a broken cog wheel and a few gold ingots."""
    p = hb.Part("prop_parts_a3")
    for k in range(3):
        p.box((-0.25 + k * 0.03, -0.2, 0.08 + k * 0.15), (0.8, 0.35, 0.14), "iron_dark", rot=(0, 0, k * 0.15))
        p.box((-0.25 + k * 0.03, -0.2, 0.155 + k * 0.15), (0.7, 0.25, 0.01), "ink", rot=(0, 0, k * 0.15))
    c, r = (0.3, 0.35, 0.6), 0.5  # The cog, standing
    p.tube((c[0], c[1] - 0.06, c[2]), (c[0], c[1] + 0.06, c[2]), r, r, "bronze", sides=12)
    p.tube((c[0], c[1] - 0.08, c[2]), (c[0], c[1] + 0.08, c[2]), 0.12, 0.12, "iron", sides=8)
    for k in range(10):
        if k in (3, 4):
            continue  # Broken teeth
        a = k * 2 * math.pi / 12
        p.box((c[0] + math.cos(a) * (r + 0.06), c[1], c[2] + math.sin(a) * (r + 0.06)), (0.12, 0.1, 0.1), "bronze",
              rot=(0, -a, 0))
    for k in range(4):
        p.box((-0.4 + k * 0.2, 0.45, 0.04), (0.16, 0.08, 0.06), "gold", taper=0.8)
    return p


# --- a4: the Hollow Heart --------------------------------------------------------------------------------------------
def ribcage():
    """Ribs of something vast arching out of the floor, a spine along the ground."""
    p = hb.Part("prop_logs_a4")
    for k in range(6):  # Vertebrae
        p.ball((-0.7 + k * 0.28, 0.45, 0.08), 0.12, "bone_old", scale=(1.0, 1.2, 0.8))
    for k in range(4):
        x = -0.55 + k * 0.36
        h = 1.4 - abs(k - 1.5) * 0.2
        pts = [(x, 0.45, 0.1), (x, 0.0, h * 0.85), (x, -0.45, h), (x, -0.75, h * 0.7)]
        radii = [0.07, 0.06, 0.05, 0.02]
        for i in range(3):
            p.tube(pts[i], pts[i + 1], radii[i], radii[i + 1], "bone", sides=6)
    p.ball((0.0, -0.1, 0.05), 0.5, "blood", scale=(1.3, 1.0, 0.12))  # A stain beneath
    return p


def curse_crystals():
    """A cluster of curse crystals breaking through the stone, one tall, glowing."""
    rng = random.Random(61)
    p = hb.Part("prop_stone_chunks_a4")
    p.ball((0, 0, 0.0), 0.7, "stone_dark", scale=(1.0, 1.0, 0.3), detail=1)
    shards = [((0, 0, 0.05), (0.05, -0.05, 1.45), 0.2), ((0.3, 0.2, 0.05), (0.55, 0.35, 0.85), 0.14),
              ((-0.3, 0.15, 0.05), (-0.6, 0.3, 0.9), 0.15), ((0.1, -0.35, 0.05), (0.2, -0.65, 0.6), 0.1),
              ((-0.2, -0.25, 0.05), (-0.4, -0.5, 0.55), 0.09)]
    for a, b, r in shards:
        mid = tuple(a[i] + (b[i] - a[i]) * 0.75 for i in range(3))
        p.tube(a, mid, r, r * 0.9, "curse", sides=6)
        p.tube(mid, b, r * 0.9, 0.0, "soul_deep", sides=6)
    rubble(p, rng, 8, 0.7, ["stone_dark", "curse"], size=(0.04, 0.08))
    return p


def heart_pod():
    """A pulsing pod of flesh rooted by veins, its skin split by glowing seams."""
    p = hb.Part("prop_textiles_a4")
    p.ball((0, 0, 0.5), 0.55, "cloth_crimson", scale=(1.0, 0.9, 1.1), detail=2)
    for k in range(5):  # Seams of light all round
        a = k * 2 * math.pi / 5
        p.box((math.cos(a) * 0.53, math.sin(a) * 0.48, 0.52), (0.06, 0.06, 0.55), "glow_red", rot=(0, 0, a))
    p.ball((0, 0, 1.08), 0.12, "blood", scale=(1.0, 1.0, 0.6))  # The knot on top
    for k in range(7):  # Veins along the floor
        a = k * 2 * math.pi / 7 + 0.2
        p.tube((math.cos(a) * 0.4, math.sin(a) * 0.36, 0.08), (math.cos(a) * 0.62, math.sin(a) * 0.58, 0.04), 0.06,
               0.05, "blood", sides=5)
        p.tube((math.cos(a) * 0.62, math.sin(a) * 0.58, 0.04), (math.cos(a + 0.2) * 0.82, math.sin(a + 0.2) * 0.78,
                                                                 0.02), 0.05, 0.02, "blood", sides=5)
    return p


def bone_heap():
    """Skulls and long bones in a heap, a soul wisp rising from it."""
    rng = random.Random(67)
    p = hb.Part("prop_parts_a4")
    p.ball((0, 0, 0.0), 0.65, "ash", scale=(1.0, 1.0, 0.35), detail=1)
    for _ in range(10):
        a, d = rng.uniform(0, 2 * math.pi), rng.uniform(0.0, 0.5)
        x, y = math.cos(a) * d, math.sin(a) * d
        b = rng.uniform(0, math.pi)
        z = 0.25 - d * 0.25
        p.tube((x - math.cos(b) * 0.25, y - math.sin(b) * 0.25, z), (x + math.cos(b) * 0.25, y + math.sin(b) * 0.25,
                                                                      z + 0.08), 0.03, 0.03, "bone", sides=5)
    for k, (x, y, z) in enumerate([(0.0, -0.1, 0.42), (-0.3, -0.3, 0.2), (0.3, -0.25, 0.22), (0.05, 0.3, 0.3)]):
        p.ball((x, y, z), 0.13, "bone" if k else "bone_old", scale=(0.9, 1.0, 0.95))
        for s in (-1, 1):
            p.ball((x + s * 0.045, y - 0.11, z + 0.01), 0.032, "ink")
        p.box((x, y - 0.09, z - 0.08), (0.1, 0.08, 0.06), "bone_old")
    p.ball((0.0, -0.1, 0.85), 0.09, "soul", scale=(0.7, 0.7, 2.0))
    p.ball((0.05, -0.1, 1.15), 0.05, "soul", scale=(0.7, 0.7, 1.8))
    return p


DECOR = {
    "prop_logs_a2": cage_broken, "prop_stone_chunks_a2": chained_rubble, "prop_textiles_a2": egg_clutch,
    "prop_parts_a2": husks,
    "prop_logs_a3": crucible, "prop_stone_chunks_a3": slag_heap, "prop_textiles_a3": fallen_statue,
    "prop_parts_a3": moulds_gears,
    "prop_logs_a4": ribcage, "prop_stone_chunks_a4": curse_crystals, "prop_textiles_a4": heart_pod,
    "prop_parts_a4": bone_heap,
}

built = []
for name, build in DECOR.items():
    if ONLY and name not in ONLY:
        continue
    hb.reset()
    ob = build().object()
    ob.name = name
    path = os.path.join(OUT, name + ".glb")
    hb.export_glb(path)
    print("wrote", path, "triangles", hb.triangles([ob]))
    built.append(path)

if LINEUP:
    hb.reset()
    for i, path in enumerate(built):
        before = set(bpy.context.scene.objects)
        bpy.ops.import_scene.gltf(filepath=path)
        for o in set(bpy.context.scene.objects) - before:
            if o.parent is None:
                o.location.x += (i % 4) * 2.0
                o.location.y += (i // 4) * 2.4
    hb.preview(LINEUP, views=((0.35, -1.0), (-0.5, -0.8)), size=(1400, 900))
