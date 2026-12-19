"""Preview renders that always frame the whole model: NAME_0 front, NAME_1 front-right 3/4, NAME_2 left side.

    import qpreview
    qpreview.render(PREVIEW_PNG)            # after building (and exporting) the model

Look at all three images and compare them with the brief.
"""
import os

import bpy
import numpy as np
from mathutils import Vector

VIEWS = ((0.0, -1.0), (0.7, -0.7), (1.0, 0.0))  # Directions from the model to the camera (x, y), z added


def render(path, size=(640, 640)):
    scn = bpy.context.scene
    scn.render.engine = "CYCLES"
    scn.cycles.samples = 16
    scn.cycles.use_denoising = False
    scn.render.resolution_x, scn.render.resolution_y = size
    world = bpy.data.worlds.new("q_world")
    world.color = (0.32, 0.32, 0.36)
    scn.world = world
    sun = bpy.data.objects.new("q_sun", bpy.data.lights.new("q_sun", "SUN"))
    scn.collection.objects.link(sun)
    sun.rotation_euler = (0.8, 0.2, 0.4)
    sun.data.energy = 3.5
    pts = []
    dg = bpy.context.evaluated_depsgraph_get()
    for o in scn.objects:
        if o.type != "MESH":
            continue
        eo = o.evaluated_get(dg)
        me = eo.to_mesh()
        pts += [o.matrix_world @ v.co for v in me.vertices]
        eo.to_mesh_clear()
    lo, hi = np.min(np.array(pts), axis=0), np.max(np.array(pts), axis=0)
    centre = Vector(((lo + hi) / 2).tolist())
    extent = float(np.max(hi - lo))
    cam = bpy.data.objects.new("q_cam", bpy.data.cameras.new("q_cam"))
    scn.collection.objects.link(cam)
    scn.camera = cam
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = extent * 1.15
    cam.data.clip_end = extent * 20 + 10
    base, ext = os.path.splitext(path)
    out = []
    for i, (dx, dy) in enumerate(VIEWS):
        cam.location = centre + Vector((dx, dy, 0.2)).normalized() * (extent * 4 + 1)
        cam.rotation_euler = (centre - cam.location).to_track_quat("-Z", "Y").to_euler()
        scn.render.filepath = f"{base}_{i}{ext}"
        bpy.ops.render.render(write_still=True)
        out.append(scn.render.filepath)
    return out
