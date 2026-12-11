"""Hollow Descent stylizer: turns any glTF model into the game's look (docs/ART_DIRECTION.md).

    blender -b --python tools/blender/stylize.py -- IN.gltf OUT.glb [--budget 4000] [--scale 1.0]
                                                     [--preview OUT.png] [--keep-smooth]

What it does, in order:
  1. Imports the model (meshes, skins and animations are kept).
  2. Reduces each mesh to the triangle budget (collapse decimation; skin weights survive).
  3. Recolours every face with the nearest swatch of the palette (tools/blender/palette.py): the face's original
     colour (texture at the face's UV centre x base colour factor, or vertex colour) picks a cell of palette.png,
     and all the face's UVs move to that cell's centre. One shared texture, flat colours, coherent everywhere.
  4. Shades flat (faceted), replaces all materials with the palette material.
  5. Exports binary glTF (+Y up, animations and skins included) and optionally renders a preview.
"""

import os
import sys

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import palette  # noqa: E402


def parse_args():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    opts = {"budget": 0, "scale": 1.0, "preview": None, "smooth": False}
    pos = []
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == "--budget":
            opts["budget"] = int(argv[i + 1]); i += 2
        elif a == "--scale":
            opts["scale"] = float(argv[i + 1]); i += 2
        elif a == "--preview":
            opts["preview"] = argv[i + 1]; i += 2
        elif a == "--keep-smooth":
            opts["smooth"] = True; i += 1
        else:
            pos.append(a); i += 1
    if len(pos) != 2:
        sys.exit("usage: stylize.py -- IN OUT.glb [--budget N] [--scale S] [--preview PNG] [--keep-smooth]")
    opts["input"], opts["output"] = pos
    return opts


def palette_image():
    img = bpy.data.images.new("hd_palette", palette.SIZE, palette.SIZE, alpha=False)
    px = np.zeros((palette.SIZE, palette.SIZE, 4), dtype=np.float32)
    for i, (_, (r, g, b)) in enumerate(palette.SWATCHES):
        col, row = i % palette.GRID, i // palette.GRID
        y0 = palette.SIZE - (row + 1) * palette.CELL  # Blender rows go bottom-up
        px[y0:y0 + palette.CELL, col * palette.CELL:(col + 1) * palette.CELL] = (r / 255, g / 255, b / 255, 1.0)
    img.pixels.foreach_set(px.ravel())
    img.pack()
    return img


def palette_material(img):
    mat = bpy.data.materials.new("hd_palette")
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    bsdf = nodes.get("Principled BSDF")
    bsdf.inputs["Roughness"].default_value = 1.0
    bsdf.inputs["Metallic"].default_value = 0.0
    tex = nodes.new("ShaderNodeTexImage")
    tex.image = img
    tex.interpolation = "Closest"
    mat.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    return mat


