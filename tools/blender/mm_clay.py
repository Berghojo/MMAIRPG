"""Digital clay: a head is carved from a solid block on a fine grid with a modeller's cuts (contours, planes, wedges, grooves)
and comes out as a mesh with crisp planes. Coordinates are millimetres from the nose tip: x outward (left half, mirrored),
y up, z forward. Every cut is authored; there is no randomness."""
import math

import numpy as np

FAR = 1e3


def smooth_max(a, b, k):
    if k <= 0:
        return np.maximum(a, b)
    h = np.maximum(k - np.abs(a - b), 0.0)
    return np.maximum(a, b) + h * h / (4.0 * k)


def smooth_min(a, b, k):
    return -smooth_max(-a, -b, k)


def polygon_distance(outline, x, y):
    """Signed distance (negative inside) of points to a closed outline."""
    x, y = np.broadcast_arrays(x, y)
    best = np.full(x.shape, 1e12, np.float32)
    inside = np.zeros(x.shape, bool)
    points = [tuple(map(float, p)) for p in outline]
    for (ax, ay), (bx, by) in zip(points, points[1:] + points[:1]):
        ex, ey = bx - ax, by - ay
        wx, wy = x - ax, y - ay
        t = np.clip((wx * ex + wy * ey) / max(ex * ex + ey * ey, 1e-12), 0, 1)
        best = np.minimum(best, (wx - ex * t) ** 2 + (wy - ey * t) ** 2)
        crosses = (ay > y) != (by > y)
        with np.errstate(divide="ignore", invalid="ignore"):
            inside ^= crosses & (x < (bx - ax) * (y - ay) / ((by - ay) if by != ay else 1e-12) + ax)
    return np.where(inside, -np.sqrt(best), np.sqrt(best)).astype(np.float32)


def polyline_distance(points, x, y):
    x, y = np.broadcast_arrays(x, y)
    best = np.full(x.shape, 1e12, np.float32)
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        ex, ey = bx - ax, by - ay
        t = np.clip(((x - ax) * ex + (y - ay) * ey) / max(ex * ex + ey * ey, 1e-12), 0, 1)
        best = np.minimum(best, (x - ax - ex * t) ** 2 + (y - ay - ey * t) ** 2)
    return np.sqrt(best)


def mirrored(outline):
    """Closes a half outline (from the top middle to the bottom middle, x outward) over the middle of the face."""
    return list(outline) + [(-x, y) for x, y in reversed(outline)]


class Relief:
    """Depth z over (x, y) from a hand-set table: rows (y, [z per column x]); straight between the entries, so it is made of planes."""

    def __init__(self, columns, rows):
        rows = sorted(rows)
        self.columns = np.array(columns, float)
        self.heights = np.array([r[0] for r in rows], float)
        self.table = np.array([r[1] for r in rows], float)

    def __call__(self, x, y):
        x = np.clip(np.abs(x), self.columns[0], self.columns[-1])
        y = np.clip(y, self.heights[0], self.heights[-1])
        i = np.clip(np.searchsorted(self.columns, x, side="right") - 1, 0, len(self.columns) - 2)
        j = np.clip(np.searchsorted(self.heights, y, side="right") - 1, 0, len(self.heights) - 2)
        u = (x - self.columns[i]) / (self.columns[i + 1] - self.columns[i])
        v = (y - self.heights[j]) / (self.heights[j + 1] - self.heights[j])
        t = self.table
        return ((t[j, i] * (1 - u) + t[j, i + 1] * u) * (1 - v) + (t[j + 1, i] * (1 - u) + t[j + 1, i + 1] * u) * v).astype(np.float32)


