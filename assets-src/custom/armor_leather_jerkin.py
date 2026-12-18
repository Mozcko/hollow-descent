"""armor_leather_jerkin - a soft leather jerkin (chest piece), skinned to the universal rig.

Leather set: leather / leather_dark, rope laces, bronze buckles; soft, few plates.
Built over the human male body (chest tube r 0.155->0.19 squash (1, 0.774), belly r 0.145->0.155,
hips r 0.15->0.148 squash (1, 0.8) with underwear to 0.157, upper arm r 0.052->0.045 with a 0.062
shoulder ball at (±0.184, 0.055, 1.425)), each part 1-3 cm out so the body never pokes through.
One body object skinned to the torso + hips bones, one sleeve per arm skinned to the upper arm bones.

    blender -b --python assets-src/custom/armor_leather_jerkin.py -- OUT.glb PREVIEW.png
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

# --- Body: chest, belly and a hip skirt, all 1-3 cm over the human male segments
jerkin = hb.Part("armor_leather_jerkin")

# Chest: leather, over the chest tube (body r 0.155 -> 0.19, squash (1, 0.774))
jerkin.tube((0, 0.02, 1.22), (0, 0.03, 1.45), 0.175, 0.205, "leather", sides=8, squash=(1.0, 0.78))
# Belly: leather, over the belly tube (body r 0.145 -> 0.155)
jerkin.tube((0, 0.01, 1.02), (0, 0.02, 1.22), 0.168, 0.178, "leather", sides=8, squash=(1.03, 0.97))
# Hip skirt: leather, down over the hips and underwear (body r 0.15 -> 0.148, underwear to 0.157);
# ends above the thighs so the legs stay free
jerkin.tube((0, 0.01, 0.87), (0, 0.01, 1.03), 0.178, 0.172, "leather", sides=8, squash=(1.0, 0.8))
# Hem band: leather_dark, a stiff edge at the bottom of the skirt
jerkin.tube((0, 0.01, 0.87), (0, 0.01, 0.905), 0.18, 0.178, "leather_dark", sides=8, squash=(1.0, 0.8))
# Collar: leather_dark, a low ring around the neck base (the neck itself stays bare)
jerkin.tube((0, 0.025, 1.44), (0, 0.025, 1.51), 0.085, 0.078, "leather_dark", sides=8)
# Front placket: leather_dark, a strip down the chest front (the face looks toward -Y)
jerkin.box((0, -0.155, 1.30), (0.05, 0.02, 0.30), "leather_dark")
# Belt: leather_dark around the waist, over the skirt top
jerkin.tube((0, 0.01, 1.00), (0, 0.01, 1.045), 0.182, 0.18, "leather_dark", sides=8, squash=(1.0, 0.8))
# Bronze buckle: small box on the front of the belt
jerkin.box((0, -0.152, 1.022), (0.04, 0.018, 0.032), "bronze")
# Rope laces: cross-lacing up the chest front, hugging the placket
for i in range(3):
    z = 1.20 + i * 0.085
    y = -0.168 - i * 0.004
    jerkin.box((0, y, z), (0.09, 0.012, 0.012), "rope", rot=(0, 0, 0.5))
    jerkin.box((0, y, z), (0.09, 0.012, 0.012), "rope", rot=(0, 0, -0.5))
# Bronze rivets: two small studs on the collar
for s in (-1, 1):
    jerkin.ball((s * 0.05, -0.062, 1.475), 0.011, "bronze", detail=0)

jerkin_obj = jerkin.object()
rig.skin(jerkin_obj, arm, bones=["spine_01", "spine_02", "spine_03", "neck_01",
                                 "clavicle_l", "clavicle_r", "pelvis", "thigh_l", "thigh_r"])
pieces = [jerkin_obj]

# --- Sleeves: one short leather sleeve per upper arm, covering the shoulder ball (body r 0.062
# at (±0.184, 0.055, 1.425)) and the arm (r 0.052 -> 0.045, bicep to 0.056), 1-3 cm out
for s, side in ((1, "l"), (-1, "r")):
    sleeve = hb.Part(f"armor_leather_jerkin_sleeve_{side}")
    # Shoulder cap: leather_dark, a rounded cap over the shoulder joint, 1-2 cm out
    sleeve.ball((s * 0.184, 0.055, 1.425), 0.078, "leather_dark", detail=1)
    # Sleeve: leather, from the shoulder cap down past the elbow (body elbow at x = ±0.466)
    sleeve.tube((s * 0.184, 0.055, 1.425), (s * 0.48, 0.0685, 1.425), 0.078, 0.062, "leather", sides=8)
    # Cuff: leather_dark, a band at the sleeve end, past the elbow
    sleeve.tube((s * 0.45, 0.067, 1.425), (s * 0.485, 0.0685, 1.425), 0.064, 0.058, "leather_dark", sides=8)
    sleeve_obj = sleeve.object()
    rig.skin(sleeve_obj, arm, bones=[f"clavicle_{side}", f"upperarm_{side}", f"lowerarm_{side}"])
    pieces.append(sleeve_obj)

print("triangles:", hb.triangles(pieces))
rig.export(out, pieces, arm)

# Preview with the placeholder body for scale (it is not exported)
rig.load_rig(keep_body=True)
qpreview.render(preview)  # Writes <preview>_0 (front), _1 (3/4), _2 (side)