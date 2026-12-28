"""Destructible buildings of the Aussenbezirk: farmhouse, field bridge, wind pump, harvest engine."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sector_kit import build  # noqa: E402
from carpentry import Frame, door, plinth, thatch, tufts, window  # noqa: E402
import foliage_kit as fk  # noqa: E402


def farmhouse(p):
    """Half-timbered cottage on field stones under layered thatch."""
    house = Frame(p, (0, 0, 0.6))
    p.box("rock_dark", (0, 0, 0.27), (6.2, 4.6, 0.54))
    plinth(p, 3.2, 2.4, 0.62, skip=(3, 9, 17, 26) if p.variant == "destroyed" else ())
    p.box("planks_dark", (0, 0, 0.585), (5.7, 4.1, 0.05))
    p.box("rock", (0.75, -2.72, 0.17), (1.5, 0.55, 0.34), bevel=0.05)

    def stack(top, lean=0.0):
        z, k = 0.6, 0
        while z < top:
            tall = 0.34 + 0.05 * (k % 3)
            p.box("rock" if k % 3 else "rock_dark", (1.7 + lean * (z - 0.6), 0.8, z + tall / 2), (1.0 - 0.05 * (k % 2) - 0.02 * k, 0.96 - 0.05 * ((k + 1) % 2) - 0.02 * k, tall - 0.02), rot=(0, 0, 0.05 * math.sin(k * 2)), bevel=0.05)
            z, k = z + tall, k + 1
        return z

    def studs(side, spots, height, rail=True):
        wall = house.facing(side, 2.9, 2.1)
        for x in spots:
            wall.put("timber", (x, -0.03, height / 2), (0.21, 0.20, height), chamfer=0.02)
        if rail:
            long = 5.9 if side % 2 == 0 else 4.3
            wall.put("timber", (0, -0.04, 0.10), (long, 0.22, 0.20), chamfer=0.02)
            wall.put("timber", (0, -0.04, height - 0.06), (long, 0.22, 0.22), chamfer=0.02)
        return wall

    if p.variant == "destroyed":
        for x, h in ((-2.85, 2.1), (-1.6, 1.3), (2.85, 1.0)):
            p.box("timber", (x, 2.05, 0.6 + h / 2), (0.21, 0.21, h), rot=(0.05, 0.04, 0))
        for x, y, w, d, h in ((-2.72, 0.9, 0.30, 2.5, 1.55), (-2.2, 2.0, 1.1, 0.26, 1.15), (1.9, 2.0, 1.7, 0.26, 0.7), (-2.72, -1.4, 0.30, 0.9, 0.6)):
            p.box("plaster_cream", (x, y, 0.6 + h / 2), (w, d, h), rot=(0, 0.03, 0), bevel=0.05)
            p.box("brick_red", (x, y, 0.62 + h), (w * 0.7, d * 0.7, 0.16), rot=(0, 0.05, 0.04), bevel=0.04)
        stack(2.5, 0.04)
        thatch(p, (-2.4, -1.9, 0.6), (1.0, -2.3, 0.6), (-2.0, 0.5, 1.4), (1.6, 0.3, 1.5), courses=4)
        tufts(p, (-3.0, -2.3, 0.35), (2.6, -2.6, 0.25), 26, 0.55, (0.4, -0.7, -0.1))
        for x, y, turn, lift in ((-1.2, 1.2, 1.8, 0.7), (0.6, -0.9, 1.0, 0.9), (2.5, -1.5, 0.8, 0.5), (-0.2, 0.9, -0.5, 1.1)):
            p.box("timber", (x, y, 0.7 + lift * 0.6), (2.9, 0.20, 0.20), rot=(0.1, 0.30, turn))
        door(Frame(p, (0.9, -2.3, 0.75), (1.35, 0.1, 0.4)), 0.0, 0.95, 1.9)
        p.box("iron", (0.9, 1.0, 1.1), (0.9, 0.5, 0.6), rot=(0.15, 0.2, 0.3), bevel=0.04)
        p.rubble([(3.6, -0.9, 0.7, 0.4), (-3.7, 0.2, 0.6, 1.2), (0.4, -3.0, 0.5, 2.0), (3.3, 1.3, 0.45, 0.9), (-3.4, -1.6, 0.4, 2.2)], "rock", "plaster_cream")
        return
    if p.variant == "scaffold":
        for side in range(4):
            studs(side, (-2.75, 0, 2.75) if side % 2 == 0 else (-1.95, 1.95), 1.5, rail=False)
        p.box("plaster_cream", (0, 0, 1.05), (5.6, 4.0, 0.9), bevel=0.05)
        stack(2.2)
        p.scaffolding(3.4, 2.6, 4.2, 3)
        p.materials(4.8, -1.0)
        return

    p.box("plaster_cream", (0, 0, 1.9), (5.7, 4.1, 2.6))
    front = studs(0, (-2.82, -1.98, -0.05, 1.42, 2.82), 2.6)
    back = studs(2, (-2.82, -1.0, 1.0, 2.82), 2.6)
    ends = [studs(side, (-2.0, 0.0, 2.0), 2.6) for side in (1, 3)]
    for wall, reach in ((front, 2.40), (back, 1.95)):
        for sx in (-1, 1):
            if wall is back:
                wall.put("timber", (sx * reach, -0.03, 1.30), (0.17, 0.17, 2.45), rot=(0, sx * 0.62, 0))
    for wall in (*ends, back):
        wall.put("timber", (0, -0.03, 1.35), (5.6 if wall is back else 3.9, 0.18, 0.17))
    for wall in ends:
        for sx in (-1, 1):
            wall.put("timber", (sx * 1.0, -0.025, 0.72), (0.15, 0.16, 1.45), rot=(0, sx * 0.95, 0))
    door(front, 0.75, 0.98, 2.0, ajar=0.45 if p.wear == 2 else 0.0)
    for x in (-1.02, 2.12):
        window(front, x, 1.40, 0.74, 0.80, p.wear == 0, shutters="boards_green", boarded=p.wear == 2 and x < 0)
        if p.wear < 2 and p.variant != "frame":
            front.put("planks", (x, -0.24, 0.82), (0.95, 0.20, 0.17))
            for k in range(9):
                spot = front.at(x - 0.42 + 0.105 * k, -0.27, 0.94)
                fk.blade(p, "foliage", spot, (0.5 * math.sin(k * 2), -0.5, 0.8), (0, -1, 0.5), 0.20, 0.45)
                fk.blade(p, "fabric_red" if k % 2 else "fabric_cream", (spot[0], spot[1] - 0.03, spot[2] + 0.10), (math.cos(k), -0.4, 0.6), (0, -1, 0.4), 0.11, 0.8)
    window(ends[0], 1.0, 1.75, 0.60, 0.5, p.wear == 0)
    window(ends[1], -1.0, 1.75, 0.60, 0.5, p.wear == 0)
    p.beam("iron", front.at(0.05, -0.05, 2.02), front.at(0.05, -0.42, 2.02), 0.03, 0.03)
    if p.wear < 2:
        p.box("iron", front.at(0.05, -0.40, 1.93), (0.17, 0.17, 0.04))
        p.box("lamp_glow", front.at(0.05, -0.40, 1.79), (0.12, 0.12, 0.22))
        p.box("iron", front.at(0.05, -0.40, 1.67), (0.17, 0.17, 0.04))

    def rafters(numbers):
        for k in numbers:
            x = -2.8 + 1.4 * k
            for sy in (-1, 1):
                p.beam("timber", (x, sy * 2.45, 3.0), (x, 0, 5.35), 0.15, 0.17)
            p.beam("timber", (x, -1.1, 4.25), (x, 1.1, 4.25), 0.13, 0.13)
        p.beam("timber", (-3.0, 0, 5.36), (-2.8 + 1.4 * numbers[-1] + 0.2, 0, 5.36), 0.17, 0.17)

    if p.variant == "frame":
        rafters((0, 1, 2, 3, 4))
        for sy in (-1, 1):
            for k in range(6):
                u = (k + 0.5) / 6
                p.beam("planks", (-2.95, sy * 2.45 * (1 - u), 3.12 + 2.35 * u), (2.95, sy * 2.45 * (1 - u), 3.12 + 2.35 * u), 0.05, 0.09)
        thatch(p, (-3.3, 2.75, 2.75), (0.0, 2.75, 2.75), (-3.3, 1.2, 4.24), (0.0, 1.2, 4.24), courses=3)
        stack(5.2)
        p.scaffolding(3.4, 2.6, 5.2, 3)
        return

    def gable(sx):
        bm = p._bm("plaster_cream")
        rim = [(sx * 2.80, -2.05, 3.2), (sx * 2.80, 2.05, 3.2), (sx * 2.80, 0.0, 5.32)]
        near, far = [bm.verts.new(q) for q in rim], [bm.verts.new((q[0] - sx * 0.16, q[1], q[2])) for q in rim]
        bm.faces.new(near if sx > 0 else near[::-1])
        bm.faces.new(far[::-1] if sx > 0 else far)
        p.box("timber", (sx * 2.84, 0, 4.15), (0.14, 0.16, 1.85))
        p.box("timber", (sx * 2.84, 0, 4.12), (0.14, 2.0, 0.15))
        for sy in (-1, 1):
            p.beam("timber", (sx * 3.24, sy * 2.70, 2.86), (sx * 3.24, 0, 5.55), 0.09, 0.24)

    if p.wear < 2:
        for sx in (-1, 1):
            gable(sx)
        for sy in (-1, 1):
            thatch(p, (-3.25, sy * 2.72, 2.72), (3.25, sy * 2.72, 2.72), (-3.25, 0, 5.42), (3.25, 0, 5.42), fringe=40)
        p.tube("straw", [(-3.3 + 0.66 * k, 0.03 * math.sin(k * 2), 5.68 + 0.03 * math.cos(k * 3)) for k in range(11)], 0.21, sides=8)
        for k in range(9):
            x = -2.9 + 0.72 * k
            for sy in (-1, 1):
                p.beam("timber", (x, sy * 0.42, 5.40), (x + 0.36 * sy, 0.0, 5.92), 0.045, 0.045)
        top = stack(6.0)
        p.box("rock_dark", (1.7, 0.8, top + 0.06), (0.98, 0.94, 0.14), bevel=0.03)
        for dx in (-0.2, 0.2):
            p.turned("brick_red", (1.7 + dx, 0.8, top + 0.12), ((0.13, 0.0), (0.12, 0.28), (0.15, 0.31), (0.15, 0.36), (0.09, 0.36)), segs=10)
    else:
        gable(-1)
        rafters((0, 1, 2, 3))
        thatch(p, (-3.3, 2.72, 2.72), (-0.2, 2.72, 2.72), (-3.3, 0.0, 5.42), (0.3, 0.0, 5.42), fringe=22)
        thatch(p, (0.2, -2.9, 0.7), (2.9, -2.6, 0.8), (0.3, -0.5, 3.2), (2.6, -0.6, 3.1), courses=4, fringe=18)
        tufts(p, (0.2, 2.6, 2.9), (0.6, 0.1, 5.3), 16, 0.6, (0.9, 0.1, -0.4))
        stack(4.4, 0.03)
        p.rubble([(3.7, -0.9, 0.6, 0.4), (-3.7, 0.6, 0.6, 1.2), (1.9, 2.9, 0.4, 0.8)], "rock", "plaster_cream")
    p.stave_barrel((-3.2, -2.75, 0), 0.36, 0.86, staves=12, lid=False)
    p.cyl("water", (-3.2, -2.75, 0.70), 0.30, 0.30, 0.04, segs=8)
    for k in range(3):
        for row in range(3 - k):
            p.tube("bark", [(-3.45 + 0.02 * k, -0.9 + 0.25 * row + 0.12 * k, 0.12 + 0.21 * k), (-2.95 - 0.02 * k, -0.9 + 0.25 * row + 0.12 * k, 0.12 + 0.21 * k)], 0.115, sides=7)
    if p.wear == 1:
        for x, y, z, turn in ((-1.4, -1.55, 4.38, 0.1), (-0.8, -1.25, 4.70, -0.2)):
            p.box("planks_dark", (x, y, z), (1.4, 0.32, 0.05), rot=(0.83, 0, turn))
        tufts(p, (-2.0, -1.75, 4.15), (-0.3, -1.2, 4.72), 20, 0.42, (0.1, -0.7, 0.5))
        p.cracks([((-0.4, -2.12, 2.9), (-0.1, -2.12, 2.1)), ((-0.1, -2.12, 2.1), (-0.5, -2.12, 1.2))])
        p.rubble([(3.6, -0.9, 0.45, 0.4), (-3.7, 0.9, 0.4, 1.2)], "rock", "straw")


def field_bridge(p):
    def abutment(x):
        p.box("rock", (x, 0, 0.35), (1.3, 3.9, 0.7), bevel=0.08)
        for sy in (-1, 1):
            p.box("rock", (x, sy * 1.6, 0.95), (0.8, 0.6, 1.3), bevel=0.06)

    def deck(x0, x1):
        steps = max(2, int(abs(x1 - x0) / 0.55))
        for k in range(steps):
            u = (x0 + (x1 - x0) * (k + 0.5) / steps)
            z = 0.62 + 0.35 * math.cos(u / 3.8 * math.pi / 2)
            p.box("planks", (u, 0, z), (0.5, 2.8, 0.1), rot=(0, u * 0.045, 0))

    if p.variant == "destroyed":
        abutment(-3.6)
        abutment(3.6)
        p.planks([(-2.0, -0.6, 2.4, 0.3, 0.6), (1.6, 0.7, 2.2, -0.5, 0.4), (0.2, -1.2, 1.9, 1.1, 0.1), (0.5, 1.5, 1.8, 0.2, 0.1), (-1.0, 0.7, 1.7, -1.0, 0.2)], "planks")
        p.rubble([(-2.2, 1.6, 0.6, 0.4), (2.4, -1.5, 0.6, 1.2)], "rock", "rock")
        return
    abutment(-3.6)
    abutment(3.6)
    if p.variant == "scaffold":
        for sy in (-1, 1):
            p.beam("timber", (-3.2, sy * 1.1, 0.7), (3.2, sy * 1.1, 0.7), 0.2, 0.26)
        p.materials(0, -2.8)
        for x in (-2.6, 2.6):
            p.cyl("timber", (x, -2.0, 0), 0.09, 0.08, 2.4, segs=7)
        p.beam("timber", (-2.8, -2.0, 2.2), (2.8, -2.0, 2.2), 0.1, 0.1)
        p.lamp(3.2, -2.2, 0, 1.6)
        return
    spans = [(-3.6, 3.6)] if p.wear < 2 else [(-3.6, -1.0), (1.8, 3.6)]
    for x0, x1 in spans:
        deck(x0, x1)
        for sy in (-1, 1):
            p.beam("timber", (x0, sy * 1.15, 0.5), ((x0 + x1) / 2, sy * 1.15, 0.8), 0.2, 0.26)
            p.beam("timber", ((x0 + x1) / 2, sy * 1.15, 0.8), (x1, sy * 1.15, 0.5), 0.2, 0.26)
    if p.wear < 2:
        for sy in (-1, 1):
            for k in range(5):
                x = -2.8 + 1.4 * k
                if p.wear and (k == 3 and sy < 0 or k == 1 and sy > 0) and p.variant != "frame":
                    continue
                p.beam("timber", (x, sy * 1.4, 0.6), (x, sy * 1.4, 1.9), 0.13, 0.13)
            if p.variant != "frame" and not (p.wear and sy < 0):
                p.beam("timber", (-3.4, sy * 1.4, 1.8), (3.4, sy * 1.4, 1.8), 0.12, 0.14)
        if p.variant != "frame":
            for x in (-3.6, 3.6):
                p.box("lamp_glow", (x, -1.6, 1.8), (0.28, 0.28, 0.4))
                p.cone("iron", (x, -1.6, 2.0), 0.28, 0.26, segs=8)
    if p.wear >= 1 and not p.building_site:
        p.planks([(1.2, -2.2, 1.6, 0.4, 0.1), (-1.2, 2.1, 1.5, -0.6, 0.1), (0.4, 0.2, 1.9, 1.0, 0.1)][: p.wear + 1], "planks")
        p.quad_block("foliage", [(-3.9, -2.4, 0.1), (-2.6, -2.7, 0.1), (-2.7, -1.8, 1.0), (-3.7, -1.9, 0.9)], 0.12)
    if p.variant == "frame":
        p.materials(0, -2.8)


def wind_pump(p):
    p.cyl("rock", (0, 0, 0), 1.3, 1.2, 0.4, segs=10, smooth=False)
    if p.variant == "destroyed":
        p.beam("timber", (-0.8, -0.8, 0.3), (-0.5, -0.6, 1.6), 0.2, 0.2)
        p.beam("timber", (0.8, 0.8, 0.3), (0.9, 0.5, 1.1), 0.2, 0.2)
        p.beam("timber", (0.4, -0.5, 0.4), (3.4, -2.9, 0.3), 0.18, 0.18)
        p.beam("timber", (0.0, -0.9, 0.4), (3.0, -3.3, 0.3), 0.18, 0.18)
        p.torus_ring("iron_rust", (3.5, -3.0, 0.5), 1.2, 0.07, segs=22, tube_segs=4, rot=(0.35, 0.2, 0))
        for k in range(5):
            a = k * 1.25
            p.box("copper", (3.5 + math.sin(a) * 0.7, -3.0 + math.cos(a) * 0.7, 0.5), (0.4, 0.9, 0.05), rot=(0.3, 0.2, -a))
        p.rubble([(-1.6, 0.5, 0.5, 0.4), (1.4, 1.4, 0.45, 1.3)], "rock", "timber")
        return
    if p.variant == "scaffold":
        for sx in (-1, 1):
            for sy in (-1, 1):
                p.beam("timber", (sx * 0.9, sy * 0.9, 0.3), (sx * 0.65, sy * 0.65, 2.6), 0.18, 0.18)
        p.scaffolding(1.6, 1.6, 4.4)
        p.materials(3.0, -0.5)
        return
    height = 6.4 if p.wear < 2 else 4.2
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.beam("timber", (sx * 0.9, sy * 0.9, 0.3), (sx * 0.28, sy * 0.28, height), 0.18, 0.18)
    for k in range(3 if p.wear < 2 else 2):
        z, w = 1.4 + k * 1.6, 0.9 - 0.62 * (1.1 + k * 1.6) / 6.1
        for sy in (-1, 1):
            p.beam("timber", (-w, sy * w, z), (w, sy * w, z), 0.1, 0.1)
            p.beam("timber", (sy * w, -w, z), (sy * w, w, z), 0.1, 0.1)
    p.cyl("copper", (0, 0, 0.4), 0.16, 0.16, height - 0.6, segs=8)
    p.pipe("copper", [(0, 0, 0.8), (0, -1.2, 0.9), (0, -1.6, 0.6)], 0.12)
    p.wheel((0.45, -0.9, 1.3), 0.26, (math.pi / 2, 0, 0))
    if p.wear < 2 and p.variant != "frame":
        hub = (0, -0.7, height + 0.2)
        p.cyl("iron", (0, 0.5, height + 0.2), 0.18, 0.18, 1.25, segs=8, rot=(math.pi / 2, 0, 0))
        blades = 10
        for k in range(blades):
            if p.wear and k in (2, 3, 7):
                continue
            a = k * math.tau / blades
            p.box("copper" if k % 2 else "iron_rust", (hub[0] + math.sin(a) * 1.0, hub[1], hub[2] + math.cos(a) * 1.0), (0.42, 0.05, 1.25), rot=(0, a, 0))
        p.torus_ring("brass", hub, 1.62, 0.05, segs=28, tube_segs=4, rot=(math.pi / 2, 0, 0))
        p.quad_block("fabric_red", [(-0.03, 0.6, height - 0.1), (0.03, 0.6, height - 0.1), (0.03, 1.9, height + 0.75), (-0.03, 1.9, height + 0.75)], 0.35)
    if p.wear == 2:
        p.torus_ring("brass", (1.6, -1.6, 1.2), 1.3, 0.05, segs=24, tube_segs=4, rot=(1.1, 0.3, 0.4))
        p.beam("timber", (0.4, 0.3, height), (1.8, 1.2, 2.6), 0.14, 0.14)
    if p.wear >= 1 and not p.building_site:
        p.planks([(1.7, 0.8, 1.4, 0.4, 0.1), (-1.6, -0.7, 1.2, 1.2, 0)], "timber")
        p.quad_block("foliage", [(-1.5, 0.6, 0.1), (-0.6, 1.4, 0.1), (-0.5, 0.8, 1.3), (-0.9, 0.5, 1.2)], 0.1)
    if p.variant == "frame":
        p.scaffolding(1.6, 1.6, 6.4)


def harvest_engine(p):
    def big_wheel(x, y, r, lean=0.0):
        p.torus_ring("iron_rust", (x, y, r), r, 0.12, segs=22, tube_segs=5, rot=(math.pi / 2 + lean, 0, 0))
        for k in range(5):
            a = k * math.pi / 5
            p.beam("iron", (x - math.cos(a) * r, y, r - math.sin(a) * r), (x + math.cos(a) * r, y, r + math.sin(a) * r), 0.08, 0.08)
        p.cyl("brass", (x, y + 0.12, r), 0.2, 0.2, 0.24, segs=10, rot=(math.pi / 2, 0, 0))

    if p.variant == "scaffold":
        big_wheel(-1.2, 1.35, 1.1)
        p.box("iron_rust", (-0.6, 0, 1.2), (2.6, 1.6, 0.4), bevel=0.06)
        p.scaffolding(2.9, 2.0, 3.4, 3)
        p.materials(4.2, -0.5)
        return
    if p.variant == "destroyed":
        p.cyl("iron_rust", (-1.6, 0.2, 0.9), 0.8, 0.8, 2.2, segs=14, rot=(0.1, math.pi / 2 + 0.25, 0.1))
        p.torus_ring("iron_rust", (-0.6, -1.9, 0.15), 1.1, 0.12, segs=22, tube_segs=5, rot=(0.12, 0.1, 0))
        p.cyl("timber", (1.4, -0.6, 0.5), 0.45, 0.45, 2.2, segs=10, rot=(math.pi / 2, 0, 0.5))
        p.box("copper", (1.5, 1.2, 0.5), (1.5, 1.0, 0.7), rot=(0.3, 0.2, 0.5), bevel=0.06)
        p.quad_block("foliage", [(-2.9, -1.0, 0.1), (-1.5, -1.6, 0.1), (-1.0, -0.4, 1.6), (-2.4, -0.2, 1.3)], 0.2)
        p.rubble([(2.6, 0.3, 0.5, 0.4), (-2.6, 1.5, 0.5, 1.3), (0.2, 1.9, 0.4, 2.0)], "iron_rust", "brass")
        return
    for sy in (-1, 1):
        if p.wear == 2 and sy < 0:
            continue
        big_wheel(-1.2, sy * 1.35, 1.1)
        big_wheel(1.5, sy * 1.2, 0.65)
    tilt = 0.14 if p.wear == 2 else 0.0
    p.cyl("iron_rust", (-2.4, 0, 1.75), 0.72, 0.72, 2.6, segs=16, rot=(tilt, math.pi / 2, 0))
    for x in (-2.3, -1.2, 0.0):
        p.torus_ring("brass", (x, 0, 1.75), 0.74, 0.07, segs=20, tube_segs=4, rot=(0, math.pi / 2, 0))
    p.box("lava" if p.wear < 2 else "iron", (-2.48, 0, 1.6), (0.06, 0.6, 0.5))
    p.box("timber", (0.6, 0, 1.05), (3.6, 1.5, 0.22), bevel=0.04)
    if p.variant != "frame":
        p.cyl("iron", (-2.0, 0, 2.3), 0.2, 0.24, 1.5 if p.wear < 2 else 0.6, segs=10)
        if p.wear < 2:
            p.torus_ring("brass", (-2.0, 0, 3.8), 0.24, 0.05, segs=14, tube_segs=4)
            p.gable_roof("copper", (0.7, 0, 3.1), 0.9, 0.85, 0.4, 0.2)
            for sx in (-0.1, 1.5):
                for sy in (-1, 1):
                    p.beam("brass", (sx, sy * 0.75, 1.1), (sx, sy * 0.75, 3.1), 0.07, 0.07)
        for k in range(6):
            a = k * math.tau / 6
            if p.wear and k in (1, 4):
                continue
            p.box("planks", (2.7, 0, 1.0 + math.cos(a) * 0.72), (0.1, 2.9, 0.22), rot=(0, 0, 0)) if abs(math.sin(a)) < 0.1 else p.box("planks", (2.7 + math.sin(a) * 0.72, 0, 1.0 + math.cos(a) * 0.72), (0.1, 2.9, 0.22), rot=(0, a, 0))
        for sy in (-1, 1):
            p.torus_ring("iron", (2.7, sy * 1.3, 1.0), 0.72, 0.05, segs=18, tube_segs=4, rot=(math.pi / 2, 0, 0))
        p.cogwheel("brass", (0.4, -0.85, 1.5), 0.45, teeth=12, thick=0.12)
    if p.wear >= 1 and not p.building_site:
        p.quad_block("foliage", [(-2.9, -1.0, 0.1), (-1.7, -1.7, 0.1), (-1.4, -0.8, 1.7), (-2.4, -0.7, 1.4)], 0.12)
        p.rubble([(2.8, 1.9, 0.35, 0.4), (-0.2, -2.0, 0.3, 1.3)], "iron_rust", "planks")
    if p.wear == 2:
        p.torus_ring("iron_rust", (-0.6, -2.0, 0.15), 1.1, 0.12, segs=22, tube_segs=5, rot=(0.1, 0.1, 0))
    if p.variant == "frame":
        p.scaffolding(2.9, 2.0, 3.8, 3)


build({"farmhouse": farmhouse, "field_bridge": field_bridge, "wind_pump": wind_pump, "harvest_engine": harvest_engine})
