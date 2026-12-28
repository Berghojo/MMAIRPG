"""District ground: a natural relief sampled on nested uniform grids (4 m over the whole map and its horizon, 2 m over
the town, 1 m over the old core), graded by the streets, squares and terraces that the city cut into it.

Every cell is split along its (i,j)-(i+1,j+1) diagonal exactly like engine/world/terrain_grid.cpp, so the heights the
layouts place things on are the heights the engine draws and walks on. Grading writes into every layer it touches;
before export the border ring of each finer layer is made to follow the coarser one so the nested grids meet without
cracks.

Grading never moves the natural relief outside a shape's reach: a street sets the ground to its own profile under
the carriageway and blends back over its shoulders; where the hill is too steep to blend, the caller builds a
retaining wall (city.py) and the ground keeps its natural height behind it.
"""

import math
import os

import numpy as np

ALIGN = 16.0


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


def ridged_2d(x, z, scale, octaves, seed):
    out = np.zeros_like(x, dtype=np.float64)
    amp, total = 1.0, 0.0
    for o in range(octaves):
        n = 1.0 - np.abs(value_noise_2d(x, z, scale / (2 ** o), seed + 31 * o) * 2.0 - 1.0)
        out += n * n * amp
        total += amp
        amp *= 0.5
    return out / total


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


def _aligned(rect, pad=0.0):
    x0, z0, x1, z1 = rect
    return (math.floor((x0 - pad) / ALIGN) * ALIGN, math.floor((z0 - pad) / ALIGN) * ALIGN,
            math.ceil((x1 + pad) / ALIGN) * ALIGN, math.ceil((z1 + pad) / ALIGN) * ALIGN)


class Layer:
    def __init__(self, rect, cell, relief):
        self.x0, self.z0, x1, z1 = rect
        self.cell = cell
        self.cols = int(round((x1 - self.x0) / cell)) + 1
        self.rows = int(round((z1 - self.z0) / cell)) + 1
        self.xs = self.x0 + np.arange(self.cols) * cell
        self.zs = self.z0 + np.arange(self.rows) * cell
        self.natural = np.empty((self.rows, self.cols))
        for j0 in range(0, self.rows, 256):
            X, Z = np.meshgrid(self.xs, self.zs[j0:j0 + 256])
            self.natural[j0:j0 + 256] = relief(X, Z)
        self.h = self.natural.copy()
        self.ceil = np.full((self.rows, self.cols), np.inf)
        self.pad = max(0.6, cell * 0.7)

    @property
    def x1(self):
        return self.xs[-1]

    @property
    def z1(self):
        return self.zs[-1]

    def inside(self, x, z, margin=0.0):
        return (x >= self.x0 + margin) & (x <= self.x1 - margin) & (z >= self.z0 + margin) & (z <= self.z1 - margin)

    def sample(self, grid, x, z):
        gx = np.clip((x - self.x0) / self.cell, 0.0, self.cols - 1 - 1e-6)
        gz = np.clip((z - self.z0) / self.cell, 0.0, self.rows - 1 - 1e-6)
        i = np.minimum(gx.astype(np.int64), self.cols - 2)
        j = np.minimum(gz.astype(np.int64), self.rows - 2)
        fx, fz = gx - i, gz - j
        ha, hb = grid[j, i], grid[j, i + 1]
        hc, hd = grid[j + 1, i + 1], grid[j + 1, i]
        upper = ha + fz * (hd - ha) + fx * (hc - hd)
        lower = ha + fx * (hb - ha) + fz * (hc - hb)
        return np.where(fz >= fx, upper, lower)

    def sample_scalar(self, grid, x, z):
        gx = (x - self.x0) / self.cell
        if gx < 0.0:
            gx = 0.0
        elif gx > self.cols - 1 - 1e-6:
            gx = self.cols - 1 - 1e-6
        gz = (z - self.z0) / self.cell
        if gz < 0.0:
            gz = 0.0
        elif gz > self.rows - 1 - 1e-6:
            gz = self.rows - 1 - 1e-6
        i = int(gx)
        if i > self.cols - 2:
            i = self.cols - 2
        j = int(gz)
        if j > self.rows - 2:
            j = self.rows - 2
        fx, fz = gx - i, gz - j
        ha = float(grid[j, i])
        hc = float(grid[j + 1, i + 1])
        if fz >= fx:
            hd = float(grid[j + 1, i])
            return ha + fz * (hd - ha) + fx * (hc - hd)
        hb = float(grid[j, i + 1])
        return ha + fx * (hb - ha) + fz * (hc - hb)

    def window(self, x0, z0, x1, z1):
        i0 = max(0, int(math.floor((x0 - self.x0) / self.cell)))
        i1 = min(self.cols, int(math.ceil((x1 - self.x0) / self.cell)) + 1)
        j0 = max(0, int(math.floor((z0 - self.z0) / self.cell)))
        j1 = min(self.rows, int(math.ceil((z1 - self.z0) / self.cell)) + 1)
        if i1 <= i0 or j1 <= j0:
            return None
        return slice(j0, j1), slice(i0, i1)

    def grid_xz(self, sj, si):
        return np.meshgrid(self.xs[si], self.zs[sj])

    def normals_y(self):
        dx = np.gradient(self.h, self.cell, axis=1)
        dz = np.gradient(self.h, self.cell, axis=0)
        return 1.0 / np.sqrt(dx * dx + dz * dz + 1.0)


