"""Rare relics that are data (src/game/core/Relics.h): made things, with gold on them."""
import math

from .shapes import base, bell, crown, drop, drum, flame, hoop, hourglass, ring_of, skull, snake


def kindling_crown(p):
    crown(p, 0.0, 0.085, "gold", "flame")
    for k in range(3):
        a = k * 2 * math.pi / 3 - math.pi / 2
        flame(p, (math.cos(a) * 0.045, math.sin(a) * 0.045, 0.03), 0.15 - 0.02 * k)


def rot_crown(p):
    crown(p, 0.0, 0.085, "gold", "poison")
    for x, y, r in ((0.0, -0.02, 0.05), (0.045, 0.02, 0.036), (-0.045, 0.02, 0.040)):
        p.tube((x, y, 0.02), (x * 1.1, y, 0.10 + r), 0.014, 0.012, "bone_old", sides=6)
        p.ball((x * 1.1, y, 0.10 + r), r, "poison", scale=(1.1, 1.1, 0.6))
    p.ball((0.02, -0.055, 0.155), 0.012, "bone", detail=0)


def rime_crown(p):
    crown(p, 0.0, 0.085, "gold", "glow_white")
    for x, y, h in ((0, 0, 0.28), (0.04, -0.015, 0.20), (-0.042, 0.0, 0.22), (0.0, 0.04, 0.18), (-0.01, -0.045, 0.16)):
        p.tube((x * 0.6, y * 0.6, 0.02), (x * 1.3, y * 1.3, h * 0.7), 0.012, 0.022, "soul", sides=5)
        p.tube((x * 1.3, y * 1.3, h * 0.7), (x * 1.5, y * 1.5, h), 0.022, 0.0, "glow_white", sides=5)


def thirsting_thorn(p):
    base(p, "gold", 0.07)
    pts = [(math.sin(k * 0.9) * 0.035, math.cos(k * 0.9) * 0.02, 0.02 + 0.04 * k) for k in range(7)]
    for k, (a, b) in enumerate(zip(pts, pts[1:])):
        p.tube(a, b, 0.020 - 0.002 * k, 0.018 - 0.002 * k, "wood_dark", sides=6)
        s = 1 if k % 2 else -1
        p.tube(b, (b[0] + s * 0.055, b[1] - 0.012, b[2] + 0.028), 0.011, 0.0, "bone_old", sides=4)
    p.tube(pts[-1], (0.0, 0, 0.345), 0.012, 0.0, "blood", sides=5)
    drop(p, (0.058, -0.012, 0.155), 0.015, "glow_red")


def pyre_bell(p):
    bell(p, 0.05, 0.075, "iron_dark", "gold", "ember")
    for k in range(5):
        a = k * 2 * math.pi / 5 - math.pi / 2
        flame(p, (math.cos(a) * 0.085, math.sin(a) * 0.085, 0.0), 0.085)


def plague_bell(p):
    bell(p, 0.05, 0.075, "moss_dark", "gold", "poison")
    for a, z, r in ((-1.2, 0.10, 0.018), (-2.1, 0.13, 0.014), (-0.5, 0.075, 0.013), (1.0, 0.11, 0.018)):
        q = 0.074 - (z - 0.05) * 0.35
        p.ball((math.cos(a) * q, math.sin(a) * q, z), r, "poison")
    ring_of(p, 0.0, 0.05, "bone_old", n=8)


def winter_bell(p):
    bell(p, 0.05, 0.075, "slate", "gold", "soul")
    for k in range(10):
        a = k * 2 * math.pi / 10
        p.tube((math.cos(a) * 0.076, math.sin(a) * 0.076, 0.05), (math.cos(a) * 0.078, math.sin(a) * 0.078,
               0.0 if k % 2 else 0.018), 0.010, 0.0, "glow_white" if k % 3 else "soul", sides=4)


def red_bell(p):
    bell(p, 0.05, 0.075, "cloth_crimson", "gold", "glow_red")
    for a in (-1.9, -1.2, 0.6, 2.4):
        x, y = math.cos(a) * 0.076, math.sin(a) * 0.076
        p.tube((x, y, 0.06), (x, y, 0.02), 0.010, 0.012, "blood", sides=5)
        p.ball((x, y, 0.016), 0.014, "blood")


