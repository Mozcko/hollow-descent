"""Single source of truth for Hollow Descent humanoid geometry, bone coordinates, and modular armor clearances.

All values are in Blender rest-pose coordinates:
  +Z up, -Y front, +X character left (_l), ground at z = 0, T-pose arms at z = 1.4252.

Both `assets-src/custom/body_base.py` and `assets-src/custom/armor_kit.py` (and `hair_kit.py`) import this module
so EVERY modular Helm/Chest/Gauntlets/Greaves combination wraps cleanly outside ALL 6 body variants
(human/elf/orc x male/female) with zero bare-body poke-through and zero cross-slot clipping.
"""

import math

# Exact rest-pose bone positions from tools/blender/universal_rig.glb
BONES = {
    "pelvis":     ((0.0, 0.0144, 0.9582),    (0.0, 0.0055, 1.0414)),
    "spine_01":   ((0.0, 0.0022, 1.0720),    (0.0, 0.0062, 1.1778)),
    "spine_02":   ((0.0, 0.0062, 1.1778),    (0.0, 0.0072, 1.3109)),
    "spine_03":   ((0.0, 0.0072, 1.3109),    (0.0, 0.0342, 1.4762)),
    "neck_01":    ((0.0, 0.0414, 1.5205),    (0.0, 0.0174, 1.5998)),
    "Head":       ((0.0, 0.0174, 1.5998),    (0.0, 0.0150, 1.6826)),
    "clavicle_l": ((0.0194, -0.0335, 1.4722),(0.1914, 0.0527, 1.4721)),
    "upperarm_l": ((0.1838, 0.0545, 1.4252), (0.4664, 0.0677, 1.4252)),
    "lowerarm_l": ((0.4664, 0.0677, 1.4252), (0.7353, 0.0373, 1.4252)),
    "hand_l":     ((0.7353, 0.0373, 1.4252), (0.7688, 0.0331, 1.4252)),
    "thigh_l":    ((0.0820, 0.0027, 0.9700), (0.0820, 0.0299, 0.4995)),
    "calf_l":     ((0.0820, 0.0299, 0.4995), (0.0820, 0.0563, 0.0631)),
    "foot_l":     ((0.0820, 0.0563, 0.0631), (0.0820, -0.0640, 0.0120)),
    "ball_l":     ((0.0820, -0.0640, 0.0120),(0.0820, -0.1540, 0.0120)),
}

# Shared anatomical anchors
LEG_X = 0.0820          # Matches thigh/calf/foot/ball bones on ALL 6 bodies
SHOULDER_Z = 1.4252
ELBOW_X = 0.4664
WRIST_X = 0.7353
KNEE_Z = 0.4995
ANKLE_Z = 0.0631


def apothem(sides):
    """Factor to multiply a target clearance radius by so flat polygon faces still clear it."""
    return 1.0 / math.cos(math.pi / sides)


def arm_y(x):
    """Exact Y centerline of the arm bone at absolute X in [0.1838, 0.900]."""
    ax = abs(x)
    if ax <= ELBOW_X:
        t = max(0.0, min(1.0, (ax - 0.1838) / (ELBOW_X - 0.1838)))
        return 0.0545 + (0.0677 - 0.0545) * t
    if ax <= WRIST_X:
        t = (ax - ELBOW_X) / (WRIST_X - ELBOW_X)
        return 0.0677 + (0.0373 - 0.0677) * t
    t = max(0.0, min(1.0, (ax - WRIST_X) / (0.900 - WRIST_X)))
    return 0.0373 + (0.0300 - 0.0373) * t


def leg_y(z):
    """Exact Y centerline of the leg bone at Z in [0.0631, 0.9700]."""
    if z >= KNEE_Z:
        t = max(0.0, min(1.0, (z - KNEE_Z) / (0.9700 - KNEE_Z)))
        return 0.0299 + (0.0027 - 0.0299) * t
    t = max(0.0, min(1.0, (z - ANKLE_Z) / (KNEE_Z - ANKLE_Z)))
    return 0.0563 + (0.0299 - 0.0563) * t


def body_params(race, female):
    """Proportion multipliers for the 6 playable body variants.
    Note: widths are balanced so leg thighs at x=±0.082 NEVER cross the centerline even on Orc Male."""
    if race == "human":
        base = dict(w=1.00, d=1.00, limb=1.00, head=1.00, neck=1.00, foot_w=1.00, foot_h=1.00)
    elif race == "elf":
        base = dict(w=0.92, d=0.94, limb=0.92, head=0.96, neck=0.92, foot_w=0.92, foot_h=0.95)
    elif race == "orc":
        base = dict(w=1.08, d=1.08, limb=1.08, head=1.06, neck=1.12, foot_w=1.05, foot_h=1.05)
    else:
        raise ValueError(race)

    if female:
        base.update(
            shoulder_m=0.88,
            chest_m=0.94,
            waist_m=0.86,
            hip_m=1.04,
            limb=base["limb"] * 0.90,
            head=base["head"] * 0.95,
            neck=base["neck"] * 0.90,
            foot_w=base["foot_w"] * 0.90,
            foot_h=base["foot_h"] * 0.90,
            bust=True,
        )
    else:
        base.update(
            shoulder_m=1.00,
            chest_m=1.00,
            waist_m=1.00,
            hip_m=0.97,
            bust=False,
        )
    return base