class Terrain:
    """Nested height grids. `bounds` is the playable map; the coarse layer reaches `margin` beyond it for the horizon,
    `urban` (2 m) and `core` (1 m) are optional finer rectangles inside."""

    def __init__(self, relief, bounds=(-150.0, -150.0, 150.0, 150.0), urban=None, core=None, margin=None, coarse=4.0):
        margin = 180.0 if margin is None else margin
        rects = [(_aligned(bounds, margin), coarse)]
        if urban is not None:
            rects.append((_aligned(urban), 2.0))
        rects.append((_aligned(core if core is not None else bounds, 24.0 if core is None else 0.0), 1.0))
        self.relief = relief
        self.layers = [Layer(r, c, relief) for r, c in rects]
        self.clearances = []
        self.building_holes = []

    def _finest(self, x, z):
        out = np.zeros(np.shape(x), np.int64)
        for k, l in enumerate(self.layers[1:], start=1):
            out = np.where(l.inside(x, z), k, out)
        return out

    def _query(self, attr, x, z):
        x = np.asarray(x, np.float64)
        z = np.asarray(z, np.float64)
        which = self._finest(x, z)
        out = np.zeros(np.shape(x))
        for k, l in enumerate(self.layers):
            sel = which == k
            if np.any(sel):
                out = np.where(sel, l.sample(getattr(l, attr), x, z), out)
        return out

    def _query_scalar(self, attr, x, z):
        fx, fz = float(x), float(z)
        chosen = self.layers[0]
        for l in self.layers[1:]:
            if l.x0 <= fx <= l.x1 and l.z0 <= fz <= l.z1:
                chosen = l
        return chosen.sample_scalar(getattr(chosen, attr), fx, fz)

    def height(self, x, z):
        return self._query_scalar("h", x, z)

    def natural_height(self, x, z):
        return self._query_scalar("natural", x, z)

    def heights(self, x, z):
        return self._query("h", x, z)

    def natural_heights(self, x, z):
        return self._query("natural", x, z)

    def grade_corridor(self, pts, heights, half_width, shoulder, blend_limit=None, under=0.18, record=True):
        pts = np.asarray(pts, np.float64)
        heights = np.asarray(heights, np.float64)
        if record:
            self.clearances.append(("corridor", pts.copy(), heights.copy(), float(half_width), float(max(under, 0.20))))
        for l in self.layers:
            pad = l.pad
            reach = half_width + max(shoulder, pad + 0.5)
            win = l.window(pts[:, 0].min() - reach, pts[:, 1].min() - reach, pts[:, 0].max() + reach, pts[:, 1].max() + reach)
            if win is None:
                continue
            sj, si = win
            rows, cols = sj.stop - sj.start, si.stop - si.start
            best = np.full((rows, cols), np.inf)
            level = np.zeros((rows, cols))
            for k0 in range(0, len(pts) - 1, 12):
                chunk = pts[k0:k0 + 13]
                sub = l.window(chunk[:, 0].min() - reach, chunk[:, 1].min() - reach, chunk[:, 0].max() + reach, chunk[:, 1].max() + reach)
                if sub is None:
                    continue
                bj = slice(sub[0].start - sj.start, sub[0].stop - sj.start)
                bi = slice(sub[1].start - si.start, sub[1].stop - si.start)
                X, Z = l.grid_xz(*sub)
                B, L = best[bj, bi], level[bj, bi]
                for k in range(k0, min(k0 + 12, len(pts) - 1)):
                    d, t = segment_distance(X, Z, pts[k, 0], pts[k, 1], pts[k + 1, 0], pts[k + 1, 1])
                    closer = d < B
                    B = np.where(closer, d, B)
                    L = np.where(closer, heights[k] + (heights[k + 1] - heights[k]) * t, L)
                best[bj, bi], level[bj, bi] = B, L
            H, N, C = l.h[sj, si], l.natural[sj, si], l.ceil[sj, si]
            core_r = half_width + pad
            core = best <= core_r
            target = level - under
            C[core] = np.minimum(C[core], target[core])
            H[core] = np.minimum(target[core], C[core])
            band = (~core) & (best < half_width + shoulder)
            w = smoothstep(core_r, half_width + shoulder, best)
            blended = level + (N - level) * w
            if blend_limit is not None:
                steep = np.abs(N - level) > blend_limit
                band &= ~steep
                wall_band = (~core) & (best < core_r + 1.0) & steep
                H[wall_band] = np.where(N[wall_band] > level[wall_band], N[wall_band], np.minimum(H[wall_band], target[wall_band]))
            H[band] = blended[band]
            H = np.minimum(H, C)
            l.h[sj, si] = H
            l.ceil[sj, si] = C

    def grade_polygon(self, poly, y, margin=0.6, shoulder=0.0, dig_only=False, under=0.18, record=True, hole=False, narrowed=None):
        """`narrowed(x, z)` gives the shoulder width at a place where it is less than `shoulder`."""
        poly = np.asarray(poly, np.float64)
        ring = [tuple(p) for p in poly]
        if record:
            self.clearances.append(("polygon", ring, float(y), float(margin), float(max(under, 0.22))))
        if hole:
            self.building_holes.append(ring)
        for l in self.layers:
            m = max(margin, l.pad if not dig_only else margin + l.cell * 0.65)
            reach = m + shoulder
            win = l.window(poly[:, 0].min() - reach, poly[:, 1].min() - reach, poly[:, 0].max() + reach, poly[:, 1].max() + reach)
            if win is None:
                continue
            X, Z = l.grid_xz(*win)
            H, N, C = l.h[win], l.natural[win], l.ceil[win]
            d = polygon_distance(X, Z, ring)
            core = d <= m
            target = y - under
            C[core] = np.minimum(C[core], target)
            H[core] = np.minimum(H[core], target) if dig_only else np.minimum(target, C[core])
            if shoulder > 0:
                outer = reach if narrowed is None else m + narrowed(X, Z)
                band = (~core) & (d < outer)
                w = smoothstep(m, outer, d)
                H[band] = (y + (N - y) * w)[band]
            H = np.minimum(H, C)
            l.h[win] = H
            l.ceil[win] = C

    def recess_triangles(self, v0, v1, v2, clearance=0.10):
        """Lowers every terrain vertex belonging to a cell overlapped by an upward-facing triangle (v0, v1, v2)
        so terrain triangles stay at least `clearance` metres below the paved surface."""
        if len(v0) == 0:
            return
        v0 = np.asarray(v0, np.float64)
        v1 = np.asarray(v1, np.float64)
        v2 = np.asarray(v2, np.float64)
        n = np.cross(v1 - v0, v2 - v0)
        norm = np.linalg.norm(n, axis=1)
        valid = (norm > 1e-5) & (n[:, 1] / np.maximum(norm, 1e-9) > 0.5)
        if not np.any(valid):
            return
        v0, v1, v2, n = v0[valid], v1[valid], v2[valid], n[valid]
        ax = -n[:, 0] / n[:, 1]
        az = -n[:, 2] / n[:, 1]
        p0 = v0[:, 1] - ax * v0[:, 0] - az * v0[:, 2]

        def edge_inward(P, Q, R):
            nx, nz = -(Q[:, 2] - P[:, 2]), Q[:, 0] - P[:, 0]
            flip = (nx * (R[:, 0] - P[:, 0]) + nz * (R[:, 2] - P[:, 2])) < 0.0
            return P[:, 0], P[:, 2], np.where(flip, -nx, nx), np.where(flip, -nz, nz)

        edges = (edge_inward(v0, v1, v2), edge_inward(v1, v2, v0), edge_inward(v2, v0, v1))
        min_x = np.minimum(np.minimum(v0[:, 0], v1[:, 0]), v2[:, 0]) - 1e-4
        max_x = np.maximum(np.maximum(v0[:, 0], v1[:, 0]), v2[:, 0]) + 1e-4
        min_z = np.minimum(np.minimum(v0[:, 2], v1[:, 2]), v2[:, 2]) - 1e-4
        max_z = np.maximum(np.maximum(v0[:, 2], v1[:, 2]), v2[:, 2]) + 1e-4

        for l in self.layers:
            c = l.cell
            i0 = np.floor((min_x - l.x0) / c).astype(np.int64)
            i1 = np.floor((max_x - l.x0) / c).astype(np.int64)
            j0 = np.floor((min_z - l.z0) / c).astype(np.int64)
            j1 = np.floor((max_z - l.z0) / c).astype(np.int64)
            in_l = (i1 >= 0) & (i0 <= l.cols - 2) & (j1 >= 0) & (j0 <= l.rows - 2)
            if not np.any(in_l):
                continue
            tids = np.nonzero(in_l)[0]
            i0 = np.clip(i0[tids], 0, l.cols - 2)
            i1 = np.clip(i1[tids], 0, l.cols - 2)
            j0 = np.clip(j0[tids], 0, l.rows - 2)
            j1 = np.clip(j1[tids], 0, l.rows - 2)
            wi = i1 - i0 + 1
            counts = wi * (j1 - j0 + 1)
            cum = np.cumsum(counts)
            chunk_starts = [0]
            while chunk_starts[-1] < len(tids):
                base = cum[chunk_starts[-1] - 1] if chunk_starts[-1] > 0 else 0
                nxt = int(np.searchsorted(cum, base + 500_000, side="right"))
                chunk_starts.append(nxt if nxt > chunk_starts[-1] else chunk_starts[-1] + 1)

            for s0, s1 in zip(chunk_starts[:-1], chunk_starts[1:]):
                ctids = tids[s0:s1]
                ci0, cj0 = i0[s0:s1], j0[s0:s1]
                cwi, ccnt = wi[s0:s1], counts[s0:s1]
                rep_tri = np.repeat(ctids, ccnt)
                offsets = np.cumsum(ccnt) - ccnt
                local = np.arange(len(rep_tri), dtype=np.int64) - np.repeat(offsets, ccnt)
                rep_wi = np.repeat(cwi, ccnt)
                ci = np.repeat(ci0, ccnt) + (local % rep_wi)
                cj = np.repeat(cj0, ccnt) + (local // rep_wi)
                cx0, cz0 = l.x0 + ci * c, l.z0 + cj * c
                cx1, cz1 = cx0 + c, cz0 + c

                hit = np.ones(len(rep_tri), dtype=bool)
                for ex, ez, nx, nz in edges:
                    tnx, tnz = nx[rep_tri], nz[rep_tri]
                    bx = np.where(tnx >= 0.0, cx1, cx0)
                    bz = np.where(tnz >= 0.0, cz1, cz0)
                    hit &= (tnx * (bx - ex[rep_tri]) + tnz * (bz - ez[rep_tri])) >= -1e-6
                if not np.any(hit):
                    continue
                htri = rep_tri[hit]
                hi, hj = ci[hit], cj[hit]
                hx0, hz0 = cx0[hit], cz0[hit]
                tax, taz, tp0 = ax[htri], az[htri], p0[htri] - clearance
                for di, dx in ((0, 0.0), (1, c)):
                    for dj, dz in ((0, 0.0), (1, c)):
                        np.minimum.at(l.ceil, (hj + dj, hi + di), tp0 + tax * (hx0 + dx) + taz * (hz0 + dz))
            l.h = np.minimum(l.h, l.ceil)

    def recess_mesh(self, mesh, materials=None, clearance=0.10, min_ny=0.7):
        v0s, v1s, v2s = [], [], []
        for mat, part in mesh.parts.items():
            if (materials is not None and mat not in materials) or not part.idx:
                continue
            pos = np.asarray(part.pos, np.float64).reshape(-1, 3)
            tri = np.asarray(part.idx, np.int64).reshape(-1, 3)
            a, b, c = pos[tri[:, 0]], pos[tri[:, 1]], pos[tri[:, 2]]
            n = np.cross(b - a, c - a)
            norm = np.linalg.norm(n, axis=1)
            up = (norm > 1e-5) & (n[:, 1] / np.maximum(norm, 1e-9) > min_ny)
            if np.any(up):
                v0s.append(a[up])
                v1s.append(b[up])
                v2s.append(c[up])
        if v0s:
            self.recess_triangles(np.concatenate(v0s), np.concatenate(v1s), np.concatenate(v2s), clearance=clearance)

    def raise_to(self, poly, y):
        poly = np.asarray(poly, np.float64)
        ring = [tuple(p) for p in poly]
        for l in self.layers:
            win = l.window(poly[:, 0].min(), poly[:, 1].min(), poly[:, 0].max(), poly[:, 1].max())
            if win is None:
                continue
            X, Z = l.grid_xz(*win)
            H = l.h[win]
            inside = point_in_polygon(X, Z, ring)
            H[inside] = np.maximum(H[inside], y)
            l.h[win] = H

    def enforce_clearances(self):
        for entry in self.clearances:
            kind = entry[0]
            if kind == "corridor":
                _, pts, heights, half_width, under = entry
                for l in self.layers:
                    reach = half_width + l.cell * 1.45
                    for k0 in range(0, len(pts) - 1, 12):
                        chunk = pts[k0:k0 + 13]
                        sub = l.window(chunk[:, 0].min() - reach, chunk[:, 1].min() - reach, chunk[:, 0].max() + reach, chunk[:, 1].max() + reach)
                        if sub is None:
                            continue
                        X, Z = l.grid_xz(*sub)
                        best = np.full(X.shape, np.inf)
                        level = np.zeros(X.shape)
                        for k in range(k0, min(k0 + 12, len(pts) - 1)):
                            d, t = segment_distance(X, Z, pts[k, 0], pts[k, 1], pts[k + 1, 0], pts[k + 1, 1])
                            closer = d < best
                            best = np.where(closer, d, best)
                            level = np.where(closer, heights[k] + (heights[k + 1] - heights[k]) * t, level)
                        mask = best <= reach
                        if np.any(mask):
                            H = l.h[sub]
                            H[mask] = np.minimum(H[mask], level[mask] - under)
                            l.h[sub] = H
            elif kind == "polygon":
                _, ring, y, margin, under = entry
                poly = np.asarray(ring, np.float64)
                for l in self.layers:
                    reach = max(margin, 0.3) + l.cell * 1.45
                    win = l.window(poly[:, 0].min() - reach, poly[:, 1].min() - reach, poly[:, 0].max() + reach, poly[:, 1].max() + reach)
                    if win is None:
                        continue
                    X, Z = l.grid_xz(*win)
                    d = polygon_distance(X, Z, ring)
                    mask = d <= reach
                    if np.any(mask):
                        H = l.h[win]
                        H[mask] = np.minimum(H[mask], y - under)
                        l.h[win] = H

    def stitch(self):
        for k in range(len(self.layers) - 1, 0, -1):
            fine, coarse = self.layers[k], self.layers[k - 1]
            r = int(round(coarse.cell / fine.cell))
            ci0 = int(round((fine.x0 - coarse.x0) / coarse.cell))
            cj0 = int(round((fine.z0 - coarse.z0) / coarse.cell))
            nci = (fine.cols - 1) // r
            ncj = (fine.rows - 1) // r
            for edge in (0, fine.rows - 1):
                cj = cj0 + edge // r
                sc = np.minimum(fine.ceil[edge, ::r], coarse.ceil[cj, ci0:ci0 + nci + 1])
                for s in range(1, r):
                    mid = fine.ceil[edge, s::r]
                    sc[:-1] = np.minimum(sc[:-1], mid)
                    sc[1:] = np.minimum(sc[1:], mid)
                fine.ceil[edge, ::r] = sc
                coarse.ceil[cj, ci0:ci0 + nci + 1] = sc
            for edge in (0, fine.cols - 1):
                ci = ci0 + edge // r
                sc = np.minimum(fine.ceil[::r, edge], coarse.ceil[cj0:cj0 + ncj + 1, ci])
                for s in range(1, r):
                    mid = fine.ceil[s::r, edge]
                    sc[:-1] = np.minimum(sc[:-1], mid)
                    sc[1:] = np.minimum(sc[1:], mid)
                fine.ceil[::r, edge] = sc
                coarse.ceil[cj0:cj0 + ncj + 1, ci] = sc
            for row_e in (0, fine.rows - 1):
                for col_e in (0, fine.cols - 1):
                    cval = min(fine.ceil[row_e, col_e], coarse.ceil[cj0 + row_e // r, ci0 + col_e // r])
                    fine.ceil[row_e, col_e] = cval
                    coarse.ceil[cj0 + row_e // r, ci0 + col_e // r] = cval
            for edge in (0, fine.rows - 1):
                cj = cj0 + edge // r
                shared = np.minimum(np.minimum(fine.h[edge, ::r], fine.ceil[edge, ::r]), coarse.h[cj, ci0:ci0 + nci + 1])
                coarse.h[cj, ci0:ci0 + nci + 1] = shared
                idx = np.arange(fine.cols)
                fine.h[edge] = np.interp(idx, idx[::r], shared)
            for edge in (0, fine.cols - 1):
                ci = ci0 + edge // r
                shared = np.minimum(np.minimum(fine.h[::r, edge], fine.ceil[::r, edge]), coarse.h[cj0:cj0 + ncj + 1, ci])
                coarse.h[cj0:cj0 + ncj + 1, ci] = shared
                idx = np.arange(fine.rows)
                fine.h[:, edge] = np.interp(idx, idx[::r], shared)

    def _building_hole_mask(self, l):
        holes = np.zeros((l.rows - 1, l.cols - 1), dtype=bool)
        if not self.building_holes:
            return holes
        cx = (l.xs[:-1] + l.cell * 0.5)[None, :].repeat(l.rows - 1, 0)
        cz = (l.zs[:-1] + l.cell * 0.5)[:, None].repeat(l.cols - 1, 1)
        inset = l.cell * 0.52
        for ring in self.building_holes:
            poly = np.asarray(ring, np.float64)
            win = l.window(poly[:, 0].min(), poly[:, 1].min(), poly[:, 0].max(), poly[:, 1].max())
            if win is None:
                continue
            sj = slice(win[0].start, min(win[0].stop, l.rows - 1))
            si = slice(win[1].start, min(win[1].stop, l.cols - 1))
            if sj.stop <= sj.start or si.stop <= si.start:
                continue
            d = polygon_distance(cx[sj, si], cz[sj, si], ring)
            holes[sj, si] |= d <= -inset
        return holes

    def export(self, out_dir, prefix, material_of, skip=None):
        from PIL import Image
        self.enforce_clearances()
        self.stitch()
        mats_per_layer = []
        names = set()
        for l in self.layers:
            cx = (l.xs[:-1] + l.cell / 2)[None, :].repeat(l.rows - 1, 0)
            cz = (l.zs[:-1] + l.cell / 2)[:, None].repeat(l.cols - 1, 1)
            cy = (l.h[:-1, :-1] + l.h[1:, 1:] + l.h[:-1, 1:] + l.h[1:, :-1]) / 4
            ny = l.normals_y()
            slope = (ny[:-1, :-1] + ny[1:, 1:] + ny[:-1, 1:] + ny[1:, :-1]) / 4
            mats = np.asarray(material_of(cx, cz, cy, slope)).astype(str)
            holes = skip(cx, cz) if skip is not None else np.zeros(cx.shape, bool)
            holes |= self._building_hole_mask(l)
            mats_per_layer.append((mats, holes))
            names.update(np.unique(mats).tolist())
        materials = sorted(names)
        index = {n: i for i, n in enumerate(materials)}
        layers = []
        os.makedirs(out_dir, exist_ok=True)
        for k, (l, (mats, holes)) in enumerate(zip(self.layers, mats_per_layer)):
            lo, hi = float(l.h.min()), float(l.h.max())
            step = max((hi - lo) / 65000.0, 0.002)
            q = np.clip(np.round((l.h - lo) / step), 0, 65535).astype(np.uint32)
            img = np.zeros((l.rows, l.cols, 4), np.uint8)
            img[..., 0] = (q >> 8).astype(np.uint8)
            img[..., 1] = (q & 255).astype(np.uint8)
            m = np.zeros((l.rows, l.cols), np.uint8)
            lut = np.vectorize(index.get, otypes=[np.uint8])
            m[:-1, :-1] = lut(mats)
            m[-1, :] = m[-2 if l.rows > 1 else -1, :]
            m[:, -1] = m[:, -2 if l.cols > 1 else -1]
            img[..., 2] = m
            img[..., 3] = 255
            img[:-1, :-1, 3] = np.where(holes, 0, 255)
            name = f"{prefix}{k}.png"
            Image.fromarray(img, "RGBA").save(os.path.join(out_dir, name), optimize=True)
            l.h = lo + q.astype(np.float64) * step
            layers.append({"png": name, "x0": float(l.x0), "z0": float(l.z0), "cell": float(l.cell), "minY": lo, "step": step,
                           "cols": l.cols, "rows": l.rows})
        return materials, layers

    def extent(self):
        l = self.layers[0]
        return float(l.x0), float(l.z0), float(l.x1), float(l.z1)
