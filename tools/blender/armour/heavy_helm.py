"""The heavy closed helm: a face beaten out of thick plate (brow ledge, sunken eyes, nose ridge, cheekbones, snout) and the big
steam parts that hang on it: mouth filter, side drums with thick looping hoses, bolted crown plate, lamp, sight and elbow pipes."""
import math

import bpy  # noqa: F401 (makes bmesh and mathutils importable)
import bmesh
import mathutils
from helm_fittings import FULL_TURN, SKIN, Fittings, block, ring, rivet
from plate_kit import frame, lathe, lifted, shell, smoothstep, sweep, tube
from mm_steam import hex_bolt  # noqa: E402, plate_kit adds its folder to the path

HALF_WIDTH, HALF_DEPTH, Z = 0.116, 0.146, 0.010
FLATTENED, RAISED = 0.80, 0.048
ENAMEL = "CLOTH2"
CHIN, SHOULDER = -0.172, 0.112
JAW = [(CHIN, 0.90), (-0.128, 0.90), (-0.095, 0.94), (-0.040, 1.00), (0.040, 1.03), (SHOULDER, 1.04)]
FACE_ROWS = [CHIN, -0.146, -0.120, -0.100, -0.084, -0.066, -0.048, -0.030, -0.014, 0.002, 0.018, 0.030, 0.036, 0.044, 0.056, 0.068, 0.074, 0.079, 0.085, 0.098, SHOULDER]
FAR_ROWS = [CHIN, -0.110, -0.075, -0.040, 0.004, 0.030, 0.044, 0.070, 0.082, SHOULDER]
EYE_INNER, EYE_OUTER, EYE_LOW, EYE_HIGH = 0.15, 0.80, 0.036, 0.074


def height(y):
    """From the drawing's heights to the real head: slits at the eyes, filter at the mouth, rim a finger's breadth below the chin."""
    return FLATTENED * y + RAISED


def bell(x, middle, width):
    return math.exp(-((x - middle) / width) ** 2)


def of(value, t):
    return value(t) if callable(value) else value


def bevelled(t, steps, bevel):
    """Moves the first and last row of a grid to the edge of the bevel."""
    k = t * steps
    if k <= 1.0:
        return bevel * k
    if k >= steps - 1:
        return 1.0 - bevel * (steps - k)
    return bevel + (1.0 - 2 * bevel) * (k - 1.0) / (steps - 2)


