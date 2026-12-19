"""env_kit - the dungeon pieces of the three acts (floors, walls, pillars, columns, gates, grates, spike traps).

Every piece sits on the 4 m grid exactly like the KayKit pieces it replaces (same origin and extents), so the
game places them unchanged:
- floors: 4 x 4 m, walking surface at z ~0.03, slab down to z -0.1;
- walls: x -2..2, z 0..4, y -0.5..0.5 (front = -Y); pillars 1.5 x 1.5 x 4; columns 0.7 x 1.4;
- the spike tile has a child node "spikes" (tips at z 2.0 in its rest pose: the game slides it down);
- the gate is a whole wall piece with a portcullis (the game raises and sinks the piece).

    blender -b --python assets-src/custom/env_kit.py -- OUT_DIR [PIECE ...]
Writes OUT_DIR/env_<piece>_a<act>.glb for each of the four strata (all pieces when none are named).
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
OUT = args[0]
ONLY = set(args[1:])

# --- The acts' materials --------------------------------------------------------------------------------------
ACTS = {
    1: {  # The Ossuary: pale old stone and bone
        "mortar": "mortar", "stones": ["stone_pale", "stone_light", "stone_light", "bone_old"],
        "trim": "stone_light", "dark": "stone_dark", "accent": "bone", "metal": "iron_dark", "growth": None,
    },
    2: {  # The Catacombs: darker stone, moss, earth
        "mortar": "mud", "stones": ["stone", "stone", "stone_light", "stone_dark"],
        "trim": "stone", "dark": "stone_dark", "accent": "bone_old", "metal": "iron_dark", "growth": "moss",
    },
    3: {  # The Hollow Keep: dark slate and iron
        "mortar": "ink", "stones": ["slate", "slate", "stone_dark", "stone_dark"],
        "trim": "stone_dark", "dark": "ink", "accent": "iron", "metal": "iron_dark", "growth": None,
    },
    4: {  # The Hollow Heart: black stone split by veins of Aurelia
        "mortar": "gold", "core": "stone_dark", "stones": ["ink", "stone_dark", "ink", "slate"],
        "trim": "stone_dark", "dark": "ink", "accent": "gold_light", "metal": "gold", "growth": "gold_light",
    },
}


def rows(rng, length, lo, hi, gap):
    """Splits [0, length] into pieces lo..hi long (the last one absorbs the rest); returns (start, size) minus gaps."""
    out, pos = [], 0.0
    while pos < length - 1e-6:
        size = rng.uniform(lo, hi)
        if length - (pos + size) < lo:
            size = length - pos
        out.append((pos + gap / 2, size - gap))
        pos += size
    return out


# --- Floors -------------------------------------------------------------------------------------------------------
def flagstones(p, act, rng, skip=None, lo=0.7, hi=1.4, hole=0.0):
    """A 4 x 4 slab with irregular flagstones on top; skip(x, y) leaves a stone out (holes, pits).
    hole > 0 leaves a square opening of that half-size in the slab (a pit under it)."""
    a = ACTS[act]
    if hole > 0.0:  # The slab as a frame around the opening
        band = 2.0 - hole
        for s in (-1, 1):
            p.box((0, s * (hole + band / 2), -0.05), (4.0, band, 0.1), a["mortar"])
            p.box((s * (hole + band / 2), 0, -0.05), (band, 2 * hole, 0.1), a["mortar"])
    else:
        p.box((0, 0, -0.05), (4.0, 4.0, 0.1), a["mortar"])
    for y0, h in rows(rng, 4.0, lo, hi, 0.05):
        for x0, w in rows(rng, 4.0, lo, hi * 1.2, 0.05):
            cx, cy = x0 + w / 2 - 2, y0 + h / 2 - 2
            if skip and skip(cx, cy, w, h):
                continue
            top = rng.uniform(0.02, 0.045)
            p.box((cx, cy, top / 2), (w, h, top), rng.choice(a["stones"]), rot=(0, 0, rng.uniform(-0.02, 0.02)))


def floor(act, alt):
    rng = random.Random(act * 10 + alt)
    a = ACTS[act]
    p = hb.Part("floor")
    if act == 3 and alt:  # Dark planks with iron nails
        p.box((0, 0, -0.05), (4.0, 4.0, 0.1), "stone_dark")
        for x0, w in rows(rng, 4.0, 0.36, 0.44, 0.03):
            for y0, h in rows(rng, 4.0, 1.2, 2.8, 0.03):
                cx, cy = x0 + w / 2 - 2, y0 + h / 2 - 2
                p.box((cx, cy, 0.02), (w, h, 0.04), rng.choice(["wood_dark", "wood_dark", "wood"]))
                for end in (-1, 1):
                    p.box((cx, cy + end * (h / 2 - 0.08), 0.042), (0.03, 0.03, 0.01), a["metal"])
        return [p.object()]
    if act == 4 and alt:  # Cracked black stone with low Aurelia crystal clusters near edges
        flagstones(p, act, rng, lo=0.5, hi=1.0)
        for _ in range(4):
            x, y = rng.choice([-1.5, 1.5]) * rng.uniform(0.85, 1.0), rng.uniform(-1.5, 1.5)
            for k in range(3):
                a = rng.uniform(0, 2 * math.pi)
                tip = (x + math.cos(a) * 0.12, y + math.sin(a) * 0.12, rng.uniform(0.08, 0.14))
                p.tube((x, y, 0.0), tip, rng.uniform(0.04, 0.06), 0.0, rng.choice(["gold_light", "gold"]), sides=5)
        return [p.object()]
    if act == 2 and alt:  # Packed earth with sunken stones and moss
        p.box((0, 0, -0.04), (4.0, 4.0, 0.12), "dirt")
        # Every stone and moss patch at its own height: overlapping pieces with level tops would flicker
        for k in range(9):
            x, y = rng.uniform(-1.7, 1.7), rng.uniform(-1.7, 1.7)
            top = 0.04 + k * 0.006
            p.box((x, y, top / 2 - 0.005), (rng.uniform(0.35, 0.8), rng.uniform(0.3, 0.7), top + 0.01),
                  rng.choice(a["stones"]), rot=(0, 0, rng.uniform(0, math.pi)))
        for k in range(5):
            x, y = rng.uniform(-1.6, 1.6), rng.uniform(-1.6, 1.6)
            top = 0.012 + k * 0.005
            p.box((x, y, top / 2 - 0.005), (rng.uniform(0.4, 0.9), rng.uniform(0.3, 0.6), top + 0.01), "moss",
                  rot=(0, 0, rng.uniform(0, math.pi)))
        for _ in range(4):
            x, y = rng.uniform(-1.7, 1.7), rng.uniform(-1.7, 1.7)
            p.ball((x, y, 0.06), rng.uniform(0.08, 0.16), rng.choice(["stone", "slate"]), scale=(1.2, 1.0, 0.6))
        return [p.object()]
    flagstones(p, act, rng)
    if alt:  # Rubble and bones in a corner
        for _ in range(6):
            x, y = rng.uniform(0.6, 1.7), rng.uniform(0.6, 1.7)
            p.ball((x, y, 0.08), rng.uniform(0.08, 0.18), rng.choice(a["stones"]), scale=(1.3, 1.0, 0.7))
        for _ in range(4):
            x, y, t = rng.uniform(-1.6, 0.4), rng.uniform(0.3, 1.6), rng.uniform(0, math.pi)
            d = (math.cos(t) * 0.18, math.sin(t) * 0.18, 0)
            p.tube((x - d[0], y - d[1], 0.06), (x + d[0], y + d[1], 0.06), 0.022, 0.018, a["accent"], sides=5)
        p.ball((-0.9, 1.2, 0.09), 0.08, a["accent"], scale=(1.0, 1.15, 0.9))  # A skull
        p.box((-0.9, 1.12, 0.09), (0.05, 0.03, 0.025), "eye_dark")
        if a["growth"]:
            p.box((0.8, -1.0, 0.05), (1.0, 0.6, 0.02), a["growth"], rot=(0, 0, 0.4))
    return [p.object()]


# --- Walls --------------------------------------------------------------------------------------------------------
def courses(p, act, rng, y_face, sign, x0=-2.0, x1=2.0, z0=0.0, z1=4.0, holes=None, plinth=True):
    """Staggered stone courses on one face (sign -1 = front at y -0.5, +1 = back)."""
    a = ACTS[act]
    z = z0
    first = True
    while z < z1 - 1e-6:
        h = 0.32 if (first and plinth and z0 == 0.0) else rng.uniform(0.38, 0.5)
        h = min(h, z1 - z)
        for xs, w in rows(rng, x1 - x0, 0.45, 0.85, 0.035):
            cx, cz = x0 + xs + w / 2, z + h / 2
            if holes and holes(cx, cz):
                continue
            depth = rng.uniform(0.05, 0.09) if not (first and plinth) else 0.12
            colour = a["trim"] if (first and plinth) else rng.choice(a["stones"])
            p.box((cx, y_face + sign * depth / 2, cz), (w, depth, h - 0.035), colour)
        z += h
        first = False


def wall(act, cracked):
    rng = random.Random(100 + act * 10 + cracked)
    a = ACTS[act]
    p = hb.Part("wall")
    p.box((0, 0, 1.95), (4.0, 0.84, 3.9), a.get("core", a["mortar"]))  # Core (the stones bring it to 1 m)
    missing = set()
    if cracked:
        missing = {(round(rng.uniform(-1.4, 1.4), 1), round(rng.uniform(0.8, 3.2), 1)) for _ in range(5)}

    def hole(cx, cz):
        return any(abs(cx - mx) < 0.35 and abs(cz - mz) < 0.25 for mx, mz in missing)

    courses(p, act, rng, -0.42, -1, z1=3.9, holes=hole if cracked else None)
    courses(p, act, rng, 0.42, 1, z1=3.9)
    p.box((0, 0, 3.95), (4.0, 1.0, 0.1), a["trim"])  # Coping
    if cracked:
        for mx, mz in missing:  # Dark sockets where blocks fell out
            p.box((mx, -0.44, mz), (0.6, 0.04, 0.4), a["dark"])
        x, z = rng.uniform(-0.8, 0.2), 0.3
        for k in range(7):  # A crack climbing the wall (each segment a hair deeper, so the joints don't flicker)
            nx, nz = x + rng.uniform(-0.35, 0.35), z + rng.uniform(0.35, 0.5)
            mx, mz = (x + nx) / 2, (z + nz) / 2
            ang = math.atan2(nx - x, nz - z)
            p.box((mx, -0.5 - (k % 2) * 0.004, mz), (0.04, 0.02, math.hypot(nx - x, nz - z)), a["dark"],
                  rot=(0, ang, 0))
            x, z = nx, nz
        for _ in range(6):  # Rubble grounded cleanly at its foot
            p.ball((rng.uniform(-1.55, 1.55), rng.uniform(-0.62, -0.52), 0.06), rng.uniform(0.06, 0.11),
                   rng.choice(a["stones"]), scale=(1.3, 0.8, 0.55))
    if a["growth"]:
        for k in range(6):  # Moss clamped strictly inside [-1.95, +1.95] tile boundary
            mw = rng.uniform(0.35, 0.72)
            mx = rng.uniform(-1.90 + mw * 0.5, 1.90 - mw * 0.5)
            p.box((mx, -0.51 - k * 0.003, rng.uniform(0.2, 0.7)), (mw, 0.02, 0.3), a["growth"])
    if act == 3:
        for x in (-1.2, 1.2):  # Iron tie plates
            p.box((x, -0.51, 2.6), (0.18, 0.02, 0.18), "iron")
            p.box((x, -0.52, 2.6), (0.05, 0.02, 0.05), "iron_dark")
    return [p.object()]


def gate(act):
    """A wall with an arched opening 2 m wide and 3 m high, closed by a portcullis."""
    rng = random.Random(200 + act)
    a = ACTS[act]
    p = hb.Part("gate")
    for x0, x1 in ((-2.0, -1.0), (1.0, 2.0)):
        p.box(((x0 + x1) / 2, 0, 1.95), (1.0, 0.84, 3.9), a.get("core", a["mortar"]))
        courses(p, act, rng, -0.42, -1, x0, x1, z1=3.9)
        courses(p, act, rng, 0.42, 1, x0, x1, z1=3.9)
    p.box((0, 0, 3.45), (2.0, 0.84, 0.9), a.get("core", a["mortar"]))
    courses(p, act, rng, -0.42, -1, -1.0, 1.0, 3.0, 3.9, plinth=False)
    courses(p, act, rng, 0.42, 1, -1.0, 1.0, 3.0, 3.9, plinth=False)
    p.box((0, 0, 3.95), (4.0, 1.0, 0.1), a["trim"])
    for side in (-1, 1):  # Voussoirs: a frame of dressed stones around the opening
        for k in range(5):
            p.box((side * 1.06, 0, 0.3 + k * 0.6), (0.16, 1.04, 0.56), a["trim"])
    for k in range(7):
        p.box((-0.9 + k * 0.3, 0, 3.08), (0.28, 1.04, 0.18), a["trim"])
    p.box((0, -0.53, 3.3), (0.3, 0.06, 0.34), a["accent"])  # Keystone
    bars = a["metal"]
    for k in range(9):  # The portcullis
        x = -0.95 + k * (1.9 / 8)
        p.tube((x, 0, 0.0), (x, 0, 3.0), 0.03, 0.03, bars, sides=6)
        p.tube((x, 0, -0.05), (x, 0, 0.08), 0.03, 0.0, bars, sides=6)  # Points into the floor
    for z in (0.7, 1.6, 2.5):
        p.box((0, 0, z), (1.95, 0.05, 0.06), bars)
    return [p.object()]


# --- Pillars and columns -------------------------------------------------------------------------------------------
def pillar(act):
    a = ACTS[act]
    rng = random.Random(300 + act)
    p = hb.Part("pillar")
    p.box((0, 0, 0.2), (1.5, 1.5, 0.4), a["trim"])
    p.box((0, 0, 0.45), (1.36, 1.36, 0.1), a["mortar"])
    z = 0.5
    while z < 3.5 - 1e-6:  # Shaft of stacked blocks with mortar joints
        h = min(rng.uniform(0.45, 0.6), 3.5 - z)
        p.box((0, 0, z + h / 2), (1.2, 1.2, h - 0.04), rng.choice(a["stones"][:3]))
        p.box((0, 0, z + h - 0.02), (1.14, 1.14, 0.04), a["mortar"])
        z += h
    p.box((0, 0, 3.55), (1.36, 1.36, 0.1), a["mortar"])
    p.box((0, 0, 3.8), (1.5, 1.5, 0.4), a["trim"])
    if act == 3:
        for z in (1.2, 2.6):  # Iron bands
            p.box((0, 0, z), (1.24, 1.24, 0.1), "iron_dark")
    if a["growth"]:
        p.box((0.0, -0.61, 0.7), (0.9, 0.03, 0.5), a["growth"])
    return [p.object()]


def column(act):
    a = ACTS[act]
    p = hb.Part("column")
    p.box((0, 0, 0.075), (0.7, 0.7, 0.15), a["trim"])
    p.tube((0, 0, 0.15), (0, 0, 0.9), 0.28, 0.27, a["stones"][0], sides=10)
    p.tube((0, 0, 0.9), (0, 0, 1.25), 0.27, 0.265, a["stones"][1], sides=10)
    p.box((0.08, 0.0, 1.3), (0.4, 0.42, 0.16), a["stones"][1], rot=(0.35, 0.2, 0.0))  # The broken top
    p.box((-0.12, 0.05, 1.36), (0.22, 0.3, 0.1), a["stones"][0], rot=(0.0, -0.5, 0.2))
    p.tube((0.20, -0.18, 0.06), (0.30, 0.05, 0.06), 0.06, 0.05, a["stones"][0], sides=6)  # Compact fallen piece
    p.ball((-0.24, -0.24, 0.045), 0.055, a["stones"][1], scale=(1.2, 1.0, 0.65))
    if a["growth"]:
        p.box((0, -0.28, 0.35), (0.32, 0.03, 0.35), a["growth"])
    return [p.object()]


# --- Grates and spikes (act-styled floor around them) ---------------------------------------------------------------
def grate(act, open_):
    rng = random.Random(400 + act)
    a = ACTS[act]
    p = hb.Part("grate")
    flagstones(p, act, rng, skip=lambda cx, cy, w, h: abs(cx) < 1.0 + w / 2 and abs(cy) < 1.0 + h / 2, hole=1.0)
    # Rim around the 2 x 2 hole and the pit under it
    for s in (-1, 1):
        p.box((0, s * 1.075, 0.015), (2.32, 0.17, 0.05), a["trim"])  # Inner edge 1 cm proud of the slab's
        p.box((s * 1.075, 0, 0.015), (0.17, 1.98, 0.05), a["trim"])
    for s in (-1, 1):  # Pit walls
        p.box((0, s * 1.0, -0.51), (2.0, 0.04, 0.98), a["dark"])  # Their tops under the rim, not level with it
        p.box((s * 1.0, 0, -0.51), (0.04, 2.0, 0.98), a["dark"])
    p.box((0, 0, -0.98), (2.0, 2.0, 0.04), "ink" if open_ else a["dark"])
    if open_:  # The grate swung up against one side of the rim
        p.box((0, 1.1, 0.5), (2.0, 0.05, 0.05), a["metal"])
        for k in range(9):
            x = -0.95 + k * (1.9 / 8)
            p.box((x, 1.12, 0.5), (0.05, 0.05, 1.0), a["metal"])
        p.box((0, 1.12, 0.96), (2.0, 0.05, 0.06), a["metal"])
    else:
        for k in range(9):
            t = -0.95 + k * (1.9 / 8)
            p.box((t, 0, 0.01), (0.05, 2.0, 0.05), a["metal"])
            p.box((0, t, 0.015), (2.0, 0.05, 0.05), a["metal"])
    return [p.object()]


def spikes(act):
    rng = random.Random(500 + act)
    a = ACTS[act]
    tile = hb.Part("tile")
    flagstones(tile, act, rng, skip=lambda cx, cy, w, h: abs(cx) < 1.1 + w / 2 and abs(cy) < 1.1 + h / 2)
    tile.box((0, 0, -0.015), (2.3, 2.3, 0.05), "iron_dark")  # The holed plate, its top 1 cm over the slab
    for i in range(6):
        for j in range(6):
            tile.box((-0.9 + i * 0.36, -0.9 + j * 0.36, 0.012), (0.12, 0.12, 0.008), "ink")
    for s in (-1, 1):
        tile.box((0, s * 1.18, 0.015), (2.5, 0.12, 0.05), a["trim"])
        tile.box((s * 1.18, 0, 0.015), (0.12, 2.24, 0.05), a["trim"])
    spikes_part = hb.Part("spikes")
    for i in range(6):
        for j in range(6):
            x, y = -0.9 + i * 0.36, -0.9 + j * 0.36
            spikes_part.tube((x, y, 0.0), (x, y, 1.55), 0.035, 0.035, "iron", sides=4)
            spikes_part.tube((x, y, 1.55), (x, y, 2.0), 0.035, 0.0, "steel_light", sides=4)
    tile_obj = tile.object()
    spikes_obj = spikes_part.object()
    spikes_obj.parent = tile_obj
    return [tile_obj, spikes_obj]


PIECES = {
    "floor": lambda act: floor(act, False),
    "floor_alt": lambda act: floor(act, True),
    "wall": lambda act: wall(act, False),
    "wall_cracked": lambda act: wall(act, True),
    "gate": gate,
    "pillar": pillar,
    "column": column,
    "grate": lambda act: grate(act, False),
    "grate_open": lambda act: grate(act, True),
    "spikes": spikes,
}

for name, build in PIECES.items():
    if ONLY and name not in ONLY:
        continue
    for act in ACTS:
        hb.reset()
        objects = build(act)
        objects[0].name = f"env_{name}_a{act}"
        path = os.path.join(OUT, f"env_{name}_a{act}.glb")
        hb.export_glb(path)
        print("wrote", path, "triangles", hb.triangles(objects))
