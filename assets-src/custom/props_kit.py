"""props_kit - the dungeon props: candles, barrel, crate, coin pile, wall torch, banners, bonfire, chests, floor
items, souls, consumables, and the forge and store-room pieces (anvil, grindstone, bars, logs, stone, textiles, parts).

Each prop keeps the native size and origin of the placeholder / KayKit model it replaces, because the game places
and scales them the same way (the world size is what counts: barrel x1.8, crate x1.4, candles x1.6, coins x1.4,
chests x1.25 / x1.45, the bonfire x0.8 sunk 0.15 m... see buildFloor in src/app/world/AppWorld.cpp).
- prop_torch_wall: the origin is where the bracket meets the wall; the wall is behind (+Y), the flame at
  about (0, -0.42, 0.75) where the game puts its fire particles.
- prop_banner_a/b/c: hung from a wall piece's centre line; the cloth hangs at y ~ -0.55 (in front of the wall face).
- prop_chest / prop_chest_gold: skinned to Root > Chest_Bottom > Chest_Top (lid hinge at the back) with the
  clips Chest_Closed, Chest_Open, Chest_Opened and Chest_Close, like the placeholder the game animates.

    blender -b --python assets-src/custom/props_kit.py -- OUT_DIR [PROP ...]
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


def flame(p, x, y, z, h):
    """A small flame: an ember core and two crossed tongues."""
    p.ball((x, y, z + h * 0.2), h * 0.22, "ember", scale=(1.0, 1.0, 1.3), detail=1)
    p.tube((x, y, z), (x, y, z + h), h * 0.28, 0.0, "flame", sides=4)
    p.tube((x, y, z + h * 0.1), (x, y, z + h * 0.75), h * 0.2, 0.0, "flame", sides=4, twist=math.pi / 4)


# --- Static props ----------------------------------------------------------------------------------------------
def candles():
    p = hb.Part("prop_candles")
    p.ball((0, 0, 0.02), 0.2, "stone", scale=(1.1, 0.5, 0.18))  # A flat stone the wax pooled on
    p.ball((0.02, 0, 0.045), 0.16, "bone", scale=(1.2, 0.45, 0.12))  # Old wax
    for x, h, r in ((-0.11, 0.2, 0.034), (0.02, 0.36, 0.04), (0.13, 0.27, 0.032)):
        p.tube((x, 0, 0.03), (x, 0, h), r, r * 0.95, "bone", sides=7)
        p.box((x + r * 0.7, -r * 0.5, h - 0.05), (0.014, 0.014, 0.07), "bone")  # A drip
        p.tube((x, 0, h), (x, 0, h + 0.02), 0.004, 0.004, "ink", sides=3)  # Wick
        flame(p, x, 0, h + 0.012, 0.07)
    return [p.object()]


def barrel():
    p = hb.Part("prop_barrel")
    p.tube((0, 0, 0.0), (0, 0, 0.45), 0.29, 0.34, "wood", sides=12, caps=False)
    p.tube((0, 0, 0.45), (0, 0, 0.9), 0.34, 0.29, "wood", sides=12, caps=False)
    p.tube((0, 0, 0.0), (0, 0, 0.04), 0.29, 0.29, "wood_dark", sides=12)  # Bottom disc
    p.tube((0, 0, 0.84), (0, 0, 0.87), 0.285, 0.285, "wood_dark", sides=12)  # Recessed lid clearly visible!
    for z, r in ((0.08, 0.3), (0.3, 0.33), (0.6, 0.33), (0.82, 0.3)):
        p.tube((0, 0, z - 0.03), (0, 0, z + 0.03), r + 0.012, r + 0.012, "iron_dark", sides=12)
    return [p.object()]


def crate():
    p = hb.Part("prop_crate")
    p.box((0, 0, 0.44), (0.8, 0.84, 0.82), "wood_light")
    for sx in (-1, 1):
        for sy in (-1, 1):  # Corner posts
            p.box((sx * 0.4, sy * 0.42, 0.44), (0.07, 0.07, 0.88), "wood")
    for z in (0.04, 0.84):  # Top and bottom frames
        for s in (-1, 1):
            p.box((0, s * 0.42, z), (0.84, 0.06, 0.07), "wood")
            p.box((s * 0.4, 0, z), (0.06, 0.88, 0.07), "wood")
    for s in (-1, 1):  # A diagonal brace on each face
        p.box((0, s * 0.425, 0.44), (0.07, 0.03, 1.0), "wood", rot=(0, math.atan2(0.72, 0.74), 0))
        p.box((s * 0.405, 0, 0.44), (0.03, 0.07, 1.0), "wood", rot=(math.atan2(0.76, 0.74), 0, 0))
    for s in (-1, 1):
        p.box((s * 0.25, 0, 0.855), (0.08, 0.7, 0.015), "wood_dark")  # Flush lid seams
    return [p.object()]


def coin_pile():
    rng = random.Random(7)
    p = hb.Part("prop_coin_pile")
    p.ball((0, 0, 0.02), 0.09, "gold", scale=(1.1, 0.9, 0.45))
    for x, y, n in ((0.06, 0.03, 4), (-0.05, -0.02, 3)):
        p.tube((x, y, 0.0), (x, y, 0.009 * n), 0.022, 0.022, "gold_light", sides=8)
    for _ in range(6):
        a, d = rng.uniform(0, 2 * math.pi), rng.uniform(0.07, 0.1)
        p.tube((math.cos(a) * d, math.sin(a) * d * 0.8, 0.0), (math.cos(a) * d, math.sin(a) * d * 0.8, 0.006),
               0.018, 0.018, "gold_light", sides=6)
    return [p.object()]


def torch_wall():
    p = hb.Part("prop_torch_wall")
    p.box((0, -0.02, 0.0), (0.14, 0.04, 0.26), "iron_dark")  # Wall plate
    for z in (-0.08, 0.08):
        p.box((0, -0.045, z), (0.03, 0.01, 0.03), "iron")  # Rivets
    p.tube((0, -0.03, -0.06), (0, -0.2, 0.12), 0.018, 0.018, "iron_dark", sides=5)  # Arm
    p.tube((0, -0.2, 0.12), (0, -0.2, 0.2), 0.06, 0.07, "iron_dark", sides=6, caps=False)  # Cup
    p.tube((0, -0.16, -0.2), (0, -0.36, 0.5), 0.028, 0.034, "wood_dark", sides=6)  # The torch
    p.tube((0, -0.33, 0.4), (0, -0.37, 0.56), 0.05, 0.045, "rope", sides=6)  # Pitch-soaked wrap
    p.ball((0, -0.37, 0.57), 0.05, "ash", scale=(1.0, 1.0, 0.6))
    flame(p, 0.0, -0.38, 0.55, 0.26)
    flame(p, 0.04, -0.4, 0.56, 0.16)
    return [p.object()]


BANNERS = {"a": ("cloth_crimson", "gold"), "b": ("cloth_black", "bone_old"), "c": ("cloth_red", "iron")}


def banner(variant):
    cloth, emblem = BANNERS[variant]
    w = 1.3 if variant != "b" else 0.9
    p = hb.Part("prop_banner_" + variant)
    y = -0.56
    p.tube((-w / 2 - 0.1, y, 3.62), (w / 2 + 0.1, y, 3.62), 0.035, 0.035, "wood_dark", sides=6)
    for s in (-1, 1):
        p.ball((s * (w / 2 + 0.12), y, 3.62), 0.05, "iron_dark")
        p.tube((s * w * 0.35, -0.5, 3.75), (s * w * 0.35, y, 3.62), 0.01, 0.01, "rope", sides=4)  # Hanging cords
    # The cloth, torn into points at the bottom
    hem = [(w / 2, 0.75), (w * 0.32, 0.62), (w * 0.14, 0.9), (-w * 0.05, 0.6), (-w * 0.24, 0.82), (-w / 2, 0.66)]
    if variant == "b":
        hem = [(w / 2, 0.9), (0.0, 0.58), (-w / 2, 0.9)]
    p.prism([(w / 2, 3.6), (-w / 2, 3.6)] + list(reversed(hem)), 0.02, cloth, y=y)
    # Trim along the top and an emblem: a tower for a, a skull for b, crossed bars for c
    p.box((0, y - 0.015, 3.5), (w, 0.012, 0.06), emblem)
    if variant == "a":
        p.prism([(-0.18, 1.85), (0.18, 1.85), (0.18, 2.45), (0.12, 2.45), (0.12, 2.55), (0.04, 2.55), (0.04, 2.45),
                 (-0.04, 2.45), (-0.04, 2.55), (-0.12, 2.55), (-0.12, 2.45), (-0.18, 2.45)], 0.012, emblem,
                y=y - 0.017)
        p.box((0, y - 0.025, 2.0), (0.1, 0.006, 0.16), "cloth_black")
    elif variant == "b":
        p.ball((0, y - 0.02, 2.3), 0.15, emblem, scale=(1.0, 0.18, 1.1))
        for s in (-1, 1):
            p.box((s * 0.05, y - 0.038, 2.3), (0.05, 0.018, 0.05), "cloth_black")
        p.box((0, y - 0.02, 2.1), (0.14, 0.016, 0.08), emblem)
    else:
        for s in (-1, 1):
            p.box((0, y - 0.02, 2.2), (0.08, 0.01, 0.8), emblem, rot=(0, s * 0.6, 0))
    return [p.object()]


def bonfire():
    """Grounded cleanly at z = 0.000 (the game places prop_bonfire at y = 0)."""
    rng = random.Random(11)
    g = 0.0
    p = hb.Part("prop_bonfire")
    for k in range(9):
        a = k * 2 * math.pi / 9 + rng.uniform(-0.1, 0.1)
        p.ball((math.cos(a) * 0.56, math.sin(a) * 0.56, g + 0.06), rng.uniform(0.14, 0.18),
               rng.choice(["stone", "stone_dark", "stone"]), scale=(1.25, 1.05, 0.65))
    p.ball((0, 0, g + 0.04), 0.56, "ash", scale=(1.0, 1.0, 0.22))
    for k in range(5):  # Charred logs leaning into the middle
        a = k * 2 * math.pi / 5 + 0.3
        out = (math.cos(a) * 0.48, math.sin(a) * 0.48, g + 0.04)
        mid = (math.cos(a) * 0.06, math.sin(a) * 0.06, g + 0.3)
        p.tube(out, mid, 0.06, 0.045, "wood_dark", sides=6)
        p.ball(out, 0.06, "ash", scale=(1.0, 1.0, 0.8))
    for _ in range(6):
        p.box((rng.uniform(-0.22, 0.22), rng.uniform(-0.22, 0.22), g + 0.11), (0.06, 0.05, 0.05), "ember",
              rot=(0, 0, rng.uniform(0, math.pi)))
    # The broken spear standing in the ashes, leaning a little
    lean = math.radians(10)
    top = (math.sin(lean) * 1.5, 0.0, g + math.cos(lean) * 1.5)
    p.tube((0, 0, g - 0.2), top, 0.03, 0.026, "wood_dark", sides=6)
    p.tube((top[0] * 0.75, 0, g + (top[2] - g) * 0.75), (top[0] * 0.8, 0, g + (top[2] - g) * 0.8), 0.04, 0.04,
           "iron_dark", sides=6)
    p.box((top[0] + 0.01, 0, top[2] + 0.03), (0.07, 0.07, 0.08), "wood_dark", rot=(0.4, 0.6, 0.2))  # Splinters
    p.tube((top[0] * 0.6, 0.0, g + (top[2] - g) * 0.6), (top[0] * 0.6 + 0.2, -0.05, g + (top[2] - g) * 0.45),
           0.012, 0.012, "cloth_crimson", sides=4)  # A rag tied to it
    return [p.object()]


# --- Floor items and souls (float and turn; centred on the origin, sized like the KayKit models they replace) -----
def item_map():
    p = hb.Part("prop_item_map")
    p.tube((0, -0.55, 0), (0, 0.55, 0), 0.1, 0.1, "parchment", sides=8)  # The rolled map
    p.tube((0, -0.56, 0), (0, -0.5, 0), 0.04, 0.04, "ink", sides=8)  # The roll's hollow ends
    p.tube((0, 0.5, 0), (0, 0.56, 0), 0.04, 0.04, "ink", sides=8)
    for y in (-0.2, 0.2):  # Ribbon
        p.tube((0, y - 0.03, 0), (0, y + 0.03, 0), 0.108, 0.108, "cloth_crimson", sides=8)
    p.box((0.1, 0.0, -0.06), (0.02, 0.9, 0.12), "parchment", rot=(0, 0.4, 0))  # A loose flap
    p.box((0.0, 0.2, -0.11), (0.04, 0.02, 0.1), "ink", rot=(0.2, 0, 0))  # The seal's tag
    return [p.object()]


def item_compass():
    p = hb.Part("prop_item_compass")
    p.tube((0, 0, -0.06), (0, 0, 0.06), 0.28, 0.28, "bronze", sides=12)  # Case
    p.tube((0, 0, 0.06), (0, 0, 0.065), 0.24, 0.24, "parchment", sides=12)  # Face
    p.tube((0, 0.27, 0), (0, 0.36, 0), 0.04, 0.04, "bronze", sides=6)  # Crown
    p.tube((-0.06, 0.37, 0), (0.06, 0.37, 0), 0.04, 0.04, "gold", sides=6)  # Ring
    p.tube((0, 0, 0.075), (0, 0.2, 0.075), 0.03, 0.0, "blood", sides=4, squash=(1.0, 0.3))  # Needle
    p.tube((0, 0, 0.075), (0, -0.2, 0.075), 0.03, 0.0, "iron_dark", sides=4, squash=(1.0, 0.3))
    for k in range(4):  # Cardinal marks
        a = k * math.pi / 2
        p.box((math.cos(a) * 0.19, math.sin(a) * 0.19, 0.07), (0.03, 0.03, 0.01), "ink")
    return [p.object()]


def item_lantern():
    p = hb.Part("prop_item_lantern")
    p.tube((0, 0, 0.0), (0, 0, 0.08), 0.24, 0.24, "iron_dark", sides=6)  # Base
    p.tube((0, 0, 0.08), (0, 0, 0.55), 0.2, 0.2, "flame", sides=6)  # The glass, lit from inside
    for k in range(6):  # Frame posts
        a = k * math.pi / 3 + math.pi / 6
        p.tube((math.cos(a) * 0.215, math.sin(a) * 0.215, 0.08), (math.cos(a) * 0.215, math.sin(a) * 0.215, 0.55),
               0.018, 0.018, "iron_dark", sides=4)
    p.tube((0, 0, 0.55), (0, 0, 0.75), 0.26, 0.08, "iron_dark", sides=6)  # Roof
    p.tube((0, 0, 0.75), (0, 0, 0.82), 0.05, 0.05, "iron_dark", sides=6)
    p.tube((-0.12, 0, 0.82), (0, 0, 1.0), 0.015, 0.015, "iron", sides=4)  # Handle
    p.tube((0, 0, 1.0), (0.12, 0, 0.82), 0.015, 0.015, "iron", sides=4)
    return [p.object()]


def souls():
    """What is left of a name: a will-o'-the-wisp, a round glow trailing a curling flame, with motes circling
    it (drawn at x0.6, spinning). Round and soft, so it reads as a spirit, not a crystal."""
    p = hb.Part("prop_souls")
    p.ball((0, 0, 0.2), 0.17, "soul", detail=2)  # The glow
    p.ball((0, -0.09, 0.22), 0.09, "glow_white", detail=1)  # Its bright heart, showing through the front
    # The flame: rings shrinking and drifting as they rise, so it curls
    rings = [(0.0, 0.0, 0.3, 0.16), (0.03, 0.01, 0.42, 0.12), (0.07, 0.0, 0.53, 0.08), (0.09, -0.02, 0.63, 0.04),
             (0.08, -0.03, 0.72, 0.0)]
    for (x0, y0, z0, r0), (x1, y1, z1, r1) in zip(rings, rings[1:]):
        p.tube((x0, y0, z0), (x1, y1, z1), r0, r1, "soul", sides=8)
    p.tube((-0.05, 0.03, 0.3), (-0.12, 0.05, 0.5), 0.07, 0.0, "soul_deep", sides=6)  # A second tongue
    for k in range(3):  # Motes
        a = k * 2 * math.pi / 3
        p.ball((math.cos(a) * 0.32, math.sin(a) * 0.32, 0.15 + 0.13 * k), 0.035, "glow_white", detail=0)
    return [p.object()]


# --- Consumables (relic-sized, centred on the origin: they float over the hero in a choice, lie on an altar,
# and the thrown ones fly) -------------------------------------------------------------------------------------------
def item_ember_oil():
    """A squat flask of burning oil, corked and tied."""
    p = hb.Part("prop_item_ember_oil")
    p.ball((0, 0, -0.03), 0.085, "ember", scale=(1.0, 1.0, 0.85), detail=2)  # The flask, full of glowing oil
    p.ball((0.035, -0.07, 0.01), 0.012, "glow_white", detail=0)  # A glint
    p.tube((0, 0, 0.03), (0, 0, 0.1), 0.03, 0.025, "glass", sides=6)  # Neck
    p.tube((0, 0, 0.1), (0, 0, 0.13), 0.028, 0.028, "wood_light", sides=6)  # Cork
    p.tube((0, 0, 0.045), (0, 0, 0.06), 0.036, 0.036, "rope", sides=6)  # Tie
    return [p.object()]


def item_ash_ward():
    """A charm of pressed ash: a dark disc on a cord, a pale rune cut in it."""
    p = hb.Part("prop_item_ash_ward")
    p.tube((0, -0.012, 0), (0, 0.012, 0), 0.085, 0.085, "ash", sides=8)  # The disc (faces -Y)
    p.tube((0, -0.016, 0), (0, -0.012, 0), 0.07, 0.07, "stone_dark", sides=8)
    p.box((0, -0.018, 0.01), (0.014, 0.004, 0.1), "bone")  # Rune: a stave...
    p.box((0, -0.018, 0.03), (0.07, 0.004, 0.012), "bone", rot=(0, 0.5, 0))  # ...and two strokes
    p.box((0, -0.018, -0.02), (0.07, 0.004, 0.012), "bone", rot=(0, -0.5, 0))
    p.tube((0, 0, 0.085), (0, 0, 0.11), 0.016, 0.016, "iron_dark", sides=5)  # Bail
    p.tube((-0.05, 0, 0.2), (0, 0, 0.11), 0.008, 0.008, "leather_dark", sides=4)  # Cord
    p.tube((0, 0, 0.11), (0.05, 0, 0.2), 0.008, 0.008, "leather_dark", sides=4)
    return [p.object()]


def item_soul_lure():
    """A little iron cage on a chain with a captive soul: connected seamlessly (zero floating gaps)."""
    p = hb.Part("prop_item_soul_lure")
    p.ball((0, 0, -0.01), 0.05, "soul", detail=1)  # The soul
    p.tube((0, 0, -0.1), (0, 0, -0.085), 0.07, 0.07, "iron_dark", sides=6)  # Base plate
    p.tube((0, 0, -0.09), (0, 0, -0.03), 0.016, 0.016, "iron_dark", sides=5)  # Support pedestal
    p.tube((0, 0, 0.065), (0, 0, 0.09), 0.07, 0.03, "iron_dark", sides=6)  # Cap
    for k in range(6):  # Bars
        a = k * math.pi / 3
        x, y = math.cos(a) * 0.066, math.sin(a) * 0.066
        p.tube((x, y, -0.085), (x, y, 0.068), 0.007, 0.007, "iron", sides=4)
    p.tube((0, 0, 0.08), (0, 0, 0.215), 0.008, 0.008, "iron_dark", sides=4)  # Chain core
    for k in range(3):
        z = 0.095 + k * 0.038
        p.tube((0, 0, z), (0, 0, z + 0.024), 0.014, 0.014, "iron", sides=4, twist=0.4 * k)
    p.tube((0, 0, 0.205), (0, 0, 0.228), 0.026, 0.026, "bronze", sides=6)
    return [p.object()]


def item_clear_draught():
    """A tall, narrow vial of clear water with a wax seal."""
    p = hb.Part("prop_item_clear_draught")
    p.tube((0, 0, -0.12), (0, 0, 0.03), 0.04, 0.04, "soul", sides=8)  # The draught, seen through the vial
    p.tube((0, 0, 0.03), (0, 0, 0.06), 0.04, 0.04, "glass", sides=8)  # The empty top of the vial
    p.tube((0, 0, 0.06), (0, 0, 0.1), 0.02, 0.018, "glass", sides=6)  # Neck
    p.tube((0, 0, 0.1), (0, 0, 0.125), 0.024, 0.024, "cloth_red", sides=6)  # Wax
    p.tube((0, 0, -0.13), (0, 0, -0.12), 0.045, 0.045, "glass", sides=6)  # Foot
    return [p.object()]


def item_firebomb():
    """A round clay pot bound with rope, its wick already lit."""
    p = hb.Part("prop_item_firebomb")
    p.ball((0, 0, 0), 0.1, "rust", scale=(1.0, 1.0, 0.9), detail=2)  # The pot
    p.tube((0, 0, 0.07), (0, 0, 0.11), 0.04, 0.03, "rust", sides=6)  # Its lip
    for z, r in ((-0.04, 0.095), (0.0, 0.102), (0.04, 0.095)):  # Rope bindings
        p.tube((0, 0, z - 0.008), (0, 0, z + 0.008), r, r, "rope", sides=8)
    p.tube((0, 0, 0.11), (0.02, 0.01, 0.17), 0.008, 0.006, "cloth_white", sides=4)  # Wick...
    p.tube((0.02, 0.01, 0.17), (0.024, 0.012, 0.21), 0.016, 0.0, "flame", sides=5)  # ...and its flame
    return [p.object()]


def item_throwing_knife():
    """A small, balanced knife: blade up +Z (the game turns it along its flight), a ring for a pommel."""
    p = hb.Part("prop_item_throwing_knife")
    p.tube((0, 0, 0.0), (0, 0, 0.16), 0.02, 0.0, "steel_light", sides=4, squash=(1.0, 0.18))  # Blade
    p.box((0, 0, -0.005), (0.06, 0.012, 0.012), "iron_dark")  # Guard
    p.tube((0, 0, -0.09), (0, 0, -0.01), 0.011, 0.011, "leather_dark", sides=5)  # Wrapped grip
    p.tube((0, -0.004, -0.115), (0, 0.004, -0.115), 0.022, 0.022, "iron", sides=6)  # Ring pommel
    return [p.object()]


# --- Chests (skinned) ------------------------------------------------------------------------------------------------
CHESTS = {  # Wood, metal, lock
    "": ("wood", "iron_dark", "iron"),
    "_gold": ("wood_dark", "gold", "gold_light"),
    "_cursed": ("ink", "blood", "cloth_red"),
    "_challenge": ("stone_dark", "iron", "ember"),
}


def chest(kind=""):
    gold = kind == "_gold"
    wood, metal, lock = CHESTS[kind]
    w, d, hb_, hinge_y, hinge_z = 1.24, 0.72, 0.43, 0.314, 0.429
    base = hb.Part("base")
    base.box((0, 0, hb_ / 2), (w, d, hb_), wood)
    base.box((0, 0, hb_ - 0.02), (w - 0.08, d - 0.08, 0.02), "ink")  # The dark inside, seen when open
    for s in (-1, 1):  # Bands, corners and feet
        base.box((s * w * 0.3, 0, hb_ / 2), (0.08, d + 0.02, hb_ + 0.01), metal)
        for t in (-1, 1):
            base.box((s * (w / 2 - 0.03), t * (d / 2 - 0.03), hb_ / 2), (0.08, 0.08, hb_ + 0.01), metal)
            base.box((s * (w / 2 - 0.055), t * (d / 2 - 0.055), 0.02), (0.12, 0.12, 0.04), metal)  # Proud of the sides
    base.box((0, -d / 2 - 0.015, hb_ - 0.08), (0.18, 0.03, 0.18), lock)  # Lock plate
    base.box((0, -d / 2 - 0.032, hb_ - 0.1), (0.03, 0.006, 0.07), "eye_dark")  # Keyhole
    if gold:
        for x in (-0.3, -0.1, 0.12, 0.33):  # Coins heaped inside
            base.ball((x, 0.0, hb_ - 0.02), 0.13, "gold_light", scale=(1.3, 1.6, 0.5))
    lid = hb.Part("lid")
    # The lid: a squashed half-cylinder along X whose back edge sits on the hinge
    lid.tube((-w / 2, 0, hb_), (w / 2, 0, hb_), d / 2, d / 2, wood, sides=8, squash=(1.0, 0.68))
    for s in (-1, 1):
        lid.tube((s * w * 0.3 - 0.04, 0, hb_), (s * w * 0.3 + 0.04, 0, hb_), d / 2 + 0.012, d / 2 + 0.012, metal,
                 sides=8, squash=(1.0, 0.7))
        lid.tube((s * (w / 2 - 0.01) - 0.02, 0, hb_), (s * (w / 2 - 0.01) + 0.02, 0, hb_), d / 2 + 0.012,
                 d / 2 + 0.012, metal, sides=8, squash=(1.0, 0.7))
    lid.box((0, -d / 2 - 0.02, hb_ + 0.04), (0.14, 0.03, 0.1), lock)  # Hasp
    if kind == "_cursed":  # Thorns along the lid, and an eye where the lock was
        for i in range(7):
            x = -0.48 + 0.16 * i
            lid.tube((x, 0, hb_ + 0.22), (x + 0.03, -0.03, hb_ + 0.38), 0.035, 0.0, "blood", sides=4)
        base.ball((0, -d / 2 - 0.04, hb_ - 0.09), 0.07, "ember", scale=(1.3, 0.5, 1.0), detail=1)
        base.box((0, -d / 2 - 0.07, hb_ - 0.09), (0.02, 0.03, 0.09), "eye_dark")
    if kind == "_challenge":  # Two swords crossed over the lid
        for s in (-1, 1):
            lid.box((s * 0.02, -0.1 + 0.02 * s, hb_ + 0.27 + 0.02 * s), (0.9, 0.05, 0.02), "iron", rot=(0, 0, s * 0.45))
            lid.box((-s * 0.33, -0.1 - 0.15, hb_ + 0.27 + 0.02 * s), (0.05, 0.2, 0.03), "gold", rot=(0, 0, s * 0.45))
    base_obj, lid_obj = base.object(), lid.object()
    # Cut the lower half of the lid cylinder away (it would poke into the body)
    import bmesh
    bm = bmesh.new()
    bm.from_mesh(lid_obj.data)
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, hb_ + 0.001),
                           plane_no=(0, 0, 1), clear_inner=True)
    new_faces = bmesh.ops.holes_fill(bm, edges=[e for e in bm.edges if e.is_boundary])
    uv_layer = bm.loops.layers.uv.active
    if uv_layer and new_faces.get("faces"):
        import palette as _pal
        u, v = _pal.cell_uv(_pal.index_of("wood_dark"))
        for f in new_faces["faces"]:
            for loop in f.loops:
                loop[uv_layer].uv = (u, v)
    bm.to_mesh(lid_obj.data)
    bm.free()
    # The rig, like the placeholder's
    arm = bpy.data.armatures.new("Chest_Armature")
    rig = bpy.data.objects.new("Chest_Armature", arm)
    bpy.context.scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    root = arm.edit_bones.new("Root")
    root.head, root.tail = (0, 0, 0), (0, 0, 1.0)
    bottom = arm.edit_bones.new("Chest_Bottom")
    bottom.head, bottom.tail, bottom.parent = (0, 0, 0), (0, 0, 0.532), root
    top = arm.edit_bones.new("Chest_Top")
    top.head, top.tail, top.parent = (0, hinge_y, hinge_z), (0, hinge_y, 0.96), bottom
    bpy.ops.object.mode_set(mode="OBJECT")
    for ob, bone in ((base_obj, "Chest_Bottom"), (lid_obj, "Chest_Top")):
        group = ob.vertex_groups.new(name=bone)
        group.add([v.index for v in ob.data.vertices], 1.0, "REPLACE")
    bpy.ops.object.select_all(action="DESELECT")
    base_obj.select_set(True)
    lid_obj.select_set(True)
    bpy.context.view_layer.objects.active = base_obj
    bpy.ops.object.join()
    body = base_obj
    body.name = "prop_chest" + kind
    body.parent = rig
    body.modifiers.new("Armature", "ARMATURE").object = rig
    # Clips: closed (still), open (lid swings back), opened (still), close
    scene = bpy.context.scene
    scene.render.fps = 24
    rig.animation_data_create()
    pose = rig.pose.bones["Chest_Top"]
    pose.rotation_mode = "XYZ"
    opened = math.radians(-105)

    def clip(name, keys):
        action = bpy.data.actions.new(name)
        action.use_fake_user = True
        rig.animation_data.action = action
        for frame, angle in keys:
            pose.rotation_euler = (angle, 0, 0)
            pose.keyframe_insert("rotation_euler", frame=frame)
        track = rig.animation_data.nla_tracks.new()
        track.name = name
        track.strips.new(name, int(keys[0][0]), action)
        rig.animation_data.action = None

    clip("Chest_Closed", [(0, 0.0), (8, 0.0)])
    clip("Chest_Open", [(0, 0.0), (3, math.radians(8)), (12, opened * 1.04), (15, opened)])
    clip("Chest_Opened", [(0, opened), (8, opened)])
    clip("Chest_Close", [(0, opened), (10, 0.0)])
    pose.rotation_euler = (0, 0, 0)
    return [body, rig]


# --- The forge and the store rooms (KayKit's sizes: the game places them unscaled or with its own scale) ----------
def anvil():
    """A smith's anvil on a stump: the horn toward -X (x -0.9 .. 0.7), 0.8 m tall."""
    p = hb.Part("prop_anvil")
    p.tube((0.05, 0, 0.0), (0.05, 0, 0.42), 0.3, 0.27, "wood_dark", sides=9)  # The stump
    p.tube((0.05, 0, 0.42), (0.05, 0, 0.44), 0.27, 0.25, "wood", sides=9)
    for k in range(3):  # Iron bands
        z = 0.08 + k * 0.14
        p.tube((0.05, 0, z), (0.05, 0, z + 0.03), 0.305 - k * 0.01, 0.305 - k * 0.01, "iron_dark", sides=9)
    p.box((0.05, 0, 0.5), (0.34, 0.26, 0.12), "iron_dark", taper=0.8)  # Foot
    p.box((0.05, 0, 0.6), (0.2, 0.16, 0.1), "iron_dark")  # Waist
    p.box((0.1, 0, 0.71), (0.9, 0.24, 0.13), "iron")  # Body and face
    p.box((0.12, 0, 0.78), (0.86, 0.22, 0.02), "steel")  # The worn face
    p.tube((-0.35, 0, 0.72), (-0.9, 0, 0.76), 0.1, 0.0, "iron", sides=6, squash=(1.0, 0.8))  # Horn
    p.box((0.62, 0, 0.72), (0.18, 0.18, 0.1), "iron", taper=0.7)  # Heel
    p.box((0.45, 0, 0.795), (0.03, 0.03, 0.01), "ink")  # Hardy hole
    p.tube((0.35, -0.05, 0.8), (0.0, -0.08, 0.82), 0.015, 0.015, "wood", sides=5)  # A hammer left on it
    p.box((0.38, -0.05, 0.82), (0.06, 0.05, 0.05), "iron_dark")
    return [p.object()]