def storm_jar(p):
    base(p, "gold", 0.075)
    p.ball((0, 0, 0.12), 0.095, "slate", scale=(1, 1, 1.05), detail=2)
    p.tube((0, 0, 0.205), (0, 0, 0.245), 0.045, 0.05, "slate", sides=10)
    ring_of(p, 0.245, 0.05, "gold", n=10)
    p.prism([(0.015, 0.20), (-0.035, 0.115), (-0.005, 0.115), (-0.02, 0.045), (0.04, 0.135), (0.008, 0.135)], 0.02,
            "flame", y=-0.095)
    for x, z in ((0.03, 0.28), (-0.03, 0.285), (0.0, 0.31)):
        p.ball((x, 0, z), 0.034, "stone_pale")


def thunder_drum(p):
    base(p, "gold", 0.085)
    drum(p, 0.02, 0.085, 0.13, "cloth_blue", "parchment", "gold")
    p.prism([(0.012, 0.30), (-0.03, 0.225), (-0.004, 0.225), (-0.018, 0.158), (0.034, 0.24), (0.006, 0.24)], 0.016, "flame")


def mirror_shard(p):
    base(p, "gold", 0.065)
    p.prism([(-0.01, 0.02), (0.05, 0.10), (0.075, 0.24), (0.02, 0.33), (-0.05, 0.27), (-0.07, 0.13)], 0.016, "gold")
    p.prism([(-0.008, 0.04), (0.038, 0.105), (0.06, 0.235), (0.018, 0.31), (-0.04, 0.258), (-0.056, 0.135)], 0.024,
            "steel_light")
    p.prism([(-0.008, 0.04), (0.018, 0.31), (-0.04, 0.258), (-0.056, 0.135)], 0.028, "glass")
    p.box((0.028, -0.014, 0.19), (0.005, 0.004, 0.13), "glow_white", rot=(0, 0.2, 0))


def iron_echo(p):
    base(p, "gold", 0.06)
    p.tube((0, 0, 0.02), (0, 0, 0.06), 0.012, 0.012, "gold", sides=6)
    p.prism([(-0.06, 0.24), (0.06, 0.24), (0.06, 0.13), (0, 0.04), (-0.06, 0.13)], 0.03, "iron")
    p.ball((0, -0.018, 0.165), 0.022, "gold")
    for r in (0.10, 0.13):
        for start in (-0.09, 0.41):
            hoop(p, (0, 0, 0.155), r, "steel", n=4, thick=0.007, start=start, turn=0.18)


def frost_mirror(p):
    p.tube((0, 0, 0), (0, 0, 0.018), 0.06, 0.055, "gold", sides=8)
    p.tube((0, 0, 0.015), (0, 0, 0.12), 0.013, 0.013, "gold", sides=6)
    p.tube((0, 0.008, 0.21), (0, -0.008, 0.21), 0.085, 0.085, "soul", sides=12)
    hoop(p, (0, 0, 0.21), 0.088, "gold", n=12, thick=0.012)
    for k in range(3):
        a = k * math.pi / 3 + math.pi / 6
        x, z = math.cos(a) * 0.06, math.sin(a) * 0.06
        p.tube((-x, -0.012, 0.21 - z), (x, -0.012, 0.21 + z), 0.005, 0.005, "glow_white", sides=4)
    for x in (-0.05, 0.0, 0.05):
        z = 0.21 - math.sqrt(0.088 ** 2 - x * x)
        p.tube((x, 0, z), (x, 0, z - 0.045), 0.011, 0.0, "glow_white", sides=4)


def viper_coil(p):
    base(p, "gold", 0.085)
    pts = [(math.cos(t) * (0.075 - 0.0035 * t), math.sin(t) * (0.075 - 0.0035 * t), 0.03 + 0.010 * t)
           for t in [k * 0.6 for k in range(18)]]
    pts += [(0.0, 0.01, 0.17), (0.01, -0.01, 0.215), (0.0, -0.035, 0.235)]
    snake(p, pts, 0.021, "leaf", "poison")
    p.tube((0, -0.085, 0.235), (0, -0.115, 0.228), 0.003, 0.003, "glow_red", sides=4)


