"""The Klinge's long red scarf (docs/concept/classes_turnaround_all.png, bottom row): a cowl that falls over the
shoulders to a point on the chest, and two rolled turns of cloth lying loosely round the neck on top of it."""
import math

import numpy as np

from mm_garment import TORSO_REGION, Mesh, around, panel
from mathutils import Vector
from mathutils.bvhtree import BVHTree

TORSO = ("spine", "chest", "neck", "shoulder", "upperarm", "head")
NECK_REGION = ("neck", "chest", "shoulder")
NECK_REACH = 0.078
THROAT_REACH = 0.045
MAX_CLIMB = 0.06
DETAIL = [
    {"rows": 13, "cols": 40, "section": 12},
    {"rows": 6, "cols": 20, "section": 7},
    {"rows": 3, "cols": 10, "section": 4},
]


class Drape:
    """Finds the body under the cloth: the neck from its axis outwards and the torso by closest point."""

    def __init__(self, ref, centre_z, neck_y, tilt):
        keep = np.isin(ref.base, TORSO)
        faces = ref.faces[keep[ref.faces].all(axis=1)]
        self.tree = BVHTree.FromPolygons(ref.p.tolist(), faces.tolist())
        self.centre_z, self.neck_y, self.tilt = centre_z, neck_y, tilt

    def radial(self, angle):
        return np.array([math.sin(angle), 0.0, math.cos(angle)])

    def reach(self, angle, y):
        hit, _, _, distance = self.tree.ray_cast(Vector((0.0, y, self.centre_z)), Vector(self.radial(angle)), 0.4)
        return distance if hit else NECK_REACH

    def neck(self, angle, rise):
        """Point on the neck in the direction `angle`, climbing above the shoulder muscle where that is in the way."""
        limit = NECK_REACH + THROAT_REACH * math.cos(angle) ** 2
        y = self.neck_y - self.tilt * NECK_REACH * math.cos(angle)
        while self.reach(angle, y) > limit and y < self.neck_y + MAX_CLIMB:
            y += 0.003
        y += rise
        return np.array([0.0, y, self.centre_z]) + self.radial(angle) * min(self.reach(angle, y), limit)

    def closest(self, point):
        hit, normal, _, _ = self.tree.find_nearest(Vector(point))
        return np.array(hit), np.array(normal)

    def fall(self, angle, length, rows):
        """Path of `length` metres down the body from the neck, as points and body normals."""
        point = self.neck(angle, 0.0)
        pull = self.radial(angle) * 0.6 - np.array([0.0, 0.8, 0.0])
        points, normals = [], []
        steps = 6
        for row in range(rows + 1):
            surface, normal = self.closest(point)
            points.append(surface)
            normals.append(normal)
            for _ in range(steps):
                along = pull - normal * (pull @ normal)
                point = surface + along / max(np.linalg.norm(along), 1e-6) * length / (rows * steps)
                surface, normal = self.closest(point)
                point = surface
        return points, normals


def cowl_length(angle, front, side, back):
    pointed = math.exp(-(angle / 0.62) ** 2)
    behind = math.exp(-((abs(angle) - math.pi) / 0.8) ** 2)
    return side + (front - side) * pointed + (back - side) * behind


def cowl_fold(angle, t):
    """Folds hang in slack arcs between the shoulders and run out towards the hem."""
    slack = math.cos(angle) ** 2
    arc = math.sin(2 * math.pi * (2.6 * t - 0.35 * slack + 0.10 * math.sin(2 * angle + 0.8)))
    return (0.35 + 0.65 * slack) * (0.5 + 0.5 * arc) * math.sin(math.pi * min(1.0, 0.15 + 0.85 * t)) ** 0.5


