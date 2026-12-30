"""Steam fittings for closed helms: riveted seams, layered visor plates, guarded eye slits, breathing filters with ribbed hoses,
dials, valves and bolted neck rings. Everything sits on `at(angle, height) -> (point, normal)`, angle 0 = face, +pi/2 = left."""
import math

import bpy  # noqa: F401 (makes bmesh and mathutils importable)
import bmesh
import mathutils
from plate_kit import frame, lathe, lifted, shell, sweep, tube
from mm_steam import hex_bolt, valve_wheel  # noqa: E402, plate_kit adds its folder to the path

SKIN, PLATE = 0.006, 0.006
VISOR = SKIN + PLATE
FULL_TURN = 2 * math.pi


def rivet(position, normal, radius, segments=6):
    """Hundreds sit on a helm, so a stud is a plain faceted dome."""
    return lathe([(0, 0), (radius, 0), (radius * 0.72, radius * 0.62), (0, radius * 0.88)], segments, frame(position, normal), False)


def ring(outer, inner, z0, z1, segments, matrix):
    """A square band without chamfers, a little rounder up close."""
    count = segments * 2 if segments > 8 else segments
    bm = bmesh.new()
    loops = []
    for radius, z in ((outer, z0), (outer, z1), (inner, z1), (inner, z0)):
        loops.append([bm.verts.new((radius * math.cos(FULL_TURN * k / count), radius * math.sin(FULL_TURN * k / count), z)) for k in range(count)])
    for lower, upper in zip(loops, loops[1:] + loops[:1]):
        for k in range(count):
            bm.faces.new((lower[k], lower[(k + 1) % count], upper[(k + 1) % count], upper[k]))
    bm.transform(matrix)
    return bm


