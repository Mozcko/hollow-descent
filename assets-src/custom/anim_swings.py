"""The hero's blows, one clip per kind of swing (read by anim_hd_clips.py, which exports them).

Every clip lasts 1 s and its blow lands at IMPACT (0.42 s); by FOLLOW (0.54 s) the weapon has gone through. The game
stretches the three parts to the attack's hitStart, hitEnd and time (Weapons.h), so the picture always agrees with
the rules. HD_<swing> is one-handed, HD_2H_<swing> has the left hand on the haft, HD_Dual_ / HD_Fist_ use both arms.

A swing is a list of keys: where the hand is and where the blade points, how the chest turns (twist, + = to the
character's left) and leans (+ = forward), how low the hips go, how far forward they travel and how far the whole body
has spun. In between, positions and directions are eased and the arms and legs solved (Poser), so feet stay planted.
World axes: front = -Y, up = +Z, the character's left = +X.
"""
import math

from mathutils import Matrix, Quaternion, Vector

IMPACT, FOLLOW = 10 / 24, 13 / 24  # On whole frames of the exported clips
X, Z = Vector((1, 0, 0)), Vector((0, 0, 1))


def key(t, r, aim, twist=0, lean=0, drop=0.0, fwd=0.0, spin=0, l=(0.34, -0.26, 1.12), aim_l=(0.2, -0.8, 0.5), step=0.0):
    return dict(t=t, r=Vector(r), aim=Vector(aim).normalized(), twist=twist, lean=lean, drop=drop, fwd=fwd, spin=spin,
                l=Vector(l), aim_l=Vector(aim_l).normalized(), step=step)


READY = dict(r=(-0.34, -0.24, 1.08), aim=(-0.1, -0.7, 0.7), drop=0.04)


def ready(t):
    return key(t, **READY)


SWINGS = {
    # A cut from the right shoulder across to the left
    "SlashL": [ready(0), key(0.26, (-0.50, 0.06, 1.46), (-0.55, 0.65, 0.55), -38, -4, 0.06, -0.05),
               key(IMPACT, (-0.14, -0.56, 1.22), (-0.25, -0.96, 0.05), 6, 10, 0.10, 0.12, step=0.22),
               key(FOLLOW, (0.26, -0.36, 1.02), (0.88, -0.30, -0.25), 40, 12, 0.10, 0.14, step=0.22),
               key(0.72, (0.22, -0.30, 1.04), (0.85, -0.10, -0.1), 30, 8, 0.08, 0.10, step=0.16), ready(1.0)],
    # Back the other way
    "SlashR": [ready(0), key(0.26, (0.24, -0.26, 1.30), (0.80, 0.45, 0.45), 40, 2, 0.08, 0.0, step=0.16),
               key(IMPACT, (-0.12, -0.56, 1.20), (0.25, -0.96, 0.05), -2, 8, 0.10, 0.12, step=0.22),
               key(FOLLOW, (-0.56, -0.24, 1.14), (-0.92, -0.25, 0.05), -36, 6, 0.10, 0.14, step=0.22),
               key(0.72, (-0.52, -0.20, 1.12), (-0.85, -0.2, 0.2), -26, 4, 0.08, 0.10, step=0.16), ready(1.0)],
    # Straight down from above the head
    "Over": [ready(0), key(0.28, (-0.24, 0.02, 1.86), (-0.10, 0.80, 0.60), -18, -14, 0.0, -0.06),
             key(IMPACT, (-0.14, -0.56, 1.30), (-0.02, -0.94, 0.25), 6, 18, 0.14, 0.16, step=0.28),
             key(FOLLOW, (-0.08, -0.50, 0.90), (0.05, -0.85, -0.50), 14, 32, 0.20, 0.20, step=0.28),
             key(0.74, (-0.10, -0.46, 0.92), (0.05, -0.85, -0.45), 10, 26, 0.18, 0.16, step=0.24), ready(1.0)],
    "Thrust": [ready(0), key(0.26, (-0.40, 0.14, 1.16), (0.05, -1.0, 0.04), -44, 2, 0.10, -0.08),
               key(IMPACT, (-0.12, -0.66, 1.30), (0.02, -1.0, 0.0), 28, 14, 0.16, 0.26, step=0.40),
               key(FOLLOW, (-0.10, -0.68, 1.30), (0.02, -1.0, 0.02), 32, 14, 0.16, 0.28, step=0.40),
               key(0.72, (-0.26, -0.30, 1.16), (0.0, -1.0, 0.15), 4, 8, 0.12, 0.16, step=0.26), ready(1.0)],
    # From low behind, up through the target
    "Rise": [ready(0), key(0.26, (-0.44, 0.10, 0.82), (-0.30, 0.65, -0.70), -34, 18, 0.20, -0.02),
             key(IMPACT, (-0.16, -0.54, 1.08), (-0.12, -0.98, -0.12), 2, 6, 0.10, 0.14, step=0.24),
             key(FOLLOW, (0.10, -0.32, 1.66), (0.35, -0.25, 0.92), 28, -10, 0.0, 0.16, step=0.24),
             key(0.72, (0.06, -0.32, 1.50), (0.30, -0.30, 0.9), 20, -4, 0.02, 0.12, step=0.18), ready(1.0)],
    # The whole body turns once around, the weapon held out
    "Spin": [ready(0), key(0.24, (-0.46, 0.04, 1.14), (-0.70, 0.70, 0.10), -34, 6, 0.14, 0.0, -30),
             key(IMPACT, (-0.40, -0.44, 1.12), (-0.75, -0.65, 0.0), -10, 10, 0.16, 0.06, 90),
             key(0.50, (-0.40, -0.44, 1.12), (-0.75, -0.65, 0.0), -4, 10, 0.16, 0.08, 250),
             key(0.62, (-0.30, -0.48, 1.10), (-0.40, -0.90, -0.05), 6, 10, 0.14, 0.08, 345),
             key(0.74, (-0.10, -0.42, 1.06), (0.40, -0.90, -0.1), 18, 8, 0.10, 0.06, 360), {**ready(1.0), "spin": 360}],
}