class HeavyHelm:
    """`top` is the height of the crown; `swell` and `taper` shape it (2, 2 = dome). `snout` pushes the mouth forward.
    The bowl is beaten out of `FACES` flat plates that meet in corners, with straight stretches up to the crown (`FOLDS`)."""

    FACES, FOLDS, PLATED = 8, (0.0, 0.40, 0.74, 1.0), True

    def __init__(self, top=0.246, swell=2.0, taper=2.0, snout=0.012, brow=0.018):
        self.top, self.swell, self.taper, self.snout, self.brow = top, swell, taper, snout, brow

    def reach(self, y):
        if y >= SHOULDER:
            rise = min((y - SHOULDER) / (self.top - SHOULDER), 1.0)
            for low, high in zip(self.FOLDS, self.FOLDS[1:]):
                if rise <= high:
                    return self.dome(low) + (self.dome(high) - self.dome(low)) * (rise - low) / (high - low)
        for (y0, r0), (y1, r1) in zip(JAW, JAW[1:]):
            if y <= y1:
                return r0 + (r1 - r0) * max(0.0, (y - y0) / (y1 - y0))
        return JAW[-1][1]

    def dome(self, rise):
        return 1.04 * max(1.0 - rise ** self.swell, 1e-4) ** (1.0 / self.taper)

    def corner(self, a, y):
        """How far the flat plates of the bowl and the back stand out at their corners; the face keeps its own shape."""
        step = FULL_TURN / self.FACES
        flat = max(smoothstep(0.088, 0.118, y), smoothstep(1.55, 1.95, abs(math.remainder(a, FULL_TURN))))
        return 1.0 + (1.0 / math.cos(a % step - 0.5 * step) - 1.0) * flat

    @staticmethod
    def slant(a, y):
        """The eye line falls towards the nose, which makes the face look grim."""
        a = abs(a)
        return (-0.011 + 0.024 * min(a / 0.85, 1.0)) * (1.0 - smoothstep(0.9, 1.5, a)) * bell(y, 0.060, 0.050)

    def relief(self, a, y):
        a, y = abs(a), y - self.slant(a, y)
        ledge = self.brow * smoothstep(0.074, 0.081, y) * (1.0 - smoothstep(0.088, 0.128, y)) * (1.0 - smoothstep(1.05, 1.45, a))
        socket = -0.017 * smoothstep(0.026, 0.037, y) * (1.0 - smoothstep(0.073, 0.080, y)) * smoothstep(0.07, 0.15, a) * (1.0 - smoothstep(0.84, 1.02, a))
        nose = 0.015 * (1.0 - smoothstep(0.045, 0.125, a)) * smoothstep(-0.040, 0.010, y) * (1.0 - smoothstep(0.090, 0.135, y))
        cheekbone = 0.013 * bell(a, 0.66, 0.26) * bell(y, 0.012, 0.019)
        hollow = -0.013 * bell(a, 0.62, 0.17) * bell(y, -0.040, 0.026)
        snout = self.snout * (1.0 - smoothstep(0.28, 0.58, a)) * (0.55 + 0.45 * smoothstep(-0.150, -0.100, y)) * (1.0 - smoothstep(-0.034, 0.004, y))
        jaw = 0.010 * bell(a, 1.15, 0.32) * bell(y, -0.062, 0.040)
        return ledge + socket + nose + cheekbone + hollow + snout + jaw

    def place(self, a, y):
        r, out = self.reach(y) * self.corner(a, y), self.relief(math.remainder(a, FULL_TURN), y)
        return ((HALF_WIDTH * r + out) * math.sin(a), height(y), Z + (HALF_DEPTH * r + out) * math.cos(a))

    def at(self, a, y):
        step = 0.004
        around = mathutils.Vector(self.place(a + step, y)) - mathutils.Vector(self.place(a - step, y))
        up = mathutils.Vector(self.place(a, min(y + 0.0015, self.top - 1e-5))) - mathutils.Vector(self.place(a, y - 0.0015))
        normal = around.cross(up)
        return self.place(a, y), tuple(normal.normalized()) if normal.length > 1e-12 else (0.0, 1.0, 0.0)

    def spot(self, a, y, lift=0.0):
        point, normal = self.at(a, y)
        return lifted(point, normal, lift), normal

    def line(self, stops, lift, count):
        return Fittings.line(self, stops, lift, count)

    def strip(self, a0, a1, low, high, lift):
        return Fittings.patch(self, a0, a1, low, high, lift)

    def surface(self, lod):
        around = (52, 30, 14)[lod]
        rows = FAR_ROWS if lod else FACE_ROWS
        rows = rows + [SHOULDER + (self.top - SHOULDER) * rise for rise in ((0.15, 0.37, 0.43, 0.58, 0.71, 0.77, 0.92), (0.20, 0.40, 0.74, 0.92), (0.40, 0.74))[lod]]
        turns = self._turns(around)
        bm = bmesh.new()
        loops = [[(0.90 * x, y + 0.004, Z + 0.90 * (z - Z)) for x, y, z in (self.place(a, CHIN) for a in turns)]]
        for y in rows:
            loops.append([self.spot(a, y + self.slant(math.remainder(a, FULL_TURN), y), SKIN)[0] for a in turns])
        rings = [[bm.verts.new(p) for p in loop] for loop in loops]
        for lower, upper in zip(rings, rings[1:]):
            for k in range(around):
                n = (k + 1) % around
                bm.faces.new((lower[k], lower[n], upper[n], upper[k]))
        pole = bm.verts.new((0, height(self.top) + SKIN, Z))
        for k in range(around):
            bm.faces.new((rings[-1][k], rings[-1][(k + 1) % around], pole))
        return bm

    def _turns(self, around):
        """Angles of the vertices, one of them on every corner."""
        turns = [self._turn(k, around) for k in range(around)]
        if around > self.FACES * 2:
            for k in range(self.FACES):
                corner = math.remainder(k * FULL_TURN / self.FACES, FULL_TURN)
                nearest = min(range(around), key=lambda i: abs(math.remainder(turns[i] - corner, FULL_TURN)))
                turns[nearest] = corner
        return turns

    @staticmethod
    def _turn(k, around):
        """Rows are closer together in the face than at the back."""
        s = 2.0 * k / around - 1.0
        return math.pi * (0.58 * s + 0.42 * s ** 3)


