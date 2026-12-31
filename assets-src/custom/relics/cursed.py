"""Cursed relics that are data (src/game/core/Relics.h): old bone and the curse's purple."""
import math

from .shapes import base, crown, drop, hoop, ring_of, skull


def _foot(p, r=0.075):
    base(p, "bone_old", r)
    ring_of(p, 0.024, r * 0.95, "curse", n=10, thick=0.006)


def starving_blade(p):
    _foot(p)
    p.prism([(-0.026, 0.10), (0.024, 0.10), (0.030, 0.17), (0.012, 0.21), (0.030, 0.25), (0.010, 0.30), (0.0, 0.37),
             (-0.022, 0.29), (-0.012, 0.23), (-0.028, 0.18)], 0.014, "steel")
    p.box((0, 0, 0.095), (0.13, 0.03, 0.022), "bone_old")
    for s in (-1, 1):
        for k in range(3):
            p.tube((s * (0.02 + 0.018 * k), -0.012, 0.106), (s * (0.018 + 0.018 * k), -0.016, 0.135), 0.007, 0.0, "teeth",
                   sides=4)
    p.tube((0, 0, 0.02), (0, 0, 0.09), 0.013, 0.013, "leather_dark", sides=6)
    p.ball((0, -0.012, 0.155), 0.012, "curse")


def paper_skin(p):
    _foot(p, 0.06)
    p.prism([(-0.02, 0.30), (0.02, 0.30), (0.03, 0.26), (0.10, 0.27), (0.105, 0.225), (0.045, 0.205), (0.04, 0.13),
             (0.06, 0.03), (0.02, 0.03), (0.0, 0.10), (-0.02, 0.03), (-0.06, 0.03), (-0.04, 0.13), (-0.045, 0.205),
             (-0.105, 0.225), (-0.10, 0.27), (-0.03, 0.26)], 0.012, "parchment")
    p.ball((0, 0, 0.32), 0.032, "parchment", scale=(1, 0.35, 1.1))
    p.box((0.0, -0.008, 0.20), (0.008, 0.004, 0.09), "curse", rot=(0, 0.3, 0))
    for k in (-1, 0, 1):
        p.box((0.008 * k, -0.009, 0.20 + 0.025 * k), (0.026, 0.004, 0.005), "ink", rot=(0, 0.3, 0))


def debt_collector(p):
    p.box((0, 0, 0.055), (0.18, 0.12, 0.11), "iron_dark")
    p.box((0, 0, 0.117), (0.19, 0.13, 0.014), "bone_old")
    p.box((0, 0, 0.1245), (0.08, 0.016, 0.002), "ink")
    p.tube((0, 0.008, 0.155), (0, -0.008, 0.155), 0.036, 0.036, "gold", sides=10)
    for s in (-1, 1):
        for k in range(4):
            hoop(p, (s * 0.098, -0.05 + 0.033 * k, 0.05), 0.02, "iron", n=6, thick=0.006)
    p.box((0, -0.063, 0.055), (0.045, 0.012, 0.05), "curse")
    p.box((0, -0.071, 0.052), (0.008, 0.004, 0.022), "ink")


def martyrs_nail(p):
    _foot(p)
    p.tube((0.0, 0, 0.02), (0.0, 0, 0.30), 0.006, 0.018, "iron", sides=4)
    p.tube((0, 0, 0.295), (0, 0, 0.32), 0.040, 0.034, "iron_dark", sides=6)
    for k in range(9):
        a0, a1 = k * 2 * math.pi / 9, (k + 1) * 2 * math.pi / 9
        w = 0.012 * (-1) ** k
        q = (math.cos(a0) * 0.07, math.sin(a0) * 0.07, 0.19 + w)
        p.tube(q, (math.cos(a1) * 0.07, math.sin(a1) * 0.07, 0.19 - w), 0.009, 0.009, "wood_dark", sides=5)
        p.tube(q, (q[0] * 1.45, q[1] * 1.45, q[2] + 0.02), 0.006, 0.0, "bone_old", sides=4)
    drop(p, (0, -0.012, 0.10), 0.014, "glow_red")


