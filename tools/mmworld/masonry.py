"""Fits stone and brick textures to the faces they lie on, so joints meet the edges and stones turn the corners.

The bonded materials are laid in half bond: a joint of every second row lies on each multiple of half a stone. A face whose sides are
such multiples ends in a joint in one row and in the middle of a stone in the next, and the face round the corner carries on there.
"""

import math
from collections import defaultdict, deque

import numpy as np

BONDS = {"ashlar": (3.0, 6, 3), "ashlar_dark": (3.0, 6, 3), "ashlar_kerb": (2.0, 8, 2), "ashlar_kerb_dark": (2.0, 8, 2),
         "brick_red": (1.6, 14, 6), "brick_soot": (1.6, 14, 6), "brick": (1.6, 14, 6)}
SAME_SURFACE = math.cos(math.radians(32.0))
FLAT = math.cos(math.radians(2.0))
WELD = 4
LEVEL = 0.02
NARROW = 0.07
EVEN_HEIGHT = 0.15


def fitted_span(low, high, unit, whole):
    """(scale, start): maps low..high onto a whole number of units, an even number where a full stone has room; a bevel stays inside one stone."""
    length = high - low
    if length < NARROW:
        return 1.0, low - (unit - length) / 2
    count = max(1, round(length / unit))
    if whole and count > 1:
        count = max(2, 2 * round(length / (2 * unit)))
    return count * unit / length, low


def face_axes(n):
    """Along and up on a face; level faces run along x."""
    x, y, z = n
    if abs(y) > 0.985 or math.hypot(x, z) < 1e-6:
        return (1.0, 0.0, 0.0), (0.0, 0.0, -1.0 if y > 0 else 1.0)
    length = math.hypot(x, z)
    along = (z / length, 0.0, -x / length)
    up = (y * along[2] - z * along[1], z * along[0] - x * along[2], x * along[1] - y * along[0])
    return (along, up) if up[1] > 0 else (tuple(-a for a in along), tuple(-u for u in up))


def _follow_edges(material, points):
    """Courses parallel to the longer level edges of a four-cornered face, or None where its two ends differ too much in height."""
    tile, rows, cols = BONDS[material]
    p = [np.asarray(q, np.float64) for q in points]
    sides = [np.linalg.norm(p[(k + 1) % 4] - p[k]) for k in range(4)]
    rises = [abs(p[(k + 1) % 4][1] - p[k][1]) / max(sides[k], 1e-9) for k in range(4)]
    first = 0 if rises[0] + rises[2] < rises[1] + rises[3] - 1e-6 or (abs(rises[0] + rises[2] - rises[1] - rises[3]) <= 1e-6 and sides[0] >= sides[1]) else 1
    long0, end0, long1, end1 = (sides[(first + k) % 4] for k in range(4))
    if abs(end0 - end1) > EVEN_HEIGHT * max(end0, end1) or abs(long0 - long1) > EVEN_HEIGHT * max(long0, long1):
        return None
    across, high = (long0 + long1) / 2, (end0 + end1) / 2
    scale_u, low_u = fitted_span(0.0, across, tile / cols / 2, True)
    scale_v, low_v = fitted_span(0.0, high, tile / rows, False)
    corners = ((0.0, 0.0), (across, 0.0), (across, high), (0.0, high))
    placed = [((u - low_u) * scale_u / tile, -(v - low_v) * scale_v / tile) for u, v in corners]
    return [placed[(k - first) % 4] for k in range(4)]


def fit_quad(material, points, along, up):
    """Texture coordinates of one free-standing face."""
    if len(points) == 4:
        placed = _follow_edges(material, points)
        if placed:
            return placed
    tile, rows, cols = BONDS[material]
    us = [sum(p[k] * along[k] for k in range(3)) for p in points]
    vs = [sum(p[k] * up[k] for k in range(3)) for p in points]
    scale_u, low_u = fitted_span(min(us), max(us), tile / cols / 2, True)
    low, high = min(vs), max(vs)
    level = all(min(v - low, high - v) < LEVEL for v in vs)
    scale_v, low_v = fitted_span(low, high, tile / rows, False) if level else (1.0, 0.0)
    return [((u - low_u) * scale_u / tile, -(v - low_v) * scale_v / tile) for u, v in zip(us, vs)]


