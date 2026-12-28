"""The flanks of a ground blade at close-up quality: the outline is curved, and the thickness given at its authored corners
runs evenly from edge to spine over an inner net of points instead of in long slivers."""
import math

import bpy  # noqa: F401 (makes bmesh and mathutils importable)
import bmesh
import mathutils
import numpy as np

NET_POINTS = 700
FINEST_NET = 0.003
CLEAR_OF_OUTLINE = 0.45
SETTLING_ROUNDS = 600


def along_outline(point, corners, thickness):
    """Thickness at a point of the curved outline: between the two authored corners it lies between."""
    best = (math.inf, 0.0)
    for k, (z0, y0) in enumerate(corners):
        z1, y1 = corners[(k + 1) % len(corners)]
        way = (z1 - z0, y1 - y0)
        length = way[0] ** 2 + way[1] ** 2
        share = 0.0 if length < 1e-18 else min(1.0, max(0.0, ((point[0] - z0) * way[0] + (point[1] - y0) * way[1]) / length))
        away = math.hypot(point[0] - z0 - way[0] * share, point[1] - y0 - way[1] * share)
        if away < best[0]:
            best = (away, thickness(z0, y0) * (1 - share) + thickness(z1, y1) * share)
    return best[1]


def inside(points, loops):
    """Even-odd test for many points at once."""
    points = np.asarray(points, float)
    odd = np.zeros(len(points), bool)
    for loop in loops:
        a = np.asarray(loop, float)
        for (z0, y0), (z1, y1) in zip(a, np.roll(a, -1, axis=0)):
            if y0 != y1:
                odd ^= ((y0 > points[:, 1]) != (y1 > points[:, 1])) & (points[:, 0] < (z1 - z0) * (points[:, 1] - y0) / (y1 - y0) + z0)
    return odd


def clearance(points, loops):
    nearest = np.full(len(points), np.inf)
    for loop in loops:
        a = np.asarray(loop, float)
        for start, end in zip(a, np.roll(a, -1, axis=0)):
            way = end - start
            share = np.clip(((points - start) @ way) / max(way @ way, 1e-18), 0.0, 1.0)
            nearest = np.minimum(nearest, np.linalg.norm(points - start - share[:, None] * way, axis=1))
    return nearest


def inner_net(loops):
    outer = np.asarray(loops[0], float)
    z, y = outer.T
    area = abs((z * np.roll(y, -1) - y * np.roll(z, -1)).sum()) / 2
    step = max(FINEST_NET, math.sqrt(area / NET_POINTS))
    low, high = outer.min(axis=0), outer.max(axis=0)
    grid = np.array([(a, b) for a in np.arange(low[0] + step / 2, high[0], step) for b in np.arange(low[1] + step / 2, high[1], step)]).reshape(-1, 2)
    return grid[inside(grid, loops) & (clearance(grid, loops) > CLEAR_OF_OUTLINE * step)]


def settled(heights, fixed, triangles):
    """Heights of the inner points, each the mean of its neighbours."""
    sides = np.concatenate([triangles[:, [0, 1]], triangles[:, [1, 2]], triangles[:, [2, 0]]])
    sides = np.concatenate([sides, sides[:, ::-1]])
    degree = np.maximum(np.bincount(sides[:, 0], minlength=len(heights)), 1)
    for _ in range(SETTLING_ROUNDS):
        mean = np.bincount(sides[:, 0], heights[sides[:, 1]], minlength=len(heights)) / degree
        heights = np.where(fixed, heights, mean)
    return heights


