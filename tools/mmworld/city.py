"""Streets, squares, stairs, multi-arch viaduct bridges, skybridges and retaining walls for hand-authored districts.

Every surface grades the terrain below itself and registers strict clearance so terrain never clips through streets,
plazas, stairs, or bridge approaches. Zero invisible collision walls.
"""

import math

import numpy as np

from .retaining import PARAPET, RetainingWall
from .paving import PAVED, SQUARES, pave_square, pave_street

WALL_THICK = 0.6
CURB = 0.45
CORRIDOR_MARGIN = 0.4
SKYBRIDGE_END_TRIM = 1.0
STAIR_CHEEK_REACH = 0.64
JUNCTION_LIFT = 0.02
JUNCTION_END_REACH = 3.0
JUNCTION_FADE = 45.0
JUNCTION_MAX_GRADE = 0.22


def resample(pts, spacing):
    out = [np.asarray(pts[0], np.float64)]
    for k in range(len(pts) - 1):
        a, b = np.asarray(pts[k], np.float64), np.asarray(pts[k + 1], np.float64)
        n = max(1, int(math.ceil(np.linalg.norm(b[:2] - a[:2]) / spacing)))
        for t in range(1, n + 1):
            out.append(a + (b - a) * t / n)
    return np.array(out)


def chaikin(pts, rounds=2):
    p = [tuple(q) for q in pts]
    for _ in range(rounds):
        q = [p[0]]
        for i in range(len(p) - 1):
            a, b = np.asarray(p[i]), np.asarray(p[i + 1])
            q.append(tuple(a * 0.75 + b * 0.25))
            q.append(tuple(a * 0.25 + b * 0.75))
        q.append(p[-1])
        p = q
    return p


