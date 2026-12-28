"""Renders written kit pieces beside their committed version (git HEAD): old on the left, new on the right.

Run: python -I tools/blender/houses/house_preview.py <dir> <sheet> <glb> [...]   (also used by the MM_PREVIEW of the house scripts)
Writes <dir>/<sheet>_nah.png (about 3 m away) and <dir>/<sheet>_fern.png (about 30 m).
"""

import json
import math
import os
import struct
import subprocess
import sys

import bpy
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
TEX = os.path.join(ROOT, "assets", "models", "env", "tex")
GLOW = {"lamp_glow": (1.0, 0.72, 0.34), "glass_lit": (0.34, 0.26, 0.16), "glass_teal": (0.08, 0.30, 0.28)}
TEXTURE_OF = {"fabric_cream": "plaster_cream"}


def read_glb(data):
    length = struct.unpack_from("<I", data, 12)[0]
    gltf = json.loads(data[20:20 + length])
    blob = data[20 + length + 8:]

    def values(i):
        acc = gltf["accessors"][i]
        view = gltf["bufferViews"][acc["bufferView"]]
        size = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[acc["type"]]
        code = {5126: "f", 5123: "H", 5125: "I"}[acc["componentType"]]
        flat = struct.unpack_from(f"<{acc['count'] * size}{code}", blob, view.get("byteOffset", 0) + acc.get("byteOffset", 0))
        return [flat[k:k + size] for k in range(0, len(flat), size)]

    for node in gltf["nodes"]:
        for prim in gltf["meshes"][node["mesh"]]["primitives"]:
            attr = prim["attributes"]
            spec = gltf["materials"][prim["material"]]
            yield (spec["name"], spec.get("doubleSided", False), values(attr["POSITION"]), values(attr["TEXCOORD_0"]),
                   [v[0] for v in values(prim["indices"])])


def material(name, cache, two_sided):
    key = (name, two_sided)
    if key in cache:
        return cache[key]
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    bsdf = nodes["Principled BSDF"]
    path = os.path.join(TEX, f"{TEXTURE_OF.get(name, name)}_bc.png")
    if os.path.exists(path) and not name.startswith("glass"):
        tex = nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(path, check_existing=True)
        mat.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    metal = name in ("brass", "iron", "copper", "iron_rust")
    bsdf.inputs["Metallic"].default_value = 0.7 if metal else 0.0
    bsdf.inputs["Roughness"].default_value = 0.35 if metal else 0.8
    if name in GLOW:
        bsdf.inputs["Base Color"].default_value = (*GLOW[name], 1.0)
        bsdf.inputs["Emission Color"].default_value = (*GLOW[name], 1.0)
        bsdf.inputs["Emission Strength"].default_value = 1.6 if name == "lamp_glow" else 0.5
    cache[key] = mat
    return mat


def add(data, offset, cache):
    """Engine space (Y up, front +Z) to Blender (Z up, front -Y); faces the camera cannot see are culled like in game."""
    low, high = [1e9] * 3, [-1e9] * 3
    for name, two_sided, pos, uv, idx in read_glb(data):
        verts = [Vector((x + offset[0], -z, y + offset[1])) for x, y, z in pos]
        for v in verts:
            for a in range(3):
                low[a], high[a] = min(low[a], v[a]), max(high[a], v[a])
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(verts, [], [idx[k:k + 3] for k in range(0, len(idx), 3)])
        layer = mesh.uv_layers.new()
        for poly in mesh.polygons:
            for li in poly.loop_indices:
                u, v = uv[mesh.loops[li].vertex_index]
                layer.data[li].uv = (u, 1.0 - v)
        mesh.materials.append(material(name, cache, two_sided))
        obj = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(obj)
    return low, high


def cull(cache):
    for (_, two_sided), mat in cache.items():
        if two_sided:
            continue
        nodes, links = mat.node_tree.nodes, mat.node_tree.links
        out = next(n for n in nodes if n.type == "OUTPUT_MATERIAL")
        geometry, clear, mix = nodes.new("ShaderNodeNewGeometry"), nodes.new("ShaderNodeBsdfTransparent"), nodes.new("ShaderNodeMixShader")
        links.new(geometry.outputs["Backfacing"], mix.inputs["Fac"])
        links.new(nodes["Principled BSDF"].outputs["BSDF"], mix.inputs[1])
        links.new(clear.outputs["BSDF"], mix.inputs[2])
        links.new(mix.outputs["Shader"], out.inputs["Surface"])


def committed(path):
    rel = os.path.relpath(path, ROOT).replace("\\", "/")
    result = subprocess.run(["git", "-C", ROOT, "show", f"HEAD:{rel}"], capture_output=True)
    return result.stdout if result.returncode == 0 else None


def compare(paths, directory, sheet=None, rows=None, flat=False):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    cache = {}
    os.makedirs(directory, exist_ok=True)
    sheet = sheet or "_".join(sorted({os.path.basename(p)[:-4] for p in paths}))
    rows = rows or max(1, round(math.sqrt(len(paths) / 2.5)))
    columns = math.ceil(len(paths) / rows)
    boxes = []
    for p in paths:
        with open(p, "rb") as f:
            data = f.read()
        pts = [v for _, _, pos, _, _ in read_glb(data) for v in pos]
        boxes.append((data, committed(p), [min(v[a] for v in pts) for a in range(3)], [max(v[a] for v in pts) for a in range(3)]))
    wide = max(b[3][0] - b[2][0] for b in boxes) + 0.35
    tall = (max(b[3][2] - b[2][2] for b in boxes) if flat else max(b[3][1] - min(b[2][1], 0) for b in boxes)) + 0.6
    pair = 2 * wide + 0.8
    for k, (data, old, lo, _) in enumerate(boxes):
        col, row = k % columns, k // columns
        x = col * pair - lo[0]
        y = (rows - 1 - row) * tall
        for blob, dx in ((old, 0.0), (data, wide)):
            if blob:
                add(blob, (x + dx, y), cache)
    cull(cache)
    scene = bpy.context.scene
    total_w, total_h = columns * pair - 0.8, rows * tall
    centre = Vector((total_w / 2, 0.0, 0.0 if flat else total_h / 2 - 0.3))
    world = bpy.data.worlds.new("sky")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.55, 0.62, 0.78, 1.0)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.7
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy, sun.data.color, sun.data.angle = 3.6, (1.0, 0.86, 0.66), 0.02
    sun.rotation_euler = (math.radians(50), 0.0, math.radians(32))
    scene.collection.objects.link(sun)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    scene.collection.objects.link(cam)
    scene.camera = cam
    scene.render.engine = "CYCLES"
    scene.cycles.samples, scene.cycles.use_denoising = 16, False
    res_x = 1600
    res_y = int(min(1600, max(500, res_x * total_h / total_w * 1.08)))
    for name, way in (("nah", (0.28, -1.0, 0.62 if flat else 0.16)), ("fern", (0.45, -1.0, 0.55 if flat else 0.22))):
        way = Vector(way).normalized()
        scene.render.resolution_x, scene.render.resolution_y = res_x, res_y
        span = max(total_w, total_h * res_x / res_y) * 1.06
        cam.data.lens = 70 if name == "nah" else 36
        distance = span * cam.data.lens / cam.data.sensor_width if name == "nah" else 30.0
        cam.location = centre + way * distance
        cam.rotation_euler = (centre - cam.location).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(directory, f"{sheet}_{name}.png")
        bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    compare(sys.argv[3:], sys.argv[1], sys.argv[2])