def cinder_cloak(p):
    p.tube((0, 0, 0), (0, 0, 0.015), 0.06, 0.055, "gold", sides=8)
    p.tube((0, 0, 0.012), (0, 0, 0.20), 0.105, 0.045, "ash", sides=9, squash=(1.0, 0.7))
    p.tube((0, 0, 0.20), (0, 0, 0.245), 0.045, 0.06, "cloth_black", sides=9, squash=(1.0, 0.8))
    p.ball((0, -0.04, 0.215), 0.016, "gold")
    for k in range(9):
        a = k * 2 * math.pi / 9
        x, y = math.cos(a) * 0.105, math.sin(a) * 0.074
        p.tube((x, y, 0.008), (x * 0.86, y * 0.86, 0.06 + 0.02 * (k % 2)), 0.018, 0.0, "ember" if k % 2 else "flame",
               sides=4)


def spiteful_idol(p):
    base(p, "gold", 0.07)
    p.box((0, 0, 0.085), (0.11, 0.09, 0.15), "stone_dark", taper=0.85)
    p.box((0, 0, 0.21), (0.12, 0.10, 0.11), "stone", taper=0.9)
    for s in (-1, 1):
        p.box((s * 0.028, -0.05, 0.225), (0.032, 0.012, 0.014), "glow_red", rot=(0, s * 0.45, 0))
        p.box((s * 0.066, 0, 0.11), (0.026, 0.05, 0.10), "stone", rot=(0, s * -0.15, 0))
        p.tube((s * 0.04, 0, 0.26), (s * 0.075, 0, 0.31), 0.018, 0.0, "stone_dark", sides=5)
    p.box((0, -0.05, 0.185), (0.07, 0.012, 0.018), "ink")
    for x in (-0.022, 0.0, 0.022):
        p.box((x, -0.056, 0.187), (0.009, 0.006, 0.014), "bone")


def victory_drum(p):
    base(p, "gold", 0.08)
    drum(p, 0.02, 0.08, 0.10, "cloth_red", "parchment", "gold_light")
    for s in (-1, 1):
        p.tube((s * -0.06, -0.02, 0.135), (s * 0.075, 0.0, 0.245), 0.007, 0.007, "wood_light", sides=5)
        p.ball((s * -0.06, -0.02, 0.138), 0.015, "bone")
    for k in range(7):
        a = math.pi * k / 6
        p.box((math.cos(a) * 0.055, 0.03, 0.235 + math.sin(a) * 0.055), (0.042, 0.008, 0.016), "leaf", rot=(0, -a - 0.6, 0))


def riposte_manual(p):
    base(p, "gold", 0.075)
    p.box((0, 0.004, 0.16), (0.19, 0.05, 0.25), "parchment")
    for s in (-1, 1):
        p.box((0, 0.004 + s * 0.028, 0.155), (0.21, 0.012, 0.27), "cloth_red")
    p.box((-0.105, 0.004, 0.155), (0.012, 0.068, 0.27), "cloth_crimson")
    for x in (-0.09, 0.09):
        for z in (0.035, 0.275):
            p.box((x, -0.031, z), (0.03, 0.008, 0.03), "gold")
    for s in (-1, 1):
        p.tube((s * 0.055, -0.036, 0.09), (s * -0.055, -0.036, 0.235), 0.008, 0.003, "steel_light", sides=4)
        p.box((s * 0.043, -0.036, 0.106), (0.045, 0.012, 0.010), "gold_light", rot=(0, s * 0.92, 0))


def grudge_stone(p):
    base(p, "gold", 0.08)
    p.ball((0, 0, 0.12), 0.10, "stone_dark", scale=(1.0, 0.85, 1.05))
    for a, b in (((-0.05, 0.18), (-0.01, 0.14)), ((-0.01, 0.14), (-0.03, 0.09)), ((-0.03, 0.09), (0.02, 0.05)),
                 ((-0.01, 0.14), (0.045, 0.155))):
        p.tube((a[0], -0.083, a[1]), (b[0], -0.085, b[1]), 0.008, 0.008, "glow_red", sides=4)
    ring_of(p, 0.12, 0.102, "iron", n=10, thick=0.008)


