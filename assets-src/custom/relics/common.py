"""Common relics that are data (src/game/core/Relics.h): a traveller's things, on bronze or iron."""
import math

from .shapes import base, bell, drop, flame, hoop, ring_of, scroll, snake


def thick_blood(p):
    base(p, "bronze", 0.075)
    p.tube((0, 0, 0.02), (0, 0, 0.17), 0.05, 0.05, "blood", sides=8)
    for z in (0.02, 0.165):
        ring_of(p, z, 0.052, "iron", n=8, thick=0.007)
    p.tube((0, 0, 0.17), (0, 0, 0.20), 0.035, 0.028, "glass", sides=8)
    p.tube((0, 0, 0.195), (0, 0, 0.23), 0.03, 0.034, "wood", sides=6)
    drop(p, (0, -0.054, 0.08), 0.02, "glow_red")


def runners_knot(p):
    ring_of(p, 0.02, 0.085, "rope", n=12, thick=0.017)
    ring_of(p, 0.05, 0.07, "rope", n=12, thick=0.017)
    hoop(p, (0.045, 0, 0.14), 0.05, "rope", n=9, thick=0.014)
    hoop(p, (-0.045, 0.01, 0.14), 0.05, "rope", n=9, thick=0.014)
    p.ball((0, 0, 0.125), 0.034, "rope")
    for s in (-1, 1):
        p.tube((s * 0.02, -0.02, 0.115), (s * 0.075, -0.05, 0.03), 0.013, 0.013, "rope", sides=6)
        p.ball((s * 0.078, -0.052, 0.028), 0.016, "bronze")


def butchers_hook(p):
    base(p, "iron_dark", 0.07)
    p.tube((0, 0, 0.02), (0, 0, 0.09), 0.012, 0.012, "iron", sides=6)
    hoop(p, (0, 0, 0.15), 0.06, "iron", n=8, thick=0.013, start=0.75, turn=-0.62)
    p.tube((0.0565, 0, 0.19), (0.028, 0, 0.255), 0.013, 0.0, "steel", sides=5)
    p.tube((-0.06, 0, 0.16), (-0.02, 0, 0.30), 0.012, 0.012, "iron", sides=6)
    p.tube((-0.06, 0, 0.30), (0.03, 0, 0.30), 0.017, 0.017, "wood", sides=6)
    drop(p, (0.018, -0.004, 0.10), 0.012, "blood")


def fencers_ribbon(p):
    base(p, "bronze", 0.065)
    p.tube((0, 0, 0.02), (0, 0, 0.33), 0.007, 0.003, "steel_light", sides=5)
    p.ball((0, 0, 0.075), 0.032, "bronze", scale=(1, 1, 0.5))
    pts = [(math.cos(t) * (0.02 + 0.004 * t), math.sin(t) * (0.02 + 0.004 * t), 0.29 - 0.02 * t)
           for t in [k * 0.9 for k in range(11)]]
    for a, b in zip(pts, pts[1:]):
        p.tube(a, b, 0.016, 0.016, "cloth_red", sides=4, squash=(0.35, 1.0))
    p.box((0.034, -0.012, 0.088), (0.07, 0.008, 0.03), "cloth_crimson", rot=(0, 0.5, 0))


def adepts_seal(p):
    base(p, "bronze", 0.06)
    p.tube((0, 0, 0.015), (0, 0, 0.06), 0.02, 0.02, "bronze", sides=6)
    p.tube((0, 0.012, 0.13), (0, -0.012, 0.13), 0.085, 0.085, "cloth_blue", sides=8)
    hoop(p, (0, 0, 0.13), 0.085, "bronze", n=8, thick=0.012)
    for k in range(3):
        a = math.pi / 2 + k * 2 * math.pi / 3
        b = a + 2 * math.pi / 3
        p.tube((math.cos(a) * 0.058, -0.016, 0.13 + math.sin(a) * 0.058),
               (math.cos(b) * 0.058, -0.016, 0.13 + math.sin(b) * 0.058), 0.006, 0.006, "gold_light", sides=4)
    p.ball((0, -0.016, 0.13), 0.018, "soul")