_out = dict(l=(0.50, 0.04, 1.40), aim_l=(0.60, 0.65, 0.50))
DUAL = {
    "DualL": [ready(0), key(0.26, (-0.48, 0.06, 1.42), (-0.55, 0.65, 0.5), -36, 2, 0.10, 0.0, l=(0.30, -0.36, 1.10), aim_l=(0, -0.9, 0.4)),
              key(IMPACT, (-0.10, -0.56, 1.24), (-0.1, -0.98, 0.05), 14, 14, 0.14, 0.16, step=0.26, l=(0.36, -0.10, 1.05), aim_l=(0.5, -0.4, 0.4)),
              key(FOLLOW, (0.24, -0.38, 1.04), (0.85, -0.35, -0.2), 40, 14, 0.14, 0.18, step=0.26, l=(0.48, 0.06, 1.16), aim_l=(0.6, 0.5, 0.4)),
              ready(1.0)],
    "DualR": [ready(0), key(0.26, (-0.30, -0.36, 1.10), (0, -0.9, 0.4), 36, 2, 0.10, 0.0, l=(0.48, 0.06, 1.42), aim_l=(0.55, 0.65, 0.5)),
              key(IMPACT, (-0.36, -0.10, 1.05), (-0.5, -0.4, 0.4), -14, 14, 0.14, 0.16, step=0.26, l=(0.10, -0.56, 1.24), aim_l=(0.1, -0.98, 0.05)),
              key(FOLLOW, (-0.48, 0.06, 1.16), (-0.6, 0.5, 0.4), -40, 14, 0.14, 0.18, step=0.26, l=(-0.24, -0.38, 1.04), aim_l=(-0.85, -0.35, -0.2)),
              ready(1.0)],
    # Both at once: wide open, crossing at the blow
    "DualCross": [ready(0), key(0.28, (-0.54, 0.06, 1.50), (-0.6, 0.6, 0.5), 0, -10, 0.04, -0.06, l=(0.54, 0.06, 1.50), aim_l=(0.6, 0.6, 0.5)),
                  key(IMPACT, (-0.10, -0.56, 1.26), (-0.15, -0.96, 0.1), 0, 18, 0.18, 0.24, step=0.34, l=(0.10, -0.56, 1.26), aim_l=(0.15, -0.96, 0.1)),
                  key(FOLLOW, (0.16, -0.42, 1.00), (0.80, -0.45, -0.3), 0, 26, 0.20, 0.28, step=0.34, l=(-0.16, -0.44, 1.08), aim_l=(-0.80, -0.45, -0.3)),
                  ready(1.0)],
    "DualStab": [ready(0), key(0.26, (-0.36, 0.12, 1.16), (0.1, -1, 0.05), 0, -6, 0.12, -0.08, l=(0.36, 0.12, 1.16), aim_l=(-0.1, -1, 0.05)),
                 key(IMPACT, (-0.14, -0.62, 1.24), (0.05, -1, 0), 0, 20, 0.18, 0.32, step=0.42, l=(0.14, -0.62, 1.24), aim_l=(-0.05, -1, 0)),
                 key(FOLLOW, (-0.12, -0.64, 1.24), (0.05, -1, 0), 0, 22, 0.18, 0.34, step=0.42, l=(0.12, -0.64, 1.24), aim_l=(-0.05, -1, 0)),
                 ready(1.0)],
}