def last_stand(p):
    for k in range(6):
        a = k * math.pi / 3
        p.ball((math.cos(a) * 0.06, math.sin(a) * 0.05, 0.02), 0.045, "stone" if k % 2 else "stone_dark",
               scale=(1, 1, 0.7))
    p.tube((0.03, 0, 0.03), (-0.02, 0, 0.36), 0.009, 0.007, "wood", sides=6)
    p.prism([(-0.016, 0.34), (0.010, 0.215), (0.105, 0.20), (0.08, 0.265), (0.12, 0.32)], 0.010, "cloth_red")
    p.tube((-0.02, 0, 0.355), (-0.026, 0, 0.395), 0.014, 0.0, "gold", sides=5)
    p.prism([(-0.095, 0.15), (-0.025, 0.15), (-0.025, 0.08), (-0.06, 0.03), (-0.095, 0.08)], 0.02, "gold", y=-0.05)


def empty_cup(p):
    p.tube((0, 0, 0), (0, 0, 0.018), 0.06, 0.05, "gold", sides=10)
    p.tube((0, 0, 0.018), (0, 0, 0.11), 0.014, 0.018, "gold", sides=8)
    p.ball((0, 0, 0.065), 0.024, "gold_light")
    p.tube((0, 0, 0.11), (0, 0, 0.23), 0.028, 0.080, "gold", sides=10)
    p.tube((0, 0, 0.2305), (0, 0, 0.231), 0.070, 0.070, "ink", sides=10)
    ring_of(p, 0.23, 0.078, "gold_light", n=10, thick=0.007)
    p.ball((0, -0.068, 0.18), 0.014, "cloth_red")


def gilded_scales(p):
    base(p, "gold", 0.07, 0.025)
    p.tube((0, 0, 0.02), (0, 0, 0.29), 0.012, 0.009, "gold", sides=6)
    p.tube((-0.105, 0, 0.255), (0.105, 0, 0.285), 0.008, 0.008, "gold_light", sides=5)
    p.ball((0, 0, 0.30), 0.018, "gold_light")
    for s, z in ((-1, 0.255), (1, 0.285)):
        for q in (-1, 1):
            p.tube((s * 0.105, 0, z), (s * 0.105 + q * 0.04, 0, z - 0.11), 0.003, 0.003, "bronze", sides=4)
        p.tube((s * 0.105, 0, z - 0.125), (s * 0.105, 0, z - 0.11), 0.028, 0.048, "gold", sides=8)
    for k in range(3):
        p.tube((-0.105, 0, 0.145 + 0.012 * k), (-0.105, 0, 0.155 + 0.012 * k), 0.028, 0.028, "flame", sides=8)
    p.ball((0.105, 0, 0.19), 0.024, "soul")


def alchemists_case(p):
    p.box((0, 0, 0.05), (0.22, 0.12, 0.10), "leather")
    p.box((0, 0.07, 0.15), (0.22, 0.02, 0.10), "leather_dark", rot=(-0.2, 0, 0))
    for s in (-1, 1):
        p.box((s * 0.095, -0.061, 0.05), (0.02, 0.006, 0.10), "gold")
    p.box((0, -0.063, 0.075), (0.03, 0.008, 0.03), "gold")
    for x, c in ((-0.065, "ember"), (0.0, "poison"), (0.065, "curse")):
        p.tube((x, 0, 0.08), (x, 0, 0.145), 0.024, 0.024, c, sides=7)
        p.tube((x, 0, 0.145), (x, 0, 0.17), 0.013, 0.011, "glass", sides=6)
        p.ball((x, 0, 0.175), 0.013, "wood", detail=0)


def battle_trance(p):
    base(p, "gold", 0.06)
    p.tube((0, 0, 0.02), (0, 0, 0.06), 0.014, 0.014, "gold", sides=6)
    p.prism([(-0.075, 0.27), (0.075, 0.27), (0.085, 0.17), (0.04, 0.05), (-0.04, 0.05), (-0.085, 0.17)], 0.045, "cloth_white")
    for s in (-1, 1):
        p.box((s * 0.036, -0.024, 0.19), (0.042, 0.008, 0.014), "soul", rot=(0, s * -0.2, 0))
        p.prism([(s * 0.05, 0.16), (s * 0.075, 0.17), (s * 0.03, 0.07), (s * 0.02, 0.09)][::-s], 0.050, "cloth_red")
    p.tube((0, -0.024, 0.255), (0, -0.024, 0.215), 0.014, 0.004, "cloth_red", sides=4)
    p.box((0, -0.024, 0.105), (0.045, 0.008, 0.008), "ink")


