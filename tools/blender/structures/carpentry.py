"""Joinery for the destructible buildings: boarded walls, framed windows, plank doors, rubble plinths and thatch.

A `Frame` is a tilted box of space; everything placed in it leans with its wall."""

import math

import foliage_kit as fk
from mathutils import Euler, Matrix, Vector

BOARD_SHARES = (1.0, 0.8, 1.15, 0.9, 1.05, 0.75, 1.1)
PROUD = (0.0, 0.018, 0.006, 0.026, 0.010, 0.022)


class Frame:
    def __init__(self, piece, origin, rot=(0.0, 0.0, 0.0)):
        self.piece = piece
        self.matrix = Matrix.Translation(origin) @ Euler(rot, "XYZ").to_matrix().to_4x4()

    def put(self, mat, at, size, rot=(0.0, 0.0, 0.0), chamfer=0.0):
        self.piece.block(mat, self.matrix @ Matrix.Translation(at) @ Euler(rot, "XYZ").to_matrix().to_4x4(), size, chamfer, 1)

    def at(self, x, y, z):
        return tuple(self.matrix @ Vector((x, y, z)))

    def facing(self, side, half_x, half_y):
        """The frame of one wall: 0 front, 1 right, 2 back, 3 left; its -Y looks outwards, origin on the wall."""
        wall = Frame(self.piece, (0, 0, 0))
        turn = side * math.pi / 2
        reach = half_y if side % 2 == 0 else half_x
        wall.matrix = self.matrix @ Euler((0, 0, turn), "XYZ").to_matrix().to_4x4() @ Matrix.Translation((0, -reach, 0))
        return wall


def boards(wall, width, height, mats, step=0.26, gaps=(), upright=True):
    """Boards of uneven width over a wall; `gaps` are the numbers of the missing ones."""
    span, rise = (width, height) if upright else (height, width)
    count = max(3, round(span / step))
    shares = [BOARD_SHARES[k % len(BOARD_SHARES)] for k in range(count)]
    unit, at = span / sum(shares), -span / 2
    for k, share in enumerate(shares):
        wide = unit * share
        middle = at + wide / 2
        at += wide
        if k in gaps:
            continue
        mat, thick = mats[k % len(mats)], 0.05 + PROUD[k % len(PROUD)]
        short = rise - 0.05 * (k % 3 == 1)
        if upright:
            wall.put(mat, (middle, -thick / 2, height / 2), (wide - 0.014, thick, short))
        else:
            wall.put(mat, (0, -thick / 2, middle + height / 2), (short, thick, wide - 0.014))


def corrugated(wall, width, height, mat, waves=None):
    """A sheet of corrugated iron standing against the wall."""
    count = waves or max(4, round(width / 0.17))
    bm = wall.piece._bm(mat)
    rows = []
    for k in range(count * 4 + 1):
        x = -width / 2 + width * k / (count * 4)
        y = -0.045 - 0.028 * math.sin(k * math.pi / 2)
        rows.append([bm.verts.new(wall.at(x, y + back, z)) for back, z in ((0, 0), (0, height), (0.02, height), (0.02, 0))])
    for a, b in zip(rows[:-1], rows[1:]):
        for k in range(4):
            bm.faces.new((a[k], b[k], b[(k + 1) % 4], a[(k + 1) % 4]))
    bm.faces.new(rows[0])
    bm.faces.new(rows[-1][::-1])


def window(wall, x, z, w, h, lit=True, frame="timber", shutters=None, sill="timber", bars=(2, 2), pane=None, boarded=False):
    wall.put(pane or ("amber_window" if lit else "glass_dark"), (x, -0.02, z), (w, 0.03, h))
    bar = 0.075
    for side in (-1, 1):
        wall.put(frame, (x + side * (w + bar) / 2, -0.05, z), (bar, 0.13, h + 2 * bar))
        wall.put(frame, (x, -0.05, z + side * (h + bar) / 2), (w, 0.13, bar))
    for k in range(1, bars[0]):
        wall.put(frame, (x - w / 2 + w * k / bars[0], -0.045, z), (0.035, 0.05, h))
    for k in range(1, bars[1]):
        wall.put(frame, (x, -0.045, z - h / 2 + h * k / bars[1]), (w, 0.05, 0.035))
    wall.put(sill, (x, -0.11, z - h / 2 - bar - 0.02), (w + 0.34, 0.24, 0.06))
    if shutters:
        for side in (-1, 1):
            middle = x + side * (w * 0.75 + bar + 0.02)
            for k in range(3):
                wall.put(shutters, (middle + (k - 1) * w / 6, -0.045, z), (w / 6 - 0.01, 0.045, h + 0.08))
            for up in (-1, 1):
                wall.put(shutters, (middle, -0.08, z + up * h * 0.30), (w / 2 - 0.03, 0.03, 0.08))
                wall.put("iron", (middle - side * w * 0.10, -0.098, z + up * h * 0.30), (w * 0.28, 0.012, 0.03))
    if boarded:
        for k, turn in enumerate((0.16, -0.10, 0.22)):
            wall.put("planks", (x, -0.14 - 0.02 * k, z + (k - 1) * h * 0.30), (w + 0.36, 0.035, 0.15), rot=(0, turn, 0))