def burning_veins(p):
    _foot(p)
    p.tube((0, 0, 0.02), (0, 0, 0.17), 0.030, 0.036, "skin_dead", sides=7)
    p.box((0, 0, 0.205), (0.075, 0.034, 0.08), "skin_dead", taper=1.1)
    for k, h in enumerate((0.055, 0.075, 0.068, 0.05)):
        x = -0.031 + 0.0205 * k
        p.tube((x, 0, 0.24), (x * 1.5, -0.006, 0.24 + h), 0.011, 0.007, "skin_dead", sides=5)
    p.tube((0.036, 0, 0.19), (0.075, -0.012, 0.235), 0.012, 0.008, "skin_dead", sides=5)
    for a, b in (((0, 0.04), (0.012, 0.10)), ((0.012, 0.10), (-0.010, 0.16)), ((-0.010, 0.16), (-0.022, 0.235)),
                 ((-0.010, 0.16), (0.020, 0.23)), ((0.012, 0.10), (0.024, 0.15))):
        p.tube((a[0], -0.034, a[1]), (b[0], -0.032, b[1]), 0.005, 0.005, "ember", sides=4)


def rotten_heart(p):
    _foot(p)
    p.ball((0, 0, 0.13), 0.085, "moss_dark", scale=(1.0, 0.85, 1.1))
    p.tube((0.02, 0, 0.20), (0.035, 0, 0.27), 0.024, 0.020, "moss_dark", sides=7)
    p.tube((-0.03, 0, 0.19), (-0.06, 0, 0.245), 0.018, 0.014, "cloth_purple", sides=7)
    for x, z, r in ((-0.035, 0.15, 0.022), (0.03, 0.10, 0.026), (0.035, 0.17, 0.014), (-0.02, 0.085, 0.015)):
        p.ball((x, -0.062, z), r, "poison", scale=(1, 0.6, 1))
    p.ball((0.03, -0.077, 0.10), 0.011, "ink")
    drop(p, (-0.03, -0.045, 0.045), 0.012, "poison")


def blind_oracle(p):
    base(p, "bone_old", 0.075)
    skull(p, 0.02, "bone_old", "bone_old", 1.35)
    p.tube((0, 0, 0.095), (0, 0, 0.140), 0.112, 0.112, "cloth_purple", sides=10, squash=(0.95, 1.05))
    p.prism([(0.075, 0.125), (0.12, 0.05), (0.135, 0.075), (0.09, 0.14)], 0.012, "cloth_purple", y=0.04)
    p.ball((0, -0.080, 0.170), 0.026, "curse")
    p.ball((0, -0.102, 0.170), 0.010, "glow_white", detail=0)


def restless_chain(p):
    for k in range(9):
        t = k * 0.82
        c = (math.cos(t) * 0.06, math.sin(t) * 0.05, 0.03 + 0.032 * k)
        for j in range(6):
            a0, a1 = j * math.pi / 3, (j + 1) * math.pi / 3
            ux, uy = (-math.sin(t), math.cos(t))
            q = [(c[0] + ux * math.cos(a) * 0.036, c[1] + uy * math.cos(a) * 0.036,
                  c[2] + math.sin(a) * 0.022 + math.cos(a) * 0.014) for a in (a0, a1)]
            p.tube(q[0], q[1], 0.008, 0.008, "curse" if k == 4 else "iron" if k % 2 else "bone_old", sides=4)
    p.tube((0.0, 0, 0.0), (0.0, 0, 0.02), 0.075, 0.07, "bone_old", sides=10)