def war_banner(p):
    base(p, "gold", 0.07)
    p.tube((0, 0.01, 0.02), (0, 0.01, 0.38), 0.009, 0.009, "wood_dark", sides=6)
    p.tube((-0.09, 0.005, 0.345), (0.09, 0.005, 0.345), 0.008, 0.008, "gold", sides=6)
    p.prism([(-0.08, 0.34), (0.08, 0.34), (0.08, 0.13), (0.0, 0.18), (-0.08, 0.13)], 0.010, "cloth_red", y=-0.008)
    p.box((0, -0.016, 0.265), (0.018, 0.006, 0.10), "gold_light")
    p.box((0, -0.016, 0.28), (0.07, 0.006, 0.018), "gold_light")
    p.ball((0, 0.01, 0.392), 0.018, "gold")


def skill_resonator(p):
    base(p, "gold", 0.075)
    p.tube((0, 0, 0.02), (0, 0, 0.13), 0.013, 0.013, "steel", sides=6)
    hoop(p, (0, 0, 0.17), 0.042, "steel", n=6, thick=0.013, start=0.5, turn=0.5)
    for s in (-1, 1):
        p.tube((s * 0.042, 0, 0.165), (s * 0.042, 0, 0.34), 0.014, 0.012, "steel_light", sides=6)
        hoop(p, (s * 0.05, 0, 0.30), 0.05, "soul", n=4, thick=0.005, start=-0.12 if s > 0 else 0.38, turn=0.24)
    ring_of(p, 0.03, 0.05, "soul", n=10, thick=0.006)


def boiling_flask(p):
    for k in range(3):
        a = k * 2 * math.pi / 3 + math.pi / 6
        p.tube((math.cos(a) * 0.095, math.sin(a) * 0.095, 0.0), (math.cos(a) * 0.05, math.sin(a) * 0.05, 0.09), 0.008,
               0.008, "gold", sides=4)
    ring_of(p, 0.085, 0.056, "gold", n=10)
    flame(p, (0, 0, 0.0), 0.075)
    p.ball((0, 0, 0.155), 0.078, "ember", detail=2)
    p.tube((0, 0, 0.22), (0, 0, 0.285), 0.026, 0.024, "glass", sides=8)
    ring_of(p, 0.285, 0.026, "gold", n=8, thick=0.006)
    for x, z, r in ((0.006, 0.300, 0.021), (-0.010, 0.324, 0.016), (0.004, 0.342, 0.012)):
        p.ball((x, 0, z), r, "flame")


def healers_kiss(p):
    base(p, "gold", 0.065)
    p.tube((0, 0, 0.02), (0, 0, 0.12), 0.010, 0.010, "leaf_dark", sides=5)
    for k in range(6):
        a = k * math.pi / 3
        p.ball((math.cos(a) * 0.055, math.sin(a) * 0.05, 0.155), 0.036, "cloth_white", scale=(1.0, 1.0, 0.6))
    p.ball((0, 0, 0.175), 0.036, "cloth_red")
    drop(p, (0, 0, 0.225), 0.018, "ember")
    for s in (-1, 1):
        p.prism([(0, 0.05), (s * 0.05, 0.065), (s * 0.085, 0.11), (s * 0.03, 0.095)][::s], 0.010, "leaf")


def quick_grip(p):
    base(p, "gold", 0.07)
    p.tube((0, 0, 0.02), (0, 0, 0.12), 0.036, 0.040, "leather", sides=8, squash=(1.0, 0.7))
    p.box((0, 0, 0.165), (0.10, 0.045, 0.10), "leather")
    for k in range(4):
        p.box((-0.0375 + 0.025 * k, -0.018, 0.225 + (0.008 if k in (1, 2) else 0)), (0.021, 0.055, 0.045), "leather_dark")
    p.box((0.062, -0.022, 0.175), (0.026, 0.045, 0.06), "leather_dark", rot=(0, 0.4, 0))
    ring_of(p, 0.115, 0.042, "gold_light", n=8, thick=0.007)
    p.box((0, -0.026, 0.165), (0.06, 0.008, 0.045), "gold")


