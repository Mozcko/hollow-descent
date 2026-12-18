"""armor_plate_cuirass - a plate cuirass (chest piece), skinned to the universal rig.

Plate set: steel plates over iron joints, steel_light edges, gold rivets; the heaviest silhouette
(big pauldrons). Built over the human male body (chest tube r 0.155->0.19 squash (1, 0.774), belly
r 0.145->0.155, hips r 0.15->0.148 with underwear to 0.157, upper arm r 0.052->0.045 with a 0.062
shoulder ball at (+-0.184, 0.055, 1.425)), each part 1-3 cm out so the body never pokes through.
One plate body (breastplate, plackart, fauld skirt) skinned to the torso and hips bones, one pauldron
per arm (big steel cap + upper-arm plate) skinned to the clavicle and upper arm bones.

    blender -b --python assets-src/custom/armor_plate_cuirass.py -- OUT.glb PREVIEW.png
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

# --- Plate body: breastplate, plackart and a fauld skirt, 1-3 cm over the human male segments
cuirass = hb.Part("armor_plate_cuirass")

# Breastplate: steel, over the chest tube (body r 0.155 -> 0.19, squash (1, 0.774))
cuirass.tube((0, 0.02, 1.22), (0, 0.03, 1.45), 0.18, 0.21, "steel", sides=8, squash=(1.0, 0.78))
# Plackart: steel, the lower plate over the belly (body r 0.145 -> 0.155)
cuirass.tube((0, 0.01, 1.02), (0, 0.02, 1.22), 0.172, 0.182, "steel", sides=8, squash=(1.03, 0.97))
# Fauld skirt: steel, the plate curtain over the hips and underwear
# (body r 0.15 -> 0.148, underwear to 0.157); ends above the thighs so the legs stay free
cuirass.tube((0, 0.01, 0.86), (0, 0.01, 1.03), 0.195, 0.182, "steel", sides=8, squash=(1.0, 0.9))
# Fauld lame: iron joint, a denser band at the bottom of the skirt
cuirass.tube((0, 0.01, 0.84), (0, 0.01, 0.885), 0.198, 0.195, "iron", sides=8, squash=(1.0, 0.9))
# Neck guard (gorget): iron joint, a ring around the neck base (the neck itself stays bare)
cuirass.tube((0, 0.025, 1.44), (0, 0.025, 1.51), 0.09, 0.082, "iron", sides=8)
# Edge bands: steel_light, sitting proud of the plates (neckline, waist, hem)
cuirass.tube((0, 0.028, 1.435), (0, 0.028, 1.465), 0.212, 0.208, "steel_light", sides=8, squash=(1.0, 0.78))
cuirass.tube((0, 0.01, 1.0), (0, 0.01, 1.03), 0.19, 0.188, "steel_light", sides=8, squash=(1.0, 0.9))
cuirass.tube((0, 0.01, 0.84), (0, 0.01, 0.865), 0.2, 0.198, "steel_light", sides=8, squash=(1.0, 0.9))
# Gold rivets: small balls half-sunk into the flat front faces of the plates. An 8-sided tube has
# its flat front face at y = centre - 0.924 * r * squash_y, spanning x = +-0.383 * r * squash_x
for x in (-0.05, 0.05):
    cuirass.ball((x, -0.12, 1.4), 0.012, "gold", detail=0)  # Breastplate, front face
    cuirass.ball((x, -0.112, 1.28), 0.012, "gold", detail=0)  # Breastplate, front face
for x in (-0.045, 0.045):
    cuirass.ball((x, -0.146, 1.12), 0.012, "gold", detail=0)  # Plackart, front face
for x in (-0.045, 0.0, 0.045):
    cuirass.ball((x, -0.15, 0.95), 0.012, "gold", detail=0)  # Fauld, front face

cuirass_obj = cuirass.object()
rig.skin(cuirass_obj, arm, bones=["spine_01", "spine_02", "spine_03", "neck_01",
                                  "clavicle_l", "clavicle_r", "pelvis", "thigh_l", "thigh_r"])
pieces = [cuirass_obj]

# --- Pauldrons: one big steel cap + upper-arm plate per side (the plate set's heavy silhouette),
# covering the shoulder ball (body r 0.062 at (+-0.184, 0.055, 1.425)) and the upper arm
# (r 0.052 -> 0.045), 1-3 cm out, stopping above the elbow (elbow at x = +-0.466)
for s, side in ((1, "l"), (-1, "r")):
    pauldron = hb.Part(f"armor_plate_cuirass_pauldron_{side}")
    # Cap: steel, a big rounded cap over the shoulder joint, proud of the chest plate
    # (the heaviest silhouette; the chest tube reaches x = 0.21, so the cap must clear it)
    pauldron.ball((s * 0.184, 0.055, 1.425), 0.13, "steel", detail=1)
    # Cap rim: steel_light, an edge band around the top of the cap
    pauldron.tube((s * 0.184, 0.055, 1.47), (s * 0.184, 0.055, 1.50), 0.105, 0.095, "steel_light", sides=8)
    # Upper-arm plate: steel, from the cap down past the bicep, narrower than the cap
    pauldron.tube((s * 0.184, 0.055, 1.425), (s * 0.44, 0.066, 1.425), 0.085, 0.07, "steel", sides=8)
    # Edge band: steel_light, a rim at the plate end
    pauldron.tube((s * 0.41, 0.0645, 1.425), (s * 0.445, 0.066, 1.425), 0.073, 0.069, "steel_light", sides=8)
    # Gold rivet: stud on the top of the cap
    pauldron.ball((s * 0.184, 0.055, 1.55), 0.012, "gold", detail=0)
    pauldron_obj = pauldron.object()
    rig.skin(pauldron_obj, arm, bones=[f"clavicle_{side}", f"upperarm_{side}"])
    pieces.append(pauldron_obj)

print("triangles:", hb.triangles(pieces))
rig.export(out, pieces, arm)

# Preview with the placeholder body for scale (it is not exported)
rig.load_rig(keep_body=True)
qpreview.render(preview)  # Writes <preview>_0 (front), _1 (3/4), _2 (side)