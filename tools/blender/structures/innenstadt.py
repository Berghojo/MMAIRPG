"""Destructible buildings of the Innenstadt market square: market row, founder monument, warding lantern, pilgrim arch."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sector_kit import build  # noqa: E402


def market_row(p):
    awnings = ("fabric_red", "fabric_cream", "fabric_green")
    for k, cloth in enumerate(awnings):
        x = (k - 1) * 3.05
        gone = p.wear >= 3 or (p.wear == 2 and k == 1)
        torn = p.wear >= 1 and k == 2 or p.wear == 2
        if p.variant == "frame" and k == 2:
            gone = True
        if gone:
            continue
        p.box("planks", (x, -0.35, 0.95), (2.7, 1.1, 0.1))
        p.box("planks_dark", (x, -0.82, 0.48), (2.6, 0.08, 0.9))
        p.box("planks_dark", (x, 0.12, 0.45), (2.6, 0.08, 0.86))
        for sx in (-1, 1):
            p.beam("timber", (x + sx * 1.32, -0.9, 0), (x + sx * 1.32, -0.9, 2.35), 0.11, 0.11)
            p.beam("timber", (x + sx * 1.32, 1.0, 0), (x + sx * 1.32, 1.0, 2.95), 0.11, 0.11)
            p.beam("timber", (x + sx * 1.32, 1.0, 2.9), (x + sx * 1.32, -1.35, 2.15), 0.09, 0.09)
        if not torn:
            p.quad_block(cloth, [(x - 1.5, -1.5, 2.12), (x + 1.5, -1.5, 2.12), (x + 1.5, 1.15, 3.0), (x - 1.5, 1.15, 3.0)], 0.06)
            for s in range(6):
                sx = x - 1.25 + s * 0.5
                p.box("fabric_cream" if s % 2 else cloth, (sx, -1.52, 1.98), (0.5, 0.05, 0.34))
        else:
            p.quad_block(cloth, [(x - 1.5, -1.2, 1.62), (x + 0.2, -1.5, 2.0), (x + 0.7, 1.15, 3.0), (x - 1.5, 1.15, 3.0)], 0.06)
        if k == 0:
            for n, (dx, dy) in enumerate(((-0.9, -0.5), (-0.45, -0.2), (0.1, -0.55), (0.6, -0.25))):
                p.dome("lava" if n == 9 else "copper", (x + dx, dy, 1.0), 0.2, 0.24, segs=10, rings=4)
            p.cyl("timber", (x + 1.0, -0.4, 1.0), 0.2, 0.24, 0.34, segs=10)
        elif k == 1:
            for n in range(5):
                p.cyl("fabric_blue" if n % 2 else "fabric_red", (x - 1.0 + n * 0.45, -0.75, 1.1), 0.13, 0.13, 0.9, segs=9, rot=(-math.pi / 2, 0, 0))
        else:
            for n in range(4):
                p.cyl("brass", (x - 0.9 + n * 0.55, -0.35, 1.0), 0.13, 0.08, 0.36 + 0.07 * (n % 2), segs=10)
        p.box("lamp_glow", (x, -0.95, 1.86), (0.2, 0.2, 0.28))
        p.cone("iron", (x, -0.95, 2.0), 0.2, 0.18, segs=8)
    if p.wear < 3 and p.variant != "frame":
        p.box("timber", (4.35, 0.7, 0.35), (0.6, 0.6, 0.6), rot=(0, 0, 0.2), bevel=0.03)
    if p.wear >= 1 and not p.building_site:
        p.planks([(1.4, -1.9, 1.6, 0.4, 0.1), (3.6, -1.7, 1.2, -0.7, 0), (2.4, 1.5, 1.8, 0.1, 0.2)][: 2 * p.wear])
    if p.wear >= 2 and not p.building_site:
        p.planks([(-0.4, -0.2, 2.2, 0.15, 0.5), (0.5, 0.4, 2.0, -0.6, 0.7), (-1.0, -1.3, 1.5, 1.2, 0.1)], "planks")
        p.quad_block("fabric_cream", [(-1.4, -0.9, 0.12), (0.9, -1.2, 0.18), (1.2, 0.7, 0.5), (-1.1, 0.9, 0.1)], 0.05)
    if p.variant == "destroyed":
        p.planks([(-3.6, 0.2, 2.4, 0.3, 0.6), (-2.4, -0.8, 2.0, -0.4, 0.3), (-3.2, 0.9, 1.7, 1.3, 0.2), (2.9, 0.1, 2.5, -0.25, 0.7), (3.7, -0.6, 1.8, 0.9, 0.2)], "planks_dark")
        p.quad_block("fabric_red", [(-4.4, -1.1, 0.14), (-2.6, -1.4, 0.2), (-2.2, 0.6, 0.62), (-4.1, 0.9, 0.16)], 0.05)
        p.quad_block("fabric_green", [(2.2, -1.2, 0.14), (4.3, -0.9, 0.18), (4.1, 0.8, 0.5), (2.5, 1.0, 0.12)], 0.05)
        for x, y in ((-1.8, -1.6), (1.7, -1.5), (0.2, 1.4)):
            p.box("timber", (x, y, 0.24), (0.5, 0.5, 0.46), rot=(0.3, 0.2, x), bevel=0.03)
    if p.building_site:
        p.scaffolding(4.7, 1.5, 3.3, 3)
        p.materials(-5.6 if p.variant == "scaffold" else 5.9, -0.6)


def founder_monument(p):
    whole = p.wear < 3
    p.steps("ashlar_dark", (0, 0, 0.3), (3.2, 3.2), 2, rise=0.3, tread=0.35)
    if p.variant == "scaffold":
        p.box("ashlar", (0, 0, 0.7), (2.2, 2.2, 0.8), bevel=0.08)
    if whole:
        p.box("ashlar", (0, 0, 1.45), (2.2, 2.2, 2.3), bevel=0.1)
        p.box("ashlar_dark", (0, 0, 0.55), (2.6, 2.6, 0.4), bevel=0.06)
        p.box("ashlar_dark", (0, 0, 2.68), (2.6, 2.6, 0.3), bevel=0.06)
        p.box("brass", (0, -1.13, 1.55), (1.2, 0.06, 0.8))
        for sx in (-1, 1):
            p.lamp(sx * 1.75, -1.75, 0.0, 1.5)
    if p.wear <= 1 and p.variant != "frame":
        p.lathe("copper", (0, 0, 2.8), [(0.85, 0.0), (0.72, 0.5), (0.6, 1.3), (0.62, 1.9), (0.5, 2.25), (0.2, 2.45)], segs=14)
        p.dome("copper", (0, 0, 5.45), 0.3, 0.34, segs=12, rings=5)
        p.dome("copper", (0, 0, 5.45), 0.3, -0.3, segs=12, rings=5)
        p.cyl("iron", (0, 0, 5.66), 0.5, 0.48, 0.07, segs=14)
        p.cyl("iron", (0, 0, 5.7), 0.27, 0.24, 0.5, segs=12)
        p.beam("copper", (0.5, -0.05, 4.8), (1.05, -0.5, 4.1), 0.26, 0.26)
        p.beam("copper", (1.05, -0.5, 4.1), (1.0, -1.0, 4.45), 0.22, 0.22)
        p.cogwheel("brass", (1.0, -1.05, 4.55), 0.42, teeth=10, thick=0.16)
        if p.wear == 0:
            p.beam("copper", (-0.5, -0.05, 4.8), (-0.95, -0.25, 3.9), 0.26, 0.26)
            p.cyl("brass", (-0.98, -0.3, 2.8), 0.05, 0.05, 2.5, segs=7)
            p.dome("lamp_glow", (-0.98, -0.3, 5.3), 0.17, 0.3, segs=8, rings=4)
    if p.wear == 1 and not p.building_site:
        p.cracks([((-0.6, -1.14, 2.4), (-0.2, -1.14, 1.9)), ((-0.2, -1.14, 1.9), (-0.45, -1.14, 1.2)), ((0.7, -1.14, 2.3), (0.9, -1.14, 1.5))])
        p.rubble([(-1.9, -1.5, 0.5, 0.4), (-2.3, -0.4, 0.35, 1.2)], "copper", "ashlar")
    if p.wear == 2:
        p.lathe("copper", (0, 0, 2.8), [(0.85, 0.0), (0.72, 0.5), (0.55, 0.95), (0.25, 1.15)], segs=14)
        p.cracks([((-0.9, -1.14, 2.4), (-0.1, -1.14, 1.5)), ((-0.1, -1.14, 1.5), (-0.5, -1.14, 0.7)), ((0.8, -1.14, 2.2), (0.3, -1.14, 1.2))])
        p.rubble([(-2.0, -1.7, 0.7, 0.4), (1.9, -1.9, 0.6, 1.1), (2.3, 0.6, 0.8, 2.0), (-2.4, 0.9, 0.5, 0.2)])
        p.cyl("copper", (-1.0, -2.4, 0.45), 0.5, 0.4, 1.5, segs=12, rot=(0, math.pi / 2, 0.4))
    if p.variant == "destroyed":
        p.box("ashlar", (0.15, 0.1, 0.72), (2.1, 2.0, 0.9), rot=(0.06, 0.1, 0.1), bevel=0.1)
        p.rubble([(-1.7, -1.5, 0.9, 0.4), (1.5, -1.8, 0.8, 1.1), (2.1, 0.5, 1.0, 2.0), (-2.2, 0.8, 0.7, 0.2), (0.4, 1.9, 0.9, 0.9), (-0.8, 2.1, 0.6, 1.8), (0.2, -2.4, 0.6, 2.6)])
        p.cyl("copper", (-1.2, -2.5, 0.5), 0.6, 0.45, 2.2, segs=12, rot=(0, math.pi / 2, 0.35))
        p.dome("copper", (1.7, -2.6, 0.28), 0.3, 0.32, segs=10, rings=4)
        p.cogwheel("brass", (2.6, -1.4, 0.35), 0.42, teeth=10, thick=0.16)
    if p.building_site:
        p.scaffolding(2.3, 2.3, 6.2 if p.variant == "frame" else 3.6)
        p.materials(3.7, -1.0)


def warding_lantern(p):
    p.cyl("ashlar_dark", (0, 0, 0), 1.1, 1.0, 0.35, segs=8, smooth=False)
    p.cyl("ashlar", (0, 0, 0.35), 0.8, 0.7, 0.45, segs=8, smooth=False)
    if p.variant == "destroyed":
        p.cyl("iron", (0.2, 0, 0.7), 0.17, 0.14, 0.9, segs=8, rot=(0.25, 0.3, 0))
        p.cyl("iron", (0.7, -0.4, 0.25), 0.15, 0.12, 2.9, segs=8, rot=(math.pi / 2 - 0.05, 0, 0.9))
        p.box("iron", (3.0, -2.2, 0.4), (0.9, 0.9, 0.8), rot=(0.5, 0.4, 0.8))
        p.rubble([(1.4, 0.7, 0.5, 0.4), (-1.3, -0.8, 0.45, 1.5), (2.2, -2.9, 0.3, 0.7)], "sapphire_glow", "ashlar")
        return
    if p.variant == "scaffold":
        p.scaffolding(1.4, 1.4, 4.4)
        p.materials(2.6, -0.4)
        return
    p.lathe("iron", (0, 0, 0.8), [(0.42, 0.0), (0.2, 0.3), (0.13, 0.7), (0.11, 2.6), (0.24, 2.75), (0.1, 2.9)], segs=10)
    lean = 0.0 if p.wear < 2 else 0.14
    top = 3.75
    for k in range(4):
        a = k * math.pi / 2 + math.pi / 4
        p.beam("brass", (math.sin(a) * 0.42 + lean, math.cos(a) * 0.42, top), (math.sin(a) * 0.5 + lean, math.cos(a) * 0.5, top + 1.05), 0.07, 0.07)
        p.beam("iron", (math.sin(a) * 0.15, math.cos(a) * 0.15, 3.3), (math.sin(a) * 0.62 + lean, math.cos(a) * 0.62, top), 0.06, 0.06)
    p.cyl("iron", (lean, 0, top - 0.08), 0.52, 0.56, 0.12, segs=8)
    p.cone("copper", (lean, 0, top + 1.05), 0.74, 0.7, segs=8, smooth=False)
    p.cyl("brass", (lean, 0, top + 1.7), 0.06, 0.02, 0.45, segs=6)
    p.torus_ring("brass", (lean, 0, top + 0.55), 0.86, 0.035, segs=24, tube_segs=4, rot=(0.5, 0, 0))
    if p.wear < 2 and p.variant != "frame":
        p.cyl("sapphire_glow", (lean, 0, top + 0.08), 0.3, 0.2, 0.85, segs=8)
    if p.wear >= 1 and not p.building_site:
        p.rubble([(1.4, -0.6, 0.35, 0.4), (-1.2, 0.9, 0.3, 1.5)][: p.wear], "iron", "ashlar")
        p.cracks([((0.45, -0.62, 0.78), (0.2, -0.75, 0.4))])
    if p.variant == "frame":
        p.scaffolding(1.4, 1.4, 5.2)


def pilgrim_arch(p):
    def pier(x, height, broken=False):
        p.box("ashlar_dark", (x, 0, 0.4), (2.0, 2.2, 0.8), bevel=0.08)
        p.box("ashlar", (x, 0, 0.8 + height / 2), (1.5, 1.6, height), bevel=0.08)
        if not broken:
            p.box("ashlar_dark", (x, 0, 0.8 + height), (1.9, 2.0, 0.35), bevel=0.06)
            p.window(x, -0.82, 1.6, 0.8, 2.2, 0.0, "sapphire_glow", "brass", pointed=True)
        else:
            p.box("ashlar", (x + 0.2, 0.1, 0.9 + height), (1.0, 1.1, 0.5), rot=(0.2, 0.15, 0.3), bevel=0.06)

    if p.variant == "destroyed":
        pier(-3.1, 1.2, True)
        pier(3.1, 0.8, True)
        p.rubble([(-1.6, -0.6, 1.1, 0.4), (-0.6, 0.7, 0.9, 1.2), (0.5, -0.8, 1.0, 2.2), (1.5, 0.4, 1.1, 0.9), (0.2, 1.6, 0.7, 0.3), (-1.8, 1.5, 0.6, 2.0), (1.9, -1.7, 0.7, 1.6), (4.4, -1.0, 0.6, 0.5)])
        p.cone("copper", (0.6, -1.9, 0.3), 0.4, 1.2, segs=8)
        return
    if p.variant == "scaffold":
        pier(-3.1, 1.6, True)
        pier(3.1, 1.2, True)
        p.scaffolding(4.3, 1.5, 4.6, 3)
        p.materials(0, -2.3)
        return
    pier(-3.1, 4.2)
    pier(3.1, 4.2 if p.wear < 2 else 2.8, p.wear >= 2)
    if p.wear < 2:
        p.arch("ashlar", (0, 0, 5.1), 6.4, 2.6, 1.6, 0.8, segs=14, pointed=True)
        if p.variant != "frame":
            p.box("ashlar_dark", (0, 0, 8.15), (2.4, 1.5, 0.5), bevel=0.06)
            p.cone("copper", (0, 0, 8.4), 0.7, 1.9, segs=8, smooth=False)
            p.torus_ring("brass", (0, -0.9, 6.7), 0.75, 0.07, segs=22, tube_segs=5, rot=(math.pi / 2, 0, 0))
            p.dome("lamp_glow", (0, -0.9, 6.55), 0.24, 0.45, segs=9, rings=4)
            for sx in (-1, 1):
                p.cone("copper", (sx * 3.1, 0, 5.35), 0.85, 1.7, segs=8, smooth=False)
                p.banner((sx * 3.1, -0.95, 3.9), 0.9, 2.2)
    if p.wear == 1 and not p.building_site:
        p.cracks([((-2.6, -0.84, 4.8), (-2.9, -0.84, 3.6)), ((2.7, -0.84, 4.6), (3.3, -0.84, 4.0))])
        p.rubble([(1.4, -1.3, 0.5, 0.4), (4.4, -1.2, 0.45, 1.5)])
    if p.wear == 2:
        for k, (x, z, turn) in enumerate(((-2.1, 5.9, 0.7), (-1.5, 6.7, 0.95), (-0.8, 7.2, 1.15))):
            p.box("ashlar", (x, 0, z), (1.1, 1.5, 0.8), rot=(0, turn - 1.57, 0), bevel=0.06)
        p.rubble([(0.8, -0.7, 1.1, 0.4), (1.7, 0.5, 0.9, 1.5), (-0.4, 0.9, 0.7, 2.4), (4.4, -1.4, 0.7, 0.3), (2.1, -1.7, 0.6, 1.0)])
    if p.variant == "frame":
        p.scaffolding(4.3, 1.5, 7.6, 3)


build({"market_row": market_row, "founder_monument": founder_monument, "warding_lantern": warding_lantern, "pilgrim_arch": pilgrim_arch})