class Clay:
    def __init__(self, low, high, cell):
        self.cell = cell
        self.low = np.array(low, float)
        counts = np.ceil((np.array(high) - self.low) / cell).astype(int) + 1
        self.axes = [(self.low[k] + cell * np.arange(counts[k])).astype(np.float32) for k in range(3)]
        self.d = np.full(tuple(counts), FAR, np.float32)
        self.tone = np.zeros(tuple(counts), np.float32)
        self.locks = 0

    def window(self, low, high):
        ranges = []
        for k in range(3):
            a = int(np.clip(np.searchsorted(self.axes[k], low[k]), 0, len(self.axes[k])))
            b = int(np.clip(np.searchsorted(self.axes[k], high[k]), 0, len(self.axes[k])))
            ranges.append(slice(a, max(a, b)))
        x, y, z = (self.axes[k][ranges[k]] for k in range(3))
        return tuple(ranges), x[:, None, None], y[None, :, None], z[None, None, :]

    def everywhere(self):
        return self.window((-FAR,) * 3, (FAR,) * 3)

    def apply(self, window, shape, how, k):
        if how == "add":
            self.d[window] = smooth_min(self.d[window], shape, k)
        elif how == "cut":
            self.d[window] = smooth_max(self.d[window], -shape, k)
        else:
            self.d[window] = smooth_max(self.d[window], shape, k)

    # ---- tools
    def ball(self, centre, radii, how="add", k=4.0, turn=None):
        radii = np.broadcast_to(np.array(radii, float), 3)
        reach = max(radii) * (1.0 if turn is not None else 0.0) + radii * (turn is None) + 2.5 * k + 3 * self.cell
        w, x, y, z = self.window(np.array(centre) - reach, np.array(centre) + reach)
        q = [x - centre[0], y - centre[1], z - centre[2]]
        if turn is not None:
            axes = np.array(turn, float)
            q = [q[0] * a[0] + q[1] * a[1] + q[2] * a[2] for a in axes]
        q = [c / r for c, r in zip(q, radii)]
        length = np.sqrt(q[0] ** 2 + q[1] ** 2 + q[2] ** 2)
        slope = np.sqrt((q[0] / radii[0]) ** 2 + (q[1] / radii[1]) ** 2 + (q[2] / radii[2]) ** 2)
        self.apply(w, (length * (length - 1.0) / np.maximum(slope, 1e-6)).astype(np.float32), how, k)

    def rod(self, a, b, ra, rb, how="add", k=4.0, flat=1.0):
        """Tapered round bar; `flat` squeezes it in depth."""
        a, b = np.array(a, float), np.array(b, float)
        reach = max(ra, rb) * max(1.0, flat) + 2.5 * k + 3 * self.cell
        w, x, y, z = self.window(np.minimum(a, b) - reach, np.maximum(a, b) + reach)
        e = b - a
        t = np.clip(((x - a[0]) * e[0] + (y - a[1]) * e[1] + (z - a[2]) * e[2]) / (e @ e), 0, 1)
        q = np.sqrt((x - a[0] - e[0] * t) ** 2 + (y - a[1] - e[1] * t) ** 2 + ((z - a[2] - e[2] * t) / flat) ** 2)
        self.apply(w, ((q - (ra + (rb - ra) * t)) * min(1.0, flat)).astype(np.float32), how, k)

    def carve(self, function, low=(-FAR,) * 3, high=(FAR,) * 3, how="add", k=4.0):
        """`function(x, y, z)` gives the signed distance of a shape inside the window."""
        w, x, y, z = self.window(low, high)
        shape = np.broadcast_to(np.asarray(function(x, y, z), np.float32), self.d[w].shape)
        self.apply(w, shape, how, k)

    def line_distance(self, x, y, z, points, view):
        """Distance to a polyline drawn on the front ("front": x, y; both sides) or on the side ("side": z, y)."""
        u, v = (np.abs(x), y) if view == "front" else (z, y)
        return polyline_distance(points, u, v)

    def groove(self, points, width, depth, view="front", where=None):
        """A joint `width` mm wide and `depth` mm deep along a drawn line; `where(x, y, z)` limits it to one side of the head."""
        w, x, y, z = self.everywhere()
        line = self.line_distance(x, y, z, points, view) - width / 2
        d = self.d
        cut = np.maximum(line, -d - depth)
        if where is not None:
            cut = np.maximum(cut, np.where(where(x, y, z), -FAR, FAR))
        self.d = np.maximum(d, -cut)

    def ridge(self, points, width, height, view="front", where=None):
        """A raised band along a drawn line."""
        w, x, y, z = self.everywhere()
        line = self.line_distance(x, y, z, points, view) - width / 2
        band = np.maximum(line, self.d - height)
        if where is not None:
            band = np.maximum(band, np.where(where(x, y, z), -FAR, FAR))
        self.d = np.minimum(self.d, band)

    def copy(self):
        other = object.__new__(Clay)
        other.cell, other.low, other.axes, other.d = self.cell, self.low, self.axes, self.d.copy()
        other.tone, other.locks = self.tone.copy(), self.locks
        return other

    def soften(self, reach):
        """Rounds every edge by about `reach` mm."""
        sigma = reach / self.cell
        n = max(1, int(math.ceil(2.5 * sigma)))
        kernel = np.exp(-0.5 * (np.arange(-n, n + 1) / sigma) ** 2).astype(np.float32)
        kernel /= kernel.sum()
        for axis in range(3):
            padded = np.pad(np.clip(self.d, -40, 40), [(n, n) if k == axis else (0, 0) for k in range(3)], mode="edge")
            size = self.d.shape[axis]
            take = lambda i: padded[tuple(slice(i, i + size) if k == axis else slice(None) for k in range(3))]
            self.d = sum(kernel[i] * take(i) for i in range(2 * n + 1))

    def coarse(self, step):
        """The same shape on every `step`-th grid point, for casts seen from farther away."""
        other = self.copy()
        other.soften(0.35 * step * self.cell)
        other.d = other.d[::step, ::step, ::step] - 0.12 * step * self.cell
        other.tone = other.tone[::step, ::step, ::step]
        other.axes = [axis[::step] for axis in self.axes]
        other.cell = self.cell * step
        return other

    # ---- casting
    def cast(self):
        """Surface of the half block as (points, triangles), closed over the middle plane by mirroring."""
        points, faces = surface_nets(self.d, self.low, self.cell)
        for _ in range(3):
            points -= self.gradient_step(points)
        return points, faces

    def edges(self, points, reach):
        """-1 in creases, +1 on ridges: how far the surface moves when it is rounded by `reach` mm, plus the painted tone of the locks."""
        rounded = self.copy()
        rounded.soften(reach)
        nearest = np.clip(np.round((points - self.low) / self.cell).astype(int), 0, np.array(self.d.shape) - 1)
        return np.clip(rounded.sample(points) / (0.45 * reach) + self.tone[tuple(nearest.T)], -1, 1)

    def sample(self, points):
        q = (points - self.low) / self.cell
        i = np.clip(np.floor(q).astype(int), 0, np.array(self.d.shape) - 2)
        f = q - i
        out = np.zeros(len(points))
        for dx in (0, 1):
            for dy in (0, 1):
                for dz in (0, 1):
                    weight = np.abs(1 - dx - f[:, 0]) * np.abs(1 - dy - f[:, 1]) * np.abs(1 - dz - f[:, 2])
                    out += weight * self.d[i[:, 0] + dx, i[:, 1] + dy, i[:, 2] + dz]
        return out

    def gradient(self, points, step=None):
        e = step or self.cell * 0.6
        return np.stack([self.sample(points + e * axis) - self.sample(points - e * axis) for axis in np.eye(3)], axis=1) / (2 * e)

    def gradient_step(self, points):
        g = self.gradient(points)
        value = self.sample(points)
        length2 = np.maximum((g * g).sum(1), 0.04)
        return np.clip(value / length2, -self.cell, self.cell)[:, None] * g