class DiverHelm(HeavyHelm):
    """The plain riveted bowl of a diver: no face, the great window takes its place."""

    FACES = 10

    @staticmethod
    def slant(a, y):
        return 0.0

    def relief(self, a, y):
        return 0.0


class HeavyParts(Fittings):
    def __init__(self, model, lod, helm, metal="METAL", trim="TRIM", dark="LEATHER"):
        super().__init__(model, lod, helm.at, metal, trim, dark, "heavy")
        self.helm = helm
        self.rounds = 18 if self.near else 9

    def far(self, slot, pieces):
        """Whatever shapes the outline stays in the farthest level too."""
        self.count += 1
        self.model.add(f"far_{self.count}", slot, pieces)

    def body(self):
        self.model.add("skull", self.metal, [self.helm.surface(self.lod)])
        if self.helm.PLATED:
            self.back_plates()

    def _skin(self, a, y, lift=SKIN):
        point, normal = self.helm.at(a, y)
        return lifted(point, normal, lift), normal

    def forged_plate(self, slot, left, right, low, high, lift=SKIN, rise=0.0055, bevel=0.16, grid=(5, 5), flare=0.0, everywhere=True):
        """A plate with chamfered edges. left, right: angles by height; low, high: heights by the way across; `flare` pushes the lower edge out."""
        nu, nv = (grid, (max(3, grid[0] - 1), 3), (2, 2))[self.lod]

        def surface(u, v):
            u, v = (bevelled(t, n, bevel) if self.lod < 2 else t for t, n in ((u, nu), (v, nv)))
            y = of(low, u) + (of(high, u) - of(low, u)) * v
            a = of(left, v) + (of(right, v) - of(left, v)) * u
            inside = min(1.0, min(u, 1 - u, v, 1 - v) / bevel) if self.lod < 2 else 1.0
            point, normal = self._skin(a, y, lift + rise * inside)
            out = flare * (1.0 - v)
            return (point[0] + out * math.sin(a), point[1], point[2] + out * math.cos(a)), normal

        (self.far if everywhere else self.add)(slot, [shell(surface, nu, nv, 0.0035)])
        return surface

    def back_plates(self):
        """Two rows of plates on the flat faces beside and behind the ears."""
        faces, top = self.helm.FACES, self.helm.top
        half = math.pi / faces - 0.05
        self.add(self.trim, [sweep(0.0052, self.line([(1.60, 0.084), (math.pi, 0.084), (FULL_TURN - 1.60, 0.084)], SKIN + 0.003, 12), 5)])
        for k in range(faces):
            a = math.remainder((k + 0.5) * FULL_TURN / faces, FULL_TURN)
            if abs(a) < 1.80:
                continue
            self.forged_plate(self.metal, a - half, a + half, lambda u: -0.138 - 0.010 * (1.0 - abs(2 * u - 1)), 0.076, SKIN - 0.001, 0.0075, 0.13, (3, 5), everywhere=False)
            self.forged_plate(self.metal, a - half, a + half, 0.092, SHOULDER + 0.70 * (top - SHOULDER), SKIN - 0.001, 0.0080, 0.13, (3, 4), everywhere=False)

    def eyes(self, glow=False, bars=0, slot=None, sides=(-1, 1)):
        glass = []
        for side in sides:
            n = 8 if self.near else 3
            across = lambda u, side=side: side * (EYE_INNER + 0.03 + (EYE_OUTER - EYE_INNER - 0.05) * u)
            def face(u, v, across=across):
                a = across(u)
                y = EYE_LOW + 0.004 + (EYE_HIGH - EYE_LOW - 0.004 - 0.010 * (1 - u)) * v
                point, normal = self.at(a, y + self.helm.slant(a, y))
                return lifted(point, normal, SKIN + 0.0005), normal
            glass.append(shell(face, n // 2 if self.near else n, 1, 0.0015))
            if self.close:
                loop = [lifted(*face(k / n, 0.0), 0.0015) for k in range(n)] + [lifted(*face(1 - k / n, 1.0), 0.0015) for k in range(n + 1)]
                self.add(slot or self.metal, [sweep(0.0034, loop, 5, closed=True)])
            if self.near and bars:
                self.add(self.metal, [sweep(0.0026, [lifted(*face((k + 1) / (bars + 1), v), 0.004) for v in (-0.1, 0.5, 1.1)], 5) for k in range(bars)])
        self.model.add("eyes", "GLOW" if glow else self.dark, glass)

    def nose_guard(self):
        """The thick rib from the brow down to the filter, with a rivet at either end."""
        if self.close:
            self.add(self.trim, [sweep(0.0062, self.line([(0.0, y) for y in (0.120, 0.090, 0.050, 0.010, -0.022)], SKIN, 8), 6)])

    def crown_plate(self, half=0.030, back=0.020, studs=6):
        """A thick bolted band from the brow over the crown to the nape, enamelled in the second colour of the set."""
        ys = [0.112, 0.135, 0.165, 0.195, 0.220, 0.238]
        ys = [SHOULDER + (y - SHOULDER) * (self.helm.top - SHOULDER) / (0.246 - SHOULDER) for y in ys]
        stops = [(0.0, y) for y in ys] + [(math.pi, y) for y in reversed(ys)] + [(math.pi, back + (SHOULDER - back) * k / 3) for k in (2, 1, 0)]
        path = [self.at(a, y) for a, y in stops]

        def along(v):
            where = min(v * (len(path) - 1), len(path) - 1.0001)
            i = int(where)
            t = where - i
            point = mathutils.Vector(path[i][0]).lerp(mathutils.Vector(path[i + 1][0]), t)
            normal = mathutils.Vector(path[i][1]).lerp(mathutils.Vector(path[i + 1][1]), t)
            normal.x = 0.0
            return point, normal.normalized()

        def raised(width, lift):
            def face(u, v):
                point, normal = along(v)
                x = (2 * u - 1) * width
                sink = x * x * 3.2
                return tuple(point + normal * (lift - sink) + mathutils.Vector((x, 0, 0))), (x * 6.0, normal.y, normal.z)
            return face

        rows = 11 if self.near else 7
        if self.close:
            self.add(ENAMEL, [shell(raised(half, SKIN - 0.001), 2, rows, 0.008)])
            self.add(self.metal, [shell(raised(half * 0.52, SKIN + 0.006), 1, rows, 0.006)])
        if self.near:
            bolts = []
            for side in (0.12, 0.88):
                for k in range(studs):
                    point, normal = raised(half, SKIN + 0.0068)(side, (k + 0.5) / studs)
                    bolts.append(rivet(point, normal, 0.0050))
            for v in (0.035, 0.50, 0.95):
                point, normal = raised(half * 0.52, SKIN + 0.0118)(0.5, v)
                bolts += hex_bolt(point, normal, 0.0066, 0.0050, False)
            self.add(self.trim, bolts)

    def mouth(self, radius=0.036, y=-0.070, glow=False, blades=6):
        """The great round filter over the mouth: a bolted ring, a deep dark bowl and a fan of thick spokes."""
        point, _ = self.spot(0.0, y, SKIN)
        normal = (0.0, -0.10, 1.0)
        place = frame(point, normal)
        self.far(self.metal, [lathe([(0, -0.030), (radius * 1.12, -0.030), (radius * 1.12, 0.004), (0, 0.004)], self.rounds if self.lod < 2 else 7, place, False)])
        self.far("GLOW" if glow else self.dark, [lathe([(0, 0.0045), (radius * 0.84, 0.0045), (radius * 0.84, 0.0060), (0, 0.0060)], self.rounds if self.lod < 2 else 7, place, False)])
        if not self.close:
            return
        self.add(self.trim, [ring(radius * 1.12, radius * 0.80, 0.003, 0.0135, self.rounds, place), ring(radius * 1.02, radius * 0.88, 0.013, 0.0165, self.rounds, place)])
        fan = []
        for k in range(blades):
            turn = place @ mathutils.Matrix.Rotation(FULL_TURN * k / blades, 4, "Z")
            fan.append(block((radius * 0.50, 0, 0.0095), (radius * 0.36, radius * 0.085, 0.0030), turn))
        fan.append(lathe([(0, 0.006), (radius * 0.27, 0.006), (radius * 0.25, 0.015), (radius * 0.12, 0.018), (0, 0.018)], 10, place, False))
        self.add(self.metal, fan)
        if self.near:
            self.add(self.metal, [rivet(tuple(place @ mathutils.Vector((radius * 0.95 * math.cos(a), radius * 0.95 * math.sin(a), 0.0155))), normal, 0.0038) for a in (FULL_TURN * (k + 0.5) / 6 for k in range(6))])

    def drum(self, side, a=0.86, y=-0.078, radius=0.029, length=0.032, hose=True, loop=1.0, thick=0.0150):
        """A stepped filter drum on the cheek; a thick ribbed hose loops from its end back up under the ear plate, clear of collar and shoulders."""
        point, _ = self.spot(side * a, y, 0.0)
        way = mathutils.Vector((side * 0.74, -0.10, 0.66)).normalized()
        place = frame(point, way)
        n = self.rounds if self.lod < 2 else 6
        body = [(0, -0.010), (radius * 1.10, -0.010), (radius * 1.10, 0.012), (radius * 0.98, 0.014), (radius * 0.98, 0.024), (radius * 0.80, 0.030), (radius * 0.80, length), (0, length)]
        self.far(self.metal, [lathe(body if self.close else [(0, -0.01), (radius, -0.01), (radius * 0.8, length), (0, length)], n, place, False)])
        if self.close:
            self.add(self.trim, [ring(radius * 1.18, radius * 1.02, 0.002, 0.009, self.rounds, place), ring(radius * 0.90, radius * 0.70, length - 0.008, length + 0.002, self.rounds, place)])
        if self.near:
            self.add(self.trim, [rivet(tuple(place @ mathutils.Vector((radius * 1.10 * math.cos(b), radius * 1.10 * math.sin(b), 0.0055))), tuple(place.to_3x3() @ mathutils.Vector((math.cos(b), math.sin(b), 0))), 0.0036) for b in (FULL_TURN * k / 8 for k in range(8))])
        if not hose:
            if self.close:
                fan = [block((radius * 0.42, 0, length + 0.001), (radius * 0.26, radius * 0.07, 0.0014), place @ mathutils.Matrix.Rotation(FULL_TURN * k / 6, 4, "Z")) for k in range(6)]
                self.add(self.dark, fan)
            return
        mouth = place @ mathutils.Vector((0, 0, length - 0.004))
        ear = mathutils.Vector(self.spot(side * 1.72, -0.022, SKIN)[0])
        out = mathutils.Vector((side * 0.026 * loop, 0, 0))
        path = [mouth, mouth + way * 0.016, mouth + way * 0.018 + out * 0.9 + mathutils.Vector((0, -0.004, -0.026)),
                (mouth + ear) / 2 + out * 1.25 + mathutils.Vector((0, -0.016, 0)), ear + out * 1.0 + mathutils.Vector((0, -0.010, 0.006)), ear]
        self.loop_hose([tuple(p) for p in path], thick)

    def loop_hose(self, path, radius, turns=11):
        """Free hanging hose whose outline is all ribs."""
        points = [mathutils.Vector(p) for p in path]
        dense = []
        for i in range(len(points) - 1):
            before, start, end, after = points[max(i - 1, 0)], points[i], points[i + 1], points[min(i + 2, len(points) - 1)]
            for k in range(4):
                t = k / 4
                dense.append(0.5 * ((2 * start) + (end - before) * t + (2 * before - 5 * start + 4 * end - after) * t * t + (3 * start - before - 3 * end + after) * t ** 3))
        dense.append(points[-1])
        far = {0: 1, 1: 3, 2: 6}[self.lod]
        core = dense[::far] + ([dense[-1]] if (len(dense) - 1) % far else [])
        bm = _pipe(core, [radius * (0.86 if self.near else 1.0)] * len(core), 8 if self.near else 6 if self.close else 4)
        self.far(self.dark, [bm])
        if self.near:
            ribs = []
            lengths = [0.0]
            for a, b in zip(dense, dense[1:]):
                lengths.append(lengths[-1] + (b - a).length)
            for k in range(turns):
                want = lengths[-1] * (k + 0.5) / turns
                i = max(j for j in range(len(lengths) - 1) if lengths[j] <= want)
                share = (want - lengths[i]) / max(lengths[i + 1] - lengths[i], 1e-6)
                place = frame(tuple(dense[i].lerp(dense[i + 1], share)), tuple(dense[i + 1] - dense[i]))
                ribs.append(lathe([(radius * 0.80, -0.0030), (radius * 1.08, -0.0012), (radius * 1.08, 0.0012), (radius * 0.80, 0.0030)], 8, place, False))
            self.add(self.dark, ribs)
        if self.close:
            self.add(self.trim, [tube(radius * 1.28, -0.004, 0.012, 9, 0.0, frame(tuple(dense[0]), tuple(dense[1] - dense[0]))),
                                 tube(radius * 1.28, -0.012, 0.004, 9, 0.0, frame(tuple(dense[-1]), tuple(dense[-1] - dense[-2])))])

    def lamp(self, side, a=0.98, y=0.150, radius=0.027, length=0.044):
        """A miner's lamp on a bracket beside the forehead, always looking ahead."""
        point, normal = self.spot(side * a, y, 0.012)
        middle = mathutils.Vector(point) + mathutils.Vector((side * radius * 0.55, 0, 0.004))
        place = frame(tuple(middle), (0.0, 0.0, 1.0))
        n = self.rounds if self.lod < 2 else 6
        case = [(0, -length * 0.62), (radius * 0.46, -length * 0.60), (radius * 0.86, -length * 0.30), (radius, -length * 0.06), (radius, length * 0.40), (0, length * 0.40)]
        self.far(self.metal, [lathe(case, n, place, False)])
        self.far("GLOW", [lathe([(0, length * 0.38), (radius * 0.80, length * 0.38), (radius * 0.72, length * 0.52), (radius * 0.34, length * 0.62), (0, length * 0.64)], n, place, False)])
        if self.close:
            self.add(self.trim, [ring(radius * 1.16, radius * 0.80, length * 0.26, length * 0.50, self.rounds, place), ring(radius * 1.10, radius * 0.90, -length * 0.14, -length * 0.04, self.rounds, place)])
            self.add(self.metal, [sweep(0.0075, [self.spot(side * a, y - 0.016, 0.0)[0], tuple(middle + mathutils.Vector((0, -radius * 0.7, 0)))], 6)])
        if self.near:
            self.add(self.trim, hex_bolt(tuple(middle + mathutils.Vector((side * radius, 0, 0.004))), (side, 0, 0), 0.0062, 0.0055, False))
            self.add(self.metal, [block((0, 0, length * 0.60), (radius * 0.92, 0.0018, 0.0018), place), block((0, 0, length * 0.60), (0.0018, radius * 0.92, 0.0018), place)])

    def sight(self, side, glow=True):
        """A gunner's sight: a rail along the temple carrying a stepped lens tube over the outer corner of the eye."""
        if not self.close:
            return
        self.add(self.trim, [sweep(0.0058, self.line([(side * 1.50, 0.092), (side * 1.20, 0.094), (side * 0.92, 0.088)], SKIN + 0.011, 5), 6)])
        self.add(self.metal, [block((0, 0, 0.004), (0.011, 0.008, 0.007), frame(*self.spot(side * 1.34, 0.093, SKIN + 0.004)))])
        point, _ = self.spot(side * 0.62, 0.064, SKIN + 0.006)
        place = frame(point, (side * 0.26, 0.0, 1.0))
        self.add(self.metal, [ring(0.0235, 0.0165, 0.0, 0.020, self.rounds, place), sweep(0.0060, [tuple(place @ mathutils.Vector((side * 0.022, 0.004, 0.009))), self.spot(side * 0.92, 0.088, SKIN + 0.011)[0]], 5)])
        self.add(self.trim, [ring(0.0262, 0.0165, 0.013, 0.021, self.rounds, place), ring(0.0262, 0.0200, 0.0015, 0.006, self.rounds, place)])
        self.add("GLOW" if glow else self.dark, [lathe([(0, 0.008), (0.0165, 0.008), (0.010, 0.0145), (0, 0.016)], self.rounds, place, False)])
        if self.near:
            self.add(self.trim, [rivet(tuple(place @ mathutils.Vector((0.0215 * math.cos(b), 0.0215 * math.sin(b), 0.0205))), (side * 0.26, 0, 1), 0.0026) for b in (FULL_TURN * k / 6 for k in range(6))])

    def elbows(self, side):
        """Two copper elbows and a capped stub on the cheek, feeding the drum."""
        if not self.close:
            return
        for (a0, y0), (a1, y1), radius in (((0.36, 0.008), (0.84, -0.004), 0.0080), ((0.46, -0.024), (0.92, -0.034), 0.0064)):
            path = [self.spot(side * a0, y0, 0.002)[0], self.spot(side * (a0 + 0.02), y0, 0.017)[0], self.spot(side * (a0 + 0.12), y0, 0.022)[0],
                    self.spot(side * (a1 - 0.08), y1, 0.021)[0], self.spot(side * a1, y1, 0.004)[0]]
            self.add(self.trim, [sweep(radius, path, 7 if self.near else 5)])
            if self.near:
                middle = [mathutils.Vector(p) for p in path[2:4]]
                self.add(self.metal, [tube(radius * 1.42, -0.0035, 0.0035, 6, 0.0, frame(tuple(middle[0].lerp(middle[1], t)), tuple(middle[1] - middle[0]))) for t in (0.10, 0.90)])
        point, normal = self.spot(side * 0.33, 0.012, SKIN - 0.002)
        self.add(self.trim, [lathe([(0, 0), (0.0110, 0), (0.0110, 0.008), (0.0076, 0.012), (0.0076, 0.017), (0, 0.019)], 9, frame(point, normal), False)])

    def handle(self, side, a=0.98, low=0.022, high=0.074):
        """The U shaped grab bar beside the eye."""
        if self.close:
            path = [self.spot(side * a, low, 0.002)[0], self.spot(side * a, low + 0.003, 0.018)[0], self.spot(side * a, high - 0.003, 0.018)[0], self.spot(side * a, high, 0.002)[0]]
            self.add(self.trim, [sweep(0.0052, path, 6)])

    def throat_guard(self, lames=2, drop=0.062, flare=0.044, edge=lambda a: 1.0):
        """Lames that hang from the rim and flare away from the neck: they hide the gap from the front and never touch the skin.
        `edge` gives the length of the lames round the head, which makes every guard its own."""
        around, overlap = (32 if lames < 3 else 20, 22, 10)[self.lod], 0.010
        rims, plates = [], []

        def hanging(a, down):
            x, y, z = self.helm.place(a, CHIN)
            down *= edge(math.remainder(a, FULL_TURN))
            out = 0.004 + flare * (down / drop) ** 0.8
            return (x + out * math.sin(a), y + 0.006 - down * (1.0 - 0.22 * abs(math.sin(a))), z + out * math.cos(a))

        for k in range(lames):
            high, low = max(0.0, drop * k / lames - overlap), drop * (k + 1) / lames

            def plate(u, v, high=high, low=low, k=k):
                a = FULL_TURN * u
                x, y, z = hanging(a, high + (low - high) * v)
                inward = 0.0035 * k * (1.0 - v)
                return (x - inward * math.sin(a), y, z - inward * math.cos(a)), (math.sin(a), 0.5, math.cos(a))

            plates.append(shell(plate, around, 1, 0.004))
            rims.append(sweep(0.0048, [plate(i / around, 1.0)[0] for i in range(around)], 5 if self.near and lames < 3 else 4, closed=True))
        self.far(self.metal, plates)
        if self.close:
            self.add(self.trim, rims)
        if self.near and lames < 3:
            studs = [(hanging(FULL_TURN * (i + 0.5) / 16, drop * 0.36), (math.sin(FULL_TURN * (i + 0.5) / 16), 0.4, math.cos(FULL_TURN * (i + 0.5) / 16))) for i in range(16)]
            self.add(self.trim, [rivet(lifted(point, normal, 0.003), normal, 0.0040) for point, normal in studs])

    def temple(self, side):
        """The heavy ear plate: a thick disc under the cog hinge."""
        point, normal = self.spot(side * 1.56, 0.040, 0.002)
        normal = (normal[0], 0.0, normal[2])
        self.far(ENAMEL, [lathe([(0, 0), (0.044, 0), (0.044, 0.010), (0.038, 0.014), (0, 0.014)], self.rounds if self.lod < 2 else 6, frame(point, normal), False)])
        if self.near:
            place = frame(point, normal)
            self.add(self.trim, [rivet(tuple(place @ mathutils.Vector((0.0395 * math.cos(b), 0.0395 * math.sin(b), 0.0115))), normal, 0.0040) for b in (FULL_TURN * k / 7 for k in range(7))])
        self.hinge(side, 1.56, 0.040, 0.025, 9, 0.010)

    def panel_seams(self):
        """Riveted joints between the beaten plates of the skull."""
        for side in (-1, 1):
            top = self.helm.top - 0.030
            self.rivets([(side * 0.42, 0.128), (side * 0.60, top - 0.030)], 5)
            self.seam(side * 2.25, -0.030, top - 0.030, 0.075, 6)
            self.rivets([(side * 0.20, 0.100), (side * 0.95, 0.104)], 6, SKIN)
            self.rivets([(side * 0.60, -0.108), (side * 1.60, -0.108)], 5)

    def rim(self):
        if self.close:
            self.add(self.trim, [sweep(0.0062, self.line([(-math.pi, CHIN + 0.004), (0.0, CHIN + 0.004), (math.pi, CHIN + 0.004)], SKIN, 26 if self.near else 16), 5)])


def _pipe(points, radii, segments):
    bm = bmesh.new()
    loops = []
    side = None
    for i, point in enumerate(points):
        ahead = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
        if side is None:
            side = ahead.orthogonal().normalized()
        side = (side - ahead * side.dot(ahead)).normalized()
        other = ahead.cross(side)
        loops.append([bm.verts.new(point + (side * math.cos(FULL_TURN * k / segments) + other * math.sin(FULL_TURN * k / segments)) * radii[i]) for k in range(segments)])
    for lower, upper in zip(loops, loops[1:]):
        for k in range(segments):
            n = (k + 1) % segments
            bm.faces.new((lower[k], lower[n], upper[n], upper[k]))
    bm.faces.new(tuple(reversed(loops[0])))
    bm.faces.new(tuple(loops[-1]))
    return bm


def heavy_face(model, lod, helm, slots=("METAL", "TRIM", "LEATHER"), glow_eyes=False, bars=0, mouth=True, glow_mouth=False, crown=True, eyes=(-1, 1)):
    """What every heavy helm shares; each script adds the parts that make it its own."""
    parts = HeavyParts(model, lod, helm, *slots)
    parts.body()
    if eyes:
        parts.eyes(glow_eyes, bars, sides=eyes)
    parts.nose_guard()
    if crown:
        parts.crown_plate()
    if mouth:
        parts.mouth(glow=glow_mouth)
    for side in (-1, 1):
        parts.temple(side)
    if lod < 2:
        parts.panel_seams()
        parts.rim()
    return parts
