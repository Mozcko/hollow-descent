"""armor_leather_boots - soft leather boots (shins + feet), skinned to the universal rig.

Leather set: leather / leather_dark, rope laces, bronze buckles; soft, few plates.
Built over the human male body: shin tube r 0.055 -> 0.038 (knee (±0.082, 0.03, 0.50) to ankle
(±0.082, 0.056, 0.063)) with a 0.055 calf bulge and a 0.04 ankle ball; wedge foot (box
(±0.082, -0.03, 0.045) size 0.075 x 0.20 x 0.09, heel box to y 0.085, toes reach y ≈ -0.13, sole
0.078 x 0.21 x 0.024). Every boot part sits 1-2 cm out so the body never pokes through. One boot per
side (shaft, cuff, foot, heel, toe cap, sole, ankle strap + buckle, rope laces), skinned to the
calf + foot + ball bones (the thighs stay bare).

    blender -b --python assets-src/custom/armor_leather_boots.py -- OUT.glb PREVIEW.png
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

# --- One boot per side: shaft, cuff, foot, heel, toe cap, sole, strap + buckle, laces
for s, side in ((1, "l"), (-1, "r")):
    x = s * 0.082
    boot = hb.Part(f"armor_leather_boots_{side}")

    # Shaft: leather, from just below the knee to the ankle, 1-2 cm over the body
    # (body shin r 0.055 -> 0.038 with a 0.055 calf bulge)
    boot.tube((x, 0.03, 0.47), (x, 0.056, 0.09), 0.07, 0.052, "leather", sides=8)
    # Cuff: leather_dark, a stiff band at the top of the shaft
    boot.tube((x, 0.03, 0.44), (x, 0.032, 0.49), 0.074, 0.07, "leather_dark", sides=8)

    # Foot: leather, over the wedge (body 0.075 x 0.20 x 0.09 at (x, -0.03, 0.045))
    boot.box((x, -0.035, 0.05), (0.09, 0.215, 0.105), "leather")
    # Heel / ankle: leather_dark, over the heel box (body 0.07 x 0.09 x 0.12 at (x, 0.04, 0.06))
    # and the 0.04 ankle ball at (x, 0.056, 0.063)
    boot.box((x, 0.045, 0.065), (0.085, 0.105, 0.135), "leather_dark")
    # Toe cap: leather_dark, over the toes (body box 0.07 x 0.06 x 0.05 at (x, -0.10, 0.03),
    # toes reach y ≈ -0.13)
    boot.box((x, -0.115, 0.035), (0.08, 0.05, 0.06), "leather_dark")
    # Sole: leather_dark, under the foot (body sole 0.078 x 0.21 x 0.024 at (x, -0.02, 0.012))
    boot.box((x, -0.025, 0.012), (0.095, 0.23, 0.026), "leather_dark")

    # Ankle strap: leather_dark, a band over the lower shaft
    boot.tube((x, 0.05, 0.12), (x, 0.052, 0.15), 0.058, 0.056, "leather_dark", sides=8)
    # Bronze buckle: small box on the front of the strap (the face looks toward -Y)
    boot.box((x, -0.008, 0.135), (0.03, 0.014, 0.024), "bronze")

    # Rope laces: cross-lacing up the front of the shaft, hugging the leather
    for z, y in ((0.15, -0.003), (0.25, -0.015), (0.35, -0.026)):
        boot.box((x, y, z), (0.07, 0.012, 0.012), "rope", rot=(0, 0, 0.5))
        boot.box((x, y, z), (0.07, 0.012, 0.012), "rope", rot=(0, 0, -0.5))

    boot_obj = boot.object()
    rig.skin(boot_obj, arm, bones=[f"calf_{side}", f"foot_{side}", f"ball_{side}"])
    pieces.append(boot_obj)

print("triangles:", hb.triangles(pieces))
rig.export(out, pieces, arm)

# Preview with the placeholder body for scale (it is not exported)
rig.load_rig(keep_body=True)
qpreview.render(preview)  # Writes <preview>_0 (front), _1 (3/4), _2 (side)