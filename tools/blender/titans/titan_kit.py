"""Shared shapes for the seven titans in this folder (one script per titan, fixed models, no seeds).

A titan is a handful of rigid pieces that the engine moves (titan_figure.cpp, "figure" in assets/districts/<map>.json).
Run one with Blender's Python module: python -I tools/blender/titans/<titan>.py [piece ...]
Metres at full size, Z up, the front looks towards -Y (the engine's +Z); the origin of a piece is its joint.
Writes assets/models/titans/<piece>.glb. Look at a whole titan next to its concept with tools/blender/titans/preview.py.
"""

import contextlib
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "structures"))

import bpy  # noqa: E402
import sector_kit  # noqa: E402
import worn_masks  # noqa: E402
from mathutils import Euler, Matrix, Vector  # noqa: E402
from sector_kit import city_kit  # noqa: E402
import sculpted_hand  # noqa: E402
import titan_plates  # noqa: E402
from titan_cloth import Hanging, drape  # noqa: E402, F401
from fine_shapes import SMOOTH_TURN, mm_detail, round_segments, smooth_line  # noqa: E402

OUT_DIR = os.path.join(city_kit.ROOT, "assets", "models", "titans")
FINER = 2
TITAN_UV = 0.09
MOULDED = ("gold", "bronze", "sun_gold", "black_iron", "royal_steel", "mask_steel", "steel", "silver")
DARKENS_WITHIN = 7.0
LEAST_LIGHT = 0.42
PAINTED = ("face_aetherion",)
GROWS_ALONG = ("bark",)
BARK_METRES = 5.0
TAU = 2 * math.pi
ARMOUR = ("black_iron", "rust", "red_plate", "verdigris", "royal_steel")
PANEL_FROM = 5.0
FIELD = 7.5
matte, glow = city_kit._matte, city_kit._glow

city_kit.hero.MAT_SPECS.update({
    "gold": matte((0.74, 0.49, 0.19), "titan_gold", 0.38, 0.45),
    "bronze": matte((0.52, 0.345, 0.18), "titan_bronze", 0.5, 0.4),
    "black_iron": matte((0.29, 0.24, 0.22), "titan_iron", 0.5, 0.4),
    "steel": matte((0.62, 0.62, 0.64), "titan_silver", 0.25, 0.9),
    "rust": matte((0.46, 0.345, 0.27), "titan_rusted", 0.6, 0.35),
    "red_plate": matte((0.48, 0.15, 0.115), "titan_red_plate", 0.5, 0.35),
    "verdigris": matte((0.50, 0.47, 0.38), "titan_verdigris", 0.52, 0.35),
    "copper_red": matte((0.62, 0.32, 0.18), "titan_bronze", 0.36, 0.8),
    "leather_black": matte((0.032, 0.029, 0.034), "titan_leather", 0.55),
    "leather_brown": matte((0.11, 0.052, 0.03), "titan_leather_brown", 0.6),
    "glove_plum": matte((0.05, 0.032, 0.062), "titan_leather_plum", 0.5),
    "cloth_cream": matte((0.43, 0.36, 0.28), "titan_cloth_ivory", 0.88, 0.0, True),
    "cloth_white": matte((0.58, 0.52, 0.44), "titan_cloth_ivory", 0.85, 0.0, True),
    "cloth_violet": matte((0.115, 0.045, 0.21), "titan_cloth_royal", 0.86, 0.0, True),
    "cloth_dusk": matte((0.045, 0.032, 0.062), "titan_cloth_dark", 0.9, 0.0, True),
    "cloth_navy": matte((0.075, 0.115, 0.26), "titan_cloth_navy", 0.86, 0.0, True),
    "cloth_plum": matte((0.085, 0.028, 0.05), "titan_cloth_dark", 0.88, 0.0, True),
    "cloth_crimson": matte((0.22, 0.025, 0.045), "titan_cloth_crimson", 0.9, 0.0, True),
    "cloth_rag": matte((0.17, 0.115, 0.085), "titan_leather_brown", 0.93, 0.0, True),
    "cloth_black": matte((0.028, 0.025, 0.032), "titan_cloth_dark", 0.92, 0.0, True),
    "royal_steel": matte((0.082, 0.098, 0.135), "titan_steel", 0.38, 0.42),
    "ivory_plate": matte((0.50, 0.44, 0.35), "titan_ivory_plate", 0.34, 0.25),
    "helm_silver": matte((0.42, 0.42, 0.47), "titan_silver", 0.26, 0.48),
    "dial_ivory": matte((0.60, 0.53, 0.42), None, 0.5),
    "leather_red": matte((0.17, 0.028, 0.03), "titan_leather_red", 0.5),
    "blossom": matte((0.40, 0.17, 0.62), None, 0.8),
    "blossom_light": matte((0.62, 0.40, 0.80), None, 0.8),
    "azure": glow((0.12, 0.42, 0.95), (0.05, 0.32, 1.0), 1.5),
    "cloth_ivory": matte((0.56, 0.485, 0.37), "titan_cloth_ivory", 0.86, 0.0, True),
    "cloth_royal": matte((0.082, 0.020, 0.135), "titan_cloth_royal", 0.84, 0.0, True),
    "mask_steel": matte((0.085, 0.078, 0.092), "titan_black", 0.36, 0.45),
    "deck_plate": matte((0.15, 0.135, 0.15), "titan_iron", 0.5, 0.4),
    "enamel_violet": matte((0.20, 0.05, 0.32), None, 0.22, 0.2),
    "sun_gold": matte((0.90, 0.60, 0.21), "titan_gold", 0.3, 0.48),
    "silver": matte((0.60, 0.58, 0.60), "titan_silver", 0.4, 0.45),
    "skin_old": matte((0.72, 0.47, 0.36), "titan_skin", 0.6),
    "hair_white": matte((0.80, 0.80, 0.80), "titan_hair", 0.7),
    "porcelain": matte((0.78, 0.74, 0.70), None, 0.3, 0.25),
    "eye_dark": matte((0.05, 0.05, 0.06), None, 0.3),
    "face_aetherion": matte((0.74, 0.52, 0.42), "titan_aetherion_face", 0.62),
    "felt_navy": matte((0.24, 0.31, 0.52), "titan_felt_navy", 0.95),
    "eye_white": matte((0.62, 0.58, 0.54), None, 0.25),
    "iris_storm": matte((0.12, 0.22, 0.30), None, 0.2),
    "bark": matte((0.80, 0.80, 0.80), "titan_bark", 0.9),
    "moss": matte((0.27, 0.34, 0.05), None, 0.95),
    "moss_dark": matte((0.15, 0.21, 0.035), None, 0.95),
    "ember": glow((0.95, 0.24, 0.02), (1.0, 0.20, 0.012), 1.7),
    "amber": glow((1.0, 0.50, 0.10), (1.0, 0.44, 0.07), 1.6),
    "halo": glow((1.0, 0.62, 0.20), (1.0, 0.56, 0.14), 1.5),
    "violet": glow((0.50, 0.14, 1.0), (0.46, 0.09, 1.0), 2.2),
    "gem_violet": glow((0.30, 0.06, 0.62), (0.32, 0.05, 0.72), 0.32),
    "window_azure": glow((0.10, 0.46, 0.66), (0.05, 0.42, 0.68), 1.1),
    "soul": glow((0.07, 0.72, 0.62), (0.05, 0.74, 0.62), 1.6),
    "reactor": glow((0.24, 0.80, 0.16), (0.20, 0.84, 0.12), 1.5),
})


MOULDING = ((-1, 0.45), (-0.80, 1.0), (-0.52, 1.0), (-0.40, 0.66), (0.40, 0.66), (0.52, 1.0), (0.80, 1.0), (1, 0.45), (1, -0.45), (0.72, -0.85), (-0.72, -0.85), (-1, -0.45))
RING = ((1, -0.6), (1, -0.34), (0.82, -0.26), (0.82, 0.26), (1, 0.34), (1, 0.6), (0.7, 0.95), (-0.7, 0.95), (-1, 0.6), (-1, -0.6), (-0.7, -0.95), (0.7, -0.95))
BRAID = ((-1.7, -0.3), (-1.25, 0.55), (-0.35, 0.62), (0, 0.95), (0.35, 0.62), (1.25, 0.55), (1.7, -0.3))


