"""Streets, squares, stairs, bridges, retaining walls and street furniture for the authored districts.

Each piece grades the district terrain around itself, adds its walkable surface to the structure mesh, builds a
retaining wall where the hill is too steep to blend, and links itself into the townsfolk's walking graph.
"""

import math

import numpy as np

from .mesh import Mesh

WALL_THICK = 0.6
PARAPET = 1.0
CURB = 0.45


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
    if ends is not None:
        if ends[0] is not None:
            y[0] = ends[0]
        if ends[1] is not None:
            y[-1] = ends[1]
    seg = np.hypot(np.diff(xs), np.diff(zs))
    for _ in range(4):
        for i in range(1, len(y)):
            y[i] = np.clip(y[i], y[i - 1] - max_grade * seg[i - 1], y[i - 1] + max_grade * seg[i - 1])
        for i in range(len(y) - 2, -1, -1):
            y[i] = np.clip(y[i], y[i + 1] - max_grade * seg[i], y[i + 1] + max_grade * seg[i])
        if ends is not None:
            if ends[0] is not None:
                y[0] = ends[0]
            if ends[1] is not None:
                y[-1] = ends[1]
    return y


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
                 smooth=True, ends=None, name="", shoulder=6.0, blend_limit=1.6):
        self.d, self.width, self.name = d, width, name
        raw = chaikin(pts, 2) if smooth and len(pts) > 2 else pts
        p2 = resample([q[:2] for q in raw], 2.0)
        if heights is None:
            y = profile(d.terrain, p2, max_grade, ends)
        else:
            ctrl = np.array([(q[0], q[1]) for q in pts])
            dist = np.concatenate([[0], np.cumsum(np.hypot(np.diff(ctrl[:, 0]), np.diff(ctrl[:, 1])))])
            dd = np.concatenate([[0], np.cumsum(np.hypot(np.diff(p2[:, 0]), np.diff(p2[:, 1])))])
            y = np.interp(dd / dd[-1] * dist[-1], dist, heights)
        self.pts, self.y = p2, y
        self.normals = edge_offsets(p2)
        self.length = float(np.sum(np.hypot(np.diff(p2[:, 0]), np.diff(p2[:, 1]))))
        d.terrain.grade_corridor(p2, y, width / 2 + 0.3, shoulder, blend_limit)
        self._surface(material, curb)
        if walls:
            self._walls()
        self.nodes = self._nav() if nav else []
        d.streets.append(self)

    def point(self, s):
        seg = np.hypot(np.diff(self.pts[:, 0]), np.diff(self.pts[:, 1]))
        cum = np.concatenate([[0], np.cumsum(seg)])
        s = float(np.clip(s, 0, cum[-1]))
        i = int(np.clip(np.searchsorted(cum, s) - 1, 0, len(seg) - 1))
        t = (s - cum[i]) / max(seg[i], 1e-9)
        p = self.pts[i] + (self.pts[i + 1] - self.pts[i]) * t
        y = self.y[i] + (self.y[i + 1] - self.y[i]) * t
        tangent = (self.pts[i + 1] - self.pts[i]) / max(seg[i], 1e-9)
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
                    self.d.structure.quad(curb, (ia[0], ya + 0.02, ia[1]), (ib[0], yb + 0.02, ib[1]), (ob[0], yb + 0.02, ob[1]),
                                          (oa[0], ya + 0.02, oa[1]), facing=(0, 1, 0))

    def _walls(self):
        hw = self.width / 2
        terrain = self.d.terrain
        for side in (1, -1):
            edge = self.pts + self.normals * hw * side
            outer = self.pts + self.normals * (hw + 1.4) * side
            ground = terrain.heights(outer[:, 0], outer[:, 1])
            natural = np.array([terrain.natural_height(x, z) for x, z in outer])
            ground = np.maximum(ground, natural) if True else ground
            for i in range(len(self.pts) - 1):
                diff_a, diff_b = ground[i] - self.y[i], ground[i + 1] - self.y[i + 1]
                if max(diff_a, diff_b) > 1.0:
                    top_a, top_b = max(self.y[i] + 0.6, ground[i] + 0.25), max(self.y[i + 1] + 0.6, ground[i + 1] + 0.25)
                    self.d.wall_segment(edge[i], edge[i + 1], self.y[i] - 0.4, self.y[i + 1] - 0.4, top_a, top_b, side * self.normals[i],
                                        outward=False)
                elif min(diff_a, diff_b) < -1.0:
                    self.d.wall_segment(edge[i], edge[i + 1], min(ground[i], self.y[i]) - 0.8, min(ground[i + 1], self.y[i + 1]) - 0.8,
                                        self.y[i] + PARAPET, self.y[i + 1] + PARAPET, side * self.normals[i], outward=True)

    def _nav(self):
        nodes = []
        step = max(1, int(8.0 / 2.0))
        idx = list(range(0, len(self.pts), step))
        if idx[-1] != len(self.pts) - 1:
            idx.append(len(self.pts) - 1)
        prev = None
        for i in idx:
            n = self.d.nav_node((self.pts[i][0], self.y[i], self.pts[i][1]), "street")
            nodes.append(n)
            if prev is not None and prev != n:
                self.d.nav_edge(prev, n, self.width * 0.8, "street")
            prev = n
        return nodes


