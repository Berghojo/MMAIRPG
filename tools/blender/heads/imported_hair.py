"""Hairstyles modelled by others and released as CC0 (sources/README.md), turned into the digital clay of this folder, so
they get the levels of detail and the scalp cap of our own hairstyles. Close up the original surface itself is drawn."""
import os

import numpy as np

from carved import HUMAN_SKULL
from carved_styles import MAN_FACE, MAN_NAPE
from civil_kit import under_hat
from mm_clay import Clay

SOURCES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sources")
AROUND = 4.0
CELL = 1.4


def rounded_locks(name, levels):
    """Points (source units), normals and lock number of every rounded face centre and corner."""
    import bmesh
    import bpy
    bpy.ops.wm.obj_import(filepath=os.path.join(SOURCES, name + ".obj"), forward_axis="NEGATIVE_Z", up_axis="Y", use_split_objects=False)
    thing = bpy.context.selected_objects[0]
    thing.matrix_world.identity()
    thing.modifiers.new("round", "SUBSURF").levels = levels
    edit = bmesh.new()
    edit.from_object(thing, bpy.context.evaluated_depsgraph_get())
    bpy.data.objects.remove(thing)
    edit.normal_update()
    edit.verts.ensure_lookup_table()
    number = np.full(len(edit.verts), -1)
    count = 0
    for start in edit.verts:
        if number[start.index] >= 0:
            continue
        reached = [start]
        number[start.index] = count
        while reached:
            for edge in reached.pop().link_edges:
                for v in edge.verts:
                    if number[v.index] < 0:
                        number[v.index] = count
                        reached.append(v)
        count += 1
    points = np.array([v.co for v in edit.verts] + [f.calc_center_median() for f in edit.faces])
    normals = np.array([v.normal for v in edit.verts] + [f.normal for f in edit.faces])
    locks = np.concatenate([number, [number[f.verts[0].index] for f in edit.faces]])
    corners = len(edit.verts)
    bmesh.ops.triangulate(edit, faces=edit.faces)
    faces = np.array([[v.index for v in f.verts] for f in edit.faces])
    edit.free()
    return points, normals, locks, corners, faces


def smooth_normals(points, faces):
    a, b, c = (points[faces[:, k]] for k in range(3))
    across = np.cross(b - a, c - a)
    normals = np.zeros_like(points)
    for k in range(3):
        np.add.at(normals, faces[:, k], across)
    return normals / np.maximum(np.linalg.norm(normals, axis=1), 1e-9)[:, None]


def lay(clay, points, normals, locks):
    from scipy.spatial import cKDTree
    for lock in range(locks.max() + 1):
        mine = locks == lock
        p, n = points[mine], normals[mine]
        window, x, y, z = clay.window(p.min(0) - AROUND, p.max(0) + AROUND)
        shape = np.broadcast_shapes(x.shape, y.shape, z.shape)
        if 0 in shape:
            continue
        grid = np.stack([np.broadcast_to(v, shape).ravel() for v in (x, y, z)], -1)
        away, nearest = cKDTree(p).query(grid, distance_upper_bound=2 * AROUND)
        near = np.isfinite(away)
        distance = np.full(len(grid), 2 * AROUND)
        inside = ((grid[near] - p[nearest[near]]) * n[nearest[near]]).sum(1) < 0
        distance[near] = np.where(inside, -away[near], away[near])
        clay.d[window] = np.minimum(clay.d[window], distance.reshape(shape).astype(np.float32))


def fitted(name, scale, top, back, levels, cap):
    """`scale`: millimetres per source unit; `top` and `back`: where the highest and rearmost point end up."""
    points, normals, locks, corners, faces = rounded_locks(name, levels)
    middle = (points[:, 0].max() + points[:, 0].min()) / 2
    points = np.stack([(points[:, 0] - middle) * scale, top + (points[:, 1] - points[:, 1].max()) * scale,
                       back + (points[:, 2] - points[:, 2].min()) * scale], -1)
    clay = Clay(points.min(0) - 12, points.max(0) + 12, CELL)
    HUMAN_SKULL.cap(clay, 4.0, *cap)
    clay.scalp = clay.copy()
    clay.locks_close_up = points[:corners], faces
    lay(clay, points, normals, locks)
    return clay


def tousled():
    return fitted("tousled", 94, 168, -221, 1, (MAN_FACE, MAN_NAPE))


def tousled_under_hat():
    clay = tousled()
    under_hat(clay, HUMAN_SKULL)
    del clay.locks_close_up
    return clay
