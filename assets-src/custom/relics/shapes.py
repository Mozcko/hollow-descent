"""Shapes several relics share. Front = -Y, base at z = 0, sizes in metres (a relic is 0.2-0.45 m tall)."""
import math


def base(p, colour, r=0.07, h=0.02):
    p.tube((0, 0, 0), (0, 0, h), r, r * 0.92, colour, sides=10)


def ring_of(p, z, r, colour, n=10, thick=0.008):
    """A flat ring lying at height z."""
    for k in range(n):
        a0, a1 = k * 2 * math.pi / n, (k + 1) * 2 * math.pi / n
        p.tube((math.cos(a0) * r, math.sin(a0) * r, z), (math.cos(a1) * r, math.sin(a1) * r, z), thick, thick,
               colour, sides=4)


def hoop(p, c, r, colour, n=10, thick=0.008, start=0.0, turn=1.0):
    """A ring (or an arc: turn < 1) that faces the front, centred on c."""
    for k in range(n):
        a0, a1 = (start + turn * (k + i) / n for i in (0, 1))
        a0, a1 = a0 * 2 * math.pi, a1 * 2 * math.pi
        p.tube((c[0] + math.cos(a0) * r, c[1], c[2] + math.sin(a0) * r),
               (c[0] + math.cos(a1) * r, c[1], c[2] + math.sin(a1) * r), thick, thick, colour, sides=4)


def wreath(p):
    """The foot every fusion stands on."""
    base(p, "gold", 0.085, 0.022)
    ring_of(p, 0.03, 0.082, "gold_light", n=10, thick=0.007)


def bell(p, z, r, colour, trim, clapper):
    """A bell hanging from its yoke, mouth at height z."""
    p.tube((0, 0, z), (0, 0, z + r * 0.35), r, r * 0.82, colour, sides=10)
    p.tube((0, 0, z + r * 0.35), (0, 0, z + r * 1.5), r * 0.82, r * 0.42, colour, sides=10)
    p.ball((0, 0, z + r * 1.5), r * 0.42, colour)
    ring_of(p, z + 0.004, r, trim, n=10, thick=0.008)
    p.ball((0, 0, z - r * 0.12), r * 0.30, clapper)
    hoop(p, (0, 0, z + r * 2.1), r * 0.26, trim, n=8, thick=0.007)
    for k in range(3):
        a = k * 2 * math.pi / 3 + math.pi / 2
        p.tube((math.cos(a) * r, math.sin(a) * r, 0), (math.cos(a) * r * 0.96, math.sin(a) * r * 0.96, z + 0.01),
               0.007, 0.007, trim, sides=4)


def flame(p, c, h, outer="ember", inner="flame"):
    x, y, z = c
    p.tube((x, y, z), (x, y, z + h * 0.35), h * 0.16, h * 0.26, outer, sides=6)
    p.tube((x, y, z + h * 0.35), (x + h * 0.06, y, z + h), h * 0.26, 0.0, outer, sides=6)
    p.tube((x, y - h * 0.16, z + h * 0.1), (x + h * 0.02, y - h * 0.2, z + h * 0.62), h * 0.14, 0.0, inner, sides=5)


def drop(p, c, r, colour):
    x, y, z = c
    p.ball((x, y, z), r, colour)
    p.tube((x, y, z + r * 0.45), (x, y, z + r * 2.3), r * 0.86, 0.0, colour, sides=6)


def skull(p, z, colour="bone", eyes="ink", s=1.0):
    p.ball((0, 0, z + 0.075 * s), 0.07 * s, colour, scale=(0.95, 1.05, 0.95))
    p.box((0, -0.028 * s, z + 0.02 * s), (0.07 * s, 0.07 * s, 0.045 * s), colour, taper=1.15)
    for k in (-1, 1):
        p.ball((k * 0.026 * s, -0.062 * s, z + 0.07 * s), 0.017 * s, eyes)
    for k in (-1, 0, 1):
        p.box((k * 0.019 * s, -0.064 * s, z + 0.012 * s), (0.004 * s, 0.006 * s, 0.024 * s), "ink")


def crown(p, z, r, colour, tip, points=7, h=0.09):
    p.tube((0, 0, z), (0, 0, z + 0.04), r, r * 1.04, colour, sides=points * 2)
    p.tube((0, 0, z + 0.0405), (0, 0, z + 0.041), r * 0.86, r * 0.86, "ink", sides=points * 2)
    for k in range(points):
        a = k * 2 * math.pi / points - math.pi / 2
        x, y = math.cos(a) * r, math.sin(a) * r
        p.tube((x, y, z + 0.03), (x * 1.12, y * 1.12, z + h), 0.022, 0.004, colour, sides=4)
        p.ball((x * 1.12, y * 1.12, z + h), 0.012, tip)


def drum(p, z, r, h, body, skin, rope):
    p.tube((0, 0, z), (0, 0, z + h), r, r, body, sides=12)
    p.tube((0, 0, z + h), (0, 0, z + h + 0.008), r * 0.93, r * 0.9, skin, sides=12)
    ring_of(p, z + 0.008, r, rope, n=12, thick=0.007)
    ring_of(p, z + h - 0.004, r, rope, n=12, thick=0.007)
    for k in range(12):
        a, b = k * math.pi / 6, (k + (1 if k % 2 else -1) * 0.5) * math.pi / 6
        p.tube((math.cos(a) * r * 1.02, math.sin(a) * r * 1.02, z + 0.01),
               (math.cos(b) * r * 1.02, math.sin(b) * r * 1.02, z + h - 0.005), 0.004, 0.004, rope, sides=4)


def hourglass(p, z, h, r, frame, glass, sand):
    for s in (0, 1):
        p.tube((0, 0, z + s * (h - 0.015)), (0, 0, z + s * (h - 0.015) + 0.015), r * 1.25, r * 1.25, frame, sides=8)
    p.tube((0, 0, z + 0.015), (0, 0, z + h / 2), r, r * 0.14, glass, sides=8)
    p.tube((0, 0, z + h / 2), (0, 0, z + h - 0.015), r * 0.14, r, glass, sides=8)
    p.tube((0, 0, z + 0.016), (0, 0, z + h * 0.28), r * 1.03, r * 0.5, sand, sides=8)
    for k in range(3):
        a = k * 2 * math.pi / 3 + math.pi / 2
        x, y = math.cos(a) * r * 1.12, math.sin(a) * r * 1.12
        p.tube((x, y, z), (x, y, z + h), 0.006, 0.006, frame, sides=4)


def scroll(p, c, w, r, colour, band):
    x, y, z = c
    p.tube((x - w / 2, y, z), (x + w / 2, y, z), r, r, colour, sides=8)
    p.tube((x - 0.012, y, z), (x + 0.012, y, z), r * 1.12, r * 1.12, band, sides=8)


def snake(p, points, r, colour, head):
    """A body through the points, thinner at the tail (the first), with its head at the last."""
    n = len(points) - 1
    for k in range(n):
        p.tube(points[k], points[k + 1], r * (0.35 + 0.65 * k / n), r * (0.35 + 0.65 * (k + 1) / n), colour, sides=6)
    x, y, z = points[-1]
    p.ball((x, y - r, z + r * 0.3), r * 1.35, head, scale=(1.0, 1.4, 0.75))
    for s in (-1, 1):
        p.ball((x + s * r * 0.8, y - r * 1.9, z + r * 0.8), r * 0.3, "glow_red", detail=0)