def profile(terrain, pts2d, max_grade, ends=None, offset=0.0):
    xs, zs = pts2d[:, 0], pts2d[:, 1]
    y = terrain.heights(xs, zs) + offset
    for _ in range(3):
        y = np.convolve(np.pad(y, 3, mode="edge"), np.ones(7) / 7, mode="valid")
    seg = np.hypot(np.diff(xs), np.diff(zs))
    cum = np.concatenate([[0.0], np.cumsum(seg)])
    total = max(float(cum[-1]), 1e-6)
    u = cum / total
    if ends is not None:
        d0 = (ends[0] - y[0]) if ends[0] is not None else 0.0
        d1 = (ends[1] - y[-1]) if ends[1] is not None else 0.0
        if ends[0] is not None and ends[1] is not None:
            y = y + d0 * (1.0 - u) + d1 * u
            max_grade = max(max_grade, abs(ends[1] - ends[0]) / total + 0.01)
        elif ends[0] is not None:
            y = y + d0 * np.exp(-3.0 * u)
        elif ends[1] is not None:
            y = y + d1 * np.exp(-3.0 * (1.0 - u))
    for _ in range(max(12, len(y) // 2)):
        prev = y.copy()
        if ends is not None and ends[0] is not None:
            y[0] = ends[0]
        for i in range(1, len(y)):
            y[i] = np.clip(y[i], y[i - 1] - max_grade * seg[i - 1], y[i - 1] + max_grade * seg[i - 1])
        if ends is not None and ends[1] is not None:
            y[-1] = ends[1]
        for i in range(len(y) - 2, -1, -1):
            y[i] = np.clip(y[i], y[i + 1] - max_grade * seg[i], y[i + 1] + max_grade * seg[i])
        if np.max(np.abs(y - prev)) < 1e-4:
            break
    return y


def _crossings(p2, cum, other):
    """Where polyline p2 crosses another street: (arc length on p2, height of the other street, index of its nearest point)."""
    a, r = p2[:-1], np.diff(p2, axis=0)
    c, s = other.pts[:-1], np.diff(other.pts, axis=0)
    lo, hi = p2.min(axis=0), p2.max(axis=0)
    near = np.nonzero(np.all((np.maximum(c, c + s) >= lo) & (np.minimum(c, c + s) <= hi), axis=1))[0]
    if len(near) == 0:
        return []
    c, s = c[near], s[near]
    det = r[:, None, 0] * s[None, :, 1] - r[:, None, 1] * s[None, :, 0]
    det = np.where(np.abs(det) < 1e-9, np.inf, det)
    dx, dz = c[None, :, 0] - a[:, None, 0], c[None, :, 1] - a[:, None, 1]
    t = (dx * s[None, :, 1] - dz * s[None, :, 0]) / det
    u = (dx * r[:, None, 1] - dz * r[:, None, 0]) / det
    out = []
    for i, k in zip(*np.nonzero((t >= 0.0) & (t <= 1.0) & (u >= 0.0) & (u <= 1.0) & np.isfinite(det))):
        j = int(near[k])
        level = other.y[j] + (other.y[j + 1] - other.y[j]) * u[i, k]
        out.append((float(cum[i] + t[i, k] * (cum[i + 1] - cum[i])), float(level), j + int(u[i, k] > 0.5)))
    return out


def _end_contact(point, other, reach):
    dist = np.hypot(other.pts[:, 0] - point[0], other.pts[:, 1] - point[1])
    j = int(np.argmin(dist))
    return (float(other.y[j]), j) if dist[j] < other.width / 2 + reach else None


def street_junctions(d, p2, width):
    """Every contact of a planned street with the streets already laid: (arc length, height, half width, street, point index)."""
    cum = np.concatenate([[0.0], np.cumsum(np.hypot(np.diff(p2[:, 0]), np.diff(p2[:, 1])))])
    lo, hi = p2.min(axis=0) - 12.0, p2.max(axis=0) + 12.0
    found = []
    for other in d.streets_near(lo[0], lo[1], hi[0], hi[1]):
        crossings = _crossings(p2, cum, other)
        found += [(s, y, other.width / 2, other, j) for s, y, j in crossings]
        for end, s in ((p2[0], 0.0), (p2[-1], float(cum[-1]))):
            if any(abs(s - q[0]) < other.width for q in crossings):
                continue
            contact = _end_contact(end, other, JUNCTION_END_REACH)
            if contact is not None:
                found.append((s, contact[0], other.width / 2, other, contact[1]))
    return sorted(found, key=lambda q: q[0])


def meet_junctions(p2, y, junctions, ends):
    """Bends a street profile so it runs level through every street it crosses instead of passing above or below it."""
    cum = np.concatenate([[0.0], np.cumsum(np.hypot(np.diff(p2[:, 0]), np.diff(p2[:, 1])))])
    total = float(cum[-1])
    fixed = [(s, level + JUNCTION_LIFT, half) for s, level, half, _, _ in junctions]
    if ends is not None and ends[0] is not None:
        fixed = [(0.0, float(ends[0]), 0.0)] + [q for q in fixed if q[0] > 1.0]
    if ends is not None and ends[1] is not None:
        fixed = [q for q in fixed if q[0] < total - 1.0] + [(total, float(ends[1]), 0.0)]
    pins = []
    for k, (s, level, half) in enumerate(fixed):
        before = fixed[k - 1][0] + fixed[k - 1][2] if k > 0 else 0.0
        after = fixed[k + 1][0] - fixed[k + 1][2] if k + 1 < len(fixed) else total
        if s - half > before:
            pins.append((s - half, level))
        pins.append((s, level))
        if s + half < after:
            pins.append((s + half, level))
    if not pins:
        return y
    at = np.array([p[0] for p in pins])
    delta = np.array([p[1] for p in pins]) - np.interp(at, cum, y)
    shift = np.interp(cum, at, delta)
    shift = np.where(cum < at[0], delta[0] * np.exp(-(at[0] - cum) / JUNCTION_FADE), shift)
    shift = np.where(cum > at[-1], delta[-1] * np.exp(-(cum - at[-1]) / JUNCTION_FADE), shift)
    return y + shift


def edge_offsets(pts):
    n = len(pts)
    normals = np.zeros((n, 2))
    for i in range(n):
        a = pts[max(0, i - 1)]
        b = pts[min(n - 1, i + 1)]
        d = b[:2] - a[:2]
        d /= max(np.linalg.norm(d), 1e-9)
        normals[i] = (-d[1], d[0])
    return normals


class Street:
    def __init__(self, d, pts, width, heights=None, material="cobble", max_grade=0.11, curb="flagstone", walls=True, nav=True,
                 smooth=True, ends=None, name="", shoulder=6.0, blend_limit=1.6, spacing=2.0):
        self.d, self.width, self.name = d, width, name
        raw = chaikin(pts, 2) if smooth and len(pts) > 2 else pts
        self.spacing = spacing
        p2 = resample([q[:2] for q in raw], spacing)
        junctions = street_junctions(d, p2, width)
        if heights is None:
            y = profile(d.terrain, p2, max(max_grade, JUNCTION_MAX_GRADE) if len(junctions) > 1 else max_grade, ends)
            y = meet_junctions(p2, y, junctions, ends)
        else:
            ctrl = np.array([(q[0], q[1]) for q in pts])
            dist = np.concatenate([[0], np.cumsum(np.hypot(np.diff(ctrl[:, 0]), np.diff(ctrl[:, 1])))])
            dd = np.concatenate([[0], np.cumsum(np.hypot(np.diff(p2[:, 0]), np.diff(p2[:, 1])))])
            y = np.interp(dd / max(dd[-1], 1e-6) * dist[-1], dist, heights)
        self.pts, self.y = p2, y
        self.normals = edge_offsets(p2)
        self._seg = np.hypot(np.diff(p2[:, 0]), np.diff(p2[:, 1]))
        self._cum = np.concatenate([[0.0], np.cumsum(self._seg)])
        self.length = float(self._cum[-1])
        d.terrain.grade_corridor(p2, y, width / 2 + 0.4, shoulder, blend_limit, under=0.24)
        if curb and material in PAVED:
            d.deferred_paving.append(lambda: pave_street(d, self, material))
        else:
            self._surface(material, curb)
        if walls:
            d.deferred_walls.append(self._walls)
        self.nodes = self._nav([q[0] for q in junctions]) if nav else []
        if nav:
            self._link_junctions(junctions)
        d.add_street(self)

    def point(self, s):
        s = float(np.clip(s, 0.0, self._cum[-1]))
        i = int(np.clip(np.searchsorted(self._cum, s) - 1, 0, len(self._seg) - 1))
        t = (s - self._cum[i]) / max(float(self._seg[i]), 1e-9)
        p = self.pts[i] + (self.pts[i + 1] - self.pts[i]) * t
        y = self.y[i] + (self.y[i + 1] - self.y[i]) * t
        tangent = (self.pts[i + 1] - self.pts[i]) / max(float(self._seg[i]), 1e-9)
        return float(p[0]), float(y), float(p[1]), (float(tangent[0]), float(tangent[1]))

    def _surface(self, material, curb):
        hw = self.width / 2
        for i in range(len(self.pts) - 1):
            a, b = self.pts[i], self.pts[i + 1]
            na, nb = self.normals[i], self.normals[i + 1]
            ya, yb = self.y[i], self.y[i + 1]
            inner = hw - (CURB if curb else 0.0)
            la, ra = a + na * inner, a - na * inner
            lb, rb = b + nb * inner, b - nb * inner
            self.d.structure.quad(material, (ra[0], ya, ra[1]), (rb[0], yb, rb[1]), (lb[0], yb, lb[1]), (la[0], ya, la[1]), facing=(0, 1, 0))
            if curb:
                for side in (1, -1):
                    ia, ib = a + na * inner * side, b + nb * inner * side
                    oa, ob = a + na * hw * side, b + nb * hw * side
                    self.d.structure.quad(curb, (ia[0], ya + 0.015, ia[1]), (ib[0], yb + 0.015, ib[1]), (ob[0], yb + 0.015, ob[1]),
                                          (oa[0], ya + 0.015, oa[1]), facing=(0, 1, 0))

    def _walls(self):
        hw = self.width / 2
        terrain = self.d.terrain
        for side in (1, -1):
            edge = self.pts + self.normals * hw * side
            outer = self.pts + self.normals * (hw + 1.6) * side
            ground = terrain.heights(outer[:, 0], outer[:, 1])
            natural = np.array([terrain.natural_height(x, z) for x, z in outer])
            ground = np.maximum(ground, natural)
            wall = RetainingWall(self.d)
            for i in range(len(self.pts) - 1):
                mx = 0.5 * (edge[i][0] + edge[i + 1][0])
                mz = 0.5 * (edge[i][1] + edge[i + 1][1])
                if self.d.point_in_opening(mx, mz, skip_street=self):
                    wall.gap()
                    continue
                diff_a, diff_b = ground[i] - self.y[i], ground[i + 1] - self.y[i + 1]
                if max(diff_a, diff_b) > 1.35:
                    wall.hold(edge[i], edge[i + 1], side * self.normals[i], self.y[i:i + 2], ground[i:i + 2])
                elif min(diff_a, diff_b) < -1.35:
                    wall.drop(edge[i], edge[i + 1], side * self.normals[i], self.y[i:i + 2], ground[i:i + 2])
                else:
                    wall.gap()

    def _link_junctions(self, junctions):
        for s, _, _, other, j in junctions:
            if not other.nodes:
                continue
            here = self._node_at(self.point(s))
            there = other._node_at((other.pts[j][0], other.y[j], other.pts[j][1]))
            self.d.nav_edge(here, there, min(self.width, other.width) * 0.8, "crossing")

    def _node_at(self, pos):
        nodes = self.d.nodes
        return min(self.nodes, key=lambda n: math.hypot(nodes[n][0] - pos[0], nodes[n][2] - pos[2]))

    def _nav(self, stops=()):
        nodes = []
        step = max(1, int(round(7.0 / self.spacing)))
        wanted = set(range(0, len(self.pts), step)) | {len(self.pts) - 1}
        wanted |= {int(np.argmin(np.abs(self._cum - s))) for s in stops}
        idx = sorted(wanted)
        prev = None
        for i in idx:
            n = self.d.nav_node((self.pts[i][0], self.y[i], self.pts[i][1]), "street")
            nodes.append(n)
            if prev is not None and prev != n:
                self.d.nav_edge(prev, n, self.width * 0.8, "street")
            prev = n
        return nodes


def plaza(d, poly, y, material="flagstone", walls=True, rim="ashlar", nav_step=10.0, shoulder=5.0):
    d.terrain.grade_polygon(poly, y, margin=0.5, shoulder=shoulder, under=0.24)
    if material in SQUARES:
        d.deferred_paving.append(lambda: pave_square(d, poly, y, material))
    else:
        d.structure.poly(material, [(x, y, z) for x, z in poly], facing=(0, 1, 0))
    if walls:
        ring = [tuple(p) for p in poly]

        def _emit_plaza_walls():
            n = len(ring)
            centre = np.mean(np.asarray(ring, np.float64), axis=0)
            for i in range(n):
                a, b = np.asarray(ring[i], np.float64), np.asarray(ring[(i + 1) % n], np.float64)
                e = b - a
                L = np.linalg.norm(e)
                if L < 0.1:
                    continue
                nrm = np.array([e[1], -e[0]]) / L
                if np.dot((a + b) / 2 - centre, nrm) < 0:
                    nrm = -nrm
                steps = max(1, int(L / 2.0))
                wall = RetainingWall(d, rim)
                for k in range(steps):
                    p0, p1 = a + e * k / steps, a + e * (k + 1) / steps
                    mx, mz = 0.5 * (p0[0] + p1[0]), 0.5 * (p0[1] + p1[1])
                    if d.point_in_opening(mx, mz):
                        wall.gap()
                        continue
                    q0, q1 = p0 + nrm * 1.5, p1 + nrm * 1.5
                    g0 = max(d.terrain.height(*q0), d.terrain.natural_height(*q0))
                    g1 = max(d.terrain.height(*q1), d.terrain.natural_height(*q1))
                    if max(g0, g1) - y > 1.35:
                        wall.hold(p0, p1, nrm, (y, y), (g0, g1))
                    elif y - min(g0, g1) > 1.35:
                        wall.drop(p0, p1, nrm, (y, y), (g0, g1))
                    else:
                        wall.gap()

        d.deferred_walls.append(_emit_plaza_walls)
    xs = [q[0] for q in poly]
    zs = [q[1] for q in poly]
    nodes = []
    from .terrain import point_in_polygon
    for x in np.arange(min(xs) + nav_step / 2, max(xs), nav_step):
        for z in np.arange(min(zs) + nav_step / 2, max(zs), nav_step):
            if point_in_polygon(np.array([x]), np.array([z]), poly)[0]:
                nodes.append(d.nav_node((x, y, z), "plaza"))
    for i, a in enumerate(nodes):
        pa = d.nodes[a]
        for b in nodes[i + 1:]:
            pb = d.nodes[b]
            if math.hypot(pa[0] - pb[0], pa[2] - pb[2]) < nav_step * 1.5:
                d.nav_edge(a, b, 3.0, "plaza")
    d.plazas.append((poly, y, nodes))
    return nodes


def stairs(d, a, b, width, material="ashlar", cheeks=True, nav=True, rail=False):
    a, b = np.asarray(a, np.float64), np.asarray(b, np.float64)
    if a[1] > b[1]:
        a, b = b, a
    rise = b[1] - a[1]
    run_vec = np.array([b[0] - a[0], b[2] - a[2]])
    run = np.linalg.norm(run_vec)
    if run < 0.1:
        return None
    d.add_wall_opening((a[0], a[2]), (b[0], b[2]), width / 2 + 1.0, extend=3.0)
    t = run_vec / run
    nrm = np.array([-t[1], t[0]])
    steps = max(2, int(round(rise / 0.17)))
    sh, sr = rise / steps, run / steps
    hw = width / 2
    for k in range(steps):
        c0 = np.array([a[0], a[2]]) + t * (k * sr)
        c1 = c0 + t * sr
        ytop = a[1] + (k + 1) * sh
        corners = [c0 + nrm * hw, c1 + nrm * hw, c1 - nrm * hw, c0 - nrm * hw]
        d.structure.poly(material, [(q[0], ytop, q[1]) for q in corners], facing=(0, 1, 0))
        d.structure.quad(material, (corners[3][0], ytop - sh, corners[3][1]), (corners[0][0], ytop - sh, corners[0][1]),
                         (corners[0][0], ytop, corners[0][1]), (corners[3][0], ytop, corners[3][1]), facing=(-t[0], 0, -t[1]))
    lo2 = np.array([a[0], a[2]]) - t * 0.35
    hi2 = np.array([b[0], b[2]]) + t * 0.35
    d.collide.quad("planks", (lo2[0] - nrm[0] * hw, a[1] + 0.01, lo2[1] - nrm[1] * hw), (hi2[0] - nrm[0] * hw, b[1] + 0.01, hi2[1] - nrm[1] * hw),
                   (hi2[0] + nrm[0] * hw, b[1] + 0.01, hi2[1] + nrm[1] * hw), (lo2[0] + nrm[0] * hw, a[1] + 0.01, lo2[1] + nrm[1] * hw),
                   facing=(0, 1, 0))
    d.add_corridor(lo2, hi2, hw + STAIR_CHEEK_REACH + CORRIDOR_MARGIN)
    path = np.array([lo2, hi2])
    d.terrain.grade_corridor(path, [a[1] - 0.20, b[1] - 0.20], hw + 0.4, 0.0, None, under=0.32)
    if cheeks:
        for side in (1, -1):
            e0, e1 = np.array([a[0], a[2]]) + nrm * (hw + 0.22) * side, np.array([b[0], b[2]]) + nrm * (hw + 0.22) * side
            g0 = min(d.terrain.height(*e0), a[1]) - 0.6
            g1 = min(d.terrain.height(*e1), b[1]) - 0.6
            top_off = 0.92 if rail else 0.40
            d.wall_segment(e0, e1, g0, g1, a[1] + top_off, b[1] + top_off, nrm * side, material=material, thick=0.42)
            if rail:
                r0 = e0 + nrm * 0.21 * side
                r1 = e1 + nrm * 0.21 * side
                d.deco.segment_box("brass", (r0[0], a[1] + top_off + 0.06, r0[1]), (r1[0], b[1] + top_off + 0.06, r1[1]), 0.10, 0.08)
    if nav:
        n0 = d.nav_node(tuple((a[0], a[1], a[2])), "street")
        n1 = d.nav_node(tuple((b[0], b[1], b[2])), "street")
        d.nav_edge(n0, n1, width * 0.75, "stairs")
        return n0, n1
    return None


def _stone_viaduct_arches(d, a, b, width, nrm, t, span_stops):
    hw = width / 2
    for s0, s1 in zip(span_stops[:-1], span_stops[1:]):
        p0 = a + (b - a) * s0
        p1 = a + (b - a) * s1
        seg_l = math.hypot(p1[0] - p0[0], p1[2] - p0[2])
        if seg_l < 3.0:
            continue
        rise = min(seg_l * 0.36, 4.4)
        segs = 8
        pts = []
        for k in range(segs + 1):
            u = k / segs
            p = p0 + (p1 - p0) * u
            arch_y = p[1] - 0.85 - rise * (1.0 - math.sin(math.pi * u))
            pts.append((p[0], arch_y, p[2], p[1] - 0.65))
        for k in range(segs):
            x0, ay0, z0, dy0 = pts[k]
            x1, ay1, z1, dy1 = pts[k + 1]
            for side in (1, -1):
                ox, oz = nrm[0] * (hw + 0.14) * side, nrm[1] * (hw + 0.14) * side
                d.structure.quad("ashlar", (x0 + ox, ay0, z0 + oz), (x1 + ox, ay1, z1 + oz), (x1 + ox, dy1, z1 + oz),
                                 (x0 + ox, dy0, z0 + oz), facing=(nrm[0] * side, 0, nrm[1] * side))
                d.deco.segment_box("ashlar_dark", (x0 + ox, ay0, z0 + oz), (x1 + ox, ay1, z1 + oz), 0.34, 0.36)
            l0, r0 = (x0 + nrm[0] * hw, ay0, z0 + nrm[1] * hw), (x0 - nrm[0] * hw, ay0, z0 - nrm[1] * hw)
            l1, r1 = (x1 + nrm[0] * hw, ay1, z1 + nrm[1] * hw), (x1 - nrm[0] * hw, ay1, z1 - nrm[1] * hw)
            d.structure.quad("ashlar_dark", r0, l0, l1, r1, facing=(0, -1, 0))


def bridge(d, a, b, width, kind="stone", piers=True, nav=True, roof=False, pier_at=None, lamps=False):
    a, b = np.asarray(a, np.float64), np.asarray(b, np.float64)
    d.add_wall_opening((a[0], a[2]), (b[0], b[2]), width / 2 + 1.0, extend=3.0)
    span = np.array([b[0] - a[0], b[2] - a[2]])
    L = np.linalg.norm(span)
    t = span / max(L, 1e-6)
    nrm = np.array([-t[1], t[0]])
    hw = width / 2
    d.add_corridor((a[0], a[2]), (b[0], b[2]), hw + CORRIDOR_MARGIN)
    deck = {"stone": "flagstone", "iron": "iron", "timber": "planks"}[kind]
    side_mat = {"stone": "ashlar", "iron": "iron", "timber": "timber"}[kind]
    n = max(1, int(L / 2.0))
    for k in range(n):
        p0 = a + (b - a) * k / n
        p1 = a + (b - a) * (k + 1) / n
        c0, c1 = np.array([p0[0], p0[2]]), np.array([p1[0], p1[2]])
        q = [c0 + nrm * hw, c1 + nrm * hw, c1 - nrm * hw, c0 - nrm * hw]
        ys = [p0[1], p1[1], p1[1], p0[1]]
        d.structure.poly(deck, [(q[i][0], ys[i], q[i][1]) for i in range(4)], facing=(0, 1, 0))
        thick = 0.72 if kind == "stone" else 0.38
        d.structure.poly(side_mat, [(q[i][0], ys[i] - thick, q[i][1]) for i in range(4)], facing=(0, -1, 0))
        for side in (1, -1):
            e0, e1 = c0 + nrm * hw * side, c1 + nrm * hw * side
            d.structure.quad(side_mat, (e0[0], p0[1] - thick, e0[1]), (e1[0], p1[1] - thick, e1[1]), (e1[0], p1[1], e1[1]), (e0[0], p0[1], e0[1]),
                             facing=(nrm[0] * side, 0, nrm[1] * side))
    for side in (1, -1):
        e0 = np.array([a[0], a[2]]) + nrm * (hw - 0.16) * side
        e1 = np.array([b[0], b[2]]) + nrm * (hw - 0.16) * side
        if kind == "stone":
            d.wall_segment(e0, e1, a[1], b[1], a[1] + PARAPET, b[1] + PARAPET, nrm * side, material="ashlar", thick=0.36)
            d.deco.segment_box("ashlar_dark", (e0[0], a[1] + PARAPET + 0.06, e0[1]), (e1[0], b[1] + PARAPET + 0.06, e1[1]), 0.44, 0.12)
        else:
            rail_mat = "iron" if kind == "iron" else "timber"
            top_mat = "brass" if kind == "iron" else "timber"
            d.wall_segment(e0, e1, a[1] + 0.88, b[1] + 0.88, a[1] + 1.04, b[1] + 1.04, nrm * side, material=top_mat, thick=0.10)
            d.wall_segment(e0, e1, a[1] + 0.42, b[1] + 0.42, a[1] + 0.52, b[1] + 0.52, nrm * side, material=rail_mat, thick=0.08)
            posts = max(2, int(L / 1.8))
            for k in range(posts + 1):
                c = e0 + (e1 - e0) * k / posts
                y = a[1] + (b[1] - a[1]) * k / posts
                d.structure.box(rail_mat, (c[0] - 0.06, y, c[1] - 0.06), (c[0] + 0.06, y + 1.04, c[1] + 0.06), faces="xXzZ")
    span_stops = [0.0, 1.0]
    if piers:
        count = max(0, int(L // 12))
        fractions = list(pier_at) if pier_at is not None else [k / (count + 1) for k in range(1, count + 1)]
        span_stops = [0.0] + fractions + [1.0]
        for f in fractions:
            c = a + (b - a) * f
            ground = d.terrain.height(c[0], c[2])
            if c[1] - ground < 2.0:
                continue
            if kind == "stone":
                d.structure.obox("ashlar", (c[0], (ground - 1.5 + c[1] - 0.72) / 2, c[2]), (width + 0.7, c[1] - 0.72 - ground + 1.5, 2.2),
                                 math.atan2(t[0], t[1]))
                d.structure.obox("ashlar_dark", (c[0], c[1] - 0.72, c[2]), (width + 1.0, 0.36, 2.5), math.atan2(t[0], t[1]))
            else:
                for side in (1, -1):
                    pc = np.array([c[0], c[2]]) + nrm * (hw - 0.3) * side
                    d.structure.cylinder("iron", (pc[0], ground - 0.8, pc[1]), 0.30, c[1] - ground + 0.5, 10)
                d.structure.segment_box("iron", (c[0] + nrm[0] * hw, c[1] - 0.55, c[2] + nrm[1] * hw),
                                        (c[0] - nrm[0] * hw, c[1] - 0.55, c[2] - nrm[1] * hw), 0.34, 0.44)
    if kind == "stone" and L >= 8.0:
        _stone_viaduct_arches(d, a, b, width, nrm, t, span_stops)
    elif kind == "iron" and L >= 8.0:
        dip = min(3.2, L * 0.16)
        segs = max(6, int(L // 4))
        for side in (1, -1):
            ox, oz = nrm[0] * (hw - 0.14) * side, nrm[1] * (hw - 0.14) * side
            pts = []
            for k in range(segs + 1):
                u = k / segs
                p = a + (b - a) * u
                arch = dip * (1.0 - 4.0 * (u - 0.5) * (u - 0.5))
                pts.append((p[0] + ox, p[1] - 0.38 - (dip - arch), p[2] + oz, p[1] - 0.32))
            for k in range(segs):
                d.deco.segment_box("iron", pts[k][:3], pts[k + 1][:3], 0.22, 0.28)
            for k in range(1, segs):
                d.deco.segment_box("brass", pts[k][:3], (pts[k][0], pts[k][3], pts[k][2]), 0.12, 0.12)
    if lamps:
        lamp_count = max(1, int(L // 14))
        for k in range(1, lamp_count + 1):
            f = k / (lamp_count + 1)
            c = a + (b - a) * f
            side = 1 if k % 2 == 0 else -1
            lx, lz = c[0] + nrm[0] * (hw - 0.2) * side, c[2] + nrm[1] * (hw - 0.2) * side
            d.lamp(lx, lz, math.atan2(-nrm[0] * side, -nrm[1] * side), c[1])
    if roof:
        for k in range(int(L / 3.5) + 1):
            c = a + (b - a) * min(1.0, k * 3.5 / max(L, 1e-6))
            for side in (1, -1):
                pc = np.array([c[0], c[2]]) + nrm * (hw - 0.15) * side
                d.deco.cylinder("iron", (pc[0], c[1], pc[1]), 0.10, 3.0, 8)
                d.deco.cylinder("brass", (pc[0], c[1] + 2.8, pc[1]), 0.13, 0.22, 8)
        ra = np.array([a[0], a[2]])
        rb = np.array([b[0], b[2]])
        d.deco.quad("copper", (ra[0] + nrm[0] * (hw + 0.45), a[1] + 3.0, ra[1] + nrm[1] * (hw + 0.45)),
                    (rb[0] + nrm[0] * (hw + 0.45), b[1] + 3.0, rb[1] + nrm[1] * (hw + 0.45)), (rb[0], b[1] + 3.85, rb[1]), (ra[0], a[1] + 3.85, ra[1]),
                    facing=(nrm[0], 1, nrm[1]))
        d.deco.quad("copper", (rb[0] - nrm[0] * (hw + 0.45), b[1] + 3.0, rb[1] - nrm[1] * (hw + 0.45)),
                    (ra[0] - nrm[0] * (hw + 0.45), a[1] + 3.0, ra[1] - nrm[1] * (hw + 0.45)), (ra[0], a[1] + 3.85, ra[1]), (rb[0], b[1] + 3.85, rb[1]),
                    facing=(-nrm[0], 1, -nrm[1]))
    if nav:
        n0 = d.nav_node(tuple(a), "street")
        n1 = d.nav_node(tuple(b), "street")
        d.nav_edge(n0, n1, width * 0.75, "street")
        return n0, n1
    return None


def skybridge(d, p0, p1, y, style="baroque", covered=True):
    x0, z0 = p0
    x1, z1 = p1
    dx, dz = x1 - x0, z1 - z0
    L = math.hypot(dx, dz)
    if L < 3.5:
        return None
    ux, uz = dx / L, dz / L
    rx, rz = -uz, ux
    hw = 1.4
    d.add_corridor((x0, z0), (x1, z1), hw + CORRIDOR_MARGIN, trim=SKYBRIDGE_END_TRIM)
    iron = "iron" if style not in ("civic", "baroque", "science") else "ashlar_dark"
    deck_mat = "planks_dark" if style in ("slum", "harbor", "atoxic") else "ashlar"
    trim_mat = "brass" if style in ("science", "baroque", "civic", "atoxic") else "iron"
    roof_mat = "copper" if style in ("civic", "science", "baroque", "atoxic") else "slate"
    glow_mat = "reactor" if style in ("science", "atoxic") else "lamp_glow"
    m = d.structure
    p0a = (x0 - ux * 0.6, y, z0 - uz * 0.6)
    p1a = (x1 + ux * 0.6, y, z1 + uz * 0.6)
    a0 = (p0a[0] - rx * hw, y, p0a[2] - rz * hw)
    a1 = (p0a[0] + rx * hw, y, p0a[2] + rz * hw)
    b1 = (p1a[0] + rx * hw, y, p1a[2] + rz * hw)
    b0 = (p1a[0] - rx * hw, y, p1a[2] - rz * hw)
    m.quad(deck_mat, a0, a1, b1, b0, facing=(0, 1, 0))
    m.quad(iron, (a1[0], y - 0.42, a1[2]), (a0[0], y - 0.42, a0[2]), (b0[0], y - 0.42, b0[2]), (b1[0], y - 0.42, b1[2]), facing=(0, -1, 0))
    for sgn in (-1.0, 1.0):
        ox, oz = rx * hw * sgn, rz * hw * sgn
        m.segment_box(iron, (p0a[0] + ox, y - 0.2, p0a[2] + oz), (p1a[0] + ox, y - 0.2, p1a[2] + oz), 0.18, 0.44)
        m.segment_box(trim_mat, (p0a[0] + ox, y + 1.02, p0a[2] + oz), (p1a[0] + ox, y + 1.02, p1a[2] + oz), 0.10, 0.10)
        m.segment_box(iron, (p0a[0] + ox, y + 0.52, p0a[2] + oz), (p1a[0] + ox, y + 0.52, p1a[2] + oz), 0.08, 0.08)
    segs = 6
    dip = min(2.4, L * 0.17)
    for sgn in (-1.0, 1.0):
        ox, oz = rx * (hw - 0.12) * sgn, rz * (hw - 0.12) * sgn
        pts = []
        for k in range(segs + 1):
            t = k / segs
            arch = dip * (1.0 - 4.0 * (t - 0.5) * (t - 0.5))
            pts.append((x0 + dx * t + ox, y - 0.35 - (dip - arch), z0 + dz * t + oz))
        for k in range(segs):
            d.deco.segment_box(iron, pts[k], pts[k + 1], 0.18, 0.24)
        for k in range(1, segs):
            px, py, pz = pts[k]
            d.deco.segment_box(iron, (px, py, pz), (px, y - 0.2, pz), 0.12, 0.12)
    posts = max(2, int(L / 4.0))
    for k in range(posts + 1):
        t = k / posts
        px, pz = x0 + dx * t, z0 + dz * t
        for sgn in (-1.0, 1.0):
            ox, oz = rx * hw * sgn, rz * hw * sgn
            top_h = 2.9 if covered or k in (0, posts) else 1.15
            d.deco.segment_box(iron, (px + ox, y, pz + oz), (px + ox, y + top_h, pz + oz), 0.12, 0.12)
        if covered or k in (0, posts):
            d.deco.segment_box(trim_mat, (px - rx * hw, y + 2.9, pz - rz * hw), (px + rx * hw, y + 2.9, pz + rz * hw), 0.14, 0.16)
        if k == posts // 2 or k in (0, posts):
            for sgn in (-1.0, 1.0):
                ox, oz = rx * (hw + 0.14) * sgn, rz * (hw + 0.14) * sgn
                ly = y + (2.35 if covered or k in (0, posts) else 1.35)
                d.deco.box(glow_mat, (px + ox - 0.14, ly - 0.16, pz + oz - 0.14), (px + ox + 0.14, ly + 0.16, pz + oz + 0.14))
    if covered:
        rise = 0.85
        for sgn in (-1.0, 1.0):
            e0 = (p0a[0] + rx * (hw + 0.24) * sgn, y + 2.9, p0a[2] + rz * (hw + 0.24) * sgn)
            e1 = (p1a[0] + rx * (hw + 0.24) * sgn, y + 2.9, p1a[2] + rz * (hw + 0.24) * sgn)
            r0 = (p0a[0], y + 2.9 + rise, p0a[2])
            r1 = (p1a[0], y + 2.9 + rise, p1a[2])
            d.deco.quad(roof_mat, e0, e1, r1, r0, facing=(rx * sgn, 1.0, rz * sgn))
    n0 = d.nav_node((x0, y, z0), "sidewalk")
    n1 = d.nav_node((x1, y, z1), "sidewalk")
    d.nav_edge(n0, n1, 2.2, "walk")
    return n0, n1


TREE_ROOT_DEPTH = 0.25


def tree(d, x, z, size=1.0, y=None, kind="tree_a", yaw=0.0):
    if y is None:
        y = d.terrain.height(x, z)
        d.grounded.append((len(d.instances), TREE_ROOT_DEPTH))
    d.instance(d.kit_glb("any", "prop_" + kind), (x, y - TREE_ROOT_DEPTH, z), yaw, "deco", (size, size, size))
    d.collider_cylinder(x, y, z, 0.24 * size, 2.6 * size)


def edge_point(street, near, toward):
    best, bd = 0.0, 1e9
    s = 0.0
    while s <= street.length:
        x, _, z, _ = street.point(s)
        dd = math.hypot(x - near[0], z - near[1])
        if dd < bd:
            best, bd = s, dd
        s += 1.0
    x, y, z, t = street.point(best)
    nx, nz = -t[1], t[0]
    if (toward[0] - x) * nx + (toward[1] - z) * nz < 0:
        nx, nz = -nx, -nz
    hw = street.width / 2 - 0.2
    return (x + nx * hw, y, z + nz * hw)


def branch(d, parent, near, pts, width, end=None, **kw):
    start = edge_point(parent, near, pts[0])
    path = [(start[0], start[2])] + list(pts)
    end_y = None
    if end is not None:
        other, other_near = end
        stop = edge_point(other, other_near, pts[-1])
        path.append((stop[0], stop[2]))
        end_y = stop[1]
    return Street(d, path, width, ends=(start[1], end_y), **kw)