def grindstone():
    """A treadle grindstone: a stone wheel in a timber frame, 1.55 m tall (x -0.7 .. 1.24, y -1.1 .. 1.1)."""
    p = hb.Part("prop_grindstone")
    cx, cz, r = 0.25, 0.85, 0.62
    p.tube((cx, -0.12, cz), (cx, 0.12, cz), r, r, "stone", sides=14)  # The wheel, axle along Y
    p.tube((cx, -0.125, cz), (cx, 0.125, cz), r * 0.35, r * 0.35, "stone_dark", sides=10)
    p.tube((cx, -0.75, cz), (cx, 0.75, cz), 0.035, 0.035, "iron_dark", sides=6)  # Axle
    for s in (-1, 1):  # Two A-frames
        y = s * 0.55
        p.box((cx - 0.4, y, 0.45), (0.09, 0.09, 1.0), "wood", rot=(0, 0.42, 0))
        p.box((cx + 0.4, y, 0.45), (0.09, 0.09, 1.0), "wood", rot=(0, -0.42, 0))
        p.box((cx, y, 0.3), (0.85, 0.08, 0.08), "wood_dark")
        p.box((cx, y, cz), (0.16, 0.12, 0.14), "wood_dark")  # Bearing block
    for s in (-1, 1):  # Rails between the frames
        p.box((cx + s * 0.62, 0, 0.12), (0.08, 1.2, 0.08), "wood_dark")
    p.box((cx, 0, 0.05), (1.2, 0.1, 0.06), "wood")  # Treadle
    p.tube((cx, 0.65, cz), (cx, 0.78, cz), 0.03, 0.03, "iron_dark", sides=6)  # Compact crank inside 1.6m box
    p.tube((cx, 0.78, cz), (cx, 0.80, cz - 0.25), 0.025, 0.025, "iron_dark", sides=6)
    p.tube((cx, 0.80, cz - 0.25), (cx, 0.80, cz - 0.50), 0.02, 0.02, "wood", sides=6)
    p.tube((-0.55, 0, 0.0), (-0.55, 0, 0.36), 0.16, 0.18, "wood_dark", sides=8, caps=False)  # Open water tub!
    p.tube((-0.55, 0, 0.0), (-0.55, 0, 0.04), 0.16, 0.16, "wood_dark", sides=8)
    p.tube((-0.55, 0, 0.28), (-0.55, 0, 0.32), 0.168, 0.172, "water", sides=8)
    p.box((-0.28, 0, 0.12), (0.55, 0.08, 0.08), "wood_dark")  # Connects tub cleanly to frame
    return [p.object()]


