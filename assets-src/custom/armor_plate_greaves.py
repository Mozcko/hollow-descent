"""armor_plate_greaves - plate leg harness (cuisses, poleyns, greaves, sabatons), skinned to the universal rig.

Plate set: steel plates over iron joints, steel_light edges, gold rivets. Built over the human male body like
armor_chain_leggings (hip (±0.082, 0, 0.97), knee (±0.082, 0.03, 0.50), ankle (±0.082, 0.056, 0.063)), a little
further out because plate is stiff: 2-4 cm over the body. One piece per side, skinned to thigh + calf + foot.

    blender -b --python assets-src/custom/armor_plate_greaves.py -- OUT.glb PREVIEW.png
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

for s, side in ((1, "l"), (-1, "r")):
    x = s * 0.082
    g = hb.Part(f"armor_plate_greaves_{side}")
    # Cuisse: a front-heavy plate over the thigh (flattened at the back), two lames at the top
    g.tube((x, 0.0, 0.97), (x, 0.028, 0.56), 0.104, 0.082, "steel", sides=8, squash=(1.0, 1.08))
    for k, z in enumerate((0.93, 0.87)):
        g.tube((x, 0.002, z), (x, 0.004, z + 0.045), 0.108 - k * 0.004, 0.106 - k * 0.004, "steel_light", sides=8)
    g.tube((x, 0.02, 0.6), (x, 0.026, 0.55), 0.086, 0.08, "iron", sides=8)  # Lower lame
    # Poleyn: a knee cup with a side wing
    g.ball((x, 0.012, 0.5), 0.074, "steel", scale=(1.0, 0.95, 1.05))
    g.box((x + s * 0.06, 0.0, 0.5), (0.02, 0.07, 0.09), "steel_light", rot=(0, 0, s * 0.3))
    g.ball((x, -0.055, 0.5), 0.014, "gold", detail=0)
    # Greave: a closed shell from below the knee to the ankle, flared at the bottom
    g.tube((x, 0.03, 0.46), (x, 0.052, 0.13), 0.076, 0.058, "steel", sides=8)
    g.tube((x, 0.045, 0.42), (x, 0.055, 0.22), 0.07, 0.058, "steel", sides=8)  # Calf
    g.tube((x, 0.052, 0.13), (x, 0.054, 0.1), 0.062, 0.066, "steel_light", sides=8)  # Lower edge
    g.box((x, -0.035, 0.3), (0.012, 0.016, 0.3), "steel_light")  # Front ridge
    for z in (0.4, 0.2):
        g.ball((x + s * 0.06, 0.03, z), 0.011, "gold", detail=0)  # Hinge rivets on the outside
    # Sabaton: overlapping lames over the foot, an iron sole, a pointed toe
    for k in range(4):
        y = 0.02 - k * 0.045
        g.box((x, y, 0.062 - k * 0.006), (0.104, 0.052, 0.112 - k * 0.012), "steel" if k % 2 == 0 else "steel_light")
    g.box((x, -0.03, 0.012), (0.1, 0.24, 0.026), "iron")
    g.tube((x, -0.135, 0.04), (x, -0.18, 0.025), 0.04, 0.0, "steel", sides=4)
    ob = g.object()
    rig.skin(ob, arm, bones=[f"thigh_{side}", f"calf_{side}", f"foot_{side}", f"ball_{side}"])
    pieces.append(ob)

print("triangles:", hb.triangles(pieces))
rig.export(out, pieces, arm)
rig.load_rig(keep_body=True)
qpreview.render(preview)