def frozen_blood(p):
    _foot(p)
    p.tube((0, 0, 0.02), (0.01, 0, 0.21), 0.052, 0.062, "soul", sides=6)
    p.tube((0.01, 0, 0.21), (0.03, 0, 0.33), 0.062, 0.0, "soul", sides=6)
    p.tube((-0.05, 0.01, 0.02), (-0.10, 0.0, 0.17), 0.026, 0.0, "glow_white", sides=5)
    p.tube((0.05, 0.02, 0.02), (0.11, 0.01, 0.14), 0.024, 0.0, "soul", sides=5)
    drop(p, (0.004, -0.052, 0.11), 0.030, "blood")
    p.tube((0.0, -0.060, 0.045), (0.0, -0.058, 0.09), 0.006, 0.012, "blood", sides=5)


def broken_crown(p):
    base(p, "bone_old", 0.06)
    ring_of(p, 0.024, 0.056, "curse", n=10, thick=0.006)
    for k in range(9):
        if k in (2, 3):
            continue  # The missing piece
        a0, a1 = (k + 0.0) * 2 * math.pi / 9 - 2.6, (k + 1.0) * 2 * math.pi / 9 - 2.6
        r, z = 0.095, 0.06
        q0, q1 = (math.cos(a0) * r, math.sin(a0) * r), (math.cos(a1) * r, math.sin(a1) * r)
        for h in (0.0, 0.022, 0.044):
            p.tube((q0[0], q0[1], z + h), (q1[0], q1[1], z + h), 0.013, 0.013, "rust" if h == 0.022 else "bronze", sides=4)
        p.tube((q0[0], q0[1], z + 0.04), (q0[0] * 1.1, q0[1] * 1.1, z + (0.13 if k % 2 else 0.095)), 0.018, 0.003,
               "bronze", sides=4)
    p.tube((0.028, -0.048, 0.022), (0.075, -0.100, 0.008), 0.013, 0.010, "bronze", sides=4)
    p.ball((0, 0, 0.055), 0.036, "curse")


def cracked_chalice(p):
    p.tube((0, 0, 0), (0, 0, 0.018), 0.065, 0.055, "bone_old", sides=8)
    p.tube((0, 0, 0.018), (0, 0, 0.11), 0.016, 0.020, "bone_old", sides=7)
    p.ball((0, 0, 0.065), 0.028, "curse")
    p.tube((0, 0, 0.11), (0, 0, 0.23), 0.030, 0.088, "bone_old", sides=8)
    p.tube((0, 0, 0.2305), (0, 0, 0.232), 0.078, 0.078, "blood", sides=8)
    for a, b in (((0.012, 0.225), (-0.012, 0.19)), ((-0.012, 0.19), (0.014, 0.165)), ((0.014, 0.165), (0.0, 0.13))):
        ya, yb = -(0.030 + (a[1] - 0.11) * 0.483), -(0.030 + (b[1] - 0.11) * 0.483)
        p.tube((a[0], ya, a[1]), (b[0], yb, b[1]), 0.006, 0.006, "ink", sides=4)
    drop(p, (0.02, -0.075, 0.13), 0.013, "blood")


def gamblers_skull(p):
    base(p, "bone_old", 0.08)
    ring_of(p, 0.024, 0.076, "curse", n=10, thick=0.006)
    skull(p, 0.02, "bone", "ink", 1.45)
    p.box((-0.0375, -0.093, 0.122), (0.036, 0.030, 0.036), "cloth_red", rot=(0.2, 0.3, 0.2))
    p.ball((-0.039, -0.110, 0.122), 0.007, "glow_white", detail=0)
    p.ball((0.0377, -0.095, 0.1215), 0.014, "curse")
    p.box((0.0, 0.0, 0.235), (0.05, 0.05, 0.05), "bone_old", rot=(0.4, 0.5, 0.3))


RELICS = {f.__name__: f for f in (
    starving_blade, paper_skin, debt_collector, martyrs_nail, burning_veins, rotten_heart, blind_oracle, restless_chain,
    frozen_blood, broken_crown, cracked_chalice, gamblers_skull)}
