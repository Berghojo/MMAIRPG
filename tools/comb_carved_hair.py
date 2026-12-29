"""Combs the carved hair and beards: gives every vertex its place across the strands (u) and along them (v), in metres.

The locks of a carved hairstyle are ridges, so a strand runs along a lock where the surface bends least, away from the crown or, for a
beard, away from the mouth. The directions of neighbouring vertices are evened out, then u and v are laid over the surface so that
lines of equal u follow them. The shader draws the single strands from u and v (DYNAMIC_FS, `combedStrands`).

Rewrites assets/models/heads/{hair,beard}_*.mmh in place; rerun it after carving hair. Needs numpy and scipy.
Run: python3 -I tools/comb_carved_hair.py [name ...]"""
import os
import struct
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from scipy.sparse import coo_matrix, diags
from scipy.sparse.linalg import spsolve

HEADS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "models", "heads")
HEADER_BYTES = 12 + 18 * 4
HAIR = 8
LODS = 3
STEP = 0.01
MILLIMETRE = 0.001
VERTEX = np.dtype([("p", "<i2", 3), ("n", "i1", 3), ("e", "i1"), ("uv", "<f4", 2), ("jaw", "u1")])
CROWN = np.array([0.0, 118.0, -120.0])
MOUTH = np.array([0.0, -20.0, -30.0])
EVENED = 14
ALONG_THE_FALL = 0.35


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def onto_surface(v, normals):
    return v - normals * (v * normals).sum(1, keepdims=True)


def welded(points):
    _, first, place = np.unique(np.round(points / STEP).astype(np.int64), axis=0, return_index=True, return_inverse=True)
    return first, place.reshape(-1)


def fall_of_hair(points, beard):
    if beard:
        return unit(points - MOUTH) * (0.6, 0.6, 0.3) + (0.0, -0.8, 0.0)
    away = points - CROWN
    height = np.clip((points[:, 1:2] - 20.0) / 90.0, 0.0, 1.0)
    return unit(away * (1.0, 0.4, 1.0)) * (0.35 + 0.65 * height) + (0.0, -1.0, 0.0) * (1.0 - 0.75 * height)


def neighbour_average(count, a, b):
    links = coo_matrix((np.ones(2 * len(a)), (np.r_[a, b], np.r_[b, a])), shape=(count, count)).tocsr()
    links.data[:] = 1.0
    return diags(1.0 / np.maximum(np.asarray(links.sum(1)).ravel(), 1.0)) @ links


def strand_directions(points, normals, a, b, beard):
    count = len(points)
    step, bend = points[b] - points[a], normals[b] - normals[a]
    length = np.maximum((step * step).sum(1), 1e-4)
    way = step / np.sqrt(length)[:, None]
    curvature = (bend * step).sum(1) / length
    tensor = np.zeros((count, 9))
    outer = ((curvature ** 2)[:, None, None] * way[:, :, None] * way[:, None, :]).reshape(-1, 9)
    for ends in (a, b):
        for k in range(9):
            tensor[:, k] += np.bincount(ends, outer[:, k], count)
    average = neighbour_average(count, a, b)
    for _ in range(3):
        tensor = 0.5 * tensor + 0.5 * (average @ tensor)
    size = np.trace(tensor.reshape(-1, 3, 3), axis1=1, axis2=2)[:, None]
    fall = unit(onto_surface(fall_of_hair(points, beard), normals))
    across = np.cross(normals, fall)
    wanted = (tensor / np.maximum(size, 1e-12)).reshape(-1, 3, 3) + ALONG_THE_FALL * across[:, :, None] * across[:, None, :] + 4.0 * normals[:, :, None] * normals[:, None, :]
    direction = np.linalg.eigh(wanted)[1][:, :, 0]
    direction *= np.sign((direction * fall).sum(1, keepdims=True) + 1e-9)
    for _ in range(EVENED):
        direction = unit(onto_surface(direction + 1.5 * (average @ direction), normals))
    return direction


def laid_out(points, a, b, direction):
    """The place along `direction` that fits every edge best."""
    count = len(points)
    wanted = ((points[b] - points[a]) * 0.5 * (direction[a] + direction[b])).sum(1)
    laplace = coo_matrix((np.r_[-np.ones(len(a)), -np.ones(len(a))], (np.r_[a, b], np.r_[b, a])), shape=(count, count)).tocsr()
    laplace = laplace - diags(np.asarray(laplace.sum(1)).ravel()) + diags(np.full(count, 1e-6))
    return spsolve(laplace.tocsc(), np.bincount(b, wanted, count) - np.bincount(a, wanted, count))


def combed(vertices, faces, beard):
    points = vertices["p"] * STEP
    first, place = welded(points)
    joined = place[faces]
    edges = np.unique(np.sort(np.concatenate([joined[:, [0, 1]], joined[:, [1, 2]], joined[:, [2, 0]]]), axis=1), axis=0)
    a, b = edges[edges[:, 0] != edges[:, 1]].T
    points = points[first]
    normals = np.stack([np.bincount(place, vertices["n"][:, k].astype(float), len(first)) for k in range(3)], axis=1)
    normals = unit(normals)
    along = strand_directions(points, normals, a, b, beard)
    across = np.cross(normals, along)
    uv = np.stack([laid_out(points, a, b, across), laid_out(points, a, b, along)], axis=1) * MILLIMETRE
    return uv[place]


def comb(name):
    path = os.path.join(HEADS, name + ".mmh")
    data = bytearray(open(path, "rb").read())
    parts = struct.unpack_from("<I", data, 8)[0]
    at, report = HEADER_BYTES, []
    for _ in range(parts):
        slot = struct.unpack_from("<I", data, at)[0]
        at += 8
        for _ in range(LODS):
            count = struct.unpack_from("<I", data, at)[0]
            vertices = np.frombuffer(data, VERTEX, count, at + 4).copy()
            start, at = at + 4, at + 4 + count * VERTEX.itemsize
            indices = struct.unpack_from("<I", data, at)[0]
            faces = np.frombuffer(data, "<u4", indices, at + 4).reshape(-1, 3)
            at += 4 + 4 * indices
            if slot != HAIR or not count:
                continue
            vertices["uv"] = combed(vertices, faces.copy(), name.startswith("beard"))
            data[start:start + count * VERTEX.itemsize] = vertices.tobytes()
            report.append(count)
    if at != len(data):
        raise ValueError(f"{name}: {len(data) - at} bytes left over")
    with open(path, "wb") as out:
        out.write(data)
    return f"{name}: {report}"


def main():
    names = sys.argv[1:] or sorted(f[:-4] for f in os.listdir(HEADS) if f.startswith(("hair_", "beard_")) and f.endswith(".mmh"))
    with ProcessPoolExecutor(3) as pool:
        for line in pool.map(comb, names):
            print(line, flush=True)


if __name__ == "__main__":
    main()
