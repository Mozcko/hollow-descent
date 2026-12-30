"""weapons_kit - the player's weapons and shields (assets/game/weapons/wpn_<name>.glb).

Weapons: the grip (the right hand) at the origin, blade or head up (+Z), width along X, thickness along Y.
Two-handed weapons go on below the origin, where the left hand holds them. Shields: the hand behind the shield at
the origin, the face toward -Y. The game finds them by name (`ownWeapon()` in src/app/world/AppWorld.cpp).

    blender -b --python assets-src/custom/weapons_kit.py -- OUT_DIR [NAME ...] [--lineup PNG]
"""
import math
import os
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


def wrap(p, z0, z1, r, colour="leather_dark", bands=3):
    """A leather grip with a solid inner core tang so there are NEVER floating gaps between strips."""
    p.tube((0, 0, z0), (0, 0, z1), r * 0.86, r * 0.86, "iron_dark", sides=6)
    step = (z1 - z0) / bands
    for k in range(bands):
        p.tube((0, 0, z0 + k * step), (0, 0, z0 + (k + 1) * step - 0.002), r, r * 0.96, colour, sides=6,
               twist=k * 0.3)


def edge_strip(p, pts, colour="steel_light", depth=0.016, width=0.012):
    """A bright strip along an edge (list of x, z points), a little thicker than the blade."""
    for (x0, z0), (x1, z1) in zip(pts, pts[1:]):
        length = math.hypot(x1 - x0, z1 - z0)
        angle = math.atan2(x1 - x0, z1 - z0)
        p.box(((x0 + x1) / 2, 0, (z0 + z1) / 2), (width, depth, length + 0.004), colour, rot=(0, angle, 0))


def axe():
    p = hb.Part("wpn_axe")
    p.tube((0, 0, -0.12), (0, 0, 0.62), 0.018, 0.016, "wood", sides=6)
    wrap(p, -0.1, 0.08, 0.021)
    p.tube((0, 0, 0.45), (0, 0, 0.6), 0.03, 0.028, "iron_dark", sides=6)
    p.tube((0, 0, 0.6), (0, 0, 0.64), 0.022, 0.012, "iron_dark", sides=6)
    # The bearded blade: narrow at the haft, a curved edge reaching down
    blade = [(0.025, 0.48), (0.08, 0.47), (0.13, 0.42), (0.2, 0.36), (0.215, 0.45), (0.22, 0.54), (0.2, 0.64),
             (0.11, 0.6), (0.025, 0.58)]
    p.prism(blade, 0.014, "steel")
    edge_strip(p, [(0.2, 0.36), (0.215, 0.45), (0.22, 0.54), (0.2, 0.64)])
    p.prism([(-0.025, 0.49), (-0.025, 0.57), (-0.095, 0.53)], 0.016, "iron_dark")
    return p


def greataxe():
    p = hb.Part("wpn_greataxe")
    p.tube((0, 0, -0.45), (0, 0, 1.0), 0.022, 0.02, "wood_dark", sides=6)
    wrap(p, -0.42, -0.25, 0.026, "leather")
    wrap(p, -0.08, 0.08, 0.026, "leather")
    p.tube((0, 0, -0.5), (0, 0, -0.45), 0.018, 0.026, "iron_dark", sides=6)
    p.tube((0, 0, 0.72), (0, 0, 0.95), 0.035, 0.033, "iron_dark", sides=6)
    for s in (1, -1):  # Two crescents
        pts = [(0.03, 0.76), (0.12, 0.72), (0.22, 0.64), (0.26, 0.74), (0.27, 0.83), (0.26, 0.93), (0.22, 1.03),
               (0.12, 0.95), (0.03, 0.9)]
        pts = [(s * x, z) for x, z in pts]
        if s < 0:
            pts.reverse()
        p.prism(pts, 0.016, "iron")
        edge_strip(p, [(s * 0.22, 0.64), (s * 0.26, 0.74), (s * 0.27, 0.83), (s * 0.26, 0.93), (s * 0.22, 1.03)],
                   depth=0.018)
    p.tube((0, 0, 1.0), (0, 0, 1.1), 0.02, 0.0, "iron_dark", sides=4)
    return p


