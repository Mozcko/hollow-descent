"""Fusions that are data (src/game/core/Relics.h): both halves can be read in them, on the golden wreath."""
import math

from .shapes import bell, crown, drop, drum, flame, hoop, ring_of, skull, snake, wreath


def wildfire(p):
    wreath(p)
    crown(p, 0.02, 0.06, "iron_dark", "ember", points=5, h=0.07)
    flame(p, (0, 0, 0.05), 0.31)
    for s in (-1, 1):
        flame(p, (s * 0.045, 0.01, 0.05), 0.20)


def black_plague(p):
    wreath(p)
    p.tube((0, 0.01, 0.02), (0, 0.005, 0.12), 0.075, 0.035, "cloth_black", sides=8, squash=(1.0, 0.7))
    p.ball((0, 0, 0.15), 0.066, "cloth_black", scale=(1, 1, 1.1))
    p.tube((0, -0.05, 0.14), (0, -0.155, 0.095), 0.036, 0.004, "leather_dark", sides=7)
    for s in (-1, 1):
        p.ball((s * 0.032, -0.056, 0.165), 0.018, "poison")
        ring = (s * 0.032, -0.060, 0.165)
        hoop(p, ring, 0.020, "gold", n=8, thick=0.005)
    p.tube((0, 0, 0.205), (0, 0, 0.212), 0.105, 0.105, "cloth_black", sides=12)
    p.tube((0, 0, 0.21), (0, 0, 0.27), 0.060, 0.054, "cloth_black", sides=10)
    ring_of(p, 0.218, 0.060, "poison", n=10, thick=0.006)


def long_night(p):
    wreath(p)
    hoop(p, (0, 0, 0.19), 0.095, "soul", n=9, thick=0.022, start=0.14, turn=0.72)
    hoop(p, (0.010, -0.014, 0.19), 0.095, "glow_white", n=9, thick=0.009, start=0.16, turn=0.68)
    for x, z, r in ((0.045, 0.235, 0.014), (0.075, 0.18, 0.010), (0.030, 0.165, 0.009)):
        for k in range(4):
            a = k * math.pi / 2
            p.tube((x, 0, z), (x + math.cos(a) * r * 1.8, 0, z + math.sin(a) * r * 1.8), r * 0.5, 0.0, "glow_white",
                   sides=4)
    p.tube((0, 0, 0.02), (0, 0, 0.095), 0.014, 0.012, "gold", sides=6)


def red_harvest(p):
    wreath(p)
    p.tube((0.05, 0, 0.02), (-0.02, 0, 0.36), 0.009, 0.009, "wood_dark", sides=6)
    p.prism([(-0.025, 0.345), (0.055, 0.345), (0.115, 0.29), (0.135, 0.21), (0.095, 0.27), (0.045, 0.305),
             (-0.02, 0.31)], 0.012, "steel")
    drop(p, (0.133, 0, 0.175), 0.014, "glow_red")
    p.ball((-0.035, -0.01, 0.045), 0.034, "blood", scale=(1.3, 1.2, 0.5))
    for k in range(4):
        x = -0.055 + 0.016 * k
        p.tube((x, 0.01, 0.03), (x * 1.3, 0.01, 0.16 + 0.012 * (k % 2)), 0.004, 0.004, "straw", sides=4)
        p.ball((x * 1.3, 0.01, 0.165 + 0.012 * (k % 2)), 0.011, "cloth_red", scale=(0.8, 0.8, 1.8))


def thunderhead(p):
    wreath(p)
    for x, y, z, r in ((0, 0, 0.27, 0.066), (0.07, 0.0, 0.255, 0.050), (-0.07, 0.0, 0.25, 0.052), (0.03, -0.03, 0.245, 0.045),
                       (-0.03, 0.02, 0.305, 0.045)):
        p.ball((x, y, z), r, "slate" if x else "stone_light")
    for s, h in ((0, 0.0), (-0.055, 0.03), (0.055, 0.03)):
        p.prism([(s + 0.016, 0.22), (s - 0.026, 0.145 - h * 0.2), (s - 0.002, 0.145 - h * 0.2), (s - 0.014, 0.045 + h),
                 (s + 0.03, 0.165 - h * 0.2), (s + 0.006, 0.165 - h * 0.2)], 0.014, "flame" if s == 0 else "soul", y=-0.01)


def hall_of_mirrors(p):
    wreath(p)
    for k in range(5):
        a = -math.pi / 2 + (k - 2) * 1.05
        x, y = math.cos(a) * 0.055, math.sin(a) * 0.055
        h = 0.27 if k == 2 else 0.22
        p.box((x, y, 0.03 + h / 2), (0.052, 0.012, h), "gold", rot=(0, 0, a + math.pi / 2))
        p.box((x * 1.13, y * 1.13, 0.03 + h / 2), (0.038, 0.006, h - 0.03), "glass" if k % 2 else "steel_light",
              rot=(0, 0, a + math.pi / 2))
    p.tube((0, 0, 0.02), (0, 0, 0.32), 0.010, 0.010, "gold", sides=6)
    p.ball((0, 0, 0.32), 0.022, "glow_white")


