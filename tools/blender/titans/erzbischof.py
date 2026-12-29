"""The archbishop of the black mass on a floating gothic altar, after docs/concept/titan_malachar_blatt.png."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from titan_kit import TAU, Vector, build, drape, lerp  # noqa: E402
from sculpted_face import face_reach  # noqa: E402
from titan_settle import petticoat, settle  # noqa: E402

ALTAR = 28.0
OPENING = 0.46
FACE_SHARE = 0.9
ROBE = [(0.0, 5.2, 4.4), (0.12, 7.6, 6.2), (0.3, 8.6, 7.2), (0.5, 10.8, 9.6), (0.75, 14.6, 13.0), (1.0, 18.5, 16.0)]


def altar(p):
    """The ritual platform: deck plate, eight pylons, hanging arcade, four window shrines and the ribbed underside."""
    r = ALTAR
    p.lathe("deck_plate", (0, 0, 0), [(0, 0.4), (r - 2.4, 0.3)], segs=64, smooth=False)
    for radius, wide in ((6.0, 0.3), (13.4, 0.3), (r - 3.0, 0.45)):
        p.lathe("gold", (0, 0, 0), [(radius - wide, 0.3), (radius - wide, 0.72), (radius + wide, 0.72), (radius + wide, 0.3)], segs=64, smooth=False)
    for k in range(4):
        a = TAU * k / 4
        c, s = math.cos(a), math.sin(a)
        p.beam("gold", (c * 1.6, s * 1.6, 0.5), (c * (r - 3.0), s * (r - 3.0), 0.5), 0.8, 0.44)
    p.lathe("gold", (0, 0, 0), [(0, 1.0), (1.5, 0.9), (2.2, 0.5), (2.2, 0.3)], segs=24, smooth=False)
    for k in range(16):
        a = TAU * (k + 0.5) / 16
        for r0, r1 in ((6.6, 12.8), (14.0, r - 3.6)):
            p.beam("black_iron", (math.cos(a) * r0, math.sin(a) * r0, 0.36), (math.cos(a) * r1, math.sin(a) * r1, 0.36), 0.2, 0.16)
        for reach in (9.6, 19.0):
            p.bolt("bronze", (math.cos(a) * reach, math.sin(a) * reach, 0.5), (0, 0, 1), 0.5)
    p.lathe("gold", (0, 0, 0), [(r - 2.6, 0.2), (r - 2.4, 1.0), (r - 0.4, 1.2), (r + 0.2, 0.7), (r + 0.1, 0.1), (r - 0.6, -0.2)], segs=64, smooth=False)
    p.lathe("mask_steel", (0, 0, 0), [(r - 0.6, 0.0), (r - 0.6, -3.0)], segs=64, smooth=False)
    p.lathe("gold", (0, 0, 0), [(r - 0.8, -2.8), (r + 0.1, -3.0), (r + 0.1, -3.7), (r - 1.2, -4.0), (r - 1.6, -3.6)], segs=64, smooth=False)
    for k in range(96):
        a = TAU * (k + 0.5) / 96
        if k % 12 in (0, 11):
            continue
        x, y = math.sin(a), -math.cos(a)
        if k % 3 == 1:
            p.box("gold", (x * (r - 0.45), y * (r - 0.45), -1.4), (1.5, 0.35, 1.5), rot=(0, math.pi / 4, a), bevel=0.12)
        else:
            p.bolt("gold", (x * (r - 0.5), y * (r - 0.5), -0.7), (x, y, 0), 0.42)
            p.bolt("gold", (x * (r - 0.5), y * (r - 0.5), -2.2), (x, y, 0), 0.42)
    parapet(p)
    arcade(p)
    underside(p)
    for k in range(8):
        with p.at((0, 0, 0), (0, 0, TAU * (k + 0.5) / 8)):
            pylon(p)
    for k in range(4):
        with p.at((0, 0, 0), (0, 0, TAU * k / 4)):
            shrine(p, k == 0)


def parapet(p):
    """Balusters with a double rail, at the height of a person."""
    r = ALTAR - 1.4
    for section in range(8):
        turns = [TAU * (section + 0.07 + 0.86 * k / 12) / 8 + TAU / 16 for k in range(13)]
        line = [(math.sin(a) * r, -math.cos(a) * r) for a in turns]
        for z, thick in ((1.9, 0.16), (3.3, 0.26)):
            p.tube("gold", [(x, y, z) for x, y in line], thick, 6)
        for k, (x, y) in enumerate(line):
            p.lathe("gold", (x, y, 1.0), [(0.34, 0), (0.18, 0.4), (0.26, 1.1), (0.14, 1.7), (0.28, 2.3)], segs=8)
            if k % 4 == 2:
                p.cone("gold", (x, y, 3.3), 0.34, 1.7, segs=6, smooth=False)


def arcade(p):
    """Pointed arches that hang below the rim like tracery."""
    r, bays = ALTAR - 0.7, 32
    half = math.pi / bays * r
    for k in range(bays):
        a = TAU * (k + 0.5) / bays
        with p.at((0, 0, 0), (0, 0, a)):
            for s in (-1, 1):
                steps = [(s * half * (1 - t ** 1.8), -7.0 + 3.0 * t) for t in (0, 0.25, 0.5, 0.75, 1.0)]
                p.tube("gold", [(x, -math.sqrt(r * r - x * x), z) for x, z in steps], 0.34, 6)
            p.torus_ring("gold", (0, -r, -4.9), 0.62, 0.15, segs=12, tube_segs=5, rot=(math.pi / 2, 0, 0))
            p.lathe("gold", (half, -math.sqrt(r * r - half * half), -7.0), [(0.5, 0.5), (0.55, 0), (0.24, -0.5), (0.32, -0.8), (0, -1.6)], segs=8, smooth=False)
            p.box("mask_steel", (0, -r + 1.6, -5.2), (half * 2.1, 0.5, 3.4))


def underside(p):
    """Dark funnel with gilded ribs that carries the levitation core."""
    profile = [(ALTAR - 1.8, -3.8), (ALTAR - 2.6, -6.6), (20.0, -8.6), (13.0, -10.2), (9.6, -11.4)]
    p.lathe("mask_steel", (0, 0, 0), [*profile, (0, -11.4)], segs=48, smooth=False)
    for k in range(16):
        a = TAU * k / 16
        c, s = math.cos(a), math.sin(a)
        p.tube("gold", [(c * (q + 0.1), s * (q + 0.1), z - 0.15) for q, z in profile], 0.42 if k % 2 == 0 else 0.26, 6)
    for radius, z in ((20.0, -8.7), (13.0, -10.3)):
        p.torus_ring("gold", (0, 0, z), radius, 0.4, segs=48, tube_segs=6)
    for k in range(8):
        a = TAU * (k + 0.5) / 8
        with p.at((math.cos(a) * 16.6, math.sin(a) * 16.6, -9.7), (0.24, 0, a + math.pi / 2)):
            p.box("black_iron", (0, 0, 0), (5.2, 4.0, 0.7), bevel=0.2)
            for x in (-1.7, 0, 1.7):
                p.box("soul", (x, 0, -0.32), (0.5, 2.6, 0.2), bevel=0.06)
    p.lathe("gold", (0, 0, 0), [(9.8, -10.8), (10.6, -11.2), (10.6, -12.4), (9.2, -13.0), (8.6, -12.6)], segs=40, smooth=False)


def pylon(p):
    """A turned drum on the rim with a domed finial above and a pendant below."""
    y = -ALTAR + 0.2
    p.lathe("gold", (0, y, 0), [(2.3, -5.2), (2.7, -4.8), (2.7, -4.0), (2.1, -3.6)], segs=20, smooth=False)
    p.lathe("mask_steel", (0, y, 0), [(2.0, -3.8), (2.0, 1.6)], segs=20, smooth=False)
    for z in (-2.9, -1.2, 0.5):
        p.torus_ring("gold", (0, y, z), 2.05, 0.2, segs=20, tube_segs=6)
    for k in range(8):
        a = TAU * k / 8
        p.beam("gold", (math.cos(a) * 2.05, y + math.sin(a) * 2.05, -3.8), (math.cos(a) * 2.05, y + math.sin(a) * 2.05, 1.6), 0.3, 0.3)
    p.lathe("gold", (0, y, 0), [(2.0, 1.4), (2.8, 1.7), (2.8, 2.5), (2.2, 2.8), (2.2, 3.6), (1.9, 4.6), (1.1, 5.4), (0.5, 5.7), (0.7, 6.3), (0.3, 6.8), (0, 8.4)], segs=20, smooth=False)
    p.lathe("gold", (0, y, 0), [(2.2, -5.0), (1.3, -5.9), (0.6, -6.4), (0.8, -7.0), (0, -8.8)], segs=16, smooth=False)


def shrine(p, front):
    """Gabled window of azure glass with a saint in its middle."""
    size = 1.25 if front else 0.95
    with p.at((0, -ALTAR - 0.9, -1.6 if front else -1.2), scale=size):
        p.box("gold", (0, 0.5, 0), (6.6, 1.8, 10.0), bevel=0.25)
        p.loft("gold", [[(-3.7, y, 4.9), (3.7, y, 4.9), (0, y, 8.6)] for y in (-0.5, 1.4)], smooth=False)
        p.box("window_azure", (0, -0.45, -0.4), (4.2, 0.3, 6.6), bevel=0.05)
        p.loft("window_azure", [[(-2.1, y, 2.8), (2.1, y, 2.8), (0.9, y, 4.3), (0, y, 4.7), (-0.9, y, 4.3)] for y in (-0.6, -0.3)], smooth=False)
        for s in (-1, 1):
            p.lathe("gold", (s * 2.9, -0.9, -4.6), [(0.75, 0), (0.75, 0.7), (0.42, 1.0), (0.42, 8.0), (0.75, 8.4), (0.75, 9.0), (0.3, 9.5), (0, 11.4)], segs=12, smooth=False)
            p.beam("gold", (s * 4.0, -0.7, 4.7), (0, -0.7, 9.0), 0.7, 1.2)
            p.beam("gold", (s * 1.0, -0.75, -3.6), (s * 1.0, -0.75, 3.6), 0.16, 0.2)
        for z in (-2.2, -0.4, 1.4):
            p.beam("gold", (-2.1, -0.75, z), (2.1, -0.75, z), 0.16, 0.2)
        p.lathe("gold", (0, -0.9, -3.4), [(0.85, 0), (0.62, 2.4), (0.5, 3.4), (0.72, 3.9), (0.3, 4.5), (0.42, 5.1), (0, 5.7)], segs=12)
        p.torus_ring("gold", (0, -0.75, 1.4), 0.9, 0.12, segs=18, tube_segs=5, rot=(math.pi / 2, 0, 0))
        p.box("gold", (0, -0.1, -5.2), (7.8, 2.8, 0.9), bevel=0.2)
        p.lathe("gold", (0, 0.4, -5.5), [(1.8, 0), (1.3, -1.0), (0.6, -1.6), (0.8, -2.2), (0, -4.0)], segs=12, smooth=False)
        p.cross("gold", (0, 0.2, 10.6), 3.4, 0.4)


def heart(p):
    """The levitation core: geared collar, glowing crystal and the cage around it; turns below the platform."""
    p.lathe("mask_steel", (0, 0, 0), [(0, 0), (8.4, 0), (8.0, -2.2), (5.6, -3.4), (0, -3.4)], segs=36, smooth=False)
    p.torus_ring("gold", (0, 0, -1.6), 8.5, 0.6, segs=40, tube_segs=8)
    p.torus_ring("soul", (0, 0, -2.9), 6.9, 0.36, segs=40, tube_segs=6)
    for k in range(24):
        a = TAU * k / 24
        p.box("gold", (math.cos(a) * 9.1, math.sin(a) * 9.1, -1.6), (0.9, 1.2, 1.2), rot=(0, 0, a), bevel=0.15)
    p.lathe("soul", (0, 0, 0), [(0, -3.2), (2.6, -3.6), (3.3, -6.0), (2.2, -9.4), (0, -13.4)], segs=8, smooth=False)
    for k in range(6):
        a = TAU * k / 6
        c, s = math.cos(a), math.sin(a)
        p.tube("gold", [(c * r, s * r, z) for r, z in ((6.0, -3.0), (5.4, -5.6), (4.4, -8.4), (2.6, -10.6))], [0.6, 0.5, 0.42, 0.14], 8)
    p.torus_ring("gold", (0, 0, -6.6), 5.1, 0.34, segs=32, tube_segs=6)


def robe(p):
    """Under-robe, mantle, plates and stole; the origin is the floor of the altar."""
    top = 47.0

    def gown(u, v):
        a = TAU * u
        rx, ry = lerp(ROBE, v)
        return (math.sin(a) * rx, -math.cos(a) * ry, top * (1 - v) + 0.9)

    gown = settle(gown, 150, 60, [(petticoat(gown, 1.0, 3.6, True), True)], closed=True, folds=5.0, held=0.02)
    p.sheet("cloth_royal", gown, 84, 30, 0.4, closed=True)
    for v in (0.9, 0.94):
        p.tube("gold", [Vector(gown(k / 160 % 1.0, v)) * 1.006 for k in range(161)], 0.2, 5)
    for k in range(17):
        p.ornament(gown, (k + 0.5) / 17, 0.8 if k % 2 == 0 else 0.7, 5.2 if k % 2 == 0 else 3.8, lift=0.2)
    for s in (-1, 1):
        for row, (z, reach, drop, half) in enumerate(((36.0, 9.6, 4.6, 0.36), (29.5, 11.6, 6.6, 0.36), (21.0, 14.2, 8.0, 0.36))):
            turn = s * (0.86 + 0.06 * row)
            p.plate("gold", "gold", z, z - drop, reach, reach + 1.6, half, turn, 0.5, 0.0, 7, 4, 0.7, 0.9, 0.92)
            for t in (-0.36, 0.36):
                p.plate("mask_steel", "gold", z - drop * 0.24, z - drop * 0.78, reach + 1.75, reach + 2.35, half * 0.24, turn + half * t * 1.2, 0.3, 0.0, 4, 3, 0.35, 0.4, 0.92)
            for low in (0.16, 0.84):
                line = [(math.sin(turn + half * t / 6) * (reach + 1.6 * low + 1.1), -math.cos(turn + half * t / 6) * (reach + 1.6 * low + 1.1) * 0.92, z - drop * low) for t in range(-5, 6)]
                p.tube("gold", line, 0.2, 5)
            for t in range(-4, 5):
                b = turn + half * t / 5
                p.bolt("gold", (math.sin(b) * (reach + 1.75), -math.cos(b) * (reach + 1.75) * 0.92, z - drop * 0.27), (math.sin(b), -math.cos(b), 0), 0.42)
            for t in (0.0,):
                b = turn + half * t
                p.beam("leather_black", (math.sin(b) * (reach + 0.9), -math.cos(b) * (reach + 0.9) * 0.92, z + 1.4), (math.sin(b) * (reach + 2.4), -math.cos(b) * (reach + 2.4) * 0.92, z - drop - 0.6), 0.9, 0.35)
            for k in (-1, 1):
                b = turn + k * half * 0.86
                p.box("gold", (math.sin(b) * (reach + 1.2), -math.cos(b) * (reach + 1.2) * 0.92, z - drop * 0.55), (1.3, 1.1, 1.6), rot=(0, 0, b), bevel=0.25)
        p.sheet("cloth_ivory", lambda u, v, s=s: ((s * (2.6 + 1.1 * v)) + (u - 0.5) * (2.6 + 0.8 * v), -lerp([(0, 6.4), (0.3, 8.6), (0.6, 11.8), (1, 15.4)], v) - 0.5, 45.5 - 32.0 * v - 2.6 * (1 - abs(2 * u - 1)) * v ** 6), 5, 14, -0.5, None, "gold", 0.55)
        p.cross("gold", (s * 3.7, -16.1, 17.4), 3.6, 0.5, (0.32, 0, 0))

    def apron(u, v):
        y = lerp([(0, 7.0), (0.3, 9.6), (0.6, 12.8), (1, 17.4)], v)
        return ((u - 0.5) * (5.6 + 4.4 * v), -y - 0.9 * (1 - (2 * u - 1) ** 2), 41 - 37.5 * v - 2.0 * (1 - abs(2 * u - 1)) * v ** 6)

    apron = drape(apron, 4, 0.5, start=0.18, phase=0.8)
    p.sheet("cloth_ivory", apron, 24, 16, -0.6, None, "gold", 0.8)
    p.sheet("cloth_ivory", lambda u, v: tuple(Vector(apron(0.12 + 0.76 * u, 0.74 + 0.235 * v)) + Vector((0, -0.35, 0))), 20, 5, -0.4, None, "gold", 0.55)
    p.cross("gold", (0, -14.7, 20.5), 14.4, 0.6, (0.38, 0, 0))
    p.cross("mask_steel", (0, -15.1, 20.6), 12.6, 0.9, (0.38, 0, 0))
    for s in (-1, 1):
        p.beam("gold", (s * 3.9, -16.2, 11.4), (0, -17.7, 6.2), 0.6, 0.6)
    p.sheet("mask_steel", lambda u, v: ((u - 0.5) * 8.4, -7.0 - 2.6 * v - 0.8 * (1 - (2 * u - 1) ** 2), 47 - 11 * v - 2.0 * (1 - abs(2 * u - 1)) * v ** 4), 8, 6, -0.6, None, "gold", 0.6)
    for z, w in ((44.5, 3.8), (41.6, 3.4), (38.8, 2.8)):
        p.beam("gold", (-w, -8.0 - (47 - z) * 0.24, z), (0, -9.4 - (47 - z) * 0.24, z - 1.0), 0.6, 0.5)
        p.beam("gold", (w, -8.0 - (47 - z) * 0.24, z), (0, -9.4 - (47 - z) * 0.24, z - 1.0), 0.6, 0.5)
    p.ornament(lambda u, v: tuple(Vector(apron(0.12 + 0.76 * u, 0.74 + 0.235 * v)) + Vector((0, -0.35, 0))), 0.5, 0.45, 5.6, 4.4)
    for t in (0.10, 0.17, 0.24):
        p.ornament(apron, 0.5, t, 2.2, 3.4)
    
    p.chain("gold", [(-5.2, -7.4, 48.6), (-3.4, -9.2, 45.0), (0, -10.4, 42.2), (3.4, -9.2, 45.0), (5.2, -7.4, 48.6)], 1.3, 0.24)

    harness(p)
    mantle_back(p)
    collar(p)
    halo_mount(p)


def mantle_back(p):
    """The wide outer mantle that falls behind and beside the robe and swings out at the hem."""

    def mantle(u, v):
        a = 0.95 + (TAU - 1.9) * u
        side = abs(math.sin(a)) ** 1.5
        rx = lerp([(0, 6.2), (0.14, 10.4), (0.4, 14.6), (0.7, 23.5), (1, 34.0)], v) * (0.84 + 0.16 * side)
        ry = lerp([(0, 5.0), (0.14, 7.6), (0.4, 11.0), (0.7, 15.5), (1, 20.5)], v)
        z = 50 - (43 - 11.0 * side) * v
        return (math.sin(a) * rx, -math.cos(a) * ry, z)

    mantle = settle(mantle, 150, 60, [(petticoat(mantle, 0.9, 4.2), False)], folds=6.5, held=0.03, holds=0.02, held_edges=0.25)
    p.sheet("cloth_ivory", mantle, 86, 32, 0.18, "cloth_royal", "gold", 0.9)
    for k in range(11):
        u = 0.045 + 0.91 * k / 10
        p.ornament(mantle, u, 0.79 if k % 2 == 0 else 0.7, 8.6 if k % 2 == 0 else 6.4)
        p.ornament(mantle, u, 0.42 if k % 2 == 0 else 0.36, 4.6)
    for v in (0.2, 0.225):
        p.trace("gold", mantle, [(0.02 + 0.96 * k / 40, v) for k in range(41)], 0.2)


def harness(p):
    """Girdle and hip plates of dark steel that hold tabard and panels."""
    p.lathe("mask_steel", (0, 0, 0), [(7.6, 40.4), (8.6, 40.0), (8.9, 37.6), (8.2, 37.0)], segs=40, smooth=False)
    for z in (40.3, 37.3):
        p.torus_ring("gold", (0, 0, z), 8.7, 0.36, segs=48, tube_segs=6)
    for k in range(28):
        a = TAU * k / 28
        p.bolt("gold", (math.sin(a) * 8.9, -math.cos(a) * 8.9, 38.8), (math.sin(a), -math.cos(a), 0), 0.55)
    p.box("gold", (0, -9.8, 38.8), (5.0, 1.4, 4.0), bevel=0.35)
    p.box("mask_steel", (0, -10.5, 38.8), (3.6, 0.5, 2.7), bevel=0.2)
    p.cross("gold", (0, -10.9, 38.7), 2.7, 0.3)


def halo_mount(p):
    """Hinged bracket from the back plate up to the hub of the sunburst."""
    for s in (-1, 1):
        p.box("gold", (s * 2.4, 8.4, 50.5), (1.3, 1.8, 9.0), bevel=0.3)
        p.beam("bronze", (s * 2.4, 8.4, 54.6), (s * 1.1, 8.8, 59.0), 1.1, 1.3)
    p.box("mask_steel", (0, 8.6, 49.0), (4.4, 1.6, 5.0), bevel=0.3)
    p.axle("mask_steel", (0, 8.5, 54.6), 1.4, 6.0)
    p.axle("mask_steel", (0, 8.8, 59.0), 1.1, 4.2)
    p.beam("gold", (0, 8.8, 58.6), (0, 8.8, 64.2), 1.8, 1.4)
    p.cyl("gold", (0, 9.4, 63.5), 1.9, 1.9, 2.4, segs=20, rot=(math.pi / 2, 0, 0))


def collar(p):
    def cape(u, v):
        a = 1.0 + (TAU - 2.0) * u
        return (math.sin(a) * (6.2 + 8.6 * v ** 0.8), -math.cos(a) * (5.4 + 6.4 * v ** 0.8), 52.8 - 9.6 * v)

    cape = settle(cape, 110, 26, [(petticoat(cape, 0.4, 1.4), False)], folds=2.2, held=0.12, held_edges=0.4, frames=35)
    p.sheet("cloth_ivory", cape, 62, 14, 0.5, "cloth_royal", "gold", 0.8)
    for k in range(9):
        p.ornament(cape, 0.06 + 0.88 * k / 8, 0.56, 4.0)
    for turn in (-0.62, 0.62):
        p.plate("cloth_royal", "gold", 53.2, 47.4, 5.0, 9.4, 0.7, turn, 0.6, 1.8, 9, 6, 0.8, 0.8, 0.9)
    p.plate("cloth_royal", "gold", 54.0, 46.0, 5.2, 12.2, 1.55, math.pi, 0.8, 0.0, 18, 5, 0.8, 0.8, 0.8)
    for s in (-1, 1):
        p.plate("cloth_ivory", "gold", 52.4, 43.6, 6.4, 14.6, 0.75, s * 1.35, 1.8, 2.4, 9, 6, 0.9, 0.9, 0.86)
        with p.at((s * 6.2, -8.4, 49.4), (0.5, 0, s * 0.55)):
            p.torus_ring("gold", (0, 0, 0), 1.9, 0.42, segs=20, tube_segs=6, rot=(math.pi / 2, 0, 0))
            p.cyl("bronze", (0, 0.3, 0), 1.8, 1.8, 0.7, segs=18, rot=(math.pi / 2, 0, 0))
            p.cross("gold", (0, -0.5, 0), 2.6, 0.4)
    p.plate("mask_steel", "gold", 50.6, 46.6, 6.2, 8.4, 1.2, 0, 0.5, 2.6, 12, 3, 0.6, 0.8, 0.95)
    gem = [(0, 53.4), (2.5, 51.2), (2.1, 48.4), (0, 45.8), (-2.1, 48.4), (-2.5, 51.2)]
    p.loft("gem_violet", [[(x * k, y, 49.6 + (z - 49.6) * k) for x, z in gem] for k, y in ((1.0, -8.4), (0.98, -9.2), (0.5, -10.5))], smooth=False)
    p.tube("gold", [(x * 1.1, -9.1, 49.6 + (z - 49.6) * 1.1) for x, z in [*gem, gem[0]]], 0.34, 6)
    p.torus_ring("gold", (0, -10.5, 43.4), 1.9, 0.42, segs=24, tube_segs=6, rot=(math.pi / 2, 0, 0))
    p.cyl("mask_steel", (0, -10.0, 43.4), 1.7, 1.7, 0.5, segs=20, rot=(math.pi / 2, 0, 0))
    p.cross("gold", (0, -10.8, 43.4), 2.6, 0.35)


def head(p):
    """Blackened mask with a gilded cross deep inside an ivory cowl; the origin is the neck."""
    p.tube("leather_black", [(0, 0.4, -2.5), (0, 0, 2.4)], [2.4, 2.2], 18)
    for z in (-1.8, -1.0, -0.2, 0.6):
        p.torus_ring("mask_steel", (0, 0.1, z), 2.35, 0.27, segs=28)

    def mask(a, z, out=0.0):
        wide = lerp([(-2.0, 0.9), (-0.6, 1.7), (1.2, 2.45), (3.6, 3.0), (6.2, 3.3), (9.0, 3.1), (11.4, 2.3), (13.0, 1.0)], z)
        deep = lerp([(-2.0, 3.5), (-0.6, 4.1), (1.2, 4.6), (3.6, 4.9), (6.2, 5.05), (9.0, 4.9), (11.4, 4.0), (13.0, 2.2)], z)
        keel = 0.3 * max(0.0, 1 - abs(a) / 0.4)
        x, y = math.sin(a) * (wide + out), -math.cos(a) * (deep + out) - keel
        share = (z + 2.0) / 15.0
        real = max(0.0, face_reach(a, share, relief=1.7) * 15.0 * 0.72 + out) if abs(a) < 1.7 and share < 0.86 else 0.0
        part = FACE_SHARE * min(1.0, max(0.0, (1.7 - abs(a)) / 0.5)) * min(1.0, max(0.0, (0.86 - share) / 0.2)) if real else 0.0
        return (x + (math.sin(a) * real - x) * part, y + (-math.cos(a) * real - y) * part, z)

    radius = 3.6
    p.sheet("eye_dark", lambda u, v: mask((u - 0.5) * TAU, 12.8 - 14.6 * v, -0.25), 24, 14, -0.2, closed=False)
    p.halves("mask_steel", mask, radius, [(0.03, 12.6), (0.85, 11.8), (1.35, 9.2), (1.4, 6.7), (0.62, 6.35), (0.16, 6.0), (0.03, 5.5)], 0.32, step=0.3, bevel=0.14)
    p.halves("mask_steel", mask, radius, [(0.03, 5.3), (0.17, 5.78), (0.62, 6.05), (1.4, 6.4), (1.42, 3.4), (1.05, 1.9), (0.52, 2.6), (0.03, 2.2)], 0.24, step=0.3, bevel=0.12)
    p.halves("mask_steel", mask, radius, [(0.03, 2.0), (0.52, 2.42), (1.05, 1.72), (1.35, 2.9), (1.2, 0.2), (0.7, -1.2), (0.03, -1.9)], 0.16, step=0.3, bevel=0.1)
    p.halves("eye_dark", mask, radius, [(0.30, 5.98), (0.72, 6.22), (1.02, 6.34), (0.98, 6.20), (0.70, 5.98), (0.36, 5.78)], 0.1, lift=0.2, step=0.2, bevel=0.03)
    for s in (-1, 1):
        for line, r in (([(0.10, 6.35), (0.62, 6.72), (1.38, 7.05)], 0.085), ([(0.52, 2.78), (1.05, 2.1), (1.4, 3.5)], 0.075), ([(0.06, -1.5), (0.72, -0.85), (1.15, 0.4), (1.3, 2.4)], 0.085), ([(0.14, 4.9), (0.42, 4.1), (0.36, 3.2), (0.10, 2.7)], 0.06),
                        ([(0.30, 8.0), (0.62, 8.4), (0.70, 9.2), (0.46, 9.5), (0.38, 9.0)], 0.07), ([(0.28, 7.6), (0.80, 7.7), (1.08, 8.3), (0.98, 8.9)], 0.06), ([(0.24, 10.2), (0.46, 10.8), (0.34, 11.6)], 0.06)):
            fine = [(a0 + (a1 - a0) * k / 6, z0 + (z1 - z0) * k / 6) for (a0, z0), (a1, z1) in zip(line, line[1:]) for k in range(6)] + [line[-1]]
            p.tube("gold", [mask(s * a, z, 0.34) for a, z in fine], r, 6)
        for a, z in ((1.2, 9.6), (1.28, 7.6), (1.25, 5.4), (1.25, 3.7), (0.95, 0.4)):
            p.bolt("gold", mask(s * a, z, 0.3), (math.sin(s * a), -math.cos(a), 0), 0.26)
    p.cutout("gold", mask, radius, [(-0.07, 7.0), (0, 6.3), (0.07, 7.0), (0.07, 9.3), (0.40, 9.22), (0.47, 9.55), (0.40, 9.88), (0.07, 9.8), (0.09, 11.2), (0, 11.7), (-0.09, 11.2), (-0.07, 9.8), (-0.40, 9.88), (-0.47, 9.55), (-0.40, 9.22), (-0.07, 9.3)], 0.3, lift=0.34, step=0.25, bevel=0.1)
    p.tube("gold", [mask(0, z, 0.36) for z in (6.2, 5.0, 3.6, 2.2, 0.6, -0.8, -1.7)], [0.09, 0.13, 0.1, 0.16, 0.1, 0.1, 0.04], 6)
    p.lathe("gem_violet", mask(0, 9.55, 0.75), [(0, 0.32), (0.26, 0), (0, -0.32)], segs=8)

    def cowl(u, v):
        z = lerp([(0, 15.6), (0.12, 13.4), (0.3, 10.6), (0.55, 5.6), (0.78, 0.8), (1, -4.6)], v)
        r = lerp([(0, 0.35), (0.12, 2.5), (0.3, 4.6), (0.55, 5.4), (0.78, 5.9), (1, 9.6)], v)
        gap = lerp([(0, 0.02), (0.12, 0.42), (0.3, 0.72), (0.55, 0.82), (0.78, 0.74), (1, 0.42)], v)
        a = gap + (TAU - 2 * gap) * u
        fold = 1 + 0.02 * math.sin(v * 9 + a * 2)
        forward = -1.9 * max(0.0, math.cos(a)) * max(0.0, 1 - abs(v - 0.2) * 2.4)
        return (math.sin(a) * r * fold, -math.cos(a) * r * fold * (1.06 if math.cos(a) < 0 else 0.98) + forward, z - 1.2 * max(0.0, -math.cos(a)) * v ** 3)

    cowl = drape(cowl, 11, 0.9, start=0.42, phase=0.5)
    p.sheet("cloth_ivory", cowl, 72, 22, 0.45, "cloth_royal", "gold", 0.7, held=0.8)
    for u in (0.045, 0.955):
        for v, high in ((0.3, 1.7), (0.42, 1.9), (0.54, 1.9), (0.66, 1.9), (0.78, 1.9)):
            p.ornament(cowl, u, v, high, 1.2, lift=0.2)
        p.trace("gold", cowl, [(abs((0 if u < 0.5 else 1) - 0.09), 0.16 + 0.8 * k / 16) for k in range(17)], 0.13, lift=0.2)
    for u in (0.22, 0.78):
        p.ornament(cowl, u, 0.5, 5.4, lift=0.2)
    p.ornament(cowl, 0.5, 0.55, 7.4, lift=0.2)


def halo(p):
    """The gilded sunburst: two studded rings, thin spokes, sharp rays and the long central spear."""
    rot = (math.pi / 2, 0, 0)
    for radius, thick in ((12.6, 0.52), (11.2, 0.24), (7.4, 0.26), (3.0, 0.4)):
        p.torus_ring("sun_gold", (0, 0, 0), radius, thick, segs=72, tube_segs=8, rot=rot)
    for k in range(24):
        a = TAU * (k + 0.5) / 24
        c, s = math.cos(a), math.sin(a)
        p.tube("sun_gold", [(c * 3.0, 0, s * 3.0), (c * 11.4, 0, s * 11.4)], 0.13, 6)
        p.bolt("gold", (c * 12.6, -0.5, s * 12.6), (0, -1, 0), 0.5)
    for k in range(48):
        a = TAU * k / 48
        p.beam("sun_gold", (math.cos(a) * 11.2, 0, math.sin(a) * 11.2), (math.cos(a) * 12.4, 0, math.sin(a) * 12.4), 0.2, 0.3)
    for k in range(16):
        ray(p, TAU * k / 16, 12.7, 20.0 if k % 4 == 0 else 17.6 if k % 2 == 0 else 16.0, 0.8 if k % 2 == 0 else 0.6)
    for turn, start, tip in ((math.pi / 2, 1.0, 25.0), (-math.pi / 2, 1.0, 17.0)):
        ray(p, turn, start, tip, 0.95)
    for z in (12.6, 7.4, -7.4, -12.6):
        p.lathe("gold", (0, 0, z), [(0, 1.3), (0.9, 0.8), (1.3, 0), (0.9, -0.8), (0, -1.3)], segs=8, smooth=False)
    p.beam("sun_gold", (-4.6, -0.4, -9.8), (4.6, -0.4, -9.8), 0.9, 0.7)
    for s in (-1, 1):
        p.lathe("gold", (s * 4.8, -0.4, -9.8), [(0, 0.8), (0.75, 0), (0, -0.8)], segs=8, smooth=False)
    p.cyl("gold", (0, 0.5, 0), 2.6, 2.6, 1.2, segs=28, rot=rot)


def ray(p, a, start, tip, wide):
    """A four-sided spike that leaves the wheel outwards."""
    c, s = math.cos(a), math.sin(a)

    def cut(reach, w):
        return [(c * reach - s * x, y, s * reach + c * x) for x, y in ((-w, 0), (0, -w * 0.62), (w, 0), (0, w * 0.62))]

    p.loft("sun_gold", [cut(start, wide), cut(start + (tip - start) * 0.18, wide * 0.62), cut(tip, 0.03)], smooth=False)


def sleeve(p, s, elbow, wrist, drop):
    """Wide hanging sleeve from the shoulder at the origin to the wrist."""
    e, w = Vector(elbow), Vector(wrist)

    def cloth(u, v):
        t = v * (1 + OPENING)
        axis = e * t if t < 1 else e + (w - e) * (t - 1)
        a = TAU * u
        d = (w * 0.5 + e * 0.5).normalized()
        x = d.cross(Vector((0, 0, 1))).normalized()
        z = x.cross(d)
        r = lerp([(0, 4.6), (0.4, 4.4), (0.8, 4.6), (1, 5.0)], v)
        hang = max(0.0, -math.cos(a)) ** 1.3 * 0.66 * drop * v ** 1.6
        q = axis + x * math.sin(a) * r * (1 - 0.35 * v * max(0.0, -math.cos(a))) + z * math.cos(a) * r
        return tuple(q + Vector((0, 0, -hang)))

    def arm(u, v):
        t = 0.24 + 1.76 * v
        axis, d = (e * t, e) if t < 1 else (e + (w - e) * (t - 1), w - e)
        x = d.cross(Vector((0, 0, 1))).normalized()
        return tuple(axis + (x * math.sin(TAU * u) + x.cross(d.normalized()) * math.cos(TAU * u)) * 2.6)

    cloth = settle(cloth, 72, 54, [(petticoat(cloth, 0.5, 1.6, True), True), (arm, True)], closed=True, folds=2.4, held=0.05, holds=0.03, frames=35, grips=lambda u, v: 0.5 * max(0.0, math.cos(TAU * u)))
    p.sheet("cloth_ivory", cloth, 46, 30, -0.1, "cloth_royal", "gold", 0.9, closed=True, edges="b")
    middle = (e.x * 0.9, e.y * 0.9)
    turned = lambda u, v: cloth(0.5 + (0.5 - v) * 0.8, 0.5 + (u - 0.5) * 0.9)
    for u, v, high in ((0.62, 0.66, 10.0), (0.30, 0.62, 6.0), (0.62, 0.34, -10.0), (0.30, 0.38, -6.0)):
        p.ornament(turned, u, v, high, centre=middle, radius=0.26)
    d = (w - e).normalized()
    p.tube("glove_plum", [e * 0.4, e, w - d * 2.4, w - d * 0.9, w + d * 0.3], [2.6, 2.5, 1.9, 1.55, 1.2], 20)
    with p.along(e, w):
        with p.at((0, 0, (w - e).length - 1.0), scale=0.72):
            wrist_joint(p, 0.0)


def wrist_joint(p, z):
    """Open bearing between two engraved bracelets."""
    p.lathe("gold", (0, 0, z - 3.6), [(2.0, -1.3), (2.8, -1.4), (3.0, 0.6), (2.7, 1.1), (1.8, 1.0)], segs=24, smooth=False)
    p.lathe("mask_steel", (0, 0, z - 1.8), [(1.8, -0.9), (2.3, -0.7), (2.3, 0.7), (1.8, 0.9)], segs=24, smooth=False)
    p.lathe("gold", (0, 0, z), [(1.8, -1.0), (2.7, -1.1), (3.0, 0.2), (2.5, 1.5), (1.6, 1.6)], segs=24, smooth=False)
    for k in range(10):
        a = TAU * k / 10
        c, s = math.cos(a), math.sin(a)
        p.tube("steel", [(c * 2.35, s * 2.35, z - 2.7), (c * 2.35, s * 2.35, z - 0.9)], 0.2, 6)
        p.bolt("mask_steel", (c * 2.98, s * 2.98, z - 3.2), (c, s, 0), 0.5)


def arm_blessing(p):
    """The right arm, held out with an open palm."""
    elbow, wrist = (-9.5, -4.5, -5.5), (-19.5, -8.5, 1.5)
    sleeve(p, -1, elbow, wrist, 22.0)
    with p.at(wrist, (0.0, 1.95, 0.35)):
        p.sculpted_hand("glove_plum", 10.0, [0.10, 0.16, 0.2, 0.3], 0.1, 0.05, rings="gold")


def arm_staff(p):
    """The left arm with the staff of the soul lantern."""
    elbow = (7.5, -2.5, -7.5)
    x, y = 16.0, -9.6
    size, reach = 9.5, (0.8, -0.6)
    sleeve(p, 1, elbow, p.grip_wrist((x, y, 0), reach, size, 1), 19.0)
    with p.gripping((x, y, 0), reach, size, 1):
        p.sculpted_hand("glove_plum", size, 1.0, 0.0, 0.9, rings="gold")
    low = -49.0
    p.lathe("gold", (x, y, 0), [(0, low), (1.9, low + 0.2), (1.9, low + 2.6), (1.3, low + 3.0), (1.3, low + 5.0), (1.8, low + 5.6), (1.8, low + 6.6), (0.95, low + 7.4), (0.95, -16), (1.5, -15.6), (1.5, -14.4), (0.95, -14)], segs=14, smooth=False)
    for foot, high in ((-14.2, 5.4), (-33.0, 9.0)):
        p.cyl("enamel_violet", (x, y, foot), 1.15, 1.15, high, segs=16)
        for start in (0.0, math.pi):
            p.tube("gold", [(x + math.cos(start + k * 0.45) * 1.2, y + math.sin(start + k * 0.45) * 1.2, foot + high * k / 24) for k in range(25)], 0.13, 5)
        for z in (foot, foot + high):
            p.lathe("gold", (x, y, z), [(0.9, -0.7), (1.7, -0.5), (1.7, 0.5), (0.9, 0.7)], segs=16, smooth=False)
    p.lathe("gold", (x, y, 0), [(0.95, -9), (1.5, -8.6), (1.5, -7.4), (0.9, -7), (0.9, 9), (1.6, 9.6), (1.6, 11), (1.1, 11.6), (2.0, 12.6), (3.4, 13.4), (3.4, 14.4), (0, 14.4)], segs=16, smooth=False)
    p.lathe("soul", (x, y, 0), [(0, 14.4), (2.9, 14.4), (2.7, 22), (0, 22)], segs=8, smooth=False)
    for k in range(8):
        a = TAU * k / 8
        c, s = math.cos(a), math.sin(a)
        p.beam("gold", (x + c * 3.2, y + s * 3.2, 14), (x + c * 3.0, y + s * 3.0, 22), 0.55, 0.55)
        if k % 2 == 0:
            p.curve("gold", [(x + c * 2.6, y + s * 2.6, 25.4), (x + c * 5.4, y + s * 5.4, 26.6), (x + c * 6.6, y + s * 6.6, 23.6), (x + c * 5.6, y + s * 5.6, 21.6)], [0.5, 0.5, 0.42, 0.2], 6)
            p.chain("gold", [(x + c * 6.4, y + s * 6.4, 23.2), (x + c * 6.4, y + s * 6.4, 17.6)], 1.2, 0.2)
            p.lathe("gold", (x + c * 6.4, y + s * 6.4, 16.8), [(0, 1.0), (0.6, 0), (0, -2.0)], segs=6, smooth=False)
    p.lathe("gold", (x, y, 0), [(3.0, 21.6), (4.1, 22), (4.1, 23), (3.4, 23.6), (3.0, 25.4), (1.7, 27), (0.8, 27.6), (1.1, 28.4), (0.5, 29), (0, 29)], segs=16, smooth=False)
    p.cross("gold", (x, y, 32.0), 6.2, 0.8)


def altar_lantern(p):
    """Hangs from an iron arm at the rim of the altar."""
    p.chain("gold", [(0, 0, 0), (0, 0, -3.4)], 1.5, 0.28)
    with p.at((0, 0, -3.2)):
        p.lantern("soul", 11.5)


build({"archon_altar": altar, "archon_heart": heart, "archon_robe": robe, "archon_head": head, "archon_halo": halo, "archon_arm_open": arm_blessing, "archon_arm_staff": arm_staff,
       "archon_lantern": altar_lantern})