def duelists_pin(p):
    base(p, "iron", 0.06)
    p.tube((0, 0, 0.02), (0, 0, 0.12), 0.008, 0.008, "iron", sides=6)
    for s in (-1, 1):
        p.tube((s * 0.075, -0.004 * s, 0.07), (s * -0.075, -0.004 * s, 0.28), 0.009, 0.002, "steel", sides=4)
        p.tube((s * 0.075, -0.004 * s, 0.07), (s * 0.095, -0.004 * s, 0.042), 0.010, 0.010, "leather", sides=5)
        p.ball((s * 0.066, -0.004 * s, 0.083), 0.018, "bronze", scale=(1.2, 1.0, 0.6))
    p.ball((0, -0.012, 0.175), 0.022, "cloth_red")


def crowd_breaker(p):
    base(p, "iron_dark", 0.07)
    p.tube((0, 0, 0.02), (0, 0, 0.17), 0.012, 0.012, "wood_dark", sides=6)
    p.ball((0, 0, 0.23), 0.062, "iron", detail=1)
    for v in ((1, 0, 0), (-1, 0, 0), (0, -1, 0), (0, 1, 0), (0, 0, 1), (.6, -.6, .5), (-.6, -.6, .5), (.6, -.6, -.5),
              (-.6, -.6, -.5)):
        n = math.sqrt(sum(c * c for c in v))
        x, y, z = (c / n for c in v)
        p.tube((x * .055, y * .055, .23 + z * .055), (x * .105, y * .105, .23 + z * .105), .018, 0.0, "steel", sides=4)
    ring_of(p, 0.17, 0.02, "bronze", n=6)


def giants_tooth(p):
    base(p, "bronze", 0.075, 0.025)
    p.tube((0, 0, 0.02), (0.005, 0, 0.15), 0.062, 0.056, "bone_old", sides=7, squash=(1.0, 0.75))
    p.tube((0.005, 0, 0.15), (0.045, 0, 0.32), 0.056, 0.006, "bone", sides=7, squash=(1.0, 0.75))
    ring_of(p, 0.05, 0.064, "iron", n=8, thick=0.010)
    p.tube((-0.015, -0.040, 0.08), (0.012, -0.034, 0.20), 0.004, 0.003, "stone_dark", sides=4)


def first_cut(p):
    p.box((0, 0, 0.015), (0.20, 0.12, 0.03), "wood")
    p.box((0, 0, 0.034), (0.15, 0.08, 0.008), "cloth_red")
    p.tube((-0.085, 0, 0.06), (-0.02, 0, 0.12), 0.013, 0.012, "leather_dark", sides=6)
    p.prism([(-0.03, 0.10), (0.0, 0.10), (0.10, 0.22), (0.135, 0.30), (0.07, 0.24), (-0.03, 0.135)], 0.010,
            "steel_light")
    p.box((-0.022, 0, 0.118), (0.02, 0.03, 0.055), "bronze", rot=(0, -0.75, 0))


def vulture_charm(p):
    base(p, "bronze", 0.06)
    p.tube((0, 0.01, 0.02), (0, 0, 0.13), 0.02, 0.026, "skin_pale", sides=6)
    p.ball((0, 0, 0.055), 0.05, "cloth_white", scale=(1.1, 1.0, 0.5))
    p.ball((0, -0.015, 0.17), 0.045, "skin", scale=(0.85, 1.1, 0.95))
    p.tube((0, -0.05, 0.17), (0, -0.115, 0.155), 0.024, 0.012, "bone_old", sides=6)
    p.tube((0, -0.110, 0.158), (0, -0.122, 0.110), 0.013, 0.0, "bone_old", sides=5)
    for s in (-1, 1):
        p.ball((s * 0.034, -0.035, 0.185), 0.011, "ember")
        p.prism([(s * 0.02, 0.18), (s * 0.05, 0.20), (s * 0.075, 0.30), (s * 0.03, 0.25)][::s], 0.010, "cloth_black",
                y=0.025)


def calm_mind(p):
    for k, (r, h, c) in enumerate(((0.10, 0.06, "stone"), (0.075, 0.05, "slate"), (0.052, 0.045, "stone_light"),
                                   (0.032, 0.032, "stone_pale"))):
        z = (0.03, 0.082, 0.128, 0.165)[k]
        p.ball((0.010 * (-1) ** k, 0, z), r, c, scale=(1.0, 0.85, h / r * 0.55))
    hoop(p, (0, 0.03, 0.17), 0.10, "soul", n=12, thick=0.005)