def greatsword():
    p = hb.Part("wpn_greatsword")
    p.box((0, 0, 0.72), (0.085, 0.014, 1.2), "steel", taper=0.7)
    p.prism([(-0.03, 1.31), (0.03, 1.31), (0, 1.4)], 0.014, "steel")
    p.box((0, 0, 0.62), (0.02, 0.016, 0.9), "iron")
    p.box((0, 0, 0.1), (0.36, 0.04, 0.04), "iron_dark")
    for s in (-1, 1):
        p.box((s * 0.19, 0, 0.08), (0.04, 0.04, 0.06), "iron_dark", rot=(0, s * 0.4, 0))
    p.box((0, 0, 0.15), (0.1, 0.05, 0.06), "iron_dark", taper=0.6)  # The ricasso's collar
    wrap(p, -0.27, 0.08, 0.019, bands=5)
    p.ball((0, 0, -0.3), 0.035, "iron_dark", scale=(1.0, 0.8, 1.0))
    return p


def daggers():
    p = hb.Part("wpn_daggers")
    p.box((0, 0, 0.18), (0.038, 0.01, 0.24), "steel_light", taper=0.45)
    p.prism([(-0.009, 0.299), (0.009, 0.299), (0, 0.33)], 0.01, "steel_light")
    p.box((0, 0, 0.05), (0.08, 0.025, 0.02), "bronze")
    wrap(p, -0.08, 0.04, 0.014, bands=2)
    p.ball((0, 0, -0.09), 0.02, "bronze")
    return p


def staff():
    p = hb.Part("wpn_staff")
    pts = [(0, 0, -0.8), (0.012, 0.004, -0.35), (-0.01, -0.006, 0.1), (0.014, 0.0, 0.5), (0.0, 0.0, 0.68)]
    radii = [0.022, 0.021, 0.02, 0.019, 0.018]
    for (a, ra), (b, rb) in zip(zip(pts, radii), zip(pts[1:], radii[1:])):
        p.tube(a, b, ra, rb, "wood_dark", sides=6)
    p.tube((0, 0, -0.8), (0, 0, -0.74), 0.024, 0.024, "iron_dark", sides=6)
    wrap(p, -0.05, 0.1, 0.025, "leather", bands=2)
    for k in range(3):  # Prongs curving up and around the crystal
        a = k * 2 * math.pi / 3
        cx, cy = math.cos(a), math.sin(a)
        mid = (cx * 0.05, cy * 0.05, 0.74)
        p.tube((0, 0, 0.67), mid, 0.012, 0.01, "wood_dark", sides=4)
        p.tube(mid, (cx * 0.02, cy * 0.02, 0.86), 0.01, 0.0, "wood_dark", sides=4)
    p.ball((0, 0, 0.78), 0.05, "soul", scale=(0.7, 0.7, 1.3))
    return p


def wand():
    p = hb.Part("wpn_wand")
    p.tube((0, 0, -0.08), (0, 0, 0.26), 0.013, 0.009, "bone", sides=6)
    for z in (0.02, 0.2):
        p.tube((0, 0, z), (0, 0, z + 0.012), 0.015, 0.015, "bronze", sides=6)
    for k in range(3):
        a = k * 2 * math.pi / 3
        p.tube((0, 0, 0.25), (math.cos(a) * 0.022, math.sin(a) * 0.022, 0.295), 0.005, 0.002, "bronze", sides=3)
    p.ball((0, 0, 0.28), 0.022, "glow_red")
    p.ball((0, 0, -0.085), 0.014, "bone_old")
    return p


