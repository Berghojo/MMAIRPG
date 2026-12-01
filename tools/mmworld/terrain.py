"""District ground: a natural relief sampled on a grid (fine in the playable core, coarse towards the horizon),
graded by the streets, squares and terraces that the city cut into it.

Grading never moves the natural relief outside a shape's reach: a street sets the ground to its own profile under
the carriageway and blends back over its shoulders; where the hill is too steep to blend, the caller builds a
retaining wall (city.py) and the ground keeps its natural height behind it.
"""

import math

import numpy as np

from .mesh import Mesh


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def value_noise_2d(x, z, scale, seed):
    gx, gz = x / scale, z / scale
    ix, iz = np.floor(gx), np.floor(gz)
    fx, fz = gx - ix, gz - iz

    def h(a, b):
        v = np.sin(a * 127.1 + b * 311.7 + seed * 74.7) * 43758.5453
        return v - np.floor(v)

    ux, uz = fx * fx * (3 - 2 * fx), fz * fz * (3 - 2 * fz)
    a, b = h(ix, iz), h(ix + 1, iz)
    c, d = h(ix, iz + 1), h(ix + 1, iz + 1)
    return (a * (1 - ux) + b * ux) * (1 - uz) + (c * (1 - ux) + d * ux) * uz


def fbm_2d(x, z, scale, octaves, seed):
    out = np.zeros_like(x, dtype=np.float64)
    amp, total = 1.0, 0.0
    for o in range(octaves):
        out += (value_noise_2d(x, z, scale / (2 ** o), seed + o) - 0.5) * amp
        total += amp
        amp *= 0.5
    return out / total


def axis_coords(half_core, half_outer, cell):
    core = np.arange(-half_core, half_core + 1e-6, cell)
    outer = []
    x, step = half_core, cell
    while x < half_outer:
        step *= 1.35
        x = min(half_outer, x + step)
        outer.append(x)
    outer = np.array(outer)
    return np.concatenate([-outer[::-1], core, outer])


def segment_distance(px, pz, ax, az, bx, bz):
    dx, dz = bx - ax, bz - az
    ll = dx * dx + dz * dz
    t = np.clip(((px - ax) * dx + (pz - az) * dz) / max(ll, 1e-9), 0.0, 1.0)
    cx, cz = ax + t * dx, az + t * dz
    return np.hypot(px - cx, pz - cz), t


def point_in_polygon(px, pz, poly):
    inside = np.zeros_like(px, dtype=bool)
    n = len(poly)
    for i in range(n):
        ax, az = poly[i]
        bx, bz = poly[(i + 1) % n]
        cond = (az > pz) != (bz > pz)
        with np.errstate(divide="ignore", invalid="ignore"):
            xint = ax + (pz - az) * (bx - ax) / (bz - az)
        inside ^= cond & (px < xint)
    return inside


def polygon_distance(px, pz, poly):
    d = np.full_like(px, np.inf, dtype=np.float64)
    n = len(poly)
    for i in range(n):
        ax, az = poly[i]
        bx, bz = poly[(i + 1) % n]
        dd, _ = segment_distance(px, pz, ax, az, bx, bz)
        d = np.minimum(d, dd)
    return np.where(point_in_polygon(px, pz, poly), -d, d)