def bars(name, metal, light):
    """A small stack of ingots on a pallet: 0.8 x 0.8, 0.75 m tall."""
    p = hb.Part(name)
    p.box((0, 0, 0.04), (0.8, 0.8, 0.08), "wood_dark")  # Pallet
    for k in (-0.3, 0.0, 0.3):
        p.box((k, 0, 0.1), (0.12, 0.78, 0.04), "wood")
    layer, z = 0, 0.12
    while z < 0.7:
        across = layer % 2 == 0
        count = 4 - layer // 3
        for i in range(count):
            off = (i - (count - 1) / 2) * 0.17
            centre = (off, 0, z + 0.055) if across else (0, off, z + 0.055)
            size = (0.13, 0.6 - layer * 0.04, 0.11) if across else (0.6 - layer * 0.04, 0.13, 0.11)
            p.box(centre, size, metal, taper=0.82)
            top = (centre[0], centre[1], z + 0.112)
            p.box(top, (size[0] * 0.7, size[1] * 0.75, 0.005), light)
        z += 0.115
        layer += 1
    return [p.object()]


def logs():
    """A stack of split logs between stakes: 1.67 x 1.5, 1.5 m tall."""
    rng = random.Random(21)
    p = hb.Part("prop_logs")
    rows = [(5, 0.0), (4, 0.27), (3, 0.53), (2, 0.78), (1, 1.02)]
    for count, z in rows:
        for i in range(count):
            x = (i - (count - 1) / 2) * 0.3
            r = 0.13 + rng.uniform(-0.015, 0.015)
            y0, y1 = -0.7 + rng.uniform(0, 0.06), 0.7 - rng.uniform(0, 0.06)
            p.tube((x, y0, z + 0.14), (x, y1, z + 0.14), r, r, "wood", sides=7, twist=rng.uniform(0, 1))
            for y in (y0 - 0.005, y1 + 0.005):  # Pale cut ends with rings
                p.tube((x, y, z + 0.14), (x, y + (0.01 if y < 0 else -0.01), z + 0.14), r * 0.8, r * 0.8,
                       "wood_light", sides=7)
    for s in (-1, 1):  # Stakes anchored snugly into the log stack
        p.box((s * 0.68, -0.45, 0.6), (0.07, 0.07, 1.2), "wood_dark")
        p.box((s * 0.68, 0.45, 0.6), (0.07, 0.07, 1.2), "wood_dark")
        p.box((0.0, s * 0.45, 0.04), (1.42, 0.08, 0.08), "wood_dark")  # Ground sleeper beams
    p.box((0.35, -0.2, 1.38), (0.05, 0.05, 0.25), "wood_dark", rot=(0, 0.6, 0))  # An axe left in the top log
    p.prism([(0.38, 1.47), (0.5, 1.43), (0.5, 1.55), (0.38, 1.52)], 0.014, "iron", y=-0.2)
    return [p.object()]


