"""Destructible pieces of the Innenstadt market square: market row, founder monument, warding lantern, pilgrim arch, stalls, carts, goods and cafe tables."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sector_kit import build  # noqa: E402
from figure_kit import Figure  # noqa: E402
from mathutils import Euler  # noqa: E402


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


FOUNDER_SCALE = 1.86


def founder(p, origin, turn=(0.0, 0.0, 0.0), part="whole", armed=True):
    """The founder in bronze: tailcoat, waistcoat, top hat, a cogwheel in the left hand, a lantern staff in the right.

    `part` picks what still stands: whole, stump (broken above the knee) or torso (what fell off)."""
    f = Figure(p, "copper", origin, FOUNDER_SCALE, turn)
    grown = FOUNDER_SCALE / 1.62
    if part != "torso":
        for sx in (-1, 1):
            top = 0.95 if part == "whole" else 0.55 + 0.05 * sx
            f.limb([(sx * 0.10, -0.01 - 0.03 * sx, 0.05), (sx * 0.095, -0.02 * sx, 0.45), (sx * 0.085, 0.0, top)], [0.060, 0.072, 0.095], 14, rounds=3)
            f.limb([(sx * 0.10, 0.06, 0.055), (sx * 0.11, -0.10, 0.058), (sx * 0.12, -0.20, 0.035)], [0.058, 0.060, 0.040], 10, rounds=3)
        f.draped([(0.32, 0.225, 0.150, 0, 0.075, 0.05), (0.60, 0.205, 0.135, 0, 0.05, 0.04), (0.80, 0.175, 0.120, 0, 0.03, 0.02)][: 2 if part == "stump" else 3], folds=9, segs=44)
    if part == "stump":
        return
    f.draped([(0.78, 0.178, 0.130, 0, 0.015, 0.015), (0.96, 0.170, 0.125, 0, 0.0, 0.01), (1.08, 0.158, 0.118, 0, 0, 0.0), (1.24, 0.188, 0.135, 0, -0.005, 0.0), (1.38, 0.212, 0.130, 0, 0, 0.0),
              (1.46, 0.165, 0.105, 0, 0.005, 0.0), (1.51, 0.078, 0.075, 0, 0, 0.0), (1.58, 0.058, 0.060, 0, 0, 0.0)], segs=44)
    for sx in (-1, 1):
        f.limb([(sx * 0.055, -0.100, 1.47), (sx * 0.105, -0.140, 1.33), (sx * 0.035, -0.142, 1.08)], [0.030, 0.034, 0.012], 8, rounds=3)
        f.limb([(sx * 0.075, 0.03, 1.52), (sx * 0.070, -0.055, 1.50), (sx * 0.020, -0.090, 1.465)], [0.028, 0.026, 0.014], 8, rounds=3)
        f.limb([(sx * 0.035, -0.142, 1.08), (sx * 0.10, -0.140, 0.92), (sx * 0.185, -0.05, 0.62)], [0.014, 0.020, 0.018], 8, rounds=3)
    for k in range(4):
        p.ball("brass", tuple(f.at(0.0, -0.128 - 0.006 * k, 1.12 + 0.065 * k)), (0.045, 0.045, 0.045), detail=1)
    f.limb([(-0.05, -0.135, 1.13), (0.0, -0.150, 1.09), (0.09, -0.135, 1.15)], [0.006, 0.006, 0.006], 6, "brass", rounds=3)
    f.head(1.545, 0.245)
    f.eyes(1.545, 0.245)
    f.locks([[(sx * 0.068, 0.0, 1.70), (sx * 0.080, -0.025 - 0.012 * k, 1.63), (sx * (0.070 - 0.006 * k), -0.055 - 0.015 * k, 1.565)] for sx in (-1, 1) for k in range(3)], 0.021)
    f.locks([[(sx * 0.004, -0.112, 1.622), (sx * 0.032, -0.114, 1.617), (sx * 0.070, -0.095, 1.628)] for sx in (-1, 1)], 0.014)
    f.locks([[(x, 0.070, 1.72), (x * 1.1, 0.098, 1.65), (x, 0.085, 1.56)] for x in (-0.06, -0.03, 0.0, 0.03, 0.06)], 0.026)
    hat = Euler(turn, "XYZ")
    lean = (hat.x, hat.y)
    p.turned("copper", tuple(f.at(0, 0.005, 1.735)), tuple((r * grown, h * grown) for r, h in ((0.155, 0.0), (0.265, 0.010), (0.272, 0.030), (0.165, 0.030), (0.150, 0.20), (0.168, 0.40), (0.158, 0.415), (0.02, 0.42))), segs=26, squash=1.12, yaw=hat.z, lean=lean)
    p.turned("brass", tuple(f.at(0, 0.005, 1.758)), tuple((r * grown, h * grown) for r, h in ((0.168, 0.0), (0.166, 0.065), (0.155, 0.065))), segs=26, squash=1.12, yaw=hat.z, lean=lean)

    f.limb([(0.180, 0.0, 1.40), (0.270, -0.02, 1.24), (0.285, -0.10, 1.09)], [0.064, 0.064, 0.056], 14, rounds=4)
    f.limb([(0.285, -0.10, 1.09), (0.290, -0.21, 1.055), (0.285, -0.29, 1.04)], [0.054, 0.048, 0.050], 12, rounds=3)
    f.hand((0.285, -0.29, 1.04), (0.0, -0.95, 0.05), (0.0, 0.1, 1.0), 0.4)
    if part == "whole":
        gear = f.at(0.285, -0.355, 1.225)
        p.cogwheel("brass", tuple(gear), 0.30, teeth=12, thick=0.12)
    if armed:
        f.limb([(-0.180, 0.0, 1.40), (-0.275, -0.03, 1.27), (-0.315, -0.12, 1.16)], [0.064, 0.064, 0.056], 14, rounds=4)
        f.limb([(-0.315, -0.12, 1.16), (-0.325, -0.20, 1.22), (-0.330, -0.255, 1.26)], [0.054, 0.048, 0.050], 12, rounds=3)
        f.hand((-0.330, -0.255, 1.26), (0.1, -0.9, 0.3), (0.5, 0.2, 0.0), 1.0)
        x, y, _ = f.at(-0.315, -0.335, 0.0)
        z = origin[2]
        p.turned("brass", (x, y, z), ((0.05, 0.0), (0.045, 0.10), (0.032, 0.12), (0.032, 2.74), (0.075, 2.78), (0.060, 2.84)), segs=10)
        p.turned("lamp_glow", (x, y, z + 2.85), ((0.09, 0.0), (0.13, 0.12), (0.12, 0.26), (0.06, 0.32)), segs=8)
        for k in range(4):
            a = k * math.pi / 2 + 0.4
            p.beam("brass", (x + math.cos(a) * 0.10, y + math.sin(a) * 0.10, z + 2.84), (x + math.cos(a) * 0.13, y + math.sin(a) * 0.13, z + 3.14), 0.02, 0.02)
        p.turned("brass", (x, y, z + 3.14), ((0.17, 0.0), (0.10, 0.07), (0.03, 0.10), (0.03, 0.17), (0.005, 0.22)), segs=10)
    else:
        f.limb([(-0.180, 0.0, 1.40), (-0.265, -0.01, 1.28), (-0.280, -0.02, 1.22)], [0.064, 0.062, 0.050], 14, rounds=3)


def founder_monument(p):
    whole = p.wear < 3
    p.steps("ashlar_dark", (0, 0, 0.3), (3.2, 3.2), 2, rise=0.3, tread=0.35)
    if p.variant == "scaffold":
        p.box("ashlar", (0, 0, 0.7), (2.2, 2.2, 0.8), bevel=0.08)
    if whole:
        p.box("ashlar", (0, 0, 1.62), (1.96, 1.96, 1.96))
        p.box("ashlar_dark", (0, 0, 0.50), (2.6, 2.6, 0.36), bevel=0.06)
        p.box("ashlar", (0, 0, 0.76), (2.36, 2.36, 0.22), bevel=0.05)
        p.box("ashlar", (0, 0, 2.55), (2.36, 2.36, 0.14), bevel=0.04)
        p.box("ashlar_dark", (0, 0, 2.71), (2.6, 2.6, 0.22), bevel=0.06)
        for sx in (-1, 1):
            for sy in (-1, 1):
                p.box("ashlar_dark", (sx * 0.98, sy * 0.98, 1.67), (0.30, 0.30, 1.64))
                p.box("brass", (sx * 0.98, sy * 0.98, 2.40), (0.34, 0.34, 0.09))
        for k in range(4):
            yaw = k * math.pi / 2
            out = (math.sin(yaw), -math.cos(yaw))
            p.box("brass", (out[0] * 0.99, out[1] * 0.99, 1.62), (1.38, 0.06, 1.12), rot=(0, 0, yaw))
            p.box("copper", (out[0] * 1.01, out[1] * 1.01, 1.62), (1.24, 0.06, 0.98), rot=(0, 0, yaw))
            axis = "X" if k % 2 else "Y"
            p.cogwheel("brass", (out[0] * 1.05, out[1] * 1.05, 1.80), 0.22, teeth=12, thick=0.05, axis=axis)
            for row, wide in enumerate((0.84, 0.94, 0.60)):
                p.box("brass", (out[0] * 1.045, out[1] * 1.045, 1.46 - 0.10 * row), (wide, 0.02, 0.040), rot=(0, 0, yaw))
        for sx in (-1, 1):
            p.lamp(sx * 1.75, -1.75, 0.0, 1.5)
    if p.wear <= 1 and p.variant != "frame":
        founder(p, (0, 0.16, 2.82), armed=p.wear == 0)
    if p.wear == 1 and not p.building_site:
        p.cracks([((-0.6, -1.0, 2.4), (-0.2, -1.0, 1.9)), ((-0.2, -1.0, 1.9), (-0.45, -1.0, 1.2)), ((0.7, -1.0, 2.3), (0.9, -1.0, 1.5))])
        p.rubble([(-1.9, -1.5, 0.5, 0.4), (-2.3, -0.4, 0.35, 1.2)], "copper", "ashlar")
    if p.wear == 2:
        founder(p, (0, 0.16, 2.82), part="stump")
        p.cracks([((-0.9, -1.0, 2.4), (-0.1, -1.0, 1.5)), ((-0.1, -1.0, 1.5), (-0.5, -1.0, 0.7)), ((0.8, -1.0, 2.2), (0.3, -1.0, 1.2))])
        p.rubble([(-2.0, 1.2, 0.7, 0.4), (2.2, -1.2, 0.6, 1.1), (2.3, 0.6, 0.8, 2.0), (-2.4, 0.4, 0.5, 0.2)])
        founder(p, (-2.1, -2.35, 0.42), (math.pi / 2, 0.15, 1.25), part="torso", armed=False)
    if p.variant == "destroyed":
        p.box("ashlar", (0.15, 0.1, 0.72), (2.1, 2.0, 0.9), rot=(0.06, 0.1, 0.1), bevel=0.1)
        p.box("copper", (0.3, -0.98, 0.95), (1.24, 0.06, 0.6), rot=(0.1, 0.12, 0.1))
        p.rubble([(-1.7, -1.2, 0.9, 0.4), (1.5, -1.8, 0.8, 1.1), (2.1, 0.5, 1.0, 2.0), (-2.2, 0.8, 0.7, 0.2), (0.4, 1.9, 0.9, 0.9), (-0.8, 2.1, 0.6, 1.8), (0.9, -2.6, 0.5, 2.6)])
        founder(p, (-2.2, -2.45, 0.42), (math.pi / 2, 0.15, 1.35), part="torso", armed=False)
        p.cogwheel("brass", (2.6, -1.4, 0.35), 0.42, teeth=12, thick=0.14)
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


def broken(p, boards, crates=()):
    """What lies about once a piece is smashed."""
    p.planks(boards, "planks_dark")
    for x, y, turn in crates:
        p.box("planks", (x, y, 0.2), (0.44, 0.44, 0.4), rot=(0.35, 0.25, turn), bevel=0.02)


def heap(p, mat, x, y, z, radius, rows=2):
    """Fruit piled up in rings: (rows) layers, each smaller than the one below."""
    for row in range(rows):
        ring = radius * (0.68 - 0.34 * row)
        count = max(1, 6 - 3 * row)
        for k in range(count):
            a = 2 * math.pi * k / count + 0.5 * row
            p.dome(mat, (x + math.cos(a) * ring, y + math.sin(a) * ring, z + row * 0.1), 0.085, 0.16, segs=8, rings=3)


def striped_awning(p, cloth, half_x, front, back, low, high):
    stripes = 6
    width = 2 * half_x / stripes
    for k in range(stripes):
        x = -half_x + width * k
        mat = "fabric_cream" if k % 2 else cloth
        p.quad_block(mat, [(x, front, low), (x + width, front, low), (x + width, back, high), (x, back, high)], 0.045)
        p.box(mat, (x + width / 2, front, low - 0.12), (width, 0.04, 0.26))


def booth(p, cloth, half_x=1.45):
    """Table, posts and awning shared by the stalls; returns whether there is still something to lay out."""
    if p.wear >= 3:
        return False
    tilt = 0.10 if p.wear == 2 else 0.0
    p.box("planks", (0, -0.45, 0.92 - tilt), (2 * half_x - 0.1, 1.05, 0.08), rot=(0, tilt * 1.6, 0), bevel=0.01)
    for k in range(7):
        x = -half_x + 0.25 + k * (2 * half_x - 0.5) / 6
        if p.wear < 2 or k % 3:
            p.box("planks_dark", (x, -0.94, 0.46), (0.36, 0.05, 0.84))
    for sx in (-1, 1):
        p.beam("timber", (sx * half_x, -1.0, 0), (sx * half_x, -1.0, 2.2), 0.09, 0.09)
        if p.wear < 2 or sx < 0:
            p.beam("timber", (sx * half_x, 0.95, 0), (sx * half_x, 0.95, 2.75), 0.09, 0.09)
            p.beam("timber", (sx * half_x, 0.95, 2.72), (sx * half_x, -1.15, 2.14), 0.07, 0.07)
    if p.wear == 0 or p.variant == "frame":
        striped_awning(p, cloth, half_x + 0.12, -1.25, 1.02, 2.2, 2.82)
    else:
        p.quad_block(cloth, [(-half_x, -1.1, 1.7), (0.1, -1.2, 2.05), (0.5, 0.95, 2.7), (-half_x, 0.95, 2.76)], 0.05)
    if p.wear == 0:
        p.hanging_lantern((half_x - 0.35, -0.9, 1.72), scale=0.55)
    return p.variant != "frame"


def fruit_stall(p):
    if booth(p, "fabric_green"):
        goods = (("fabric_red", -1.05, -0.65), ("straw", -0.5, -0.65), ("foliage", 0.05, -0.65), ("fabric_red", 0.6, -0.65), ("roof_tile", 1.1, -0.65))
        for k, (mat, x, y) in enumerate(goods):
            if p.wear == 2 and k % 2:
                continue
            p.box("timber", (x, y, 1.0), (0.48, 0.5, 0.12), bevel=0.01)
            heap(p, mat, x, y, 1.04, 0.24, 3 if p.wear == 0 else 1)
        for x in (-0.9, -0.2):
            p.cyl("timber", (x, 0.35, 0), 0.24, 0.27, 0.5, segs=12)
            heap(p, "foliage", x, 0.35, 0.48, 0.24)
        p.beam("iron", (1.0, -0.2, 0.96), (1.0, -0.2, 1.5), 0.03, 0.03)
        p.beam("brass", (0.72, -0.2, 1.48), (1.28, -0.2, 1.48), 0.03, 0.03)
        for x in (0.72, 1.28):
            p.cyl("brass", (x, -0.2, 1.2), 0.06, 0.12, 0.05, segs=10)
    if p.wear >= 1 and not p.building_site:
        for k, (x, y) in enumerate(((-1.2, -1.5), (-0.5, -1.7), (0.3, -1.45), (0.9, -1.75), (1.5, -1.4), (0.0, -2.0))[: 2 * p.wear]):
            p.dome("fabric_red" if k % 2 else "straw", (x, y, 0), 0.085, 0.16, segs=8, rings=3)
    if p.variant == "destroyed":
        broken(p, [(-0.9, -0.3, 1.9, 0.3, 0.4), (0.5, 0.2, 2.1, -0.5, 0.5), (1.0, -0.8, 1.4, 1.1, 0.1), (-0.3, 0.7, 1.6, 0.05, 0.2)], ((-1.3, 0.6, 0.4), (1.3, 0.5, 1.1)))
        p.quad_block("fabric_green", [(-1.4, -0.9, 0.1), (0.4, -1.1, 0.16), (0.7, 0.5, 0.5), (-1.1, 0.6, 0.14)], 0.05)
    if p.building_site:
        p.scaffolding(1.7, 1.25, 2.9, 2)


def pottery_stall(p):
    if booth(p, "fabric_blue"):
        for k, x in enumerate((-1.1, -0.65, -0.2, 0.25, 0.7, 1.1)):
            if p.wear == 2 and k % 2 == 0:
                continue
            mat = ("copper", "brass", "fabric_blue")[k % 3]
            tall = 0.34 + 0.1 * (k % 2)
            p.lathe(mat, (x, -0.55, 0.96), [(0.0, 0.0), (0.08, 0.0), (0.16, tall * 0.4), (0.13, tall * 0.7), (0.06, tall * 0.85), (0.09, tall), (0.0, tall)], segs=12)
        for z in (1.35, 1.75):
            p.box("planks", (0, 0.75, z), (2.5, 0.3, 0.05))
            for k in range(6 if p.wear == 0 else 3):
                p.lathe("brass" if k % 2 else "copper", (-1.0 + k * 0.4, 0.75, z + 0.03), [(0.0, 0.0), (0.06, 0.0), (0.11, 0.1), (0.05, 0.2), (0.07, 0.24), (0.0, 0.24)], segs=10)
        for x in (-1.0, 1.05):
            p.lathe("copper", (x, -1.45, 0), [(0.0, 0.0), (0.14, 0.0), (0.26, 0.26), (0.2, 0.48), (0.12, 0.56), (0.17, 0.64), (0.0, 0.64)], segs=14)
    if p.variant == "destroyed":
        broken(p, [(-0.8, 0.3, 2.0, -0.3, 0.5), (0.6, -0.4, 1.8, 0.4, 0.4), (0.2, 0.8, 1.5, 0.9, 0.1)], ((1.2, 0.7, 0.8),))
        p.quad_block("fabric_blue", [(-0.6, -1.0, 0.1), (1.3, -0.9, 0.14), (1.2, 0.5, 0.45), (-0.4, 0.7, 0.12)], 0.05)
    if p.wear >= 2 and not p.building_site:
        for k, (x, y) in enumerate(((-1.3, -1.4), (-0.6, -1.6), (0.2, -1.4), (0.9, -1.6), (1.4, -1.2))):
            p.cyl("copper" if k % 2 else "brass", (x, y, 0.05), 0.12, 0.05, 0.08, segs=6, rot=(0.6, 0.4 * k, k))
    if p.building_site:
        p.scaffolding(1.7, 1.25, 2.9, 2)


def bakers_cart(p):
    if p.wear < 3:
        lean = 0.0 if p.wear < 2 else 0.16
        p.box("boards_red", (0, 0, 0.86), (1.9, 0.95, 0.5), rot=(0, lean, 0), bevel=0.03)
        p.box("planks", (0, 0, 1.13), (2.0, 1.05, 0.06), rot=(0, lean, 0))
        for sx in (-1, 1):
            if lean and sx > 0:
                p.cyl("timber", (0.9, -0.95, 0.03), 0.42, 0.42, 0.06, segs=16)
                continue
            for sy in (-1, 1):
                p.torus_ring("iron", (sx * 0.6, sy * 0.56, 0.42), 0.4, 0.035, segs=20, tube_segs=6, rot=(math.pi / 2, 0, 0))
                for k in range(4):
                    a = k * math.pi / 4
                    p.beam("timber", (sx * 0.6 - math.cos(a) * 0.38, sy * 0.56, 0.42 - math.sin(a) * 0.38), (sx * 0.6 + math.cos(a) * 0.38, sy * 0.56, 0.42 + math.sin(a) * 0.38), 0.04, 0.04)
        for sx in (-1, 1):
            p.beam("brass", (sx * 0.9, 0.4, 1.1), (sx * 0.9, 0.4, 2.15), 0.05, 0.05)
            p.beam("brass", (sx * 0.9, -0.4, 1.1), (sx * 0.9, -0.4, 2.15), 0.05, 0.05)
        if p.wear < 2:
            striped_awning(p, "fabric_red", 1.1, -0.72, 0.62, 2.12, 2.4)
        if p.variant != "frame":
            for k in range(7 if p.wear == 0 else 3):
                p.cyl("plaster_ochre", (-0.8 + k * 0.24, -0.4, 1.24), 0.07, 0.07, 0.62, segs=8, rot=(-math.pi / 2, 0, 0))
            for k in range(4):
                p.dome("plaster_ochre", (-0.6 + k * 0.4, 0.32, 1.15), 0.15, 0.17, segs=10, rings=4)
        p.pipe("iron", [(0.7, 0.3, 1.1), (0.7, 0.3, 2.0), (0.7, 0.3, 2.75)], 0.07)
        p.cone("iron", (0.7, 0.3, 2.78), 0.16, 0.14, segs=10)
    if p.variant == "destroyed":
        broken(p, [(-0.5, 0.2, 1.7, 0.2, 0.4), (0.4, -0.2, 1.5, -0.6, 0.3), (0.1, 0.6, 1.3, 1.2, 0.1)], ((-0.9, -0.5, 0.5),))
        p.box("boards_red", (0.2, 0.0, 0.3), (1.5, 0.8, 0.12), rot=(0.2, 0.25, 0.3))
        p.torus_ring("iron", (1.0, -0.6, 0.05), 0.4, 0.035, segs=20, tube_segs=6)
    if p.building_site:
        p.materials(0.0, -0.9)


def flower_wagon(p):
    colours = ("fabric_red", "fabric_cream", "fabric_blue", "straw")
    if p.wear < 3:
        for level, (y, z) in enumerate(((-0.55, 0.42), (-0.1, 0.78), (0.35, 1.14))):
            p.box("boards_green", (0, y, z), (2.0, 0.44, 0.08), bevel=0.01)
            p.box("planks_dark", (0, y - 0.21, z + 0.1), (2.0, 0.04, 0.16))
            for sx in (-1, 1):
                p.beam("timber", (sx * 0.94, y, 0), (sx * 0.94, y, z), 0.07, 0.07)
            if p.variant == "frame":
                continue
            for k in range(6):
                if p.wear and (k + level) % (3 if p.wear == 1 else 2) == 0:
                    continue
                x = -0.8 + k * 0.32
                p.cyl("roof_tile", (x, y, z + 0.04), 0.09, 0.12, 0.2, segs=9)
                p.dome("foliage", (x, y, z + 0.22), 0.15, 0.16, segs=8, rings=3)
                for n in range(5):
                    a = n * 1.257 + k
                    p.dome(colours[(k + level) % 4], (x + math.cos(a) * 0.09, y + math.sin(a) * 0.09, z + 0.32 + 0.03 * (n % 2)), 0.05, 0.06, segs=6, rings=2)
        if p.wear == 0:
            p.beam("iron", (-0.98, 0.5, 0), (-0.98, 0.5, 2.1), 0.05, 0.05)
            p.hanging_lantern((-0.98, 0.5, 2.05), scale=0.5)
    if p.wear >= 2 and not p.building_site:
        for k, (x, y) in enumerate(((-0.9, -1.0), (-0.3, -1.2), (0.4, -0.95), (0.9, -1.25))):
            p.cyl("roof_tile", (x, y, 0.1), 0.09, 0.12, 0.2, segs=9, rot=(1.4, 0, k * 1.1))
            p.dome(colours[k], (x + 0.18, y - 0.1, 0), 0.08, 0.08, segs=7, rings=2)
    if p.variant == "destroyed":
        broken(p, [(-0.4, 0.0, 1.8, 0.25, 0.3), (0.5, 0.3, 1.6, -0.4, 0.4), (0.0, -0.5, 1.3, 1.0, 0.1)])
        p.box("boards_green", (0.1, 0.1, 0.22), (1.6, 0.42, 0.07), rot=(0.25, 0.1, 0.5))
    if p.building_site:
        p.materials(0.0, -0.8)


def goods_stack(p):
    if p.wear < 3:
        p.crate((-0.38, 0.28, 0.36), (0.7, 0.7, 0.72))
        p.barrel((0.42, 0.3, 0), radius=0.32, height=0.86)
        p.crate((0.32, -0.42, 0.28), (0.6, 0.6, 0.56), rot=(0, 0, 0.2))
        if p.wear < 2:
            p.crate((-0.36, 0.26, 1.0), (0.56, 0.56, 0.54), rot=(0, 0, 0.35))
            p.sack("fabric_cream", (-0.52, -0.42, 0.0), 0.24, 0.56, yaw=0.3)
            p.sack("straw", (-0.12, -0.60, 0.0), 0.21, 0.46, yaw=-0.5, lean=(0.10, 0.0))
        if p.wear == 0:
            heap(p, "straw", 0.42, 0.3, 0.84, 0.26)
    if p.wear >= 1 and not p.building_site:
        p.planks([(0.9, -0.8, 0.9, 0.6, 0.05), (-0.9, -0.9, 0.8, -0.5, 0.05)])
    if p.variant == "destroyed":
        broken(p, [(-0.2, 0.2, 1.2, 0.4, 0.3), (0.3, -0.1, 1.1, -0.7, 0.3)], ((-0.6, -0.3, 0.7), (0.6, 0.4, 1.4)))
        p.torus_ring("iron", (0.3, -0.7, 0.03), 0.31, 0.022, segs=18, tube_segs=5)
    if p.building_site:
        p.materials(0.0, -0.5)


def cafe_corner(p):
    """Two small round tables with chairs under a big parasol."""
    for sx in (-1, 1):
        if p.wear >= 3 or (p.wear == 2 and sx > 0):
            continue
        p.cyl("iron", (sx * 0.85, 0, 0), 0.22, 0.05, 0.08, segs=12)
        p.cyl("iron", (sx * 0.85, 0, 0.06), 0.04, 0.04, 0.68, segs=8)
        p.cyl("planks", (sx * 0.85, 0, 0.74), 0.42, 0.42, 0.05, segs=18)
        if p.wear == 0:
            p.lathe("brass", (sx * 0.85, 0.05, 0.79), [(0.0, 0.0), (0.08, 0.0), (0.12, 0.08), (0.07, 0.18), (0.0, 0.2)], segs=12)
            for k in (-1, 1):
                p.cyl("fabric_cream", (sx * 0.85 + 0.2 * k, -0.15, 0.79), 0.05, 0.06, 0.07, segs=10)
        for sy in (-1, 1):
            y = sy * 0.78
            p.cyl("boards_red", (sx * 0.85, y, 0.44), 0.2, 0.2, 0.05, segs=12)
            for a in (0.8, 2.4, 3.9, 5.5):
                p.beam("iron", (sx * 0.85 + math.cos(a) * 0.17, y + math.sin(a) * 0.17, 0.44), (sx * 0.85 + math.cos(a) * 0.21, y + math.sin(a) * 0.21, 0), 0.025, 0.025)
            p.torus_ring("iron", (sx * 0.85, y + sy * 0.18, 0.74), 0.19, 0.018, segs=16, tube_segs=5, rot=(math.pi / 2, 0, 0))
    if p.wear < 2:
        p.cyl("ashlar_dark", (0, 0, 0), 0.28, 0.24, 0.16, segs=12)
        p.cyl("timber", (0, 0, 0.12), 0.045, 0.04, 2.6, segs=8)
        for k in range(8):
            a, b = k * math.pi / 4, (k + 1) * math.pi / 4
            rim = [(math.cos(t) * 1.65, math.sin(t) * 1.65, 2.18) for t in (a, b)]
            p.quad_block("fabric_red" if k % 2 else "fabric_cream", [rim[0], rim[1], (math.cos(b) * 0.05, math.sin(b) * 0.05, 2.72), (math.cos(a) * 0.05, math.sin(a) * 0.05, 2.72)], 0.03)
        p.dome("brass", (0, 0, 2.72), 0.07, 0.12, segs=8, rings=3)
    if p.wear >= 2 and not p.building_site:
        p.quad_block("fabric_red", [(-0.2, -0.9, 0.08), (1.4, -0.7, 0.1), (1.2, 0.6, 0.5), (0.0, 0.7, 0.1)], 0.04)
        p.beam("timber", (-0.6, -0.8, 0.06), (1.2, 0.5, 0.3), 0.07, 0.07)
        p.cyl("planks", (1.1, -0.9, 0.1), 0.42, 0.42, 0.05, segs=18, rot=(0.5, 0.2, 0))
    if p.variant == "destroyed":
        broken(p, [(-0.7, 0.2, 1.1, 0.3, 0.2), (-0.9, -0.5, 0.9, -0.8, 0.1)])
        p.torus_ring("iron", (-0.5, 0.8, 0.03), 0.19, 0.018, segs=16, tube_segs=5)
    if p.building_site:
        p.materials(0.0, -0.9)


build({"market_row": market_row, "founder_monument": founder_monument, "warding_lantern": warding_lantern, "pilgrim_arch": pilgrim_arch,
       "fruit_stall": fruit_stall, "pottery_stall": pottery_stall, "bakers_cart": bakers_cart, "flower_wagon": flower_wagon,
       "goods_stack": goods_stack, "cafe_corner": cafe_corner})
