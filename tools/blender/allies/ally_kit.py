"""Shared parts of the defenders' gear. Worn pieces are authored in the bind pose of the dressed body (metres, feet at
y = 0, facing +Z), exported by `mm_charview --verbuendete <dir>`; held tools in the hand frame like the weapons.
MM_ALLY_BODIES names that directory: straps and cloth are laid onto the real surface found there."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))

import bpy
import mathutils
from mathutils.bvhtree import BVHTree

from mm_kit import Model, blade, box, frame, lathe, new_scene, place, preview, ring, rotate, save_and_export, scale, \
    shell, slab, sweep, translate, tube, vec
from mm_steam import GRIP_Y, bolt_circle, grip_wrap, rivet, valve_wheel

ROOT = os.path.join(HERE, "..", "..", "..")
LODS = [
    {"round": 18, "fine": 10, "wire": 7, "bevel": 0.006, "cloth": 1.0, "small": True},
    {"round": 12, "fine": 7, "wire": 5, "bevel": 0.004, "cloth": 0.6, "small": True},
    {"round": 7, "fine": 5, "wire": 3, "bevel": 0.0, "cloth": 0.3, "small": False},
]
CLOTH_THICKNESS = 0.007
GRIP, PLUMB = "grip", "plumb"


class Body:
    def __init__(self, unit):
        path = os.path.join(os.environ["MM_ALLY_BODIES"], unit + ".obj")
        self.points, self.faces, self.face_colours = [], [], []
        colour = (0.7, 0.5, 0.4)
        for line in open(path):
            fields = line.split()
            if line.startswith("v "):
                self.points.append(vec([float(x) for x in fields[1:4]]))
            elif line.startswith("f "):
                self.faces.append([int(c) - 1 for c in fields[1:4]])
                self.face_colours.append(colour)
            elif line.startswith("# colour"):
                colour = tuple(float(x) for x in fields[2:5])
        self.frames = {}
        for line in open(path + ".frames"):
            fields = line.split()
            v = [float(x) for x in fields[2:]]
            self.frames[fields[0]] = mathutils.Matrix((v[0:4], v[4:8], v[8:12], (0, 0, 0, 1)))
        self.tree = BVHTree.FromPolygons(self.points, self.faces)
        self.height = max(p.y for p in self.points)

    def at(self, bone):
        return self.frames[bone].translation

    def cast(self, origin, direction, reach=2.0):
        hit, normal, _, _ = self.tree.ray_cast(vec(origin), vec(direction).normalized(), reach)
        return hit, normal

    def front(self, x, y, lift=0.0, back=False):
        """The surface point facing the viewer at (x, y), moved outwards by `lift`; from behind when `back`."""
        side = -1.0 if back else 1.0
        hit, _ = self.cast((x, y, side * 0.9), (0, 0, -side))
        centre = self.at("chest").z
        z = hit.z if hit is not None and (hit.z - centre) * side > -0.12 else centre + side * 0.06
        return vec((x, y, z + side * lift))

    def round(self, angle, y, lift=0.0, reach=0.3):
        """The torso's surface at `angle` (0 front, +90 the figure's left, +X) and height y, kept inside the arms."""
        centre = vec((0, y, self.at("spine").z if "spine" in self.frames else 0.0))
        out = vec((math.sin(angle), 0, math.cos(angle)))
        hit, _ = self.cast(centre + out * reach, -out, reach)
        radius = (hit - centre).length if hit is not None else 0.12
        return centre + out * (radius + lift)


def smooth(values, turns=2, closed=False):
    for _ in range(turns):
        n = len(values)
        values = [(values[i - 1 if i or closed else 0] + values[i] * 2 + values[(i + 1) % n if closed else min(i + 1, n - 1)]) / 4 for i in range(n)]
    return values


class Gear:
    """One rigid piece: calls build(model parts, detail) once per LOD and writes assets/models/allies/<name>.mmm."""

    def __init__(self, unit, name, body=None):
        self.unit, self.name, self.body = unit, name, body
        self.parts = {}
        self.moving = []
        self.d = LODS[0]

    def add(self, slot, *pieces):
        bucket = self.parts.setdefault(slot, [])
        for p in pieces:
            bucket.extend(p if isinstance(p, list) else [p])

    def spin(self, slot, pieces, pivot, axis, turns):
        self.moving.append((slot, pieces if isinstance(pieces, list) else [pieces], pivot, axis, turns))

    # ---- simple bodies
    def tube(self, slot, a, b, radius, bevel=None, segments=None):
        a, b = vec(a), vec(b)
        self.add(slot, tube(radius, 0, (b - a).length, segments or self.d["fine"], self.d["bevel"] if bevel is None else bevel, frame(a, b - a)))

    def turned(self, slot, profile, base, axis=(0, 1, 0), segments=None):
        self.add(slot, lathe(profile, segments or self.d["round"], frame(base, axis)))

    def ball(self, slot, centre, radius, squash=1.0, axis=(0, 1, 0)):
        steps = 6 if self.d["small"] else 4
        profile = [(radius * math.sin(math.pi * k / steps), -radius * squash * math.cos(math.pi * k / steps)) for k in range(steps + 1)]
        profile[0], profile[-1] = (0, profile[0][1]), (0, profile[-1][1])
        self.turned(slot, profile, centre, axis)

    def hose(self, slot, path, radius, closed=False, segments=None):
        self.add(slot, sweep(radius, path, segments or self.d["wire"], closed=closed))

    def block(self, slot, centre, half, turn=None, bevel=None):
        matrix = translate(*centre) @ (turn or mathutils.Matrix.Identity(4))
        size = self.d["bevel"] * 1.5 if bevel is None else bevel
        self.add(slot, box((0, 0, 0), half, size, 1 if size > 0 else 0, matrix))

    def hoop(self, slot, centre, axis, outer, inner, depth, segments=None):
        self.add(slot, ring(outer, inner, -depth / 2, depth / 2, segments or self.d["round"], frame(centre, axis)))

    def torus(self, slot, centre, axis, radius, wire, segments=None):
        n = segments or self.d["round"] + 4
        m = frame(centre, axis)
        self.hose(slot, [m @ vec((radius * math.cos(2 * math.pi * k / n), radius * math.sin(2 * math.pi * k / n), 0)) for k in range(n)], wire, closed=True)

    def wheel(self, slot, centre, axis, radius, spokes=4):
        rim = valve_wheel(centre, axis, radius, spokes, self.d["round"], radius * 0.13)
        self.add(slot, rim)

    def studs(self, slot, points, normal, radius=0.006):
        if self.d["small"]:
            for p in points:
                self.add(slot, rivet(p, normal, radius, 5))

    def dial(self, centre, normal, radius, hand=0.6):
        self.turned("TRIM", [(0, -radius * 0.35), (radius * 1.12, -radius * 0.35), (radius * 1.18, radius * 0.1), (radius, radius * 0.2), (radius * 0.96, 0.0), (0, 0.0)], centre, normal)
        m = frame(centre, normal)
        self.add("PRIMARY", tube(radius * 0.94, 0.0, 0.003, self.d["round"], 0.0, m))
        if self.d["small"]:
            tip = m @ vec((math.cos(hand) * radius * 0.7, math.sin(hand) * radius * 0.7, 0.006))
            self.tube("METAL", m @ vec((0, 0, 0.006)), tip, radius * 0.05, 0.0, 4)
            for k in range(8):
                a = math.pi * 2 * k / 8
                p = m @ vec((math.cos(a) * radius * 0.78, math.sin(a) * radius * 0.78, 0.003))
                self.add("METAL", box((0, 0, 0), (radius * 0.09, radius * 0.025, 0.0015), 0, 0, frame(p, normal) @ rotate(math.degrees(a), "Z")))

    def plate(self, slot, outline, thickness, matrix):
        """A flat plate from (x, y) points, extruded along the matrix's Z."""
        self.add(slot, plate_between(outline, thickness, matrix))

    # ---- cloth and straps on the body
    def panel(self, slot, outline_at, y0, y1, lift=0.012, back=False, hem="ACCENT", hem_width=0.012, follow=1.0, point=0.0, mark=None):
        """Cloth hanging on the body: outline_at(v) -> (x left, x right) from v = 0 at y1 down to v = 1 at y0. Below the
        point that sticks out furthest it falls straight down instead of following the figure."""
        side = -1.0 if back else 1.0
        nu, nv = max(3, int(8 * self.d["cloth"])), max(4, int(16 * self.d["cloth"]))
        columns = []
        for i in range(nu + 1):
            zs, furthest = [], -9.0
            for j in range(nv + 1):
                v = j / nv
                left, right = outline_at(v)
                x = left + (right - left) * i / nu
                z = self.body.front(x, y1 + (y0 - y1) * v, 0.0, back).z * side
                furthest = max(furthest, z)
                zs.append(furthest if follow < 1.0 or v > 0.35 else z)
                furthest = zs[-1]
            columns.append(smooth(zs))
        rows = [smooth([columns[i][j] for i in range(nu + 1)]) for j in range(nv + 1)]

        def surface(u, v, extra=0.0):
            i, j = min(int(u * nu), nu - 1), min(int(v * nv), nv - 1)
            fu, fv = u * nu - i, v * nv - j
            z = (rows[j][i] * (1 - fu) + rows[j][i + 1] * fu) * (1 - fv) + (rows[j + 1][i] * (1 - fu) + rows[j + 1][i + 1] * fu) * fv
            left, right = outline_at(v)
            y = y1 + (y0 + point * abs(2 * u - 1) - y1) * v
            return vec((left + (right - left) * u, y, (z + lift + extra) * side)), vec((0, 0, side))

        self.add(slot, shell(surface, nu, nv, CLOTH_THICKNESS))
        if hem and self.d["small"]:
            rim = [surface(0, k / nv, CLOTH_THICKNESS)[0] for k in range(nv + 1)] + [surface(k / nu, 1, CLOTH_THICKNESS)[0] for k in range(1, nu + 1)] + \
                  [surface(1, 1 - k / nv, CLOTH_THICKNESS)[0] for k in range(1, nv + 1)]
            self.hose(hem, rim, hem_width * 0.35, segments=4)
        if mark:
            force, v, size, colour = mark
            above, below = surface(0.5, v - 0.08, CLOTH_THICKNESS)[0], surface(0.5, v + 0.08, CLOTH_THICKNESS)[0]
            x = vec((1, 0, 0))
            self.emblem(force, surface(0.5, v, CLOTH_THICKNESS + 0.008)[0], x.cross(above - below) if side > 0 else (above - below).cross(x), size, colour)
        return surface

    def tabard(self, slot, width, top, bottom, back=False, flare=1.25, lift=0.03, hem="ACCENT", point=0.0, mark=None):
        return self.panel(slot, lambda v: (-width / 2 * (1 + (flare - 1) * v), width / 2 * (1 + (flare - 1) * v)), bottom, top, lift, back, hem, follow=0.0, point=point, mark=mark)

    def cape(self, slot, angle0, angle1, top, bottom, lift=0.02, flare=0.05, hem="ACCENT", ragged=0.0, shoulder=0.3, slope=0.0):
        """A mantle round the shoulders between two angles (degrees, 0 = front, 90 = the figure's left)."""
        nu, nv = max(6, int(22 * self.d["cloth"])), max(3, int(9 * self.d["cloth"]))
        a0, a1 = math.radians(angle0), math.radians(angle1)
        grid = []
        for i in range(nu + 1):
            angle = a0 + (a1 - a0) * i / nu
            radii, furthest = [], 0.0
            for j in range(nv + 1):
                v = j / nv
                low = bottom + (ragged * (0.5 + 0.5 * math.sin(i * 2.4)) if ragged else 0.0) + slope * i / nu
                y = top + (low - top) * v
                p = self.body.round(angle, y, 0.0, shoulder)
                centre = self.body.at("spine")
                r = math.hypot(p.x, p.z - centre.z)
                furthest = max(furthest, r)
                radii.append((furthest + flare * v, y))
            grid.append(radii)
        for j in range(nv + 1):
            line = smooth([grid[i][j][0] for i in range(nu + 1)], 3)
            for i in range(nu + 1):
                grid[i][j] = (line[i], grid[i][j][1])

        def surface(u, v, extra=0.0):
            i, j = min(int(u * nu + 1e-6), nu), min(int(v * nv + 1e-6), nv)
            angle = a0 + (a1 - a0) * u
            r, y = grid[i][j]
            out = vec((math.sin(angle), 0, math.cos(angle)))
            return vec((0, y, self.body.at("spine").z)) + out * (r + lift + extra), out + vec((0, 0.15, 0))

        self.add(slot, shell(surface, nu, nv, CLOTH_THICKNESS))
        if hem and self.d["small"]:
            self.hose(hem, [surface(i / nu, 1, CLOTH_THICKNESS)[0] for i in range(nu + 1)], 0.006, segments=4)
        return surface

    def shoulders(self, slot, top=1.47, bottom=1.31, hem="TRIM", lift=0.02, flare=0.03, a0=42, a1=146):
        """Two caps of cloth over the shoulders, open in front and behind."""
        self.cape(slot, a0, a1, top, bottom, lift, flare, hem)
        self.cape(slot, -a1, -a0, top, bottom, lift, flare, hem)

    def collar(self, slot, y0, y1, lift=0.02, flare=0.03, gap=35, hem="TRIM"):
        """A standing collar open in front by `gap` degrees on each side."""
        centre = self.body.at("neck")
        n = 14 if self.d["small"] else 7

        def surface(u, v):
            a = math.radians(gap + (360 - 2 * gap) * u)
            out = vec((math.sin(a), 0, math.cos(a)))
            hit, _ = self.body.cast(centre + out * 0.2, -out, 0.2)
            r = min(0.095, max(0.06, (hit - centre).length if hit is not None else 0.07))
            y = y0 + (y1 - y0) * v
            return vec((0, y, centre.z)) + out * (r + lift + flare * v), out - vec((0, 0.3, 0))

        self.add(slot, shell(surface, n, 3, 0.009))
        if hem and self.d["small"]:
            self.hose(hem, [surface(k / n, 1)[0] for k in range(n + 1)], 0.005, segments=4)

    def hood(self, slot, hem=None):
        """A hood laid back round the neck."""
        c = self.body.at("neck")
        nu, nv = (18, 7) if self.d["small"] else (9, 4)

        def surface(u, v):
            a = math.radians(20 + 320 * u)
            back = max(0.0, -math.cos(a))
            w = math.pi * (1.15 * v - 0.1)
            r = 0.098 + (0.05 + 0.045 * back) * math.sin(w)
            y = c.y + 0.055 + 0.03 * back - (0.14 + 0.1 * back) * v
            out = vec((math.sin(a), 0, math.cos(a)))
            return vec((0, y, c.z - 0.012)) + out * r, out + vec((0, 0.8 - 1.6 * v, 0))

        self.add(slot, shell(surface, nu, nv, 0.012))
        if hem and self.d["small"]:
            self.hose(hem, [surface(k / nu, 0)[0] for k in range(nu + 1)], 0.006, segments=4)

    def fur_cuff(self, bone, slot, y0, y1, extra=0.012):
        self.cuff(bone, y0, y1, slot, slot, extra)

    def bottle(self, slot, centre, radius, height, neck=0.4, band="METAL", cap="ACCENT"):
        r, h = radius, height
        self.turned(slot, [(0, -h * 0.5), (r * 0.7, -h * 0.5), (r, -h * 0.3), (r, h * 0.12), (r * 0.72, h * 0.32), (r * neck, h * 0.38), (r * neck, h * 0.5), (0, h * 0.5)], centre)
        self.hoop(band, vec(centre) + vec((0, -h * 0.1, 0)), (0, 1, 0), r * 1.06, r * 0.9, h * 0.09)
        self.turned(cap, [(0, 0), (r * neck * 1.35, 0), (r * neck * 1.35, h * 0.1), (0, h * 0.13)], vec(centre) + vec((0, h * 0.48, 0)), (0, 1, 0), self.d["fine"])

    def belt(self, slot, y, width=0.035, lift=0.012, buckle=True, a0=-180, a1=180):
        n = max(8, int(24 * self.d["cloth"]))
        path = [self.body.round(math.radians(a0 + (a1 - a0) * k / n), y, lift, 0.32) for k in range(n if a1 - a0 >= 360 else n + 1)]

        def surface(u, v):
            k = min(int(u * n + 1e-6), n) % len(path)
            p = path[k]
            out = vec((p.x, 0, p.z - self.body.at("spine").z)).normalized()
            return p + vec((0, (v - 0.5) * width, 0)), out

        self.add(slot, shell(surface, n, 1, 0.008))
        if buckle and self.d["small"]:
            p = self.body.round(0, y, lift + 0.012, 0.32)
            self.block("TRIM", p, (width * 0.75, width * 0.62, 0.005))
            self.block("METAL", p + vec((0, 0, 0.004)), (width * 0.45, width * 0.34, 0.004))

    def strap(self, slot, points, width=0.03, lift=0.012, back=False):
        """A band over the chest through (x, y) points, laid on the front or the back."""
        dense = []
        for (xa, ya), (xb, yb) in zip(points, points[1:]):
            for k in range(6 if self.d["small"] else 3):
                t = k / (6 if self.d["small"] else 3)
                dense.append(self.body.front(xa + (xb - xa) * t, ya + (yb - ya) * t, lift, back))
        dense.append(self.body.front(points[-1][0], points[-1][1], lift, back))
        side = -1.0 if back else 1.0

        def surface(u, v):
            k = min(int(u * (len(dense) - 1) + 1e-6), len(dense) - 1)
            ahead = dense[min(k + 1, len(dense) - 1)] - dense[max(k - 1, 0)]
            across = ahead.cross(vec((0, 0, side))).normalized()
            return dense[k] + across * (v - 0.5) * width, vec((0, 0, side))

        self.add(slot, shell(surface, len(dense) - 1, 1, 0.007))

    def pauldron(self, side, slot="ACCENT", rim="TRIM", size=1.0, plates=2, bone=None):
        """Lames over one shoulder, +1 = the figure's left."""
        shoulder = self.body.at("upperarm_l" if side > 0 else "upperarm_r")
        m = translate(*shoulder) @ rotate(-28.0 * side, "Z")
        n = max(4, int(10 * self.d["cloth"]))
        for k in range(plates if self.d["small"] else 1):
            r = (0.098 - 0.008 * k) * size
            y0, y1 = 0.045 * size - 0.055 * k * size, 0.0

            def surface(u, v, r=r, k=k):
                a = math.radians(-105 + 210 * u)
                b = math.radians(8 + 62 * v)
                out = vec((side * math.cos(a) * math.sin(b), math.cos(b), math.sin(a) * math.sin(b)))
                return m @ (vec((0, 0.012 * size - 0.045 * k * size, 0)) + vec((out.x * r * 1.05, out.y * r, out.z * r * 1.08))), m.to_3x3() @ out

            self.add(slot, shell(surface, n, max(2, n // 2), 0.009))
            self.hose(rim, [surface(i / n, 1)[0] + surface(i / n, 1)[1] * 0.006 for i in range(n + 1)], 0.0065, segments=5)
        if self.d["small"]:
            for a in (-60, 0, 60):
                b = math.radians(58)
                out = vec((side * math.cos(math.radians(a)) * math.sin(b), math.cos(b), math.sin(math.radians(a)) * math.sin(b)))
                self.add("TRIM", rivet(m @ (vec((0, 0.012 * size, 0)) + out * 0.106 * size), m.to_3x3() @ out, 0.007, 6))

    def limb(self, bone, y, radius_extra=0.008):
        """Point and outward basis on a limb: bone matrix plus the limb's radius there."""
        m = self.body.frames[bone]
        origin = m @ vec((0, y, 0))
        radii = []
        for k in range(8):
            a = math.pi * 2 * k / 8
            out = (m.to_3x3() @ vec((math.sin(a), 0, math.cos(a)))).normalized()
            hit, _ = self.body.cast(origin + out * 0.16, -out, 0.16)
            radii.append((hit - origin).length if hit is not None else 0.045)
        radii.sort()
        return m, radii[4] + radius_extra

    def cuff(self, bone, y0, y1, slot="ACCENT", rim="TRIM", extra=0.01):
        """A sleeve of plate round a limb between two heights on the bone's Y axis."""
        m, ra = self.limb(bone, y0, extra)
        _, rb = self.limb(bone, y1, extra)
        up = m @ rotate(-90.0, "X")
        a = vec((0, 0, y0))
        self.add(slot, lathe([(ra - 0.012, y0), (ra, y0), (rb, y1), (rb - 0.012, y1), (rb - 0.016, y1 - 0.004), (ra - 0.016, y0 + 0.004)], self.d["round"], up))
        for y, r in ((y0, ra), (y1, rb)):
            self.add(rim, ring(r + 0.007, r - 0.012, y - 0.007, y + 0.007, self.d["round"], up))
        return up, ra, rb

    def pouch(self, angle, y, half=(0.045, 0.045, 0.024), slot="STRAP", flap="LEATHER", lift=0.03):
        a = math.radians(angle)
        p = self.body.round(a, y, lift, 0.32)
        turn = rotate(angle, "Y")
        self.block(slot, p, half, turn)
        if self.d["small"]:
            up = turn @ vec((0, half[1] * 0.55, half[2] * 0.35))
            self.block(flap, p + up, (half[0] * 1.06, half[1] * 0.5, half[2] * 0.85), turn)
            self.add("TRIM", rivet(p + turn @ vec((0, half[1] * 0.12, half[2] * 1.2)), turn.to_3x3() @ vec((0, 0, 1)), 0.008, 6))

    def lantern(self, base, size, axis=(0, -1, 0), slot="METAL"):
        """A caged lamp hanging from `base` along `axis`."""
        m = frame(base, axis)
        s = size
        self.add("TRIM", lathe([(0, 0), (s * 0.18, 0), (s * 0.22, s * 0.16), (s * 0.62, s * 0.3), (s * 0.66, s * 0.4), (0, s * 0.4)], self.d["fine"], m))
        self.add("GLOW", lathe([(0, s * 0.4), (s * 0.44, s * 0.42), (s * 0.5, s * 0.85), (s * 0.4, s * 1.25), (0, s * 1.27)], self.d["fine"], m))
        self.add("TRIM", lathe([(0, s * 1.25), (s * 0.6, s * 1.25), (s * 0.58, s * 1.36), (s * 0.2, s * 1.5), (0, s * 1.5)], self.d["fine"], m))
        for k in range(6 if self.d["small"] else 0):
            a = math.pi * 2 * k / 6
            self.hose(slot, [m @ vec((math.cos(a) * s * r, math.sin(a) * s * r, s * z)) for r, z in ((0.6, 0.38), (0.62, 0.85), (0.55, 1.28))], s * 0.045, segments=4)

    def chain(self, a, b, wire=0.006):
        a, b = vec(a), vec(b)
        n = max(2, int((b - a).length / (wire * 6)))
        if not self.d["small"]:
            self.tube("METAL", a, b, wire, 0.0, 4)
            return
        for k in range(n):
            p = a + (b - a) * ((k + 0.5) / n)
            helper = vec((1, 0, 0)) if k % 2 else vec((0, 0, 1))
            self.torus("METAL", p, helper, wire * 2.4, wire * 0.8, 7)

    # ---- emblems: raised, one per force
    def emblem(self, force, centre, normal, size, slot="ACCENT"):
        if not self.d["small"]:
            return
        z = vec(normal).normalized()
        x = vec((0, 1, 0)).cross(z).normalized()
        y = z.cross(x)
        m = mathutils.Matrix.Identity(4)
        for r in range(3):
            m[r][0], m[r][1], m[r][2], m[r][3] = x[r], y[r], z[r], centre[r]
        s, t = size, 0.006

        def bar(x0, y0, x1, y1, w=0.12):
            dx, dy = x1 - x0, y1 - y0
            n = math.hypot(dx, dy)
            nx, ny = -dy / n * w / 2, dx / n * w / 2
            self.add(slot, plate_between([(s * (x0 + nx), s * (y0 + ny)), (s * (x0 - nx), s * (y0 - ny)), (s * (x1 - nx), s * (y1 - ny)), (s * (x1 + nx), s * (y1 + ny))], t, m))

        def arc(cx, cy, r, a0, a1, w=0.12, n=10):
            points = [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * k / n)), cy + r * math.sin(math.radians(a0 + (a1 - a0) * k / n))) for k in range(n + 1)]
            for (xa, ya), (xb, yb) in zip(points, points[1:]):
                bar(xa, ya, xb, yb, w)

        def disc(cx, cy, r, n=10):
            self.add(slot, plate_between([(s * (cx + r * math.cos(2 * math.pi * k / n)), s * (cy + r * math.sin(2 * math.pi * k / n))) for k in range(n)], t, m))

        if force == "siegeltraeger":
            arc(0, 0.05, 0.75, 0, 180, 0.16)
            bar(-0.75, 0.05, -0.75, -0.75, 0.16), bar(0.75, 0.05, 0.75, -0.75, 0.16)
            disc(0, -0.5, 0.3)
        elif force == "schichtkeile":
            bar(-0.8, 0.7, 0, -0.1, 0.2), bar(0.8, 0.7, 0, -0.1, 0.2)
            bar(-0.8, 0.1, 0, -0.7, 0.2), bar(0.8, 0.1, 0, -0.7, 0.2)
        elif force == "festmacher":
            arc(0, 0.3, 0.45, 0, 360, 0.14, 12), bar(0, -0.15, 0, -0.85, 0.16)
            arc(0, -0.25, 0.6, 200, 340, 0.15)
        elif force == "schachtlotsen":
            arc(0, 0, 0.8, 0, 180, 0.2), bar(-0.8, 0, -0.8, -0.75, 0.2), bar(0.8, 0, 0.8, -0.75, 0.2)
            disc(0, -0.05, 0.22), bar(-0.35, -0.45, 0.35, -0.45, 0.16), bar(0, 0.3, 0, -0.45, 0.12)
        elif force == "nullminute":
            arc(0, 0.15, 0.7, -60, 240, 0.12, 14), bar(0, 0.15, 0, 0.6, 0.12)
            for k in (-0.35, 0, 0.35):
                bar(k, -0.62, k, -0.9, 0.12)
        elif force == "trockenfurche":
            bar(-0.6, 0.85, 0.6, -0.1, 0.18), bar(0.6, 0.85, -0.6, -0.1, 0.18)
            bar(-0.65, -0.42, 0.65, -0.42, 0.13), bar(-0.65, -0.75, 0.65, -0.75, 0.13)
        elif force == "letzte_leitung":
            bar(-0.6, 0.85, -0.6, -0.85, 0.22), bar(0.6, 0.85, 0.6, -0.85, 0.22), bar(-0.6, 0, 0.6, 0, 0.14)
            arc(0, 0, 0.32, 0, 360, 0.13, 10)

    def turned_about(self, matrix, build):
        """Runs build(self) and turns everything it added by `matrix`."""
        kept, self.parts = self.parts, {}
        build(self)
        for slot, pieces in self.parts.items():
            for piece in pieces:
                piece.transform(matrix)
            kept.setdefault(slot, []).extend(pieces)
        self.parts = kept

    def write(self, build):
        new_scene(len(LODS))
        for level, detail in enumerate(LODS):
            self.parts, self.moving, self.d = {}, [], detail
            build(self)
            model = Model(level)
            for slot, pieces in sorted(self.parts.items()):
                model.add(f"{slot.lower()}", slot, pieces)
            for k, (slot, pieces, pivot, axis, turns) in enumerate(self.moving):
                model.add(f"moving{k}", slot, pieces, "spin", pivot, axis, turns)
        from mm_export import export
        name = f"{self.unit}_{self.name}"
        target = os.path.join(ROOT, "assets", "models", "allies", name + ".mmm")
        os.makedirs(os.path.dirname(target), exist_ok=True)
        export(target)
        return name


