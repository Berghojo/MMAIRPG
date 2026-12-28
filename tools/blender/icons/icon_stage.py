import math
import os
import sys

import bpy
import mathutils
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
MODELS = os.path.join(ROOT, "assets", "models")
SIZE = 512
SAMPLES = 40
THREADS = 4
LIGHTS = 0.42
CAMERA_AWAY = 6.0

METAL_ROUGHNESS = 0.4
PALETTES = {
    "steel": {"METAL": (0.30, 0.33, 0.38), "PRIMARY": (0.30, 0.33, 0.38), "TRIM": (0.86, 0.56, 0.20), "ACCENT": (0.86, 0.56, 0.20)},
    "gold": {"CLOTH": (0.36, 0.03, 0.02), "CLOTH2": (0.42, 0.05, 0.03), "METAL": (0.55, 0.36, 0.16), "PRIMARY": (0.55, 0.36, 0.16), "TRIM": (1.0, 0.70, 0.25), "ACCENT": (1.0, 0.70, 0.25)},
    "iron": {"METAL": (0.16, 0.15, 0.17), "PRIMARY": (0.16, 0.15, 0.17), "TRIM": (0.80, 0.45, 0.16), "ACCENT": (0.80, 0.45, 0.16)},
    "night": {"METAL": (0.55, 0.48, 0.74), "PRIMARY": (0.20, 0.17, 0.30), "TRIM": (0.62, 0.45, 0.80), "ACCENT": (0.62, 0.45, 0.80),
              "CLOTH": (0.10, 0.05, 0.17), "CLOTH2": (0.13, 0.07, 0.22), "LEATHER": (0.09, 0.05, 0.13), "STRAP": (0.09, 0.05, 0.13)},
    "moon": {"METAL": (0.78, 0.86, 0.98), "PRIMARY": (0.34, 0.42, 0.56), "TRIM": (0.92, 0.66, 0.32), "ACCENT": (0.80, 0.24, 0.14)},
}


def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def surface(name, colour, roughness=METAL_ROUGHNESS, metallic=1.0, glow=0.0):
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    shader = made.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*colour, 1)
    shader.inputs["Roughness"].default_value = roughness
    shader.inputs["Metallic"].default_value = metallic
    shader.inputs["Emission Color"].default_value = (*colour, 1)
    shader.inputs["Emission Strength"].default_value = glow
    return made


def recolour(objects, palette, glow, strength):
    colours = PALETTES[palette]
    done = {}
    for obj in objects:
        for slot in obj.material_slots:
            if not slot.material:
                continue
            name = slot.material.name.split(".")[0]
            if name not in done:
                old = slot.material.node_tree.nodes["Principled BSDF"].inputs
                colour = colours.get(name, tuple(old["Base Color"].default_value)[:3])
                metal = old["Metallic"].default_value
                if name == "GLOW":
                    done[name] = surface(f"{name}_{obj.name}", glow, 0.4, 0.0, strength)
                else:
                    done[name] = surface(f"{name}_{obj.name}", colour, METAL_ROUGHNESS if metal else 0.7, metal)
            slot.material = done[name]


def fit(objects, turn, size, at, away, focus):
    bpy.context.view_layer.update()
    corners = np.array([obj.matrix_world @ mathutils.Vector(c) for obj in objects for c in obj.bound_box])
    low, high = corners.min(0), corners.max(0)
    centre = mathutils.Vector(low + (high - low) * np.array(focus))
    scale = 2 * size / max(high - low)
    x, y, z = (math.radians(a) for a in turn)
    turned = mathutils.Euler((x, y, z), "XYZ").to_matrix().to_4x4()
    place = mathutils.Matrix.Translation((at[0], at[1], away)) @ turned @ mathutils.Matrix.Scale(scale, 4) @ mathutils.Matrix.Translation(-centre)
    for obj in objects:
        if obj.parent is None:
            obj.matrix_world = place @ obj.matrix_world