def long_guard(p):
    base(p, "gold", 0.065)
    p.tube((0, 0, 0.02), (0, 0, 0.09), 0.013, 0.013, "leather_dark", sides=6)
    p.tube((-0.115, 0, 0.115), (0.0, 0, 0.095), 0.010, 0.013, "gold", sides=6)
    p.tube((0.0, 0, 0.095), (0.115, 0, 0.115), 0.013, 0.010, "gold", sides=6)
    for s in (-1, 1):
        p.ball((s * 0.118, 0, 0.117), 0.018, "gold_light")
        hoop(p, (s * 0.045, -0.01, 0.075), 0.026, "gold", n=7, thick=0.006)
    p.prism([(-0.022, 0.105), (0.022, 0.105), (0.018, 0.27), (0, 0.32), (-0.018, 0.27)], 0.014, "steel_light")
    p.box((0, -0.008, 0.19), (0.006, 0.004, 0.14), "steel")


def stopped_watch(p):
    p.tube((0, 0, 0.01), (0, 0, 0.05), 0.02, 0.02, "gold", sides=6)
    p.tube((0, 0, 0), (0, 0, 0.015), 0.05, 0.045, "gold", sides=8)
    p.tube((0, 0.02, 0.125), (0, -0.016, 0.125), 0.10, 0.10, "gold", sides=14)
    p.tube((0, -0.016, 0.125), (0, -0.020, 0.125), 0.082, 0.082, "bone", sides=14)
    for k in range(12):
        a = k * math.pi / 6
        p.ball((math.cos(a) * 0.068, -0.021, 0.125 + math.sin(a) * 0.068), 0.006 if k % 3 else 0.009, "ink", detail=0)
    p.box((0.0, -0.024, 0.152), (0.008, 0.005, 0.055), "ink")
    p.box((0.017, -0.024, 0.125), (0.036, 0.005, 0.008), "ink")
    p.tube((0, 0, 0.22), (0, 0, 0.245), 0.016, 0.016, "gold_light", sides=6)
    hoop(p, (0, 0, 0.27), 0.026, "gold", n=8, thick=0.007)
    p.tube((-0.05, -0.022, 0.18), (0.03, -0.022, 0.07), 0.003, 0.003, "stone_dark", sides=4)


def bone_dice(p):
    p.tube((0, 0, 0), (0, 0, 0.012), 0.11, 0.115, "gold", sides=10)
    p.box((-0.035, 0, 0.055), (0.08, 0.08, 0.08), "bone", rot=(0, 0, 0.4))
    p.box((0.055, -0.02, 0.048), (0.066, 0.066, 0.066), "bone_old", rot=(0, 0, -0.35))
    p.box((-0.012, 0.0, 0.137), (0.072, 0.072, 0.072), "bone", rot=(0, 0, 0.9))
    c, s = math.cos(0.4), math.sin(0.4)
    for u, w in ((-0.022, 0.022), (0, 0), (0.022, -0.022)):
        p.ball((-0.035 + u * c + 0.041 * s, u * s - 0.041 * c, 0.055 + w), 0.008, "ink", detail=0)
    c, s = math.cos(-0.35), math.sin(-0.35)
    p.ball((0.055 + 0.034 * s, -0.02 - 0.034 * c, 0.048), 0.010, "blood", detail=0)
    for u in (-0.016, 0.016):
        p.ball((-0.012 + u, -0.004 + u, 0.174), 0.008, "ink", detail=0)


RELICS = {f.__name__: f for f in (
    kindling_crown, rot_crown, rime_crown, thirsting_thorn, pyre_bell, plague_bell, winter_bell, red_bell, storm_jar,
    thunder_drum, mirror_shard, iron_echo, frost_mirror, viper_coil, cinder_cloak, spiteful_idol, victory_drum,
    riposte_manual, grudge_stone, last_stand, empty_cup, gilded_scales, alchemists_case, battle_trance, war_banner,
    skill_resonator, boiling_flask, healers_kiss, quick_grip, long_guard, stopped_watch, bone_dice)}