def flanks(loops, corners, thickness):
    """(z, y) points, half thickness per point, triangles and the outward running rim edges of a blade."""
    border = [mathutils.Vector(p) for loop in loops for p in loop]
    edges, first = [], 0
    for loop in loops:
        edges += [(first + k, first + (k + 1) % len(loop)) for k in range(len(loop))]
        first += len(loop)
    net = inner_net(loops)
    points, _, faces, origin, *_ = mathutils.geometry.delaunay_2d_cdt(border + [mathutils.Vector(p) for p in net], edges, [], 0, 1e-7)
    points, faces = np.array([p[:] for p in points]), np.array(faces)
    faces = faces[inside(points[faces].mean(axis=1), loops)]
    fixed = np.array([any(o < len(border) for o in from_) for from_ in origin])
    middle = np.mean([thickness(*c) for c in corners])
    heights = np.array([along_outline(p, corners, thickness) if f else middle for p, f in zip(points, fixed)])
    directed = {(int(f[k]), int(f[(k + 1) % 3])) for f in faces for k in range(3)}
    rim = sorted((a, b) for a, b in directed if (b, a) not in directed)
    return points, settled(heights, fixed, faces), faces, rim


FULLER_ENDS = 0.70
FULL_THICKNESS_WIDTH = 0.050
NEAR_SECTION = ((0.0, 0.06, 0.06), (0.22, 1.0, 1.0), (0.44, 1.0, 1.0), (0.49, 0.55, 1.0), (0.69, 0.55, 1.0), (0.74, 1.0, 1.0), (0.93, 1.0, 1.0), (1.0, 0.55, 0.55))
MIDDLE_SECTION = ((0.0, 0.06, 0.06), (0.22, 1.0, 1.0), (0.93, 1.0, 1.0), (1.0, 0.55, 0.55))
FAR_SECTION = ((0.0, 0.05, 0.05), (0.28, 1.0, 1.0), (1.0, 0.70, 0.70))


def lengths(line):
    way = [0.0]
    for a, b in zip(line, line[1:]):
        way.append(way[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    return [w / max(way[-1], 1e-9) for w in way]


def point_at(line, shares, t):
    for k in range(1, len(line)):
        if t <= shares[k] or k == len(line) - 1:
            u = (t - shares[k - 1]) / max(shares[k] - shares[k - 1], 1e-9)
            return tuple(a + (b - a) * min(max(u, 0.0), 1.0) for a, b in zip(line[k - 1], line[k]))


def forged(edge, spine, half_thickness, section=NEAR_SECTION):
    """A forged blade: a wide ground bevel along the edge, a flat with a fuller that runs out before the tip, a chamfered back.
    `edge` runs from the guard to the tip, `spine` from the guard to the tip, both as (z, y); the section is given across the
    blade as (share from edge to back, thickness beside the fuller, thickness past its end)."""
    if math.dist(edge[-1], spine[-1]) > 1e-6:
        spine = [*spine, edge[-1]]
    edge_shares, spine_shares = lengths(edge), lengths(spine)
    bm = bmesh.new()
    rows = []
    for (ez, ey), t in zip(edge[:-1], edge_shares):
        sz, sy = point_at(spine, spine_shares, t)
        width = math.hypot(sz - ez, sy - ey)
        half = half_thickness * min(1.0, width / FULL_THICKNESS_WIDTH)
        past = min(1.0, max(0.0, (t - FULLER_ENDS) / 0.10))
        rows.append([[bm.verts.new((side * half * (inside + (outside - inside) * past), ey + (sy - ey) * share, ez + (sz - ez) * share)) for share, inside, outside in section] for side in (1, -1)])
    for low, high in zip(rows, rows[1:]):
        for side in (0, 1):
            for k in range(len(section) - 1):
                bm.faces.new((low[side][k], low[side][k + 1], high[side][k + 1], high[side][k]))
        for k in (0, -1):
            bm.faces.new((low[0][k], high[0][k], high[1][k], low[1][k]))
    bm.faces.new([*rows[0][0], *reversed(rows[0][1])])
    tip = bm.verts.new((0.0, edge[-1][1], edge[-1][0]))
    last = [*rows[-1][0], *reversed(rows[-1][1])]
    for a, b in zip(last, last[1:] + last[:1]):
        bm.faces.new((a, b, tip))
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    if bm.calc_volume(signed=True) < 0:
        bmesh.ops.reverse_faces(bm, faces=list(bm.faces))
    return bm