def stone_chunks():
    """Quarried blocks and rubble: 1.5 x 1.34, about 1 m tall."""
    rng = random.Random(23)
    p = hb.Part("prop_stone_chunks")
    blocks = [((-0.3, -0.15, 0.22), (0.7, 0.55, 0.44)), ((0.35, 0.2, 0.2), (0.6, 0.6, 0.4)),
              ((0.0, 0.05, 0.60), (0.62, 0.5, 0.42)), ((0.40, -0.32, 0.14), (0.35, 0.3, 0.28))]
    for (x, y, z), size in blocks:
        p.box((x, y, z), size, rng.choice(["stone", "stone_light"]), rot=(0, 0, rng.uniform(-0.3, 0.3)),
              taper=0.9)
    for _ in range(9):
        a = rng.uniform(0, 2 * math.pi)
        d = rng.uniform(0.45, 0.62)
        p.ball((math.cos(a) * d, math.sin(a) * d * 0.82, 0.06), rng.uniform(0.08, 0.13), "stone_dark",
               scale=(1.2, 1.0, 0.7))
    p.box((-0.1, 0.1, 0.81), (0.5, 0.05, 0.025), "ink")  # Flush chisel line on top block
    return [p.object()]


def textiles():
    """Bolts of cloth and folded sheets on a low platform: 1.64 square, 0.9 m tall."""
    rng = random.Random(25)
    p = hb.Part("prop_textiles")
    p.box((0, 0, 0.05), (1.6, 1.6, 0.1), "wood_dark")
    colours = ["cloth_red", "cloth_blue", "cloth_teal", "cloth_white", "cloth_purple", "cloth_green",
               "cloth_crimson"]
    for i in range(5):  # Lower bolts seated snugly onto platform (z=0.10)
        x = (i - 2) * 0.3
        c = colours[i % len(colours)]
        p.tube((x, -0.7, 0.23), (x, 0.7, 0.23), 0.145, 0.145, c, sides=8)
        p.tube((x, -0.71, 0.23), (x, 0.71, 0.23), 0.04, 0.04, "wood", sides=6)
    for i in range(3):  # Upper bolts resting squarely on lower layer
        y = (i - 1) * 0.3
        c = colours[(i + 3) % len(colours)]
        p.tube((-0.6, y, 0.47), (0.6, y, 0.47), 0.135, 0.135, c, sides=8)
    for k in range(3):  # Folded sheets
        p.box((0.1 + rng.uniform(-0.05, 0.05), 0.0, 0.62 + k * 0.068), (0.7, 0.5, 0.072), colours[(k + 1) * 2 % 7],
              rot=(0, 0, rng.uniform(-0.15, 0.15)))
    p.box((-0.3, -0.5, 0.11), (0.6, 0.05, 0.025), "rope")
    return [p.object()]