# Fists: the hands go straight, the knuckles lead
_guard = dict(r=(-0.20, -0.34, 1.32), aim=(0.1, -0.8, 0.6), l=(0.20, -0.38, 1.34), aim_l=(-0.1, -0.8, 0.6), drop=0.08)
_g0, _g1 = key(0, **_guard), key(1.0, **_guard)
FIST = {
    "FistR": [_g0, key(0.24, (-0.32, 0.02, 1.26), (0, -1, 0.1), -34, 0, 0.12, -0.04, l=(0.16, -0.40, 1.36), aim_l=(-0.1, -0.8, 0.6)),
              key(IMPACT, (-0.06, -0.66, 1.36), (0, -1, 0), 34, 12, 0.14, 0.20, step=0.28, l=(0.24, -0.22, 1.30), aim_l=(-0.1, -0.8, 0.6)),
              key(0.50, (-0.06, -0.66, 1.36), (0, -1, 0), 36, 12, 0.14, 0.20, step=0.28, l=(0.24, -0.22, 1.30), aim_l=(-0.1, -0.8, 0.6)), _g1],
    "FistL": [_g0, key(0.24, (-0.16, -0.40, 1.36), (0.1, -0.8, 0.6), 34, 0, 0.12, -0.02, l=(0.32, 0.02, 1.26), aim_l=(0, -1, 0.1)),
              key(IMPACT, (-0.24, -0.22, 1.30), (0.1, -0.8, 0.6), -30, 12, 0.14, 0.20, step=0.28, l=(0.06, -0.66, 1.36), aim_l=(0, -1, 0)),
              key(0.50, (-0.24, -0.22, 1.30), (0.1, -0.8, 0.6), -32, 12, 0.14, 0.20, step=0.28, l=(0.06, -0.66, 1.36), aim_l=(0, -1, 0)), _g1],
    "FistHook": [_g0, key(0.26, (-0.56, 0.02, 1.36), (-0.4, -0.9, 0), -46, 4, 0.12, 0.0, l=(0.18, -0.38, 1.36), aim_l=(-0.1, -0.8, 0.6)),
                 key(IMPACT, (-0.14, -0.56, 1.40), (0.7, -0.7, 0), 18, 8, 0.12, 0.16, step=0.24, l=(0.26, -0.20, 1.30), aim_l=(-0.1, -0.8, 0.6)),
                 key(FOLLOW, (0.20, -0.40, 1.38), (1, -0.1, 0), 48, 6, 0.12, 0.18, step=0.24, l=(0.32, -0.06, 1.24), aim_l=(-0.1, -0.8, 0.6)), _g1],
    "FistUpper": [_g0, key(0.28, (-0.34, -0.02, 0.86), (0, -0.7, -0.7), -36, 24, 0.30, 0.0, l=(0.18, -0.38, 1.24), aim_l=(-0.1, -0.8, 0.6)),
                  key(IMPACT, (-0.10, -0.52, 1.36), (0, -0.3, 0.95), 14, 0, 0.08, 0.20, step=0.26, l=(0.26, -0.20, 1.20), aim_l=(-0.1, -0.8, 0.6)),
                  key(FOLLOW, (-0.06, -0.36, 1.88), (0, 0.1, 1), 34, -14, -0.02, 0.22, step=0.26, l=(0.32, -0.04, 1.10), aim_l=(-0.1, -0.8, 0.6)), _g1],
}


