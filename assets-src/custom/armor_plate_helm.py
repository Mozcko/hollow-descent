"""armor_plate_helm - a plate great helm (head + neck), skinned to the universal rig.

Plate set: steel plates over iron joints, steel_light edges, gold rivets; the heaviest silhouette.
Built on the rest pose (Head bone 1.60-1.68 m, skull top ~1.80 m), skinned rigid to Head.

    blender -b --python assets-src/custom/armor_plate_helm.py -- OUT.glb PREVIEW.png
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

# --- Plate helm: one piece covering the head and the neck (plate set covers head + neck)
helm = hb.Part("armor_plate_helm")

# Skull cap: steel, slightly wider than the head so the body never pokes through
helm.tube((0, 0.01, 1.55), (0, 0.01, 1.77), 0.125, 0.108, "steel", sides=8, squash=(0.95, 1.05))
# Dome: steel, tapering to the crown
helm.tube((0, 0.01, 1.77), (0, 0.01, 1.83), 0.108, 0.045, "steel", sides=8)
# Brow band: steel_light edge, sitting proud of the cap
helm.tube((0, 0.01, 1.69), (0, 0.01, 1.735), 0.13, 0.126, "steel_light", sides=8)
# Eye slit: the face looks toward -Y
helm.box((0, -0.115, 1.665), (0.14, 0.02, 0.022), "eye_dark")
# Neck guard (gorget): iron joint, flaring down over the neck
helm.tube((0, 0.02, 1.46), (0, 0.02, 1.55), 0.105, 0.125, "iron", sides=8)
# Gold rivets: small balls half-sunk into the brow band and the neck guard (on the surface, not floating)
for x in (-0.05, 0.05):
    helm.ball((x, -0.10, 1.712), 0.012, "gold", detail=0)  # Brow band, front face
for x in (-0.05, 0.05):
    helm.ball((x, -0.085, 1.50), 0.012, "gold", detail=0)  # Neck guard, front face

helm_obj = helm.object()
rig.skin(helm_obj, arm, rigid="Head")

pieces = [helm_obj]
print("triangles:", hb.triangles(pieces))
rig.export(out, pieces, arm)

# Preview with the placeholder body for scale (it is not exported)
rig.load_rig(keep_body=True)
qpreview.render(preview)  # Writes <preview>_0 (front), _1 (3/4), _2 (side)