def parts_pile():
    """Scrap of the fallen: a pile of dented armour, a broken shield and spears, 1.47 m tall at the spears."""
    rng = random.Random(27)
    p = hb.Part("prop_parts")
    p.ball((0, 0, 0.0), 0.48, "dirt", scale=(1.0, 0.9, 0.45), detail=1)
    for _ in range(7):  # Helmets and plates
        x, y = rng.uniform(-0.35, 0.35), rng.uniform(-0.3, 0.3)
        p.ball((x, y, 0.2 + rng.uniform(0, 0.1)), rng.uniform(0.09, 0.13), rng.choice(["iron", "rust", "iron_dark"]),
               scale=(1.0, 1.0, 0.6))
    p.box((0.1, -0.1, 0.38), (0.3, 0.1, 0.25), "iron", rot=(0.5, 0.2, 0.3))  # A cuirass
    p.tube((-0.15, 0.2, 0.25), (-0.15, -0.05, 0.42), 0.25, 0.25, "wood", sides=10)  # A broken shield
    p.tube((-0.15, 0.2, 0.25), (-0.15, -0.06, 0.425), 0.07, 0.07, "iron", sides=8)
    for k in range(3):  # Spears leaning in the pile
        a = k * 2.1
        base = (math.cos(a) * 0.25, math.sin(a) * 0.2, 0.1)
        tip = (math.cos(a) * 0.05, math.sin(a) * 0.05, 1.3 + k * 0.05)
        p.tube(base, tip, 0.016, 0.014, "wood_light", sides=5)
        p.tube(tip, (tip[0] * 0.9, tip[1] * 0.9, tip[2] + 0.14), 0.03, 0.0, "steel", sides=4)
    p.tube((0.3, 0.2, 0.1), (0.15, 0.3, 0.75), 0.02, 0.02, "iron_dark", sides=5)  # A sword hilt up
    p.box((0.15, 0.3, 0.75), (0.16, 0.03, 0.03), "iron_dark")
    return [p.object()]