class ColourSource:
    """The original colour of a material: base colour texture x factor (sRGB 0-255)."""

    def __init__(self, mat):
        self.pixels = None
        self.factor = (1.0, 1.0, 1.0)
        if mat is None or not mat.use_nodes:
            return
        bsdf = next((n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
        if bsdf is None:
            return
        base = bsdf.inputs["Base Color"]
        if not base.is_linked:
            self.factor = tuple(base.default_value[:3])
            return
        # Walk back to the image (the glTF importer may put a multiply node in between)
        node = base.links[0].from_node
        for _ in range(4):
            if node.type == "TEX_IMAGE":
                break
            linked = [i for i in node.inputs if i.is_linked]
            unlinked = [i for i in node.inputs if not i.is_linked and i.type == "RGBA"]
            if unlinked:
                self.factor = tuple(unlinked[0].default_value[:3])
            if not linked:
                break
            node = linked[0].links[0].from_node
        if node.type == "TEX_IMAGE" and node.image is not None:
            img = node.image
            w, h = img.size
            if w and h:
                arr = np.empty(w * h * 4, dtype=np.float32)
                img.pixels.foreach_get(arr)
                self.pixels = arr.reshape(h, w, 4)

    def sample(self, u, v):
        def lin_to_srgb(c):
            c = min(max(c, 0.0), 1.0)
            return c * 12.92 if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055
        f = [lin_to_srgb(c) for c in self.factor]
        if self.pixels is None:
            return tuple(255.0 * c for c in f)
        h, w, _ = self.pixels.shape
        x = int((u % 1.0) * w) % w
        y = int((v % 1.0) * h) % h
        p = self.pixels[y, x]
        return tuple(255.0 * p[i] * f[i] for i in range(3))


def stylize_mesh(obj, budget, mat, keep_smooth):
    me = obj.data
    # 1. Decimate to the budget
    me.calc_loop_triangles()
    tris = len(me.loop_triangles)
    if budget and tris > budget:
        mod = obj.modifiers.new("hd_decimate", "DECIMATE")
        mod.ratio = budget / tris
        mod.use_collapse_triangulate = True
        bpy.context.view_layer.objects.active = obj
        # Apply above any armature modifier so the skin weights are kept on the reduced mesh
        while obj.modifiers[0] != mod:
            bpy.ops.object.modifier_move_up(modifier=mod.name)
        bpy.ops.object.modifier_apply(modifier=mod.name)
    # 2. Recolour faces to palette cells
    sources = [ColourSource(s.material) for s in obj.material_slots] or [ColourSource(None)]
    if not me.uv_layers:
        me.uv_layers.new(name="UVMap")
    uv = me.uv_layers.active.data
    colours = me.color_attributes.active_color if me.color_attributes else None
    used = {}
    for poly in me.polygons:
        src = sources[min(poly.material_index, len(sources) - 1)]
        us = [uv[li].uv[0] for li in poly.loop_indices]
        vs = [uv[li].uv[1] for li in poly.loop_indices]
        rgb = src.sample(sum(us) / len(us), sum(vs) / len(vs))
        if colours is not None and colours.domain == "CORNER" and src.pixels is None:
            c = [0.0, 0.0, 0.0]
            for li in poly.loop_indices:
                for k in range(3):
                    c[k] += colours.data[li].color_srgb[k]
            rgb = tuple(255.0 * x / len(poly.loop_indices) for x in c)
        cell = palette.nearest_srgb(*rgb)
        used[cell] = used.get(cell, 0) + 1
        cu, cv = palette.cell_uv(cell)
        for li in poly.loop_indices:
            uv[li].uv = (cu, cv)
        poly.use_smooth = keep_smooth
    # 3. One material
    me.materials.clear()
    me.materials.append(mat)
    for poly in me.polygons:
        poly.material_index = 0
    me.calc_loop_triangles()
    return len(me.loop_triangles), used


def preview(path):
    scn = bpy.context.scene
    scn.render.engine = "CYCLES"
    scn.cycles.samples = 24
    scn.cycles.use_denoising = False
    scn.cycles.device = "CPU"
    scn.render.resolution_x, scn.render.resolution_y = 480, 480
    world = bpy.data.worlds.new("hd_world")
    world.color = (0.35, 0.35, 0.4)
    scn.world = world
    sun = bpy.data.objects.new("hd_sun", bpy.data.lights.new("hd_sun", "SUN"))
    scn.collection.objects.link(sun)
    sun.rotation_euler = (0.9, 0.2, 0.7)
    sun.data.energy = 3.5
    # Frame the meshes from the front-right (models face -Y in Blender = +Z in glTF)
    pts = []
    for o in scn.objects:
        if o.type == "MESH" and len(o.data.vertices) > 40:
            pts += [o.matrix_world @ v.co for v in o.data.vertices]
    lo = np.min(np.array(pts), axis=0)
    hi = np.max(np.array(pts), axis=0)
    centre = (lo + hi) / 2
    radius = float(np.linalg.norm(hi - lo)) / 2 + 1e-3
    cam = bpy.data.objects.new("hd_cam", bpy.data.cameras.new("hd_cam"))
    scn.collection.objects.link(cam)
    scn.camera = cam
    cam.data.lens = 50
    d = radius * 2.2
    cam.location = (centre[0] + d * 0.55, centre[1] - d * 0.8, centre[2] + d * 0.35)
    direction = np.array(centre) - np.array(cam.location)
    from mathutils import Vector
    cam.rotation_euler = Vector(direction.tolist()).to_track_quat("-Z", "Y").to_euler()
    scn.render.filepath = path
    bpy.ops.render.render(write_still=True)


def main():
    o = parse_args()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    if o["input"].lower().endswith((".gltf", ".glb")):
        bpy.ops.import_scene.gltf(filepath=o["input"])
    elif o["input"].lower().endswith(".fbx"):
        bpy.ops.import_scene.fbx(filepath=o["input"])
    else:
        bpy.ops.wm.obj_import(filepath=o["input"])
    mat = palette_material(palette_image())
    meshes = [ob for ob in bpy.context.scene.objects if ob.type == "MESH"]
    total = sum(len(ob.data.polygons) for ob in meshes) or 1
    report = []
    for ob in meshes:
        share = o["budget"] * len(ob.data.polygons) / total if o["budget"] else 0
        tris, used = stylize_mesh(ob, int(share), mat, o["smooth"])
        report.append((ob.name, tris, len(used)))
    if o["scale"] != 1.0:
        for ob in bpy.context.scene.objects:
            if ob.parent is None:
                ob.scale = tuple(s * o["scale"] for s in ob.scale)
    os.makedirs(os.path.dirname(os.path.abspath(o["output"])), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=o["output"], export_format="GLB", export_apply=True, export_yup=True)
    for name, tris, cells in report:
        print(f"[stylize] {name}: {tris} tris, {cells} palette colours")
    print(f"[stylize] wrote {o['output']}")
    if o["preview"]:
        preview(o["preview"])


main()