def plaza(d, poly, y, material="flagstone", walls=True, rim="ashlar", nav_step=10.0, shoulder=5.0):
    d.terrain.grade_polygon(poly, y, margin=0.4, shoulder=shoulder)
    d.structure.poly(material, [(x, y, z) for x, z in poly], facing=(0, 1, 0))
    n = len(poly)
    for i in range(n):
        a, b = np.asarray(poly[i], np.float64), np.asarray(poly[(i + 1) % n], np.float64)
        e = b - a
        L = np.linalg.norm(e)
        if L < 0.1:
            continue
        nrm = np.array([e[1], -e[0]]) / L
        centre = np.mean(np.asarray(poly, np.float64), axis=0)
        if np.dot((a + b) / 2 - centre, nrm) < 0:
            nrm = -nrm
        steps = max(1, int(L / 2.0))
        for k in range(steps):
            p0, p1 = a + e * k / steps, a + e * (k + 1) / steps
            q0, q1 = p0 + nrm * 1.4, p1 + nrm * 1.4
            g0 = max(d.terrain.height(*q0), d.terrain.natural_height(*q0))
            g1 = max(d.terrain.height(*q1), d.terrain.natural_height(*q1))
            if walls and max(g0, g1) - y > 1.0:
                d.wall_segment(p0, p1, y - 0.4, y - 0.4, max(y + 0.6, g0 + 0.25), max(y + 0.6, g1 + 0.25), nrm, outward=False)
            elif walls and y - min(g0, g1) > 1.0:
                d.wall_segment(p0, p1, min(g0, y) - 0.8, min(g1, y) - 0.8, y + PARAPET, y + PARAPET, nrm, outward=True, material=rim)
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
    lo2, hi2 = np.array([a[0], a[2]]), np.array([b[0], b[2]])
    d.collide.quad("planks", (lo2[0] - nrm[0] * hw, a[1] + 0.02, lo2[1] - nrm[1] * hw), (hi2[0] - nrm[0] * hw, b[1] + 0.02, hi2[1] - nrm[1] * hw),
                   (hi2[0] + nrm[0] * hw, b[1] + 0.02, hi2[1] + nrm[1] * hw), (lo2[0] + nrm[0] * hw, a[1] + 0.02, lo2[1] + nrm[1] * hw),
                   facing=(0, 1, 0))
    path = np.array([lo2, hi2])
    d.terrain.grade_corridor(path, [a[1] - 0.15, b[1] - 0.15], hw + 0.2, 0.0, None, under=0.2)
    if cheeks:
        for side in (1, -1):
            e0, e1 = lo2 + nrm * (hw + 0.2) * side, hi2 + nrm * (hw + 0.2) * side
            g0 = min(d.terrain.height(*e0), a[1]) - 0.5
            g1 = min(d.terrain.height(*e1), b[1]) - 0.5
            d.wall_segment(e0, e1, g0, g1, a[1] + (0.9 if rail else 0.35), b[1] + (0.9 if rail else 0.35), nrm * side, outward=True,
                           material=material, thick=0.4)
    if nav:
        n0 = d.nav_node(tuple((a[0], a[1], a[2])), "street")
        n1 = d.nav_node(tuple((b[0], b[1], b[2])), "street")
        d.nav_edge(n0, n1, width * 0.7, "stairs")
        return n0, n1
    return None


