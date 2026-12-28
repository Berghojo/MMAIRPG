"""Destructible buildings of the depths: stacked shack, rope bridge, shaft lift, soup kitchen."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sector_kit import build  # noqa: E402
from carpentry import Frame, boards, corrugated, door, window  # noqa: E402
from mathutils import Euler, Matrix  # noqa: E402


def stacked_shack(p):
    """Three rooms piled on each other out of boards, corrugated iron and old copper sheets."""
    p.box("ashlar_dark", (0, 0, 0.15), (4.4, 4.0, 0.3), bevel=0.05)
    if p.variant == "destroyed":
        for x, y, h in ((-1.8, -1.5, 1.8), (1.8, 1.5, 1.2), (-1.8, 1.5, 1.5)):
            p.beam("iron_rust", (x, y, 0.2), (x + 0.25, y, h), 0.18, 0.18)
        corrugated(Frame(p, (-0.9, -0.5, 0.75), (-1.25, 0.25, 0.3)), 2.6, 1.9, "iron_rust")
        boards(Frame(p, (0.9, -0.6, 0.35), (-0.95, 0.1, 0.4)), 2.2, 1.6, ("planks", "planks_dark"), gaps=(2, 6))
        corrugated(Frame(p, (-1.3, -1.7, 0.35), (-1.35, -0.2, 0.9)), 1.7, 1.3, "copper")
        window(Frame(p, (0.4, 1.0, 0.75), (-1.1, 0.2, 2.2)), 0.0, 0.5, 0.8, 0.7, False)
        p.planks([(2.5, -1.2, 2.2, 0.5, 0.3), (-2.6, -0.4, 1.8, -0.7, 0.3), (0.6, 2.4, 2.0, 0.2, 0.1), (1.7, 0.4, 1.9, 1.3, 0.8), (-0.2, 0.6, 2.3, -0.3, 1.0)], "planks_dark")
        p.pipe("iron_rust", [(2.5, -2.4, 0.26), (1.4, -1.3, 0.30)], 0.17)
        p.box("lamp_glow", (-2.4, -1.9, 0.2), (0.2, 0.2, 0.26), rot=(0.4, 0.3, 0))
        for x in (-2.52, -2.28):
            p.box("iron", (x, -1.9, 0.2), (0.03, 0.27, 0.27), rot=(0.4, 0.3, 0))
        p.barrel((-0.5, -2.2, 0.0), radius=0.28, height=0.75)
        return
    if p.variant == "scaffold":
        for sx in (-1, 1):
            for sy in (-1, 1):
                p.beam("iron_rust", (sx * 1.85, sy * 1.65, 0.2), (sx * 1.85, sy * 1.65, 2.6), 0.18, 0.18)
        boards(Frame(p, (0, 0, 0.3)).facing(2, 1.8, 1.65), 3.6, 1.4, ("planks", "planks_dark"))
        p.scaffolding(2.4, 2.2, 4.6)
        p.materials(3.7, -0.6)
        return
    storeys = [(0.0, 0.0, 3.9, 3.5, 0.0, ("planks", "planks_dark", "planks"), "iron_rust"), (0.3, -0.15, 3.5, 3.2, 0.08, "iron_rust", "planks"), (-0.25, 0.1, 3.0, 2.8, -0.1, ("boards_green", "planks", "boards_blue"), "copper")]
    if p.wear >= 2 or p.variant == "frame":
        storeys = storeys[:2]
    z = 0.3
    for k, (x, y, w, d, turn, skin, patch) in enumerate(storeys):
        tilt = 0.07 if p.wear == 2 and k == 1 else 0.0
        room = Frame(p, (x, y, z), (tilt, tilt, turn))
        room.put("planks_dark", (0, 0, 1.02), (w - 0.14, d - 0.14, 2.04))
        lit = not (p.wear and k)
        for side in range(4):
            wall = room.facing(side, w / 2 - 0.07, d / 2 - 0.07)
            long = (w if side % 2 == 0 else d) - 0.14
            if isinstance(skin, str):
                corrugated(wall, long, 2.06, skin)
            else:
                boards(wall, long, 2.06, skin, gaps=(3, 8, 11) if p.wear == 2 else (5,) if p.wear == 1 and side == 0 else ())
            for up in (0.55, 1.72):
                wall.put("timber", (0, -0.095, up), (long, 0.05, 0.10))
            wall.put("timber", (long / 2 + 0.02, -0.03, 1.03), (0.17, 0.17, 2.10), chamfer=0.02)
            if side in (1, 3):
                corrugated_at = Frame(p, (0, 0, 0))
                corrugated_at.matrix = wall.matrix @ Matrix.Translation((-0.35, -0.09, 0.25))
                if patch == "planks":
                    boards(corrugated_at, 1.1, 1.0, ("planks", "planks_dark"), upright=False)
                else:
                    corrugated(corrugated_at, 1.1, 1.2, patch)
                window(wall, 0.72, 1.3, 0.5, 0.5, lit, frame="iron")
        front = room.facing(0, w / 2 - 0.07, d / 2 - 0.07)
        window(front, w * 0.22, 1.30, 0.78, 0.66, lit, shutters=None if k else "boards_red", bars=(3, 2), boarded=p.wear == 2)
        if k == 0:
            door(front, -1.0, 0.85, 1.86, ajar=0.4 if p.wear else 0.0)
            front.put("iron_rust", (-1.0, -0.42, 2.08), (1.3, 0.75, 0.05), rot=(0.25, 0, 0))
        else:
            front.put("fabric_red" if k == 1 else "fabric_blue", (-w * 0.22, -0.09, 1.02), (0.72, 0.03, 1.55))
            front.put("timber", (-w * 0.22, -0.12, 1.83), (0.95, 0.07, 0.08))
        for beam in range(5):
            room.put("timber", (-w / 2 + 0.2 + (w - 0.4) * beam / 4, 0, 2.08), (0.12, d + 0.42, 0.12))
        for plank in range(6):
            room.put("planks_dark" if plank % 2 else "planks", (0, -d / 2 - 0.12 + (d + 0.24) * (plank + 0.5) / 6, 2.165), (w + 0.42 + 0.06 * (plank % 3), (d + 0.24) / 6 - 0.015, 0.06))
        if k and p.variant != "frame":
            wide = w * 0.8
            for plank in range(4):
                room.put("planks", (0, -d / 2 - 0.12 - 0.22 * plank, 0.03), (wide + 0.05 * (plank % 2), 0.205, 0.06))
            for post in range(5):
                if p.wear == 2 and post == 3:
                    continue
                room.put("iron", (-wide / 2 + wide * post / 4, -d / 2 - 0.80, 0.46), (0.045, 0.045, 0.86))
            for rail in (0.48, 0.88):
                room.put("iron", (0, -d / 2 - 0.80, rail), (wide, 0.045, 0.045))
            for sx in (-1, 1):
                p.beam("timber", room.at(sx * wide * 0.42, -d / 2, -0.65), room.at(sx * wide * 0.42, -d / 2 - 0.75, -0.02), 0.09, 0.09)
            lamp = room.at(-w * 0.35, -d / 2 - 0.68, 1.42)
            p.beam("iron", room.at(-w * 0.35, -d / 2, 1.78), room.at(-w * 0.35, -d / 2 - 0.72, 1.78), 0.035, 0.035)
            p.turned("lamp_glow", lamp, ((0.07, 0.0), (0.12, 0.08), (0.12, 0.20), (0.07, 0.28)), segs=8)
            for up, r in ((-0.03, 0.09), (0.27, 0.10)):
                p.turned("iron", (lamp[0], lamp[1], lamp[2] + up), ((r, 0.0), (r, 0.04), (0.02, 0.09)), segs=8)
        z += 2.2
    if p.wear < 2 and p.variant != "frame":
        line = [(-1.55 + 0.62 * k, -2.42, 3.98 - 0.16 * math.sin(math.pi * k / 5)) for k in range(6)]
        p.tube("straw", line, 0.012, sides=4)
        for k, (mat, wide, tall) in enumerate((("fabric_cream", 0.42, 0.50), ("fabric_blue", 0.34, 0.62), ("fabric_red", 0.46, 0.42), ("fabric_green", 0.36, 0.56))):
            x, y, top = line[k + 1]
            p.box(mat, (x, y, top - tall / 2), (wide, 0.022, tall), rot=(0.08 * math.sin(k * 2), 0.03, 0.05))
        for sx in (-1, 1):
            p.beam("iron", (1.10 + sx * 0.24, -2.02, 0.3), (sx * 0.24 + 1.10, -1.86, 2.50), 0.05, 0.05)
        for k in range(7):
            p.beam("iron", (0.86 - 0.02 * k, -2.0 + 0.02 * k, 0.55 + 0.29 * k), (1.34 - 0.02 * k, -2.0 + 0.02 * k, 0.55 + 0.29 * k), 0.04, 0.04)
    p.pipe("iron_rust", [(2.12, 1.2, 0.3), (2.15, 1.2, z * 0.6), (1.75, 1.2, z + 0.7)], 0.14)
    p.pipe("copper", [(-2.08, 0.9, 0.35), (-2.08, 0.9, 2.1), (-2.08, -0.6, 2.1)], 0.07)
    p.wheel((-2.22, 0.9, 1.2), 0.17, (0, math.pi / 2, 0), "iron_rust")
    if p.wear < 2 and p.variant != "frame":
        for side in (-1, 1):
            pitch = math.atan2(0.8, 1.4)
            slab = Frame(p, (0, 0, 0))
            slab.matrix = Matrix.Translation((-0.25, 0.1, z + 0.80)) @ Euler((0, 0, 0 if side < 0 else math.pi), "XYZ").to_matrix().to_4x4() @ Euler((-(math.pi / 2 - pitch), 0, 0), "XYZ").to_matrix().to_4x4() @ Matrix.Translation((0, 0, -1.98))
            corrugated(slab, 3.7, 1.98, "iron_rust")
        p.tube("copper", [(-2.12, 0.1, z + 0.83), (1.62, 0.1, z + 0.83)], 0.09, sides=7)
        for sx in (-1, 1):
            wedge = p._bm("planks_dark")
            rim = [(-0.25 + sx * 1.46, 0.1 - 1.36, z), (-0.25 + sx * 1.46, 0.1 + 1.36, z), (-0.25 + sx * 1.46, 0.1, z + 0.76)]
            wedge.faces.new([wedge.verts.new(q) for q in (rim if sx > 0 else rim[::-1])])
        p.cyl("iron_rust", (0.7, 0.7, z), 0.17, 0.15, 1.6, segs=10)
        p.turned("copper", (0.7, 0.7, z + 1.66), ((0.30, 0.0), (0.27, 0.04), (0.04, 0.22)), segs=10)
        for k in range(3):
            a = k * math.tau / 3
            p.beam("iron", (0.7 + math.cos(a) * 0.15, 0.7 + math.sin(a) * 0.15, z + 1.55), (0.7 + math.cos(a) * 0.2, 0.7 + math.sin(a) * 0.2, z + 1.70), 0.025, 0.025)
    if p.wear >= 1 and not p.building_site:
        p.planks([(2.6, -1.4, 1.6, 0.5, 0.1), (-2.5, 0.9, 1.3, 1.0, 0.1), (0.9, -2.4, 1.6, 0.1, 0)][: p.wear + 1], "planks_dark")
        corrugated(Frame(p, (2.3, 0.4, 0.06), (-1.05, 0.1, 0.6)), 1.3, 1.1, "iron_rust")
    if p.wear == 2:
        corrugated(Frame(p, (-0.9, -3.1, 0.10), (-1.3, 0.1, 0.3)), 2.0, 1.5, "copper")
        p.planks([(0.2, 0.0, 2.6, 0.4, 9.6), (-0.6, 0.5, 2.2, -0.6, 9.7)], "planks_dark")
    if p.variant == "frame":
        p.scaffolding(2.4, 2.2, 6.2)


def rope_bridge(p):
    def tower(x, height, lean=0.0):
        for sy in (-1, 1):
            p.beam("timber", (x, sy * 0.95, 0), (x + lean, sy * 0.85, height), 0.24, 0.24)
        p.box("timber", (x + lean, 0, height - 0.2), (0.3, 2.1, 0.26))
        p.box("ashlar_dark", (x, 0, 0.15), (1.0, 2.5, 0.3), bevel=0.05)

    def deck(points, rails=True):
        for (x0, z0), (x1, z1) in zip(points[:-1], points[1:]):
            for k in range(3):
                u, v = k / 3, (k + 0.8) / 3
                p.quad_block("planks", [(x0 + (x1 - x0) * u, -0.8, z0 + (z1 - z0) * u), (x0 + (x1 - x0) * v, -0.8, z0 + (z1 - z0) * v), (x0 + (x1 - x0) * v, 0.8, z0 + (z1 - z0) * v), (x0 + (x1 - x0) * u, 0.8, z0 + (z1 - z0) * u)], 0.07)
            for sy in (-1, 1):
                p.beam("timber", (x0, sy * 0.85, z0), (x1, sy * 0.85, z1), 0.07, 0.07)
                if rails:
                    p.beam("timber", (x0, sy * 0.9, z0 + 1.0), (x1, sy * 0.9, z1 + 1.0), 0.05, 0.05)
                    p.beam("timber", (x0, sy * 0.88, z0), (x0, sy * 0.9, z0 + 1.0), 0.04, 0.04)

    sag = [(-3.4, 3.2), (-2.2, 2.95), (-0.8, 2.8), (0.8, 2.8), (2.2, 2.95), (3.4, 3.2)]
    if p.variant == "destroyed":
        tower(-3.4, 1.4, 0.3)
        tower(3.4, 1.0, 0.2)
        deck([(-2.9, 1.2), (-2.0, 0.4), (-0.7, 0.1)], False)
        p.planks([(0.6, -0.9, 1.6, 0.5, 0.1), (1.6, 0.8, 1.7, -0.7, 0.2), (0.1, 1.2, 1.4, 1.2, 0.1), (2.6, -1.4, 1.5, 0.1, 0.1)], "planks")
        p.rubble([(4.4, 0.8, 0.5, 0.4), (-4.4, -0.9, 0.5, 1.4)])
        return
    tower(-3.4, 4.6 if p.wear < 3 else 2.4)
    tower(3.4, 4.6 if p.wear < 2 else 2.6, 0.0 if p.wear < 2 else 0.3)
    if p.variant == "scaffold":
        p.scaffolding(4.1, 1.5, 4.0, 3)
        p.materials(0, -2.5)
        return
    if p.wear < 2:
        deck(sag if p.wear == 0 or p.variant == "frame" else sag[:4], p.variant != "frame")
        for x in (-3.4, 3.4):
            p.beam("timber", (x, -0.9, 4.4), (x - math.copysign(1.4, x), -0.9, 3.0), 0.05, 0.05)
            p.beam("timber", (x, 0.9, 4.4), (x - math.copysign(1.4, x), 0.9, 3.0), 0.05, 0.05)
            p.box("lamp_glow", (x, -1.15, 3.9), (0.24, 0.24, 0.34))
        if p.wear == 1 and not p.building_site:
            p.planks([(1.6, -1.2, 1.5, 0.5, 0.1), (2.2, 0.9, 1.4, -0.7, 0.1)], "planks")
    else:
        deck([(-3.4, 3.2), (-2.6, 1.9), (-2.0, 0.5)], False)
        p.planks([(0.6, -0.9, 1.6, 0.5, 0.1), (1.6, 0.8, 1.7, -0.7, 0.2), (0.1, 1.2, 1.4, 1.2, 0.1)], "planks")
        p.beam("timber", (3.6, -0.9, 2.4), (1.6, -1.2, 0.1), 0.05, 0.05)
    if p.variant == "frame":
        p.scaffolding(4.1, 1.5, 5.0, 3)


def shaft_lift(p):
    p.box("ashlar_dark", (0, 0, 0.15), (4.0, 3.6, 0.3), bevel=0.05)
    if p.variant == "destroyed":
        p.beam("iron_rust", (-1.6, -1.3, 0.2), (-1.3, -1.2, 2.3), 0.22, 0.22)
        p.beam("iron_rust", (-1.6, 1.3, 0.2), (-1.9, 1.2, 1.6), 0.22, 0.22)
        p.beam("iron_rust", (1.7, 1.3, 0.3), (-0.9, -2.6, 0.3), 0.22, 0.22)
        p.cogwheel("brass", (0.6, 0.2, 0.7), 1.0, teeth=16, thick=0.22, axis="Z")
        p.box("copper", (1.2, -1.3, 0.8), (1.7, 1.5, 1.0), rot=(0.3, 0.35, 0.3), bevel=0.06)
        p.rubble([(2.4, 0.9, 0.6, 0.4), (-2.3, 0.2, 0.5, 1.4), (0.2, 2.2, 0.5, 2.2)], "iron_rust", "ashlar_dark")
        return
    height = 6.8 if p.wear < 2 and p.variant != "scaffold" else 3.0
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.beam("iron_rust", (sx * 1.6, sy * 1.3, 0.2), (sx * 1.6, sy * 1.3, height), 0.22, 0.22)
        for k in range(int(height // 1.7)):
            p.beam("iron", (sx * 1.6, -1.3, 0.5 + 1.7 * k), (sx * 1.6, 1.3, 2.0 + 1.7 * k), 0.09, 0.09)
    if p.variant == "scaffold":
        p.scaffolding(2.3, 2.0, 4.6)
        p.materials(3.5, -0.6)
        return
    if p.wear < 2:
        p.box("iron_rust", (0, 0, 6.9), (3.7, 3.1, 0.25), bevel=0.04)
        p.cogwheel("brass", (0, -0.4, 7.6), 0.8, teeth=16, thick=0.22)
        p.cogwheel("brass", (1.2, -0.4, 7.35), 0.42, teeth=10, thick=0.2)
        if p.variant != "frame":
            low, turn = (1.7, 0.0) if p.wear == 0 else (0.9, 0.16)
            for sx in (-0.9, 0.9):
                p.beam("iron", (sx, 0, low + 1.1), (sx * 0.4, -0.2, 7.0), 0.05, 0.05)
            p.box("planks_dark", (0, 0, low - 0.95), (2.7, 2.2, 0.14), rot=(0, turn, 0))
            p.box("copper", (0, 0, low + 1.1), (2.7, 2.2, 0.14), rot=(0, turn, 0))
            for sx in (-1, 1):
                for sy in (-1, 1):
                    p.beam("brass", (sx * 1.25, sy * 1.0, low - 0.9), (sx * 1.25, sy * 1.0, low + 1.1), 0.09, 0.09)
            p.box("lamp_glow", (0, 0, low + 0.85), (0.3, 0.3, 0.3))
        p.wheel((-1.9, -1.5, 1.2), 0.3, (math.pi / 2, 0, 0))
        p.box("iron", (-1.9, -1.35, 0.7), (0.4, 0.2, 1.0))
    else:
        p.box("copper", (0.3, -0.2, 0.9), (2.4, 2.0, 1.2), rot=(0.1, 0.3, 0.1), bevel=0.06)
        p.beam("iron_rust", (1.6, -1.3, 3.0), (0.6, -2.9, 0.3), 0.2, 0.2)
        p.cogwheel("brass", (-2.4, -1.6, 0.4), 0.7, teeth=14, thick=0.2, axis="Z")
    if p.wear >= 1 and not p.building_site:
        p.rubble([(2.4, 0.9, 0.45, 0.4), (-2.3, 0.2, 0.4, 1.4)], "iron_rust", "ashlar_dark")
    if p.variant == "frame":
        p.scaffolding(2.3, 2.0, 6.4)


def soup_kitchen(p):
    """Street kitchen under a striped awning: brick hearth with a copper cauldron, counter, bowls, shelf and lanterns."""
    def cauldron(center, lean=0.0):
        p.turned("copper", center, ((0.20, 0.0), (0.42, 0.08), (0.54, 0.28), (0.53, 0.44), (0.47, 0.54), (0.52, 0.60), (0.52, 0.63), (0.45, 0.63), (0.44, 0.50)), segs=22, lean=(lean, 0.0))

    def awning(rows, stripes=10, sag=0.10):
        """Cloth over `rows` of (y, z), striped along X."""
        for k in range(stripes):
            mat = "fabric_red" if k % 2 == 0 else "fabric_cream"
            x0, x1 = -2.1 + 4.2 * k / stripes, -2.1 + 4.2 * (k + 1) / stripes
            path = [(y, z - sag * math.sin(math.pi * i / (len(rows) - 1)) * (1.0 + 0.3 * math.sin(k))) for i, (y, z) in enumerate(rows)]
            for (ya, za), (yb, zb) in zip(path[:-1], path[1:]):
                p.quad_block(mat, [(x0, ya, za), (x1, ya, za), (x1, yb, zb), (x0, yb, zb)], 0.03)
            y, z = path[0]
            p.solid(mat, [(x0, y - 0.015, z), (x1, y - 0.015, z), (x1, y - 0.015, z - 0.20), ((x0 + x1) / 2, y - 0.015, z - 0.29), (x0, y - 0.015, z - 0.20)][::-1],
                    [(x0, y + 0.015, z), (x1, y + 0.015, z), (x1, y + 0.015, z - 0.20), ((x0 + x1) / 2, y + 0.015, z - 0.29), (x0, y + 0.015, z - 0.20)][::-1])

    def bowl(x, y, z, count=1):
        for k in range(count):
            p.turned("plaster_cream", (x, y, z + 0.045 * k), ((0.05, 0.0), (0.06, 0.02), (0.13, 0.07), (0.155, 0.12), (0.145, 0.12), (0.05, 0.035)), segs=12)

    if p.variant == "destroyed":
        boards(Frame(p, (-0.4, -0.4, 0.15), (-1.15, 0.1, 0.2)), 2.8, 1.3, ("planks", "planks_dark"), gaps=(3, 7))
        for k in range(5):
            x = -1.9 + 0.5 * k
            p.quad_block("fabric_red" if k % 2 == 0 else "fabric_cream", [(x, -1.5, 0.08 + 0.04 * (k % 2)), (x + 0.5, -1.55, 0.12), (x + 0.6, -0.4, 0.55 + 0.06 * math.sin(k * 2)), (x + 0.1, -0.35, 0.48)], 0.03)
        cauldron((1.3, -0.95, 0.36), 1.2)
        p.planks([(1.6, 0.9, 1.8, 0.4, 0.3), (-1.9, -0.2, 1.6, 1.2, 0.2), (0.4, 1.5, 1.7, -0.2, 0.1)], "planks_dark")
        p.rubble([(0.8, 0.5, 0.5, 0.3), (1.3, 0.2, 0.4, 1.2), (0.4, 0.9, 0.35, 2.0)], "brick_soot", "brick_soot")
        for x, y in ((-0.3, -1.9), (0.5, -2.0), (1.9, -1.6)):
            bowl(x, y, 0.0)
        p.pipe("iron_rust", [(-1.5, 1.5, 0.20), (-0.5, 0.4, 0.24)], 0.17)
        return
    for sx in (-1, 1):
        for sy in (-1, 1):
            tall = 2.7 if p.wear < 2 or sx < 0 else 1.6
            p.beam("timber", (sx * 1.8, sy * 1.1, 0), (sx * 1.8, sy * 1.1, tall), 0.13, 0.13)
            p.box("iron", (sx * 1.8, sy * 1.1, 0.08), (0.19, 0.19, 0.16))
            if tall > 2.0:
                p.beam("timber", (sx * 1.8, sy * 1.1, 2.15), (sx * 1.35, sy * 1.1, 2.62), 0.08, 0.08)
    if p.variant == "scaffold":
        p.scaffolding(2.2, 1.5, 3.2)
        p.materials(3.4, -0.4)
        return
    if p.wear < 2:
        for sy, z in ((-1, 2.50), (1, 2.76)):
            p.beam("timber", (-1.95, sy * 1.1, z), (1.95, sy * 1.1, z), 0.10, 0.12)
    counter = Frame(p, (0, -1.0, 0.0))
    boards(counter, 3.6, 0.95, ("planks_dark", "planks", "planks_dark", "boards_red"), step=0.30, gaps=(4, 9) if p.wear == 2 else ())
    counter.put("planks_dark", (0, 0.04, 0.47), (3.55, 0.05, 0.93))
    for z in (0.14, 0.84):
        counter.put("timber", (0, -0.095, z), (3.62, 0.04, 0.09))
    for k in range(3):
        p.box("planks" if k % 2 else "timber", (0, -1.10 + 0.24 * k, 1.0), (3.74 + 0.03 * (k % 2), 0.235, 0.07))
    for x in (-1.45, -0.55, 0.45, 1.35):
        p.turned("timber", (x, -1.62, 0.0), ((0.13, 0.0), (0.05, 0.10), (0.045, 0.44), (0.17, 0.48), (0.17, 0.53), (0.15, 0.54)), segs=10)
    courses = 5
    for row in range(courses):
        for k in range(4):
            p.box("brick_soot" if (row + k) % 3 else "brick_red", (0.37 + 0.355 * k + 0.05 * (row % 2) - 0.02, 0.4, 0.1 + 0.2 * row), (0.345, 1.10 - 0.03 * (row % 2), 0.19), bevel=0.02)
    p.box("iron", (0.9, -0.17, 0.42), (0.74, 0.07, 0.52))
    p.box("lava", (0.9, -0.20, 0.40), (0.56, 0.05, 0.36))
    for k in range(5):
        p.beam("iron", (0.68 + 0.11 * k, -0.24, 0.20), (0.68 + 0.11 * k, -0.24, 0.62), 0.022, 0.022)
    p.box("iron", (0.9, 0.4, 1.015), (1.30, 1.02, 0.05))
    p.cyl("iron_rust", (1.45, 0.78, 1.0), 0.13, 0.12, 2.35 if p.wear < 2 else 1.0, segs=10)
    if p.wear < 2:
        p.turned("iron_rust", (1.45, 0.78, 3.42), ((0.24, 0.0), (0.22, 0.03), (0.03, 0.16)), segs=10)
        p.box("iron", (1.45, 0.78, 2.84), (0.42, 0.42, 0.05))
    if p.variant != "frame":
        cauldron((0.75, 0.32, 1.03))
        p.cyl("straw", (0.75, 0.32, 1.52), 0.45, 0.45, 0.03, segs=14)
        for k in range(6):
            a = k * 2.4
            p.lump(("fabric_red", "foliage", "fabric_cream")[k % 3], (0.75 + math.cos(a) * 0.25, 0.32 + math.sin(a) * 0.25, 1.56), (0.12, 0.09, 0.05), turn=(0, 0, a))
        p.tube("iron", [(0.88, 0.22, 1.50), (1.10, 0.02, 1.86), (1.16, -0.04, 1.90)], 0.016, sides=5)
        for k, count in enumerate((3, 1, 4, 1)):
            bowl(-1.45 + k * 0.42, -0.85 - 0.05 * (k % 2), 1.035, count)
        p.turned("planks_dark", (0.35, -0.90, 1.035), ((0.09, 0.0), (0.10, 0.18), (0.08, 0.18)), segs=9)
        for k in range(5):
            p.tube("timber", [(0.33 + 0.012 * k, -0.90, 1.10), (0.27 + 0.05 * k, -0.93 + 0.02 * k, 1.42)], 0.008, sides=4)
        for z in (1.15, 1.70):
            p.box("planks", (-0.85, 0.98, z), (1.75, 0.30, 0.045))
        for k, (mat, r, h) in enumerate((("glass_teal", 0.09, 0.26), ("fabric_red", 0.10, 0.22), ("straw", 0.08, 0.28), ("brick_red", 0.11, 0.24), ("glass_teal", 0.08, 0.22), ("plaster_cream", 0.10, 0.26))):
            for z in (1.175, 1.725):
                p.turned(mat if z < 1.5 else ("copper" if k % 2 else mat), (-1.60 + 0.30 * k, 0.97, z), ((r * 0.8, 0.0), (r, h * 0.2), (r * 0.95, h * 0.7), (r * 0.55, h * 0.88), (r * 0.65, h)), segs=9)
        p.sack("fabric_cream", (-1.30, 0.45, 0.0), 0.28, 0.62)
        p.sack("straw", (-0.72, 0.60, 0.0), 0.25, 0.54, yaw=0.8)
    if p.wear < 2:
        awning([(-1.8, 2.30), (-1.0, 2.52), (-0.2, 2.66), (0.6, 2.78), (1.3, 2.90)])
        if p.variant != "frame":
            for k in range(5):
                x, y, z = -1.7 + k * 0.85, -1.87, 1.86 - 0.05 * (k % 2)
                p.turned("lamp_glow" if k % 2 == 0 else "fabric_red", (x, y, z - 0.16), ((0.07, 0.0), (0.15, 0.07), (0.17, 0.16), (0.15, 0.25), (0.07, 0.32)), segs=12)
                for up in (-0.19, 0.155):
                    p.turned("brass", (x, y, z + up), ((0.075, 0.0), (0.075, 0.035), (0.03, 0.04)), segs=10)
                p.beam("iron", (x, y, z + 0.18), (x, y + 0.04, 2.24), 0.014, 0.014)
                p.beam("fabric_red", (x, y, z - 0.19), (x, y, z - 0.34), 0.03, 0.03)
            p.box("planks_dark", (0, -1.62, 2.98), (2.1, 0.08, 0.62), rot=(-0.08, 0, 0), bevel=0.03)
            for side in (-1, 1):
                p.beam("timber", (side * 0.8, -1.60, 2.42), (side * 0.8, -1.58, 3.05), 0.07, 0.07)
                p.box("brass", (0, -1.67, 2.98 + side * 0.27), (1.98, 0.035, 0.035))
            p.turned("lamp_glow", (0, -1.685, 2.98), ((0.05, 0.0), (0.05, 0.02)), segs=6)
            bm = p._bm("lamp_glow")
            half = [(-0.40, 3.02), (0.40, 3.02), (0.30, 2.86), (0.14, 2.76), (-0.14, 2.76), (-0.30, 2.86)]
            bm.faces.new([bm.verts.new((x, -1.69, z)) for x, z in half[::-1]])
            for k in range(3):
                p.tube("lamp_glow", [(-0.2 + 0.2 * k, -1.69, 3.07), (-0.16 + 0.2 * k, -1.69, 3.13), (-0.23 + 0.2 * k, -1.69, 3.18), (-0.19 + 0.2 * k, -1.69, 3.23)], 0.016, sides=4)
    else:
        for k in range(8):
            x0, x1 = -2.1 + 0.5 * k, -1.6 + 0.5 * k
            drop0, drop1 = 0.30 * max(0.0, x0 + 0.6), 0.30 * max(0.0, x1 + 0.6)
            p.quad_block("fabric_red" if k % 2 == 0 else "fabric_cream", [(x0, -1.7, 2.2 - drop0 * 1.3), (x1, -1.75 + 0.05 * (k % 2), 2.2 - drop1 * 1.3), (x1, 1.2 - 0.06 * k, 2.8 - drop1), (x0, 1.25 - 0.06 * k, 2.8 - drop0)], 0.035)
    if p.wear >= 1 and not p.building_site:
        p.planks([(2.5, -1.0, 1.3, 0.5, 0.1), (-2.4, 0.6, 1.4, 1.0, 0.1)], "planks_dark")
        bowl(-0.4, -2.05, 0.0)
    if p.variant == "frame":
        p.scaffolding(2.2, 1.5, 3.5)


build({"stacked_shack": stacked_shack, "rope_bridge": rope_bridge, "shaft_lift": shaft_lift, "soup_kitchen": soup_kitchen})
