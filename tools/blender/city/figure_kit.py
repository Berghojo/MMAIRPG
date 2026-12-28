"""Cast statues: draped robes, coats, heads with a face, arms and hands, authored for a person of 1.8 m and scaled up.
Origin between the feet, the figure looks towards -Y."""

import math

import foliage_kit as fk
from mathutils import Euler, Vector

HEAD_ROWS, HEAD_SEGS = 22, 32
FACE = -math.pi / 2


def _bump(angle, height, at, up, wide, tall):
    turn = (angle - at + math.pi) % math.tau - math.pi
    return math.exp(-(turn / wide) ** 2 - ((height - up) / tall) ** 2)


def _face_relief(angle, height):
    """How far the head stands out at (angle, height 0..1), as a share of its radius."""
    relief = 0.26 * _bump(angle, height, FACE, 0.46, 0.16, 0.075) + 0.10 * _bump(angle, height, FACE, 0.56, 0.12, 0.07)
    relief += 0.07 * _bump(angle, height, FACE, 0.655, 0.62, 0.035)
    relief += 0.06 * _bump(angle, height, FACE, 0.30, 0.26, 0.03) + 0.10 * _bump(angle, height, FACE, 0.17, 0.30, 0.07)
    for side in (-1, 1):
        relief -= 0.12 * _bump(angle, height, FACE + side * 0.40, 0.575, 0.20, 0.05)
        relief += 0.05 * _bump(angle, height, FACE + side * 0.40, 0.57, 0.11, 0.022)
        relief += 0.05 * _bump(angle, height, FACE + side * 0.62, 0.44, 0.24, 0.07)
        relief += 0.16 * _bump(angle, height, FACE + side * 1.62, 0.52, 0.10, 0.085)
    return relief


def _rounded(points, radii, steps):
    """More points along the same curve, so elbows and strands bend instead of breaking."""
    if steps < 2 or len(points) < 3:
        return points, radii
    way, thick = [], []
    for k in range(len(points) - 1):
        a, b, c, d = points[max(0, k - 1)], points[k], points[k + 1], points[min(len(points) - 1, k + 2)]
        for step in range(steps):
            t = step / steps
            way.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
            thick.append(radii[k] + (radii[k + 1] - radii[k]) * t)
    return [*way, points[-1]], [*thick, radii[-1]]


class Figure:
    def __init__(self, piece, mat, origin, scale, turn=(0.0, 0.0, 0.0)):
        self.piece, self.mat, self.origin, self.scale = piece, mat, Vector(origin), scale
        self.turn = Euler(turn, "XYZ").to_matrix()

    def at(self, x, y, z):
        return self.origin + self.turn @ Vector((x, y, z)) * self.scale

    def loft(self, rings, mat=None, closed=True):
        """Skin over rings of points; every ring has the same count."""
        bm = self.piece._bm(mat or self.mat)
        made = [[bm.verts.new(self.at(*q)) for q in ring] for ring in rings]
        for low, high in zip(made[:-1], made[1:]):
            for k in range(len(low)):
                n = (k + 1) % len(low)
                bm.faces.new((low[k], low[n], high[n], high[k])).smooth = True
        if closed:
            bm.faces.new(made[0][::-1])
            bm.faces.new(made[-1])

    def draped(self, stations, folds=11, segs=66, mat=None, swing=0.6):
        """Cloth over stations (z, half width, half depth, x, y, fold depth); the folds wander from station to station."""
        rings = []
        for z, rx, ry, cx, cy, depth in stations:
            ring = []
            for k in range(segs):
                a = math.tau * k / segs
                wave = math.cos(folds * a + z * swing * 3.0) + 0.45 * math.cos((folds - 4) * a - z * 2.0)
                r = 1.0 + depth * wave
                ring.append((cx + math.cos(a) * rx * r, cy + math.sin(a) * ry * r, z))
            rings.append(ring)
        self.loft(rings, mat)

    def head(self, chin, height=0.25, turn=0.0, mat=None):
        rings = []
        for i in range(HEAD_ROWS + 1):
            h = i / HEAD_ROWS
            width = max(0.05, math.sin(math.pi * min(1.0, 0.10 + 0.86 * h ** 0.80)) ** 0.62)
            jaw = 0.74 + 0.26 * min(1.0, h / 0.42)
            rings.append([(math.cos(a + turn) * height * 0.315 * width * jaw * (1.0 + _face_relief(a, h)),
                           math.sin(a + turn) * height * 0.385 * width * (1.0 + _face_relief(a, h)), chin + height * h)
                          for a in (math.tau * k / HEAD_SEGS for k in range(HEAD_SEGS))])
        self.loft(rings, mat)

    def limb(self, points, radii, segs=12, mat=None, rounds=1):
        points, radii = _rounded([Vector(q) for q in points], list(radii), rounds)
        fk.limb(self.piece, mat or self.mat, [self.at(*q) for q in points], [r * self.scale for r in radii], segs)

    def locks(self, strands, thick, mat=None):
        """Strands of hair or beard, each a tapering tube through its points."""
        for points in strands:
            self.limb(points, [thick * (1.0 - 0.75 * k / (len(points) - 1)) for k in range(len(points))], 7, mat, rounds=3)

    def eyes(self, chin, height=0.25):
        """Eyeballs under heavy lids and brows, set into the hollows of the head."""
        unit = height / 0.25
        for side in (-1, 1):
            def spot(x, y, h):
                return side * x * unit, y * unit, chin + height * h

            self.limb([spot(0.022, -0.080, 0.572), spot(0.032, -0.081, 0.575), spot(0.043, -0.074, 0.572)], [0.006 * unit, 0.0125 * unit, 0.006 * unit], 10, rounds=3)
            self.limb([spot(0.017, -0.087, 0.580), spot(0.032, -0.091, 0.618), spot(0.050, -0.076, 0.578)], [0.0030 * unit, 0.0045 * unit, 0.0030 * unit], 6, rounds=3)
            self.limb([spot(0.018, -0.086, 0.560), spot(0.032, -0.088, 0.535), spot(0.048, -0.076, 0.562)], [0.0025 * unit, 0.0035 * unit, 0.0025 * unit], 6, rounds=3)
            self.limb([spot(0.012, -0.096, 0.645), spot(0.032, -0.096, 0.690), spot(0.060, -0.070, 0.650)], [0.0055 * unit, 0.0075 * unit, 0.0035 * unit], 6, rounds=3)

    def hand(self, wrist, way, palm, grip=0.6):
        """A hand reaching along `way`; the fingers close towards `palm` by `grip`."""
        wrist, way, palm = Vector(wrist), Vector(way).normalized(), Vector(palm)
        palm = (palm - way * palm.dot(way)).normalized()
        side = way.cross(palm)
        self.limb([wrist, wrist + way * 0.05, wrist + way * 0.095], [0.030, 0.042, 0.036], 10)
        for k in range(4):
            root = wrist + way * 0.09 + side * (0.030 - 0.020 * k)
            middle = root + (way * (1.0 - grip * 0.5) + palm * grip) * 0.045
            tip = middle + (way * (0.7 - grip) + palm * (0.3 + grip)) * 0.045
            self.limb([root, middle, tip], [0.013, 0.012, 0.008], 6)
        thumb = wrist + way * 0.045 + side * 0.036
        self.limb([thumb, thumb + side * 0.022 + way * 0.03 + palm * 0.02, thumb + side * 0.012 + way * 0.055 + palm * 0.045], [0.015, 0.013, 0.009], 6)

    def rod(self, start, end, radius, mat=None, segs=10):
        self.limb([start, end], [radius, radius], segs, mat)