def smooth_tube(points, radii):
    """In-between points and radii on the gentle bends of a hose or limb."""
    if len(points) < 3:
        return points, radii
    line = smooth_line(points)
    sizes, k = [], 0
    for at in line:
        while k < len(points) - 2 and (at - points[k]).dot(points[k + 1] - points[k]) > (points[k + 1] - points[k]).length_squared * (1 - 1e-6):
            k += 1
        way = points[k + 1] - points[k]
        share = max(0.0, min(1.0, (at - points[k]).dot(way) / max(way.length_squared, 1e-12)))
        sizes.append(radii[k] + (radii[k + 1] - radii[k]) * share)
    return line, sizes


def finer_rings(rings):
    """In-between rings where a body bends gently from one authored ring to the next."""
    lines = [smooth_line_everywhere([ring[k] for ring in rings]) for k in range(len(rings[0]))]
    return [list(ring) for ring in zip(*lines)]


def smooth_line_everywhere(points):
    """Two points per span on a curve through all points, so that neighbouring lines keep equal counts."""
    points = [Vector(p) for p in points]
    last = len(points) - 1
    out = []
    for i in range(last):
        before, after = points[max(i - 1, 0)], points[min(i + 2, last)]
        if i == 0:
            before = points[0] * 2 - points[1]
        if i == last - 1:
            after = points[last] * 2 - points[last - 1]
        soft = [mm_detail.turn(before, points[i], points[i + 1]) < SMOOTH_TURN, mm_detail.turn(points[i], points[i + 1], after) < SMOOTH_TURN]
        before = before if soft[0] else points[i] * 2 - points[i + 1]
        after = after if soft[1] else points[i + 1] * 2 - points[i]
        out += [points[i], mm_detail.curve_point(before, points[i], points[i + 1], after, 0.5)]
    return [*out, points[last]]


