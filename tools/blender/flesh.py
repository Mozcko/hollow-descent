"""flesh - bodies sculpted as one volume, for creatures.

Rough closed shapes (tubes for limbs and muscles, balls for masses) are joined into a single skin: a voxel remesh
melts them together, smoothing rounds the seams, and a decimation brings back the large flat facets of the game's
style. Hips, shoulders and necks come out whole, which separate tubes can't do.

    f = flesh.Flesh("body")
    f.limb([((0.08, 0, 0.9), 0.09), ((0.08, 0, 0.5), 0.05)], "skin_dead", mirror=True)
    f.ball((0, 0.05, 1.3), 0.2, "skin_dead", scale=(1, 0.7, 1))
    ob = f.sculpt(triangles=2400, shade=lambda p, n, colour: "ash" if n.z < -0.4 else None)

Each facet takes the colour of the nearest rough shape; `shade` can change it by place and direction.
"""
import math

import bmesh
import bpy
import hd_build as hb
import palette
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree


class Flesh:
    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()
        self.colours = []  # By face, in order

    def _done(self, colour):
        self.bm.faces.ensure_lookup_table()
        self.colours += [colour] * (len(self.bm.faces) - len(self.colours))

    def ball(self, centre, radius, colour, scale=(1.0, 1.0, 1.0), rot=(0.0, 0.0, 0.0), mirror=False):
        """An ellipsoid; mirror = also at -x."""
        for s in (1, -1) if mirror else (1,):
            m = (Matrix.Translation((centre[0] * s, centre[1], centre[2]))
                 @ hb._euler((rot[0], rot[1] * s, rot[2] * s)).to_matrix().to_4x4()
                 @ Matrix.Diagonal(Vector(scale)).to_4x4())
            bmesh.ops.create_icosphere(self.bm, subdivisions=2, radius=radius, matrix=m)
        self._done(colour)

    def box(self, centre, size, colour, rot=(0.0, 0.0, 0.0), mirror=False):
        for s in (1, -1) if mirror else (1,):
            m = (Matrix.Translation((centre[0] * s, centre[1], centre[2]))
                 @ hb._euler((rot[0], rot[1] * s, rot[2] * s)).to_matrix().to_4x4()
                 @ Matrix.Diagonal(Vector(size)).to_4x4())
            bmesh.ops.create_cube(self.bm, size=1.0, matrix=m)
        self._done(colour)

    def limb(self, points, colour, mirror=False, sides=10):
        """A closed tube through (centre, radius or (radius across, radius up/along)) with rounded ends."""
        for s in (1, -1) if mirror else (1,):
            path = [(Vector((p[0] * s, p[1], p[2])), r if isinstance(r, tuple) else (r, r)) for p, r in points]
            rings = []
            for i, (p, (ru, rw)) in enumerate(path):
                axis = (path[min(i + 1, len(path) - 1)][0] - path[max(i - 1, 0)][0]).normalized()
                ref = Vector((0, 0, 1)) if abs(axis.z) < 0.9 else Vector((0, 1, 0))
                u = axis.cross(ref).normalized()
                w = axis.cross(u).normalized()
                rings.append([self.bm.verts.new(p + u * (math.cos(t) * ru) + w * (math.sin(t) * rw))
                              for t in (2 * math.pi * (k + 0.5) / sides for k in range(sides))])
            for a, b in zip(rings, rings[1:]):
                for i in range(sides):
                    self.bm.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]))
            self.bm.faces.new(list(reversed(rings[0])))
            self.bm.faces.new(rings[-1])
        self._done(colour)

    def sculpt(self, triangles, voxel=0.012, smooth=4, shade=None, symmetric=True):
        """The finished object: one skin of about that many triangles, painted from the palette."""
        bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces)
        tree = BVHTree.FromBMesh(self.bm)
        me = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(me)
        self.bm.free()
        ob = bpy.data.objects.new(self.name, me)
        bpy.context.scene.collection.objects.link(ob)
        remesh = ob.modifiers.new("remesh", "REMESH")
        remesh.mode, remesh.voxel_size = "VOXEL", voxel
        if smooth:
            soft = ob.modifiers.new("smooth", "SMOOTH")
            soft.factor, soft.iterations = 0.5, smooth
        dense = self._count(ob)
        thin = ob.modifiers.new("thin", "DECIMATE")
        thin.ratio = min(1.0, triangles / max(dense, 1))
        thin.use_symmetry, thin.symmetry_axis = symmetric, "X"
        done = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        ob.modifiers.clear()
        ob.data = done
        bpy.data.meshes.remove(me)

        done.materials.clear()
        done.materials.append(hb.material())
        uv = done.uv_layers.new(name="UVMap") if not done.uv_layers else done.uv_layers[0]
        for poly in done.polygons:
            poly.use_smooth = False
            poly.material_index = 0
            face = tree.find_nearest(poly.center)[2]
            colour = self.colours[face]
            if shade:
                colour = shade(poly.center, poly.normal, colour) or colour
            at = palette.cell_uv(palette.index_of(colour))
            for loop in poly.loop_indices:
                uv.data[loop].uv = at
        return ob

    @staticmethod
    def _count(ob):
        mesh = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
        mesh.calc_loop_triangles()
        return len(mesh.loop_triangles)
