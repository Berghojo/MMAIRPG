"""Destructible buildings of the depths: stacked shack, rope bridge, shaft lift, soup kitchen."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sector_kit import build  # noqa: E402


def stacked_shack(p):
    p.box("ashlar_dark", (0, 0, 0.15), (4.4, 4.0, 0.3), bevel=0.05)
    if p.variant == "destroyed":
        for x, y, h in ((-1.8, -1.5, 1.8), (1.8, 1.5, 1.2), (-1.8, 1.5, 1.5)):
            p.beam("iron_rust", (x, y, 0.2), (x + 0.25, y, h), 0.18, 0.18)
        p.box("iron_rust", (-0.4, 0.3, 0.8), (2.8, 2.0, 0.12), rot=(0.25, 0.3, 0.3))
        p.box("planks", (0.8, -0.9, 0.7), (2.2, 0.12, 1.6), rot=(1.1, 0.1, 0.4))
        p.box("copper", (-1.2, -1.2, 0.5), (1.8, 1.4, 0.08), rot=(0.2, -0.3, 0.9))
        p.planks([(2.5, -1.2, 2.2, 0.5, 0.3), (-2.6, -0.4, 1.8, -0.7, 0.3), (0.6, 2.4, 2.0, 0.2, 0.1)], "planks_dark")
        p.cyl("iron_rust", (2.1, -2.1, 0.3), 0.24, 0.24, 1.8, segs=8, rot=(math.pi / 2, 0, 0.8))
        p.box("lamp_glow", (-2.4, -1.9, 0.2), (0.25, 0.25, 0.3), rot=(0.4, 0.3, 0))
        return
    if p.variant == "scaffold":
        for sx in (-1, 1):
            for sy in (-1, 1):
                p.beam("iron_rust", (sx * 1.85, sy * 1.65, 0.2), (sx * 1.85, sy * 1.65, 2.6), 0.18, 0.18)
        p.scaffolding(2.4, 2.2, 4.6)
        p.materials(3.7, -0.6)
        return
    storeys = [(0.0, 0.0, 3.9, 3.5, 0.0, "planks", "iron_rust"), (0.3, -0.15, 3.5, 3.2, 0.08, "iron_rust", "planks"), (-0.25, 0.1, 3.0, 2.8, -0.1, "copper", "planks_dark")]
    if p.wear >= 2:
        storeys = storeys[:2]
    if p.variant == "frame":
        storeys = storeys[:2]
    z = 0.3
    for k, (x, y, w, d, turn, wall, patch) in enumerate(storeys):
        tilt = 0.07 if p.wear == 2 and k == 1 else 0.0
        p.box(wall, (x, y, z + 1.05), (w, d, 2.1), rot=(tilt, tilt, turn), bevel=0.05)
        p.box(patch, (x - w * 0.22, y - d / 2 - 0.03, z + 0.8), (w * 0.35, 0.07, 1.0), rot=(0, 0.05, turn))
        p.box("amber_window" if not (p.wear and k) else "iron", (x + w * 0.2, y - d / 2 - 0.04, z + 1.25), (0.8, 0.07, 0.7), rot=(0, 0, turn))
        p.box("brass", (x + w * 0.2, y - d / 2 - 0.02, z + 0.86), (1.0, 0.12, 0.08), rot=(0, 0, turn))
        p.box("planks_dark", (x, y, z + 2.14), (w + 0.5, d + 0.5, 0.12), rot=(tilt, tilt, turn))
        if k and p.variant != "frame":
            p.box("planks", (x, y - d / 2 - 0.4, z + 0.02), (w * 0.8, 0.9, 0.1), rot=(0, 0, turn))
            p.beam("iron", (x - w * 0.4, y - d / 2 - 0.8, z + 0.7), (x + w * 0.4, y - d / 2 - 0.8, z + 0.7), 0.05, 0.05)
            p.box("lamp_glow", (x - w * 0.35, y - d / 2 - 0.75, z + 1.5), (0.22, 0.22, 0.3))
        z += 2.2
    p.box("planks_dark", (-1.0, -1.8, 1.25), (0.9, 0.1, 1.9))
    p.pipe("iron_rust", [(2.0, 1.2, 0.3), (2.1, 1.2, z * 0.6), (1.7, 1.2, z + 0.7)], 0.14)
    if p.wear < 2 and p.variant != "frame":
        p.gable_roof("iron_rust", (-0.25, 0.1, z), 1.5, 1.4, 0.8, 0.3)
        p.cyl("iron_rust", (0.7, 0.5, z), 0.2, 0.18, 1.5, segs=8)
        p.cone("copper", (0.7, 0.5, z + 1.55), 0.34, 0.25, segs=8)
    if p.wear >= 1 and not p.building_site:
        p.planks([(2.6, -1.4, 1.6, 0.5, 0.1), (-2.5, 0.9, 1.3, 1.0, 0.1), (0.9, -2.4, 1.6, 0.1, 0)][: p.wear + 1], "planks_dark")
        p.box("iron_rust", (2.4, 0.8, 0.5), (1.3, 0.08, 1.1), rot=(0.5, 0.1, 0.6))
    if p.wear == 2:
        p.box("copper", (-0.9, -2.5, 0.4), (2.0, 1.5, 0.08), rot=(0.25, 0.1, 0.3))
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
    if p.variant == "destroyed":
        p.box("planks", (-0.4, 0.2, 0.4), (2.8, 0.12, 1.2), rot=(1.2, 0.1, 0.2))
        p.quad_block("fabric_red", [(-1.9, -1.4, 0.1), (0.2, -1.6, 0.14), (0.6, 0.2, 0.7), (-1.6, 0.4, 0.4)], 0.05)
        p.lathe("copper", (1.2, -0.8, 0.12), [(0.0, 0.0), (0.4, 0.05), (0.55, 0.3), (0.5, 0.55)], segs=12)
        p.planks([(1.6, 0.9, 1.8, 0.4, 0.3), (-1.9, -0.2, 1.6, 1.2, 0.2), (0.4, 1.5, 1.7, -0.2, 0.1)], "planks_dark")
        p.cyl("iron_rust", (-1.0, 1.0, 0.25), 0.2, 0.2, 1.6, segs=8, rot=(math.pi / 2, 0, 0.7))
        return
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.beam("timber", (sx * 1.8, sy * 1.1, 0), (sx * 1.8, sy * 1.1, 2.7 if p.wear < 2 or sx < 0 else 1.6), 0.13, 0.13)
    if p.variant == "scaffold":
        p.scaffolding(2.2, 1.5, 3.2)
        p.materials(3.4, -0.4)
        return
    p.box("planks", (0, -0.85, 1.0), (3.7, 0.7, 0.1))
    p.box("planks_dark", (0, -1.0, 0.5), (3.6, 0.1, 0.95))
    p.box("brick_soot", (0.9, 0.4, 0.5), (1.4, 1.1, 1.0), bevel=0.05)
    p.box("lava", (0.9, -0.17, 0.4), (0.6, 0.05, 0.35))
    if p.variant != "frame":
        p.lathe("copper", (0.9, 0.4, 1.0), [(0.0, 0.0), (0.4, 0.05), (0.55, 0.3), (0.5, 0.55)], segs=12)
        p.cyl("fabric_cream", (0.9, 0.4, 1.45), 0.45, 0.45, 0.03, segs=12)
        for k in range(4):
            p.lathe("fabric_cream", (-1.4 + k * 0.45, -0.85, 1.05), [(0.05, 0.0), (0.14, 0.05), (0.18, 0.14)], segs=8)
    p.cyl("iron_rust", (1.4, 0.7, 1.0), 0.16, 0.14, 2.6 if p.wear < 2 else 1.0, segs=8)
    if p.wear < 2:
        cloth = "fabric_red"
        p.quad_block(cloth, [(-2.1, -1.8, 2.3), (2.1, -1.8, 2.3), (2.1, 1.3, 2.9), (-2.1, 1.3, 2.9)], 0.06)
        if p.variant != "frame":
            for k in range(5):
                p.box("lamp_glow" if k % 2 == 0 else "fabric_cream", (-1.7 + k * 0.85, -1.85, 2.0), (0.26, 0.26, 0.34))
            p.box("planks_dark", (0, -1.75, 3.1), (2.0, 0.1, 0.55))
            p.box("lamp_glow", (0, -1.82, 3.1), (1.5, 0.05, 0.28))
    else:
        p.quad_block("fabric_red", [(-2.1, -1.7, 2.2), (0.0, -1.9, 1.7), (1.9, 0.9, 1.7), (-2.1, 1.3, 2.8)], 0.06)
    if p.wear >= 1 and not p.building_site:
        p.planks([(2.5, -1.0, 1.3, 0.5, 0.1), (-2.4, 0.6, 1.4, 1.0, 0.1)], "planks_dark")
    if p.variant == "frame":
        p.scaffolding(2.2, 1.5, 3.5)


build({"stacked_shack": stacked_shack, "rope_bridge": rope_bridge, "shaft_lift": shaft_lift, "soup_kitchen": soup_kitchen})
