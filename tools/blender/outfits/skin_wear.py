"""What sits directly on bare skin: straps laid round the body in any plane, shells with shaped openings, cords along their
edges, ink drawn on the skin, wrapped cloth and fur. Heights in metres, angle 0 faces forward and pi/2 to the left."""
import math
import os
import sys

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import hull, merge, panel, ray_radius, smooth_closed
from set_kit import FRONT, UP, loft, refined, unit

STRAP_BONES = ("pelvis", "spine", "chest", "shoulder", "neck")
FAR_INSIDE = 1.0


class Opening:
    """Keeps what lies beside an open front: |x| above half_width(y), in front of the plane z = `behind`."""

    def __init__(self, half_width, behind=0.04, side=1.0):
        self.half_width, self.behind, self.side = half_width, behind, side

    def mirrored(self):
        return Opening(self.half_width, self.behind, -self.side)

    def distance(self, p):
        beside = self.side * p[:, 0] - self.half_width(p[:, 1])
        return np.where(p[:, 2] > self.behind, beside, FAR_INSIDE)

    def project(self, p):
        q = np.array(p, float)
        q[0] = self.side * float(self.half_width(np.array([p[1]]))[0])
        return q


class Edge:
    """Keeps what lies below (or above) a curved edge: height(points) in metres."""

    def __init__(self, height, below=True):
        self.height, self.sign = height, 1.0 if below else -1.0

    def mirrored(self):
        return self

    def distance(self, p):
        return self.sign * (self.height(p) - p[:, 1])

    def project(self, p):
        q = np.array(p, float)
        q[1] = float(self.height(q[None])[0])
        return q


class OneSided:
    """A cut that is not mirrored for the other side of the body."""

    def __init__(self, cut):
        self.cut = cut

    def mirrored(self):
        return self

    def distance(self, p):
        return self.cut.distance(p)

    def project(self, p):
        return self.cut.project(p)


def through(stops):
    """A smooth function through authored (height, value) stops."""
    y, v = np.array(sorted(stops), float).T
    return lambda at: np.interp(at, y, v)


class Strap:
    """A strap round the body in the plane through `point` with the given normal; it bridges the hollows like taut leather."""

    def __init__(self, ref, point, normal, width, ease=0.004, thick=0.005, bones=STRAP_BONES, columns=72):
        self.point, self.normal, self.width, self.ease, self.thick = np.asarray(point, float), unit(np.asarray(normal, float)), width, ease, thick
        self.ahead = unit(FRONT - self.normal * (FRONT @ self.normal))
        self.aside = np.cross(self.ahead, self.normal)
        self.aside *= 1.0 if self.aside @ np.array([1.0, 0.0, 0.0]) + 0.01 * (self.aside @ UP) >= 0 else -1.0
        self.angles = np.arange(columns) * 2 * math.pi / columns
        f = ref.faces[np.isin(ref.base[ref.faces], bones).any(axis=1)]
        self.edges = np.unique(np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), axis=1), axis=0)
        self.ref = ref
        middle = self.outline(0.0)
        self.centre = (middle.min(axis=0) + middle.max(axis=0)) / 2
        self.radii = {s: smooth_closed(ray_radius(hull(self.outline(s * width / 2)), self.centre, self.angles), 2) for s in (-1.0, 0.0, 1.0)}

    def outline(self, shift):
        a, b = self.ref.p[self.edges[:, 0]], self.ref.p[self.edges[:, 1]]
        origin = self.point + self.normal * shift
        da, db = (a - origin) @ self.normal, (b - origin) @ self.normal
        cut = (da * db <= 0) & (da != db)
        p = a[cut] + (b[cut] - a[cut]) * (da[cut] / (da[cut] - db[cut]))[:, None] - self.point
        return np.stack([p @ self.aside, p @ self.ahead], axis=1)

    def at(self, angle, across=0.0, lift=0.0):
        """A point on the strap; across runs from -1 to 1 over its width."""
        low, high = self.radii[-1.0], self.radii[1.0]
        around = np.append(self.angles, 2 * math.pi)
        share = (across + 1.0) / 2
        r = np.interp(angle % (2 * math.pi), around, np.append(low, low[0])) * (1 - share) + np.interp(angle % (2 * math.pi), around, np.append(high, high[0])) * share
        flat = self.centre + (r + self.ease + lift) * np.array([math.sin(angle), math.cos(angle)])
        return self.point + self.aside * flat[0] + self.ahead * flat[1] + self.normal * across * self.width / 2

    def outward(self, p):
        middle = self.point + self.aside * self.centre[0] + self.ahead * self.centre[1]
        rel = p - middle
        return rel - (rel @ self.normal)[:, None] * self.normal

    def band(self, scale=1.0, lift=0.0):
        rows = [(-scale, -0.003), (-scale * 0.82, self.thick), (scale * 0.82, self.thick), (scale, -0.003)]
        return loft([[self.at(a, s, e + lift) for a in self.angles] for s, e in rows], self.outward)

    def edging(self, width=0.0035):
        """A thin raised seam along both edges."""
        share = 2 * width / self.width
        return merge(*[loft([[self.at(a, s, self.thick + e) for a in self.angles] for s, e in ((m - share, -0.002), (m, 0.0022), (m + share, -0.002))], self.outward) for m in (-0.74, 0.74)])

    def frame(self, angle, lift=0.0):
        """Point on the strap with its (along, across, outward) axes."""
        point = self.at(angle, 0.0, self.thick + lift)
        along = unit(self.at(angle + 0.02) - self.at(angle - 0.02))
        normal = np.cross(along, self.normal)
        normal = normal if normal @ self.outward(point[None])[0] > 0 else -normal
        return point, (along, self.normal, unit(normal))


