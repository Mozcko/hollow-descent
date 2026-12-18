"""armor_chain_gauntlets - chain mail gauntlets (hands + forearms), skinned to the universal rig.

Chain set: mail as steel/iron tubes with a faceted look (sides 8), leather_dark straps. Built over the
human male body: forearm tube r 0.045 -> 0.032 (elbow (±0.466, 0.068, 1.425) to wrist (±0.735, 0.037,
1.425)) with a 0.048 muscle bulge and a 0.033 wrist ball; block hand (palm box (±0.78, 0.035, 1.425)
size 0.09 x 0.035 x 0.075, knuckles to x ±0.83, thumb below the palm, fingertips ≈ ±0.9). Every part
sits 1-2 cm out so the body never pokes through. One gauntlet per side, skinned to the forearm + hand
bones.

    blender -b --python assets-src/custom/armor_chain_gauntlets.py -- OUT.glb PREVIEW.png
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

# --- One gauntlet per side: mail sleeve, elbow cuff, wrist strap + buckle, mail hand, knuckle plate,
# --- mail fingers, thumb, leather straps with iron rivets
for s, side in ((1, "l"), (-1, "r")):
    gauntlet = hb.Part(f"armor_chain_gauntlets_{side}")

    # Forearm sleeve: steel mail, from just below the elbow to the wrist, 1-2 cm over the body
    # (body forearm r 0.045 -> 0.032 with a 0.048 muscle bulge)
    gauntlet.tube((s * 0.44, 0.068, 1.425), (s * 0.735, 0.037, 1.425), 0.058, 0.045, "steel", sides=8)
    # Elbow cuff: iron mail band at the top of the sleeve, past the elbow
    gauntlet.tube((s * 0.44, 0.068, 1.425), (s * 0.478, 0.0685, 1.425), 0.062, 0.058, "iron", sides=8)
    # Wrist strap: leather_dark, a band over the wrist (body wrist ball r 0.033)
    gauntlet.tube((s * 0.70, 0.040, 1.425), (s * 0.745, 0.036, 1.425), 0.049, 0.047, "leather_dark", sides=8)
    # Buckle: small iron stud on top of the wrist strap
    gauntlet.box((s * 0.722, 0.038, 1.474), (0.026, 0.03, 0.012), "iron")

    # Hand: steel mail over the block palm (body 0.09 x 0.035 x 0.075 at (±0.78, 0.035, 1.425))
    gauntlet.box((s * 0.782, 0.035, 1.425), (0.096, 0.047, 0.087), "steel")
    # Knuckle plate: iron, over the knuckles (body 0.03 x 0.03 x 0.06 at (±0.815, 0.035, 1.425))
    gauntlet.box((s * 0.818, 0.035, 1.425), (0.038, 0.045, 0.073), "iron")
    # Fingers: steel mail, a mitt to the fingertips (body fingertips reach x ±0.9)
    gauntlet.box((s * 0.86, 0.035, 1.425), (0.06, 0.043, 0.063), "steel")
    # Thumb: steel mail over the body thumb (box (±0.765, 0.012, 1.40) + tip)
    gauntlet.box((s * 0.762, 0.010, 1.398), (0.032, 0.042, 0.034), "steel")

    # Leather straps: one across the back of the hand, one below the elbow cuff
    gauntlet.box((s * 0.782, 0.035, 1.472), (0.06, 0.014, 0.014), "leather_dark")
    gauntlet.box((s * 0.46, 0.068, 1.482), (0.03, 0.014, 0.014), "leather_dark")
    # Iron rivets: studs on the knuckle plate and the hand strap
    for z in (1.452, 1.398):
        gauntlet.box((s * 0.818, 0.035, z), (0.014, 0.05, 0.014), "iron")
    gauntlet.box((s * 0.762, 0.035, 1.472), (0.014, 0.018, 0.018), "iron")

    gauntlet_obj = gauntlet.object()
    rig.skin(gauntlet_obj, arm, bones=[f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}"])
    pieces.append(gauntlet_obj)

print("triangles:", hb.triangles(pieces))
rig.export(out, pieces, arm)

# Preview with the placeholder body for scale (it is not exported)
rig.load_rig(keep_body=True)
qpreview.render(preview)  # Writes <preview>_0 (front), _1 (3/4), _2 (side)