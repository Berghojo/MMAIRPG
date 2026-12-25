"""Assembles a titan from its district file and renders it from the angle of the concept picture.

python -I tools/blender/titans/preview.py <map> <out.png> [yaw degrees] [height share of the camera]
"""

import json
import math
import os
import sys

import bpy
from mathutils import Euler, Matrix, Vector

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
MODELS = os.path.join(ROOT, "assets", "models")


def engine(v):
    return Vector((v[0], -v[2], v[1]))


def load(model, matrix):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(MODELS, model + ".glb"))
    root = bpy.data.objects.new("joint", None)
    bpy.context.collection.objects.link(root)
    for o in set(bpy.data.objects) - before - {root}:
        if o.parent is None:
            o.parent = root
    root.matrix_world = matrix


def stand(piece, parent):
    x, y, z = piece.get("turn", [0, 0, 0])
    turn = Matrix.Rotation(y, 4, "Z") @ Matrix.Rotation(x, 4, "X") @ Matrix.Rotation(-z, 4, "Y")
    return parent @ Matrix.Translation(engine(piece.get("at", [0, 0, 0]))) @ turn @ Matrix.Scale(piece.get("scale", 1.0), 4)


def leg(legs, mount, stance):
    hip, foot = Vector((mount[0], -mount[1], legs["hip"])), Vector((stance[0], -stance[1], legs["ankle"]))
    line = foot - hip
    d = min(line.length, legs["thigh"] + legs["shin"] - 0.01)
    out = Vector((stance[0], -stance[1], 0)).normalized() if len(legs["stance"]) > 2 else Vector((0.25 * math.copysign(1, stance[0]), -1, 0)).normalized()
    out = (out + Vector((0, 0, 1.0 if len(legs["stance"]) > 2 else 0.0)))
    along = line.normalized()
    out = (out - along * out.dot(along)).normalized()
    cos = (legs["thigh"] ** 2 + d * d - legs["shin"] ** 2) / (2 * legs["thigh"] * d)
    knee = hip + along * legs["thigh"] * cos + out * legs["thigh"] * math.sqrt(max(0.0, 1 - cos * cos))
    front = Vector((stance[0], -stance[1], 0)).normalized() if len(legs["stance"]) > 2 else Vector((0, -1, 0))

    def bone(a, b):
        z = (a - b).normalized()
        y = -(front - z * front.dot(z)).normalized()
        return Matrix.Translation(a) @ Matrix((y.cross(z), y, z)).transposed().to_4x4()

    return bone(hip, knee), bone(knee, foot), Matrix.Translation(foot) @ Matrix.Rotation(math.atan2(front.x, -front.y), 4, "Z")


def main():
    args = sys.argv[1:]
    district = json.load(open(os.path.join(ROOT, "assets", "districts", args[0] + ".json")))["colossus"]
    yaw = math.radians(float(args[2]) if len(args) > 2 else 0.0)
    lift = float(args[3]) if len(args) > 3 else 0.12
    bpy.ops.wm.read_factory_settings(use_empty=True)
    legs = district["legs"]
    root = Matrix.Translation((0, 0, legs["hip"]))
    placed = {}
    for piece in district["figure"]:
        placed[piece["id"]] = stand(piece, placed.get(piece.get("parent"), root))
        load(piece["model"], placed[piece["id"]])
    if not legs.get("glides"):
        for mount, stance in zip(legs["mounts"], legs["stance"]):
            for part, matrix in zip(("thigh", "shin", "foot"), leg(legs, mount, stance)):
                load(f"{legs['model']}_{part}", matrix)
    bpy.context.view_layer.update()
    pts = [o.matrix_world @ Vector(c) for o in bpy.context.scene.objects if o.type == "MESH" for c in o.bound_box]
    lo, hi = (Vector([f(p[i] for p in pts) for i in range(3)]) for f in (min, max))
    print("Hoehe", round(hi.z, 1), "Breite", round(hi.x - lo.x, 1), "Tiefe", round(hi.y - lo.y, 1), "unten", round(lo.z, 1))
    for kind, name in (("PLANE", "floor"),):
        bpy.ops.mesh.primitive_plane_add(size=2000)
        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.16, 0.16, 0.165, 1)
        bpy.context.object.data.materials.append(mat)
    scene = bpy.context.scene
    mid = Vector(((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, hi.z * 0.49))
    d = Vector((math.sin(yaw), -math.cos(yaw), lift)).normalized()
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    span = max(hi.z * 1.08, (hi.x - lo.x) * 0.80)
    cam.data.lens = 60
    cam.location = mid + d * span * 60 / 27
    cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    cam.data.clip_end = 5000
    scene.collection.objects.link(cam)
    scene.camera = cam
    for energy, turn in ((3.4, (0.75, 0.0, 0.7 + yaw)), (1.0, (1.1, 0.0, -0.9 + yaw))):
        sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
        sun.data.energy, sun.data.angle, sun.rotation_euler = energy, 0.1, Euler(turn)
        scene.collection.objects.link(sun)
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.42, 0.42, 0.45, 1)
    scene.world = world
    scene.render.engine = "CYCLES"
    scene.cycles.samples, scene.cycles.use_denoising = 20, False
    scene.render.resolution_x, scene.render.resolution_y = 1000, 750
    scene.view_settings.view_transform = "AgX"
    scene.render.filepath = os.path.abspath(args[1])
    bpy.ops.render.render(write_still=True)


main()