def surface_nets(d, low, cell):
    inside = d < 0
    nx, ny, nz = d.shape
    corners = [(i, j, k) for i in (0, 1) for j in (0, 1) for k in (0, 1)]
    count = sum(inside[i:nx - 1 + i, j:ny - 1 + j, k:nz - 1 + k].astype(np.int8) for i, j, k in corners)
    active = np.argwhere((count > 0) & (count < 8))
    index = np.full((nx - 1, ny - 1, nz - 1), -1, np.int64)
    index[tuple(active.T)] = np.arange(len(active))
    total, crossings = np.zeros((len(active), 3)), np.zeros(len(active))
    for a in corners:
        for axis in range(3):
            if a[axis]:
                continue
            b = tuple(1 if k == axis else a[k] for k in range(3))
            da = d[tuple((active + a).T)]
            db = d[tuple((active + b).T)]
            crossed = (da < 0) != (db < 0)
            t = np.where(crossed, da / np.where(crossed, da - db, 1), 0)
            point = np.array(a) + t[:, None] * np.eye(3)[axis]
            total += point * crossed[:, None]
            crossings += crossed
    points = low + cell * (active + total / crossings[:, None])
    quads = []
    for axis in range(3):
        u, v = (axis + 1) % 3, (axis + 2) % 3
        step = np.eye(3, dtype=int)
        edge = [slice(1, None)] * 3
        edge[axis] = slice(0, -1)
        a = inside[tuple(edge)]
        shifted = list(edge)
        shifted[axis] = slice(1, None)
        b = inside[tuple(shifted)]
        at = np.argwhere(a != b) + np.array([0 if k == axis else 1 for k in range(3)])
        keep = (at < np.array(index.shape)).all(1)
        at = at[keep]
        outward = inside[tuple(at.T)]
        ring = [index[tuple((at - o).T)] for o in (step[u] * 0, step[u], step[u] + step[v], step[v])]
        q = np.stack(ring, axis=1)
        q = q[(q >= 0).all(1)]
        outward = outward[(np.stack(ring, axis=1) >= 0).all(1)]
        q[~outward] = q[~outward][:, ::-1]
        quads.append(q)
    quads = np.concatenate(quads)
    return points, np.concatenate([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])