def slung(ref, high, low, width, **more):
    """A strap that runs from `high` = (x, y) on a shoulder down to `low` = (x, y) on the opposite flank."""
    run = np.array([low[0] - high[0], low[1] - high[1]])
    return Strap(ref, (*high, 0.0), (-run[1], run[0], 0.0), width, **more)


def level(ref, y, width, tilt=0.0, **more):
    """A strap that runs level round the trunk; tilt raises its left side."""
    return Strap(ref, (0.0, y, 0.0), (-tilt, 1.0, 0.0), width, **more)


def boundary_loops(shell):
    following = {}
    for a, b in shell.boundary_edges():
        following.setdefault(int(a), []).append(int(b))
    loops = []
    while following:
        start = next(iter(following))
        line, at = [start], start
        while at in following:
            ahead = following[at].pop()
            if not following[at]:
                del following[at]
            at = ahead
            if at == start:
                break
            line.append(at)
        if len(line) > 12:
            loops.append(line)
    return loops


def corded_edge(shell, radius=0.004, spacing=0.010, sides=6):
    """A round cord sewn along every opening of a fitted shell."""
    parts = []
    for line in boundary_loops(shell):
        p = shell.v[line]
        for _ in range(8):
            p = 0.25 * np.roll(p, 1, axis=0) + 0.5 * p + 0.25 * np.roll(p, -1, axis=0)
        closed = np.concatenate([p, p[:1]])
        run = np.concatenate([[0.0], np.cumsum(np.linalg.norm(np.diff(closed, axis=0), axis=1))])
        wanted = np.linspace(0.0, run[-1], max(8, int(run[-1] / spacing)) + 1)[:-1]
        p = np.stack([np.interp(wanted, run, closed[:, k]) for k in range(3)], axis=1)
        ahead = np.roll(p, -1, axis=0) - np.roll(p, 1, axis=0)
        parts.append(tube_round(p, ahead, radius, sides))
    return merge(*parts)