def soul_altar():
    """A soul altar: a stepped stone table with a basin of soul-fire, three wares on it (drawn by the game).
    1.6 x 1.0, 1.0 m tall at the table; the front (where you stand) toward -Y."""
    p = hb.Part("prop_soul_altar")
    p.box((0, 0, 0.06), (1.7, 1.1, 0.12), "stone_dark")  # Plinth
    p.box((0, 0, 0.16), (1.55, 0.95, 0.08), "stone")
    p.box((0, 0, 0.55), (1.2, 0.6, 0.7), "stone", taper=0.92)  # Body
    p.box((0, -0.31, 0.55), (0.9, 0.02, 0.5), "stone_dark")  # A sunk panel on the front
    for x in (-0.25, 0.0, 0.25):  # Three grooves: the Pact's three peoples
        p.box((x, -0.325, 0.55), (0.04, 0.02, 0.4), "soul_deep")
    p.box((0, 0, 0.95), (1.6, 0.95, 0.1), "stone_light")  # The table
    p.box((0, 0, 1.01), (1.5, 0.85, 0.02), "stone_pale")
    # The basin at the back, burning with what was given
    p.tube((0, 0.3, 1.0), (0, 0.3, 1.16), 0.22, 0.26, "stone_dark", sides=9)
    p.tube((0, 0.3, 1.16), (0, 0.3, 1.17), 0.22, 0.22, "soul_deep", sides=9)
    p.ball((0, 0.3, 1.22), 0.15, "soul", detail=1)  # Soul-fire: a soft glow and a curling tongue, never a crystal
    rings = [(0.0, 0.3, 1.3, 0.11), (0.03, 0.31, 1.4, 0.08), (0.06, 0.3, 1.49, 0.05), (0.05, 0.28, 1.57, 0.0)]
    for (x0, y0, z0, r0), (x1, y1, z1, r1) in zip(rings, rings[1:]):
        p.tube((x0, y0, z0), (x1, y1, z1), r0, r1, "soul", sides=7)
    p.ball((0, 0.24, 1.23), 0.07, "glow_white", detail=0)
    for x in (-0.45, 0.45):  # Spots for the wares: little rings of pale stone
        p.tube((x, -0.08, 1.02), (x, -0.08, 1.03), 0.14, 0.14, "bone_old", sides=8)
    p.tube((0, -0.18, 1.02), (0, -0.18, 1.03), 0.14, 0.14, "bone_old", sides=8)
    return [p.object()]


def merchant_goods():
    """The Peddler's stall: a heavy pack on a frame, a crate, a rolled rug and hanging pots. 1.4 x 1.2,
    1.25 m tall."""
    p = hb.Part("prop_merchant_goods")
    p.box((-0.3, 0.1, 0.25), (0.6, 0.55, 0.5), "wood", taper=0.95)  # Crate
    for z in (0.08, 0.42):
        p.box((-0.3, 0.1, z), (0.62, 0.57, 0.04), "wood_dark")
    p.box((-0.3, 0.1, 0.51), (0.66, 0.6, 0.03), "cloth_teal")  # A cloth over it
    p.ball((-0.42, 0.0, 0.6), 0.09, "glass", detail=1)  # Bottles on the cloth
    p.tube((-0.42, 0.0, 0.66), (-0.42, 0.0, 0.74), 0.025, 0.02, "glass", sides=5)
    p.ball((-0.2, 0.18, 0.58), 0.07, "ember", detail=1)
    # The pack frame: two poles and the bundle tied to it
    for x in (0.25, 0.6):
        p.tube((x, 0.25, 0.0), (x, 0.32, 1.25), 0.03, 0.025, "wood_dark", sides=5)
    p.box((0.42, 0.22, 0.75), (0.5, 0.35, 0.7), "leather", taper=0.9)  # The pack
    p.box((0.42, 0.04, 0.8), (0.4, 0.04, 0.3), "leather_dark")  # Its pocket
    p.tube((0.18, 0.22, 1.12), (0.68, 0.22, 1.12), 0.1, 0.1, "cloth_red", sides=7)  # Bedroll on top
    for x in (0.3, 0.55):
        p.tube((x, 0.22, 1.01), (x, 0.22, 1.23), 0.105, 0.105, "rope", sides=7)
    for k, x in enumerate((0.3, 0.5)):  # Pots hanging from the frame
        p.tube((x, 0.05, 0.62), (x, 0.05, 0.38), 0.008, 0.008, "rope", sides=3)
        p.ball((x, 0.05, 0.32), 0.08 - 0.015 * k, "iron_dark", detail=1)
    p.tube((-0.55, -0.35, 0.09), (0.2, -0.45, 0.09), 0.09, 0.09, "cloth_purple", sides=7)  # A rolled rug
    p.box((-0.25, -0.18, 0.03), (0.55, 0.45, 0.06), "cloth_teal")  # Ground mat connecting rug to crate
    return [p.object()]


# --- New Lore Tablet + 5 Consumables + 2 Floor Items ---------------------------------------------------------------
def lore_tablet():
    """Carved stone stele on a stepped plinth with glowing Aurelia rune veins (~1.38 m tall, front -Y)."""
    p = hb.Part("prop_lore_tablet")
    p.box((0, 0, 0.06), (0.94, 0.56, 0.12), "stone_dark")
    p.box((0, 0, 0.16), (0.78, 0.44, 0.08), "stone")
    p.box((0, 0, 0.72), (0.64, 0.24, 1.06), "slate", taper=0.88)
    p.box((0, 0, 1.28), (0.52, 0.20, 0.16), "stone_light", taper=0.45)
    # Recessed inscribed rune panel & Pact triple emblem on front (-Y)
    p.box((0, -0.125, 0.72), (0.44, 0.025, 0.80), "stone_dark")
    for k in range(4):
        p.box((0, -0.138, 0.50 + k * 0.15), (0.30 - (k % 2) * 0.08, 0.012, 0.026), "soul")
    p.ball((0, -0.140, 1.05), 0.055, "gold", scale=(1.0, 0.45, 1.0))
    return [p.object()]


def item_frost_flask():
    p = hb.Part("prop_item_frost_flask")
    p.ball((0, 0, 0), 0.095, "soul", detail=1)
    p.tube((0, 0, 0.07), (0, 0, 0.12), 0.036, 0.026, "glass", sides=6)
    p.tube((0, 0, 0.12), (0, 0, 0.15), 0.028, 0.024, "steel_light", sides=6)
    p.tube((0, 0, -0.02), (0, 0, 0.02), 0.098, 0.098, "iron", sides=8)
    return [p.object()]


# --- Things to try in the rooms (src/game/core/RoomEvents.h): 1.2 x 1.2 m at most, front -Y -----------------------------
def event_spring():
    """Water rising in a round stone bowl, moss on its rim."""
    p = hb.Part("prop_event_spring")
    p.tube((0, 0, 0), (0, 0, 0.42), 0.6, 0.55, "stone", sides=10)
    p.tube((0, 0, 0.40), (0, 0, 0.50), 0.62, 0.60, "stone_light", sides=10)
    p.tube((0, 0, 0.49), (0, 0, 0.515), 0.50, 0.50, "water", sides=10)
    p.tube((0, 0.1, 0.45), (0, 0.1, 0.95), 0.16, 0.10, "stone_dark", sides=7)
    p.ball((0, 0.1, 0.98), 0.14, "water", scale=(1, 1, 0.7))
    for x in (-0.12, 0.12):
        p.tube((x * 0.6, 0.02, 0.95), (x * 1.6, -0.14, 0.5), 0.03, 0.045, "soul", sides=5)
    for a in (0.4, 1.7, 2.9, 4.4):
        p.ball((math.cos(a) * 0.57, math.sin(a) * 0.57, 0.48), 0.11, "moss", scale=(1.2, 1.2, 0.5))
    return [p.object()]


