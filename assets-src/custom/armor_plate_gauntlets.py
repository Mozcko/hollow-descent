"""armor_plate_gauntlets - plate gauntlets (hands + forearms), skinned to the universal rig.

Plate set: steel plates over iron joints, steel_light edges, gold rivets; the heaviest silhouette. Built over
the human male body: forearm tube r 0.045 -> 0.032 (elbow (±0.466, 0.068, 1.425) to wrist (±0.735, 0.037,
1.425)) with a 0.048 muscle bulge and a 0.033 wrist ball; block hand (palm box (±0.78, 0.035, 1.425)
size 0.09 x 0.035 x 0.075, knuckles to x ±0.83, thumb below the palm, fingertips ≈ ±0.9). Every plate sits
1-3 cm out so the body never pokes through. One gauntlet per side, skinned to the forearm + hand bones.

    blender -b --python assets-src/custom/armor_plate_gauntlets.py -- OUT.glb PREVIEW.png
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

# --- One gauntlet per side: steel forearm plate with a flared cuff, iron elbow band, iron wrist joint,
# --- steel hand plate, steel_light knuckle and finger plates, iron thumb plate, gold rivets
for s, side in ((1, "l"), (-1, "r")):
    gauntlet = hb.Part(f"armor_plate_gauntlets_{side}")

    # Forearm plate: steel, from below the elbow to the wrist, 1-3 cm over the body
    # (body forearm r 0.045 -> 0.032 with a 0.048 muscle bulge)
    gauntlet.tube((s * 0.44, 0.068, 1.425), (s * 0.735, 0.037, 1.425), 0.062, 0.052, "steel", sides=8)
    # Flared cuff at the elbow end: a wider steel band
    gauntlet.tube((s * 0.435, 0.068, 1.425), (s * 0.475, 0.0685, 1.425), 0.072, 0.064, "steel", sides=8)
    # Cuff edge: steel_light trim ring at the flare
    gauntlet.tube((s * 0.432, 0.068, 1.425), (s * 0.442, 0.068, 1.425), 0.074, 0.073, "steel_light", sides=8)
    # Elbow joint: iron band where the plate meets the sleeve of the body
    gauntlet.tube((s * 0.475, 0.0685, 1.425), (s * 0.505, 0.069, 1.425), 0.058, 0.056, "iron", sides=8)
    # Wrist joint: iron band over the wrist (body wrist ball r 0.033)
    gauntlet.tube((s * 0.70, 0.040, 1.425), (s * 0.745, 0.036, 1.425), 0.054, 0.05, "iron", sides=8)
    # Plate edge at the wrist: steel_light trim
    gauntlet.tube((s * 0.735, 0.037, 1.425), (s * 0.745, 0.036, 1.425), 0.055, 0.054, "steel_light", sides=8)

    # Hand: steel plate over the block palm (body 0.09 x 0.035 x 0.075 at (±0.78, 0.035, 1.425))
    gauntlet.box((s * 0.782, 0.035, 1.425), (0.096, 0.049, 0.089), "steel")
    # Knuckle plate: steel_light, over the knuckles (body 0.03 x 0.03 x 0.06 at (±0.815, 0.035, 1.425))
    gauntlet.box((s * 0.818, 0.035, 1.425), (0.04, 0.047, 0.075), "steel_light")
    # Finger plates: two segmented steel plates to the fingertips (body fingertips reach x ±0.9)
    gauntlet.box((s * 0.852, 0.035, 1.425), (0.036, 0.045, 0.067), "steel")
    gauntlet.box((s * 0.884, 0.035, 1.425), (0.032, 0.041, 0.059), "steel")
    # Thumb plate: iron over the body thumb (box (±0.765, 0.012, 1.40) + tip)
    gauntlet.box((s * 0.762, 0.010, 1.398), (0.034, 0.044, 0.036), "iron")

    # Gold rivets: on the cuff, the knuckle plate and the finger plates
    for z in (1.455, 1.395):
        gauntlet.box((s * 0.455, 0.068, z), (0.016, 0.016, 0.016), "gold")
    gauntlet.box((s * 0.818, 0.035, 1.468), (0.014, 0.014, 0.014), "gold")
    gauntlet.box((s * 0.852, 0.035, 1.462), (0.012, 0.012, 0.012), "gold")
    gauntlet.box((s * 0.782, 0.035, 1.474), (0.05, 0.012, 0.012), "steel_light")

    gauntlet_obj = gauntlet.object()
    rig.skin(gauntlet_obj, arm, bones=[f"lowerarm_{side}", f"hand_{side}"])
    pieces.append(gauntlet_obj)

print("triangles:", hb.triangles(pieces))
rig.export(out, pieces, arm)

# Preview with the placeholder body for scale (it is not exported)
rig.load_rig(keep_body=True)
qpreview.render(preview)  # Writes <preview>_0 (front), _1 (3/4), _2 (side)