"""Concept sketch of the Knight (not rigged, not used by the game): a slim low-poly armoured human, 1.8 m, with a
longsword and a heater shield. The game model is made on the universal rig (see docs/ART_DIRECTION.md).

    blender -b --python assets-src/custom/chr_knight.py -- OUT.glb [PREVIEW.png]
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "blender"))
import hd_build as hb  # noqa: E402

hb.reset()
body = hb.Part("knight_body")
L = (-1, 1)  # Left, right (x sign)

# --- Legs: greaves over dark breeches, armoured boots
for s in L:
    hip, knee, ankle = (s * 0.1, 0.0, 0.93), (s * 0.105, -0.01, 0.5), (s * 0.11, 0.01, 0.09)
    body.tube(hip, knee, 0.085, 0.066, "cloth_black", sides=6)
    body.tube((s * 0.105, -0.012, 0.54), (s * 0.105, -0.012, 0.46), 0.075, 0.075, "steel", sides=6)  # Knee cop
    body.tube(knee, ankle, 0.066, 0.05, "iron", sides=6)
    body.box((s * 0.11, -0.04, 0.045), (0.1, 0.24, 0.09), "iron_dark", taper=0.85)  # Sabaton

# --- Hips and torso: breastplate over a mail skirt, a crimson tabard
body.tube((0, 0, 0.84), (0, 0, 1.0), 0.17, 0.16, "iron", sides=8, squash=(1.0, 0.72))  # Mail skirt
body.box((0, 0, 1.0), (0.32, 0.2, 0.06), "leather_dark")  # Belt
body.box((0, -0.105, 1.0), (0.07, 0.02, 0.07), "gold")  # Buckle
body.tube((0, 0, 1.02), (0, 0, 1.43), 0.15, 0.2, "steel", sides=8, squash=(1.0, 0.62))  # Breastplate
body.box((0, -0.105, 0.78), (0.2, 0.02, 0.44), "cloth_crimson", taper=1.15)  # Tabard, front
body.box((0, 0.105, 0.8), (0.22, 0.02, 0.4), "cloth_crimson", taper=1.1)  # Tabard, back
body.tube((0, 0, 1.41), (0, 0, 1.46), 0.2, 0.12, "steel_light", sides=8, squash=(1.0, 0.65))  # Gorget base

# --- Arms: pauldrons, couters, gauntlets
for s in L:
    shoulder, elbow, wrist = (s * 0.22, 0.0, 1.39), (s * 0.31, 0.01, 1.13), (s * 0.37, -0.03, 0.9)
    body.ball((s * 0.23, 0.0, 1.41), 0.095, "steel", scale=(1.15, 1.0, 0.8))  # Pauldron
    body.tube(shoulder, elbow, 0.055, 0.047, "iron", sides=6)
    body.ball((s * 0.31, 0.01, 1.13), 0.05, "steel", detail=1)  # Couter
    body.tube(elbow, wrist, 0.047, 0.042, "iron", sides=6)
    body.tube((s * 0.37, -0.03, 0.9), (s * 0.385, -0.04, 0.8), 0.045, 0.035, "iron_dark", sides=6)  # Gauntlet

# --- Head: a great helm with a visor slit and a crest
body.tube((0, 0, 1.46), (0, 0, 1.53), 0.05, 0.05, "leather_dark", sides=6)  # Neck
body.tube((0, 0, 1.52), (0, 0, 1.76), 0.11, 0.1, "steel", sides=8, squash=(0.92, 1.0))  # Helm
body.tube((0, 0, 1.76), (0, 0, 1.8), 0.1, 0.05, "steel_light", sides=8, squash=(0.92, 1.0))  # Helm top
body.box((0, -0.093, 1.66), (0.11, 0.02, 0.022), "eye_dark")  # Visor slit
body.box((0, 0.0, 1.83), (0.025, 0.2, 0.08), "cloth_crimson", taper=0.6)  # Crest

# --- Cape: two panels from the shoulders, flaring at the hem
cape = [(-0.2, 1.4), (0.2, 1.4), (0.27, 0.55), (-0.27, 0.55)]
body.prism(list(reversed(cape)), 0.015, "cloth_crimson", y=0.13)

knight = body.object()

# --- The sword and the shield are separate models (the game puts them in the hands)
sword = hb.Part("wpn_longsword")
sword.box((0, 0, 0.55), (0.06, 0.012, 0.86), "steel_light", taper=0.35)  # Blade
sword.box((0, 0, 0.1), (0.22, 0.035, 0.035), "iron_dark")  # Crossguard
sword.tube((0, 0, 0.08), (0, 0, -0.1), 0.018, 0.018, "leather", sides=5)  # Grip
sword.ball((0, 0, -0.12), 0.03, "gold", detail=1)  # Pommel
sword_ob = sword.object()
sword_ob.location = (0.75, 0, 0.12)

shield = hb.Part("wpn_heater_shield")
outline = [(-0.27, 0.3), (0.27, 0.3), (0.26, 0.0), (0.0, -0.32), (-0.26, 0.0)]
shield.prism(list(reversed(outline)), 0.05, "cloth_crimson")
shield.prism(list(reversed([(x * 0.8, z * 0.8 + 0.01) for x, z in outline])), 0.07, "steel")
shield.box((0, 0, 0.06), (0.06, 0.09, 0.4), "gold")  # Cross, vertical
shield.box((-0.09, 0, 0.12), (0.12, 0.088, 0.06), "gold")  # Cross arms (not overlapping the upright)
shield.box((0.09, 0, 0.12), (0.12, 0.088, 0.06), "gold")
shield_ob = shield.object()
shield_ob.location = (-0.8, 0, 0.9)

out = sys.argv[sys.argv.index("--") + 1]
print(f"[knight] body {hb.triangles([knight])} tris, sword {hb.triangles([sword_ob])}, shield {hb.triangles([shield_ob])}")
hb.export_glb(out)
if len(sys.argv) > sys.argv.index("--") + 2:
    hb.preview(sys.argv[sys.argv.index("--") + 2])
