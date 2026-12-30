import math
import os
import sys

import bpy  # noqa: F401 (makes mathutils importable)
import mathutils

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from helm_fittings import Fittings
from plate_kit import Dome, Model, finish, frame, lathe, rivet, rotate, shell, sweep, translate
from mm_kit import ring  # noqa: E402, plate_kit adds its folder to the path

LODS = [{"round": 20, "strap": 24, "across": 14, "along": 10}, {"round": 12, "strap": 12, "across": 8, "along": 6}, {"round": 8, "strap": 0, "across": 6, "along": 4}]

FACE = Dome((0.0, 0.092, 0.024), (0.0, 0.0, 1.0), (0.108, 0.086, 0.108), up=(0.0, 1.0, 0.0), forward=(1.0, 0.0, 0.0))


def face_surface(u, v):
    th = 0.75 + 1.62 * v
    ph = (u - 0.5) * 1.65
    return FACE.at(th, ph)


BEAK = translate(0, 0.082, 0.118) @ rotate(18, "X")
BEAK_PROFILE = [(0.044, 0.0), (0.04, 0.035), (0.026, 0.095), (0.012, 0.155), (0.0, 0.185)]


def cheek(a, y):
    return face_surface(0.5 + a / 1.65, max(0.0, min(1.0, (0.150 - y) / 0.150)))


def beak_radius(z):
    for (r0, z0), (r1, z1) in zip(BEAK_PROFILE, BEAK_PROFILE[1:]):
        if z <= z1:
            return r0 + (r1 - r0) * (z - z0) / (z1 - z0)
    return 0.0


def beak_fittings(model, lod):
    bands = []
    for z in (0.004, 0.052, 0.098, 0.140):
        r = beak_radius(z)
        bands.append(ring(r + 0.003, r - 0.004, z - 0.005, z + 0.005, 20 if lod == 0 else 10, BEAK))
    model.add("beak_bands", "TRIM", bands)
    if lod:
        return
    studs, holes, stitches = [], [], []
    for z, count in ((0.004, 14), (0.052, 10)):
        for k in range(count):
            a = 2 * math.pi * k / count
            r = beak_radius(z) + 0.003
            studs.append(rivet(tuple(BEAK @ mathutils.Vector((r * math.cos(a), r * math.sin(a), z))), tuple(BEAK.to_3x3() @ mathutils.Vector((math.cos(a), math.sin(a), 0))), 0.0032))
    for side in (0, math.pi):
        for row in range(3):
            for k in range(3):
                a, z = side + (row - 1) * 0.42, 0.066 + 0.010 * k
                r = beak_radius(z)
                way = mathutils.Vector((math.cos(a), math.sin(a), 0.25))
                holes.append(lathe([(0, -0.001), (0.0030, -0.001), (0.0030, 0.0012), (0, 0.0012)], 8, frame(tuple(BEAK @ mathutils.Vector((r * math.cos(a), r * math.sin(a), z))), tuple(BEAK.to_3x3() @ way))))
    for k in range(11):
        z = 0.012 + 0.012 * k
        r = beak_radius(z) + 0.0006
        stitches.append(sweep(0.0012, [tuple(BEAK @ mathutils.Vector(p)) for p in ((-0.0045, r, z), (0.0, r + 0.0008, z + 0.002), (0.0045, r, z + 0.004))], 4))
    model.add("beak_studs", "TRIM", studs)
    model.add("beak_holes", "STRAP", holes)
    model.add("beak_stitches", "STRAP", stitches)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    beak = lathe(BEAK_PROFILE, d["round"], BEAK)
    face = shell(face_surface, d["across"], d["along"], 0.005)
    model.add("mask", "PRIMARY", [beak, face])
    glass, trim, strap = [], [], []
    for sx in (-1.0, 1.0):
        at = translate(sx * 0.036, 0.106, 0.114)
        glass.append(lathe([(0, 0.0), (0.019, 0.0), (0.019, 0.006), (0, 0.01)], d["round"], at))
        trim.append(lathe([(0.024, -0.002), (0.024, 0.008), (0.016, 0.01), (0.016, 0.004)], d["round"], at))
    if d["strap"]:
        strap.append(sweep(0.006, [(0.114 * math.sin(a), 0.105, 0.116 * math.cos(a)) for a in [2 * math.pi * k / d["strap"] for k in range(d["strap"])]], 4, closed=True))
        model.add("straps", "STRAP", strap)
    if lod < 2:
        beak_fittings(model, lod)
        fit = Fittings(model, lod, cheek, "PRIMARY", "TRIM", "STRAP")
        for side in (-1, 1):
            fit.filter(side, 0.62, 0.052, 0.022, lift=0.004)
            fit.rivets([(side * 0.72, 0.140), (side * 0.76, 0.080)], 5, 0.005, 0.0036)
        lens_studs = [rivet((sx * 0.036 + 0.0215 * math.cos(k * math.pi / 3), 0.106 + 0.0215 * math.sin(k * math.pi / 3), 0.1235), (0, 0, 1), 0.0024) for sx in (-1, 1) for k in range(6)]
        model.add("lens_studs", "STRAP", lens_studs)
    model.add("lenses", "GLOW", glass)
    model.add("rims", "TRIM", trim)


if __name__ == "__main__":
    finish("plague_mask", LODS, build)