def plate_between(outline, thickness, matrix):
    """A flat plate from (x, y) corners in the matrix's XY plane, `thickness` along its Z."""
    import bmesh
    bm = bmesh.new()
    low = [bm.verts.new((x, y, 0)) for x, y in outline]
    high = [bm.verts.new((x, y, thickness)) for x, y in outline]
    area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(outline, outline[1:] + outline[:1]))
    if area < 0:
        low.reverse(), high.reverse()
    n = len(low)
    bm.faces.new(high)
    bm.faces.new(list(reversed(low)))
    for k in range(n):
        bm.faces.new((low[k], low[(k + 1) % n], high[(k + 1) % n], high[k]))
    if n > 4:
        bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
    return place(bm, matrix)


def oriented(origin, up, forward):
    """A frame whose Y is `up` and whose Z leans towards `forward`."""
    y = vec(up).normalized()
    x = y.cross(vec(forward)).normalized()
    z = x.cross(y)
    m = mathutils.Matrix.Identity(4)
    for r in range(3):
        m[r][0], m[r][1], m[r][2], m[r][3] = x[r], y[r], z[r], origin[r]
    return m


def force_palette(force):
    import json
    for name in os.listdir(os.path.join(ROOT, "assets", "allies")):
        data = json.load(open(os.path.join(ROOT, "assets", "allies", name), encoding="utf-8"))
        if data["id"] == force:
            return data["palette"]
    raise SystemExit(f"no force {force} under assets/allies")