def mace():
    p = hb.Part("wpn_mace")
    p.tube((0, 0, -0.1), (0, 0, 0.5), 0.016, 0.016, "iron_dark", sides=6)
    wrap(p, -0.08, 0.1, 0.02)
    p.tube((0, 0, 0.46), (0, 0, 0.6), 0.035, 0.03, "iron", sides=6)
    for k in range(6):
        a = k * math.pi / 3
        r0, r1 = 0.025, 0.085
        # A flange: a plate in the plane through the axis, rotated around Z
        pts = [(r0, 0.45), (r1 - 0.02, 0.47), (r1, 0.53), (r1 - 0.01, 0.58), (r0, 0.6)]
        vs = p.prism(pts, 0.012, "steel")
        for v in vs:
            x, y = v.co.x, v.co.y
            v.co.x, v.co.y = x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a)
    p.ball((0, 0, 0.62), 0.025, "iron")
    return p


def warhammer():
    p = hb.Part("wpn_warhammer")
    p.tube((0, 0, -0.45), (0, 0, 0.95), 0.02, 0.02, "wood_dark", sides=6)
    for s in (-1, 1):
        p.box((s * 0.022, 0, 0.725), (0.008, 0.02, 0.25), "iron_dark")
    p.box((0.03, 0, 0.92), (0.16, 0.08, 0.09), "iron")
    p.box((0.13, 0, 0.92), (0.06, 0.12, 0.12), "steel", taper=1.0)
    p.box((0.165, 0, 0.92), (0.012, 0.13, 0.13), "steel_light")
    p.tube((-0.04, 0, 0.93), (-0.24, 0, 0.87), 0.032, 0.004, "iron", sides=4)
    p.tube((0, 0, 0.965), (0, 0, 1.04), 0.018, 0.0, "iron_dark", sides=4)
    wrap(p, -0.42, -0.25, 0.024, "leather")
    wrap(p, -0.08, 0.08, 0.024, "leather")
    return p


def halberd():
    p = hb.Part("wpn_halberd")
    p.tube((0, 0, -0.95), (0, 0, 1.1), 0.02, 0.019, "wood", sides=6)
    p.tube((0, 0, -0.95), (0, 0, -0.88), 0.024, 0.023, "iron_dark", sides=6)
    wrap(p, -0.5, -0.35, 0.023)
    wrap(p, -0.08, 0.08, 0.023)
    p.tube((0, 0, 0.76), (0, 0, 1.1), 0.026, 0.024, "iron_dark", sides=6)  # Langets/socket
    blade = [(0.02, 0.82), (0.14, 0.8), (0.22, 0.76), (0.245, 0.88), (0.24, 1.0), (0.22, 1.1), (0.12, 1.04),
             (0.02, 1.04)]
    p.prism(blade, 0.014, "iron")
    edge_strip(p, [(0.22, 0.76), (0.245, 0.88), (0.24, 1.0), (0.22, 1.1)])
    p.prism([(-0.02, 0.9), (-0.02, 1.0), (-0.1, 0.94), (-0.15, 0.86), (-0.09, 0.91)], 0.016, "iron_dark")
    p.box((0, 0, 1.19), (0.05, 0.012, 0.22), "steel", taper=0.2)
    return p


def spear():
    p = hb.Part("wpn_spear")
    p.tube((0, 0, -0.85), (0, 0, 1.02), 0.018, 0.016, "wood_light", sides=6)
    p.tube((0, 0, -0.85), (0, 0, -0.78), 0.021, 0.021, "iron_dark", sides=6)
    wrap(p, -0.45, -0.3, 0.021, "leather")
    wrap(p, -0.06, 0.08, 0.021, "leather")
    p.tube((0, 0, 0.98), (0, 0, 1.06), 0.022, 0.016, "iron_dark", sides=6)
    p.prism([(0, 1.04), (0.03, 1.07), (0.06, 1.11), (0.04, 1.18), (0, 1.25), (-0.04, 1.18), (-0.06, 1.11),
             (-0.03, 1.07)], 0.012, "steel")
    p.box((0, 0, 1.15), (0.008, 0.016, 0.16), "steel_light")  # The midrib
    for s in (-1, 1):
        p.box((s * 0.012, 0.0, 0.95), (0.014, 0.006, 0.1), "cloth_crimson", rot=(0, s * 0.15, 0))
    return p