def travel_rations(p):
    p.box((0, 0, 0.045), (0.19, 0.13, 0.09), "cloth_white", taper=0.85)
    p.ball((0, 0, 0.10), 0.06, "cloth_white", scale=(1.2, 0.95, 0.6))
    p.box((0, 0, 0.055), (0.20, 0.022, 0.095), "rope")
    p.box((0, 0, 0.055), (0.022, 0.14, 0.095), "rope")
    p.ball((-0.055, 0, 0.155), 0.032, "straw", scale=(1.5, 0.9, 0.8))
    p.ball((0.045, 0, 0.155), 0.032, "cloth_red")
    p.tube((0.045, 0, 0.18), (0.052, 0, 0.205), 0.004, 0.004, "wood", sides=4)


def lucky_button(p):
    base(p, "iron", 0.055)
    p.tube((0, 0.012, 0.12), (0, -0.008, 0.12), 0.095, 0.095, "cloth_green", sides=12)
    hoop(p, (0, -0.008, 0.12), 0.09, "leaf", n=12, thick=0.012)
    for x in (-0.026, 0.026):
        for z in (-0.026, 0.026):
            p.tube((x, -0.007, 0.12 + z), (x, -0.011, 0.12 + z), 0.013, 0.013, "ink", sides=6)
    for s in (-1, 1):
        p.tube((-0.026, -0.014, 0.12 - s * 0.026), (0.026, -0.014, 0.12 + s * 0.026), 0.005, 0.005, "rope", sides=4)


def grave_coin(p):
    p.prism([(-0.075, 0.0), (0.075, 0.0), (0.075, 0.18), (0.045, 0.24), (-0.045, 0.24), (-0.075, 0.18)], 0.05, "stone")
    p.box((0, 0, 0.012), (0.20, 0.11, 0.024), "stone_dark")
    p.tube((0, -0.024, 0.145), (0, -0.036, 0.145), 0.052, 0.052, "gold", sides=10)
    p.box((0, -0.038, 0.145), (0.014, 0.005, 0.06), "bronze")
    p.box((0, -0.038, 0.155), (0.042, 0.005, 0.014), "bronze")
    p.ball((0.07, -0.05, 0.03), 0.02, "moss")


def bandage_roll(p):
    p.tube((-0.05, 0, 0.075), (0.05, 0, 0.075), 0.075, 0.075, "cloth_white", sides=12)
    for s in (-1, 1):
        p.tube((s * 0.05, 0, 0.075), (s * 0.052, 0, 0.075), 0.052, 0.052, "bone_old", sides=10)
        p.tube((s * 0.052, 0, 0.075), (s * 0.054, 0, 0.075), 0.026, 0.026, "cloth_white", sides=8)
    p.box((0, -0.095, 0.006), (0.10, 0.19, 0.012), "cloth_white")
    p.ball((0.012, -0.070, 0.085), 0.026, "blood", scale=(1.2, 0.35, 0.9))
    p.ball((-0.020, -0.072, 0.070), 0.013, "blood", scale=(1.0, 0.4, 1.0))


def hunters_whistle(p):
    base(p, "bronze", 0.06)
    p.tube((-0.09, 0, 0.09), (0.05, 0, 0.14), 0.016, 0.022, "bone", sides=8)
    p.ball((0.07, 0, 0.147), 0.036, "bone")
    p.box((-0.01, -0.004, 0.142), (0.03, 0.022, 0.012), "ink", rot=(0, -0.34, 0))
    for x in (-0.06, 0.02):
        z = 0.09 + (x + 0.09) * 0.357
        p.tube((x - 0.006, 0, z - 0.002), (x + 0.006, 0, z + 0.002), 0.024, 0.024, "bronze", sides=8)
    hoop(p, (0.075, 0, 0.225), 0.045, "leather", n=9, thick=0.006)
    p.tube((0, 0, 0.02), (0, 0, 0.11), 0.010, 0.010, "bronze", sides=6)


