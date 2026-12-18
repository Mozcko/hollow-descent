"""armor_leather_cap - a soft leather cap (head only), skinned to the universal rig.

Leather set: leather / leather_dark, rope laces, bronze buckles; soft, few plates.
Built on the rest pose (Head bone 1.60-1.68 m, skull top ~1.80 m), skinned rigid to Head.
The cap sits 1-3 cm over the human male skull (tube r 0.09, squash (0.92, 1.0), y centre 0.01).

    blender -b --python assets-src/custom/armor_leather_cap.py -- OUT.glb PREVIEW.png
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

# --- Leather cap: soft leather over the skull, a dark brim and nape flap, rope band and buckle
cap = hb.Part("armor_leather_cap")

# Cap body: leather, over the skull (head tube r 0.09 -> 0.084, cap 1-2 cm larger)
cap.tube((0, 0.01, 1.60), (0, 0.01, 1.77), 0.105, 0.095, "leather", sides=8, squash=(0.92, 1.0))
# Crown: leather, tapering to the top of the head (skull top ~1.80)
cap.tube((0, 0.01, 1.77), (0, 0.01, 1.82), 0.095, 0.035, "leather", sides=8, squash=(0.92, 1.0))
# Front brim: leather_dark, a small stiff edge over the brow (the face looks toward -Y)
cap.box((0, -0.115, 1.64), (0.13, 0.06, 0.014), "leather_dark")
# Nape flap: leather_dark, hanging down over the back of the skull
cap.box((0, 0.055, 1.60), (0.12, 0.03, 0.13), "leather_dark")
# Rope band: rope, sitting proud of the cap around the brow
cap.tube((0, 0.01, 1.62), (0, 0.01, 1.648), 0.112, 0.11, "rope", sides=8, squash=(0.92, 1.0))
# Bronze buckle: small box half-sunk into the front of the rope band
cap.box((0, -0.108, 1.634), (0.032, 0.016, 0.026), "bronze")
# Rope lace ends: two thin rope ties hanging from the nape flap
for s in (-1, 1):
    cap.box((s * 0.03, 0.075, 1.52), (0.018, 0.012, 0.10), "rope")
# Bronze rivets: small balls half-sunk into the rope band beside the buckle
for s in (-1, 1):
    cap.ball((s * 0.055, -0.093, 1.634), 0.011, "bronze", detail=0)

cap_obj = cap.object()
rig.skin(cap_obj, arm, rigid="Head")

pieces = [cap_obj]
print("triangles:", hb.triangles(pieces))
rig.export(out, pieces, arm)

# Preview with the placeholder body for scale (it is not exported)
rig.load_rig(keep_body=True)
qpreview.render(preview)  # Writes <preview>_0 (front), _1 (3/4), _2 (side)