def bastion(p):
    wreath(p)
    p.box((0, 0, 0.13), (0.12, 0.12, 0.20), "stone", taper=0.88)
    p.box((0, 0, 0.24), (0.14, 0.14, 0.03), "stone_light")
    for x in (-0.055, 0.0, 0.055):
        for y in (-0.055, 0.055):
            p.box((x, y, 0.27), (0.032, 0.03, 0.035), "stone_light")
    p.prism([(-0.042, 0.20), (0.042, 0.20), (0.042, 0.13), (0, 0.075), (-0.042, 0.13)], 0.02, "gold", y=-0.066)
    p.prism([(-0.026, 0.186), (0.026, 0.186), (0.026, 0.135), (0, 0.1), (-0.026, 0.135)], 0.028, "cloth_blue", y=-0.066)


def serpent_dance(p):
    wreath(p)
    for s in (0, math.pi):
        pts = [(math.cos(t + s) * 0.045, math.sin(t + s) * 0.045, 0.03 + 0.030 * t) for t in [k * 0.75 for k in range(11)]]
        q = pts[-1]
        snake(p, pts + [(q[0] * 1.3, -0.045, q[2] + 0.03)], 0.016, "leaf" if s else "moss_dark", "poison")
    p.tube((0, 0, 0.02), (0, 0, 0.33), 0.009, 0.009, "gold", sides=6)
    p.ball((0, 0, 0.345), 0.024, "gold_light")


def revenant(p):
    wreath(p)
    skull(p, 0.10, "bone", "glow_red", 1.15)
    p.tube((0, 0.01, 0.03), (0, 0.0, 0.105), 0.075, 0.035, "iron_dark", sides=8, squash=(1.0, 0.7))
    crown(p, 0.225, 0.052, "iron", "glow_red", points=5, h=0.075)
    for s in (-1, 1):
        flame(p, (s * 0.085, 0.01, 0.03), 0.13, "glow_red", "ember")


def warpath(p):
    wreath(p)
    drum(p, 0.025, 0.066, 0.075, "cloth_red", "parchment", "gold")
    for s in (-1, 1):
        p.tube((s * 0.03, 0, 0.10), (s * 0.075, 0, 0.27), 0.022, 0.026, "leather", sides=7)
        p.box((s * 0.078, -0.022, 0.285), (0.045, 0.085, 0.03), "leather_dark")
        p.prism([(s * 0.095, 0.25), (s * 0.12, 0.27), (s * 0.15, 0.34), (s * 0.11, 0.31)][::s], 0.008, "gold_light", y=0.01)
    flame(p, (0, 0.0, 0.105), 0.13)


def grand_arcanum(p):
    wreath(p)
    p.ball((0, 0, 0.20), 0.052, "soul_deep", detail=2)
    for r, c, tilt in ((0.085, "gold", 0.5), (0.105, "gold_light", -0.45)):
        for k in range(12):
            q = []
            for a in (k * math.pi / 6, (k + 1) * math.pi / 6):
                q.append((math.cos(a) * r, math.sin(a) * r * math.cos(tilt), 0.20 + math.sin(a) * r * math.sin(tilt)
                          + math.cos(a) * r * 0.35 * (1 if tilt > 0 else -1)))
            p.tube(q[0], q[1], 0.006, 0.006, c, sides=4)
    for k in range(4):
        a = k * math.pi / 2 + 0.6
        p.ball((math.cos(a) * 0.085, math.sin(a) * 0.0746, 0.20 + math.sin(a) * 0.0408 + math.cos(a) * 0.0298), 0.016, "soul")
    p.tube((0, 0, 0.02), (0, 0, 0.16), 0.020, 0.012, "gold", sides=6)


def last_supper(p):
    wreath(p)
    p.tube((0, 0, 0.022), (0, 0, 0.032), 0.115, 0.12, "steel", sides=12)
    p.tube((-0.05, 0.02, 0.03), (-0.05, 0.02, 0.12), 0.010, 0.013, "gold", sides=6)
    p.tube((-0.05, 0.02, 0.12), (-0.05, 0.02, 0.20), 0.020, 0.052, "gold", sides=9)
    p.tube((-0.05, 0.02, 0.2005), (-0.05, 0.02, 0.202), 0.046, 0.046, "ember", sides=9)
    p.ball((0.045, -0.005, 0.065), 0.050, "straw", scale=(1.15, 0.85, 0.75))
    for k in (-1, 0, 1):
        p.box((0.045 + 0.028 * k, -0.018, 0.092), (0.008, 0.045, 0.012), "wood_light", rot=(0, 0, 0.4))
    p.ball((0.0, -0.07, 0.05), 0.022, "cloth_red")


