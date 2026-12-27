"""The flanks of a ground blade at close-up quality: the outline is curved, and the thickness given at its authored corners
runs evenly from edge to spine over an inner net of points instead of in long slivers."""
import math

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
