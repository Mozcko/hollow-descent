"""armor_chain_hauberk - a chain mail hauberk (chest piece), skinned to the universal rig.

Chain set: mail as steel/iron tubes with a faceted look (sides 8), leather_dark straps, and the
cloth_blue tabard (hauberk only). Built over the human male body (chest tube r 0.155->0.19 squash
(1, 0.774), belly r 0.145->0.155, hips r 0.15->0.148 with underwear to 0.157, upper arm r
0.052->0.045 with a 0.062 shoulder ball at (+-0.184, 0.055, 1.425)), each part 1-3 cm out so the
body never pokes through. One mail body (torso + hip skirt) skinned to the torso and hips bones,
one sleeve per arm skinned to the upper arm bones; the tabard hangs from the belt over the skirt.

    blender -b --python assets-src/custom/armor_chain_hauberk.py -- OUT.glb PREVIEW.png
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

# --- Mail body: chest, belly and a long hip skirt, all 1-3 cm over the human male segments
hauberk = hb.Part("armor_chain_hauberk")

# Chest: steel mail over the chest tube (body r 0.155 -> 0.19, squash (1, 0.774))
hauberk.tube((0, 0.02, 1.22), (0, 0.03, 1.45), 0.175, 0.205, "steel", sides=8, squash=(1.0, 0.78))
# Belly: steel mail over the belly tube (body r 0.145 -> 0.155)
hauberk.tube((0, 0.01, 1.02), (0, 0.02, 1.22), 0.168, 0.178, "steel", sides=8, squash=(1.03, 0.97))
# Hip skirt: steel mail, the hauberk's longer curtain over the hips and underwear
# (body r 0.15 -> 0.148, underwear to 0.157); ends above the thighs so the legs stay free
hauberk.tube((0, 0.01, 0.84), (0, 0.01, 1.03), 0.182, 0.174, "steel", sides=8, squash=(1.0, 0.8))
# Hem band: iron mail, a denser edge at the bottom of the skirt
hauberk.tube((0, 0.01, 0.84), (0, 0.01, 0.875), 0.184, 0.182, "iron", sides=8, squash=(1.0, 0.8))
# Second hem band a little higher: the skirt reads as layered mail
hauberk.tube((0, 0.01, 0.90), (0, 0.01, 0.925), 0.180, 0.179, "iron", sides=8, squash=(1.0, 0.8))
# Collar: iron mail ring around the neck base (the neck itself stays bare)
hauberk.tube((0, 0.025, 1.44), (0, 0.025, 1.51), 0.085, 0.078, "iron", sides=8)
# Belt: leather_dark strap around the waist, over the skirt top
hauberk.tube((0, 0.01, 1.00), (0, 0.01, 1.045), 0.186, 0.184, "leather_dark", sides=8, squash=(1.0, 0.8))
# Buckle: a small iron stud on the front of the belt (the face looks toward -Y)
hauberk.box((0, -0.152, 1.022), (0.035, 0.018, 0.03), "iron")
# Tabard: cloth_blue, hangs from the chest over the belt and down the skirt front, pointed hem
hauberk.prism([(-0.09, 1.40), (0.09, 1.40), (0.09, 0.90), (0.0, 0.82), (-0.09, 0.90)],
              0.03, "cloth_blue", y=-0.145)
# Back panel: cloth_blue, the tabard continues over the back (the face looks toward -Y)
hauberk.prism([(-0.09, 1.40), (0.09, 1.40), (0.09, 0.90), (0.0, 0.82), (-0.09, 0.90)],
              0.03, "cloth_blue", y=0.155)
# Rivets: iron studs holding the tabard to the chest and back
for x in (-0.07, 0.07):
    for z in (1.36, 1.20, 1.04):
        hauberk.box((x, -0.163, z), (0.016, 0.012, 0.016), "iron")
        hauberk.box((x, 0.173, z), (0.016, 0.012, 0.016), "iron")

hauberk_obj = hauberk.object()
rig.skin(hauberk_obj, arm, bones=["spine_01", "spine_02", "spine_03", "neck_01",
                                  "clavicle_l", "clavicle_r", "pelvis", "thigh_l", "thigh_r"])
pieces = [hauberk_obj]

# --- Sleeves: one short mail sleeve per upper arm, covering the shoulder ball (body r 0.062
# at (+-0.184, 0.055, 1.425)) and the arm (r 0.052 -> 0.045, bicep to 0.056), 1-3 cm out
for s, side in ((1, "l"), (-1, "r")):
    sleeve = hb.Part(f"armor_chain_hauberk_sleeve_{side}")
    # Shoulder cap: iron mail, a rounded cap over the shoulder joint, 1-2 cm out
    sleeve.ball((s * 0.184, 0.055, 1.425), 0.078, "iron", detail=1)
    # Sleeve: steel mail, from the shoulder cap down past the elbow (body elbow at x = +-0.466)
    sleeve.tube((s * 0.184, 0.055, 1.425), (s * 0.48, 0.0685, 1.425), 0.078, 0.062, "steel", sides=8)
    # Cuff: leather_dark strap at the sleeve end, past the elbow
    sleeve.tube((s * 0.45, 0.067, 1.425), (s * 0.485, 0.0685, 1.425), 0.064, 0.058, "leather_dark", sides=8)
    sleeve_obj = sleeve.object()
    rig.skin(sleeve_obj, arm, bones=[f"clavicle_{side}", f"upperarm_{side}", f"lowerarm_{side}"])
    pieces.append(sleeve_obj)

print("triangles:", hb.triangles(pieces))
rig.export(out, pieces, arm)

# Preview with the placeholder body for scale (it is not exported)
rig.load_rig(keep_body=True)
qpreview.render(preview)  # Writes <preview>_0 (front), _1 (3/4), _2 (side)