def curve_points(points, steps):
    """Catmull-Rom through the rows of `points` (any number of columns)."""
    p = np.array(points, float)
    p = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    out = []
    for i in range(1, len(p) - 2):
        for s in range(steps):
            t = s / steps
            out.append(0.5 * (2 * p[i] + (p[i + 1] - p[i - 1]) * t + (2 * p[i - 1] - 5 * p[i] + 4 * p[i + 1] - p[i + 2]) * t ** 2
                              + (3 * p[i] - p[i - 1] - 3 * p[i + 1] + p[i + 2]) * t ** 3))
    out.append(p[-2])
    return np.array(out)


LOCK_WIDER, LOCK_FLATTER = 1.06, 0.94
LOCK_TONES = (0.10, -0.22, 0.30, -0.05, -0.34, 0.20, -0.14, 0.38, 0.02, -0.28)
NARROW_FACE_TONE, SEAM_TONE, SEAM_WIDTH = -0.22, -0.75, 1.9
BLADE_CREST, BLADE_SHOULDER = -0.30, 0.72


def lock(clay, path, facing, k=0.6, steps=5, ridge=0.75):
    """One carved strand of hair: rows (x, y, z, half width, half height), a blade that lies with its flat side towards `facing`
    (a point inside the head or a function of the position). Its back is cut in two unequal planes that meet in a crest beside
    the middle, so a broad face and a narrow one catch the light. `ridge` 1 is a sharp cut, 0 a round bar."""
    rows = curve_points(path, steps)
    p, w, h = rows[:, :3], np.maximum(rows[:, 3], 0.25), np.maximum(rows[:, 4], 0.25)
    reach = max(w.max(), h.max()) + 3 * clay.cell + 2 * k
    window, x, y, z = clay.window(p.min(0) - reach, p.max(0) + reach)
    best = np.full(np.broadcast_shapes(x.shape, y.shape, z.shape), FAR, np.float32)
    narrow = np.zeros(best.shape, bool)
    for a, b, wa, wb, ha, hb in zip(p, p[1:], w, w[1:], h, h[1:]):
        e = b - a
        length = np.linalg.norm(e)
        if length < 1e-6:
            continue
        e /= length
        middle = (a + b) / 2
        n = middle - (np.array(facing(middle)) if callable(facing) else np.array(facing, float))
        n -= e * (n @ e)
        n /= np.linalg.norm(n)
        s = np.cross(e, n)
        local, lx, ly, lz = clay.window(np.minimum(a, b) - reach, np.maximum(a, b) + reach)
        into = tuple(slice(l.start - o.start, l.stop - o.start) for l, o in zip(local, window))
        q = (lx - a[0], ly - a[1], lz - a[2])
        along = q[0] * e[0] + q[1] * e[1] + q[2] * e[2]
        t = np.clip(along / length, 0, 1)
        off = along - t * length
        up = np.abs(q[0] * n[0] + q[1] * n[1] + q[2] * n[2])
        across = q[0] * s[0] + q[1] * s[1] + q[2] * s[2]
        side = np.abs(across)
        ww, hh = wa + (wb - wa) * t, ha + (hb - ha) * t
        if ridge > 0.5:
            ww, hh = ww * LOCK_WIDER, hh * LOCK_FLATTER
        from_crest = across / ww - BLADE_CREST
        plane = np.where(from_crest > 0, from_crest / (1 - BLADE_CREST), -from_crest / (1 + BLADE_CREST))
        roof = np.maximum(up / hh + BLADE_SHOULDER * plane, side / ww + 0.25 * up / hh)
        bar = np.sqrt((up / hh) ** 2 + (side / ww) ** 2)
        d = (ridge * roof + (1 - ridge) * bar - 1) * np.minimum(ww, hh) * 0.8
        reached = np.sqrt(np.maximum(d, 0) ** 2 + off ** 2) + np.minimum(d, 0)
        narrow[into] = np.where(reached < best[into], from_crest < 0, narrow[into])
        best[into] = np.minimum(best[into], reached)
    below = clay.d[window]
    colour = LOCK_TONES[clay.locks % len(LOCK_TONES)] + NARROW_FACE_TONE * narrow
    seam = np.clip(1 - np.abs(best - below) / SEAM_WIDTH, 0, 1) * (below < 2 * SEAM_WIDTH)
    clay.tone[window] = np.where(best < below, colour, clay.tone[window]) * (1 - seam) + SEAM_TONE * seam
    clay.locks += 1
    clay.apply(window, best, "add", k)