def padded_lining(p):
    base(p, "iron", 0.07)
    p.tube((0, 0, 0.02), (0, 0, 0.06), 0.02, 0.02, "iron", sides=6)
    p.prism([(-0.10, 0.24), (-0.055, 0.27), (0.055, 0.27), (0.10, 0.24), (0.085, 0.05), (-0.085, 0.05)], 0.075, "leather")
    for x in (-0.045, 0.0, 0.045):
        p.box((x, -0.041, 0.145), (0.006, 0.008, 0.18), "leather_dark")
    for z in (0.09, 0.15, 0.21):
        p.box((0, -0.041, z), (0.165, 0.008, 0.006), "leather_dark")
    for x in (-0.045, 0.0, 0.045):
        for z in (0.09, 0.15, 0.21):
            p.ball((x, -0.044, z), 0.009, "bronze", detail=0)


def monks_beads(p):
    base(p, "bronze", 0.05)
    for k in range(14):
        a = k * 2 * math.pi / 14 + math.pi / 2
        p.ball((math.cos(a) * 0.085, 0, 0.17 + math.sin(a) * 0.095), 0.019 if k != 7 else 0.03,
               "wood_light" if k != 7 else "gold")
    p.tube((0, 0, 0.05), (0, 0, 0.018), 0.008, 0.022, "cloth_red", sides=6)


def worn_buckler(p):
    base(p, "iron_dark", 0.06)
    p.tube((0, 0.012, 0.155), (0, -0.016, 0.155), 0.125, 0.115, "wood", sides=12)
    hoop(p, (0, 0, 0.155), 0.122, "iron", n=12, thick=0.012)
    p.ball((0, -0.018, 0.155), 0.042, "iron", scale=(1, 0.8, 1))
    for a in (0.6, 2.2, 3.9, 5.4):
        p.ball((math.cos(a) * 0.085, -0.018, 0.155 + math.sin(a) * 0.085), 0.010, "bronze", detail=0)
    p.box((0.05, -0.018, 0.20), (0.07, 0.006, 0.006), "wood_dark", rot=(0, 0.9, 0))


def tinder_box(p):
    p.box((0, 0, 0.04), (0.18, 0.12, 0.08), "iron")
    p.box((0, 0, 0.082), (0.15, 0.09, 0.006), "ash")
    p.box((0, 0.075, 0.13), (0.18, 0.014, 0.10), "iron", rot=(-0.25, 0, 0))
    for s in (-1, 1):
        p.box((s * 0.07, -0.061, 0.04), (0.018, 0.006, 0.08), "bronze")
    flame(p, (0.0, 0, 0.08), 0.13)
    p.box((-0.05, -0.02, 0.092), (0.05, 0.02, 0.016), "straw", rot=(0, 0, 0.5))


def snake_fang(p):
    base(p, "bronze", 0.06)
    p.tube((0, 0, 0.02), (0, 0, 0.055), 0.04, 0.036, "leaf_dark", sides=8)
    pts = [(-0.02, 0.0, 0.29), (-0.012, 0.0, 0.22), (0.004, 0.0, 0.14), (0.0, 0.0, 0.05)]
    for k, (a, b) in enumerate(zip(pts, pts[1:])):
        p.tube(a, b, 0.002 + 0.011 * k, 0.013 + 0.011 * k, "teeth", sides=7)
    drop(p, (-0.02, 0, 0.30), 0.013, "poison")
    p.ball((0.03, -0.028, 0.06), 0.014, "poison")


def cold_nail(p):
    p.ball((0, 0, 0.012), 0.10, "soul", scale=(1.0, 0.9, 0.22))
    p.tube((0, 0, 0.0), (0, 0, 0.24), 0.008, 0.020, "slate", sides=4)
    p.tube((0, 0, 0.235), (0, 0, 0.26), 0.044, 0.038, "iron", sides=6)
    for k in range(5):
        a = k * 2 * math.pi / 5 + 0.3
        p.tube((math.cos(a) * 0.045, math.sin(a) * 0.045, 0.01), (math.cos(a) * 0.075, math.sin(a) * 0.075, 0.10 - 0.012 * k),
               0.016, 0.0, "glow_white" if k % 2 else "soul", sides=5)