def sword():
    p = hb.Part("wpn_sword")
    p.box((0, 0, 0.53), (0.056, 0.012, 0.84), "steel", taper=0.58)
    p.prism([(-0.016, 0.945), (0.016, 0.945), (0, 1.03)], 0.012, "steel_light")
    p.box((0, 0, 0.48), (0.014, 0.016, 0.68), "steel_light")
    p.box((0, 0, 0.10), (0.24, 0.032, 0.028), "gold")
    for s in (-1, 1):
        p.ball((s * 0.125, 0, 0.10), 0.020, "gold")
    wrap(p, -0.10, 0.09, 0.018, "leather", bands=3)
    p.ball((0, 0, -0.125), 0.030, "gold", scale=(1.0, 0.8, 1.0))
    return p


def shield_kite():
    """The Pact kite shield (symmetric, handle on +Y = +0.025 matching shieldGrip())."""
    p = hb.Part("wpn_shield")
    outline = [(0.0, -0.39), (0.14, -0.24), (0.25, -0.02), (0.28, 0.22), (0.24, 0.37),
               (0.0, 0.39), (-0.24, 0.37), (-0.28, 0.22), (-0.25, -0.02), (-0.14, -0.24)]
    p.prism(outline, 0.032, "cloth_red", y=-0.016)
    p.prism([(x * 0.90, z * 0.92) for x, z in outline], 0.034, "steel", y=-0.019)
    p.prism([(x * 0.78, z * 0.82) for x, z in outline], 0.036, "cloth_red", y=-0.022)
    p.box((0.0, -0.042, 0.05), (0.055, 0.014, 0.42), "gold")
    p.box((0.0, -0.042, 0.11), (0.26, 0.014, 0.055), "gold")
    p.ball((0.0, -0.048, 0.11), 0.042, "gold_light", scale=(1.0, 0.55, 1.0))
    # Rear grip handle firmly welded to back of shield board at +Y
    p.box((0.0, 0.018, 0.0), (0.13, 0.040, 0.032), "leather_dark")
    return p


def shield_wooden():
    p = hb.Part("wpn_shield_wooden")
    p.tube((0, 0.008, 0), (0, -0.034, 0), 0.30, 0.30, "wood", sides=12)
    for x in (-0.15, 0.0, 0.15):
        h = 2 * math.sqrt(max(0.0, 0.29 ** 2 - x ** 2)) - 0.02
        p.box((x, -0.036, 0), (0.08, 0.008, h), "wood_dark")
    for k in range(12):  # Rim segments
        a = (k + 0.5) * 2 * math.pi / 12
        p.box((math.cos(a) * 0.30, -0.013, math.sin(a) * 0.30), (0.16, 0.05, 0.026), "iron_dark",
              rot=(0, -a + math.pi / 2, 0))
    p.ball((0, -0.044, 0), 0.070, "iron", scale=(1.0, 0.6, 1.0))
    # Handle welded into rear surface at +Y (matches shieldGrip())
    p.box((0, 0.022, 0), (0.13, 0.042, 0.032), "leather_dark")
    return p


def shield_tower():
    p = hb.Part("wpn_shield_tower")
    for x, rz in ((-0.18, 0.12), (0.0, 0.0), (0.18, -0.12)):
        y = -0.010 + abs(x) * 0.12
        p.box((x, y, 0), (0.185, 0.050, 1.12), "wood_dark", rot=(0, 0, rz))
    for z in (-0.4, 0.0, 0.4):
        for x, rz in ((-0.18, 0.12), (0.0, 0.0), (0.18, -0.12)):
            y = -0.038 + abs(x) * 0.12
            p.box((x, y, z), (0.195, 0.014, 0.052), "iron", rot=(0, 0, rz))
            for dx in (-0.06, 0.06):
                rx = x + dx * math.cos(rz)
                ry = y - 0.008 + dx * math.sin(rz)
                p.box((rx, ry, z), (0.016, 0.016, 0.016), "iron_dark", rot=(0, 0, rz))
    p.box((0, -0.046, 0), (0.06, 0.016, 1.0), "steel")
    p.box((0, 0.022, 0), (0.13, 0.042, 0.032), "leather_dark")
    return p