def braid(clay, path, half_width, pads, facing, depth=0.72):
    """A plaited rope along `path` (x, y, z): pads that lean inwards by turns, tapering with half_width (start, end)."""
    line = curve_points(path, 12)
    lengths = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    at = lambda s: np.array([np.interp(s, lengths, line[:, k]) for k in range(3)])
    step = lengths[-1] / pads
    for i in range(pads):
        s = (i + 0.5) * step
        p = at(s)
        way = at(min(s + step, lengths[-1])) - at(max(s - step, 0))
        way /= np.linalg.norm(way)
        n = p - np.array(facing, float)
        n -= way * (n @ way)
        n /= np.linalg.norm(n)
        across = np.cross(way, n)
        w = half_width[0] + (half_width[1] - half_width[0]) * i / max(pads - 1, 1)
        for side in (1, -1):
            shift = (0.0 if side > 0 else 0.5) * step
            outer = p + across * side * w * 0.80 - way * (step * 0.62 - shift) - n * w * 0.05
            middle = p + across * side * w * 0.52 + way * shift + n * w * 0.20
            inner = p - across * side * w * 0.10 + way * (step * 0.55 + shift) + n * w * 0.12
            lock(clay, [(*outer, w * 0.22, w * 0.25), (*middle, w * 0.56, w * depth), (*inner, w * 0.22, w * 0.30)], p - n * w * 3, k=0.4, steps=4, ridge=0.6)