class Terrain:
    def __init__(self, relief, half_core=170.0, half_outer=520.0, cell=1.0):
        self.xs = axis_coords(half_core, half_outer, cell)
        self.zs = self.xs.copy()
        self.X, self.Z = np.meshgrid(self.xs, self.zs)
        self.natural = relief(self.X, self.Z)
        self.h = self.natural.copy()
        self.half_core = half_core

    def _interp(self, grid, x, z):
        x = np.clip(x, self.xs[0], self.xs[-1])
        z = np.clip(z, self.zs[0], self.zs[-1])
        i = np.clip(np.searchsorted(self.xs, x) - 1, 0, len(self.xs) - 2)
        j = np.clip(np.searchsorted(self.zs, z) - 1, 0, len(self.zs) - 2)
        fx = (x - self.xs[i]) / (self.xs[i + 1] - self.xs[i])
        fz = (z - self.zs[j]) / (self.zs[j + 1] - self.zs[j])
        a = grid[j, i] * (1 - fx) + grid[j, i + 1] * fx
        b = grid[j + 1, i] * (1 - fx) + grid[j + 1, i + 1] * fx
        return a * (1 - fz) + b * fz

    def height(self, x, z):
        return float(self._interp(self.h, np.float64(x), np.float64(z)))

    def natural_height(self, x, z):
        return float(self._interp(self.natural, np.float64(x), np.float64(z)))

    def heights(self, x, z):
        return self._interp(self.h, np.asarray(x, np.float64), np.asarray(z, np.float64))

    def _window(self, x0, z0, x1, z1):
        i0 = max(0, np.searchsorted(self.xs, x0) - 1)
        i1 = min(len(self.xs), np.searchsorted(self.xs, x1) + 1)
        j0 = max(0, np.searchsorted(self.zs, z0) - 1)
        j1 = min(len(self.zs), np.searchsorted(self.zs, z1) + 1)
        return slice(j0, j1), slice(i0, i1)

    def grade_corridor(self, pts, heights, half_width, shoulder, blend_limit=None, under=0.08):
        pts = np.asarray(pts, np.float64)
        reach = half_width + shoulder
        x0, z0 = pts[:, 0].min() - reach, pts[:, 1].min() - reach
        x1, z1 = pts[:, 0].max() + reach, pts[:, 1].max() + reach
        sj, si = self._window(x0, z0, x1, z1)
        X, Z, H, N = self.X[sj, si], self.Z[sj, si], self.h[sj, si], self.natural[sj, si]
        best = np.full(X.shape, np.inf)
        level = np.zeros(X.shape)
        for k in range(len(pts) - 1):
            d, t = segment_distance(X, Z, pts[k, 0], pts[k, 1], pts[k + 1, 0], pts[k + 1, 1])
            y = heights[k] + (heights[k + 1] - heights[k]) * t
            closer = d < best
            best = np.where(closer, d, best)
            level = np.where(closer, y, level)
        core = best <= half_width + 0.6
        H[core] = level[core] - under
        band = (~core) & (best < reach)
        w = smoothstep(half_width + 0.6, reach, best)
        blended = level + (N - level) * w
        if blend_limit is not None:
            steep = np.abs(N - level) > blend_limit
            band &= ~steep
            wall_band = (~core) & (best < half_width + 1.6) & steep
            H[wall_band] = np.where(N[wall_band] > level[wall_band], N[wall_band], np.minimum(H[wall_band], level[wall_band] - under))
        H[band] = blended[band]
        self.h[sj, si] = H

    def grade_polygon(self, poly, y, margin=0.6, shoulder=0.0, dig_only=False, under=0.08):
        poly = np.asarray(poly, np.float64)
        reach = margin + shoulder
        sj, si = self._window(poly[:, 0].min() - reach, poly[:, 1].min() - reach, poly[:, 0].max() + reach, poly[:, 1].max() + reach)
        X, Z, H, N = self.X[sj, si], self.Z[sj, si], self.h[sj, si], self.natural[sj, si]
        d = polygon_distance(X, Z, [tuple(p) for p in poly])
        core = d <= margin
        H[core] = np.minimum(H[core], y - under) if dig_only else y - under
        if shoulder > 0:
            band = (~core) & (d < reach)
            w = smoothstep(margin, reach, d)
            H[band] = (y + (N - y) * w)[band]
        self.h[sj, si] = H

    def raise_to(self, poly, y):
        poly = np.asarray(poly, np.float64)
        sj, si = self._window(poly[:, 0].min(), poly[:, 1].min(), poly[:, 0].max(), poly[:, 1].max())
        X, Z, H = self.X[sj, si], self.Z[sj, si], self.h[sj, si]
        inside = point_in_polygon(X, Z, [tuple(p) for p in poly])
        H[inside] = np.maximum(H[inside], y)
        self.h[sj, si] = H

    def normals(self):
        h = self.h
        dx = np.gradient(h, self.xs, axis=1)
        dz = np.gradient(h, self.zs, axis=0)
        n = np.stack([-dx, np.ones_like(h), -dz], axis=-1)
        return n / np.linalg.norm(n, axis=-1, keepdims=True)

    def mesh(self, material_of, skip=None):
        """material_of(x, z, y, slope_cos) -> material name per quad (vectorised); skip(x, z) -> bool mask of holes."""
        rows, cols = self.h.shape
        pos = np.stack([self.X, self.h, self.Z], axis=-1).reshape(-1, 3)
        nrm = self.normals().reshape(-1, 3)
        cx = (self.X[:-1, :-1] + self.X[1:, 1:]) / 2
        cz = (self.Z[:-1, :-1] + self.Z[1:, 1:]) / 2
        cy = (self.h[:-1, :-1] + self.h[1:, 1:] + self.h[:-1, 1:] + self.h[1:, :-1]) / 4
        qn = self.normals()
        slope = (qn[:-1, :-1, 1] + qn[1:, 1:, 1] + qn[:-1, 1:, 1] + qn[1:, :-1, 1]) / 4
        mats = material_of(cx, cz, cy, slope)
        holes = skip(cx, cz) if skip is not None else np.zeros(cx.shape, bool)
        m = Mesh()
        r, c = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
        i0 = (r * cols + c)
        for name in np.unique(mats):
            sel = (mats == name) & ~holes
            if not sel.any():
                continue
            a = i0[sel]
            b, cc, d = a + 1, a + cols + 1, a + cols
            tris = np.stack([a, d, cc, a, cc, b], axis=-1).reshape(-1)
            used, remap = np.unique(tris, return_inverse=True)
            from .textures import MATERIALS
            tile = MATERIALS[str(name)]["tile"]
            uv = np.stack([pos[used, 0] / tile, pos[used, 2] / tile], axis=-1)
            m.raw(str(name), pos[used].tolist(), nrm[used].tolist(), uv.tolist(), remap.tolist())
        return m

    def skirt_ceiling(self, height_fn, material):
        rows, cols = self.h.shape
        ceil = height_fn(self.X, self.Z)
        pos = np.stack([self.X, ceil, self.Z], axis=-1).reshape(-1, 3)
        dx = np.gradient(ceil, self.xs, axis=1)
        dz = np.gradient(ceil, self.zs, axis=0)
        n = np.stack([dx, -np.ones_like(ceil), dz], axis=-1)
        n = (n / np.linalg.norm(n, axis=-1, keepdims=True)).reshape(-1, 3)
        r, c = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
        a = (r * cols + c).reshape(-1)
        tris = np.stack([a, a + 1, a + cols + 1, a, a + cols + 1, a + cols], axis=-1).reshape(-1)
        from .textures import MATERIALS
        tile = MATERIALS[material]["tile"]
        uv = np.stack([pos[:, 0] / tile, pos[:, 2] / tile], axis=-1)
        m = Mesh()
        m.raw(material, pos.tolist(), n.tolist(), uv.tolist(), tris.tolist())
        return m