def tint(slot, colour, metallic=0.0, roughness=0.6):
    from mm_kit import material
    made = material(slot)
    shader = made.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*[c ** 2.2 for c in colour], 1.0)
    shader.inputs["Metallic"].default_value = metallic
    shader.inputs["Roughness"].default_value = roughness


def show(force, unit, body, frames, parts, lod):
    """Every piece of one unit on its dressed body, rendered from the front, the side and behind."""
    from mm_kit import look_at
    new_scene(len(LODS))
    colours = force_palette(force)
    collection = bpy.data.collections["LOD0"]
    for name, bone, held, build in parts:
        gear = Gear(unit, name, body)
        gear.d = LODS[lod]
        build(gear)
        matrix = mathutils.Matrix.Identity(4)
        if held and frames:
            matrix = translate(*frames[bone].translation) @ (rotate(-60.0, "X") if held == GRIP else mathutils.Matrix.Identity(4))
        model = Model(0)
        model.collection = collection
        for slot, pieces in gear.parts.items():
            model.add(f"{name}_{slot}", slot, pieces).matrix_world = matrix
        for k, (slot, pieces, *_) in enumerate(gear.moving):
            model.add(f"{name}_moving{k}", slot, pieces).matrix_world = matrix
    if body:
        mesh = bpy.data.meshes.new("body")
        mesh.from_pydata(body.points, [], body.faces)
        for k, colour in enumerate(sorted(set(body.face_colours))):
            made = bpy.data.materials.new(f"dye{k}")
            made.use_nodes = True
            made.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*[c ** 2.2 for c in colour], 1.0)
            mesh.materials.append(made)
        order = {c: k for k, c in enumerate(sorted(set(body.face_colours)))}
        for polygon, colour in zip(mesh.polygons, body.face_colours):
            polygon.material_index = order[colour]
        mesh.shade_smooth()
        collection.objects.link(bpy.data.objects.new("body", mesh))
    for slot, key, metallic in (("PRIMARY", "enamel", 0.0), ("ACCENT", "cloth", 0.0), ("CLOTH", "cloth", 0.0), ("CLOTH2", "enamel", 0.0), ("LEATHER", "dark", 0.0), ("STRAP", "strap", 0.0)):
        tint(slot, colours[key], metallic)
    target = os.path.join(os.environ["MM_PREVIEW"], f"{unit}.png")
    os.makedirs(os.path.dirname(target), exist_ok=True)
    centre = (-0.15, 0.92, 0) if any(p[1] == "ground" for p in parts) else (0, 0.92, 0)
    if not body:
        centre = (0, float(os.environ.get("MM_CENTRE", "1.0")), 0)
    distance = float(os.environ.get("MM_DISTANCE", "4.6"))
    views = [(centre[0] + distance * math.sin(a), centre[1] + 0.45, distance * math.cos(a)) for a in (math.radians(20), math.radians(75), math.radians(200))]
    written = preview(target, 0, views, centre, 70, (460, 640))
    images = [bpy.data.images.load(w) for w in written]
    import numpy
    strip = numpy.concatenate([numpy.array(i.pixels[:], dtype=numpy.float32).reshape(640, 460, 4) for i in images], axis=1)
    sheet = bpy.data.images.new("sheet", 460 * 3, 640)
    sheet.pixels = strip.ravel()
    sheet.filepath_raw, sheet.file_format = target, "PNG"
    sheet.save()
    for w in written:
        os.remove(w)


def run(force, units):
    """units: {unit: [(piece, bone, held, build)]}. MM_UNITS picks units, MM_PREVIEW renders them, MM_WRITE=0 only renders."""
    wanted = [u for u in os.environ.get("MM_UNITS", "").split(",") if u]
    for unit, parts in units.items():
        if wanted and unit not in wanted:
            continue
        has_body = any(bone in ("chest", "pelvis") for _, bone, _, _ in parts)
        body = Body(unit) if has_body else None
        counts = {}
        for name, bone, held, build in parts:
            gear = Gear(unit, name, body)
            if os.environ.get("MM_WRITE", "1") != "0":
                gear.write(build)
                counts[name] = [sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in bpy.data.collections[f"LOD{k}"].objects) for k in range(len(LODS))]
        print(unit, counts)
        if os.environ.get("MM_PREVIEW"):
            show(force, unit, body, body.frames if body else None, parts, 0)