def shield_buckler():
    p = hb.Part("wpn_shield_buckler")
    p.tube((0, 0.006, 0), (0, -0.024, 0), 0.20, 0.20, "steel", sides=10)
    # Overlapping rim ring anchored cleanly into the shield disc
    p.tube((0, 0.008, 0), (0, -0.028, 0), 0.212, 0.212, "iron_dark", sides=10, caps=False)
    for k in range(10):
        a = k * 2 * math.pi / 10
        p.box((math.cos(a) * 0.195, -0.010, math.sin(a) * 0.195), (0.12, 0.036, 0.026), "iron_dark",
              rot=(0, -a + math.pi / 2, 0))
    p.ball((0, -0.032, 0), 0.075, "gold", scale=(1.0, 0.55, 1.0))
    p.box((0, 0.020, 0), (0.12, 0.038, 0.030), "leather_dark")
    return p


def shield_aurelia():
    p = hb.Part("wpn_shield_aurelia")
    outline = [(0.0, -0.36), (0.16, -0.22), (0.26, 0.02), (0.27, 0.28), (0.0, 0.32),
               (-0.27, 0.28), (-0.26, 0.02), (-0.16, -0.22)]
    p.prism(outline, 0.032, "gold", y=-0.016)
    p.prism([(x * 0.84, z * 0.84) for x, z in outline], 0.036, "cloth_purple", y=-0.020)
    p.ball((0, -0.044, 0.06), 0.065, "soul", scale=(0.8, 0.5, 1.2))
    p.box((0, -0.040, 0.06), (0.038, 0.014, 0.38), "gold_light")
    p.box((0, -0.040, 0.06), (0.28, 0.014, 0.038), "gold_light")
    p.box((0, 0.020, 0), (0.13, 0.040, 0.032), "leather_dark")
    return p


def shield_iron_round():
    p = hb.Part("wpn_shield_iron_round")
    p.tube((0, 0.008, 0), (0, -0.034, 0), 0.34, 0.34, "iron_dark", sides=12)
    p.tube((0, 0.002, 0), (0, -0.038, 0), 0.28, 0.28, "iron", sides=12)
    for k in range(8):
        a = k * math.pi / 4
        p.ball((math.cos(a) * 0.24, -0.042, math.sin(a) * 0.24), 0.020, "bronze")
    p.ball((0, -0.046, 0), 0.085, "steel", scale=(1.0, 0.65, 1.0))
    p.box((0, 0.022, 0), (0.13, 0.042, 0.032), "leather_dark")
    return p


# --- 9 New Weapons ------------------------------------------------------------------------------------------------
def rapier():
    p = hb.Part("wpn_rapier")
    p.box((0, 0, 0.56), (0.024, 0.010, 0.96), "steel_light", taper=0.25)
    p.ball((0, 0, 0.11), 0.055, "gold", scale=(1.1, 0.9, 0.55))  # Swept cup guard
    p.box((0, 0, 0.09), (0.20, 0.018, 0.016), "gold")
    p.tube((0, 0.028, 0.09), (0, 0.036, -0.09), 0.008, 0.008, "gold", sides=4)  # Knuckle bow
    wrap(p, -0.09, 0.08, 0.014, "cloth_red", bands=3)
    p.ball((0, 0, -0.11), 0.024, "gold")
    return p


def scimitar():
    p = hb.Part("wpn_scimitar")
    pts = [(0.0, 0.08), (0.04, 0.26), (0.09, 0.48), (0.12, 0.72), (0.08, 0.90),
           (0.03, 0.86), (0.05, 0.68), (0.02, 0.46), (-0.02, 0.26), (-0.03, 0.08)]
    p.prism(pts, 0.012, "steel")
    edge_strip(p, [(0.04, 0.26), (0.09, 0.48), (0.12, 0.72), (0.08, 0.90)], width=0.010, depth=0.014)
    p.box((0, 0, 0.08), (0.18, 0.028, 0.026), "bronze")
    wrap(p, -0.10, 0.07, 0.017, "leather_dark", bands=3)
    p.ball((0, 0, -0.12), 0.026, "bronze")
    return p