def _surfaces(normals, neighbours):
    """Connected triangles that bend only gently, each surface as an order in which every triangle follows a known one."""
    seen = np.zeros(len(normals), bool)
    n = normals.tolist()
    for start in range(len(n)):
        if seen[start]:
            continue
        seen[start] = True
        order, queue = [(start, -1, None)], deque([start])
        while queue:
            f = queue.popleft()
            for g, edge in neighbours[f]:
                if not seen[g] and n[f][0] * n[g][0] + n[f][1] * n[g][1] + n[f][2] * n[g][2] > SAME_SURFACE:
                    seen[g] = True
                    order.append((g, f, edge))
                    queue.append(g)
        yield order


def fit_mesh(material, positions, triangles):
    """Texture coordinates per triangle corner, array (triangles, 3, 2); every bent or flat surface is unrolled and fitted as a whole."""
    tile, rows, cols = BONDS[material]
    p = np.asarray(positions, np.float64)
    t = np.asarray(triangles, np.int64).reshape(-1, 3)
    _, weld = np.unique(np.round(p, WELD), axis=0, return_inverse=True)
    corner = weld.reshape(-1)[t]
    normals = np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]])
    normals /= np.maximum(np.linalg.norm(normals, axis=1), 1e-12)[:, None]
    by_edge = defaultdict(list)
    for f, c in enumerate(corner.tolist()):
        for k in range(3):
            a, b = c[k], c[(k + 1) % 3]
            if a != b:
                by_edge[(a, b) if a < b else (b, a)].append(f)
    neighbours = [[] for _ in range(len(t))]
    for edge, faces in by_edge.items():
        for f in faces:
            for g in faces:
                if f != g:
                    neighbours[f].append((g, edge))
    corners = p[t]
    out = np.zeros((len(t), 3, 2))
    for order in _surfaces(normals, neighbours):
        known = {}
        first = normals[order[0][0]]
        upright = abs(first[1]) <= 0.985
        bent = False
        members = [f for f, _, _ in order]
        for f, parent, edge in order:
            along, up = (np.array(a) for a in face_axes(normals[f] if upright and 0.0 < np.hypot(normals[f][0], normals[f][2]) and abs(normals[f][1]) <= 0.985 else first))
            u, v = corners[f] @ along, corners[f] @ up
            if parent >= 0:
                bent = bent or float(normals[f] @ first) < FLAT
                ids = corner[f].tolist()
                shifts = [known[parent, e] - np.array((u[ids.index(e)], v[ids.index(e)])) for e in edge]
                shift = (shifts[0] + shifts[1]) / 2
                u, v = u + shift[0], v + shift[1]
            out[f, :, 0], out[f, :, 1] = u, v
            for k, c in enumerate(corner[f].tolist()):
                known[f, c] = np.array((u[k], v[k]))
        us, vs = out[members, :, 0], out[members, :, 1]
        scale_u, low_u = fitted_span(float(us.min()), float(us.max()), tile / cols / 2, True)
        scale_v, low_v = fitted_span(float(vs.min()), float(vs.max()), tile / rows, False)
        out[members, :, 0] = (us - low_u) * scale_u / tile
        out[members, :, 1] = -(vs - low_v) * scale_v / tile
    return out


def split_corners(uv, triangles):
    """Vertices shared by corners with the same coordinates: (source vertex per new vertex, uv per new vertex, new indices)."""
    flat = np.asarray(triangles, np.int64).reshape(-1)
    key = np.column_stack([flat, np.round(uv.reshape(-1, 2) * 8192).astype(np.int64)])
    _, first, index = np.unique(key, axis=0, return_index=True, return_inverse=True)
    return flat[first], uv.reshape(-1, 2)[first], index.reshape(-1)
