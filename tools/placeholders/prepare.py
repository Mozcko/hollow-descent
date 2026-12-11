"""Prepares the Quaternius placeholder models for the game (run inside Blender, which does the image resizing):

    blender -b --python tools/placeholders/prepare.py

For each model listed in MODELS: keeps meshes, skins and animations exactly as they are, drops every texture except
the base colour (normal / ORM / roughness maps are not used by the engine), scales base colour images down to
TEXTURE_SIZE, strips unused buffer data, and writes assets/placeholder/<name>.gltf + .bin + shared .png files.
These models are temporary (docs/ART_DIRECTION.md): our own models replace them.
"""

import hashlib
import json
import os
import struct

import bpy

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SRC = os.path.join(ROOT, "assets-src", "quaternius")
OUT = os.path.join(ROOT, "assets", "placeholder")
TEXTURE_SIZE = 1024

RACES = "races/Exports/GLB (Godot-Unreal)"
BEAST = "bestiary/Exports/GLB (Godot-Unreal)"
BASE = "base/Base Characters/Godot - UE"
HAIR = "base/Hairstyles/Rigged to Head Bone/glTF (Godot -Unreal)"
PARTS = "outfits/Exports/glTF (Godot-Unreal)/Modular Parts"
PROPS = "props/Exports/glTF"

MODELS = {
    # Bodies (races)
    "body_human_male": f"{BASE}/Superhero_Male_FullBody.gltf",
    "body_human_female": f"{BASE}/Superhero_Female_FullBody.gltf",
    "body_elf_male": f"{RACES}/Elf_Male.glb",
    "body_elf_female": f"{RACES}/Elf_Female.glb",
    "body_orc_male": f"{RACES}/Orc_Male.glb",
    "body_orc_female": f"{RACES}/Orc_Female.glb",
    # Monsters
    "beast_imp": f"{BEAST}/Imp.glb",
    "beast_puglin": f"{BEAST}/Puglin.glb",
    # Hair (skinned to the head)
    "hair_long": f"{HAIR}/Hair_Long.gltf",
    "hair_buzzed": f"{HAIR}/Hair_Buzzed.gltf",
    "hair_beard": f"{HAIR}/Hair_Beard.gltf",
    # Props
    "prop_chest": f"{PROPS}/Chest_Wood.gltf",
    "prop_barrel": f"{PROPS}/Barrel.gltf",
    "prop_crate": f"{PROPS}/Crate_Wooden.gltf",
    "prop_crate_metal": f"{PROPS}/Crate_Metal.gltf",
    "prop_coin_pile": f"{PROPS}/Coin_Pile.gltf",
    "prop_candles": f"{PROPS}/CandleStick_Triple.gltf",
    "prop_weapon_stand": f"{PROPS}/WeaponStand.gltf",
    "prop_cauldron": f"{PROPS}/Cauldron.gltf",
    "prop_anvil": f"{PROPS}/Anvil.gltf",
    "prop_potion": f"{PROPS}/Potion_1.gltf",
    "prop_scroll": f"{PROPS}/Scroll_1.gltf",
    "prop_vase": f"{PROPS}/Vase_2.gltf",
    "prop_vase_rubble": f"{PROPS}/Vase_Rubble_Medium.gltf",
    "prop_bookcase": f"{PROPS}/Bookcase_2.gltf",
    "prop_table": f"{PROPS}/Table_Large.gltf",
    "prop_cage": f"{PROPS}/Cage_Small.gltf",
    "prop_chain": f"{PROPS}/Chain_Coil.gltf",
    "prop_banner": f"{PROPS}/Banner_1.gltf",
    "wpn_sword_bronze": f"{PROPS}/Sword_Bronze.gltf",
    "wpn_axe_bronze": f"{PROPS}/Axe_Bronze.gltf",
    "wpn_shield_wooden": f"{PROPS}/Shield_Wooden.gltf",
}
# Outfit parts, male and female
for sex in ("Male", "Female"):
    for f in sorted(os.listdir(os.path.join(SRC, PARTS))):
        if f.startswith(sex + "_") and f.endswith(".gltf"):
            MODELS["outfit_" + f[:-5].lower()] = f"{PARTS}/{f}"


def read_document(path):
    """(json, [buffer bytes]) for .gltf (external .bin) or .glb"""
    with open(path, "rb") as fh:
        data = fh.read()
    if data[:4] == b"glTF":
        length = struct.unpack("<I", data[12:16])[0]
        doc = json.loads(data[20:20 + length])
        rest = data[20 + length:]
        buffers = [rest[8:8 + struct.unpack("<I", rest[0:4])[0]]] if rest else []
        return doc, buffers
    doc = json.loads(data)
    base = os.path.dirname(path)
    buffers = []
    for b in doc.get("buffers", []):
        with open(os.path.join(base, b["uri"]), "rb") as fh:
            buffers.append(fh.read())
    return doc, buffers


def view_bytes(doc, buffers, index):
    v = doc["bufferViews"][index]
    start = v.get("byteOffset", 0)
    return buffers[v["buffer"]][start:start + v["byteLength"]]


_written = {}