def barbed_wire(p):
    for j in range(3):
        r, z = 0.09 - 0.008 * j, 0.03 + 0.035 * j
        ring_of(p, z, r, "iron", n=12, thick=0.006)
        for k in range(6):
            a = k * math.pi / 3 + j * 0.5
            x, y = math.cos(a) * r, math.sin(a) * r
            p.tube((x * 0.8, y * 0.8, z - 0.018), (x * 1.22, y * 1.22, z + 0.018), 0.006, 0.0, "rust", sides=4)
            p.tube((x * 1.22, y * 1.22, z - 0.012), (x * 0.8, y * 0.8, z + 0.024), 0.006, 0.0, "steel", sides=4)
    drop(p, (0, -0.085, 0.055), 0.013, "blood")


def slow_candle(p):
    p.tube((0, 0, 0), (0, 0, 0.018), 0.09, 0.10, "bronze", sides=10)
    hoop(p, (0.115, 0, 0.03), 0.028, "bronze", n=8, thick=0.007)
    p.tube((0, 0, 0.018), (0, 0, 0.20), 0.045, 0.040, "bone", sides=9)
    for a, z in ((0.4, 0.10), (2.0, 0.13), (4.4, 0.085)):
        p.tube((math.cos(a) * 0.043, math.sin(a) * 0.043, 0.195), (math.cos(a) * 0.047, math.sin(a) * 0.047, z), 0.010,
               0.013, "bone", sides=5)
    for z in (0.07, 0.11, 0.15):
        ring_of(p, z, 0.044, "cloth_red", n=9, thick=0.003)
    flame(p, (0, 0, 0.20), 0.10, "flame", "glow_white")


def pilgrims_stamp(p):
    p.box((0, 0, 0.01), (0.16, 0.13, 0.012), "parchment", rot=(0, 0, 0.15))
    p.tube((-0.03, -0.035, 0.017), (-0.03, -0.035, 0.020), 0.028, 0.028, "cloth_red", sides=8)
    p.tube((0.03, 0.02, 0.018), (0.03, 0.02, 0.055), 0.045, 0.045, "bronze", sides=8)
    p.tube((0.03, 0.02, 0.055), (0.03, 0.02, 0.13), 0.020, 0.028, "wood", sides=8)
    p.ball((0.03, 0.02, 0.155), 0.042, "wood")
    p.ball((0.03, 0.02, 0.196), 0.012, "bronze")


def dancers_bell(p):
    p.tube((0, 0, 0), (0, 0, 0.014), 0.05, 0.045, "bronze", sides=8)
    hoop(p, (0, 0, 0.13), 0.10, "cloth_purple", n=12, thick=0.012)
    for k, a in enumerate((-0.5 * math.pi, -0.5 * math.pi - 0.75, -0.5 * math.pi + 0.75)):
        x, z = math.cos(a) * 0.10, 0.13 + math.sin(a) * 0.10
        p.ball((x, -0.012, z), 0.030, "gold_light")
        p.box((x, -0.040, z - 0.004), (0.034, 0.008, 0.006), "ink")
        p.ball((x, -0.041, z + 0.006), 0.006, "ink", detail=0)


def anvil_weight(p):
    p.box((0, 0, 0.02), (0.15, 0.11, 0.04), "iron_dark")
    p.box((0, 0, 0.065), (0.08, 0.07, 0.05), "iron_dark", taper=1.2)
    p.box((0, 0, 0.115), (0.18, 0.09, 0.05), "iron")
    p.tube((-0.09, 0, 0.12), (-0.15, 0, 0.128), 0.03, 0.004, "iron", sides=6)
    hoop(p, (0.02, 0, 0.165), 0.035, "steel", n=8, thick=0.009, start=0.0, turn=0.5)
    p.box((0, -0.047, 0.115), (0.06, 0.004, 0.022), "bronze")


RELICS = {f.__name__: f for f in (
    thick_blood, runners_knot, butchers_hook, fencers_ribbon, adepts_seal, duelists_pin, crowd_breaker, giants_tooth,
    first_cut, vulture_charm, calm_mind, travel_rations, lucky_button, grave_coin, bandage_roll, hunters_whistle,
    padded_lining, monks_beads, worn_buckler, tinder_box, snake_fang, cold_nail, barbed_wire, slow_candle,
    pilgrims_stamp, dancers_bell, anvil_weight)}