def bladestorm(p):
    wreath(p)
    p.tube((0, 0, 0.02), (0, 0, 0.17), 0.016, 0.012, "gold", sides=6)
    for k in range(6):
        a = k * math.pi / 3 + 0.26
        c, s = math.cos(a), math.sin(a)
        tx, tz = -s, c
        pts = [(c * 0.028 + tx * 0.014, 0.20 + s * 0.028 + tz * 0.014), (c * 0.028 - tx * 0.012, 0.20 + s * 0.028 - tz * 0.012),
               (c * 0.09 - tx * 0.016, 0.20 + s * 0.09 - tz * 0.016), (c * 0.135 + tx * 0.03, 0.20 + s * 0.135 + tz * 0.03),
               (c * 0.08 + tx * 0.014, 0.20 + s * 0.08 + tz * 0.014)]
        p.prism(pts, 0.010, "steel_light" if k % 2 else "steel")
    p.tube((0, 0.014, 0.20), (0, -0.014, 0.20), 0.032, 0.032, "gold", sides=8)
    p.ball((0, -0.016, 0.20), 0.016, "cloth_red")


def headsman(p):
    wreath(p)
    p.tube((0, 0.0, 0.03), (0, 0, 0.09), 0.075, 0.072, "wood", sides=10)
    p.tube((0, 0, 0.0905), (0, 0, 0.092), 0.062, 0.062, "wood_light", sides=10)
    p.tube((0.10, 0, 0.30), (-0.005, 0, 0.12), 0.011, 0.011, "wood_dark", sides=6)
    p.prism([(-0.055, 0.105), (0.005, 0.085), (0.045, 0.155), (0.055, 0.215), (-0.03, 0.205), (-0.085, 0.165)][::1], 0.018,
            "steel")
    p.prism([(-0.062, 0.100), (0.002, 0.080), (0.005, 0.090), (-0.055, 0.110), (-0.082, 0.165), (-0.092, 0.163)], 0.012,
            "steel_light")
    p.ball((0.045, -0.045, 0.095), 0.018, "blood", scale=(1.4, 1.2, 0.35))


def golden_touch(p):
    wreath(p)
    p.tube((0, 0, 0.02), (0, 0, 0.11), 0.032, 0.026, "gold", sides=8)
    p.box((0, 0, 0.145), (0.072, 0.034, 0.075), "gold", taper=1.1)
    for k, h in enumerate((0.058, 0.07, 0.062, 0.045)):
        x = -0.030 + 0.020 * k
        p.tube((x, 0, 0.178), (x * 1.25, -0.004, 0.178 + h), 0.011, 0.008, "gold", sides=5)
    p.tube((-0.036, 0, 0.135), (-0.075, -0.012, 0.175), 0.012, 0.008, "gold", sides=5)
    p.tube((0.020, 0.010, 0.268), (0.020, -0.008, 0.268), 0.036, 0.036, "gold_light", sides=10)
    for x, y, z in ((0.07, -0.03, 0.034), (0.05, -0.055, 0.034), (0.062, -0.042, 0.044), (-0.06, -0.045, 0.034)):
        p.tube((x, y, z - 0.006), (x, y, z + 0.004), 0.024, 0.024, "gold_light", sides=8)


def giant_slayer(p):
    wreath(p)
    p.ball((0, 0.01, 0.075), 0.078, "stone", scale=(1.1, 0.9, 0.75))
    for s in (-1, 1):
        p.ball((s * 0.034, -0.058, 0.085), 0.014, "glow_red")
        p.box((s * 0.036, -0.060, 0.108), (0.045, 0.02, 0.014), "stone_dark", rot=(0, s * 0.3, 0))
        p.tube((s * 0.03, -0.06, 0.045), (s * 0.034, -0.068, 0.078), 0.012, 0.0, "bone", sides=5)
    p.prism([(-0.018, 0.12), (0.018, 0.12), (0.022, 0.26), (-0.022, 0.26)], 0.014, "steel_light")
    p.box((0, 0, 0.27), (0.12, 0.028, 0.022), "gold")
    p.tube((0, 0, 0.28), (0, 0, 0.345), 0.012, 0.012, "leather_dark", sides=6)
    p.ball((0, 0, 0.355), 0.018, "gold_light")


RELICS = {f.__name__: f for f in (
    wildfire, black_plague, long_night, red_harvest, thunderhead, hall_of_mirrors, bastion, serpent_dance, revenant,
    warpath, grand_arcanum, last_supper, bladestorm, headsman, golden_touch, giant_slayer)}
