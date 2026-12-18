"""armor_chain_coif - a chain mail coif (head + neck), skinned to the universal rig.

Chain set: mail as steel/iron tubes with a faceted look (sides 8), leather_dark straps.
Built on the rest pose (Head bone 1.60-1.68 m, skull top ~1.80 m; neck_01 1.52-1.60 m),
skinned to the head and neck bones so the hood follows the head and the drape the neck.
The coif sits 1-3 cm over the human male head (head tube r 0.09, coif r ~0.11-0.13) and
fully encloses the skull: the game hides the head segment when the coif is worn.

    blender -b --python assets-src/custom/armor_chain_coif.py -- OUT.glb PREVIEW.png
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

# --- Chain coif: a mail hood that fully covers the skull and drapes over the neck
coif = hb.Part("armor_chain_coif")

# Skull cap: steel mail over the head (head tube r 0.09 -> 0.084; coif 2-3 cm larger), faceted sides=8
coif.tube((0, 0.01, 1.58), (0, 0.01, 1.79), 0.125, 0.11, "steel", sides=8, squash=(0.92, 1.0))
# Dome: steel mail closing the crown (skull top ~1.80)
coif.tube((0, 0.01, 1.79), (0, 0.01, 1.85), 0.11, 0.03, "steel", sides=8, squash=(0.92, 1.0))
# Brow band: iron mail sitting proud of the cap above the face (the face looks toward -Y)
coif.tube((0, 0.01, 1.71), (0, 0.01, 1.745), 0.131, 0.128, "iron", sides=8, squash=(0.92, 1.0))
# Face opening: a dark plate sitting proud of the mail where the face shows through (the face looks toward -Y)
coif.box((0, -0.105, 1.655), (0.10, 0.02, 0.12), "ink")
# Neck drape: iron mail flaring down over the neck (neck_01 1.52-1.60 m), the coif's curtain
coif.tube((0, 0.02, 1.44), (0, 0.02, 1.60), 0.16, 0.125, "iron", sides=8, squash=(0.95, 1.0))
# Leather strap: leather_dark band around the base of the drape (the coif's tie-down)
coif.tube((0, 0.02, 1.455), (0, 0.02, 1.485), 0.163, 0.157, "leather_dark", sides=8, squash=(0.95, 1.0))
# Chin straps: two thin leather_dark ties hanging from the sides of the face opening, on the mail surface
for s in (-1, 1):
    coif.box((s * 0.085, -0.095, 1.545), (0.016, 0.012, 0.10), "leather_dark")

coif_obj = coif.object()
rig.skin(coif_obj, arm, bones=["neck_01", "Head", "spine_03"])

pieces = [coif_obj]
print("triangles:", hb.triangles(pieces))
rig.export(out, pieces, arm)

# Preview with the placeholder body for scale (it is not exported)
rig.load_rig(keep_body=True)
qpreview.render(preview)  # Writes <preview>_0 (front), _1 (3/4), _2 (side)