def flail():
    p = hb.Part("wpn_flail")
    p.tube((0, 0, -0.12), (0, 0, 0.50), 0.018, 0.016, "wood_dark", sides=6)
    wrap(p, -0.10, 0.08, 0.021, "leather", bands=3)
    p.tube((0, 0, 0.48), (0, 0, 0.55), 0.026, 0.024, "iron_dark", sides=6)
    # Rigid connected chain links (zero floating gaps!)
    p.tube((0, 0, 0.53), (0.06, 0, 0.66), 0.014, 0.014, "iron", sides=6)
    p.tube((0.06, 0, 0.64), (0.12, 0, 0.78), 0.014, 0.014, "iron", sides=6)
    p.ball((0.14, 0, 0.80), 0.075, "iron_dark", detail=1)
    for ax, ay, az in ((1,0,0),(-1,0,0),(0,1,0),(0,-1,0),(0,0,1),(0,0,-1)):
        p.tube((0.14, 0, 0.80), (0.14 + ax * 0.13, ay * 0.13, 0.80 + az * 0.13), 0.020, 0.0, "steel", sides=4)
    return p


def claymore():
    p = hb.Part("wpn_claymore")
    p.box((0, 0, 0.76), (0.078, 0.014, 1.32), "steel", taper=0.62)
    p.prism([(-0.024, 1.41), (0.024, 1.41), (0, 1.50)], 0.014, "steel_light")
    p.box((0, 0, 0.68), (0.018, 0.016, 1.05), "steel_light")
    for s in (-1, 1):
        p.box((s * 0.11, 0, 0.14), (0.24, 0.032, 0.028), "iron_dark", rot=(0, s * -0.35, 0))
        p.ball((s * 0.21, 0, 0.19), 0.026, "bronze")
    wrap(p, -0.28, 0.09, 0.020, "leather_dark", bands=5)
    p.ball((0, 0, -0.31), 0.038, "bronze", scale=(1.0, 0.8, 1.0))
    return p


def battleaxe():
    p = hb.Part("wpn_battleaxe")
    p.tube((0, 0, -0.14), (0, 0, 0.72), 0.020, 0.018, "wood_dark", sides=6)
    wrap(p, -0.12, 0.08, 0.023, "leather", bands=3)
    p.tube((0, 0, 0.50), (0, 0, 0.72), 0.032, 0.030, "bronze", sides=6)
    for s in (1, -1):
        pts = [(0.025, 0.52), (0.12, 0.48), (0.20, 0.42), (0.23, 0.54), (0.23, 0.66), (0.19, 0.76), (0.11, 0.70), (0.025, 0.68)]
        pts = [(s * x, z) for x, z in pts]
        if s < 0:
            pts.reverse()
        p.prism(pts, 0.014, "steel")
        edge_strip(p, [(s * 0.20, 0.42), (s * 0.23, 0.54), (s * 0.23, 0.66), (s * 0.19, 0.76)], depth=0.016)
    p.tube((0, 0, 0.71), (0, 0, 0.84), 0.022, 0.0, "iron_dark", sides=4)
    return p


def glaive():
    p = hb.Part("wpn_glaive")
    p.tube((0, 0, -0.92), (0, 0, 0.92), 0.019, 0.018, "wood_dark", sides=6)
    p.tube((0, 0, -0.96), (0, 0, -0.88), 0.008, 0.024, "iron_dark", sides=4)
    wrap(p, -0.48, -0.32, 0.023, "cloth_crimson", bands=3)
    wrap(p, -0.08, 0.08, 0.023, "cloth_crimson", bands=3)
    p.tube((0, 0, 0.82), (0, 0, 0.98), 0.028, 0.026, "gold", sides=6)
    pts = [(-0.02, 0.94), (0.03, 0.94), (0.09, 1.12), (0.11, 1.32), (0.06, 1.50), (0.0, 1.56), (-0.02, 1.36)]
    p.prism(pts, 0.014, "steel")
    edge_strip(p, [(0.03, 0.94), (0.09, 1.12), (0.11, 1.32), (0.06, 1.50), (0.0, 1.56)], depth=0.016)
    return p


