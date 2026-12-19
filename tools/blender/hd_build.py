"""Building blocks for modelling Hollow Descent assets from scratch in Blender (headless or through MCP).

Low-poly primitives coloured with palette swatches (tools/blender/palette.py): every face gets the UV of its swatch
cell, so one shared texture colours the whole game. Units are metres, Z up, the model faces -Y.
"""

import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import palette  # noqa: E402

_material = None


def reset():
    global _material
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _material = None


def material():
    """The palette material (created once per file)."""
    global _material
    if _material is not None:
        return _material
    img = bpy.data.images.new("hd_palette", palette.SIZE, palette.SIZE, alpha=False)
    px = np.zeros((palette.SIZE, palette.SIZE, 4), dtype=np.float32)
    for i, (_, (r, g, b)) in enumerate(palette.SWATCHES):
        col, row = i % palette.GRID, i // palette.GRID
        y0 = palette.SIZE - (row + 1) * palette.CELL
        px[y0:y0 + palette.CELL, col * palette.CELL:(col + 1) * palette.CELL] = (r / 255, g / 255, b / 255, 1.0)
    img.pixels.foreach_set(px.ravel())
    img.pack()
    mat = bpy.data.materials.new("hd_palette")
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Roughness"].default_value = 1.0
    tex = mat.node_tree.nodes.new("ShaderNodeTexImage")
    tex.image = img
    tex.interpolation = "Closest"
    mat.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    _material = mat
    return mat


class Part:
    """A bmesh being built; each added shape takes one palette colour."""

    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")

    def _paint(self, faces, colour):
        u, v = palette.cell_uv(palette.index_of(colour))
        for f in faces:
            for loop in f.loops:
                loop[self.uv].uv = (u, v)

    def tube(self, a, b, ra, rb, colour, sides=6, squash=(1.0, 1.0), caps=True, twist=0.0):
        """A tapered prism from point a (radius ra) to b (radius rb); squash scales the section (x, y)."""
        a, b = Vector(a), Vector(b)
        delta = b - a
        if delta.length < 1e-6:
            return []
        axis = delta.normalized()
        ref = Vector((0, 0, 1)) if abs(axis.z) < 0.9 else Vector((1, 0, 0))
        u = axis.cross(ref).normalized()
        w = axis.cross(u).normalized()
        if abs(axis.z) >= 0.9:  # Vertical: keep the section aligned with the world's x (width) and y (depth)
            u, w = Vector((1, 0, 0)), Vector((0, 1, 0))
        rings = []
        for centre, r in ((a, ra), (b, rb)):
            ring = []
            for i in range(sides):
                t = 2 * np.pi * (i + 0.5) / sides + twist
                p = centre + u * (np.cos(t) * r * squash[0]) + w * (np.sin(t) * r * squash[1])
                ring.append(self.bm.verts.new(p))
            rings.append(ring)
        faces = []
        for i in range(sides):
            j = (i + 1) % sides
            faces.append(self.bm.faces.new((rings[0][i], rings[0][j], rings[1][j], rings[1][i])))
        if caps:
            faces.append(self.bm.faces.new(list(reversed(rings[0]))))
            faces.append(self.bm.faces.new(rings[1]))
        self._paint(faces, colour)
        return faces

    def box(self, centre, size, colour, rot=(0.0, 0.0, 0.0), taper=1.0):
        """An axis box (optionally rotated, top face scaled by taper)."""
        res = bmesh.ops.create_cube(self.bm, size=1.0)
        verts = res["verts"]
        for v in verts:
            if v.co.z > 0:
                v.co.x *= taper
                v.co.y *= taper
        m = (Matrix.Translation(centre) @ _euler(rot).to_matrix().to_4x4() @
             Matrix.Diagonal(Vector(size)).to_4x4())
        bmesh.ops.transform(self.bm, matrix=m, verts=verts)
        self._paint({f for v in verts for f in v.link_faces}, colour)

    def ball(self, centre, radius, colour, scale=(1.0, 1.0, 1.0), detail=1):
        res = bmesh.ops.create_icosphere(self.bm, subdivisions=detail, radius=radius)
        verts = res["verts"]
        m = Matrix.Translation(centre) @ Matrix.Diagonal(Vector(scale)).to_4x4()
        bmesh.ops.transform(self.bm, matrix=m, verts=verts)
        self._paint({f for v in verts for f in v.link_faces}, colour)

    def prism(self, points, depth, colour, y=0.0):
        """A flat outline (x, z points, counter-clockwise seen from the front) extruded along y."""
        front = [self.bm.verts.new((x, y - depth / 2, z)) for x, z in points]
        back = [self.bm.verts.new((x, y + depth / 2, z)) for x, z in points]
        faces = [self.bm.faces.new(front), self.bm.faces.new(list(reversed(back)))]
        n = len(points)
        for i in range(n):
            j = (i + 1) % n
            faces.append(self.bm.faces.new((front[j], front[i], back[i], back[j])))
        self._paint(faces, colour)
        return front + back

    def object(self, collection=None):
        bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces)
        me = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(me)
        self.bm.free()
        for p in me.polygons:
            p.use_smooth = False
        me.materials.append(material())
        ob = bpy.data.objects.new(self.name, me)
        (collection or bpy.context.scene.collection).objects.link(ob)
        return ob


def _euler(rot):
    from mathutils import Euler
    return Euler(rot)


def triangles(objects):
    total = 0
    for ob in objects:
        ob.data.calc_loop_triangles()
        total += len(ob.data.loop_triangles)
    return total


def export_glb(path, objects=None):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    if objects is not None:
        for o in bpy.context.scene.objects:
            o.select_set(False)
        for o in objects:
            o.select_set(True)
        if objects:
            bpy.context.view_layer.objects.active = objects[0]
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_yup=True,
                                  use_selection=True, export_apply=True)
    else:
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_yup=True, export_apply=True)


def preview(path, views=((0.55, -0.8), (-0.9, -0.35)), size=(720, 480)):
    """Renders the scene from the front-right and front-left (side by side in one image via two cameras)."""
    scn = bpy.context.scene
    scn.render.engine = "CYCLES"
    scn.cycles.samples = 24
    scn.cycles.use_denoising = False
    scn.render.resolution_x, scn.render.resolution_y = size
    world = bpy.data.worlds.new("hd_world")
    world.color = (0.32, 0.32, 0.36)
    scn.world = world
    sun = bpy.data.objects.new("hd_sun", bpy.data.lights.new("hd_sun", "SUN"))
    scn.collection.objects.link(sun)
    sun.rotation_euler = (0.85, 0.15, 0.5)
    sun.data.energy = 3.5
    pts = [o.matrix_world @ v.co for o in scn.objects if o.type == "MESH" for v in o.data.vertices]
    lo, hi = np.min(np.array(pts), axis=0), np.max(np.array(pts), axis=0)
    centre = Vector(((lo + hi) / 2).tolist())
    radius = float(np.linalg.norm(hi - lo)) / 2
    cam = bpy.data.objects.new("hd_cam", bpy.data.cameras.new("hd_cam"))
    scn.collection.objects.link(cam)
    scn.camera = cam
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = radius * 2.3
    out = []
    base, ext = os.path.splitext(path)
    for i, (dx, dy) in enumerate(views):
        cam.location = centre + Vector((dx, dy, 0.25)).normalized() * radius * 4
        cam.rotation_euler = (centre - cam.location).to_track_quat("-Z", "Y").to_euler()
        scn.render.filepath = f"{base}_{i}{ext}"
        bpy.ops.render.render(write_still=True)
        out.append(scn.render.filepath)
    return out