def event_basin():
    """A bowl of blood on a thorned stem, a knife across its rim."""
    p = hb.Part("prop_event_basin")
    p.tube((0, 0, 0), (0, 0, 0.1), 0.42, 0.36, "stone_dark", sides=8)
    p.tube((0, 0, 0.08), (0, 0, 0.7), 0.13, 0.17, "iron_dark", sides=6)
    for k in range(6):
        a = k * 1.05
        z = 0.2 + 0.07 * k
        p.tube((math.cos(a) * 0.1, math.sin(a) * 0.1, z), (math.cos(a) * 0.3, math.sin(a) * 0.3, z + 0.1), 0.03, 0.0,
               "iron", sides=4)
    p.tube((0, 0, 0.68), (0, 0, 0.92), 0.2, 0.46, "stone_dark", sides=9)
    p.tube((0, 0, 0.90), (0, 0, 0.935), 0.39, 0.39, "blood", sides=9)
    p.box((0.12, -0.34, 0.95), (0.5, 0.07, 0.03), "steel_light", rot=(0, 0, 0.35))
    p.box((-0.16, -0.44, 0.95), (0.16, 0.06, 0.05), "leather_dark", rot=(0, 0, 0.35))
    p.tube((0.2, -0.38, 0.9), (0.2, -0.4, 0.62), 0.03, 0.015, "blood", sides=4)
    return [p.object()]


def event_urns():
    """Three sealed urns on a slab: one cracked, one with its lid off."""
    p = hb.Part("prop_event_urns")
    p.box((0, 0, 0.06), (1.2, 0.9, 0.12), "stone_dark")
    for x, y, s, c in ((-0.36, 0.08, 1.0, "rust"), (0.08, 0.16, 1.2, "slate"), (0.4, -0.14, 0.85, "rust")):
        z = 0.11
        prev = (0.13, z)
        for r, h in ((0.24, 0.2), (0.25, 0.38), (0.12, 0.55), (0.16, 0.62)):
            p.tube((x, y, prev[1]), (x, y, z + h * s), prev[0] * s, r * s, c, sides=8)
            prev = (r, z + h * s)
        p.tube((x, y, z + 0.28 * s), (x, y, z + 0.33 * s), 0.256 * s, 0.256 * s, "bone_old", sides=8)
        if x < 0.3:
            p.tube((x, y, prev[1] - 0.01), (x, y, prev[1] + 0.05), 0.17 * s, 0.1 * s, "wood_dark", sides=8)
        else:
            p.tube((x, y, prev[1] - 0.01), (x, y, prev[1] + 0.005), 0.12 * s, 0.12 * s, "ink", sides=8)
    p.tube((0.12, -0.3, 0.115), (0.12, -0.3, 0.16), 0.13, 0.09, "wood_dark", sides=8)
    return [p.object()]


def event_fallen():
    """What is left of a delver against a rock: bones under a cloak, a pack, a broken blade."""
    p = hb.Part("prop_event_fallen")
    p.ball((0, 0.36, 0.3), 0.42, "stone_dark", scale=(1.25, 0.6, 1.0))
    p.box((0, 0.1, 0.32), (0.44, 0.26, 0.6), "cloth_crimson", rot=(-0.25, 0, 0), taper=0.75)
    p.ball((0.03, 0.06, 0.72), 0.13, "bone", scale=(0.9, 1.0, 1.05))
    for s in (-1, 1):
        p.box((s * 0.045 + 0.03, -0.065, 0.72), (0.045, 0.03, 0.045), "eye_dark")
        p.tube((s * 0.12, 0.0, 0.08), (s * 0.2, -0.48, 0.07), 0.05, 0.035, "bone_old", sides=5)
        p.box((s * 0.2, -0.52, 0.08), (0.12, 0.2, 0.14), "leather_dark")
        p.tube((s * 0.2, 0.05, 0.5), (s * 0.34, -0.12, 0.12), 0.035, 0.03, "bone_old", sides=5)
    p.box((0.46, 0.05, 0.2), (0.3, 0.32, 0.4), "leather", rot=(0, 0.12, 0.2), taper=0.85)
    p.box((0.44, 0.03, 0.40), (0.32, 0.34, 0.08), "leather_dark", rot=(0, 0.12, 0.2))
    p.box((-0.40, -0.18, 0.1), (0.06, 0.62, 0.025), "steel", rot=(0.1, 0, 0.25))
    p.box((-0.33, -0.46, 0.08), (0.22, 0.05, 0.05), "bronze", rot=(0, 0, 0.25))
    return [p.object()]


def event_anvil():
    """A split anvil on a stump, fire in the crack."""
    p = hb.Part("prop_event_anvil")
    p.tube((0, 0, 0), (0, 0, 0.45), 0.36, 0.3, "wood_dark", sides=8)
    p.tube((0, 0, 0.3), (0, 0, 0.36), 0.335, 0.33, "iron_dark", sides=8)
    p.box((0, 0, 0.52), (0.5, 0.34, 0.16), "iron_dark", taper=0.7)
    for s in (-1, 1):
        p.box((s * 0.22, 0, 0.72), (0.40, 0.32, 0.26), "iron", rot=(0, s * 0.1, 0))
    p.box((0, 0, 0.70), (0.10, 0.26, 0.24), "ember")
    p.tube((-0.40, 0, 0.74), (-0.62, 0, 0.78), 0.12, 0.01, "iron", sides=6)
    p.tube((0.3, -0.05, 0.86), (0.05, 0.12, 0.88), 0.025, 0.025, "wood", sides=5)
    p.box((0.32, -0.06, 0.89), (0.12, 0.2, 0.1), "steel", rot=(0, 0, -0.6))
    return [p.object()]


def event_scales():
    """A tall balance: a skull weighs in one pan, gold in the other."""
    p = hb.Part("prop_event_scales")
    p.tube((0, 0, 0), (0, 0, 0.12), 0.42, 0.34, "stone_dark", sides=8)
    p.tube((0, 0, 0.1), (0, 0, 1.45), 0.06, 0.045, "bronze", sides=6)
    p.ball((0, 0, 1.48), 0.09, "gold")
    p.tube((-0.46, 0, 1.30), (0.46, 0, 1.44), 0.03, 0.03, "bronze", sides=5)
    for x, top, c in ((-0.46, 1.30, "bone"), (0.46, 1.44, "gold")):
        pan = top - 0.62
        for a in (0.5, 2.6, 4.7):
            p.tube((x, 0, top), (x + math.cos(a) * 0.17, math.sin(a) * 0.17, pan), 0.01, 0.01, "gold", sides=3)
        p.tube((x, 0, pan - 0.05), (x, 0, pan + 0.02), 0.10, 0.2, "bronze", sides=9)
        p.ball((x, 0, pan + 0.07), 0.1, c, scale=(1, 1, 0.9))
    return [p.object()]


def event_nest():
    """A mound of flesh and web, pale eggs in it."""
    rng = random.Random(11)
    p = hb.Part("prop_event_nest")
    p.ball((0, 0, 0.12), 0.6, "skin_drowned", scale=(1.0, 0.95, 0.5), detail=2)
    for k in range(9):
        a = k * 0.7
        r = 0.5 + rng.uniform(-0.05, 0.06)
        p.tube((math.cos(a) * 0.3, math.sin(a) * 0.3, 0.3), (math.cos(a) * r, math.sin(a) * r, 0.0), 0.07, 0.04, "blood",
               sides=5)
    for x, y, z, r in ((0, 0.05, 0.45, 0.2), (-0.26, -0.1, 0.36, 0.16), (0.25, -0.12, 0.36, 0.17), (0.12, 0.3, 0.34, 0.14),
                       (-0.2, 0.26, 0.34, 0.14), (0.02, -0.34, 0.3, 0.13)):
        p.ball((x, y, z), r, "bone", scale=(0.85, 0.85, 1.2))
        p.ball((x, y - r * 0.62, z + 0.02), r * 0.4, "poison", scale=(1, 0.6, 1.2))
    return [p.object()]


