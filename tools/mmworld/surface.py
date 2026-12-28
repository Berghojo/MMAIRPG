"""Height queries against written geometry: what is walkable below a point, and how far down a wall reaches."""

import math
from collections import defaultdict

import numpy as np

CELL = 4.0
UPWARD = 0.6
UPRIGHT = 0.05
EDGE_SLACK = 1e-3


def _normals(tris):
    n = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
    return n / np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None]


def _binned(tris, reach=0.0):
    grid = defaultdict(list)
    lo = np.floor((tris[:, :, [0, 2]].min(axis=1) - reach) / CELL).astype(int)
    hi = np.floor((tris[:, :, [0, 2]].max(axis=1) + reach) / CELL).astype(int)
    single = (lo == hi).all(axis=1)
    order = np.flatnonzero(single)
    order = order[np.lexsort((lo[order, 1], lo[order, 0]))]
    if len(order):
        cells = lo[order]
        for part in np.split(order, np.flatnonzero((np.diff(cells, axis=0) != 0).any(axis=1)) + 1):
            grid[tuple(lo[part[0]].tolist())].extend(part.tolist())
    for k in np.flatnonzero(~single).tolist():
        (i0, j0), (i1, j1) = lo[k].tolist(), hi[k].tolist()
        for i in range(i0, i1 + 1):
            for j in range(j0, j1 + 1):
                grid[i, j].append(k)
    return {key: np.asarray(ks) for key, ks in grid.items()}


def _cell(x, z):
    return math.floor(x / CELL), math.floor(z / CELL)


class WalkSurface:
    """Paving, squares, stairs and terraces: the upward triangles of the written structure."""

    def __init__(self, tris):
        self.tris = tris[_normals(tris)[:, 1] > UPWARD] if len(tris) else tris.reshape(0, 3, 3)
        self.grid = _binned(self.tris) if len(self.tris) else {}

    def level(self, x, z, ceiling):
        """Highest surface at (x, z) that is not above the ceiling, or None."""
        ks = self.grid.get(_cell(x, z))
        if ks is None:
            return None
        a, b, c = self.tris[ks, 0], self.tris[ks, 1], self.tris[ks, 2]
        det = (b[:, 2] - c[:, 2]) * (a[:, 0] - c[:, 0]) + (c[:, 0] - b[:, 0]) * (a[:, 2] - c[:, 2])
        det = np.where(np.abs(det) < 1e-9, np.inf, det)
        u = ((b[:, 2] - c[:, 2]) * (x - c[:, 0]) + (c[:, 0] - b[:, 0]) * (z - c[:, 2])) / det
        v = ((c[:, 2] - a[:, 2]) * (x - c[:, 0]) + (a[:, 0] - c[:, 0]) * (z - c[:, 2])) / det
        inside = np.isfinite(det) & (u >= -EDGE_SLACK) & (v >= -EDGE_SLACK) & (u + v <= 1.0 + EDGE_SLACK)
        y = (u * a[:, 1] + v * b[:, 1] + (1.0 - u - v) * c[:, 1])[inside]
        y = y[y <= ceiling]
        return float(y.max()) if len(y) else None


class WallFeet:
    """Lower edges of the upright triangles of the written structure."""

    def __init__(self, tris):
        self.tris = tris[np.abs(_normals(tris)[:, 1]) < UPRIGHT] if len(tris) else tris.reshape(0, 3, 3)
        self.grid = _binned(self.tris, 0.3) if len(self.tris) else {}

    def lowest(self, x, z, reach=0.3):
        """Lowest point of any wall passing within reach of (x, z), or None."""
        ks = self.grid.get(_cell(x, z))
        if ks is None:
            return None
        t = self.tris[ks]
        flat = t[:, :, [0, 2]]
        best = np.full(len(t), np.inf)
        p = np.array([x, z])
        for i in range(3):
            a, e = flat[:, i], flat[:, (i + 1) % 3] - flat[:, i]
            w = np.clip(((p - a) * e).sum(1) / np.maximum((e * e).sum(1), 1e-9), 0.0, 1.0)
            best = np.minimum(best, np.linalg.norm(a + e * w[:, None] - p, axis=1))
        near = best < reach
        return float(t[near, :, 1].min()) if near.any() else None
