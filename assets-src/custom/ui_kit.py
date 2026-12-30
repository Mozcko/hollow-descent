"""The interface's pictures: carved stone slabs, rows, the gold lozenge, and an atlas of icons made of our models.

    python3 assets-src/custom/ui_kit.py            # everything (runs Blender itself for the icons)
    python3 assets-src/custom/ui_kit.py --no-icons # only the slabs

Writes assets/game/ui/*.png and icons.txt ("name column row", kCell pixels a cell). The slabs are nine-slices
at twice the size they have at 1280 x 720 (src/app/ui/UiSkin.cpp knows their borders). See "Interface" in
docs/ART_DIRECTION.md for the rules they follow.
"""
import math
import os
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
OUT = os.path.join(ROOT, "assets", "game", "ui")
CELL, COLUMNS = 160, 12

IRON_LIGHT, IRON_DARK = (124, 121, 127), (66, 64, 70)
STONE_TOP, STONE_BOTTOM = (50, 50, 57), (37, 37, 43)
SLOT, EMBER, EMBER_DARK = (25, 25, 30), (128, 58, 27), (56, 36, 31)
GOLD, GOLD_LIGHT = (176, 141, 74), (240, 192, 96)


def icon_files():
    game = os.path.join(ROOT, "assets", "game")
    names = []
    for folder, prefixes in (("props", ("prop_relic_", "prop_item_", "prop_hand_flask", "prop_souls")),
                             ("weapons", ("wpn_",)), ("characters", ("armor_",))):
        for file in sorted(os.listdir(os.path.join(game, folder))):
            if file.endswith(".glb") and file.startswith(prefixes):
                names.append(os.path.join(game, folder, file))
    return names


# --- In Blender: one picture per model, framed to fill its cell ---
def render_icons(folder):
    import bpy
    from mathutils import Matrix, Vector
    for path in icon_files():
        name = os.path.basename(path)[:-4]
        bpy.ops.wm.read_factory_settings(use_empty=True)
        scene = bpy.context.scene
        bpy.ops.import_scene.gltf(filepath=path)
        objects = list(bpy.data.objects)
        for o in objects:
            if o.type == "ARMATURE":
                o.animation_data_clear()
                o.data.pose_position = "REST"
        # Weapons lie across the cell, the rest are seen from a little to one side
        blade = name.startswith("wpn_") and "shield" not in name and "tome" not in name
        turn = Matrix.Rotation(math.radians(45 if blade else 0), 4, "Y") @ \
            Matrix.Rotation(math.radians(0 if name.startswith("wpn_") else 25), 4, "Z")
        for o in objects:
            if o.parent is None:
                o.matrix_world = turn @ o.matrix_world
        bpy.context.view_layer.update()
        # Gloves are worn far apart: one is enough
        shown = [o for o in objects if o.type == "MESH" and not o.name.startswith("Icosphere")]
        if name.startswith("armor_") and all("_l" in o.name or "_r" in o.name for o in shown):
            wide = [o for o in shown if "hand" in o.name or "forearm" in o.name or max(abs((o.matrix_world @ v.co).x) for v in o.data.vertices) > 0.5]
            if len(wide) == len(shown):
                shown = [o for o in shown if "_l" in o.name]
        graph = bpy.context.evaluated_depsgraph_get()
        points = []
        for o in objects:
            if o not in shown:
                o.hide_render = o.type == "MESH"
                continue
            shape = o.evaluated_get(graph)
            points += [shape.matrix_world @ v.co for v in shape.to_mesh().vertices]
        low = Vector([min(p[k] for p in points) for k in range(3)])
        high = Vector([max(p[k] for p in points) for k in range(3)])
        camera = bpy.data.cameras.new("camera")
        camera.type = "ORTHO"
        camera.ortho_scale = max(high.x - low.x, high.z - low.z) * 1.08
        eye = bpy.data.objects.new("camera", camera)
        eye.location = (low + high) / 2 + Vector((0, -20, 0))
        eye.rotation_euler = (math.pi / 2, 0, 0)
        scene.collection.objects.link(eye)
        scene.camera = eye
        scene.render.resolution_x = scene.render.resolution_y = CELL
        scene.render.engine = "BLENDER_WORKBENCH"
        shading = scene.display.shading
        shading.light, shading.color_type = "STUDIO", "TEXTURE"
        shading.show_cavity = True
        scene.render.film_transparent = True
        scene.view_settings.view_transform = "Standard"
        scene.view_settings.exposure = 0.55
        scene.render.filepath = os.path.join(folder, name + ".png")
        bpy.ops.render.render(write_still=True)


