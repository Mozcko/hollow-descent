"""The Hollow Descent palette: the only colours models may use (docs/ART_DIRECTION.md).

Each swatch is a cell of an 8 x 8 grid in palette.png (256 x 256, 32 px cells). Models are UV-mapped so that every
face samples the centre of one cell: flat colour per face, one texture for the whole game.
"""

# name: (r, g, b) in sRGB 0-255. Order = cell index (row-major from the top-left).
SWATCHES = [
    # Stone and architecture
    ("stone_dark", (52, 50, 56)), ("stone", (84, 82, 88)), ("stone_light", (122, 118, 120)),
    ("stone_pale", (160, 154, 146)), ("mortar", (104, 96, 86)), ("slate", (62, 70, 82)),
    ("moss", (74, 92, 58)), ("moss_dark", (48, 62, 40)),
    # Wood and leather
    ("wood_dark", (58, 40, 30)), ("wood", (96, 66, 44)), ("wood_light", (138, 100, 66)),
    ("leather_dark", (66, 44, 34)), ("leather", (110, 74, 50)), ("rope", (150, 126, 88)),
    ("straw", (184, 160, 98)), ("ash", (40, 38, 38)),
    # Metal
    ("iron_dark", (46, 48, 54)), ("iron", (92, 96, 104)), ("steel", (150, 156, 164)),
    ("steel_light", (196, 200, 206)), ("rust", (128, 66, 40)), ("bronze", (140, 102, 52)),
    ("gold", (196, 156, 62)), ("gold_light", (232, 200, 112)),
    # Cloth (factions)
    ("cloth_red", (124, 30, 30)), ("cloth_crimson", (84, 20, 26)), ("cloth_blue", (40, 56, 98)),
    ("cloth_teal", (34, 82, 84)), ("cloth_purple", (70, 40, 92)), ("cloth_green", (54, 76, 44)),
    ("cloth_white", (196, 188, 170)), ("cloth_black", (30, 28, 32)),
    # Flesh, bone and the dead
    ("skin_pale", (226, 192, 164)), ("skin", (196, 148, 112)), ("skin_dark", (122, 82, 58)),
    ("skin_dead", (150, 160, 140)), ("skin_drowned", (110, 134, 128)), ("bone", (214, 204, 178)),
    ("bone_old", (170, 156, 124)), ("blood", (96, 14, 16)),
    # Hair
    ("hair_black", (34, 30, 28)), ("hair_brown", (86, 58, 38)), ("hair_blond", (196, 164, 100)),
    ("hair_grey", (150, 148, 144)), ("hair_red", (140, 64, 34)), ("eye_white", (230, 226, 214)),
    ("eye_dark", (20, 18, 20)), ("teeth", (220, 210, 180)),
    # Light, magic and accents (drawn bright: emissive-looking under bloom)
    ("ember", (255, 140, 40)), ("flame", (255, 206, 90)), ("soul", (120, 210, 255)),
    ("soul_deep", (60, 110, 230)), ("curse", (150, 60, 220)), ("poison", (120, 200, 60)),
    ("glow_red", (255, 60, 50)), ("glow_white", (255, 250, 236)),
    # Nature and misc
    ("leaf_dark", (40, 64, 36)), ("leaf", (72, 108, 52)), ("dirt", (86, 66, 48)),
    ("mud", (60, 50, 40)), ("water", (40, 70, 84)), ("glass", (150, 190, 196)),
    ("parchment", (214, 196, 150)), ("ink", (24, 26, 34)),
]

GRID = 8
CELL = 32
SIZE = GRID * CELL


def cell_uv(index):
    """UV of the centre of a swatch (glTF / Blender convention: v = 0 at the bottom)."""
    col, row = index % GRID, index // GRID
    return ((col + 0.5) / GRID, 1.0 - (row + 0.5) / GRID)


def srgb_to_linear(c):
    c = c / 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def nearest_srgb(r, g, b):
    """Index of the swatch closest to an sRGB colour (0-255)."""
    best, best_d = 0, 1e18
    for i, (_, (sr, sg, sb)) in enumerate(SWATCHES):
        # Weighted distance: the eye cares more about green and less about blue
        d = 2 * (r - sr) ** 2 + 4 * (g - sg) ** 2 + 3 * (b - sb) ** 2
        if d < best_d:
            best, best_d = i, d
    return best


def index_of(name):
    for i, (n, _) in enumerate(SWATCHES):
        if n == name:
            return i
    raise KeyError(name)


def nearest(rgb_linear):
    """Index of the swatch closest to a linear RGB colour (distance in sRGB-ish space)."""
    def to_srgb(c):
        c = max(0.0, min(1.0, c))
        return 255.0 * (c * 12.92 if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055)
    r, g, b = (to_srgb(c) for c in rgb_linear)
    best, best_d = 0, 1e18
    for i, (_, (sr, sg, sb)) in enumerate(SWATCHES):
        # Weighted distance: the eye cares more about green and less about blue
        d = 2 * (r - sr) ** 2 + 4 * (g - sg) ** 2 + 3 * (b - sb) ** 2
        if d < best_d:
            best, best_d = i, d
    return best