def twin_claws():
    p = hb.Part("wpn_twin_claws")
    p.box((0, 0, 0.0), (0.075, 0.075, 0.14), "leather_dark")
    p.box((0, 0, 0.075), (0.095, 0.042, 0.036), "iron_dark")
    for x in (-0.032, 0.0, 0.032):
        p.prism([(x - 0.009, 0.07), (x + 0.009, 0.07), (x + 0.005, 0.28), (x, 0.36), (x - 0.005, 0.28)],
                0.010, "steel_light")
    return p


def aurelia_scepter():
    p = hb.Part("wpn_aurelia_scepter")
    p.tube((0, 0, -0.14), (0, 0, 0.56), 0.018, 0.022, "gold", sides=6)
    wrap(p, -0.10, 0.08, 0.022, "cloth_purple", bands=3)
    p.tube((0, 0, 0.52), (0, 0, 0.62), 0.046, 0.056, "gold_light", sides=6)
    for k in range(4):
        a = k * math.pi / 2
        p.tube((math.cos(a) * 0.045, math.sin(a) * 0.045, 0.60),
               (math.cos(a) * 0.068, math.sin(a) * 0.068, 0.72), 0.012, 0.006, "gold", sides=4)
    p.ball((0, 0, 0.70), 0.068, "soul", scale=(0.75, 0.75, 1.35))
    return p


def hollow_tome():
    p = hb.Part("wpn_hollow_tome")
    p.box((0, 0, 0.08), (0.20, 0.068, 0.28), "cloth_purple")
    p.box((0, 0, 0.08), (0.18, 0.052, 0.25), "parchment")
    p.box((-0.098, 0, 0.08), (0.022, 0.074, 0.286), "iron_dark")  # Spine
    p.ball((0.01, -0.036, 0.09), 0.036, "curse", scale=(0.9, 0.45, 1.2))
    p.box((0.095, 0, 0.08), (0.022, 0.062, 0.042), "gold")  # Clasp
    return p


# --- The families of delivery 2: a short and a long sword, the scythe, the gauntlets -------------------------------
def shortsword():
    """A broad leaf blade, made for close work."""
    p = hb.Part("wpn_shortsword")
    leaf = [(-0.026, 0.09), (0.026, 0.09), (0.022, 0.22), (0.036, 0.40), (0.026, 0.52), (0, 0.63), (-0.026, 0.52),
            (-0.036, 0.40), (-0.022, 0.22)]
    p.prism(leaf, 0.013, "steel")
    p.box((0, 0, 0.32), (0.012, 0.018, 0.42), "steel_light")
    p.box((0, 0, 0.08), (0.13, 0.036, 0.03), "bronze")
    wrap(p, -0.09, 0.07, 0.018, "leather", bands=3)
    p.ball((0, 0, -0.11), 0.032, "bronze", scale=(1.2, 0.8, 0.8))
    return p


def longsword():
    """Slim and long, a grip for both hands and a cross with drooping ends."""
    p = hb.Part("wpn_longsword")
    p.box((0, 0, 0.68), (0.052, 0.012, 1.10), "steel", taper=0.5)
    p.prism([(-0.013, 1.225), (0.013, 1.225), (0, 1.32)], 0.012, "steel_light")
    p.box((0, 0, 0.55), (0.012, 0.016, 0.80), "steel_light")
    p.box((0, 0, 0.12), (0.26, 0.026, 0.024), "iron_dark")
    for s in (-1, 1):
        p.box((s * 0.135, 0, 0.135), (0.03, 0.028, 0.05), "gold")
    wrap(p, -0.22, 0.11, 0.017, "cloth_red", bands=5)
    p.tube((0, 0.012, -0.25), (0, -0.012, -0.25), 0.036, 0.036, "gold", sides=8)
    return p


