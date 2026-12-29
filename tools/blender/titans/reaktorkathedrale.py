"""The reactor cathedral of Atoxic: a gothic nave around an open core that crawls on four girder legs."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from titan_kit import TAU, Vector, build  # noqa: E402

LENGTH = 23.0
WIDTH = 11.5
THIGH, SHIN, ANKLE = 26.0, 36.0, 4.0


def lancet(p, x, y, z, width, height, yaw, glass="soul"):
    p.window(x, y, z, width, height, yaw, glass, "bronze", True)


def pinnacle(p, x, y, z, size, tall):
    p.box("ashlar_dark", (x, y, z + tall * 0.25), (size, size, tall * 0.5), bevel=size * 0.08)
    for s in (0.02, 0.48):
        p.box("bronze", (x, y, z + tall * s), (size * 1.35, size * 1.35, size * 0.35), bevel=size * 0.08)
    p.cone("copper", (x, y, z + tall * 0.5), size * 0.72, tall * 0.5, segs=4, smooth=False)
    p.lathe("gold", (x, y, z + tall), [(0, size * 0.7), (size * 0.24, 0), (0, -size * 0.5)], segs=6, smooth=False)


def chassis(p):
    """Crawler frame, crypt and nave with buttresses; the origin is between the hips."""
    p.slab("black_iron", [(-8.0, 9.0, 13.0), (-5.0, 13.0, 19.0), (2.0, 15.0, 22.0), (4.0, 15.0, 22.0)], 0.4, 20, False)
    p.slab("bronze", [(1.2, 15.8, 22.8), (3.4, 15.8, 22.8)], 0.4, 20, False)
    p.slab("bronze", [(-5.8, 13.0, 19.0), (-4.4, 14.0, 20.0)], 0.4, 20, False)
    for x, y in ((-15, 14), (15, 14), (-15, -14), (15, -14)):
        with p.at((x * 0.9, y * 0.95, 0), (0, 0, math.atan2(y, x))):
            p.box("black_iron", (0, 0, 0.6), (9.0, 10.0, 8.0), bevel=0.8)
            for s in (-1, 1):
                p.cyl("bronze", (1.4, s * 5.6 + (0.9 if s > 0 else 0.9), 0), 4.2, 4.2, 1.8, segs=24, rot=(math.pi / 2, 0, 0))
                p.gear("gold", (1.4, s * 6.4, 0), 3.4, 12, 0.7, (0, 0, 0), 6)
    p.lathe("bronze", (0, 0, 0), [(8.4, -8.0), (9.4, -8.4), (8.8, -9.8), (7.4, -10.0)], segs=32, smooth=False)
    p.lathe("reactor", (0, 0, 0), [(0, -8.2), (7.6, -8.4), (6.2, -11.0), (2.8, -12.6), (0, -12.8)], segs=24)
    for k in range(8):
        a = TAU * k / 8
        c, s = math.cos(a), math.sin(a)
        p.curve("black_iron", [(c * 8.4, s * 8.4, -8.8), (c * 7.4, s * 7.4, -12.0), (c * 3.0, s * 3.0, -14.2), (0, 0, -15.0)], [0.7, 0.7, 0.6, 0.5], 6)
    p.lathe("bronze", (0, 0, -14.6), [(1.6, 0.6), (1.6, -0.8), (0, -4.6)], segs=8, smooth=False)
    nave(p)
    for s in (-1, 1):
        p.pipe("copper_red", [(s * 13.5, 19, 4), (s * 16.8, 19, 9), (s * 16.8, 4, 9), (s * 16.8, -10, 9), (s * 13.0, -17, 5)], 1.0, 10)
        p.pipe("rust", [(s * 12.5, 21, 4), (s * 14.6, 21, 14), (s * 11.0, 14, 21)], 0.8, 10)


def nave(p):
    p.box("ashlar_dark", (0, 1, 14.0), (2 * WIDTH, 2 * LENGTH - 6, 21.0), bevel=0.3)
    p.box("ashlar", (0, 1, 4.6), (2 * WIDTH + 1.4, 2 * LENGTH - 4.6, 1.6), bevel=0.3)
    p.box("bronze", (0, 1, 24.6), (2 * WIDTH + 1.6, 2 * LENGTH - 4.4, 1.0), bevel=0.2)
    p.gable("slate", (0, 1, 25.0), (2 * WIDTH, 2 * LENGTH - 6), 14.0, "Y", 0.8, "ashlar_dark")
    for y in range(-16, 20, 4):
        p.spike("black_iron", (0, y, 38.6), (0, y + 2.4, 47.0 if y % 8 == 0 else 43.6), 1.2)
    for s in (-1, 1):
        for y in (-9.0, -1.0, 7.0, 15.0):
            p.spike("black_iron", (s * (WIDTH + 4.6), y, 15.0), (s * (WIDTH + 13.0), y - 2.0, 19.5), 1.4)
    for y in range(-14, 18, 8):
        for s in (-1, 1):
            p.beam("bronze", (s * (WIDTH + 0.6), y, 25.2), (0, y, 39.4), 0.8, 0.7)
    for s in (-1, 1):
        for k, y in enumerate((-13.0, -5.0, 3.0, 11.0, 19.0)):
            x = s * (WIDTH + 4.4)
            if abs(y) < 13:
                p.box("ashlar_dark", (x, y + 4, 11.0), (2.4, 2.2, 15.0), bevel=0.2)
                pinnacle(p, x, y + 4, 18.0, 2.2, 10.0)
                p.curve("ashlar", [(x, y + 4, 18.6), (x - s * 1.6, y + 4, 21.4), (x - s * 4.4, y + 4, 23.2)], [0.9, 0.8, 0.8], 6)
            if k < 4:
                lancet(p, s * WIDTH, y + 4, 8.0, 3.6, 13.0, s * math.pi / 2)
        for y in (-16.0, 21.0):
            pinnacle(p, s * WIDTH, y, 22.0, 3.0, 18.0)
    with p.at((0, 23.6, 0)):
        p.lathe("ashlar_dark", (0, 0, 0), [(9.0, 4.0), (9.0, 22.0), (9.6, 22.4), (9.6, 23.6), (0, 32.0)], segs=8, smooth=False)
        p.lathe("bronze", (0, 0, 0), [(9.2, 21.8), (10.2, 22.0), (10.2, 23.2), (9.2, 23.6)], segs=8, smooth=False)


def facade(p):
    """West front with the open core behind a rose grating; the origin is the middle of the front at the frame."""
    p.box("ashlar_dark", (0, 0, 16.0), (25.0, 4.0, 26.0), bevel=0.3)
    p.loft("ashlar_dark", [[(-11.5, y, 29.0), (11.5, y, 29.0), (0, y, 44.0)] for y in (-1.6, 1.8)], smooth=False)
    for s in (-1, 1):
        p.beam("bronze", (s * 12.4, -1.8, 28.6), (0, -1.8, 45.0), 1.4, 1.4)
        for z in (9, 17, 25):
            p.box("bronze", (s * 11.6, -2.0, z), (3.0, 1.4, 1.0), bevel=0.2)
    p.box("bronze", (0, -1.8, 3.6), (26.4, 2.2, 1.6), bevel=0.3)
    p.portal(0, -2.0, 4.0, 6.4, 7.6, 0.0, "black_iron", "ashlar")
    with p.at((0, -2.4, 21.5)):
        rot = (math.pi / 2, 0, 0)
        p.cyl("black_iron", (0, 1.4, 0), 10.0, 10.0, 2.4, segs=40, rot=rot)
        p.torus_ring("bronze", (0, -1.0, 0), 9.4, 1.3, segs=44, tube_segs=8, rot=rot)
        p.sheet("reactor", lambda u, v: (math.sin(TAU * u) * 8.4 * math.sin(v * math.pi / 2), -0.9 - 3.4 * math.cos(v * math.pi / 2), math.cos(TAU * u) * 8.4 * math.sin(v * math.pi / 2)), 32, 7, 0.3, closed=True)
        for k in range(12):
            a = TAU * k / 12
            line = [(math.sin(a) * 9.0 * math.sin(t), -1.6 - 3.5 * math.cos(t), math.cos(a) * 9.0 * math.sin(t)) for t in (0.24, 0.6, 0.95, 1.3, math.pi / 2)]
            p.tube("black_iron", line, [0.45, 0.55, 0.6, 0.65, 0.7], 6)
            b = a + TAU / 24
            p.torus_ring("bronze", (math.sin(b) * 7.2, -3.6, math.cos(b) * 7.2), 1.3, 0.26, segs=12, tube_segs=4, rot=rot)
        p.torus_ring("bronze", (0, -4.9, 0), 2.4, 0.5, segs=20, tube_segs=6, rot=rot)
        p.torus_ring("bronze", (0, -4.0, 0), 5.4, 0.45, segs=32, tube_segs=5, rot=rot)
    p.cross("black_iron", (0, -1.8, 49.4), 10.0, 1.2)
    maw(p)
    lids(p)


def maw(p):
    """The portal has become a mouth: a glowing gullet behind iron fangs."""
    p.box("reactor", (0, -2.7, 7.8), (13.0, 0.6, 7.6))
    for k in range(8):
        x = (k - 3.5) * 1.8
        away = abs(k - 3.5) / 3.5
        p.fang("black_iron", (x, -4.2 + 0.5 * away, 12.2), (1.9, 1.5, 6.0 - 2.2 * away), 0.12 * x / 3)
        p.fang("black_iron", (x * 0.94, -4.4 + 0.5 * away, 3.8), (1.8, 1.5, 4.2 - 1.6 * away), 0.12 * x / 3, down=False)
    p.curve("black_iron", [(-8.4, -3.4, 4.2), (-8.6, -3.8, 9.0), (-6.0, -4.6, 12.6), (0, -5.2, 13.2), (6.0, -4.6, 12.6), (8.6, -3.8, 9.0), (8.4, -3.4, 4.2)], 1.3, 10)
    p.beam("black_iron", (-8.8, -4.2, 3.6), (8.8, -4.2, 3.6), 2.0, 2.4)


def lids(p):
    """Iron lids over the rose turn it into a glaring eye; horns grow from the gable."""
    for s in (-1, 1):
        def lid(u, v, s=s):
            x = 10.6 * u
            return (s * (x - 0.3), -7.6 + 4.6 * u * u - 1.0 * v, 22.6 + 5.8 * u + (9.6 * math.sqrt(max(0.0, 1.0 - u * u * 0.96)) - 3.0) * (1 - v))

        p.sheet("black_iron", lid, 9, 5, 1.1 * s, None, "bronze", 1.0)
        p.horn("black_iron", [(s * 8.0, -1.0, 33.0), (s * 14.0, -3.4, 36.0), (s * 18.0, -7.0, 43.0), (s * 16.4, -10.0, 52.0)], 2.4)
        for z in (12.0, 20.0, 28.0):
            p.spike("black_iron", (s * 12.0, -1.6, z), (s * 15.4, -8.4, z + 3.0), 1.4)
        p.chain("rust", [(s * 10.4, -3.4, 8.0), (s * 11.6, -4.6, 1.0), (s * 11.0, -4.4, -6.0)], 2.4, 0.45)
        p.horn("steel", [(s * 11.0, -4.4, -6.0), (s * 11.2, -4.6, -9.6), (s * 11.4, -7.4, -10.4), (s * 11.2, -8.4, -8.0)], 0.9, "rust")


def tower(p, s):
    """A stack tower beside the front: buttressed shaft, bell storey, cooling stack; the origin is its foot."""
    with p.side(s):
        p.box("ashlar_dark", (0, 0, 13.0), (10.0, 10.0, 26.0), bevel=0.3)
        for x in (-5.2, 5.2):
            for y in (-5.2, 5.2):
                p.box("ashlar", (x, y, 12.0), (1.8, 1.8, 24.0), bevel=0.2)
                pinnacle(p, x, y, 26.0, 1.8, 9.0)
        for z in (0.6, 13.4, 26.2):
            p.box("bronze", (0, 0, z), (12.0, 12.0, 1.2), bevel=0.25)
        for yaw, x, y in ((0, 0, -5.0), (math.pi / 2, 5.0, 0), (-math.pi / 2, -5.0, 0), (math.pi, 0, 5.0)):
            lancet(p, x, y, 3.0, 3.4, 9.0, yaw)
            lancet(p, x, y, 15.4, 3.4, 9.4, yaw)
        p.lathe("ashlar_dark", (0, 0, 27.0), [(5.4, 0), (5.0, 1.0), (4.2, 9.0), (3.7, 18.0), (3.8, 24.0), (4.3, 27.0), (3.7, 27.0), (3.2, 23.0), (0, 23.0)], segs=20)
        for z, r in ((29.0, 5.1), (36.0, 4.5), (45.0, 4.0), (52.6, 4.4)):
            p.lathe("bronze", (0, 0, z), [(r - 0.5, -0.6), (r + 0.5, -0.4), (r + 0.5, 0.4), (r - 0.5, 0.6)], segs=20, smooth=False)
        p.cyl("reactor", (0, 0, 49.6), 3.0, 3.0, 2.0, segs=16)
        for k in range(6):
            a = TAU * k / 6
            p.beam("bronze", (math.cos(a) * 5.0, math.sin(a) * 5.0, 28), (math.cos(a) * 4.2, math.sin(a) * 4.2, 46), 0.6, 0.6)
        p.pipe("copper_red", [(5.6, 2.0, 2.0), (7.4, 2.0, 8.0), (7.4, 2.0, 22.0), (4.2, 2.0, 32.0)], 0.9, 10)


def spire(p):
    """The crossing tower that carries the turbine crown."""
    p.lathe("ashlar_dark", (0, 0, 0), [(7.0, -6.0), (7.0, 8.0), (6.2, 8.6)], segs=8, smooth=False)
    p.lathe("bronze", (0, 0, 8.2), [(6.6, -0.8), (8.0, -0.6), (8.0, 0.8), (6.0, 1.2), (0, 1.2)], segs=8, smooth=False)
    for k in range(8):
        a = TAU * (k + 0.5) / 8
        lancet(p, math.sin(a) * 6.4, -math.cos(a) * 6.4, -1.0, 2.6, 7.4, a)
        pinnacle(p, math.sin(a) * 7.0, -math.cos(a) * 7.0, 8.6, 1.2, 6.0)
    p.lathe("reactor", (0, 0, 9.0), [(0, 0), (3.6, 0.2), (3.2, 9.0), (0, 9.2)], segs=12)
    for k in range(8):
        a = TAU * k / 8
        p.beam("bronze", (math.cos(a) * 4.4, math.sin(a) * 4.4, 9), (math.cos(a) * 4.0, math.sin(a) * 4.0, 19), 0.8, 0.8)
    p.lathe("copper", (0, 0, 18.4), [(5.2, 0), (5.4, 0.8), (3.0, 6.0), (1.2, 14.0), (0, 20.0)], segs=8, smooth=False)
    p.cross("gold", (0, 0, 40.0), 5.0, 0.7)


def crown(p):
    """Turbine wheel that spins around the spire."""
    p.torus_ring("bronze", (0, 0, 0), 11.0, 0.8, segs=44, tube_segs=6)
    p.torus_ring("reactor", (0, 0, 0), 9.6, 0.4, segs=44, tube_segs=5)
    p.lathe("bronze", (0, 0, 0), [(4.6, -0.8), (5.4, -0.6), (5.4, 0.6), (4.6, 0.8)], segs=24, smooth=False)
    for k in range(12):
        a = TAU * k / 12
        c, s = math.cos(a), math.sin(a)
        p.loft("gold", [[(c * r - s * w, s * r + c * w, -0.9), (c * r + s * w, s * r - c * w, 0.7), (c * r + s * w, s * r - c * w, 1.1), (c * r - s * w, s * r + c * w, -0.5)] for r, w in ((5.2, 0.5), (10.6, 1.4))], smooth=False)
        p.lathe("gold", (c * 11.6, s * 11.6, 0), [(0, 2.2), (0.6, 0.4), (0.6, -0.4), (0, -2.2)], segs=6, smooth=False)


def claw(p, s):
    """A fuel-rod crane arm: girder, elbow and grab; the origin is its shoulder on the frame."""
    with p.side(s):
        p.axle("black_iron", (0, 0, 0), 3.6, 6.0)
        elbow, wrist = Vector((10.0, -5.0, 10.0)), Vector((13.0, -24.0, 2.0))
        for a, b, w in ((Vector((0, 0, 0)), elbow, 2.0), (elbow, wrist, 1.6)):
            with p.along(tuple(a), tuple(b)):
                n = (b - a).length
                corners = [(-w, -w), (w, -w), (w, w), (-w, w)]
                for x, y in corners:
                    p.beam("black_iron", (x, y, 0), (x * 0.8, y * 0.8, n), 0.9, 0.9)
                for j in range(4):
                    z0, z1 = n * j / 4, n * (j + 1) / 4
                    for (ax, ay), (bx, by) in zip(corners, corners[1:] + corners[:1]):
                        p.beam("bronze", (ax * 0.92, ay * 0.92, z0), (bx * 0.86, by * 0.86, z1), 0.45, 0.45)
                p.cyl("reactor", (0, 0, 1), 0.8, 0.8, n - 2, segs=10)
        p.axle("black_iron", tuple(elbow), 3.0, 5.4)
        p.piston((1.0, -3.0, 1.0), (10.0, -8.6, 7.6), 1.1)
        with p.at(tuple(wrist)):
            p.lathe("bronze", (0, 0, 0), [(0, 2.4), (2.6, 2.0), (3.2, 0), (2.6, -2.0), (0, -2.4)], segs=18)
            for k in range(3):
                a = TAU * k / 3
                c, d = math.cos(a), math.sin(a)
                p.curve("black_iron", [(c * 2.0, d * 2.0, -1.0), (c * 5.2, d * 5.2, -4.0), (c * 5.0, d * 5.0, -8.4), (c * 1.8, d * 1.8, -12.0)], [1.7, 1.8, 1.3, 0.1], 9)
            p.lathe("reactor", (0, 0, -5.4), [(0, 3.0), (1.6, 1.8), (1.6, -1.8), (0, -3.0)], segs=10)


# Four spider legs of girders and coolant pipes under the nave.

def thigh(p):
    p.lathe("ashlar_dark", (0, 0, 0), [(0, 3.6), (3.0, 2.8), (4.0, 0), (3.0, -2.8), (0, -3.6)], segs=16)
    p.torus_ring("brass", (0, 0, 0), 4.1, 0.5, segs=22, tube_segs=6, rot=(0, math.pi / 2, 0))
    corners = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    for sx, sy in corners:
        p.beam("iron", (sx * 2.7, sy * 2.7, -1), (sx * 2.0, sy * 2.0, -THIGH), 1.1, 1.1)
    for j in range(4):
        z0, z1 = -3 - 5.6 * j, -8.6 - 5.6 * j
        w0, w1 = 2.7 + 0.7 * z0 / THIGH, 2.7 + 0.7 * z1 / THIGH
        for (ax, ay), (bx, by) in zip(corners, corners[1:] + corners[:1]):
            p.beam("brass" if j % 2 else "copper", (ax * w0, ay * w0, z0), (bx * w1, by * w1, z1), 0.5, 0.5)
    p.cyl("reactor", (0, 0, -THIGH + 2), 1.1, 1.1, THIGH - 4, segs=12)
    for z in (-7, -13, -19):
        p.torus_ring("brass", (0, 0, z), 1.5, 0.4, segs=14, tube_segs=5)
    for side in (-1, 1):
        p.plate("ashlar_dark", "brass", -3.5, -14.0, 4.3, 3.9, 0.6, turn=side * math.pi / 2, bulge=0.4, cols=4)


def shin(p):
    p.lathe("ashlar_dark", (0, 0, 0), [(0, 3.4), (2.8, 2.6), (3.7, 0), (2.8, -2.6), (0, -3.4)], segs=16)
    p.torus_ring("brass", (0, 0, 0), 3.8, 0.5, segs=22, tube_segs=6, rot=(0, math.pi / 2, 0))
    p.spike("black_iron", (0, 0, 2.0), (0, -3.0, 17.0), 2.4)
    for z in (-7.0, -14.0, -21.0):
        p.spike("black_iron", (0, -2.8, z), (0, -9.4 - 0.1 * z, z + 4.6), 1.3)
    for s in (-1, 1):
        p.plate("black_iron", "bronze", 1.6, -17.0, 4.4, 3.4, 0.62, s * 1.2, 0.5, 1.6, 7, 6, 0.8, 0.8)
    corners = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    for sx, sy in corners:
        p.beam("iron", (sx * 2.3, sy * 2.3, -1), (sx * 1.2, sy * 1.2, -SHIN), 1.0, 1.0)
    for j in range(5):
        z0, z1 = -3 - 6.0 * j, -9 - 6.0 * j
        w0, w1 = 2.3 + 1.1 * z0 / SHIN, 2.3 + 1.1 * z1 / SHIN
        for (ax, ay), (bx, by) in zip(corners, corners[1:] + corners[:1]):
            p.beam("copper" if j % 2 else "brass", (ax * w0, ay * w0, z0), (bx * w1, by * w1, z1), 0.45, 0.45)
    p.cyl("reactor", (0, 0, -SHIN + 4), 0.6, 1.0, SHIN - 7, segs=12)
    p.plate("ashlar_dark", "brass", -3.0, -16.0, 3.7, 3.0, 0.95, bulge=0.5, point=2.0)
    p.band("brass", -SHIN + 3.5, 1.7, 0.6, 1.4, 14)


def foot(p):
    p.lathe("brass", (0, 0, 0), [(0, 2.0), (1.9, 1.2), (2.2, 0), (1.9, -1.2), (0, -2.0)], segs=14)
    p.lathe("ashlar_dark", (0, 0, 0), [(0, -0.8), (2.2, -1.0), (3.4, -2.4), (5.4, -3.2), (5.8, -ANKLE), (0, -ANKLE)], segs=12, smooth=False)
    for k in range(4):
        a = math.pi * k / 2
        x, y = math.sin(a), -math.cos(a)
        p.tube("iron", [(x * 2.0, y * 2.0, -0.6), (x * 6.0, y * 6.0, 0.8), (x * 10.4, y * 10.4, -ANKLE)], [1.7, 1.5, 0.15], 9)
        p.torus_ring("copper", (x * 4.6, y * 4.6, -1.5), 1.25, 0.3, segs=10, tube_segs=4, rot=(math.pi / 2, 0, a))
    p.torus_ring("reactor", (0, 0, -2.4), 3.7, 0.35, segs=22, tube_segs=5)


if __name__ == "__main__":
    build({"reactor_chassis": chassis, "reactor_facade": facade, "reactor_tower_left": lambda p: tower(p, 1), "reactor_tower_right": lambda p: tower(p, -1), "reactor_spire": spire, "reactor_crown": crown,
           "reactor_claw_left": lambda p: claw(p, 1), "reactor_claw_right": lambda p: claw(p, -1), "reactor_leg_thigh": thigh, "reactor_leg_shin": shin, "reactor_leg_foot": foot})
