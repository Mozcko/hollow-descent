"""armor_chain_leggings - chain mail leggings (thighs + shins + feet), skinned to the universal rig.

Chain set: mail as steel/iron tubes with a faceted look (sides 8), leather_dark straps. Built over the
human male body: thigh tube r 0.08 -> 0.06 with a 0.085 quad and a 0.058 knee ball (hip (±0.082, 0, 0.97)
to knee (±0.082, 0.03, 0.50)); shin tube r 0.055 -> 0.038 with a 0.055 calf and a 0.04 ankle ball (knee to
ankle (±0.082, 0.056, 0.063)); wedge foot 0.075 x 0.20 x 0.09 at (±0.082, -0.03, 0.045), toes reach y ≈ -0.13.
Every part sits 1-3 cm out so the body never pokes through. One legging per side (thigh mail, thigh strap,
knee poleyn, shin mail, calf, ankle strap, foot mail, sole, toe cap), skinned to the thigh + shin + foot bones.

    blender -b --python assets-src/custom/armor_chain_leggings.py -- OUT.glb PREVIEW.png
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools", "blender"))
import hd_build as hb  # noqa: E402
import qpreview  # noqa: E402
import rig_helper as rig  # noqa: E402

out, preview = sys.argv[sys.argv.index("--") + 1:][:2]

hb.reset()
arm = rig.load_rig()

pieces = []

# --- One legging per side: thigh mail, thigh strap, knee poleyn, shin mail, calf, ankle strap,
# --- foot mail, sole, toe cap, iron rivets
for s, side in ((1, "l"), (-1, "r")):
    x = s * 0.082
    legging = hb.Part(f"armor_chain_leggings_{side}")

    # Thigh mail: steel, from the hip down to the knee, 1-3 cm over the body
    # (body thigh r 0.08 -> 0.06 with a 0.085 quad)
    legging.tube((x, 0.003, 0.99), (x, 0.03, 0.50), 0.096, 0.076, "steel", sides=8)
    # Thigh strap: leather_dark, a band near the top of the thigh mail
    legging.tube((x, 0.006, 0.92), (x, 0.010, 0.955), 0.099, 0.097, "leather_dark", sides=8)
    # Iron rivet: stud on the front of the thigh strap (the face looks toward -Y)
    legging.box((x, -0.085, 0.937), (0.016, 0.014, 0.016), "iron")

    # Knee poleyn: iron mail, a rounded cap over the knee joint (body knee ball r 0.058)
    legging.ball((x, 0.028, 0.50), 0.068, "iron", detail=1)

    # Shin mail: steel, from below the knee to the ankle, 1-2 cm over the body
    # (body shin r 0.055 -> 0.038 with a 0.055 calf)
    legging.tube((x, 0.03, 0.48), (x, 0.056, 0.09), 0.068, 0.052, "steel", sides=8)
    # Calf: steel mail, a bulge over the back of the shin (body calf r 0.055 -> 0.042)
    legging.tube((x, 0.045, 0.46), (x, 0.055, 0.20), 0.062, 0.05, "steel", sides=8)
    # Ankle strap: leather_dark, a band over the lower shin (body ankle ball r 0.04)
    legging.tube((x, 0.052, 0.12), (x, 0.054, 0.15), 0.058, 0.056, "leather_dark", sides=8)
    # Iron rivet: stud on the front of the ankle strap
    legging.box((x, -0.005, 0.135), (0.016, 0.014, 0.016), "iron")

    # Foot mail: steel, over the wedge (body 0.075 x 0.20 x 0.09 at (x, -0.03, 0.045))
    legging.box((x, -0.035, 0.05), (0.092, 0.215, 0.105), "steel")
    # Sole: iron, under the foot (body sole 0.078 x 0.21 x 0.024 at (x, -0.02, 0.012))
    legging.box((x, -0.025, 0.012), (0.098, 0.23, 0.026), "iron")
    # Toe cap: iron, over the toes (body box 0.07 x 0.06 x 0.05 at (x, -0.10, 0.03), toes reach y ≈ -0.13)
    legging.box((x, -0.115, 0.035), (0.082, 0.052, 0.062), "iron")

    legging_obj = legging.object()
    rig.skin(legging_obj, arm, bones=[f"thigh_{side}", f"calf_{side}", f"foot_{side}", f"ball_{side}"])
    pieces.append(legging_obj)

print("triangles:", hb.triangles(pieces))
rig.export(out, pieces, arm)

# Preview with the placeholder body for scale (it is not exported)
rig.load_rig(keep_body=True)
qpreview.render(preview)  # Writes <preview>_0 (front), _1 (3/4), _2 (side)