def write_texture(raw, hint):
    """Scales an encoded image down (Blender) and writes it once (shared by content hash). Returns its file name."""
    digest = hashlib.sha1(raw).hexdigest()[:12]
    if digest in _written:
        return _written[digest]
    tmp = os.path.join(OUT, f"_tmp_{digest}.png")
    with open(tmp, "wb") as fh:
        fh.write(raw)
    img = bpy.data.images.load(tmp)
    w, h = img.size
    scale = min(1.0, TEXTURE_SIZE / max(w, h))
    if scale < 1.0:
        img.scale(max(1, int(w * scale)), max(1, int(h * scale)))
    name = f"tex_{hint}_{digest}.png"
    img.filepath_raw = os.path.join(OUT, name)
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)
    os.remove(tmp)
    _written[digest] = name
    return name


def prepare(name, rel, out_dir=None, animations_only=False):
    src = os.path.join(SRC, rel)
    doc, buffers = read_document(src)
    out_dir = out_dir or OUT
    if animations_only:
        # Keep the skeleton and the clips, drop the mannequin's mesh and materials
        for node in doc["nodes"]:
            node.pop("mesh", None)
            node.pop("skin", None)
        for key in ("meshes", "materials", "images", "textures", "samplers"):
            doc.pop(key, None)
    # 1. Base colour textures only
    used_textures = []
    for mat in doc.get("materials", []):
        for key in ("normalTexture", "occlusionTexture", "emissiveTexture"):
            mat.pop(key, None)
        pbr = mat.setdefault("pbrMetallicRoughness", {})
        pbr.pop("metallicRoughnessTexture", None)
        if "baseColorTexture" in pbr:
            used_textures.append(pbr["baseColorTexture"]["index"])
    texture_map, images, textures = {}, [], []
    image_map = {}
    for t in used_textures:
        if t in texture_map:
            continue
        tex = doc["textures"][t]
        src_image = tex.get("source")
        if src_image is None:
            continue
        if src_image not in image_map:
            image = doc["images"][src_image]
            if "bufferView" in image:
                raw = view_bytes(doc, buffers, image["bufferView"])
            else:
                with open(os.path.join(os.path.dirname(src), image["uri"]), "rb") as fh:
                    raw = fh.read()
            image_map[src_image] = len(images)
            images.append({"uri": write_texture(raw, name.split("_")[0])})
        texture_map[t] = len(textures)
        textures.append({"source": image_map[src_image], **({"sampler": tex["sampler"]} if "sampler" in tex else {})})
    for mat in doc.get("materials", []):
        pbr = mat.get("pbrMetallicRoughness", {})
        if "baseColorTexture" in pbr:
            pbr["baseColorTexture"] = {"index": texture_map[pbr["baseColorTexture"]["index"]]}
    doc["images"], doc["textures"] = images, textures
    if not images:
        doc.pop("images"), doc.pop("textures")
    # 2. Keep only the buffer views the accessors use, packed into one new .bin
    used_views = sorted({a["bufferView"] for a in doc.get("accessors", []) if "bufferView" in a} |
                        {a["sparse"][k]["bufferView"] for a in doc.get("accessors", []) if "sparse" in a
                         for k in ("indices", "values")})
    out_bin, view_map, views = bytearray(), {}, []
    for i in used_views:
        while len(out_bin) % 4:
            out_bin.append(0)
        v = dict(doc["bufferViews"][i])
        raw = view_bytes(doc, buffers, i)
        v["buffer"], v["byteOffset"] = 0, len(out_bin)
        out_bin += raw
        view_map[i] = len(views)
        views.append(v)
    for a in doc.get("accessors", []):
        if "bufferView" in a:
            a["bufferView"] = view_map[a["bufferView"]]
        if "sparse" in a:
            for k in ("indices", "values"):
                a["sparse"][k]["bufferView"] = view_map[a["sparse"][k]["bufferView"]]
    doc["bufferViews"] = views
    doc["buffers"] = [{"uri": f"{name}.bin", "byteLength": len(out_bin)}]
    with open(os.path.join(out_dir, f"{name}.bin"), "wb") as fh:
        fh.write(out_bin)
    with open(os.path.join(out_dir, f"{name}.gltf"), "w") as fh:
        json.dump(doc, fh, separators=(",", ":"))
    print(f"[placeholder] {name}: {len(out_bin) // 1024} KiB, {len(images)} texture(s)")


os.makedirs(OUT, exist_ok=True)
for model_name, path in MODELS.items():
    prepare(model_name, path)
# The animation libraries (kept after the placeholders go: every humanoid uses this skeleton)
ANIM = os.path.join(ROOT, "assets", "anim")
os.makedirs(ANIM, exist_ok=True)
prepare("ual1", "ual1/Unreal-Godot/UAL1_Standard.glb", ANIM, animations_only=True)
prepare("ual2", "ual2/Unreal-Godot/UAL2_Standard.glb", ANIM, animations_only=True)
with open(os.path.join(OUT, "README.md"), "w") as fh:
    fh.write("# assets/placeholder\n\nTemporary Quaternius models (CC0), prepared by `tools/placeholders/prepare.py` "
             "(base colour only, textures at most 1024 px). Our own models replace them; don't edit by hand.\n")
