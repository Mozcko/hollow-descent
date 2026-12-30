"""relics_kit - the relics (assets/game/props/prop_relic_<name>.glb): small objects, base at z = 0, centred on the
origin, 0.2-0.45 m tall, that float over the spot while the relic choice is open.

Rarity accent on a ring, base or trim: common bronze / iron, rare gold, cursed `curse` and bone_old.

    blender -b --python assets-src/custom/relics_kit.py -- OUT_DIR [NAME ...] [--lineup PNG]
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


def base(p, colour, r=0.07, h=0.02):
    p.tube((0, 0, 0), (0, 0, h), r, r * 0.92, colour, sides=10)


def ring_of(p, z, r, colour, n=10, thick=0.008):
    for k in range(n):
        a0, a1 = k * 2 * math.pi / n, (k + 1) * 2 * math.pi / n
        p.tube((math.cos(a0) * r, math.sin(a0) * r, z), (math.cos(a1) * r, math.sin(a1) * r, z), thick, thick,
               colour, sides=4)


# --- Common -------------------------------------------------------------------------------------------------------
def ember_heart(p):
    base(p, "bronze", 0.08, 0.025)
    p.ball((0, 0, 0.12), 0.082, "ember", scale=(1.0, 0.8, 1.1))
    p.ball((0.025, -0.03, 0.14), 0.032, "flame")
    for k in range(4):
        a = k * math.pi / 2 + math.pi / 4
        x, y = math.cos(a) * 0.068, math.sin(a) * 0.062
        p.tube((x, y, 0.015), (x * 1.25, y * 1.25, 0.12), 0.008, 0.008, "iron_dark", sides=4)
        p.tube((x * 1.25, y * 1.25, 0.12), (0, 0, 0.215), 0.008, 0.008, "iron_dark", sides=4)
    p.tube((0, 0, 0.205), (0, 0, 0.240), 0.022, 0.022, "iron_dark", sides=6)


def whetstone(p):
    base(p, "bronze", 0.10, 0.025)
    p.box((0, 0, 0.04), (0.18, 0.085, 0.035), "leather", rot=(0, 0, 0.2))
    p.box((0, 0, 0.085), (0.20, 0.055, 0.065), "stone_light", rot=(0, 0, 0.2))
    for s in (-1, 1):
        p.box((s * 0.115 * math.cos(0.2), s * 0.115 * math.sin(0.2), 0.082), (0.04, 0.045, 0.042), "stone_light",
              rot=(0, s * 0.5, 0.2), taper=0.5)


def iron_skin(p):
    base(p, "bronze", 0.07)
    p.tube((0, 0, 0.02), (0, 0, 0.26), 0.055, 0.048, "iron", sides=10, squash=(1.0, 0.8))
    p.tube((0, 0, 0.255), (0, 0, 0.262), 0.05, 0.05, "ink", sides=10, squash=(1.0, 0.8))  # Open end
    for z in (0.08, 0.19):
        p.tube((0, 0, z), (0, 0, z + 0.025), 0.059, 0.059, "leather_dark", sides=10, squash=(1.0, 0.8))
        p.ball((0, -0.048, z + 0.012), 0.009, "bronze", detail=0)


def swift_boots(p):
    for s in (-1, 1):
        ox = s * 0.065
        p.tube((ox, 0.02, 0.02), (ox, 0.025, 0.20), 0.044, 0.046, "leather", sides=8)
        p.box((ox, -0.03, 0.035), (0.082, 0.155, 0.070), "leather", taper=0.85)
        p.box((ox, -0.02, 0.008), (0.088, 0.165, 0.016), "leather_dark")
        p.box((ox, -0.03, 0.15), (0.028, 0.014, 0.025), "bronze")
        p.prism([(ox + s * 0.032, 0.17), (ox + s * 0.065, 0.20), (ox + s * 0.095, 0.30),
                 (ox + s * 0.062, 0.28), (ox + s * 0.038, 0.20)], 0.008, "cloth_white", y=0.04)


def deep_flask(p):
    base(p, "bronze", 0.068, 0.025)
    p.ball((0, 0, 0.10), 0.085, "ember", detail=2)  # Glowing amber elixir directly visible!
    for k in range(4):
        a = k * math.pi / 2
        p.tube((math.cos(a) * 0.062, math.sin(a) * 0.062, 0.02),
               (math.cos(a) * 0.086, math.sin(a) * 0.086, 0.10), 0.008, 0.008, "bronze", sides=4)
        p.tube((math.cos(a) * 0.086, math.sin(a) * 0.086, 0.10),
               (math.cos(a) * 0.024, math.sin(a) * 0.024, 0.18), 0.008, 0.008, "bronze", sides=4)
    p.tube((0, 0, 0.17), (0, 0, 0.25), 0.026, 0.022, "flame", sides=8)
    p.tube((0, 0, 0.20), (0, 0, 0.22), 0.030, 0.030, "bronze", sides=8)
    p.tube((0, 0, 0.245), (0, 0, 0.28), 0.020, 0.018, "wood", sides=6)


def soul_siphon(p):
    for k in range(3):
        a = k * 2 * math.pi / 3
        p.tube((math.cos(a) * 0.05, math.sin(a) * 0.05, 0.0), (math.cos(a) * 0.03, math.sin(a) * 0.03, 0.08),
               0.008, 0.006, "bronze", sides=4)
    p.tube((0, 0, 0.07), (0, 0, 0.16), 0.02, 0.09, "bronze", sides=10)
    p.tube((0, 0, 0.155), (0, 0, 0.165), 0.093, 0.093, "iron", sides=10)
    p.ball((0, 0, 0.24), 0.04, "soul", scale=(0.8, 0.8, 2.0))
    p.ball((0.015, 0, 0.33), 0.02, "soul", scale=(0.8, 0.8, 1.8))


def stamina_leech(p):
    p.ball((0, 0, 0.01), 0.1, "stone", scale=(1.0, 0.9, 0.25))
    pts = [(math.cos(t) * (0.075 - t * 0.008), math.sin(t) * (0.075 - t * 0.008), 0.04 + t * 0.006)
           for t in [k * 0.9 for k in range(7)]]
    for k, (a, b) in enumerate(zip(pts, pts[1:])):
        p.tube(a, b, 0.024 - k * 0.002, 0.022 - k * 0.002, "poison" if k % 2 == 0 else "moss_dark", sides=6)
    p.ball(pts[0], 0.024, "poison")
    p.ball((pts[0][0], pts[0][1] - 0.015, pts[0][2]), 0.012, "ink")  # Its mouth


def feather_step(p):
    base(p, "bronze", 0.045, 0.02)
    p.tube((0, 0, 0.02), (0.0, 0.0, 0.34), 0.004, 0.002, "parchment", sides=4)
    p.prism([(0.0, 0.05), (0.03, 0.12), (0.035, 0.22), (0.018, 0.31), (0.0, 0.36), (-0.02, 0.3), (-0.03, 0.2),
             (-0.025, 0.11)], 0.004, "cloth_white")


# --- Rare -----------------------------------------------------------------------------------------------------------
def blood_fang(p):
    base(p, "gold", 0.05, 0.02)
    pts = [(0, 0, 0.02), (0.01, 0, 0.12), (0.035, 0, 0.21), (0.075, 0, 0.27)]
    radii = [0.03, 0.026, 0.018, 0.0]
    for k in range(3):
        p.tube(pts[k], pts[k + 1], radii[k], radii[k + 1], "blood" if k == 2 else "bone", sides=6)
    p.tube((0, 0, 0.02), (0, 0, 0.045), 0.034, 0.034, "gold", sides=8)


def ember_trail(p):
    for k in range(3):
        a = k * 2 * math.pi / 3
        p.tube((math.cos(a) * 0.07, math.sin(a) * 0.07, 0.0), (math.cos(a) * 0.05, math.sin(a) * 0.05, 0.08), 0.008,
               0.008, "iron_dark", sides=4)
    p.tube((0, 0, 0.06), (0, 0, 0.12), 0.04, 0.08, "iron_dark", sides=10)
    p.tube((0, 0, 0.118), (0, 0, 0.128), 0.083, 0.083, "gold", sides=10)
    rng = random.Random(3)
    for _ in range(5):
        p.ball((rng.uniform(-0.04, 0.04), rng.uniform(-0.04, 0.04), 0.12), 0.025, "ember")
    p.prism([(-0.04, 0.12), (0.04, 0.12), (0.01, 0.2), (0.0, 0.26), (-0.015, 0.18)], 0.03, "flame")


def parry_bloom(p):
    base(p, "gold", 0.05, 0.015)
    p.tube((0, 0, 0.015), (0, 0, 0.2), 0.008, 0.008, "iron", sides=5)
    for s in (-1, 1):
        p.prism([(0, 0.08), (s * 0.04, 0.1), (s * 0.06, 0.13), (s * 0.02, 0.11)] if s > 0 else
                [(0, 0.08), (s * 0.02, 0.11), (s * 0.06, 0.13), (s * 0.04, 0.1)], 0.004, "iron")
    for k in range(6):
        a = k * math.pi / 3
        tip = (math.cos(a) * 0.085, math.sin(a) * 0.085, 0.27)
        p.tube((math.cos(a) * 0.012, math.sin(a) * 0.012, 0.2), tip, 0.025, 0.004, "steel_light", sides=4,
               squash=(1.0, 0.3))
    p.ball((0, 0, 0.215), 0.025, "flame")


def echo_strike(p):
    p.box((0, 0, 0.01), (0.14, 0.08, 0.02), "wood_dark")
    for s in (-1, 1):
        p.tube((s * 0.055, 0, 0.02), (s * 0.055, 0, 0.3), 0.007, 0.007, "gold", sides=5)
    p.tube((-0.06, 0, 0.3), (0.06, 0, 0.3), 0.008, 0.008, "gold", sides=5)
    p.tube((0, 0, 0.29), (0, 0, 0.27), 0.012, 0.012, "bronze", sides=5)
    p.tube((0, 0, 0.27), (0, 0, 0.15), 0.025, 0.05, "bronze", sides=10)
    p.tube((0, 0, 0.15), (0, 0, 0.135), 0.05, 0.055, "bronze", sides=10)
    p.ball((0, 0, 0.13), 0.012, "iron_dark")


def thorn_guard(p):
    base(p, "gold", 0.05, 0.02)
    p.tube((0, 0, 0.02), (0, 0, 0.07), 0.01, 0.01, "gold", sides=5)
    c, r, n = 0.18, 0.1, 8
    pts = [(math.cos(k * 2 * math.pi / n) * r, 0, c + math.sin(k * 2 * math.pi / n) * r) for k in range(n)]
    for k in range(n):
        a, b = pts[k], pts[(k + 1) % n]
        p.tube(a, b, 0.014, 0.014, "wood_dark", sides=5)
        ang = (k + 0.5) * 2 * math.pi / n
        mid = ((a[0] + b[0]) / 2, 0, (a[2] + b[2]) / 2)
        p.tube(mid, (mid[0] + math.cos(ang) * 0.04, 0, mid[2] + math.sin(ang) * 0.04), 0.008, 0.0, "bone", sides=4)


def assassins_mark(p):
    base(p, "gold", 0.04, 0.015)
    p.tube((0, 0, 0.015), (0, 0, 0.1), 0.006, 0.006, "gold", sides=4)
    p.prism([(-0.1, 0.18), (-0.06, 0.13), (0.0, 0.11), (0.06, 0.13), (0.1, 0.18), (0.09, 0.23), (0.0, 0.215),
             (-0.09, 0.23)], 0.012, "cloth_black")
    for s in (-1, 1):
        p.box((s * 0.045, -0.008, 0.18), (0.035, 0.006, 0.015), "eye_dark")
    p.box((0.06, -0.008, 0.19), (0.008, 0.006, 0.07), "blood", rot=(0, 0.3, 0))


def second_wind(p):
    for z in (0.0, 0.26):
        p.tube((0, 0, z), (0, 0, z + 0.02), 0.072, 0.072, "gold", sides=10)
    for k in range(3):
        a = k * 2 * math.pi / 3
        p.tube((math.cos(a) * 0.06, math.sin(a) * 0.06, 0.02), (math.cos(a) * 0.06, math.sin(a) * 0.06, 0.26), 0.008,
               0.008, "wood_dark", sides=4)
    p.tube((0, 0, 0.02), (0, 0, 0.14), 0.052, 0.010, "parchment", sides=8)  # Sand clearly visible!
    p.tube((0, 0, 0.14), (0, 0, 0.26), 0.010, 0.052, "glass", sides=8)


def berserker_brand(p):
    p.ball((0, 0, 0.03), 0.11, "stone", scale=(1.1, 0.9, 0.35))
    p.tube((0.0, 0, 0.04), (0.0, 0, 0.20), 0.012, 0.012, "iron_dark", sides=5)  # Anchored upright into stone
    p.tube((-0.02, 0, 0.04), (-0.08, 0, 0.14), 0.018, 0.014, "wood", sides=6)
    p.prism([(-0.045, 0.16), (0.045, 0.16), (0.045, 0.26), (0.0, 0.21), (-0.045, 0.26)], 0.018, "glow_red")


# --- Cursed ---------------------------------------------------------------------------------------------------------
def glass_soul(p):
    base(p, "bone_old", 0.07, 0.025)
    p.tube((0, 0, 0.02), (0, 0, 0.14), 0.014, 0.014, "curse", sides=6)
    for k in range(4):
        a = k * math.pi / 2
        p.tube((math.cos(a) * 0.055, math.sin(a) * 0.055, 0.02), (math.cos(a) * 0.08, math.sin(a) * 0.08, 0.14), 0.009,
               0.006, "bone_old", sides=4)
        p.tube((math.cos(a) * 0.08, math.sin(a) * 0.08, 0.14), (0, 0, 0.24), 0.008, 0.006, "bone_old", sides=4)
    p.ball((0, 0, 0.14), 0.068, "soul", scale=(0.9, 0.9, 1.35))
    p.box((0.02, -0.058, 0.16), (0.006, 0.010, 0.065), "ink", rot=(0, 0.4, 0))  # Flush crack


def vampire_pact(p):
    p.tube((0, 0, 0), (0, 0, 0.015), 0.055, 0.05, "gold", sides=10)
    p.tube((0, 0, 0.015), (0, 0, 0.11), 0.012, 0.01, "gold", sides=6)
    p.ball((0, 0, 0.11), 0.02, "gold")
    p.tube((0, 0, 0.115), (0, 0, 0.23), 0.03, 0.065, "gold", sides=10)
    p.tube((0, 0, 0.222), (0, 0, 0.226), 0.06, 0.06, "blood", sides=10)
    p.tube((0, 0, 0.17), (0, 0, 0.185), 0.05, 0.052, "curse", sides=10)


def hollow_crown(p):
    p.ball((0, 0, 0.01), 0.11, "bone_old", scale=(1.0, 1.0, 0.2))
    r, n = 0.085, 8
    for k in range(n):  # The band, tilted a little
        a0, a1 = k * 2 * math.pi / n, (k + 1) * 2 * math.pi / n
        z0, z1 = 0.05 + math.cos(a0) * 0.02, 0.05 + math.cos(a1) * 0.02
        p.tube((math.cos(a0) * r, math.sin(a0) * r, z0), (math.cos(a1) * r, math.sin(a1) * r, z1), 0.012, 0.012,
               "iron_dark", sides=4)
        tall = 0.06 if k in (2, 5) else 0.13
        p.tube((math.cos(a0) * r, math.sin(a0) * r, z0), (math.cos(a0) * r * 1.05, math.sin(a0) * r * 1.05,
                                                            z0 + tall), 0.014, 0.0, "iron_dark", sides=4)
    for k in (0, 3, 6):
        a = k * 2 * math.pi / n + 0.4
        p.ball((math.cos(a) * r * 1.1, math.sin(a) * r * 1.1, 0.06 + math.cos(a) * 0.02), 0.014, "curse")


# --- 13 New Relics ---------------------------------------------------------------------------------------------------
def arcane_lens(p):
    base(p, "bronze", 0.065, 0.025)
    p.tube((0, 0, 0.015), (0, 0, 0.16), 0.014, 0.014, "gold", sides=6)
    p.tube((0, -0.016, 0.21), (0, 0.016, 0.21), 0.085, 0.085, "gold", sides=10)
    p.tube((0, -0.022, 0.21), (0, 0.022, 0.21), 0.062, 0.062, "soul", sides=10)


def quick_hand(p):
    base(p, "iron", 0.065, 0.03)
    p.box((0, 0, 0.10), (0.072, 0.042, 0.17), "leather")
    for k in range(4):
        p.box((-0.024 + k * 0.016, 0, 0.21), (0.014, 0.024, 0.08), "steel_light")


def guard_ring(p):
    base(p, "iron_dark", 0.075, 0.035)
    p.tube((0, 0, 0.02), (0, 0, 0.18), 0.075, 0.075, "steel", sides=10)
    p.tube((0, 0, 0.08), (0, 0, 0.125), 0.082, 0.082, "bronze", sides=10)


def misers_coin(p):
    base(p, "bronze", 0.075, 0.03)
    p.tube((0, -0.022, 0.11), (0, 0.022, 0.11), 0.095, 0.095, "gold", sides=12)
    p.ball((0, -0.026, 0.11), 0.04, "gold_light", scale=(1.0, 0.4, 1.0))


def stone_heart(p):
    base(p, "iron", 0.075, 0.035)
    p.ball((0, 0, 0.115), 0.092, "stone", scale=(1.0, 0.78, 1.15), detail=1)
    p.box((0, -0.070, 0.115), (0.026, 0.024, 0.12), "bronze")


def spell_echo(p):
    base(p, "gold", 0.065, 0.025)
    p.tube((0, 0, 0.015), (0, 0, 0.26), 0.018, 0.016, "gold", sides=6)
    p.ball((0, 0, 0.22), 0.062, "soul_deep", scale=(1.0, 0.7, 1.2))
    p.ball((0.052, 0, 0.16), 0.040, "soul")


def poise_breaker(p):
    base(p, "iron_dark", 0.08, 0.025)
    p.tube((0, 0, 0.015), (0, 0, 0.24), 0.022, 0.018, "wood_dark", sides=6)
    p.box((0, 0, 0.24), (0.16, 0.09, 0.09), "steel")


def shadow_cloak(p):
    base(p, "iron", 0.065, 0.03)
    p.prism([(-0.09, 0.02), (0.09, 0.02), (0.05, 0.26), (0.0, 0.29), (-0.05, 0.26)], 0.045, "cloth_black")
    p.ball((0, -0.026, 0.22), 0.026, "gold")


def phoenix_ash(p):
    base(p, "gold", 0.075, 0.025)
    p.tube((0, 0, 0.015), (0, 0, 0.16), 0.062, 0.082, "iron_dark", sides=8)
    p.ball((0, 0, 0.17), 0.062, "ember")
    p.tube((0, 0, 0.18), (0, 0, 0.30), 0.045, 0.0, "flame", sides=6)


def soul_forge(p):
    base(p, "gold", 0.08, 0.035)
    p.box((0, 0, 0.075), (0.18, 0.09, 0.10), "iron_dark", taper=0.8)
    p.box((0, 0, 0.145), (0.22, 0.08, 0.05), "steel")
    p.ball((0, 0, 0.195), 0.045, "soul")


def blood_oath(p):
    base(p, "bone_old", 0.07, 0.025)
    p.tube((0, 0, 0.015), (0, 0, 0.26), 0.022, 0.004, "blood", sides=5)
    p.box((0, 0, 0.09), (0.12, 0.024, 0.024), "bone_old")


def abyssal_eye(p):
    base(p, "iron_dark", 0.075, 0.035)
    p.tube((0, 0, 0.02), (0, 0, 0.095), 0.028, 0.022, "iron_dark", sides=6)
    p.ball((0, 0, 0.145), 0.085, "bone", detail=1)
    p.ball((0, -0.065, 0.145), 0.045, "curse", scale=(0.9, 0.5, 1.0))
    p.box((0, -0.088, 0.145), (0.014, 0.016, 0.055), "ink")


def lead_shackles(p):
    p.tube((-0.07, 0, 0.0), (-0.07, 0, 0.06), 0.06, 0.06, "iron_dark", sides=8)
    p.tube((0.07, 0, 0.0), (0.07, 0, 0.06), 0.06, 0.06, "iron_dark", sides=8)
    p.tube((-0.04, 0, 0.03), (0.04, 0, 0.03), 0.016, 0.016, "iron", sides=6)
    p.box((0, 0, 0.11), (0.04, 0.04, 0.14), "iron")


RELICS = {
    "ember_heart": ember_heart, "whetstone": whetstone, "iron_skin": iron_skin, "swift_boots": swift_boots,
    "deep_flask": deep_flask, "soul_siphon": soul_siphon, "stamina_leech": stamina_leech,
    "feather_step": feather_step, "blood_fang": blood_fang, "ember_trail": ember_trail, "parry_bloom": parry_bloom,
    "echo_strike": echo_strike, "thorn_guard": thorn_guard, "assassins_mark": assassins_mark,
    "second_wind": second_wind, "berserker_brand": berserker_brand, "glass_soul": glass_soul,
    "vampire_pact": vampire_pact, "hollow_crown": hollow_crown,
    "arcane_lens": arcane_lens, "quick_hand": quick_hand, "guard_ring": guard_ring, "misers_coin": misers_coin,
    "stone_heart": stone_heart, "spell_echo": spell_echo, "poise_breaker": poise_breaker,
    "shadow_cloak": shadow_cloak, "phoenix_ash": phoenix_ash, "soul_forge": soul_forge,
    "blood_oath": blood_oath, "abyssal_eye": abyssal_eye, "lead_shackles": lead_shackles,
}

built = []
for name, build in RELICS.items():
    if ONLY and name not in ONLY:
        continue
    hb.reset()
    p = hb.Part("prop_relic_" + name)
    build(p)
    ob = p.object()
    z_min = min((ob.matrix_world @ v.co).z for v in ob.data.vertices)
    if abs(z_min) > 1e-5:
        for v in ob.data.vertices:
            v.co.z -= z_min
    path = os.path.join(OUT, "prop_relic_" + name + ".glb")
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
                o.location.x += (i % 10) * 0.3
                o.location.y += (i // 10) * 0.4
    hb.preview(LINEUP, views=((0.25, -1.0), (-0.4, -0.9)), size=(1600, 600))