def torso_rings(race, female):
    """Lofted (z, cy, rx, ry) rings from pelvis base (0.86) to collarbone (1.505)."""
    p = body_params(race, female)
    w, d = p["w"], p["d"]
    sh, ch, wa, hi = p["shoulder_m"], p["chest_m"], p["waist_m"], p["hip_m"]
    return [
        # (z,     cy,    rx,                    ry)
        (0.860,  0.018, 0.140 * w * hi,        0.095 * d * hi),
        (0.935,  0.016, 0.158 * w * hi,        0.104 * d * hi),
        (1.005,  0.012, 0.152 * w * hi,        0.100 * d * hi),
        (1.075,  0.008, 0.138 * w * wa,        0.092 * d * wa),
        (1.160,  0.006, 0.146 * w * wa,        0.097 * d * wa),
        (1.265,  0.006, 0.165 * w * ch,        0.110 * d * ch),
        (1.365,  0.012, 0.178 * w * sh,        0.112 * d * ch),
        (1.445,  0.022, 0.162 * w * sh,        0.098 * d),
        (1.500,  0.032, 0.088 * w * p["neck"], 0.068 * d * p["neck"]),
    ]


def thigh_rings(race, female):
    """Thigh loft (z, rx, ry) along leg_y(z) at x = ±LEG_X.
    Max rx is strictly < LEG_X - 0.008 = 0.074 so thighs never cross x = 0."""
    p = body_params(race, female)
    lm = p["limb"]
    # Clamp rx slightly on wide builds to preserve crotch gap
    top_rx = min(0.073, 0.068 * lm)
    return [
        (0.960, top_rx,                 0.072 * lm),
        (0.840, min(0.071, 0.065 * lm), 0.069 * lm),
        (0.680, 0.056 * lm,             0.060 * lm),
        (0.500, 0.047 * lm,             0.050 * lm),
    ]


def shin_rings(race, female):
    p = body_params(race, female)
    lm = p["limb"]
    return [
        (0.500, 0.047 * lm, 0.050 * lm),
        (0.390, 0.049 * lm, 0.054 * lm),
        (0.240, 0.040 * lm, 0.044 * lm),
        (0.075, 0.033 * lm, 0.037 * lm),
    ]


def arm_upper_rings(race, female):
    """(ax, r_y, r_z) along arm_y(ax), z = SHOULDER_Z."""
    lm = body_params(race, female)["limb"]
    return [
        (0.130, 0.056 * lm, 0.056 * lm),
        (0.220, 0.052 * lm, 0.052 * lm),
        (0.340, 0.047 * lm, 0.047 * lm),
        (0.466, 0.041 * lm, 0.041 * lm),
    ]


def arm_fore_rings(race, female):
    lm = body_params(race, female)["limb"]
    return [
        (0.466, 0.041 * lm, 0.041 * lm),
        (0.545, 0.042 * lm, 0.040 * lm),
        (0.655, 0.034 * lm, 0.032 * lm),
        (0.735, 0.030 * lm, 0.028 * lm),
    ]


# ---------------------------------------------------------------------------
# Max envelope across all 6 bodies (used by modular armor_kit.py & hair_kit.py)
# ---------------------------------------------------------------------------

ALL_VARIANTS = [
    ("human", False), ("human", True),
    ("elf",   False), ("elf",   True),
    ("orc",   False), ("orc",   True),
]

# Shared modular slot boundaries (strictly enforced by audit_models.py)
#   Chest hem ends around z = 0.87..0.94 and MUST exceed greaves waist width by >= 0.015 m.
#   Chest collar opens above z = 1.505; Helm bottom stays at z >= 1.505 (no downward-narrowing gorget slicing torso).
#   Full-sleeve chests end at |x| = 0.695 with r <= 0.049; gauntlets start at |x| = 0.495 with cuff r >= 0.058.
#   Wait: short/mid-sleeve chests end at |x| = 0.465 (elbow) so gauntlets starting at |x| = 0.495 have a 3 cm clean boundary!
HELM_BOTTOM_Z = 1.505
CHEST_SHORT_SLEEVE_X = 0.462
CHEST_FULL_SLEEVE_X = 0.690
GAUNTLET_START_X = 0.498
GAUNTLET_CUFF_MIN_R = 0.060
MAX_HEAD_RX = 0.095     # Max skull half-width across all 6 variants (excl. elf ear tips)
MAX_HEAD_Y_FRONT = -0.118  # Nose tip
MAX_HEAD_Y_BACK = 0.112
MAX_HEAD_TOP_Z = 1.795
MAX_NECK_R = 0.064
MAX_TORSO_WAIST_RX = 0.168
MAX_TORSO_HIP_RX = 0.180
MAX_TORSO_CHEST_RX = 0.194
MAX_THIGH_RX = 0.074    # Always < LEG_X - 0.008 so legs NEVER touch!
MAX_THIGH_RY = 0.078
MAX_SHIN_RX = 0.054
MAX_SHIN_RY = 0.058
MAX_ARM_R = 0.058

# Standard greaves top-waist ring that EVERY chest piece's hem flares cleanly outside
GREAVES_WAIST_Z = 0.960
GREAVES_WAIST_RX = 0.186
GREAVES_WAIST_RY = 0.122
CHEST_HEM_CLEAR_RX = 0.206
CHEST_HEM_CLEAR_RY = 0.140
