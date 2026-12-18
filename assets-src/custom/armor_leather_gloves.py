"""armor_leather_gloves - soft leather gloves (hands + forearms), skinned to the universal rig.

Leather set: leather / leather_dark, rope laces, bronze buckles; soft, few plates.
Built over the human male body: forearm tube r 0.045 -> 0.032 (elbow (±0.466, 0.068, 1.425) to wrist
(±0.735, 0.037, 1.425)) with a 0.048 muscle bulge and a 0.033 wrist ball; block hand (palm box
(±0.78, 0.035, 1.425) size 0.09 x 0.035 x 0.075, knuckles to x ±0.83, thumb below the palm, fingertips
≈ ±0.9). Every glove part sits 1-2 cm out so the body never pokes through. One glove per side, skinned
to the forearm + hand bones.

    blender -b --python assets-src/custom/armor_leather_gloves.py -- OUT.glb PREVIEW.png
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

# --- One glove per side: forearm sleeve, cuff, wrist strap + buckle, hand, knuckle guard, fingers, thumb
for s, side in ((1, "l"), (-1, "r")):
    glove = hb.Part(f"armor_leather_gloves_{side}")

    # Forearm sleeve: leather, from just below the elbow to the wrist, 1-2 cm over the body
    # (body forearm r 0.045 -> 0.032 with a 0.048 muscle bulge)
    glove.tube((s * 0.44, 0.068, 1.425), (s * 0.735, 0.037, 1.425), 0.058, 0.044, "leather", sides=8)
    # Cuff: leather_dark, a stiff band at the top of the sleeve, past the elbow
    glove.tube((s * 0.44, 0.068, 1.425), (s * 0.478, 0.0685, 1.425), 0.062, 0.058, "leather_dark", sides=8)
    # Wrist strap: leather_dark, a band over the wrist (body wrist ball r 0.033)
    glove.tube((s * 0.70, 0.040, 1.425), (s * 0.745, 0.036, 1.425), 0.048, 0.046, "leather_dark", sides=8)
    # Bronze buckle: small stud on top of the wrist strap
    glove.box((s * 0.722, 0.038, 1.472), (0.026, 0.03, 0.012), "bronze")

    # Hand: leather, over the block palm (body 0.09 x 0.035 x 0.075 at (±0.78, 0.035, 1.425))
    glove.box((s * 0.782, 0.035, 1.425), (0.095, 0.048, 0.088), "leather")
    # Knuckle guard: leather_dark, over the knuckles (body 0.03 x 0.03 x 0.06 at (±0.815, 0.035, 1.425))
    glove.box((s * 0.818, 0.035, 1.425), (0.038, 0.044, 0.072), "leather_dark")
    # Fingers: leather, a soft mitt to the fingertips (body fingertips reach x ±0.9)
    glove.box((s * 0.86, 0.035, 1.425), (0.06, 0.042, 0.062), "leather")
    # Thumb: leather_dark, over the body thumb (box (±0.765, 0.012, 1.40) + tip)
    glove.box((s * 0.762, 0.010, 1.398), (0.03, 0.04, 0.032), "leather_dark")

    # Rope laces: two crossed laces on the back of the hand, hugging the leather
    glove.box((s * 0.782, 0.035, 1.472), (0.055, 0.012, 0.012), "rope", rot=(0, 0, 0.6))
    glove.box((s * 0.782, 0.035, 1.472), (0.055, 0.012, 0.012), "rope", rot=(0, 0, -0.6))

    glove_obj = glove.object()
    rig.skin(glove_obj, arm, bones=[f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}"])
    pieces.append(glove_obj)

print("triangles:", hb.triangles(pieces))
rig.export(out, pieces, arm)

# Preview with the placeholder body for scale (it is not exported)
rig.load_rig(keep_body=True)
qpreview.render(preview)  # Writes <preview>_0 (front), _1 (3/4), _2 (side)