# --- With Pillow: the slabs and the atlas ---
SS = 4  # Supersampling


def cut_corners(w, h, inset, cut):
    a, b, c, d = inset, inset, w - inset, h - inset
    return [(a + cut, b), (c - cut, b), (c, b + cut), (c, d - cut), (c - cut, d), (a + cut, d), (a, d - cut), (a, b + cut)]


def layer(size, polygon, top, bottom=None, horizontal=False, alpha=255):
    from PIL import Image, ImageDraw
    w, h = size
    fill = Image.new("RGB", (w, h), top)
    if bottom:
        draw = ImageDraw.Draw(fill)
        steps = w if horizontal else h
        for i in range(steps):
            t = i / (steps - 1)
            c = tuple(round(x + (y - x) * t) for x, y in zip(top, bottom))
            draw.line([(i, 0), (i, h)] if horizontal else [(0, i), (w, i)], fill=c)
    mask = Image.new("L", (w, h), 0)
    ImageDraw.Draw(mask).polygon(polygon, fill=alpha)
    fill.putalpha(mask)
    return fill


def outline(image, polygon, colour, width):
    from PIL import Image, ImageDraw
    over = Image.new("RGBA", image.size, (0, 0, 0, 0))
    ImageDraw.Draw(over).line(polygon + polygon[:2], fill=colour, width=width, joint="curve")
    image.alpha_composite(over)


