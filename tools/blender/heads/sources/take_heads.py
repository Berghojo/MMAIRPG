"""Cuts the two realistic heads out of Blender's Human Base Meshes (CC0, README.md) and writes head_{woman,man}.npz:
points in millimetres from the nose tip (x outward, y up, z forward) with their normals.

    python -I take_heads.py <human_base_meshes_bundle.blend>"""
import os
import sys

import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
HEADS = {"woman": "GEO-body_female_realistic", "man": "GEO-body_male_realistic"}
LEVEL, FACE_HEIGHT, NECK_ENDS, HALF_WIDTH = 3, 200, -135, 100


def millimetres(rows):
    return np.array(rows)[:, [0, 2, 1]] * (1000, 1000, -1000)


bpy.ops.wm.open_mainfile(filepath=sys.argv[1], load_ui=False)
scene = bpy.data.scenes.new("heads")
bpy.context.window.scene = scene
for body in HEADS.values():
    for modifier in bpy.data.objects[body].modifiers:
        if modifier.type == "MULTIRES":
            modifier.levels = LEVEL
    scene.collection.objects.link(bpy.data.objects[body])
graph = bpy.context.evaluated_depsgraph_get()
for name, body in HEADS.items():
    thing = bpy.data.objects[body]
    mesh = bpy.data.meshes.new_from_object(thing.evaluated_get(graph))
    mesh.transform(thing.matrix_world)
    points = millimetres([v.co for v in mesh.vertices])
    normals = millimetres([v.normal for v in mesh.vertices]) / 1000
    crown = points[points[:, 1] > points[:, 1].max() - 30]
    points[:, 0] -= (crown[:, 0].min() + crown[:, 0].max()) / 2
    front = points[(points[:, 1] > points[:, 1].max() - FACE_HEIGHT) & (np.abs(points[:, 0]) < 8)]
    points[:, 1:] -= front[front[:, 2].argmax(), 1:]
    kept = (points[:, 1] > NECK_ENDS) & (points[:, 0] > -3) & (points[:, 0] < HALF_WIDTH)
    np.savez_compressed(os.path.join(HERE, f"head_{name}.npz"), points=np.round(points[kept] * 100).astype(np.int16), normals=np.round(normals[kept] * 127).astype(np.int8))
    print(name, kept.sum(), points[kept].min(0), points[kept].max(0))