def event_cage():
    """An iron cage on a plinth, a soul held in it."""
    p = hb.Part("prop_event_cage")
    p.box((0, 0, 0.1), (0.9, 0.9, 0.2), "stone_dark", taper=0.9)
    p.tube((0, 0, 0.19), (0, 0, 0.25), 0.4, 0.4, "iron_dark", sides=8)
    for k in range(8):
        a = k * math.pi / 4 + math.pi / 8
        x, y = math.cos(a) * 0.36, math.sin(a) * 0.36
        p.tube((x, y, 0.22), (x, y, 1.05), 0.022, 0.022, "iron", sides=4)
        p.tube((x, y, 1.04), (0, 0, 1.36), 0.022, 0.022, "iron", sides=4)
    p.tube((0, 0, 0.66), (0, 0, 0.70), 0.375, 0.375, "iron_dark", sides=8, caps=False)
    p.tube((0, 0, 1.02), (0, 0, 1.07), 0.375, 0.375, "iron_dark", sides=8, caps=False)
    p.ball((0, 0, 1.38), 0.07, "iron_dark")
    p.tube((0, 0, 0.24), (0, 0, 0.55), 0.03, 0.15, "soul_deep", sides=6)  # The echo, standing on nothing much
    p.ball((0, 0, 0.66), 0.19, "soul", scale=(0.9, 0.9, 1.15))
    p.tube((0, 0, 0.8), (0.05, 0, 1.0), 0.1, 0.0, "soul", sides=5)
    for s in (-1, 1):
        p.box((s * 0.07, -0.16, 0.7), (0.05, 0.05, 0.07), "eye_dark")
    return [p.object()]


def hand_flask():
    """The Crimson Flask the hero drinks from (held in the hand while drinking): a round glass belly of glowing
    red, a glass neck, a bronze collar and a cork. The grip (the origin) is the belly's middle; the neck points
    +Z, the way a blade does, so it rides the hand like a weapon."""
    p = hb.Part("prop_hand_flask")
    p.ball((0, 0, 0), 0.08, "glow_red", detail=1)
    p.ball((0, 0, 0.005), 0.087, "glass", detail=1, scale=(1.0, 1.0, 0.55))
    p.tube((0, 0, 0.065), (0, 0, 0.135), 0.03, 0.022, "glass", sides=6)
    p.tube((0, 0, 0.122), (0, 0, 0.142), 0.032, 0.032, "bronze", sides=6)
    p.tube((0, 0, 0.142), (0, 0, 0.172), 0.021, 0.019, "wood_light", sides=6)
    return [p.object()]


def item_iron_elixir():
    p = hb.Part("prop_item_iron_elixir")
    p.tube((0, 0, -0.10), (0, 0, 0.06), 0.055, 0.050, "iron", sides=8)
    p.tube((0, 0, 0.06), (0, 0, 0.11), 0.028, 0.024, "steel_light", sides=6)
    p.tube((0, 0, 0.11), (0, 0, 0.14), 0.030, 0.030, "bronze", sides=6)
    p.tube((0, 0, -0.03), (0, 0, 0.00), 0.060, 0.060, "steel_light", sides=8)
    return [p.object()]


def item_arcane_tonic():
    p = hb.Part("prop_item_arcane_tonic")
    p.tube((0, 0, -0.11), (0, 0, 0.05), 0.048, 0.032, "curse", sides=8)
    p.tube((0, 0, 0.05), (0, 0, 0.10), 0.020, 0.018, "glass", sides=6)
    p.tube((0, 0, 0.10), (0, 0, 0.13), 0.024, 0.022, "gold", sides=6)
    p.ball((0, 0, -0.04), 0.054, "soul_deep", scale=(1.0, 1.0, 0.65))
    return [p.object()]


def item_soul_shard():
    p = hb.Part("prop_item_soul_shard")
    p.tube((0, 0, -0.12), (0, 0, 0.0), 0.0, 0.055, "soul_deep", sides=5)
    p.tube((0, 0, 0.0), (0, 0, 0.14), 0.055, 0.0, "soul", sides=5)
    p.tube((0, 0, -0.015), (0, 0, 0.015), 0.062, 0.062, "gold", sides=5)
    return [p.object()]


def item_venom_dart():
    p = hb.Part("prop_item_venom_dart")
    p.tube((0, 0, -0.10), (0, 0, 0.08), 0.010, 0.010, "wood_dark", sides=5)
    p.tube((0, 0, 0.08), (0, 0, 0.18), 0.016, 0.0, "poison", sides=4)
    p.box((0, 0, -0.08), (0.045, 0.008, 0.055), "leaf")
    return [p.object()]


def item_wayfinder_bell():
    p = hb.Part("prop_item_wayfinder_bell")
    p.tube((0, 0, 0.02), (0, 0, 0.22), 0.12, 0.065, "gold", sides=10)
    p.tube((0, 0, 0.0), (0, 0, 0.04), 0.135, 0.125, "gold_light", sides=10)
    p.tube((0, 0, 0.22), (0, 0, 0.34), 0.024, 0.020, "wood_dark", sides=6)
    p.ball((0, 0, 0.02), 0.036, "iron_dark")
    return [p.object()]


def item_pact_signet():
    p = hb.Part("prop_item_pact_signet")
    p.tube((0, 0, 0.0), (0, 0, 0.08), 0.085, 0.085, "gold", sides=10)
    p.box((0, -0.08, 0.05), (0.09, 0.045, 0.09), "cloth_crimson")
    p.ball((0, -0.105, 0.05), 0.028, "gold_light", scale=(1.0, 0.5, 1.0))
    return [p.object()]


PROPS = {
    "prop_candles": candles,
    "prop_barrel": barrel,
    "prop_crate": crate,
    "prop_coin_pile": coin_pile,
    "prop_torch_wall": torch_wall,
    "prop_banner_a": lambda: banner("a"),
    "prop_banner_b": lambda: banner("b"),
    "prop_banner_c": lambda: banner("c"),
    "prop_bonfire": bonfire,
    "prop_item_map": item_map,
    "prop_item_compass": item_compass,
    "prop_item_lantern": item_lantern,
    "prop_item_wayfinder_bell": item_wayfinder_bell,
    "prop_item_pact_signet": item_pact_signet,
    "prop_souls": souls,
    "prop_item_ember_oil": item_ember_oil,
    "prop_item_ash_ward": item_ash_ward,
    "prop_item_soul_lure": item_soul_lure,
    "prop_item_clear_draught": item_clear_draught,
    "prop_item_firebomb": item_firebomb,
    "prop_item_throwing_knife": item_throwing_knife,
    "prop_item_frost_flask": item_frost_flask,
    "prop_item_iron_elixir": item_iron_elixir,
    "prop_hand_flask": hand_flask,
    "prop_item_arcane_tonic": item_arcane_tonic,
    "prop_item_soul_shard": item_soul_shard,
    "prop_item_venom_dart": item_venom_dart,
    "prop_lore_tablet": lore_tablet,
    "prop_event_spring": event_spring,
    "prop_event_basin": event_basin,
    "prop_event_urns": event_urns,
    "prop_event_fallen": event_fallen,
    "prop_event_anvil": event_anvil,
    "prop_event_scales": event_scales,
    "prop_event_nest": event_nest,
    "prop_event_cage": event_cage,
    "prop_chest": lambda: chest(),
    "prop_chest_gold": lambda: chest("_gold"),
    "prop_chest_cursed": lambda: chest("_cursed"),
    "prop_chest_challenge": lambda: chest("_challenge"),
    "prop_anvil": anvil,
    "prop_grindstone": grindstone,
    "prop_gold_bars": lambda: bars("prop_gold_bars", "gold", "gold_light"),
    "prop_iron_bars": lambda: bars("prop_iron_bars", "iron", "steel_light"),
    "prop_logs": logs,
    "prop_stone_chunks": stone_chunks,
    "prop_textiles": textiles,
    "prop_parts": parts_pile,
    "prop_soul_altar": soul_altar,
    "prop_merchant_goods": merchant_goods,
}

for name, build in PROPS.items():
    if ONLY and name not in ONLY:
        continue
    hb.reset()
    objects = build()
    # Ground grounded static props cleanly at z = 0.000
    if not name.startswith(("prop_item_", "prop_torch_", "prop_banner_", "prop_souls")):
        z_min = min((o.matrix_world @ v.co).z for o in objects if o.type == "MESH" for v in o.data.vertices)
        if abs(z_min) > 1e-5:
            for o in objects:
                if o.type == "MESH":
                    for v in o.data.vertices:
                        v.co.z -= z_min
    path = os.path.join(OUT, name + ".glb")
    if name.startswith("prop_chest"):
        os.makedirs(OUT, exist_ok=True)
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_yup=True, export_skins=True,
                                  export_animations=True, export_animation_mode="NLA_TRACKS",
                                  export_apply=False)
    else:
        objects[0].name = name
        hb.export_glb(path)
    print("wrote", path, "triangles", hb.triangles([o for o in objects if o.type == "MESH"]))