def save(image, name):
    from PIL import Image
    image.resize((image.width // SS, image.height // SS), Image.LANCZOS).save(os.path.join(OUT, name + ".png"))


def slabs():
    from PIL import Image
    u = 2 * SS  # One pixel at 1280 x 720
    for name, rim, top, bottom, line in (
            ("slab", (IRON_LIGHT, IRON_DARK), STONE_TOP, STONE_BOTTOM, GOLD + (120,)),
            ("slab_on", (GOLD_LIGHT, GOLD), EMBER, STONE_BOTTOM, GOLD_LIGHT + (150,))):
        s = 96 * u
        image = Image.new("RGBA", (s, s), (0, 0, 0, 0))
        image.alpha_composite(layer((s, s), cut_corners(s, s, 0, 16 * u), *rim))
        image.alpha_composite(layer((s, s), cut_corners(s, s, 3 * u, 15 * u), top, bottom))
        outline(image, cut_corners(s, s, 8 * u, 13 * u), line, u)
        save(image, name)
    for name, left, right, edge_top, edge_bottom in (
            ("row", SLOT, SLOT, (10, 10, 12), (72, 70, 76)),
            ("row_on", EMBER, EMBER_DARK, GOLD_LIGHT, GOLD)):
        s = 48 * u
        image = Image.new("RGBA", (s, s), (0, 0, 0, 0))
        shape = cut_corners(s, s, 0, 7 * u)
        image.alpha_composite(layer((s, s), shape, edge_top, edge_bottom))
        inner = [(x, min(max(y, u), s - u)) for x, y in shape]
        image.alpha_composite(layer((s, s), inner, left, right, horizontal=True))
        save(image, name)
    s = 24 * u
    image = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    m, r = s / 2, s / 2 - u
    image.alpha_composite(layer((s, s), [(m, m - r), (m + r, m), (m, m + r), (m - r, m)], (255, 236, 190), (217, 164, 65)))
    save(image, "lozenge")
    # White, darker to one side: tinted by the game (the title's shade, lines that fade out at both ends)
    shade, line = Image.new("RGBA", (256, 4)), Image.new("RGBA", (256, 4))
    for x in range(256):
        t = x / 255
        for y in range(4):
            shade.putpixel((x, y), (255, 255, 255, round(255 * (1 - t) ** 1.5)))
            line.putpixel((x, y), (255, 255, 255, round(255 * min(1, 2.5 * min(t, 1 - t)))))
    shade.save(os.path.join(OUT, "fade.png"))
    line.save(os.path.join(OUT, "line.png"))


def status_icons(folder):
    """The four statuses, drawn: a flame, a drop, a snowflake, an open wound, each on a dark lozenge."""
    from PIL import Image, ImageDraw
    s = CELL * SS
    m = s / 2

    def points(*xy):
        return [(m + x * s / 2, m + y * s / 2) for x, y in xy]
    colours = {"status_burning": (240, 132, 48), "status_poison": (120, 190, 72), "status_frost": (142, 206, 236),
               "status_bleed": (206, 44, 48)}
    for name, colour in colours.items():
        image = Image.new("RGBA", (s, s), (0, 0, 0, 0))
        draw = ImageDraw.Draw(image)
        draw.polygon(points((0, -1), (1, 0), (0, 1), (-1, 0)), fill=(18, 17, 21, 235))
        light = tuple(min(255, c + 60) for c in colour)
        if name == "status_burning":
            draw.polygon(points((0.02, -0.62), (0.18, -0.3), (0.34, -0.1), (0.36, 0.2), (0.2, 0.46), (-0.2, 0.46), (-0.36, 0.18),
                                (-0.28, -0.12), (-0.14, 0.02), (-0.12, -0.34)), fill=colour)
            draw.polygon(points((0.04, -0.12), (0.18, 0.2), (0.08, 0.42), (-0.1, 0.42), (-0.16, 0.2)), fill=(255, 226, 130))
        elif name == "status_poison":
            draw.polygon(points((0, -0.6), (0.3, 0.02), (0.32, 0.26), (0.16, 0.46), (-0.16, 0.46), (-0.32, 0.26), (-0.3, 0.02)), fill=colour)
            draw.ellipse(points((-0.16, 0.06), (0.02, 0.24)), fill=light)
        elif name == "status_frost":
            for k in range(6):
                a = math.radians(60 * k)
                c, d = math.cos(a), math.sin(a)
                draw.line(points((0, 0), (0.58 * c, 0.58 * d)), fill=colour, width=int(s * 0.05))
                for turn in (-0.6, 0.6):
                    draw.line(points((0.34 * c, 0.34 * d), (0.34 * c + 0.2 * math.cos(a + turn), 0.34 * d + 0.2 * math.sin(a + turn))),
                              fill=light, width=int(s * 0.04))
        else:
            for x in (-0.26, 0, 0.26):
                draw.polygon(points((x + 0.14, -0.46), (x + 0.1, 0.02), (x - 0.12, 0.46), (x - 0.02, 0.0)), fill=colour if x else light)
        image.resize((CELL, CELL), Image.LANCZOS).save(os.path.join(folder, name + ".png"))
    return sorted(colours)


def atlas(folder):
    from PIL import Image
    names = [os.path.basename(f)[:-4] for f in icon_files()] + status_icons(folder)
    sheet = Image.new("RGBA", (COLUMNS * CELL, math.ceil(len(names) / COLUMNS) * CELL), (0, 0, 0, 0))
    with open(os.path.join(OUT, "icons.txt"), "w") as index:
        for i, name in enumerate(names):
            column, row = i % COLUMNS, i // COLUMNS
            sheet.paste(Image.open(os.path.join(folder, name + ".png")), (column * CELL, row * CELL))
            index.write(f"{name} {column} {row}\n")
    sheet.save(os.path.join(OUT, "icons.png"), optimize=True)
    print(f"{len(names)} icons")


if __name__ == "__main__":
    if "--render" in sys.argv:  # Inside Blender
        render_icons(sys.argv[-1])
    else:
        import tempfile
        os.makedirs(OUT, exist_ok=True)
        slabs()
        if "--no-icons" not in sys.argv:
            with tempfile.TemporaryDirectory() as work:
                subprocess.run(["blender", "-b", "--python", os.path.abspath(__file__), "--", "--render", work],
                               check=True, stdout=subprocess.DEVNULL)
                atlas(work)