def tube_round(p, ahead, radius, sides):
    ahead = ahead / np.maximum(np.linalg.norm(ahead, axis=1, keepdims=True), 1e-9)
    side = unit(np.cross(ahead[0], UP + 0.3 * FRONT))
    frames = []
    for d in ahead:
        side = unit(side - d * (side @ d))
        frames.append((side, np.cross(d, side)))
    first, last = frames[0], frames[-1]
    twist = math.atan2(last[0] @ first[1], last[0] @ first[0])
    n = len(p)
    rings = []
    for k in range(n + 1):
        s, u = frames[k % n]
        turn = np.arange(sides) * 2 * math.pi / sides - (twist * k / n if k < n else 0.0)
        rings.append(p[k % n] + radius * (np.cos(turn)[:, None] * s + np.sin(turn)[:, None] * u))
    centres = np.concatenate([p, p[:1]])

    def outward(q):
        nearest = np.linalg.norm(q[:, None, :] - centres[None, :, :], axis=2).argmin(axis=1)
        return q - centres[nearest]

    return loft(rings, outward)


class Skin:
    """The real surface of trunk or arm, found by a ray from outside."""

    def __init__(self, ref, bones, any_side=False):
        chosen = np.isin(ref.base[ref.faces], bones).all(axis=1)
        if "upperarm" in bones and not any_side:
            chosen &= ref.left[ref.faces].any(axis=1)
        faces = ref.faces[chosen]
        self.tree = BVHTree.FromPolygons(ref.p.tolist(), faces.tolist())

    def hit(self, inside, direction, reach=0.40):
        found, normal, _, _ = self.tree.ray_cast(Vector(inside + direction * reach), Vector(-direction), reach)
        if found is None:
            return None
        normal = np.array(normal)
        return np.array(found), normal if normal @ direction > 0 else -normal


def ink(strokes, where, width, lift=0.0052, steps=7):
    """Tapered lines painted on the skin. strokes: polylines in the two coordinates of where(u, v) -> (point, normal) or None."""
    parts = []
    for stroke in strokes:
        found = [hit for hit in (where(*uv) for uv in refined(stroke, steps)) if hit is not None]
        if len(found) < 4:
            continue
        p, n = np.array([f[0] for f in found]), np.array([f[1] for f in found])
        ahead = np.gradient(p, axis=0)
        side = np.cross(ahead, n)
        side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-9)
        half = width / 2 * (0.10 + 0.90 * np.sin(np.linspace(0.12, math.pi, len(p))) ** 0.8)[:, None]
        rows = np.stack([p - side * half, p, p + side * half], axis=1) + n[:, None] * lift
        parts.append(panel(rows, 0.0012, lambda q, c=p, m=n: m[np.linalg.norm(q[:, None] - c[None], axis=2).argmin(axis=1)]))
    return merge(*parts)


def fur(rows, tuft, tier_width=0.030):
    """Overlapping pointed tufts. rows: grids of (point, outward, downward) triples, lowest first; tuft: length per row."""
    parts = []
    for tier, (row, length) in enumerate(zip(rows, tuft)):
        for k, (point, outward, down) in enumerate(row):
            reach = length * (0.82, 1.10, 0.94, 1.20, 0.88)[(k * 2 + tier) % 5]
            lean = (0.10, -0.16, 0.22, -0.06, 0.02)[(k + tier * 3) % 5]
            side = unit(np.cross(outward, down))
            ahead = unit(down + side * lean + outward * 0.34)
            half = tier_width * 0.62
            grid = []
            for t, w in ((0.0, 0.75), (0.35, 1.0), (0.70, 0.62), (1.0, 0.04)):
                at = point + ahead * reach * t + outward * 0.012 * math.sin(math.pi * t) - UP * 0.018 * t * t
                grid.append([at - side * half * w - outward * 0.006 * w, at + outward * 0.004 * w, at + side * half * w - outward * 0.006 * w])
            parts.append(panel(grid, 0.003, lambda q, o=outward: np.tile(o, (len(q), 1))))
    return merge(*parts)
