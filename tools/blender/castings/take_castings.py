"""Cuts the sculptures of README.md down to castings for armour: base and back come off, the face stays.
Run once: python -I take_castings.py <folder with the downloads>; writes castings.npz (engine axes: Y up, facing +Z,
one unit tall), three levels each."""
import os
import sys

import bpy  # noqa: F401, I001 (makes bmesh importable)
import bmesh
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
"""name: file, height kept (shares from the bottom), depth kept from the front, faces per level"""
HEADS = {
    "lion": ("lion_head/m.gltf", (0.115, 1.0), 0.62, (3000, 700, 160)),
    "bull": ("bull_head/m.gltf", (0.40, 1.0), 0.66, (2400, 560, 140)),
    "skull": ("skull/skull.obj", (0.0, 1.0), 0.62, (2600, 600, 140)),
}
SHIELD, MIDDLE_OF_SHIELD = "winged_shield/shield.obj", 0.512
FEATHERS = (1300, 420, 120)


def loaded(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    if path.endswith(".gltf"):
        bpy.ops.import_scene.gltf(filepath=path)
    else:
        bpy.ops.wm.obj_import(filepath=path)
    bpy.context.view_layer.update()
    bm = bmesh.new()
    for obj in [o for o in bpy.context.scene.objects if o.type == "MESH"]:
        obj.data.transform(obj.matrix_world)
        bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    return bm


def bounds(bm):
    p = np.array([v.co[:] for v in bm.verts])
    return p.min(axis=0), p.max(axis=0)


def cut(bm, point, away):
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=point, plane_no=away, clear_outer=True)


def face_of(bm, heights, depth):
    low, high = bounds(bm)
    cut(bm, (0, 0, low[2] + heights[0] * (high[2] - low[2])), (0, 0, -1))
    low, high = bounds(bm)
    cut(bm, (0, low[1] + depth * (high[1] - low[1]), 0), (0, 1, 0))
    return bm


def one_wing(bm):
    """The shield lies on its face with its top towards +Y after the import; every feather is a piece of its own."""
    bm.verts.ensure_lookup_table()
    seen, drop = set(), []
    for start in bm.verts:
        if start in seen:
            continue
        piece, open_ends = [], [start]
        seen.add(start)
        while open_ends:
            v = open_ends.pop()
            piece.append(v)
            for edge in v.link_edges:
                other = edge.other_vert(v)
                if other not in seen:
                    seen.add(other)
                    open_ends.append(other)
        if min(v.co.x for v in piece) < MIDDLE_OF_SHIELD:
            drop += piece
    bmesh.ops.delete(bm, geom=drop, context="VERTS")
    return bm


def levels(bm, counts):
    mesh = bpy.data.meshes.new("taken")
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    obj = bpy.data.objects.new("taken", mesh)
    bpy.context.scene.collection.objects.link(obj)
    thin = obj.modifiers.new("thin", "DECIMATE")
    for count in counts:
        thin.ratio = min(1.0, count / len(mesh.polygons))
        result = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
        result.calc_loop_triangles()
        yield np.array([v.co[:] for v in result.vertices]), np.array([t.vertices[:] for t in result.loop_triangles], dtype=np.int32)


def main():
    out = {}

    def keep(name, meshes, axes, anchor):
        middle, size = None, None
        for lod, (v, f) in enumerate(meshes):
            v = v @ np.array(axes, float).T
            if middle is None:
                low, high = v.min(axis=0), v.max(axis=0)
                middle, size = low + (high - low) * anchor, high[1] - low[1]
            out[f"{name}{lod}_v"], out[f"{name}{lod}_f"] = ((v - middle) / size).astype(np.float32), f
        print(name, [len(out[f"{name}{lod}_f"]) for lod in range(3)], np.ptp(out[f"{name}0_v"], axis=0).round(2))

    for name, (path, heights, depth, counts) in HEADS.items():
        keep(name, levels(face_of(loaded(os.path.join(sys.argv[1], path)), heights, depth), counts), ((1, 0, 0), (0, 0, 1), (0, -1, 0)), (0.5, 0.5, 0.0))
    keep("wing", levels(one_wing(loaded(os.path.join(sys.argv[1], SHIELD))), FEATHERS), ((1, 0, 0), (0, 1, 0), (0, 0, 1)), (0.0, 0.3, 0.0))
    np.savez_compressed(os.path.join(HERE, "castings.npz"), **out)


if __name__ == "__main__":
    main()
