"""Stone saints for the niches of a cathedral: head and shoulders of the CC0 body sculpts (bodies/sources/README.md) over a cloak with cut-in folds."""

import functools
import math
import os

import bpy
import numpy as np
from sculpted_hand import SOURCE
from titan_cloth import drape

TAU = 2 * math.pi
CLOTH_SIZE = 12.0
HEAD_FROM = 0.80
HEAD_FACES = 3200


@functools.lru_cache(None)
def head(who):
    """Points and faces of the bust, one unit tall figure, Z up and facing -Y."""
    data = np.load(os.path.join(os.path.dirname(SOURCE), who + ".npz"))
    points, faces = data["points"].astype(float), data["faces"].astype(int)
    high = points[:, 1].max()
    points = np.c_[points[:, 0], -points[:, 2], points[:, 1]] / high
    keep = (points[:, 2] > HEAD_FROM) & (abs(points[:, 0]) < 0.10)
    number = np.cumsum(keep) - 1
    mesh = bpy.data.meshes.new("bust")
    chosen = number[faces[keep[faces].all(axis=1)]]
    mesh.from_pydata(points[keep].tolist(), [], chosen.tolist())
    thing = bpy.data.objects.new("bust", mesh)
    bpy.context.scene.collection.objects.link(thing)
    thing.modifiers.new("fewer", "DECIMATE").ratio = min(1.0, HEAD_FACES / len(chosen))
    done = thing.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    result = [tuple(v.co) for v in done.vertices], [tuple(f.vertices) for f in done.polygons]
    bpy.data.objects.remove(thing)
    bpy.data.meshes.remove(mesh)
    return result


@functools.lru_cache(None)
def robe():
    """Closed cloak from the throat to the floor."""

    def cut(u, v):
        a, line = TAU * u, ((0.0, 0.055, 0.05), (0.06, 0.125, 0.075), (0.16, 0.15, 0.10), (0.5, 0.135, 0.115), (1.0, 0.17, 0.15))
        wide, deep = (float(np.interp(v, [k[0] for k in line], [k[n] for k in line])) for n in (1, 2))
        return (math.sin(a) * wide * CLOTH_SIZE, -math.cos(a) * deep * CLOTH_SIZE, (0.845 - 0.835 * v) * CLOTH_SIZE)

    return drape(cut, 9, 0.22, closed=True, start=0.12)


def hood(u, v):
    """Falls from the brow over the back of the head onto the shoulders, open around the face."""
    a = 0.72 + (TAU - 1.44) * u
    high = math.sin(min(1.0, v / 0.55) * math.pi / 2)
    down = max(0.0, (v - 0.55) / 0.45)
    wide = 0.068 * high + 0.045 * down ** 1.5
    return (math.sin(a) * wide * 1.02, -math.cos(a) * wide * 1.25 - 0.012 + 0.018 * down, 0.918 + 0.092 * math.cos(min(1.0, v / 0.55) * math.pi / 2) - 0.105 * down)


def saint(p, stone, tall, place, who):
    points, faces = head(who)
    with p.at(place, scale=tall):
        bm = p._bm(stone)
        made = [bm.verts.new(q) for q in points]
        for f in faces:
            bm.faces.new([made[k] for k in f]).smooth = True
        cloth = robe()
        p.sheet(stone, lambda u, v: tuple(x / CLOTH_SIZE for x in cloth(u, v)), 54, 16, -0.008, closed=True)
        p.sheet(stone, hood, 20, 14, 0.008)
        hands = [(s * 0.016, -0.135, 0.60) for s in (-1, 1)]
        for s, h in zip((-1, 1), hands):
            p.tube(stone, [(s * 0.125, -0.02, 0.70), (s * 0.13, -0.09, 0.58), (s * 0.05, -0.135, 0.59)], [0.045, 0.05, 0.042], 10)
            p.tube(stone, [h, (h[0], h[1] - 0.012, 0.64), (h[0] * 0.4, h[1] - 0.012, 0.69)], [0.02, 0.018, 0.006], 8)