def bridge(d, a, b, width, kind="stone", piers=True, nav=True, roof=False, pier_at=None):
    a, b = np.asarray(a, np.float64), np.asarray(b, np.float64)
    span = np.array([b[0] - a[0], b[2] - a[2]])
    L = np.linalg.norm(span)
    t = span / L
    nrm = np.array([-t[1], t[0]])
    hw = width / 2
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
        thick = 0.8 if kind == "stone" else 0.35
        d.structure.poly(side_mat, [(q[i][0], ys[i] - thick, q[i][1]) for i in range(4)], facing=(0, -1, 0))
        for side in (1, -1):
            e0, e1 = c0 + nrm * hw * side, c1 + nrm * hw * side
            d.structure.quad(side_mat, (e0[0], p0[1] - thick, e0[1]), (e1[0], p1[1] - thick, e1[1]), (e1[0], p1[1], e1[1]), (e0[0], p0[1], e0[1]),
                             facing=(nrm[0] * side, 0, nrm[1] * side))
    for side in (1, -1):
        e0 = np.array([a[0], a[2]]) + nrm * (hw - 0.15) * side
        e1 = np.array([b[0], b[2]]) + nrm * (hw - 0.15) * side
        if kind == "stone":
            d.wall_segment(e0, e1, a[1], b[1], a[1] + PARAPET, b[1] + PARAPET, nrm * side, outward=True, material="ashlar", thick=0.35)
        else:
            rail_mat = "iron" if kind == "iron" else "timber"
            d.wall_segment(e0, e1, a[1] + 0.95, b[1] + 0.95, a[1] + 1.05, b[1] + 1.05, nrm * side, outward=True, material=rail_mat, thick=0.08)
            d.collide.quad("iron", (e0[0], a[1], e0[1]), (e1[0], b[1], e1[1]), (e1[0], b[1] + 1.0, e1[1]), (e0[0], a[1] + 1.0, e0[1]),
                           facing=(-nrm[0] * side, 0, -nrm[1] * side))
            posts = max(2, int(L / 1.5))
            for k in range(posts + 1):
                c = e0 + (e1 - e0) * k / posts
                y = a[1] + (b[1] - a[1]) * k / posts
                d.structure.box(rail_mat, (c[0] - 0.05, y, c[1] - 0.05), (c[0] + 0.05, y + 1.0, c[1] + 0.05), faces="xXzZ")
    if piers:
        count = max(0, int(L // 14))
        fractions = pier_at if pier_at is not None else [k / (count + 1) for k in range(1, count + 1)]
        for f in fractions:
            c = a + (b - a) * f
            ground = d.terrain.height(c[0], c[2])
            if c[1] - ground < 2.5:
                continue
            if kind == "stone":
                d.structure.obox("ashlar", (c[0], (ground - 1 + c[1] - 0.8) / 2, c[2]), (width + 0.6, c[1] - 0.8 - ground + 1, 2.2),
                                 math.atan2(t[0], t[1]))
            else:
                for side in (1, -1):
                    pc = np.array([c[0], c[2]]) + nrm * (hw - 0.3) * side
                    d.structure.cylinder("iron", (pc[0], ground - 0.5, pc[1]), 0.25, c[1] - ground + 0.2, 10)
                d.structure.segment_box("iron", (c[0] + nrm[0] * hw, c[1] - 0.6, c[2] + nrm[1] * hw),
                                        (c[0] - nrm[0] * hw, c[1] - 0.6, c[2] - nrm[1] * hw), 0.3, 0.4)
    if roof:
        for k in range(int(L / 3) + 1):
            c = a + (b - a) * min(1.0, k * 3 / L)
            for side in (1, -1):
                pc = np.array([c[0], c[2]]) + nrm * (hw - 0.15) * side
                d.deco.cylinder("iron", (pc[0], c[1], pc[1]), 0.08, 2.9, 8)
        ra = np.array([a[0], a[2]])
        rb = np.array([b[0], b[2]])
        d.deco.quad("copper", (ra[0] + nrm[0] * (hw + 0.4), a[1] + 2.9, ra[1] + nrm[1] * (hw + 0.4)),
                    (rb[0] + nrm[0] * (hw + 0.4), b[1] + 2.9, rb[1] + nrm[1] * (hw + 0.4)), (rb[0], b[1] + 3.6, rb[1]), (ra[0], a[1] + 3.6, ra[1]),
                    facing=(nrm[0], 1, nrm[1]))
        d.deco.quad("copper", (rb[0] - nrm[0] * (hw + 0.4), b[1] + 2.9, rb[1] - nrm[1] * (hw + 0.4)),
                    (ra[0] - nrm[0] * (hw + 0.4), a[1] + 2.9, ra[1] - nrm[1] * (hw + 0.4)), (ra[0], a[1] + 3.6, ra[1]), (rb[0], b[1] + 3.6, rb[1]),
                    facing=(-nrm[0], 1, -nrm[1]))
    if nav:
        n0 = d.nav_node(tuple(a), "street")
        n1 = d.nav_node(tuple(b), "street")
        d.nav_edge(n0, n1, width * 0.7, "street")
        return n0, n1
    return None


def tree(d, x, z, size=1.0, y=None):
    y = d.terrain.height(x, z) if y is None else y
    d.deco.cylinder("timber", (x, y - 0.3, z), 0.22 * size, 3.2 * size, 8, top_radius=0.14 * size)
    for k, (dx, dy, dz, r) in enumerate(((0, 4.4, 0, 2.1), (0.9, 3.6, 0.4, 1.5), (-0.8, 3.8, -0.5, 1.5), (0.2, 5.4, -0.3, 1.4))):
        cx, cy, cz = x + dx * size, y + dy * size, z + dz * size
        d.deco.dome("grass", (cx, cy, cz), r * size, r * size * 0.9, 10, 4)
        d.deco.dome("grass", (cx, cy + 0.02, cz), r * size, -r * size * 0.55, 10, 3, flip=True)
    d.collider_cylinder(x, y, z, 0.3 * size, 3.0 * size)


def edge_point(street, near, toward):
    """Point on `street`'s edge closest to `near`, on the side facing `toward`: (x, y, z) for a branching street."""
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
    """Street leaving `parent` near `near` through pts; `end` = (street, near) joins another street's edge."""
    start = edge_point(parent, near, pts[0])
    path = [(start[0], start[2])] + list(pts)
    end_y = None
    if end is not None:
        other, other_near = end
        stop = edge_point(other, other_near, pts[-1])
        path.append((stop[0], stop[2]))
        end_y = stop[1]
    st = Street(d, path, width, ends=(start[1], end_y), **kw)
    return st