def model(path, turn=(0, 0, 0), size=1.0, at=(0, 0), away=0.0, palette="steel", glow=(1.0, 0.45, 0.1), strength=6.0, focus=(0.5, 0.5, 0.5)):
    with bpy.data.libraries.load(os.path.join(MODELS, path + ".blend")) as (source, wanted):
        wanted.collections = [name for name in source.collections if name == "LOD0"]
    collection = wanted.collections[0]
    bpy.context.scene.collection.children.link(collection)
    objects = [obj for obj in collection.all_objects if obj.type == "MESH"]
    recolour(objects, palette, glow, strength)
    fit(objects, turn, size, at, away, focus)
    return objects


def mesh(name, vertices, faces, material, smooth=False):
    data = bpy.data.meshes.new(name)
    data.from_pydata(vertices, [], faces)
    data.materials.append(material)
    for face in data.polygons:
        face.use_smooth = smooth
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def turned(profile, material, turn=(0, 0, 0), size=1.0, at=(0, 0), away=0.0, segments=40):
    vertices, faces = [], []
    for radius, height in profile:
        vertices += [(radius * math.cos(2 * math.pi * k / segments), height, radius * math.sin(2 * math.pi * k / segments)) for k in range(segments)]
    for ring in range(len(profile) - 1):
        for k in range(segments):
            a, b = ring * segments + k, ring * segments + (k + 1) % segments
            faces.append((a, a + segments, b + segments, b))
    obj = mesh("turned", vertices, faces, material, True)
    fit([obj], turn, size, at, away, (0.5, 0.5, 0.5))
    return obj


def lamp(kind, at, colour, energy, size=2.0):
    light = bpy.data.lights.new("lamp", kind)
    light.color, light.energy = colour, energy
    if kind == "AREA":
        light.size = size
    else:
        light.shadow_soft_size = 0.15
    obj = bpy.data.objects.new("lamp", light)
    obj.location = at
    obj.rotation_euler = (mathutils.Vector(at)).to_track_quat("Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(obj)


def lit(key, rim, back=None, power=1.0):
    power *= LIGHTS
    lamp("AREA", (-2.2, 3.0, 3.6), key, 420 * power, 1.4)
    lamp("AREA", (3.4, 0.6, -1.4), rim, 700 * power, 1.5)
    lamp("AREA", (-3.2, -1.6, -1.6), back or rim, 520 * power, 1.5)
    lamp("AREA", (0.5, -3.2, 2.0), rim, 90 * power)
    world = bpy.data.worlds.new("sky")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (*(0.4 * k + 0.2 * r for k, r in zip(key, rim)), 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.12
    bpy.context.scene.world = world


def picture(folder):
    """What stands on the stage as linear colour (premultiplied) and coverage, row 0 on top."""
    scene = bpy.context.scene
    camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    camera.data.sensor_width = 36
    camera.data.lens = 36 * CAMERA_AWAY / 2
    camera.location = (0, 0, CAMERA_AWAY)
    scene.collection.objects.link(camera)
    scene.camera = camera
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.render.threads_mode = "FIXED"
    scene.render.threads = THREADS
    scene.cycles.samples = SAMPLES
    scene.cycles.use_denoising = True
    scene.cycles.seed = 0
    scene.render.film_transparent = True
    scene.render.resolution_x = scene.render.resolution_y = SIZE
    scene.render.image_settings.file_format = "OPEN_EXR"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.filepath = os.path.join(folder, "stage.exr")
    bpy.ops.render.render(write_still=True)
    loaded = bpy.data.images.load(scene.render.filepath, check_existing=False)
    pixels = np.empty(SIZE * SIZE * 4, dtype=np.float32)
    loaded.pixels.foreach_get(pixels)
    bpy.data.images.remove(loaded)
    pixels = pixels.reshape(SIZE, SIZE, 4)[::-1]
    return pixels[..., :3].copy(), np.clip(pixels[..., 3:4], 0, 1).copy()