def between(keys, t):
    for a, b in zip(keys, keys[1:]):
        if t <= b["t"] + 1e-6:
            break
    u = min(max((t - a["t"]) / (b["t"] - a["t"]), 0.0), 1.0)
    # Into the blow the weapon speeds up, out of it it slows down; the rest eases both ways
    u = u * u * (1.6 - 0.6 * u) if abs(b["t"] - IMPACT) < 1e-6 else 1 - (1 - u) ** 1.6 if abs(a["t"] - IMPACT) < 1e-6 \
        else u * u * (3 - 2 * u)
    out = {k: a[k] + (b[k] - a[k]) * u for k in ("twist", "lean", "drop", "fwd", "spin", "step")}
    for k in ("r", "l"):
        out[k] = a[k].lerp(b[k], u)
    for k in ("aim", "aim_l"):
        out[k] = Quaternion().slerp(a[k].rotation_difference(b[k]), u) @ a[k]
    return out


def pose(p, k, two_handed, dual):
    """Puts the rig (already in its standing pose) into one moment of a swing."""
    feet = {s: (p.head(f"foot_{s}"), p.rotation(f"foot_{s}")) for s in "lr"}
    spin = Matrix.Rotation(math.radians(k["spin"]), 4, "Z")
    p.shift("pelvis", Vector((0, -k["fwd"], -k["drop"])))
    p.rotate("pelvis", Quaternion(Z, math.radians(k["spin"] + k["twist"] * 0.25)))
    side = spin @ X
    for bone, share in (("spine_01", 0.2), ("spine_02", 0.3), ("spine_03", 0.25)):
        p.rotate(bone, Quaternion(Z, math.radians(k["twist"] * share)))
        p.rotate(bone, Quaternion(side, math.radians(k["lean"] * share * 1.3)))
    p.rotate("Head", Quaternion(Z, math.radians(-k["twist"] * 0.7)))
    p.rotate("Head", Quaternion(side, math.radians(-k["lean"] * 0.7)))
    # The left foot steps into the blow, both stay flat
    for s, (at, turn) in feet.items():
        target = spin @ (at + Vector((0, -k["step"] if s == "l" else k["step"] * 0.35, 0)))
        knee = spin @ (at + Vector((0.12 if s == "l" else -0.12, -1.2, 0.5)))
        p.limb((f"thigh_{s}", f"calf_{s}", f"foot_{s}"), target, knee)
        p.turn_to(f"foot_{s}", Quaternion(Z, math.radians(k["spin"])) @ turn)
    hand, aim = spin @ k["r"], spin.to_3x3() @ k["aim"]
    move = Vector((0, -k["fwd"], -k["drop"] * 0.6))
    p.reach("r", hand + move, spin @ Vector((-0.75, 0.35, 0.95)))
    p.aim("r", aim)
    if two_handed:  # On the haft below the right hand
        grip, along = p.blade("r")
        p.reach("l", grip - along * 0.24, spin @ Vector((0.70, 0.10, 0.80)))
        p.aim("l", along)
    else:
        p.reach("l", spin @ k["l"] + move, spin @ Vector((0.75, 0.35, 0.95)))
        if dual:
            p.aim("l", spin.to_3x3() @ k["aim_l"])


def build(make_posed, p, stand, pelvis):
    """make_posed and the standing pose come from anim_hd_clips.py."""
    jobs = [(f"HD_{n}", keys, False, False) for n, keys in SWINGS.items()]
    jobs += [(f"HD_2H_{n}", keys, True, False) for n, keys in SWINGS.items()]
    jobs += [(f"HD_{n}", keys, False, True) for n, keys in {**DUAL, **FIST}.items()]
    for name, keys, two_handed, dual in jobs:
        frames = [(f / 24, stand, pelvis, lambda f=f: pose(p, between(keys, f / 24), two_handed, dual)) for f in range(25)]
        make_posed(name, frames)
    print("[hd_clips] swings", len(jobs))