def scythe():
    """A bent haft and one long crescent, its edge inward."""
    p = hb.Part("wpn_scythe")
    p.tube((0, 0, -0.62), (0.02, 0, 0.1), 0.021, 0.021, "wood_dark", sides=6)
    p.tube((0.02, 0, 0.1), (-0.03, 0, 0.98), 0.021, 0.019, "wood_dark", sides=6)
    p.tube((0, 0, -0.66), (0, 0, -0.58), 0.012, 0.025, "iron_dark", sides=6)
    wrap(p, -0.34, -0.18, 0.025, "cloth_purple")
    wrap(p, -0.08, 0.08, 0.026, "cloth_purple")
    p.tube((-0.025, 0, 0.88), (-0.032, 0, 1.04), 0.032, 0.03, "iron_dark", sides=6)
    outer = [(-0.05, 1.05), (0.08, 1.12), (0.26, 1.12), (0.44, 1.04), (0.58, 0.88), (0.66, 0.66)]
    inner = [(0.52, 0.82), (0.38, 0.94), (0.22, 0.99), (0.06, 0.98), (-0.04, 0.94)]
    p.prism(list(reversed(outer + inner)), 0.013, "steel")
    edge_strip(p, [(0.66, 0.66)] + inner, depth=0.017)
    p.prism([(-0.05, 0.96), (-0.05, 1.04), (-0.17, 1.02)], 0.016, "iron_dark")
    p.ball((-0.03, 0, 1.06), 0.03, "curse")
    return p


def gauntlets():
    """A fist of forge iron: the knuckles' studs lead (+Z), the plates cover the hand and the wrist."""
    p = hb.Part("wpn_gauntlets")
    p.box((0, 0, 0.0), (0.125, 0.12, 0.15), "iron_dark")
    p.box((0, 0, 0.085), (0.145, 0.135, 0.05), "iron")
    for x in (-0.045, 0.045):
        for y in (-0.036, 0.036):
            p.tube((x, y, 0.105), (x, y, 0.165), 0.026, 0.004, "steel_light", sides=4)
    p.box((0, 0, -0.075), (0.14, 0.13, 0.026), "gold")
    p.ball((0.066, 0, 0.0), 0.026, "glow_red", scale=(0.5, 1.0, 1.0))
    return p


WEAPONS = {
    "wpn_sword": sword, "wpn_axe": axe, "wpn_greataxe": greataxe, "wpn_greatsword": greatsword,
    "wpn_daggers": daggers, "wpn_staff": staff, "wpn_wand": wand, "wpn_mace": mace,
    "wpn_warhammer": warhammer, "wpn_halberd": halberd, "wpn_spear": spear,
    "wpn_rapier": rapier, "wpn_scimitar": scimitar, "wpn_flail": flail, "wpn_claymore": claymore,
    "wpn_battleaxe": battleaxe, "wpn_glaive": glaive, "wpn_twin_claws": twin_claws,
    "wpn_aurelia_scepter": aurelia_scepter, "wpn_hollow_tome": hollow_tome,
    "wpn_shortsword": shortsword, "wpn_longsword": longsword, "wpn_scythe": scythe, "wpn_gauntlets": gauntlets,
    "wpn_shield": shield_kite, "wpn_shield_wooden": shield_wooden, "wpn_shield_tower": shield_tower,
    "wpn_shield_buckler": shield_buckler, "wpn_shield_aurelia": shield_aurelia,
    "wpn_shield_iron_round": shield_iron_round,
}

built = []
for name, build in WEAPONS.items():
    if ONLY and name not in ONLY:
        continue
    hb.reset()
    ob = build().object()
    ob.name = name
    path = os.path.join(OUT, name + ".glb")
    hb.export_glb(path)
    print("wrote", path, "triangles", hb.triangles([ob]))
    built.append(path)

if LINEUP:  # All of them side by side, 0.6 m apart, for a look
    hb.reset()
    for i, path in enumerate(built):
        before = set(bpy.context.scene.objects)
        bpy.ops.import_scene.gltf(filepath=path)
        for o in set(bpy.context.scene.objects) - before:
            if o.parent is None:
                o.location.x += i * 0.6
    hb.preview(LINEUP, views=((0.0, -1.0), (0.5, -0.85)), size=(1600, 600))