def door(wall, x, w, h, leaf="planks_dark", frame="timber", ajar=0.0):
    for side in (-1, 1):
        wall.put(frame, (x + side * (w / 2 + 0.06), -0.06, h / 2), (0.13, 0.18, h))
    wall.put(frame, (x, -0.08, h + 0.08), (w + 0.42, 0.24, 0.17))
    wall.put("iron", (x, 0.0, h / 2), (w, 0.02, h))
    hinge = Frame(wall.piece, (0, 0, 0))
    hinge.matrix = wall.matrix @ Matrix.Translation((x - w / 2, -0.05, 0)) @ Euler((0, 0, -ajar), "XYZ").to_matrix().to_4x4()
    for k in range(4):
        hinge.put(leaf, (w * (k + 0.5) / 4, 0, h / 2), (w / 4 - 0.012, 0.055, h - 0.03))
    for z in (h * 0.2, h * 0.8):
        hinge.put(leaf, (w / 2, -0.04, z), (w - 0.06, 0.035, 0.13))
        hinge.put("iron", (w * 0.38, -0.064, z), (w * 0.70, 0.014, 0.045))
    wall.piece.lump("brass", hinge.at(w * 0.86, -0.07, h * 0.48), (0.07, 0.07, 0.07), detail=1)


def plinth(piece, half_x, half_y, height, mat="rock", dark="rock_dark", step=0.62, skip=()):
    """A course of field stones set around a footprint."""
    number = 0
    for side in range(4):
        wall = Frame(piece, (0, 0, 0)).facing(side, half_x, half_y)
        length = 2 * (half_x if side % 2 == 0 else half_y)
        count = round(length / step)
        for k in range(count):
            number += 1
            if number in skip:
                continue
            share = BOARD_SHARES[number % 7]
            wide = length / count
            wall.put(dark if number % 4 == 0 else mat, (-length / 2 + wide * (k + 0.5), 0.10, height * 0.47 * (0.92 + 0.10 * share)),
                     (wide * (0.90 + 0.10 * share), 0.42 + 0.05 * (number % 3), height * (0.86 + 0.12 * share)), rot=(0.03 * math.sin(number), 0.05 * math.cos(number * 2), 0.04 * math.sin(number * 3)), chamfer=0.06)


def thatch(piece, low_a, low_b, high_a, high_b, courses=5, thick=0.26, fringe=26):
    """Straw laid in overlapping courses between an eave (a to b) and a ridge, with a ragged lower edge on each."""
    low_a, low_b, high_a, high_b = (Vector(v) for v in (low_a, low_b, high_a, high_b))
    normal = (low_b - low_a).cross(high_a - low_a).normalized()
    if normal.z < 0:
        normal.negate()
    bm = piece._bm("straw")
    for course in range(courses):
        u, v = course / courses, min(1.0, (course + 1.35) / courses)
        under = 0.04 * course / courses
        bottom, top = [], []
        for k in range(fringe + 1):
            t = k / fringe
            jag = 0.05 * math.sin(k * 2.4 + course) + 0.035 * math.sin(k * 5.1 + course * 2)
            foot, head = low_a.lerp(low_b, t), high_a.lerp(high_b, t)
            for edge, share, lift in ((bottom, u + jag * 0.5, thick + 0.02 * math.sin(k * 1.9 + course)), (top, v, thick * 0.72)):
                spot = foot.lerp(head, max(-0.05, min(1.0, share)))
                edge.append((bm.verts.new(spot + normal * (lift + under)), bm.verts.new(spot + normal * under * 0.5)))
        for k in range(fringe):
            a, b, c, d = bottom[k], bottom[k + 1], top[k + 1], top[k]
            for ring in ((a[0], b[0], c[0], d[0]), (a[1], d[1], c[1], b[1]), (a[1], b[1], b[0], a[0]), (d[1], d[0], c[0], c[1])):
                bm.faces.new(ring)
        for edge in (0, fringe):
            ring = (bottom[edge][1], bottom[edge][0], top[edge][0], top[edge][1])
            bm.faces.new(ring if edge == 0 else ring[::-1])


def tufts(piece, start, end, count, size=0.34, down=(0.0, 0.0, -1.0), mat="straw"):
    """Loose straw along a line."""
    start, end = Vector(start), Vector(end)
    for k in range(count):
        at = start.lerp(end, (k + 0.5) / count)
        way = Vector(down) + Vector((0.5 * math.sin(k * 2.7), 0.5 * math.cos(k * 1.9), 0.25 * math.sin(k)))
        fk.blade(piece, mat, at, way, (math.cos(k), math.sin(k), 0.5), size * (0.8 + 0.2 * math.sin(k * 3.3)), 0.16)