class Titan(sector_kit.Sector):
    """Everything added inside `with p.at(...)` or `with p.mirrored()` is moved as one."""

    def __init__(self, name):
        super().__init__(name, "intact")
        self.name = name
        self.panelled = True
        self.worn = False
        self.hanging = Hanging()

    @contextlib.contextmanager
    def moved(self, matrix):
        around, self.parts, first = self.parts, {}, len(self.hanging.points)
        yield
        inside, self.parts = self.parts, around
        self.hanging.transform(first, matrix)
        for mat, bm in inside.items():
            bm.transform(matrix)
            mesh = bpy.data.meshes.new("part")
            bm.to_mesh(mesh)
            bm.free()
            self._bm(mat).from_mesh(mesh)
            bpy.data.meshes.remove(mesh)

    def at(self, place, rot=(0.0, 0.0, 0.0), scale=1.0):
        size = (scale, scale, scale) if isinstance(scale, (int, float)) else scale
        return self.moved(Matrix.Translation(place) @ Euler(rot, "XYZ").to_matrix().to_4x4() @ Matrix.Diagonal((*size, 1.0)))

    def side(self, sign):
        return self.moved(Matrix.Diagonal((sign, 1.0, 1.0, 1.0)))

    def along(self, a, b):
        """Local +Z runs from a to b, local -Y stays as far in front as it can."""
        d = (Vector(b) - Vector(a)).normalized()
        front = Vector((0, -1, 0)) if abs(d.y) < 0.96 else Vector((0, 0, 1))
        x = (-front).cross(d).normalized()
        y = d.cross(x)
        m = Matrix((x, y, d)).transposed().to_4x4()
        return self.moved(Matrix.Translation(a) @ m)

    def sheet(self, mat, shape, cols, rows, thick=0.4, lining=None, trim=None, rim=0.5, closed=False, smooth=True, edges="tblr", held=0.0):
        """A curved plate or cloth: shape(u, v) -> point, u and v in 0..1, the outside is where du x dv points away from the viewer. Cloth hangs free below v = held."""
        cols, rows = cols * FINER, rows * FINER
        pts = [[Vector(shape(i / cols, j / rows)) for i in range(cols + (0 if closed else 1))] for j in range(rows + 1)]
        n = len(pts[0])

        def normal(i, j):
            left, right = (pts[j][(i - 1) % n], pts[j][(i + 1) % n]) if closed else (pts[j][max(i - 1, 0)], pts[j][min(i + 1, n - 1)])
            up, down = pts[max(j - 1, 0)][i], pts[min(j + 1, rows)][i]
            d = (right - left).cross(down - up)
            return d.normalized() if d.length > 1e-6 else Vector((0, 0, 1))

        outer, inner = self._bm(mat), self._bm(lining or mat)
        a = [[outer.verts.new(pts[j][i]) for i in range(n)] for j in range(rows + 1)]
        b = [[inner.verts.new(pts[j][i] + normal(i, j) * thick) for i in range(n)] for j in range(rows + 1)]
        if mat.startswith("cloth"):
            self.hanging.add([pts, [[q + normal(i, j) * thick for i, q in enumerate(row)] for j, row in enumerate(pts)]], held)
        for j in range(rows):
            for i in range(cols):
                k = (i + 1) % n
                f = outer.faces.new((a[j][i], a[j + 1][i], a[j + 1][k], a[j][k]))
                g = inner.faces.new((b[j][i], b[j][k], b[j + 1][k], b[j + 1][i]))
                f.smooth = g.smooth = smooth
        side = self.outside(pts, normal)
        rim_lines = {"t": [(i, 0) for i in range(n)], "b": [(i, rows) for i in range(n)], "l": [(0, j) for j in range(rows + 1)], "r": [(n - 1, j) for j in range(rows + 1)]}
        for key, line in rim_lines.items():
            if closed and key in "lr":
                continue
            line = line + line[:1] if closed else line
            welt = [(pts[j][i], normal(i, j), thick) for i, j in line]
            self.strip(outer, welt, 0.0)
            if trim and key in edges:
                self.strip(self._bm(trim), welt, rim)
                if mat in ARMOUR and rim >= 0.75:
                    self.studs(trim, welt, rim, side)
        if mat in ARMOUR and trim and not closed and self.panelled:
            face = [[q + normal(i, j) * (thick if side * thick > 0 else 0.0) for i, q in enumerate(row)] for j, row in enumerate(pts)]
            self.panel(mat, face, lambda i, j: normal(i, j) * side)
        if mat.startswith("cloth") and trim and self.panelled:
            self.embroider(pts, normal, thick, trim, rim, closed, edges)

    @staticmethod
    def outside(pts, normal):
        """1 when the normals of a plate point to its bulging side, -1 when they point into the body."""
        rows, cols = len(pts) - 1, len(pts[0]) - 1
        middle = pts[rows // 2][cols // 2]
        bulge = middle - (pts[0][0] + pts[0][cols] + pts[rows][0] + pts[rows][cols]) / 4
        return 1 if bulge.dot(normal(cols // 2, rows // 2)) > 0.02 * (pts[0][0] - pts[rows][cols]).length else -1

    def studs(self, mat, welt, rim, side):
        """Bolt heads along the welt of an armour plate."""
        walked, gap = 0.0, rim * 2.6
        for (p, n, thick), (q, _, _) in zip(welt[:-1], welt[1:]):
            walked += (q - p).length
            if walked < gap:
                continue
            walked = 0.0
            out = n * side
            middle = p + n * thick * 0.5 + out * (abs(thick) * 0.5 + rim * 0.26)
            self.bolt(mat, middle, out, rim * 0.46)

    def bolt(self, mat, place, out, size):
        """A flat bolt head whose top looks along out."""
        self.box(mat, tuple(place), (size, size, size * 0.42), rot=tuple(Vector(out).to_track_quat("Z", "Y").to_euler()), bevel=size * 0.16)

    def panel(self, mat, pts, out):
        """Smaller plates riveted onto a large one, more of them the larger it is, so that no surface of a giant stays empty."""
        rows, cols = len(pts) - 1, len(pts[0]) - 1
        wide, high = (pts[rows // 2][cols] - pts[rows // 2][0]).length, (pts[rows][cols // 2] - pts[0][cols // 2]).length
        if min(wide, high) < PANEL_FROM or cols < 6 or rows < 6:
            return
        i0, i1 = max(1, round(cols * 0.15)), cols - max(1, round(cols * 0.15))
        j0, j1 = max(1, round(rows * 0.18)), rows - max(1, round(rows * 0.18))
        across = [(a, b) for a, b in self.fields(i0, i1, wide)]
        down = [(a, b) for a, b in self.fields(j0, j1, high)]
        for m, (ia, ib) in enumerate(across):
            for k, (ja, jb) in enumerate(down):
                self.field(mat, pts, out, (ia, ib, ja, jb), 0.5 if (m + k) % 2 == 0 else 0.34)

    @staticmethod
    def fields(first, last, size):
        """Splits a run of grid lines into plates of about FIELD metres with a gap of one line between them."""
        count = max(1, min(int(size / FIELD), (last - first + 1) // 4))
        edges = [round(first + (last + 1 - first) * k / count) for k in range(count + 1)]
        return [(a, b - 1) for a, b in zip(edges[:-1], edges[1:])]

    def field(self, mat, pts, out, area, lift):
        i0, i1, j0, j1 = area
        bm = self._bm(mat)
        top = {(i, j): bm.verts.new(pts[j][i] + out(i, j) * lift) for j in range(j0, j1 + 1) for i in range(i0, i1 + 1)}
        for j in range(j0, j1):
            for i in range(i0, i1):
                bm.faces.new((top[i, j], top[i, j + 1], top[i + 1, j + 1], top[i + 1, j])).smooth = True
        ring = [(i, j0) for i in range(i0, i1)] + [(i1, j) for j in range(j0, j1)] + [(i, j1) for i in range(i1, i0, -1)] + [(i0, j) for j in range(j1, j0, -1)]
        foot = []
        for i, j in ring:
            ii, jj = i + (-1 if i == i0 else 1 if i == i1 else 0) * 0.3, j + (-1 if j == j0 else 1 if j == j1 else 0) * 0.3
            a, b = min(int(math.floor(ii)), len(pts[0]) - 2), min(int(math.floor(jj)), len(pts) - 2)
            s, t = ii - a, jj - b
            low = (pts[b][a] * (1 - s) + pts[b][a + 1] * s) * (1 - t) + (pts[b + 1][a] * (1 - s) + pts[b + 1][a + 1] * s) * t
            foot.append(bm.verts.new(low - out(i, j) * 0.05))
        for k in range(len(ring)):
            m = (k + 1) % len(ring)
            bm.faces.new((top[ring[k]], top[ring[m]], foot[m], foot[k]))
        for i, j in ((i0, j0), (i1, j0), (i0, j1), (i1, j1)):
            ii, jj = i + (1 if i == i0 else -1), j + (1 if j == j0 else -1)
            place = (pts[j][i] + pts[jj][ii]) * 0.5 + out(i, j) * (lift + 0.1)
            self.bolt("bronze", place, out(i, j), 0.62)

    def embroider(self, pts, normal, thick, trim, rim, closed, edges):
        """A second, thinner braid inside the hem of a large cloth with stitched lozenges between the two."""
        rows, cols = len(pts) - 1, len(pts[0]) - 1
        wide, high = (pts[rows // 2][cols] - pts[rows // 2][0]).length, (pts[rows][cols // 2] - pts[0][cols // 2]).length
        reach = rim * 3.2
        if min(wide, high) < reach * 3.5:
            return

        def at(u, v):
            i, j = min(int(u), cols - 1), min(int(v), rows - 1)
            s, t = u - i, v - j
            q = (pts[j][i] * (1 - s) + pts[j][i + 1] * s) * (1 - t) + (pts[j + 1][i] * (1 - s) + pts[j + 1][i + 1] * s) * t
            return q, normal(min(cols, round(u)), min(rows, round(v))) * (-1 if thick > 0 else 1)

        du, dv = min(cols * 0.3, reach / wide * cols), min(rows * 0.3, reach / high * rows)
        left, right = du if "l" in edges and not closed else 0, cols - (du if "r" in edges and not closed else 0)
        upper, lower = dv if "t" in edges else 0, rows - (dv if "b" in edges else 0)
        runs = []
        if "b" in edges:
            runs.append((((left, lower), (right, lower)), (0, dv * 0.5), cols, wide))
        if "l" in edges and not closed:
            runs.append((((left, upper), (left, lower)), (-du * 0.5, 0), rows, high))
        if "r" in edges and not closed:
            runs.append((((right, upper), (right, lower)), (du * 0.5, 0), rows, high))
        for ((u0, v0), (u1, v1)), (su, sv), steps, length in runs:
            line = []
            for k in range(steps + 1):
                q, n = at(u0 + (u1 - u0) * k / steps, v0 + (v1 - v0) * k / steps)
                line.append(q + n * 0.10)
            self.tube(trim, line, rim * 0.24, 5)
            for k in range(int(length / (rim * 5.0))):
                t = (k + 0.5) / int(length / (rim * 5.0))
                q, n = at(u0 + (u1 - u0) * t + su, v0 + (v1 - v0) * t + sv)
                ahead, _ = at(min(cols, u0 + (u1 - u0) * min(1, t + 0.02) + su), min(rows, v0 + (v1 - v0) * min(1, t + 0.02) + sv))
                x = (ahead - q).normalized() if (ahead - q).length > 1e-5 else Vector((1, 0, 0))
                y = n.cross(x).normalized()
                bm, w = self._bm(trim), rim * 0.62
                ring = [bm.verts.new(q + n * 0.06 + d) for d in (x * w * 1.5, y * w, -x * w * 1.5, -y * w)]
                crown = bm.verts.new(q + n * (0.10 + rim * 0.3))
                for m in range(4):
                    bm.faces.new((ring[m], ring[(m + 1) % 4], crown))

    def trace(self, mat, shape, line, radius, centre=(0.0, 0.0), lift=0.12):
        """A braid sewn onto a cloth: a line of (u, v) on its surface, raised away from the axis through centre."""
        step, out = 0.004, []
        for (u0, v0), (u1, v1) in zip(line[:-1], line[1:]):
            for k in range(4):
                out.append((u0 + (u1 - u0) * k / 4, v0 + (v1 - v0) * k / 4))
        out.append(line[-1])
        raised = []
        for u, v in out:
            u, v = min(max(u, step), 1 - step), min(max(v, step), 1 - step)
            q = Vector(shape(u, v))
            n = (Vector(shape(u + step, v)) - Vector(shape(u - step, v))).cross(Vector(shape(u, v + step)) - Vector(shape(u, v - step))).normalized()
            away = Vector((q.x - centre[0], q.y - centre[1], 0))
            up = n if n.dot(away) > 0 else -n
            raised.append((q + up * lift, up))
        self.braid(mat, raised, radius)

    def braid(self, mat, line, radius):
        """A flat stitched cord with a raised spine; `line` holds points and the direction away from the cloth."""
        bm, rings = self._bm(mat), []
        for k, (q, up) in enumerate(line):
            along = line[min(k + 1, len(line) - 1)][0] - line[max(k - 1, 0)][0]
            aside = along.cross(up)
            aside = aside.normalized() if aside.length > 1e-7 else Vector((1, 0, 0))
            rings.append([bm.verts.new(q + (aside * x + up * y) * radius) for x, y in BRAID])
        for r0, r1 in zip(rings[:-1], rings[1:]):
            for k in range(len(BRAID)):
                m = (k + 1) % len(BRAID)
                bm.faces.new((r0[k], r0[m], r1[m], r1[k])).smooth = True
                bm.edges.get((r0[k], r1[k])).smooth = False
        bm.faces.new(rings[0])
        bm.faces.new(rings[-1])

    def cutout(self, mat, surface, radius, outline, thick, **more):
        """A plate with any outline on a curved body, see titan_plates.py; pairs are made with `halves`."""
        titan_plates.cutout(self, mat, surface, radius, outline, thick, **more)

    def halves(self, mat, surface, radius, outline, thick, **more):
        for s in (-1, 1):
            self.cutout(mat, surface, radius, [(s * a, z) for a, z in outline], thick, **more)

    def solid(self, mat, points, faces, uv=None):
        """A finished mesh; with `uv` it brings its own painting along (materials in PAINTED)."""
        bm = self._bm(mat)
        verts = [bm.verts.new(q) for q in points]
        layer = bm.loops.layers.uv.verify() if uv is not None else None
        for face in {tuple(sorted(face)): face for face in faces}.values():
            made = bm.faces.new([verts[k] for k in face])
            made.smooth = True
            if layer is not None:
                for loop, k in zip(made.loops, face):
                    loop[layer].uv = uv[k]

    def _assign_cubic_uvs(self, bm, scale=0.25):
        if scale is not None:
            super()._assign_cubic_uvs(bm, scale)

    def uv_scale(self, mat_name):
        if mat_name in PAINTED + GROWS_ALONG:
            return None
        return TITAN_UV if (city_kit.hero.MAT_SPECS[mat_name][5] or "").startswith("titan_") else super().uv_scale(mat_name)

    def torus_ring(self, mat, center, major_r, minor_r, segs=36, tube_segs=10, rot=(0.0, 0.0, 0.0)):
        """Metal rings are moulded: two raised lips around a groove, held by riveted collars. Everything that glows stays round."""
        if mat not in MOULDED or minor_r < 0.24 or major_r < minor_r * 3:
            return super().torus_ring(mat, center, major_r, minor_r, segs, tube_segs, rot)
        turn = Euler(rot, "XYZ").to_matrix()
        steps = round_segments(segs, major_r)

        def section(a, size):
            out = Vector((math.cos(a), math.sin(a), 0))
            return [Vector(center) + turn @ (out * (major_r + minor_r * size * x) + Vector((0, 0, minor_r * size * y))) for x, y in RING]

        self.moulded(mat, [section(TAU * k / steps, 1.0) for k in range(steps)], True)
        collars = max(4, min(18, round(TAU * major_r / (minor_r * 15))))
        half = min(0.12, minor_r * 0.9 / major_r)
        for k in range(collars):
            a = TAU * (k + 0.5) / collars
            self.moulded(mat, [section(a - half, 1.12), section(a - half * 0.8, 1.26), section(a + half * 0.8, 1.26), section(a + half, 1.12)], False)
            if minor_r > 0.4:
                out = turn @ Vector((math.cos(a), math.sin(a), 0))
                self.bolt(mat, Vector(center) + out * (major_r + minor_r * 1.2), out, minor_r * 0.62)

    def moulded(self, mat, rings, closed):
        """Skins equal cross sections with crisp edges along the run."""
        bm, count = self._bm(mat), len(rings[0])
        made = [[bm.verts.new(q) for q in ring] for ring in rings]
        for i in range(len(made) if closed else len(made) - 1):
            r0, r1 = made[i], made[(i + 1) % len(made)]
            for j in range(count):
                m = (j + 1) % count
                bm.faces.new((r0[j], r1[j], r1[m], r0[m])).smooth = closed
                bm.edges.get((r0[j], r1[j])).smooth = False
        if not closed:
            bm.faces.new(made[0])
            bm.faces.new(made[-1])

    def ornament(self, shape, u, v, high, wide=None, mat="gold", centre=(0.0, 0.0), lift=0.12, radius=None):
        """An embroidered cross with scrolls, laid onto a cloth so that it follows every fold; sizes in metres, a negative height where v runs upwards."""
        step = 0.004
        du = (Vector(shape(min(1, u + step), v)) - Vector(shape(max(0, u - step), v))).length / (2 * step)
        dv = (Vector(shape(u, min(1, v + step))) - Vector(shape(u, max(0, v - step)))).length / (2 * step)
        half_w, half_h, radius = (wide or high * 0.62) / 2 / max(du, 0.1), high / 2 / max(dv, 0.1), radius or abs(high) * 0.03
        lines = [([(0, -1), (0, 1)], 1.5), ([(-0.62, 0.42), (0.62, 0.42)], 1.5)]
        for s in (-1, 1):
            lines += [([(0, -0.25), (0.34 * s, -0.12), (0.62 * s, 0.08), (0.66 * s, 0.24), (0.44 * s, 0.26), (0.36 * s, 0.12)], 1.0),
                      ([(0, -0.95), (0.36 * s, -0.86), (0.68 * s, -0.6), (0.66 * s, -0.38), (0.42 * s, -0.36), (0.36 * s, -0.54)], 1.0),
                      ([(0, 0.95), (0.2 * s, 0.8), (0.24 * s, 0.62), (0, 0.5)], 1.0), ([(0.62 * s, 0.32), (0.76 * s, 0.42), (0.62 * s, 0.52)], 1.0)]
        for line, share in lines:
            self.trace(mat, shape, [(u + x * half_w, v - y * half_h) for x, y in line], radius * share, centre, lift)

    def hatch(self, place, turn, wide, high, mat="black_iron"):
        """A service door for people: frame, hinges, wheel. Faces -Y before it is turned."""
        with self.at(place, turn):
            self.box(mat, (0, 0, 0), (wide, 0.7, high), bevel=0.18)
            self.box("bronze", (0, 0.12, 0), (wide * 1.22, 0.6, high * 1.16), bevel=0.16)
            self.torus_ring("gold", (0, -0.55, 0), wide * 0.2, wide * 0.045, segs=12, tube_segs=5, rot=(math.pi / 2, 0, 0))
            self.beam("gold", (-wide * 0.2, -0.55, 0), (wide * 0.2, -0.55, 0), wide * 0.05, 0.1)
            for z in (-high * 0.3, high * 0.3):
                self.box("bronze", (-wide * 0.5, -0.32, z), (wide * 0.3, 0.3, high * 0.1), bevel=0.06)

    def ladder(self, a, b, across, wide=1.5, mat="bronze"):
        """Rungs a person could climb: their size shows how large the titan is."""
        a, b, side = Vector(a), Vector(b), Vector(across).normalized() * wide / 2
        for s in (-1, 1):
            self.beam(mat, tuple(a + side * s), tuple(b + side * s), 0.2, 0.2)
        for k in range(int((b - a).length / 0.95)):
            q = a + (b - a).normalized() * (0.5 + 0.95 * k)
            self.beam(mat, tuple(q - side), tuple(q + side), 0.15, 0.15)

    def railing(self, points, high=2.4, mat="bronze", every=1):
        """Posts with ball heads and two rails along the points, upright along Z."""
        line = [Vector(q) for q in points]
        for share in (0.55, 1.0):
            self.tube(mat, [q + Vector((0, 0, high * share)) for q in line], 0.15, 5)
        for q in line[::every]:
            self.beam(mat, tuple(q), tuple(q + Vector((0, 0, high))), 0.24, 0.24)
            self.lathe("gold", tuple(q + Vector((0, 0, high))), [(0, -0.1), (0.28, 0.1), (0.28, 0.35), (0, 0.55)], segs=8)

    def gauge(self, place, turn, radius, light="amber"):
        """A lit dial with ticks and a needle that faces -Y before it is turned."""
        with self.at(place, turn):
            self.cyl("bronze", (0, 0.5, 0), radius * 1.15, radius * 1.15, 0.8, segs=18, rot=(math.pi / 2, 0, 0))
            self.cyl(light, (0, -0.28, 0), radius * 0.86, radius * 0.86, 0.12, segs=18, rot=(math.pi / 2, 0, 0))
            self.torus_ring("gold", (0, -0.36, 0), radius, radius * 0.14, segs=20, tube_segs=6, rot=(math.pi / 2, 0, 0))
            for k in range(7):
                a = -0.6 + (math.pi + 1.2) * k / 6
                c, s = math.cos(a), math.sin(a)
                self.beam("black_iron", (c * radius * 0.62, -0.44, s * radius * 0.62), (c * radius * 0.8, -0.44, s * radius * 0.8), 0.1, 0.1)
            self.beam("black_iron", (-radius * 0.12, -0.48, -radius * 0.1), (radius * 0.46, -0.48, radius * 0.38), radius * 0.09, 0.1)

    def hose(self, mat, points, radius, clamps=4, clamp="bronze"):
        """A bent pipe with flanges along its way."""
        self.curve(mat, points, radius, 9, 6)
        pts = [Vector(q) for q in points]
        for k in range(clamps):
            t = (k + 0.5) / clamps * (len(pts) - 1)
            i = min(int(t), len(pts) - 2)
            t -= i
            p0, p1, p2, p3 = pts[max(i - 1, 0)], pts[i], pts[i + 1], pts[min(i + 2, len(pts) - 1)]
            q = 0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3)
            d = 0.5 * ((p2 - p0) + 2 * (2 * p0 - 5 * p1 + 4 * p2 - p3) * t + 3 * (3 * p1 - p0 - 3 * p2 + p3) * t * t)
            d.normalize()
            self.tube(clamp, [q - d * radius * 0.4, q + d * radius * 0.4], radius * 1.3, 12, smooth=False)

    def louvres(self, place, turn, wide, high, count=5, mat="black_iron", light=None):
        """A framed vent with slanted blades that faces -Y before it is turned; light glows behind them."""
        with self.at(place, turn):
            self.box(light or "rust", (0, 0.15, 0), (wide, 0.3, high), bevel=0.05)
            for s in (-1, 1):
                self.beam("bronze", (s * wide / 2, -0.15, -high / 2), (s * wide / 2, -0.15, high / 2), 0.4, 0.7)
                self.beam("bronze", (-wide / 2, -0.15, s * high / 2), (wide / 2, -0.15, s * high / 2), 0.4, 0.7)
            for k in range(count):
                self.box(mat, (0, -0.2, (k + 0.5 - count / 2) * high / count), (wide, 0.14, high / count * 0.8), rot=(0.7, 0, 0))

    @staticmethod
    def strip(bm, line, wide):
        """Closes the rim of a sheet, as a rounded welt when it is wide."""
        rings = []
        for k, (p, n, thick) in enumerate(line):
            ahead = (line[min(k + 1, len(line) - 1)][0] - line[max(k - 1, 0)][0])
            across = ahead.cross(n).normalized() if ahead.length > 1e-6 else Vector((1, 0, 0))
            if wide <= 0:
                rings.append([bm.verts.new(p), bm.verts.new(p + n * thick)])
                continue
            middle = p + n * thick * 0.5
            depth = thick * 0.5 + wide * 0.28
            rings.append([bm.verts.new(middle + across * wide * x * 0.5 + n * depth * y) for x, y in MOULDING])
        size = len(rings[0])
        for r0, r1 in zip(rings[:-1], rings[1:]):
            for k in range(size if size > 2 else 1):
                f = bm.faces.new((r0[k], r0[(k + 1) % size], r1[(k + 1) % size], r1[k]))
                f.smooth = size > 2
        if size > 2:
            for r0, r1 in zip(rings[:-1], rings[1:]):
                for a, b in zip(r0, r1):
                    bm.edges.get((a, b)).smooth = False
            bm.faces.new(rings[0])
            bm.faces.new(rings[-1])

    def tube(self, mat, points, radii, segs=9, smooth=True):
        """A bent root, hose, limb or finger with its own radius at every point."""
        bm = self._bm(mat)
        pts = [Vector(q) for q in points]
        radii = [radii] * len(pts) if isinstance(radii, (int, float)) else radii
        segs = round_segments(segs, max(radii))
        pts, radii = smooth_tube(pts, radii)
        rings = []
        side = Vector((1, 0, 0)) if abs((pts[-1] - pts[0]).normalized().x) < 0.9 else Vector((0, 1, 0))
        for i, q in enumerate(pts):
            along = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
            side = (side - along * side.dot(along)).normalized()
            up = along.cross(side)
            rings.append([bm.verts.new(q + (side * math.cos(TAU * k / segs) + up * math.sin(TAU * k / segs)) * radii[i]) for k in range(segs)])
        layer = bm.loops.layers.uv.verify() if mat in GROWS_ALONG else None
        around, run = max(1, round(TAU * max(radii) / BARK_METRES)), 0.0
        for i, (r0, r1) in enumerate(zip(rings[:-1], rings[1:])):
            onward = run + (pts[i + 1] - pts[i]).length / BARK_METRES
            for k in range(segs):
                f = bm.faces.new((r0[k], r0[(k + 1) % segs], r1[(k + 1) % segs], r1[k]))
                f.smooth = smooth
                if layer:
                    for loop, u, v in zip(f.loops, (k, k + 1, k + 1, k), (run, run, onward, onward)):
                        loop[layer].uv = (u / segs * around, v)
            run = onward
        bm.faces.new(rings[0])
        bm.faces.new(rings[-1])

    def curve(self, mat, points, radii, segs=9, steps=5):
        """A tube through a smooth line over the points."""
        pts = [Vector(q) for q in points]
        radii = [radii] * len(pts) if isinstance(radii, (int, float)) else list(radii)
        line, sizes = [], []
        for i in range(len(pts) - 1):
            p0, p1, p2, p3 = pts[max(i - 1, 0)], pts[i], pts[i + 1], pts[min(i + 2, len(pts) - 1)]
            for k in range(steps + (1 if i == len(pts) - 2 else 0)):
                t = k / steps
                line.append(0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
                sizes.append(radii[i] + (radii[i + 1] - radii[i]) * t)
        self.tube(mat, line, sizes, segs)

    def loft(self, mat, rings, smooth=True, caps=True):
        """Skins closed rings of points."""
        bm = self._bm(mat)
        if smooth:
            rings = finer_rings(rings)
        made = [[bm.verts.new(q) for q in ring] for ring in rings]
        n = len(made[0])
        for r0, r1 in zip(made[:-1], made[1:]):
            for k in range(n):
                f = bm.faces.new((r0[k], r0[(k + 1) % n], r1[(k + 1) % n], r1[k]))
                f.smooth = smooth
        if caps:
            bm.faces.new(made[0])
            bm.faces.new(made[-1])

    def slab(self, mat, sections, power=0.45, segs=16, smooth=True):
        """A limb-like body along Z: sections of (z, half width, half depth[, y shift]) with rounded rectangular cuts."""
        segs *= FINER
        rings = []
        for z, half, deep, *shift in sections:
            ring = []
            for k in range(segs):
                a = TAU * (k + 0.5) / segs
                c, s = math.cos(a), math.sin(a)
                ring.append((math.copysign(abs(c) ** power, c) * half, math.copysign(abs(s) ** power, s) * deep + (shift[0] if shift else 0.0), z))
            rings.append(ring)
        self.loft(mat, rings, smooth)

    def plate(self, mat, trim, top, bottom, r_top, r_bottom, half, turn=0.0, bulge=0.5, point=0.0, cols=8, rows=5, rim=0.6, thick=0.7, squash=1.0):
        """A curved armour plate around the Z axis: half its opening angle, turn 0 = front, point lets the lower middle hang down."""

        def shape(u, v):
            u = u * 2 - 1
            a = turn + u * half
            r = r_top + (r_bottom - r_top) * v + bulge * math.sin(math.pi * v)
            return (math.sin(a) * r, -math.cos(a) * r * squash, top + (bottom - top) * v - point * (1 - abs(u)) * v)

        self.sheet(mat, shape, cols, rows, -thick, None, trim, rim)
        high, wide = abs(top - bottom), half * (r_top + r_bottom)
        if mat == "royal_steel" and trim and min(high, wide) > 5.5:
            self.filigree(shape, 0.5, 0.5, min(high * 0.62, wide * 0.8), lift=thick + 0.7)

    def filigree(self, shape, u, v, high, mat="gold", centre=(0.0, 0.0), lift=0.12):
        """Engraved foliage inlaid with gold: a stem with three pairs of curled leaves, laid onto a plate."""
        step = 0.004
        du = (Vector(shape(min(1, u + step), v)) - Vector(shape(max(0, u - step), v))).length / (2 * step)
        dv = (Vector(shape(u, min(1, v + step))) - Vector(shape(u, max(0, v - step)))).length / (2 * step)
        half_w, half_h, radius = abs(high) * 0.32 / max(du, 0.1), high / 2 / max(dv, 0.1), abs(high) * 0.02
        lines = [([(0, -1.0), (0, 0.55)], 1.3), ([(0, 0.55), (0.16, 0.74), (0, 1.0), (-0.16, 0.74), (0, 0.55)], 1.1)]
        for s in (-1, 1):
            lines += [([(0, -0.9), (0.5 * s, -0.86), (0.9 * s, -0.6), (0.86 * s, -0.36), (0.6 * s, -0.36), (0.58 * s, -0.54)], 1.0),
                      ([(0, -0.45), (0.4 * s, -0.36), (0.72 * s, -0.08), (0.62 * s, 0.14), (0.4 * s, 0.1), (0.42 * s, -0.06)], 1.0),
                      ([(0, 0.05), (0.3 * s, 0.14), (0.48 * s, 0.38), (0.36 * s, 0.56), (0.2 * s, 0.46)], 0.9)]
        for line, share in lines:
            self.trace(mat, shape, [(u + x * half_w, v - y * half_h) for x, y in line], radius * share, centre, lift)

    def compass(self, place, size, thick=0.4, rot=(0.0, 0.0, 0.0), mat="gold"):
        """The eight-pointed star of the sky fleet; faces -Y before it is turned."""
        with self.at(place, rot):
            self.torus_ring(mat, (0, 0, 0), size * 0.27, thick * 0.35, segs=28, tube_segs=6, rot=(math.pi / 2, 0, 0))
            for k in range(8):
                a = TAU * k / 8
                c, s = math.cos(a), math.sin(a)
                reach, wide = (size * 0.5, size * 0.075) if k % 2 == 0 else (size * 0.33, size * 0.055)
                near = size * 0.1
                self.loft(mat, [[(c * near - s * w, y, s * near + c * w) for w, y in ((-wide, 0), (0, -thick), (wide, 0), (0, thick * 0.4))], [(c * reach, y, s * reach) for y in (0, -0.02, 0, 0.02)]], smooth=False)
            self.lathe(mat, (0, -thick * 0.5, 0), [(0, size * 0.1), (size * 0.09, 0), (0, -size * 0.1)], segs=10)

    def band(self, mat, z, radius, thick=0.5, height=1.0, segs=24):
        self.lathe(mat, (0, 0, z), [(radius - 0.3, height / 2), (radius + thick, height / 2 - height * 0.12), (radius + thick, -height / 2 + height * 0.12), (radius - 0.3, -height / 2)], segs=segs, smooth=False)

    def rivets(self, mat, z, radius, count, size=0.45, start=0.0, sweep=TAU):
        for k in range(count):
            a = start + sweep * k / count
            self.box(mat, (math.sin(a) * radius, -math.cos(a) * radius, z), (size, size, size), rot=(0, 0, a), bevel=size * 0.3)

    def rivet_line(self, mat, a, b, count, size=0.45):
        for k in range(count):
            t = (k + 0.5) / count
            self.box(mat, tuple(x + (y - x) * t for x, y in zip(a, b)), (size, size, size), bevel=size * 0.3)

    def piston(self, a, b, radius, rod="steel", sleeve="gold", share=0.55):
        a, b = Vector(a), Vector(b)
        mid = a + (b - a) * share
        self.tube(rod, [mid, b], radius * 0.55, 10)
        self.tube(sleeve, [a, mid], radius, 12)
        d = (b - a).normalized()
        for q in (a, mid):
            self.tube("bronze", [q - d * radius * 0.35, q + d * radius * 0.35], radius * 1.25, 12)

    def axle(self, mat, centre, radius, width, axis="X", cap="gold"):
        rot = (0, math.pi / 2, 0) if axis == "X" else (math.pi / 2, 0, 0)
        step = Vector((1, 0, 0)) if axis == "X" else Vector((0, -1, 0))
        c = Vector(centre)
        self.cyl(mat, tuple(c - step * width / 2), radius, radius, width, segs=20, rot=rot)
        for sign in (-1, 1):
            foot = c + step * (sign * width / 2)
            self.torus_ring(cap, tuple(foot), radius * 0.86, radius * 0.16, segs=22, tube_segs=6, rot=rot)
            self.cyl(cap, tuple(foot - step * radius * 0.12), radius * 0.45, radius * 0.45, radius * 0.24 + 0.2, segs=12, rot=rot)

    def gear(self, mat, centre, radius, teeth=10, thick=0.8, turn=(0, 0, 0), spokes=6, hub=None):
        """A flat gear that faces -Y before it is turned."""
        with self.at(centre, turn):
            bm = self._bm(mat)
            inner, outer = radius * 0.62, radius
            for side in (0, 1):
                y = -thick / 2 if side == 0 else thick / 2
                ring = []
                for k in range(teeth * 4):
                    a = TAU * k / (teeth * 4)
                    r = outer if k % 4 in (0, 1) else outer * 0.82
                    ring.append((bm.verts.new((math.cos(a) * r, y, math.sin(a) * r)), bm.verts.new((math.cos(a) * inner, y, math.sin(a) * inner))))
                if side == 0:
                    front = ring
                n = len(ring)
                for k in range(n):
                    m = (k + 1) % n
                    bm.faces.new((ring[k][0], ring[m][0], ring[m][1], ring[k][1]))
            n = len(front)
            for k in range(n):
                m = (k + 1) % n
                bm.faces.new((front[k][0], front[m][0], ring[m][0], ring[k][0]))
                bm.faces.new((front[k][1], front[m][1], ring[m][1], ring[k][1]))
            for k in range(spokes):
                a = TAU * k / spokes
                self.beam(mat, (math.cos(a) * radius * 0.2, 0, math.sin(a) * radius * 0.2), (math.cos(a) * inner * 1.05, 0, math.sin(a) * inner * 1.05), radius * 0.12, thick * 0.7)
            self.cyl(hub or mat, (0, thick * 0.6, 0), radius * 0.27, radius * 0.27, thick * 1.2, segs=14, rot=(math.pi / 2, 0, 0))

    def chain(self, mat, points, link=1.2, thick=0.22):
        """Links along a polyline."""
        line = [Vector(q) for q in points]
        lengths = [(b - a).length for a, b in zip(line[:-1], line[1:])]
        count = max(1, int(sum(lengths) / (link * 0.78)))
        for k in range(count):
            s = (k + 0.5) / count * sum(lengths)
            i = 0
            while i < len(lengths) - 1 and s > lengths[i]:
                s -= lengths[i]
                i += 1
            d = (line[i + 1] - line[i]).normalized()
            with self.moved(Matrix.Translation(line[i] + d * s) @ d.to_track_quat("X", "Z").to_matrix().to_4x4() @ Matrix.Rotation(k * math.pi / 2, 4, "X") @ Matrix.Diagonal((1.0, 0.62, 1.0, 1.0))):
                self.torus_ring(mat, (0, 0, 0), link * 0.5, thick, segs=10, tube_segs=5)

    def lantern(self, light, height, frame="gold", segs=6):
        """Hangs from the origin."""
        r = height * 0.24
        self.torus_ring(frame, (0, 0, -height * 0.05), height * 0.06, height * 0.016, segs=12, tube_segs=5, rot=(math.pi / 2, 0, 0))
        self.lathe(frame, (0, 0, 0), [(0, -height * 0.08), (r * 0.3, -height * 0.12), (r * 0.42, -height * 0.18), (r * 1.25, -height * 0.3), (r * 1.25, -height * 0.34), (r * 0.9, -height * 0.36), (0, -height * 0.36)], segs=segs * 2, smooth=False)
        self.lathe(light, (0, 0, 0), [(0, -height * 0.355), (r * 0.8, -height * 0.36), (r * 0.72, -height * 0.74), (0, -height * 0.745)], segs=segs, smooth=False)
        for k in range(segs):
            a = TAU * k / segs
            self.beam(frame, (math.cos(a) * r * 0.86, math.sin(a) * r * 0.86, -height * 0.35), (math.cos(a) * r * 0.78, math.sin(a) * r * 0.78, -height * 0.75), height * 0.03, height * 0.03)
        self.torus_ring(frame, (0, 0, -height * 0.55), r * 0.84, height * 0.014, segs=segs * 2, tube_segs=4)
        self.lathe(frame, (0, 0, 0), [(0, -height * 0.735), (r * 1.05, -height * 0.74), (r * 1.05, -height * 0.78), (r * 0.5, -height * 0.85), (r * 0.18, -height * 0.9), (r * 0.24, -height * 0.94), (0, -height)], segs=segs * 2, smooth=False)

    def cross(self, mat, centre, height, thick=0.5, turn=(0, 0, 0)):
        """A flared cross that faces -Y before it is turned."""
        with self.at(centre, turn):
            h = height / 2
            bar, wide = h * 0.13, h * 0.24
            arms = [((0, -h), (0, h * 0.35)), ((0, h), (0, h * 0.35)), ((-h * 0.62, h * 0.35), (0, h * 0.35)), ((h * 0.62, h * 0.35), (0, h * 0.35))]
            for (x0, z0), (x1, z1) in arms:
                d = Vector((x1 - x0, 0, z1 - z0)).normalized()
                s = Vector((d.z, 0, -d.x))
                a, b, c = Vector((x0, 0, z0)), Vector((x0, 0, z0)) + d * h * 0.22, Vector((x1, 0, z1)) + d * bar
                ring = [a - d * wide * 0.5, a + s * wide, b + s * bar, c + s * bar, c - s * bar, b - s * bar, a - s * wide]
                self.loft(mat, [[tuple(q + Vector((0, y, 0))) for q in ring] for y in (-thick / 2, thick / 2)], smooth=False)

    def anchor(self, mat, centre, height, thick=0.5, turn=(0, 0, 0)):
        """An anchor that faces -Y before it is turned."""
        with self.at(centre, turn):
            h = height / 2
            self.torus_ring(mat, (0, 0, h * 0.86), h * 0.15, thick * 0.4, segs=14, tube_segs=5, rot=(math.pi / 2, 0, 0))
            self.beam(mat, (0, 0, h * 0.72), (0, 0, -h * 0.86), h * 0.15, thick)
            self.beam(mat, (-h * 0.42, 0, h * 0.5), (h * 0.42, 0, h * 0.5), h * 0.13, thick)
            line = [(math.sin(a) * h * 0.66, 0, -h * 0.28 - math.cos(a) * h * 0.6) for a in [-1.45 + 2.9 * k / 10 for k in range(11)]]
            for a, b in zip(line[:-1], line[1:]):
                self.beam(mat, a, b, thick, h * 0.14)
            for s in (-1, 1):
                self.loft(mat, [[(s * h * 0.92, y, -h * 0.3), (s * h * 0.42, y, -h * 0.26), (s * h * 0.68, y, h * 0.06)] for y in (-thick / 2, thick / 2)], smooth=False)

    def hand(self, mat, size, curl, spread=0.12, thumb=0.5, cuff=None, joints=None, fingers=4):
        """A right hand: wrist at the origin, fingers along -Z, palm towards +X, thumb towards -Y. curl per joint in radians."""
        s = size
        self.slab(mat, [(0, s * 0.16, s * 0.2), (-s * 0.14, s * 0.17, s * 0.26), (-s * 0.34, s * 0.16, s * 0.33), (-s * 0.5, s * 0.13, s * 0.33), (-s * 0.54, s * 0.08, s * 0.29)], 0.6, 14)
        for k in range(fingers):
            u = k / (fingers - 1) * 2 - 1
            bend = curl[k] if isinstance(curl, (list, tuple)) else curl
            length = s * (0.5 - 0.09 * u * u - (0.05 if u > 0.9 else 0))
            at = Vector((0, u * s * 0.25, -s * 0.48))
            angle = bend * 0.7
            pts, r = [at], s * 0.092 * (4 / fingers) ** 0.5
            for share in (0.46, 0.32, 0.24):
                d = Vector((math.sin(angle), u * spread, -math.cos(angle)))
                at = at + d * length * share
                pts.append(at)
                angle += bend
            self.finger(mat, pts, r, joints)
        base = Vector((s * 0.06, -s * 0.22, -s * 0.16))
        d0, d1 = Vector((0.25 + thumb * 0.5, -0.75 + thumb * 0.5, -0.65)).normalized(), Vector((0.35 + thumb * 0.7, -0.35 + thumb * 0.7, -0.85)).normalized()
        self.finger(mat, [base, base + d0 * s * 0.26, base + d0 * s * 0.26 + d1 * s * 0.2, base + d0 * s * 0.26 + d1 * s * 0.36], s * 0.1, joints)
        if cuff:
            self.lathe(cuff, (0, 0, 0), [(s * 0.2, s * 0.1), (s * 0.32, s * 0.08), (s * 0.3, -s * 0.05), (s * 0.18, -s * 0.06)], segs=16)

    def sculpted_hand(self, mat, size, curl, spread=0.0, thumb=0.3, rings=None):
        """The hand of the CC0 sculpt in the frame of `hand`, with a fitted band at every joint of the fingers."""
        points, faces, finger, place, chains = sculpted_hand.posed(curl, spread, thumb)
        bm = self._bm(mat)
        made = [bm.verts.new(tuple(q)) for q in points * size]
        for a, b, c in faces:
            bm.faces.new((made[a], made[b], made[c])).smooth = True
        for k, chain in enumerate(chains if rings else ()):
            for at in (0.62, 1.0, 2.0) if k else (1.0, 2.0):
                self._band(rings, points[finger == k], place[finger == k], chain, at, size)

    def glove_cuff(self, mat, trim, size, long=1.0):
        """Flared cuff in the frame of a sculpted hand: hides where the wrist enters the arm."""
        ring = [(0.15, -0.10), (0.185, 0.02), (0.20, 0.16), (0.27, 0.36), (0.36, 0.56), (0.33, 0.56), (0.17, 0.2)]
        self.lathe(mat, (0, 0, 0), [(r * size, z * size * long) for r, z in ring], segs=36)
        for r, z, w in ((0.355, 0.56, 0.022), (0.195, 0.10, 0.018)):
            self.torus_ring(trim, (0, 0, z * size * long), r * size, w * size, segs=40, tube_segs=8)

    @contextlib.contextmanager
    def gripping(self, shaft, reach, size, side):
        """Places a hand (side 1 = left) around an upright shaft at `shaft`; fingers reach along the level direction `reach`, the thumb is up."""
        reach = Vector((reach[0], reach[1], 0)).normalized()
        turn, scale = self.grip_frame(reach, side)
        with self.at(tuple(self.grip_wrist(shaft, reach, size, side)), tuple(turn.to_euler()), scale):
            yield

    @staticmethod
    def grip_frame(reach, side):
        up = Vector((0, 0, side))
        return Matrix((up.cross(-reach), up, -reach)).transposed(), (1, -side, 1)

    @staticmethod
    def grip_wrist(shaft, reach, size, side):
        reach = Vector((reach[0], reach[1], 0)).normalized()
        return Vector(shaft) - reach * size * 0.54 - Vector((0, 0, side)).cross(-reach) * size * 0.175

    def _band(self, mat, points, place, chain, at, size, cuts=20):
        bone = min(2, int(at))
        middle = chain[bone] + (chain[bone + 1] - chain[bone]) * (at - bone)
        way = chain[bone + 1] - chain[bone]
        if at == bone:
            back = chain[bone] - chain[bone - 1]
            way = way / math.hypot(*way) + back / math.hypot(*back)
        way = Vector(way).normalized()
        x = way.orthogonal().normalized()
        y = way.cross(x)
        around = points[abs(place - at) < 0.16] - middle
        if len(around) < 8:
            return
        reach = []
        for c in range(cuts):
            d = x * math.cos(TAU * c / cuts) + y * math.sin(TAU * c / cuts)
            reach.append(max(float(q[0] * d.x + q[1] * d.y + q[2] * d.z) for q in around))
        half = 0.017 if at < 1 else 0.02
        profile = ((-half, -0.004), (-half, 0.006), (-half * 0.5, 0.012), (half * 0.5, 0.012), (half, 0.006), (half, -0.004))
        rows = [[(Vector(middle) + way * z + (x * math.cos(TAU * c / cuts) + y * math.sin(TAU * c / cuts)) * (reach[c] + out)) * size for c in range(cuts)] for z, out in profile]
        self.loft(mat, rows, smooth=False)

    def finger(self, mat, pts, r, joints):
        if isinstance(joints, tuple):
            self.finger(mat, pts, r, None)
            for k, q in enumerate(pts[:-1]):
                d = (pts[k + 1] - q).normalized() * r * 0.24
                self.tube(joints[0], [q - d, q + d], r * (1.3 - 0.12 * k), 12, smooth=False)
            return
        if joints:
            for k, (a, b) in enumerate(zip(pts[:-1], pts[1:])):
                w = r * (2.3 - 0.25 * k)
                d = (b - a) * 0.08
                self.beam(mat, a + d, b - d, w, w)
                self.cyl(joints, tuple(a - Vector((0, r * 0.8, 0))), r * 0.8, r * 0.8, r * 1.6, segs=10, rot=(-math.pi / 2, 0, 0))
            return
        line, radii = [], []
        for k, (a, b) in enumerate(zip(pts[:-1], pts[1:])):
            for t in (0.0, 0.5):
                line.append(a + (b - a) * t)
                radii.append(r * (1.0 - 0.1 * k) * (1.08 if t == 0 else 0.94))
        line += [pts[-1], pts[-1] + (pts[-1] - pts[-2]) * 0.18]
        radii += [r * 0.66, r * 0.3]
        self.tube(mat, line, radii, 8)

    def head_form(self, mat, size, strokes, cols=44, rows=34, front_only=False):
        """A face pressed out of an egg: strokes of (x, z, reach x, reach z, push), all in head units (1 = head height), front = -Y."""
        cols, rows = cols * FINER, rows * FINER
        bm = self._bm(mat)
        grid = []
        for j in range(rows + 1):
            b = math.pi * j / rows
            ring = []
            for i in range(cols):
                a = TAU * i / cols
                z = math.cos(b) * 0.5
                w = math.sin(b) ** 0.86
                jaw = 1.0 - 0.26 * max(0.0, -z - 0.08) / 0.42
                x, y = math.sin(a) * w * 0.36 * jaw, -math.cos(a) * w * (0.42 if math.cos(a) > 0 else 0.46)
                if math.cos(a) > 0:
                    push = sum(p * math.exp(-((x - sx) / rx) ** 2 - ((z - sz) / rz) ** 2) for sx, sz, rx, rz, p in strokes)
                    y -= push * min(1.0, math.cos(a) * 1.6)
                ring.append(bm.verts.new((x * size, y * size, z * size)))
            grid.append(ring)
        for r0, r1 in zip(grid[:-1], grid[1:]):
            for i in range(cols):
                f = bm.faces.new((r0[i], r1[i], r1[(i + 1) % cols], r0[(i + 1) % cols]))
                f.smooth = True

    def shade(self):
        """Darkens corners and hollows: how much of the sky each point sees within a few metres of its own piece."""
        import bmesh
        from mathutils.bvhtree import BVHTree

        points, faces = [], []
        for bm in self.parts.values():
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
            bm.normal_update()
            bm.verts.index_update()
            first = len(points)
            points += [v.co.copy() for v in bm.verts]
            faces += [[first + v.index for v in f.verts] for f in bm.faces]
        if not faces:
            return
        tree = BVHTree.FromPolygons(points, faces)
        around = [Vector((0, 0, 1))]
        for k in range(9):
            lean, turn = 0.62 if k % 2 else 1.08, TAU * k / 9
            around.append(Vector((math.sin(lean) * math.cos(turn), math.sin(lean) * math.sin(turn), math.cos(lean))))
        for bm in self.parts.values():
            layer = bm.verts.layers.float.new("_AO")
            for vert in bm.verts:
                turned = vert.normal.to_track_quat("Z", "Y")
                start, dark = vert.co + vert.normal * 0.06, 0.0
                for ray in around:
                    _, _, _, distance = tree.ray_cast(start, turned @ ray, DARKENS_WITHIN)
                    if distance is not None:
                        dark += 1 - distance / DARKENS_WITHIN
                vert[layer] = 1 - (1 - LEAST_LIGHT) * min(1.0, dark / len(around) * 1.35)

    @property
    def EXPORT_EXTRAS(self):
        return {"export_vertex_color": "ACTIVE", "export_all_vertex_colors": False} if self.worn else {}

    def painted(self, objects):
        if self.worn:
            worn_masks.paint(objects)

    def save(self):
        import bmesh

        for bm in self.parts.values():
            bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.004)
            bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=0.001)
            if self.worn:
                bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
                worn_masks.refine(bm)
        self.hanging.weigh(self.parts)
        self.shade()
        city_kit.hero.OUT_DIR = OUT_DIR
        self.export(f"{self.name}.glb")
        count = sum(len(o.data.polygons) for o in bpy.context.scene.objects if o.type == "MESH")
        print(f"{self.name}: {count} Dreiecke")


def arc(centre, radius, a0, a1, steps, plane="XZ"):
    """Points on an arc, angles in radians."""
    out = []
    for k in range(steps + 1):
        a = a0 + (a1 - a0) * k / steps
        u, v = math.cos(a) * radius, math.sin(a) * radius
        out.append((centre[0] + u, centre[1], centre[2] + v) if plane == "XZ" else (centre[0] + u, centre[1] + v, centre[2]))
    return out


def lerp(table, v):
    """Reads a table of (position, value...) with smooth steps between the rows."""
    for (a, *x), (b, *y) in zip(table[:-1], table[1:]):
        if v <= b:
            t = max(0.0, (v - a) / (b - a))
            out = [p + (q - p) * t for p, q in zip(x, y)]
            return out[0] if len(out) == 1 else out
    return table[-1][1] if len(table[-1]) == 2 else list(table[-1][1:])


def glide(table, v):
    """Like lerp, but without corners at the key points."""
    v = max(table[0][0], min(table[-1][0], v))
    k = next(i for i in range(len(table) - 1) if v <= table[i + 1][0])
    slope = lambda i: (table[min(i + 1, len(table) - 1)][1] - table[max(i - 1, 0)][1]) / (table[min(i + 1, len(table) - 1)][0] - table[max(i - 1, 0)][0])
    (x0, y0), (x1, y1) = table[k], table[k + 1]
    span = x1 - x0
    t = (v - x0) / span
    return y0 * (1 + 2 * t) * (1 - t) ** 2 + slope(k) * span * t * (1 - t) ** 2 + y1 * t * t * (3 - 2 * t) + slope(k + 1) * span * t * t * (t - 1)


def build(pieces, worn=False):
    wanted = [a for a in sys.argv[1:] if a in pieces] or list(pieces)
    for name in wanted:
        piece = Titan(name)
        piece.worn = worn
        pieces[name](piece)
        piece.save()