def cowl(drape, detail, lengths, lift, fold, thickness, collar_clearance):
    rows, cols = detail["rows"], detail["cols"]
    angles = np.linspace(-math.pi, math.pi, cols + 1)
    points, normals = [], []
    for angle in angles:
        p, n = drape.fall(angle, cowl_length(angle, *lengths), rows)
        points.append(p)
        normals.append(n)
    grid = np.array(points).transpose(1, 0, 2)
    outward = np.array(normals).transpose(1, 0, 2)
    for _ in range(3):
        smooth = outward.copy()
        smooth[:, 1:-1] = (outward[:, :-2] + outward[:, 2:] + 2 * outward[:, 1:-1]) / 4
        smooth[:, 0] = smooth[:, -1] = (outward[:, 1] + outward[:, -2] + 2 * outward[:, 0]) / 4
        outward = smooth / np.linalg.norm(smooth, axis=2, keepdims=True)
    for j in range(rows + 1):
        for i, angle in enumerate(angles):
            grid[j, i] += outward[j, i] * (lift + fold * cowl_fold(angle, j / rows))
    for _ in range(max(2, cols // 10)):
        spread = grid.copy()
        spread[1:, 1:-1] = (grid[1:, :-2] + grid[1:, 2:] + 2 * grid[1:, 1:-1]) / 4
        spread[1:, 0] = spread[1:, -1] = (grid[1:, 1] + grid[1:, -2] + 2 * grid[1:, 0]) / 4
        for j in range(rows + 1):
            for i in range(cols + 1):
                surface, normal = drape.closest(spread[j, i])
                sunk = lift + collar_clearance * max(0.0, 1.0 - 2.0 * j / rows) - (spread[j, i] - surface) @ normal
                if sunk > 0:
                    spread[j, i] += normal * sunk
        grid = spread
    closed = [False] * rows
    return panel(grid, thickness, around(drape.centre_z), open_cols=(closed, closed))


def turn(drape, detail, rise, height, depth, gap, lean, phase):
    """One rolled turn of cloth: a flattened ring round the neck with creases running along it."""
    cols, section = detail["cols"], detail["section"]
    vertices, faces = [], []
    for i in range(cols):
        angle = 2 * math.pi * i / cols
        sag = lean * math.cos(angle + phase)
        slack = 1.0 + 0.16 * math.sin(2 * angle + phase) + 0.10 * math.sin(3 * angle + 1.7 * phase)
        base = drape.neck(angle, rise + sag)
        direction = drape.radial(angle)
        loose = gap * (1.0 + 0.8 * math.cos(angle) ** 2)
        for k in range(section):
            around_section = 2 * math.pi * k / section
            crease = 1.0 + 0.13 * math.cos(4 * around_section + 1.3 * math.sin(angle + phase)) if section > 7 else 1.0
            out = depth * slack * (1.0 + math.cos(around_section) * crease)
            up = height * slack * math.sin(around_section) * crease
            vertices.append(base + direction * (loose + out) + np.array([0.0, up, 0.0]))
    for i in range(cols):
        following = (i + 1) % cols
        for k in range(section):
            above = (k + 1) % section
            a, b = i * section + k, following * section + k
            c, d = following * section + above, i * section + above
            faces += [(a, b, c), (a, c, d)]
    ring = Mesh(np.array(vertices), faces)
    corners = ring.v[ring.f]
    if np.einsum("ij,ij->i", corners[:, 0], np.cross(corners[:, 1], corners[:, 2])).sum() < 0:
        ring.f = ring.f[:, ::-1]
    return ring


def add_scarf(g, lod, centre_z, neck_y, tilt, lengths, lift):
    detail = DETAIL[lod]
    drape = Drape(g.ref, centre_z, neck_y, tilt)
    g.add(lod, "scarf_cowl", "CLOTH2", cowl(drape, detail, lengths, lift, 0.013, 0.004, 0.006), TORSO_REGION)
    g.add(lod, "scarf_lower_turn", "CLOTH2", turn(drape, detail, 0.004, 0.021, 0.013, 0.007, 0.005, 0.4), NECK_REGION)
    g.add(lod, "scarf_upper_turn", "CLOTH2", turn(drape, detail, 0.030, 0.017, 0.011, 0.004, 0.006, 2.3), NECK_REGION)