def block(centre, half, matrix):
    """A square piece without chamfers: cog teeth, slots and tick marks are far too small to show one."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=2.0)
    bmesh.ops.scale(bm, vec=half, verts=bm.verts)
    bmesh.ops.translate(bm, vec=centre, verts=bm.verts)
    bm.transform(matrix)
    return bm


class Fittings:
    def __init__(self, model, lod, at, metal="METAL", trim="TRIM", dark="LEATHER", prefix="fit"):
        self.model, self.lod, self.at = model, lod, at
        self.metal, self.trim, self.dark, self.prefix = metal, trim, dark, prefix
        self.near, self.close = lod == 0, lod < 2
        self.count = 0

    def add(self, slot, pieces):
        if self.close and pieces:
            self.count += 1
            self.model.add(f"{self.prefix}_{self.count}", slot, pieces)

    def spot(self, a, y, lift=0.0):
        point, normal = self.at(a, y)
        return lifted(point, normal, lift), normal

    def line(self, stops, lift, count):
        path = []
        for k in range(count + 1):
            where = k / count * (len(stops) - 1)
            i = min(int(where), len(stops) - 2)
            a, y = (stops[i][j] + (stops[i + 1][j] - stops[i][j]) * (where - i) for j in (0, 1))
            path.append(self.spot(a, y, lift)[0])
        return path

    def patch(self, a0, a1, low, high, lift):
        def face(u, v):
            bottom = low(u) if callable(low) else low
            top = high(u) if callable(high) else high
            point, normal = self.at(a0 + (a1 - a0) * u, bottom + (top - bottom) * v)
            return lifted(point, normal, lift), normal
        return face

    def plate(self, a0, a1, low, high, lift, slot=None, across=16, along=4, edge=0.0036):
        """A raised plate with a rolled edge."""
        face = self.patch(a0, a1, low, high, lift)
        n = max(4, across // 2)
        self.add(slot or self.metal, [shell(face, n, max(1, along // 2), PLATE)])
        if edge:
            face = self.patch(a0, a1, low, high, lift + PLATE * 0.75)
            m = max(1, along // 2)
            loop = [face(k / n, 0.0)[0] for k in range(n)] + [face(1.0, k / m)[0] for k in range(m)]
            loop += [face(1.0 - k / n, 1.0)[0] for k in range(n)] + [face(0.0, 1.0 - k / m)[0] for k in range(m)]
            self.add(self.trim, [sweep(edge, loop, 4, closed=True)])

    def rivets(self, stops, count, lift=SKIN, radius=0.0052, slot=None):
        if self.near:
            pieces = []
            for k in range(count):
                where = (k + 0.5) / count * (len(stops) - 1)
                i = min(int(where), len(stops) - 2)
                a, y = (stops[i][j] + (stops[i + 1][j] - stops[i][j]) * (where - i) for j in (0, 1))
                pieces.append(rivet(*self.spot(a, y, lift), radius, 7))
            self.add(slot or self.trim, pieces)

    def seam(self, a, low, high, width=0.10, count=7):
        """An upright strap over a plate joint with a row of rivets on either side."""
        self.plate(a - width, a + width, low, high, SKIN * 0.8, across=2, along=10, edge=0.0)
        for side in (-1, 1):
            self.rivets([(a + side * width * 0.62, low + 0.008), (a + side * width * 0.62, high - 0.004)], count, SKIN * 0.8 + PLATE, 0.0046)

    def eyes(self, inner, outer, low, high, bars=3, lift=VISOR):
        """A rolled frame round each eye slit with guard bars across it."""
        frames, guards = [], []
        for side in (-1, 1):
            n = 7 if self.near else 4
            under = self.line([(side * inner, low(0)), (side * outer, low(1))], lift, n)
            over = self.line([(side * outer, high(1)), (side * inner, high(0))], lift, n)
            frames.append(sweep(0.0042, under + over, 4, closed=True))
            for k in range(bars):
                t = (k + 1) / (bars + 1)
                a = side * (inner + (outer - inner) * t)
                guards.append(sweep(0.0026, self.line([(a, low(t) - 0.002), (a, high(t) + 0.002)], lift + 0.001, 2), 5))
        self.add(self.trim, frames)
        if self.near:
            self.add(self.metal, guards)

    def sieve(self, side, a, y, rows, columns, step=0.0145, lift=VISOR):
        """Round breathing holes with brass eyelets."""
        holes, eyelets = [], []
        for row in range(rows):
            for column in range(columns - row % 2):
                point, normal = self.spot(side * (a + (column + 0.5 * (row % 2)) * 0.125), y - row * step, lift)
                place = frame(point, normal)
                holes.append(lathe([(0, 0.0012), (0.0044, 0.0012), (0, 0.0030)], 7, place, False))
                eyelets.append(lathe([(0, -0.001), (0.0070, -0.001), (0.0062, 0.0020), (0, 0.0020)], 7, place, False))
        if self.near:
            self.add(self.trim, eyelets)
        self.add(self.dark, holes)

    def hinge(self, side, a=1.52, y=0.056, radius=0.027, teeth=12, lift=0.0):
        """The visor's pivot: a cog on a round plate, held by a hexagonal bolt."""
        point, normal = self.spot(side * a, y, SKIN + 0.003 + lift)
        place = frame(point, normal)
        rounds = 20 if self.near else 10
        self.add(self.metal, [lathe([(0, 0), (radius * 1.18, 0), (radius * 1.12, 0.006), (0, 0.006)], rounds, place, False)])
        cog = [lathe([(0, 0.005), (radius * 0.80, 0.005), (radius * 0.80, 0.011), (radius * 0.52, 0.011), (radius * 0.46, 0.008), (0, 0.008)], rounds, place, False)]
        if self.near:
            for k in range(teeth):
                turn = place @ mathutils.Matrix.Rotation(FULL_TURN * k / teeth, 4, "Z")
                cog.append(block((radius * 0.88, 0, 0.008), (radius * 0.12, radius * 0.115, 0.003), turn))
        self.add(self.trim, cog)
        self.add(self.metal, hex_bolt(tuple(place @ mathutils.Vector((0, 0, 0.008))), normal, radius * 0.34, 0.008, False))

    def filter(self, side, a=0.86, y=-0.052, radius=0.030, glow=False, lift=VISOR):
        """A drum shaped breathing filter with a slotted lid, bolted to the cheek."""
        point, normal = self.spot(side * a, y, lift)
        normal = (normal[0], normal[1] - 0.25, normal[2])
        place = frame(point, normal)
        rounds = 20 if self.near else 10
        self.add(self.metal, [lathe([(0, -0.012), (radius, -0.012), (radius, 0.013), (radius * 0.90, 0.018), (0, 0.018)], rounds, place, False)])
        self.add(self.trim, [ring(radius * 1.10, radius * 0.96, z, z + 0.005, 10, place) for z in (0.001, 0.011)])
        if self.near:
            slots = []
            for k in range(8):
                turn = place @ mathutils.Matrix.Rotation(FULL_TURN * k / 8, 4, "Z")
                slots.append(block((radius * 0.56, 0, 0.0182), (radius * 0.24, radius * 0.085, 0.0010), turn))
            self.add("GLOW" if glow else self.dark, slots)
        self.add(self.trim, hex_bolt(tuple(place @ mathutils.Vector((0, 0, 0.018))), normal, radius * 0.20, 0.005, False))
        return tuple(place @ mathutils.Vector((0, 0, 0.004)))

    def hose(self, stops, radius=0.0095, lift=VISOR + 0.003, rings=9):
        """A ribbed hose lying along the helm, with a brass coupling at both ends."""
        steps = 14 if self.near else 8
        path = self.line(stops, lift, steps)
        self.add(self.dark, [sweep(radius, path, 6)])
        points = [mathutils.Vector(p) for p in path]
        if self.near:
            wraps = []
            for k in range(rings):
                i = 2 + round((steps - 4) * k / (rings - 1))
                wraps.append(tube(radius * 1.20, -0.0018, 0.0018, 6, 0.0, frame(tuple(points[i]), tuple(points[min(i + 1, steps)] - points[i - 1]))))
            self.add(self.dark, wraps)
        ends = [frame(tuple(points[0]), tuple(points[1] - points[0])), frame(tuple(points[-1]), tuple(points[-1] - points[-2]))]
        self.add(self.trim, [tube(radius * 1.45, -0.007, 0.007, 6, 0.0, at) for at in ends])

    def pipe(self, stops, radius=0.0062, lift=VISOR, clamps=2):
        """A bare brass pipe held down by clamps."""
        steps = 7
        path = self.line(stops, lift, steps)
        self.add(self.trim, [sweep(radius, path, 6 if self.near else 5)])
        if self.near:
            points = [mathutils.Vector(p) for p in path]
            places = [round(steps * (k + 1) / (clamps + 1)) for k in range(clamps)]
            self.add(self.metal, [tube(radius * 1.45, -0.0045, 0.0045, 8, 0.0, frame(tuple(points[i]), tuple(points[i + 1] - points[i - 1]))) for i in places])

    def dial(self, a, y, radius=0.021, lift=SKIN, needle=0.9):
        """A pressure dial: brass bezel, glowing face, needle and tick marks."""
        point, normal = self.spot(a, y, lift)
        place = frame(point, normal)
        rounds = 10
        self.add(self.trim, [ring(radius * 1.15, radius * 0.84, 0.0, 0.009, rounds, place), ring(radius * 1.04, radius * 0.84, 0.008, 0.013, rounds, place)])
        self.add("GLOW", [lathe([(0, 0), (radius * 0.86, 0), (radius * 0.86, 0.007), (0, 0.007)], rounds, place)])
        if self.near:
            marks = []
            for k in range(7):
                turn = place @ mathutils.Matrix.Rotation(-0.7 + 0.77 * k, 4, "Z")
                marks.append(block((radius * 0.66, 0, 0.0074), (radius * 0.13, radius * 0.045, 0.0006), turn))
            hand = place @ mathutils.Matrix.Rotation(needle, 4, "Z")
            marks.append(block((radius * 0.24, 0, 0.0082), (radius * 0.40, radius * 0.055, 0.0007), hand))
            self.add(self.dark, marks)

    def port(self, a, y, radius=0.026, glow=True, bars=2):
        """A round window with a bolted ring and guard bars, as on a diver's helmet."""
        point, normal = self.spot(a, y, SKIN)
        place = frame(point, normal)
        rounds = 10
        self.add("GLOW" if glow else self.dark, [lathe([(0, 0), (radius * 0.9, 0), (radius * 0.86, 0.007), (radius * 0.45, 0.011), (0, 0.012)], rounds, place)])
        self.add(self.trim, [ring(radius * 1.32, radius * 0.86, -0.004, 0.009, rounds, place), ring(radius * 1.08, radius * 0.86, 0.008, 0.014, rounds, place)])
        guards = [block((radius * (k - (bars - 1) / 2) * 0.62, 0, 0.0145), (0.0030, radius * 1.02, 0.0030), place) for k in range(bars)]
        self.add(self.metal, guards)
        if self.near:
            self.add(self.metal, [rivet(tuple(place @ mathutils.Vector((radius * 1.20 * math.cos(FULL_TURN * k / 8), radius * 1.20 * math.sin(FULL_TURN * k / 8), 0.010))), normal, 0.0040, 6) for k in range(8)])

    def valve(self, a, y, radius=0.020):
        """A little hand wheel on a stub pipe."""
        point, normal = self.spot(a, y, SKIN)
        place = frame(point, normal)
        self.add(self.metal, [lathe([(0, 0), (radius * 0.62, 0), (radius * 0.62, 0.005), (radius * 0.34, 0.008), (radius * 0.34, 0.018), (0, 0.018)], 10 if self.near else 6, place)])
        self.add(self.trim, valve_wheel(tuple(place @ mathutils.Vector((0, 0, 0.020))), normal, radius, 4, 14 if self.near else 8, radius * 0.15))

    def neck_ring(self, y, tall=0.024, bolts=14, lift=SKIN, open_front=0.0):
        """A heavy collar held by hexagonal bolts."""
        a0, a1 = -math.pi + 1e-4, math.pi - 1e-4
        self.plate(a0, a1, y, y + tall, lift, self.trim, 24, 2, 0.0)
        self.add(self.metal, [sweep(0.0042, self.line([(a0, h), (0, h), (a1, h)], lift + PLATE * 0.75, 16), 4) for h in (y, y + tall)])
        if self.near:
            heads = []
            for k in range(bolts):
                a = FULL_TURN * (k + 0.5) / bolts - math.pi
                if abs(a) > open_front:
                    heads += hex_bolt(*self.spot(a, y + tall / 2, lift + PLATE), 0.0066, 0.0050, False)
            self.add(self.metal, heads)

    def nape(self, top=0.010, rows=3, tall=0.036, reach=1.05):
        """Overlapping neck plates at the back, each a little wider than the one above."""
        for k in range(rows):
            high = top - k * tall * 0.86
            self.plate(math.pi - reach, math.pi + reach, high - tall, high, SKIN + 0.005 * k, across=14, along=2, edge=0.0030)

    def louvres(self, a, y, count=4, width=0.24, step=0.013, lift=SKIN):
        """Slanted cooling slats."""
        for k in range(count):
            low = y - k * step
            slat = self.patch(a - width, a + width, low, low + step * 0.52, lift)
            self.add(self.dark, [shell(slat, 4 if self.near else 2, 1, 0.003)])
            if self.near:
                self.add(self.metal, [sweep(0.0024, self.line([(a - width, low + step * 0.6), (a + width, low + step * 0.6)], lift + 0.002, 4), 5)])

    def safety_valve(self, base, radius=0.020):
        """A domed relief valve with a ring of ports on the crown."""
        place = frame(base, (0, 1, 0))
        rounds = 8
        self.add(self.trim, [lathe([(0, 0), (radius * 1.35, 0), (radius * 1.35, 0.006), (radius, 0.009), (radius, 0.022), (radius * 1.16, 0.024), (radius * 1.05, 0.032), (radius * 0.5, 0.040), (0, 0.042)], rounds, place)])
        if self.near:
            self.add(self.dark, [block((radius * 1.0, 0, 0.0155), (0.0016, radius * 0.13, 0.0045), place @ mathutils.Matrix.Rotation(FULL_TURN * k / 8, 4, "Z")) for k in range(8)])
