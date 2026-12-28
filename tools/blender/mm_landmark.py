"""Masonry kit for hand-modelled landmarks: arched bays, cornices, pinnacles, spires, buttresses, domes.

Authoring space is Blender's: metres, Z up, the main front faces -Y (engine +Z after export).
Every face is wound towards an explicit outward direction, so open facades stay correctly single-sided.
"""

import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, TOOLS)

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import fit_masonry  # noqa: E402
import blender_hero_assets as hero  # noqa: E402
import mm_detail  # noqa: E402

UV_SCALE = 0.22
FRONT = Vector((0.0, -1.0, 0.0))
UP = Vector((0.0, 0.0, 1.0))
FINER = 2
CHAMFER_SHARE, WIDEST_CHAMFER, SMALLEST_CHAMFERED = 0.12, 0.05, 0.25
SMOOTH_TURN = math.radians(40.0)


class Landmark:
    def __init__(self, name):
        self.name = name
        self.parts = {}
        self.frames = [Matrix.Identity(4)]

    def push(self, x=0.0, y=0.0, z=0.0, turn=0.0):
        self.frames.append(self.frames[-1] @ Matrix.Translation((x, y, z)) @ Matrix.Rotation(turn, 4, "Z"))
        return self

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.frames.pop()

    def _part(self, mat):
        return self.parts.setdefault(mat, ([], [], []))

    def _verts(self, mat, points):
        verts = self._part(mat)[0]
        first = len(verts)
        verts.extend(self.frames[-1] @ Vector(p) for p in points)
        return range(first, len(verts))

    def _wind(self, mat, ids, outward, smooth):
        verts, faces, flags = self._part(mat)
        pts = [verts[i] for i in ids]
        normal = Vector((0.0, 0.0, 0.0))
        for a, b in zip(pts, pts[1:] + pts[:1]):
            normal += a.cross(b)
        if normal.length < 1e-9:
            return
        world_out = self.frames[-1].to_3x3() @ Vector(outward)
        faces.append(tuple(ids) if normal.dot(world_out) >= 0 else tuple(reversed(ids)))
        flags.append(smooth)

    def face(self, mat, points, outward):
        self._wind(mat, list(self._verts(mat, points)), outward, False)

    def box(self, mat, center, size):
        if min(size) >= SMALLEST_CHAMFERED:
            self.chamfered_box(mat, center, size)
            return
        cx, cy, cz = center
        hx, hy, hz = (s * 0.5 for s in size)
        for axis, sign in ((0, 1), (0, -1), (1, 1), (1, -1), (2, 1), (2, -1)):
            half = (hx, hy, hz)
            u, v = [a for a in range(3) if a != axis]
            corners = []
            for su, sv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                p = [cx, cy, cz]
                p[axis] += sign * half[axis]
                p[u] += su * half[u]
                p[v] += sv * half[v]
                corners.append(p)
            out = [0.0, 0.0, 0.0]
            out[axis] = sign
            self.face(mat, corners, out)

    def chamfered_box(self, mat, center, size):
        """A dressed stone: six faces, twelve bevelled edges, eight cut corners."""
        half = Vector(size) * 0.5
        cut = min(min(size) * CHAMFER_SHARE, WIDEST_CHAMFER)
        middle = Vector(center)

        def at(signs, axis):
            return middle + Vector([s * (h if a == axis else h - cut) for a, (s, h) in enumerate(zip(signs, half))])

        for axis in range(3):
            u, v = [a for a in range(3) if a != axis]
            for sign in (-1, 1):
                out = Vector([sign if a == axis else 0 for a in range(3)])
                corners = []
                for su, sv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                    signs = [0, 0, 0]
                    signs[axis], signs[u], signs[v] = sign, su, sv
                    corners.append(at(signs, axis))
                self.face(mat, corners, out)
            for su in (-1, 1):
                for sv in (-1, 1):
                    ends = []
                    for along in (-1, 1):
                        signs = [0, 0, 0]
                        signs[axis], signs[u], signs[v] = along, su, sv
                        ends.append(signs)
                    out = [0, 0, 0]
                    out[u], out[v] = su, sv
                    self.face(mat, (at(ends[0], u), at(ends[1], u), at(ends[1], v), at(ends[0], v)), out)
        for signs in ((x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)):
            self.face(mat, [at(signs, axis) for axis in range(3)], signs)

    def beam(self, mat, start, end, width, height):
        a, b = Vector(start), Vector(end)
        along = (b - a).normalized()
        side = along.cross(UP if abs(along.z) < 0.95 else Vector((0.0, 1.0, 0.0))).normalized()
        lift = side.cross(along)
        s, h = side * width * 0.5, lift * height * 0.5
        ring = [-s - h, s - h, s + h, -s + h]
        for i in range(4):
            j = (i + 1) % 4
            self.face(mat, (a + ring[i], a + ring[j], b + ring[j], b + ring[i]), ring[i] + ring[j])
        self.face(mat, [a + r for r in ring], -along)
        self.face(mat, [b + r for r in ring], along)

    def loft(self, mat, center, sections, sides, phase=0.0, smooth=False, cap=True):
        """Stacked regular polygons: sections = [(circumradius, z), ...], a radius of 0 closes to a point. Smooth ones are
        turned bodies: twice the sides and a line that curves through the given radii."""
        if smooth:
            sides, sections = sides * FINER, self.curved_sections(sections)
        cx, cy, cz = center
        dirs = [(math.cos(phase + 2 * math.pi * k / sides), math.sin(phase + 2 * math.pi * k / sides)) for k in range(sides)]
        shared = [self._verts(mat, [(cx + c * r, cy + s * r, cz + z) for c, s in dirs]) for r, z in sections] if smooth else None
        for i, ((r0, z0), (r1, z1)) in enumerate(zip(sections, sections[1:])):
            for k in range(sides):
                n = (k + 1) % sides
                out = Vector((dirs[k][0] + dirs[n][0], dirs[k][1] + dirs[n][1], 0.0)).normalized() * (z1 - z0) + UP * (r0 - r1)
                if smooth:
                    ids = [shared[i][k], shared[i][n], shared[i + 1][n], shared[i + 1][k]]
                    ids = ids[:3] if r1 <= 1e-4 else ids[1:] if r0 <= 1e-4 else ids
                    self._wind(mat, ids, out, True)
                    continue
                quad = [(cx + dirs[k][0] * r0, cy + dirs[k][1] * r0, cz + z0), (cx + dirs[n][0] * r0, cy + dirs[n][1] * r0, cz + z0),
                        (cx + dirs[n][0] * r1, cy + dirs[n][1] * r1, cz + z1), (cx + dirs[k][0] * r1, cy + dirs[k][1] * r1, cz + z1)]
                self.face(mat, quad[:3] if r1 <= 1e-4 else quad[1:] if r0 <= 1e-4 else quad, out)
        top_r, top_z = sections[-1]
        if cap and top_r > 1e-4:
            self.face(mat, [(cx + c * top_r, cy + s * top_r, cz + top_z) for c, s in dirs], UP)

    @staticmethod
    def curved_sections(sections):
        points = [Vector((radius, z, 0.0)) for radius, z in sections]
        last = len(points) - 1
        gentle = [0 < k < last and 1e-3 < mm_detail.turn(points[k - 1], points[k], points[k + 1]) < SMOOTH_TURN for k in range(last + 1)]
        out = []
        for k in range(last):
            start, end = points[k], points[k + 1]
            out.append(start)
            if gentle[k] or gentle[k + 1]:
                before = points[k - 1] if gentle[k] else start * 2 - end
                after = points[k + 2] if gentle[k + 1] else end * 2 - start
                out.append(mm_detail.curve_point(before, start, end, after, 1 / FINER))
        return [(max(p.x, 0.0), p.y) for p in [*out, points[-1]]]

    def rect_loft(self, mat, center, sections, cap=True):
        """Stacked rectangles: sections = [(half_x, half_y, z), ...]; cornices, plinths, stepped tops."""
        cx, cy = center
        signs = ((-1, -1), (1, -1), (1, 1), (-1, 1))
        for (ax, ay, az), (bx, by, bz) in zip(sections, sections[1:]):
            for i in range(4):
                (sx, sy), (tx, ty) = signs[i], signs[(i + 1) % 4]
                out_x, out_y = (sx + tx) * 0.5, (sy + ty) * 0.5
                run = (ax - bx) if out_x else (ay - by)
                out = (out_x * (bz - az), out_y * (bz - az), run)
                self.face(mat, ((cx + sx * ax, cy + sy * ay, az), (cx + tx * ax, cy + ty * ay, az),
                                (cx + tx * bx, cy + ty * by, bz), (cx + sx * bx, cy + sy * by, bz)), out)
        hx, hy, z = sections[-1]
        if cap:
            self.face(mat, [(cx + sx * hx, cy + sy * hy, z) for sx, sy in signs], UP)

    def cornice(self, center, half_x, half_y, z, reach=0.7, height=1.2, mat="ashlar", band=None):
        self.rect_loft(mat, center, [(half_x, half_y, z), (half_x + reach * 0.45, half_y + reach * 0.45, z + height * 0.3),
                                     (half_x + reach * 0.45, half_y + reach * 0.45, z + height * 0.5), (half_x + reach, half_y + reach, z + height * 0.8),
                                     (half_x + reach, half_y + reach, z + height)])
        if band:
            r = reach + 0.06
            self.rect_loft(band, center, [(half_x + r, half_y + r, z + height * 0.82), (half_x + r, half_y + r, z + height * 0.94)], cap=False)

    @staticmethod
    def arch_curve(width, spring, pointed, steps):
        half = width * 0.5
        pts = []
        for k in range(steps + 1):
            t = -1.0 + 2.0 * k / steps
            if pointed:
                x = half * t
                pts.append((x, spring + math.sqrt(max(0.0, (2.0 * half) ** 2 - (abs(x) + half) ** 2))))
            else:
                a = math.pi * (1.0 - k / steps)
                pts.append((math.cos(a) * half, spring + math.sin(a) * half))
        return pts

    def bay(self, width, z0, z1, opening, sill, spring, wall="ashlar", trim="ashlar", glass="amber_window", pointed=True, depth=0.7,
            steps=16, lights=2, hood=True):
        """One facade bay in the plane y = 0 facing -Y: wall with an arched, recessed, mullioned opening."""
        hw, ho = width * 0.5, opening * 0.5
        curve = self.arch_curve(opening, spring, pointed, steps)
        self.face(wall, ((-hw, 0, z0), (-ho, 0, z0), (-ho, 0, spring), (-hw, 0, spring)), FRONT)
        self.face(wall, ((ho, 0, z0), (hw, 0, z0), (hw, 0, spring), (ho, 0, spring)), FRONT)
        self.face(wall, ((-hw, 0, spring), (-ho, 0, spring), (-ho, 0, z1), (-hw, 0, z1)), FRONT)
        self.face(wall, ((ho, 0, spring), (hw, 0, spring), (hw, 0, z1), (ho, 0, z1)), FRONT)
        if sill > z0:
            self.face(wall, ((-ho, 0, z0), (ho, 0, z0), (ho, 0, sill), (-ho, 0, sill)), FRONT)
        outline = [(-ho, sill)] + curve + [(ho, sill)]
        for (ax, az), (bx, bz) in zip(curve, curve[1:]):
            self.face(wall, ((ax, 0, az), (bx, 0, bz), (bx, 0, z1), (ax, 0, z1)), FRONT)
        middle = Vector((0.0, 0.0, spring * 0.6 + sill * 0.4))
        for (ax, az), (bx, bz) in zip(outline, outline[1:] + outline[:1]):
            edge = Vector(((ax + bx) * 0.5, 0.0, (az + bz) * 0.5))
            self.face(trim, ((ax, 0, az), (bx, 0, bz), (bx, depth, bz), (ax, depth, az)), middle - edge)
        self.face(glass, [(x, depth, z) for x, z in outline], FRONT)
        apex = max(z for _, z in curve)
        for k in range(1, lights):
            x = -ho + opening * k / lights
            top = spring + (apex - spring) * (0.86 if lights == 2 else 0.6)
            self.box(trim, (x, depth - 0.14, (sill + top) * 0.5), (0.2, 0.28, top - sill))
        for z in (sill + (spring - sill) * 0.5, spring):
            self.box(trim, (0, depth - 0.1, z), (opening, 0.2, 0.18))
        if hood:
            outer = self.arch_curve(opening + 0.7, spring, pointed, steps)
            for (a, b), (c, e) in zip(zip(curve, curve[1:]), zip(outer, outer[1:])):
                self.face(trim, ((a[0], -0.28, a[1]), (b[0], -0.28, b[1]), (e[0], -0.28, e[1]), (c[0], -0.28, c[1])), FRONT)
                self.face(trim, ((c[0], -0.28, c[1]), (e[0], -0.28, e[1]), (e[0], 0, e[1]), (c[0], 0, c[1])),
                          (c[0] + e[0], 0, 1.0 + c[1] + e[1] - 2 * spring))
                self.face(trim, ((a[0], -0.28, a[1]), (b[0], -0.28, b[1]), (b[0], 0, b[1]), (a[0], 0, a[1])),
                          (-a[0] - b[0], 0, 2 * spring - a[1] - b[1] - 1.0))
            self.box(trim, (0, -0.2, sill - 0.12), (opening + 0.9, 0.55, 0.3))

    def facade(self, start, end, bays, z0, z1, opening, sill, spring, pilaster=0.0, **style):
        """Row of bays from start to end (x, y), outward = right-hand side of the direction of travel turned to -Y."""
        a, b = Vector((*start, 0.0)), Vector((*end, 0.0))
        run = b - a
        width = run.length / bays
        turn = math.atan2(run.y, run.x)
        for k in range(bays):
            mid = a + run * ((k + 0.5) / bays)
            with self.push(mid.x, mid.y, 0.0, turn):
                self.bay(width, z0, z1, opening, sill, spring, **style)
        if pilaster > 0.0:
            for k in range(bays + 1):
                p = a + run * (k / bays)
                with self.push(p.x, p.y, 0.0, turn):
                    self.pilaster(pilaster, z0, z1, style.get("trim", "ashlar"))

    def pilaster(self, width, z0, z1, mat="ashlar"):
        self.box(mat, (0, -0.22, (z0 + z1) * 0.5), (width, 0.44, z1 - z0))
        self.box(mat, (0, -0.3, z0 + 0.45), (width + 0.3, 0.6, 0.9))
        self.box(mat, (0, -0.3, z1 - 0.4), (width + 0.36, 0.62, 0.36))

    def ring_facade(self, center, half_x, half_y, bays_x, bays_y, z0, z1, opening, sill, spring, **style):
        x, y = center
        corners = [(x - half_x, y - half_y), (x + half_x, y - half_y), (x + half_x, y + half_y), (x - half_x, y + half_y)]
        for i, bays in enumerate((bays_x, bays_y, bays_x, bays_y)):
            self.facade(corners[i], corners[(i + 1) % 4], bays, z0, z1, opening, sill, spring, **style)

    def pinnacle(self, x, y, z, size, height, mat="ashlar", tip="brass"):
        shaft = height * 0.42
        self.rect_loft(mat, (x, y), [(size * 0.5, size * 0.5, z), (size * 0.5, size * 0.5, z + shaft), (size * 0.66, size * 0.66, z + shaft + size * 0.12),
                                     (size * 0.66, size * 0.66, z + shaft + size * 0.3)])
        self.loft(mat, (x, y, z + shaft + size * 0.3), [(size * 0.68, 0.0), (size * 0.2, height * 0.42), (0.0, height * 0.52)], 4, math.pi / 4)
        self.loft(tip, (x, y, z + shaft + height * 0.44), [(0.0, 0.0), (size * 0.24, size * 0.2), (0.0, size * 0.9)], 6)

    def spire(self, x, y, z, radius, height, sides=8, mat="slate", rib="brass", crockets=6):
        phase = math.pi / sides
        profile = [(radius * 1.1, 0.0), (radius * 0.96, height * 0.03), (radius * 0.5, height * 0.45), (radius * 0.16, height * 0.86), (0.0, height)]
        self.loft(mat, (x, y, z), profile, sides, phase)
        for k in range(sides):
            a = phase + 2 * math.pi * k / sides
            c, s = math.cos(a), math.sin(a)
            for (r0, z0), (r1, z1) in zip(profile[1:], profile[2:]):
                self.beam(rib, (x + c * r0, y + s * r0, z + z0), (x + c * r1, y + s * r1, z + z1), radius * 0.07, radius * 0.07)
            for j in range(crockets):
                t = 0.08 + 0.7 * j / max(1, crockets)
                r = radius * (0.96 - 0.98 * t) if t < 0.45 else radius * (0.5 - 0.83 * (t - 0.45))
                size = radius * 0.13 * (1.1 - t)
                self.loft("ashlar", (x + c * (r + size * 0.7), y + s * (r + size * 0.7), z + height * t), [(0.0, 0.0), (size, size), (0.0, size * 2.6)], 4, a)
        self.loft("brass", (x, y, z + height * 0.97), [(0.0, 0.0), (radius * 0.12, radius * 0.12), (0.0, radius * 0.3), (radius * 0.05, radius * 0.34), (0.0, height * 0.14)], 6)

    def flying_buttress(self, outer, inner, thickness=0.9, steps=14):
        """Quarter arch from an outer pier point up to the clerestory wall, with a sloped coping."""
        a, b = Vector(outer), Vector(inner)
        flat = Vector((b.x - a.x, b.y - a.y, 0.0))
        rise = b.z - a.z
        under = [a + flat * (1.0 - math.cos(t * math.pi / 2)) + UP * (rise * math.sin(t * math.pi / 2)) for t in (k / steps for k in range(steps + 1))]
        over = [a + flat * (k / steps) + UP * (2.2 + (rise + 0.6) * k / steps + 1.2 * math.sin(math.pi * k / steps)) for k in range(steps + 1)]
        side = flat.normalized().cross(UP) * thickness * 0.5
        for k in range(steps):
            for s in (side, -side):
                self.face("ashlar", (under[k] + s, under[k + 1] + s, over[k + 1] + s, over[k] + s), s)
            self.face("ashlar", (under[k] - side, under[k + 1] - side, under[k + 1] + side, under[k] + side), flat.normalized() - UP)
            self.face("ashlar", (over[k] - side * 1.4, over[k + 1] - side * 1.4, over[k + 1] + side * 1.4, over[k] + side * 1.4), UP)

    def gable_roof(self, x0, x1, y0, y1, eave, ridge, along="y", mat="slate", wall="ashlar"):
        if along == "y":
            m = (x0 + x1) * 0.5
            self.face(mat, ((x0, y0, eave), (x0, y1, eave), (m, y1, ridge), (m, y0, ridge)), (-1, 0, 1))
            self.face(mat, ((x1, y0, eave), (x1, y1, eave), (m, y1, ridge), (m, y0, ridge)), (1, 0, 1))
            for y, out in ((y0, (0, -1, 0)), (y1, (0, 1, 0))):
                self.face(wall, ((x0, y, eave), (x1, y, eave), (m, y, ridge)), out)
                for x in (x0, x1):
                    self.beam(wall, (x, y, eave), (m, y, ridge + 0.4), 0.9, 0.7)
            self.beam("brass", (m, y0, ridge + 0.15), (m, y1, ridge + 0.15), 0.35, 0.5)
            return
        m = (y0 + y1) * 0.5
        self.face(mat, ((x0, y0, eave), (x1, y0, eave), (x1, m, ridge), (x0, m, ridge)), (0, -1, 1))
        self.face(mat, ((x0, y1, eave), (x1, y1, eave), (x1, m, ridge), (x0, m, ridge)), (0, 1, 1))
        for x, out in ((x0, (-1, 0, 0)), (x1, (1, 0, 0))):
            self.face(wall, ((x, y0, eave), (x, y1, eave), (x, m, ridge)), out)
            for y in (y0, y1):
                self.beam(wall, (x, y, eave), (x, m, ridge + 0.4), 0.9, 0.7)
        self.beam("brass", (x0, m, ridge + 0.15), (x1, m, ridge + 0.15), 0.35, 0.5)

    def rose_window(self, radius, z, glass="amber_window", petals=12):
        """Wheel window in the plane y = 0 facing -Y."""
        steps = petals * 2 * FINER
        ring = [(math.cos(2 * math.pi * k / steps), math.sin(2 * math.pi * k / steps)) for k in range(steps)]
        self.face(glass, [(c * radius, -0.12, z + s * radius) for c, s in ring], FRONT)
        for scale, width, depth, mat in ((1.08, 0.7, 0.8, "ashlar"), (0.97, 0.22, 0.95, "brass"), (0.36, 0.35, 0.55, "ashlar")):
            for k in range(steps):
                (c0, s0), (c1, s1) = ring[k], ring[(k + 1) % steps]
                r = radius * scale
                self.beam(mat, (c0 * r, -depth * 0.4, z + s0 * r), (c1 * r, -depth * 0.4, z + s1 * r), depth, width)
        for k in range(petals):
            c, s = ring[k * 2 * FINER]
            self.beam("ashlar", (c * radius * 0.36, -0.25, z + s * radius * 0.36), (c * radius, -0.25, z + s * radius), 0.34, 0.24)
            m = 2 * math.pi * (k + 0.5) / petals
            for side in (-1, 1):
                a = m + side * math.pi / petals
                self.beam("ashlar", (math.cos(a) * radius * 0.74, -0.25, z + math.sin(a) * radius * 0.74),
                          (math.cos(m) * radius * 0.93, -0.25, z + math.sin(m) * radius * 0.93), 0.3, 0.2)

    def clock(self, radius, z):
        steps = 24 * FINER
        ring = [(math.cos(2 * math.pi * k / steps), math.sin(2 * math.pi * k / steps)) for k in range(steps)]
        self.face("lamp_glow", [(c * radius, -0.3, z + s * radius) for c, s in ring], FRONT)
        for k in range(steps):
            (c0, s0), (c1, s1) = ring[k], ring[(k + 1) % steps]
            for scale, size in ((1.06, 0.6), (0.72, 0.16)):
                self.beam("brass", (c0 * radius * scale, -0.35, z + s0 * radius * scale), (c1 * radius * scale, -0.35, z + s1 * radius * scale), size, size)
        for k in range(12):
            a = 2 * math.pi * k / 12
            self.beam("iron", (math.cos(a) * radius * 0.78, -0.42, z + math.sin(a) * radius * 0.78),
                      (math.cos(a) * radius * 0.96, -0.42, z + math.sin(a) * radius * 0.96), 0.2, 0.34)
        self.beam("iron", (0, -0.5, z), (radius * 0.42, -0.5, z + radius * 0.34), 0.2, 0.4)
        self.beam("iron", (0, -0.55, z), (-radius * 0.2, -0.55, z + radius * 0.8), 0.2, 0.3)

    def balustrade(self, start, end, z, post_every=4.0, mat="ashlar"):
        a, b = Vector((*start, z)), Vector((*end, z))
        run = b - a
        length = run.length
        self.beam(mat, a + UP * 0.15, b + UP * 0.15, 0.5, 0.3)
        self.beam(mat, a + UP * 1.1, b + UP * 1.1, 0.55, 0.22)
        posts = max(1, round(length / post_every))
        for k in range(posts + 1):
            p = a + run * (k / posts)
            self.box(mat, (p.x, p.y, z + 0.7), (0.62, 0.62, 1.4))
            self.loft(mat, (p.x, p.y, z + 1.4), [(0.2, 0.0), (0.34, 0.28), (0.0, 0.7)], 6)
        count = int(length / 0.7)
        for k in range(count):
            p = a + run * ((k + 0.5) / count)
            self.loft(mat, (p.x, p.y, z + 0.3), [(0.1, 0.0), (0.17, 0.25), (0.08, 0.7)], 4, math.pi / 4, cap=False)

    def balustrade_ring(self, center, half_x, half_y, z, post_every=4.0):
        x, y = center
        c = [(x - half_x, y - half_y), (x + half_x, y - half_y), (x + half_x, y + half_y), (x - half_x, y + half_y)]
        for i in range(4):
            self.balustrade(c[i], c[(i + 1) % 4], z, post_every)

    def column(self, x, y, z0, z1, radius, mat="ashlar", sides=12):
        h = z1 - z0
        self.box(mat, (x, y, z0 + radius * 0.3), (radius * 2.9, radius * 2.9, radius * 0.6))
        self.loft(mat, (x, y, z0 + radius * 0.6), [(radius * 1.3, 0.0), (radius * 1.3, radius * 0.3), (radius, radius * 0.7), (radius * 0.86, h - radius * 2.6)],
                  sides, smooth=True, cap=False)
        self.loft(mat, (x, y, z1 - radius * 2.0), [(radius * 0.86, 0.0), (radius * 1.25, radius * 1.1), (radius * 1.45, radius * 1.4)], sides)
        self.box(mat, (x, y, z1 - radius * 0.3), (radius * 3.0, radius * 3.0, radius * 0.6))

    def dome(self, x, y, z, radius, height, mat="slate", ribs=16, rings=9):
        """Pointed baroque dome with moulded brass ribs."""
        profile = [(radius * math.cos(t * math.pi / 2) ** 0.85 if t < 1 else 0.0, height * math.sin(t * math.pi / 2)) for t in (k / rings for k in range(rings + 1))]
        profile[-1] = (radius * 0.1, height)
        self.loft(mat, (x, y, z), profile, ribs * 2, smooth=True)
        line = self.curved_sections(profile)
        for k in range(ribs):
            a = 2 * math.pi * k / ribs
            c, s = math.cos(a), math.sin(a)
            for (r0, z0), (r1, z1) in zip(line, line[1:]):
                self.beam("brass", (x + c * r0, y + s * r0, z + z0), (x + c * r1, y + s * r1, z + z1), radius * 0.05, radius * 0.035)

    def lantern(self, x, y, z, radius, height, mat="slate"):
        """Glazed lantern with columns, small dome and finial."""
        body = height * 0.45
        self.loft("ashlar", (x, y, z), [(radius * 1.35, 0.0), (radius * 1.35, height * 0.05), (radius * 1.1, height * 0.08)], 12)
        self.loft("lamp_glow", (x, y, z), [(radius * 0.72, 0.0), (radius * 0.72, body)], 8, cap=False)
        for k in range(8):
            a = 2 * math.pi * (k + 0.5) / 8
            self.column(x + math.cos(a) * radius, y + math.sin(a) * radius, z + height * 0.06, z + body, radius * 0.13, sides=6)
        self.loft("ashlar", (x, y, z + body), [(radius * 1.1, 0.0), (radius * 1.3, height * 0.04), (radius * 1.3, height * 0.07)], 12)
        self.dome(x, y, z + body + height * 0.07, radius * 1.1, height * 0.22, mat, ribs=8, rings=5)
        self.loft("brass", (x, y, z + height * 0.72), [(0.0, 0.0), (radius * 0.28, radius * 0.25), (0.0, radius * 0.6), (radius * 0.08, radius * 0.6), (0.0, height * 0.28)], 8)

    def banner(self, x, z, width, height, reach=0.75):
        """Red banner with a winged gear emblem, hanging in front of the plane y = 0."""
        y, hw = -reach, width * 0.5
        self.beam("brass", (x - hw - 0.3, y, z), (x + hw + 0.3, y, z), 0.16, 0.16)
        for s in (-1, 1):
            self.beam("iron", (x + s * hw * 0.8, 0, z + 0.3), (x + s * hw * 0.8, y, z), 0.1, 0.1)
        self.face("fabric_red", ((x - hw, y, z), (x + hw, y, z), (x + hw, y, z - height * 0.84), (x, y, z - height), (x - hw, y, z - height * 0.84)), FRONT)
        for s in (-1, 1):
            self.beam("brass", (x + s * (hw - 0.08), y - 0.03, z), (x + s * (hw - 0.08), y - 0.03, z - height * 0.84), 0.12, 0.05)
            self.beam("brass", (x + s * (hw - 0.08), y - 0.03, z - height * 0.84), (x, y - 0.03, z - height + 0.1), 0.05, 0.12)
        cz, r = z - height * 0.36, width * 0.24
        for k in range(10):
            a, b = 2 * math.pi * k / 10, 2 * math.pi * (k + 1) / 10
            self.beam("brass", (x + math.cos(a) * r, y - 0.04, cz + math.sin(a) * r), (x + math.cos(b) * r, y - 0.04, cz + math.sin(b) * r), 0.05, r * 0.42)
        for s in (-1, 1):
            for j, tilt in enumerate((0.25, 0.65, 1.05)):
                reach_out = width * (0.42 - 0.07 * j)
                self.beam("brass", (x + s * r * 0.9, y - 0.04, cz), (x + s * reach_out * math.cos(tilt), y - 0.04, cz + reach_out * math.sin(tilt) * 1.3), 0.05, r * 0.42)
        self.beam("brass", (x, y - 0.04, cz - r), (x, y - 0.04, cz - height * 0.26), r * 0.42, 0.05)

    def stairs(self, half_width, y_front, y_back, z0, z1, mat="ashlar"):
        steps = max(1, round((z1 - z0) / 0.17))
        run = (y_back - y_front) / steps
        rise = (z1 - z0) / steps
        for k in range(steps):
            y, z = y_front + run * k, z0 + rise * k
            self.face(mat, ((-half_width, y, z), (half_width, y, z), (half_width, y, z + rise), (-half_width, y, z + rise)), FRONT)
            self.face(mat, ((-half_width, y, z + rise), (half_width, y, z + rise), (half_width, y + run, z + rise), (-half_width, y + run, z + rise)), UP)
        for s in (-1, 1):
            x = s * (half_width + 0.6)
            self.box(mat, (x, (y_front + y_back) * 0.5, (z0 + z1) * 0.5 - 0.6), (1.2, y_back - y_front, z1 - z0 + 1.2))
            self.box(mat, (x, y_front, z0 + 0.9), (1.6, 1.6, 1.8))
            self.loft("lamp_glow", (x, y_front, z0 + 3.4), [(0.24, 0.0), (0.38, 0.75)], 6)
            self.loft("iron", (x, y_front, z0 + 1.8), [(0.2, 0.0), (0.1, 0.3), (0.1, 1.4), (0.34, 1.6)], 6)
            self.loft("brass", (x, y_front, z0 + 4.15), [(0.46, 0.0), (0.1, 0.4), (0.0, 0.8)], 6)

    def triangles(self):
        return sum(len(f) - 2 for _, faces, _ in self.parts.values() for f in faces)

    def build_scene(self):
        hero.reset_scene()
        for mat, (verts, faces, flags) in self.parts.items():
            mesh = bpy.data.meshes.new(f"{self.name}_{mat}")
            mesh.from_pydata([tuple(v) for v in verts], [], faces)
            mesh.polygons.foreach_set("use_smooth", flags)
            uv = mesh.uv_layers.new(name="UVMap")
            for poly in mesh.polygons:
                n = poly.normal
                axis = max(range(3), key=lambda i: abs(n[i]))
                u, v = ((1, 2), (0, 2), (0, 1))[axis]
                for li in poly.loop_indices:
                    co = mesh.vertices[mesh.loops[li].vertex_index].co
                    uv.data[li].uv = (co[u] * UV_SCALE, co[v] * UV_SCALE)
            obj = bpy.data.objects.new(f"{self.name}_{mat}", mesh)
            bpy.context.scene.collection.objects.link(obj)
            mesh.materials.append(hero.get_mat(mat))
            triangulate = obj.modifiers.new("Triangulate", "TRIANGULATE")
            triangulate.min_vertices = 4

    def export(self):
        self.build_scene()
        path = os.path.join(hero.OUT_DIR, f"prop_{self.name}.glb")
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_yup=True, export_apply=True, export_texcoords=True,
                                  export_normals=True, export_tangents=False, export_materials="EXPORT", export_image_format="AUTO")
        hero._link_external_textures(path)
        fit_masonry.refit(path)
        preview = os.environ.get("MM_PREVIEW")
        if preview:
            self.render_preview(preview)
        print(f"{self.name}: {self.triangles()} Dreiecke, {os.path.getsize(path) // 1024} KB")

    def render_preview(self, directory):
        scene = bpy.context.scene
        points = [v for verts, _, _ in self.parts.values() for v in verts]
        top = max(p.z for p in points)
        width = max(abs(p.x) for p in points)
        reach = max(top * 1.25, width * 2.4)
        world = bpy.data.worlds.new("Himmel")
        scene.world = world
        world.use_nodes = True
        world.node_tree.nodes["Background"].inputs[0].default_value = (0.55, 0.62, 0.78, 1.0)
        world.node_tree.nodes["Background"].inputs[1].default_value = 0.6
        sun = bpy.data.objects.new("Sonne", bpy.data.lights.new("Sonne", "SUN"))
        sun.data.energy, sun.data.color, sun.data.angle = 4.0, (1.0, 0.82, 0.6), 0.02
        sun.rotation_euler = (math.radians(55), 0.0, math.radians(38))
        scene.collection.objects.link(sun)
        cam = bpy.data.objects.new("Kamera", bpy.data.cameras.new("Kamera"))
        scene.collection.objects.link(cam)
        scene.camera = cam
        cam.data.lens = 40
        cam.data.clip_end = 2000
        scene.render.engine = "CYCLES"
        scene.cycles.samples = 12
        scene.cycles.use_denoising = False
        scene.render.resolution_x, scene.render.resolution_y = 900, 900
        for name, position, target in (("vorn", (reach * 0.45, -reach * 1.2, top * 0.3), (0, 0, top * 0.45)),
                                       ("nah", (width * 0.35, -width * 1.75, 3.0), (0, 0, min(top * 0.3, width * 0.6)))):
            cam.location = position
            cam.rotation_euler = (Vector(target) - Vector(position)).to_track_quat("-Z", "Y").to_euler()
            scene.render.filepath = os.path.join(directory, f"{self.name}_{name}.png")
            bpy.ops.render.render(write_still=True)
