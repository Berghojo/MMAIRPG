"""Destructible harbour pieces of the Hafenviertel: dock crane, cargo shed, signal mast, air cutter on its cradle."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sector_kit import build  # noqa: E402


def dock_crane(p):
    p.box("ashlar_dark", (0, 0, 0.2), (3.4, 3.4, 0.4), bevel=0.06)
    if p.variant == "destroyed":
        p.box("timber", (0, 0, 0.8), (2.0, 2.0, 0.9), rot=(0.1, 0.12, 0.2), bevel=0.05)
        p.beam("iron_rust", (0.6, -0.4, 0.9), (4.4, -3.0, 0.3), 0.36, 0.36)
        p.beam("iron_rust", (0.3, -0.9, 0.9), (4.0, -3.4, 0.3), 0.2, 0.2)
        p.cogwheel("brass", (-1.6, -1.3, 0.55), 0.6, teeth=12, thick=0.2)
        p.planks([(-1.5, 1.4, 2.2, 0.5, 0.4), (1.7, 1.5, 1.8, -0.6, 0.2), (-2.3, 0.2, 1.6, 1.4, 0.1)], "planks")
        p.rubble([(2.0, 0.6, 0.6, 0.4), (-0.4, -2.0, 0.5, 1.2)], "ashlar", "iron_rust")
        return
    if p.variant == "scaffold":
        p.box("timber", (0, 0, 1.0), (2.2, 2.2, 1.2), bevel=0.05)
        p.scaffolding(2.0, 2.0, 4.8)
        p.materials(3.4, -0.6)
        return
    height = 5.4 if p.wear < 2 else 3.4
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.beam("timber", (sx * 1.3, sy * 1.3, 0.3), (sx * 0.8, sy * 0.8, height), 0.3, 0.3)
    for k in range(3 if p.wear < 2 else 2):
        z, w = 1.2 + k * 1.4, 1.2 - k * 0.12
        for sy in (-1, 1):
            p.beam("iron", (-w, sy * w, z), (w, sy * w, z + 1.1), 0.1, 0.1)
            p.beam("timber", (-w, sy * w, z), (w, sy * w, z), 0.14, 0.18)
            p.beam("timber", (sy * w, -w, z), (sy * w, w, z), 0.14, 0.18)
    if p.wear < 2:
        p.cyl("iron", (0, 0, height), 1.15, 1.15, 0.3, segs=16)
        p.box("planks", (0, 0.5, height + 1.2), (1.9, 1.9, 1.8), bevel=0.05)
        p.box("amber_window", (0, -0.47, height + 1.35), (1.2, 0.06, 0.8))
        p.gable_roof("copper", (0, 0.5, height + 2.1), 0.95, 0.95, 0.7, 0.25)
        if p.variant != "frame":
            tip = (0.0, -5.6, height + 3.4) if p.wear == 0 else (0.0, -4.8, height + 0.4)
            for sx in (-1, 1):
                p.beam("iron_rust", (sx * 0.5, -0.4, height + 0.5), (tip[0] + sx * 0.12, tip[1], tip[2]), 0.2, 0.24)
            for k in range(4):
                u = (k + 0.6) / 4.6
                w = 0.5 + (0.12 - 0.5) * u
                p.beam("iron", (-w, -0.4 + (tip[1] + 0.4) * u, height + 0.5 + (tip[2] - height - 0.5) * u), (w, -0.4 + (tip[1] + 0.4) * u, height + 0.5 + (tip[2] - height - 0.5) * u), 0.1, 0.1)
            p.beam("iron", (0, 0.6, height + 2.8), tip, 0.05, 0.05)
            if p.wear == 0:
                p.beam("iron", tip, (tip[0], tip[1], 2.6), 0.05, 0.05)
                p.box("planks_dark", (0, tip[1], 2.1), (1.1, 1.1, 0.9), rot=(0, 0, 0.4), bevel=0.04)
            p.cogwheel("brass", (1.05, 0.2, height + 0.9), 0.5, teeth=12, thick=0.16, axis="X")
    else:
        p.box("planks", (0.4, 0.4, height + 0.4), (1.9, 1.9, 1.5), rot=(0.2, 0.35, 0.2), bevel=0.05)
        p.beam("iron_rust", (0.2, -0.8, height), (1.4, -4.6, 0.3), 0.26, 0.26)
        p.beam("iron_rust", (-0.3, -0.8, height), (1.0, -4.8, 0.3), 0.2, 0.2)
        p.planks([(-1.8, 1.8, 2.0, 0.5, 0.3), (2.0, 1.4, 1.6, -0.6, 0.1)], "planks")
    if p.wear == 1 and not p.building_site:
        p.planks([(-1.9, -1.6, 1.6, 0.5, 0.1), (1.9, 1.7, 1.4, -0.6, 0)], "planks")
        p.box("planks_dark", (0.6, -4.6, 0.4), (1.1, 1.1, 0.8), rot=(0.3, 0.2, 0.4), bevel=0.04)
    if p.variant == "frame":
        p.scaffolding(2.0, 2.0, 6.2)


def cargo_shed(p):
    p.box("ashlar_dark", (0, 0, 0.15), (6.2, 4.6, 0.3), bevel=0.05)
    if p.variant == "destroyed":
        for x, y, h, lean in ((-2.8, -1.9, 1.6, 0.2), (2.8, 1.9, 1.1, -0.3), (-2.8, 1.9, 2.0, 0.1), (0.2, 1.95, 0.9, 0.2)):
            p.beam("timber", (x, y, 0.2), (x + lean, y, h), 0.24, 0.24)
        p.box("planks", (-1.6, 1.9, 0.8), (2.2, 0.12, 1.1))
        p.quad_block("copper", [(-1.8, -1.6, 0.35), (1.6, -1.9, 0.4), (1.9, 0.7, 1.1), (-1.5, 0.9, 0.9)], 0.1)
        p.planks([(2.3, -1.3, 2.4, 0.5, 0.4), (-2.6, -0.4, 2.0, -0.7, 0.3), (0.6, 2.7, 2.2, 0.2, 0.1), (3.4, 0.5, 1.7, 1.2, 0.2)], "planks")
        p.box("planks_dark", (1.9, 1.0, 0.65), (0.9, 0.9, 0.8), rot=(0.1, 0.1, 0.6), bevel=0.04)
        p.cyl("timber", (-3.5, -1.5, 0.35), 0.36, 0.36, 0.9, segs=10, rot=(0, math.pi / 2, 0.4))
        return
    corners = [(sx * 2.8, sy * 1.95) for sx in (-1, 1) for sy in (-1, 1)]
    for x, y in corners + [(-0.95, -1.95), (0.95, -1.95)]:
        p.beam("timber", (x, y, 0.2), (x, y, 3.1), 0.24, 0.24)
    if p.variant == "scaffold":
        p.scaffolding(3.4, 2.5, 3.9, 3)
        p.materials(4.6, -0.8)
        return
    for sy, sx0, sx1 in ((1, -2.8, 2.8), (-1, -2.8, -0.95), (-1, 0.95, 2.8)):
        p.box("planks", ((sx0 + sx1) / 2, sy * 1.95, 1.65), (sx1 - sx0, 0.12, 2.8))
    for sx in (-1, 1) if p.wear < 2 else (-1,):
        p.box("planks", (sx * 2.8, 0, 1.65), (0.12, 3.9, 2.8))
        p.box("amber_window", (sx * 2.88, 0, 1.9), (0.06, 1.1, 0.9))
    for x in (-1.9, 1.9):
        p.box("planks_dark", (x, -2.04, 1.7), (1.3, 0.06, 0.12), rot=(0, 0.7, 0))
        p.box("planks_dark", (x, -2.04, 1.7), (1.3, 0.06, 0.12), rot=(0, -0.7, 0))
    if p.variant != "frame":
        p.box("planks_dark", (-1.4, -2.1, 1.35), (1.1, 0.1, 2.2))
    p.box("planks_dark", (0.3, 0.8, 0.7), (1.0, 1.0, 0.9), rot=(0, 0, 0.2), bevel=0.04)
    p.cyl("timber", (-0.8, 0.6, 0.3), 0.36, 0.36, 0.95, segs=10)
    if p.wear < 2:
        p.gable_roof("copper" if p.variant != "frame" else "planks", (0, 0, 3.1), 2.9, 2.0, 1.5)
        p.box("brass", (0, -2.05, 3.0), (2.2, 0.1, 0.5))
        p.lamp(1.4, -2.7, 0, 2.2)
        p.cogwheel("brass", (0, -2.1, 3.75), 0.4, teeth=10, thick=0.12)
    else:
        p.quad_block("copper", [(-3.2, 2.3, 2.9), (-3.2, 0, 4.5), (0.4, 0, 4.3), (0.6, 2.3, 2.8)], 0.12)
        p.quad_block("copper", [(0.4, -2.6, 0.4), (2.9, -2.4, 0.5), (2.7, -0.4, 2.4), (0.5, -0.6, 2.2)], 0.12)
        p.planks([(3.3, 0.6, 2.4, 0.9, 0.4), (3.5, -1.2, 1.8, -0.5, 0.2), (0.3, -3.2, 1.7, 0.2, 0.1)], "planks")
    if p.wear == 1 and not p.building_site:
        p.box("rock_dark", (1.6, -0.9, 4.05), (1.3, 1.2, 0.1), rot=(0.66, 0, 0.1))
        p.planks([(3.4, -2.2, 1.6, 0.4, 0.1), (-3.3, -2.4, 1.3, 1.0, 0)], "planks")
    if p.variant == "frame":
        p.scaffolding(3.4, 2.5, 4.4, 3)


def harbour_mast(p):
    p.cyl("ashlar_dark", (0, 0, 0), 1.2, 1.1, 0.5, segs=8, smooth=False)
    if p.variant == "destroyed":
        p.cyl("timber", (0, 0, 0.5), 0.26, 0.22, 1.1, segs=9, rot=(0.15, 0.1, 0))
        p.cyl("timber", (0.5, -0.4, 0.3), 0.22, 0.12, 5.6, segs=9, rot=(math.pi / 2 - 0.04, 0, 0.8))
        p.beam("timber", (2.6, -2.0, 0.35), (3.7, -3.6, 0.3), 0.14, 0.14)
        p.quad_block("fabric_red", [(3.2, -2.0, 0.1), (4.3, -2.6, 0.12), (4.5, -3.4, 0.2), (3.4, -3.1, 0.1)], 0.04)
        p.rubble([(-1.3, -0.7, 0.5, 0.4), (1.1, 1.0, 0.4, 1.4)], "ashlar", "iron_rust")
        return
    if p.variant == "scaffold":
        p.cyl("timber", (0, 0, 0.5), 0.26, 0.22, 2.6, segs=9)
        p.scaffolding(1.4, 1.4, 4.6)
        p.materials(2.7, -0.4)
        return
    height = 7.2 if p.wear < 2 else 3.6
    p.cyl("timber", (0, 0, 0.5), 0.28, 0.16, height, segs=10)
    for k in range(3):
        a = k * math.tau / 3
        p.beam("iron", (math.sin(a) * 1.05, math.cos(a) * 1.05, 0.5), (0, 0, min(4.5, height)), 0.04, 0.04)
    if p.wear < 2:
        p.beam("timber", (-1.7, 0, 5.9), (1.7, 0, 5.9 - 0.4 * (p.wear if not p.building_site else 0)), 0.13, 0.13)
        if p.variant != "frame":
            for k, (cloth, x) in enumerate((("fabric_red", -1.5), ("fabric_cream", -0.75), ("fabric_blue", 0.6), ("fabric_green", 1.3))):
                if p.wear and k == 1:
                    continue
                p.quad_block(cloth, [(x - 0.3, -0.02, 5.0), (x + 0.3, -0.02, 5.0), (x + 0.3, 0.02, 5.75), (x - 0.3, 0.02, 5.75)], 0.02)
            p.cyl("brass", (0, 0, 7.6), 0.34, 0.4, 0.12, segs=10)
            p.cyl("lamp_glow", (0, 0, 7.72), 0.24, 0.24, 0.5, segs=10)
            p.cone("copper", (0, 0, 8.22), 0.44, 0.4, segs=10)
        p.torus_ring("brass", (0, 0, 3.2), 0.5, 0.06, segs=16, tube_segs=4)
    else:
        p.beam("timber", (0.1, 0, 4.0), (1.7, -1.8, 0.4), 0.16, 0.16)
        p.quad_block("fabric_blue", [(1.4, -2.2, 0.1), (2.2, -1.9, 0.12), (2.0, -1.2, 0.3), (1.3, -1.4, 0.1)], 0.04)
    if p.wear >= 1 and not p.building_site:
        p.rubble([(-1.4, -0.6, 0.4, 0.4), (1.2, 1.0, 0.35, 1.4)], "ashlar", "iron_rust")
    if p.variant == "frame":
        p.scaffolding(1.4, 1.4, 6.4)


def moored_skiff(p):
    for x in (-2.0, 2.0):
        p.box("timber", (x, 0, 0.3), (0.35, 2.4, 0.5), bevel=0.04)
        for sy in (-1, 1):
            p.beam("timber", (x, sy * 1.1, 0.4), (x, sy * 0.95, 1.3), 0.2, 0.2)

    def hull(sections, mat="planks"):
        for (x0, w0, k0, r0), (x1, w1, k1, r1) in zip(sections[:-1], sections[1:]):
            for sy in (-1, 1):
                low = [(x0, 0, k0), (x1, 0, k1), (x1, sy * w1 * 0.8, (k1 + r1) / 2 - 0.1), (x0, sy * w0 * 0.8, (k0 + r0) / 2 - 0.1)]
                high = [(x0, sy * w0 * 0.8, (k0 + r0) / 2 - 0.1), (x1, sy * w1 * 0.8, (k1 + r1) / 2 - 0.1), (x1, sy * w1, r1), (x0, sy * w0, r0)]
                p.quad_block("copper", low[:: -sy], 0.07)
                p.quad_block(mat, high[:: -sy], 0.07)
                p.beam("brass", (x0, sy * w0, r0 + 0.04), (x1, sy * w1, r1 + 0.04), 0.1, 0.1)

    full = [(-3.4, 0.55, 1.1, 2.4), (-2.0, 1.05, 0.7, 2.0), (0.0, 1.2, 0.6, 1.85), (2.0, 0.95, 0.75, 2.05), (3.5, 0.12, 1.5, 2.7)]
    if p.variant == "destroyed":
        hull([(-3.4, 0.55, 0.3, 1.5), (-2.0, 1.05, 0.2, 1.3), (-0.8, 1.2, 0.2, 1.1)])
        hull([(1.0, 1.0, 0.2, 0.9), (2.2, 0.9, 0.25, 1.1), (3.5, 0.12, 0.6, 1.5)])
        p.planks([(0.1, -1.4, 2.0, 0.4, 0.2), (0.4, 1.3, 1.8, -0.5, 0.3), (-1.4, -1.8, 1.6, 1.0, 0), (2.6, 1.7, 1.6, 0.2, 0.1)], "planks")
        p.quad_block("fabric_cream", [(-0.6, -0.8, 0.12), (0.9, -1.0, 0.16), (1.1, 0.8, 0.4), (-0.4, 0.7, 0.2)], 0.05)
        return
    if p.variant == "scaffold":
        hull(full[:3], "planks_dark")
        p.scaffolding(3.8, 1.7, 3.2, 3)
        p.materials(0.4, -2.7)
        return
    hull(full if p.wear < 2 else full[:4])
    p.quad_block("planks_dark", [(-3.2, -0.5, 1.75), (1.9, -0.8, 1.75), (1.9, 0.8, 1.75), (-3.2, 0.5, 1.75)], 0.07)
    p.box("planks_dark", (-2.3, 0, 2.3), (1.3, 1.2, 0.9), bevel=0.05)
    p.box("amber_window", (-1.63, 0, 2.35), (0.05, 0.7, 0.45))
    if p.wear < 2:
        p.cyl("iron_rust", (-2.4, 0, 2.7), 0.22, 0.2, 1.3, segs=10)
        p.cyl("timber", (0.6, 0, 1.8), 0.11, 0.07, 3.4, segs=8)
        if p.variant != "frame":
            torn = p.wear == 1
            p.quad_block("fabric_cream", [(0.5, -1.4 if not torn else -0.4, 2.7), (0.75, 1.4, 2.7), (0.7, 1.0, 4.8), (0.55, -1.0 if not torn else -0.2, 4.8)], 0.05)
            p.beam("timber", (0.6, -1.5, 2.65), (0.6, 1.5, 2.65), 0.08, 0.08)
            p.beam("timber", (0.6, -1.1, 4.85), (0.6, 1.1, 4.85), 0.07, 0.07)
            for sy in (-1, 1):
                p.cogwheel("brass", (-1.0, sy * 1.35, 1.5), 0.45, teeth=10, thick=0.12)
    else:
        p.cyl("timber", (0.6, 0, 1.8), 0.11, 0.1, 0.9, segs=8)
        p.beam("timber", (0.7, -0.4, 2.2), (3.4, -2.2, 0.3), 0.12, 0.12)
        p.planks([(3.0, 0.6, 1.7, 0.6, 0.2), (2.9, -1.0, 1.5, -0.4, 0.1), (0.5, -1.9, 1.3, 0.2, 0)], "planks")
    if p.wear == 1 and not p.building_site:
        p.box("rock_dark", (1.0, -1.14, 1.4), (0.8, 0.1, 0.6), rot=(0.2, 0, 0.1))
        p.planks([(1.2, -1.9, 1.3, 0.5, 0)], "planks")
    if p.variant == "frame":
        p.scaffolding(3.8, 1.7, 4.0, 3)


build({"dock_crane": dock_crane, "cargo_shed": cargo_shed, "harbour_mast": harbour_mast, "moored_skiff": moored_skiff})
