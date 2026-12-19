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
    """A leather grip: a few slightly offset bands so it reads as wound strips."""
    step = (z1 - z0) / bands
    for k in range(bands):
        p.tube((0, 0, z0 + k * step), (0, 0, z0 + (k + 1) * step - 0.004), r, r * 0.96, colour, sides=6,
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


def shield_wooden():
    p = hb.Part("wpn_shield_wooden")
    p.tube((0, -0.03, 0), (0, -0.07, 0), 0.3, 0.3, "wood", sides=12)
    for x in (-0.15, 0.0, 0.15):
        h = 2 * math.sqrt(max(0.0, 0.29 ** 2 - x ** 2)) - 0.02
        p.box((x, -0.072, 0), (0.08, 0.005, h), "wood_dark")
    for k in range(12):  # Rim segments
        a = (k + 0.5) * 2 * math.pi / 12
        p.box((math.cos(a) * 0.3, -0.05, math.sin(a) * 0.3), (0.16, 0.05, 0.025), "iron_dark",
              rot=(0, -a + math.pi / 2, 0))
    p.ball((0, -0.08, 0), 0.07, "iron", scale=(1.0, 0.6, 1.0))
    p.box((0, -0.015, 0), (0.12, 0.02, 0.03), "leather_dark")
    return p


def shield_tower():
    p = hb.Part("wpn_shield_tower")
    for x, rz in ((-0.18, 0.12), (0.0, 0.0), (0.18, -0.12)):
        y = -0.045 + abs(x) * 0.12
        p.box((x, y, 0), (0.18, 0.05, 1.12), "wood_dark", rot=(0, 0, rz))
    for z in (-0.4, 0.0, 0.4):
        for x, rz in ((-0.18, 0.12), (0.0, 0.0), (0.18, -0.12)):
            y = -0.073 + abs(x) * 0.12
            p.box((x, y, z), (0.195, 0.012, 0.05), "iron", rot=(0, 0, rz))
            for dx in (-0.06, 0.06):
                p.box((x + dx, y - 0.008, z), (0.016, 0.01, 0.016), "iron_dark", rot=(0, 0, rz))
    p.box((0, -0.08, 0), (0.06, 0.015, 1.0), "steel")
    p.box((0, -0.015, 0), (0.12, 0.02, 0.03), "leather_dark")
    return p


WEAPONS = {
    "wpn_axe": axe, "wpn_greataxe": greataxe, "wpn_greatsword": greatsword, "wpn_daggers": daggers,
    "wpn_staff": staff, "wpn_wand": wand, "wpn_mace": mace, "wpn_warhammer": warhammer, "wpn_halberd": halberd,
    "wpn_spear": spear, "wpn_shield_wooden": shield_wooden, "wpn_shield_tower": shield_tower,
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
