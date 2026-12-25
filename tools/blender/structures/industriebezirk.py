"""Destructible works of the Industriebezirk: smelting furnace, coal walkway, gantry crane, steam press."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sector_kit import build  # noqa: E402


def steam_furnace(p):
    p.cyl("brick_soot", (0, 0, 0), 2.2, 2.1, 0.5, segs=12, smooth=False)
    if p.variant == "destroyed":
        p.lathe("brick_soot", (0, 0, 0.5), [(1.9, 0), (1.8, 0.7), (1.5, 0.9), (1.4, 0.4), (0.0, 0.3)], segs=12, smooth=False)
        p.cyl("lava", (0, 0, 0.72), 1.2, 1.1, 0.12, segs=12)
        p.cyl("iron_rust", (1.9, -1.4, 0.4), 0.42, 0.36, 2.6, segs=10, rot=(math.pi / 2 - 0.1, 0, 0.7))
        p.rubble([(-2.3, -0.8, 0.9, 0.4), (-1.6, 1.8, 0.7, 1.2), (2.4, 1.0, 0.8, 2.0), (0.5, -2.6, 0.6, 0.9), (-2.6, 1.0, 0.5, 2.5)], "brick_soot", "iron_rust")
        return
    if p.variant == "scaffold":
        p.lathe("brick_soot", (0, 0, 0.5), [(1.9, 0), (1.8, 0.9), (1.5, 0.9), (1.5, 0.0)], segs=12, smooth=False)
        p.scaffolding(2.5, 2.5, 4.4)
        p.materials(3.9, -0.8)
        return
    top = 3.3 if p.wear < 2 else 2.2
    p.lathe("brick_soot", (0, 0, 0.5), [(1.9, 0), (1.85, 1.2), (1.6, top - 0.5), (1.05, top), (0.95, top)], segs=14)
    for z in (0.9, 1.9) if p.wear == 2 else (0.9, 1.9, 2.8):
        p.torus_ring("iron", (0, 0, z), 1.92 - 0.1 * z, 0.09, segs=20, tube_segs=5)
    p.box("iron", (0, -1.86, 1.05), (1.5, 0.3, 1.2), bevel=0.05)
    p.box("lava", (0, -2.0, 1.0), (1.0, 0.08, 0.75))
    for k in range(4):
        p.beam("iron", (-0.45 + k * 0.3, -2.06, 0.62), (-0.45 + k * 0.3, -2.06, 1.38), 0.06, 0.06)
    for sx in (-1, 1):
        p.wheel((sx * 1.95, -0.7, 1.7), 0.3, (0, math.pi / 2, 0))
        p.pipe("copper", [(sx * 1.7, 0.6, 0.7), (sx * 2.15, 0.9, 1.6), (sx * 1.6, 0.8, 2.6)], 0.13)
    if p.wear == 0 or p.variant == "frame":
        p.cyl("iron_rust", (0, 0, 0.5 + top), 0.7, 0.55, 2.4, segs=12)
        p.torus_ring("brass", (0, 0, 2.9 + top), 0.6, 0.1, segs=16, tube_segs=5)
        p.cyl("lava", (0, 0, 2.86 + top), 0.45, 0.45, 0.05, segs=12)
    if p.wear == 1 and not p.building_site:
        p.cyl("iron_rust", (0, 0, 0.5 + top), 0.7, 0.62, 1.2, segs=12)
        p.cyl("iron_rust", (0.5, 0.1, 1.7 + top), 0.6, 0.55, 1.1, segs=12, rot=(0, 0.5, 0))
        p.cracks([((-1.3, -1.35, 2.6), (-0.9, -1.7, 1.9)), ((-0.9, -1.7, 1.9), (-1.2, -1.55, 1.2))], "lava")
        p.rubble([(2.3, -1.2, 0.45, 0.6), (-2.4, 0.4, 0.4, 1.7)], "brick_soot", "iron_rust")
    if p.wear == 2:
        p.cyl("lava", (0, 0, 0.35 + top), 0.95, 0.95, 0.1, segs=12)
        p.cracks([((-1.3, -1.35, 2.2), (-0.9, -1.75, 1.6)), ((-0.9, -1.75, 1.6), (-1.3, -1.55, 0.8)), ((1.2, -1.45, 2.3), (1.0, -1.65, 1.6)), ((1.7, 0.5, 2.1), (1.85, 0.2, 1.1))], "lava")
        p.cyl("iron_rust", (1.2, -2.7, 0.45), 0.5, 0.45, 2.2, segs=10, rot=(math.pi / 2 - 0.08, 0, 1.2))
        p.rubble([(-2.3, -1.0, 0.7, 0.4), (-1.8, 1.7, 0.6, 1.2), (2.4, 0.8, 0.6, 2.0)], "brick_soot", "iron_rust")
    if p.variant == "frame":
        p.scaffolding(2.5, 2.5, 5.2)


def coal_walkway(p):
    def trestle(x, height, lean=0.0):
        for sy in (-1, 1):
            p.beam("iron_rust", (x + lean, sy * 1.0, 0), (x - lean, sy * 0.8, height), 0.24, 0.24)
        p.beam("iron", (x, -1.0, 0.5), (x, 0.9, height - 0.3), 0.1, 0.1)
        p.beam("iron", (x, 1.0, 0.5), (x, -0.9, height - 0.3), 0.1, 0.1)
        p.box("ashlar_dark", (x, 0, 0.14), (0.9, 2.5, 0.28), bevel=0.04)

    def deck(x0, x1, z0, z1, rails=True):
        p.quad_block("planks_dark", [(x0, -1.0, z0), (x1, -1.0, z1), (x1, 1.0, z1), (x0, 1.0, z0)], 0.12)
        for sy in (-1, 1):
            p.beam("iron_rust", (x0, sy * 0.95, z0 - 0.12), (x1, sy * 0.95, z1 - 0.12), 0.16, 0.26)
            if rails:
                p.beam("brass", (x0, sy * 1.0, z0 + 1.1), (x1, sy * 1.0, z1 + 1.1), 0.06, 0.06)
                for k in range(4):
                    u = (k + 0.5) / 4
                    p.beam("iron", (x0 + (x1 - x0) * u, sy * 1.0, z0 + (z1 - z0) * u), (x0 + (x1 - x0) * u, sy * 1.0, z0 + (z1 - z0) * u + 1.1), 0.05, 0.05)

    if p.variant == "destroyed":
        trestle(-3.6, 1.3, 0.25)
        trestle(3.6, 0.9, -0.2)
        deck(-3.2, -0.6, 1.3, 0.2, False)
        deck(0.7, 3.4, 0.15, 0.8, False)
        p.rubble([(0.2, -1.5, 0.6, 0.3), (-1.2, 1.6, 0.5, 1.1), (1.8, 1.5, 0.45, 2.1), (4.6, -1.3, 0.5, 0.7)], "iron_rust", "ashlar_dark")
        return
    trestle(-3.6, 3.4)
    trestle(3.6, 3.4)
    if p.variant == "scaffold":
        p.scaffolding(4.3, 1.5, 4.2, 3)
        p.materials(0, -2.4)
        return
    if p.wear < 2:
        deck(-4.2, 4.2, 3.4, 3.4, p.wear == 0)
        p.gable_roof("slate", (0, 0, 5.6), 3.9, 1.0, 0.6) if p.variant == "intact" else None
        if p.variant == "intact":
            for sx in (-1, 1):
                for sy in (-1, 1):
                    p.beam("iron", (sx * 3.7, sy * 1.0, 3.5), (sx * 3.7, sy * 1.0, 5.6), 0.1, 0.1)
            p.box("lamp_glow", (0, -1.05, 5.2), (0.25, 0.25, 0.35))
            p.box("iron_rust", (-0.9, 0, 3.95), (1.3, 1.2, 0.8), bevel=0.08)
            p.cogwheel("brass", (2.0, -1.12, 3.6), 0.45, teeth=10, thick=0.14)
    else:
        deck(-4.2, -0.6, 3.4, 3.2, False)
        deck(0.4, 4.0, 1.1, 3.3, False)
        p.planks([(0.0, -1.6, 1.8, 0.4, 0.1), (-0.9, 1.4, 1.5, 1.3, 0.1), (1.2, 1.7, 1.4, -0.5, 0)], "planks_dark")
    if p.wear == 1 and not p.building_site:
        p.box("iron_rust", (0.6, -1.7, 0.4), (1.2, 1.0, 0.7), rot=(0.4, 0.2, 0.5), bevel=0.08)
        p.planks([(-1.2, -1.6, 1.4, 0.4, 0.1)], "planks_dark")
    if p.variant == "frame":
        p.scaffolding(4.3, 1.5, 5.4, 3)


def gantry_crane(p):
    def leg(x, height):
        for sy in (-1, 1):
            p.beam("iron_rust", (x, sy * 1.2, 0.2), (x, sy * 0.6, height), 0.34, 0.34)
        for k in range(3):
            z = 0.8 + k * (height - 1.2) / 3
            p.beam("iron", (x, -1.1, z), (x, 1.0, z + (height - 1.2) / 3), 0.12, 0.12)
        p.box("ashlar_dark", (x, 0, 0.15), (1.2, 2.9, 0.3), bevel=0.05)
        for sy in (-1, 1):
            p.cyl("iron", (x - 0.2, sy * 1.2, 0.35), 0.3, 0.3, 0.4, segs=12, rot=(0, math.pi / 2, 0))

    if p.variant == "destroyed":
        leg(-3.0, 1.7)
        p.beam("iron_rust", (-2.9, 0.3, 1.6), (2.6, -0.9, 0.5), 0.7, 0.6)
        p.beam("iron_rust", (3.0, 1.2, 0.2), (3.4, 0.9, 1.3), 0.34, 0.34)
        p.box("ashlar_dark", (3.0, 0, 0.15), (1.2, 2.9, 0.3), bevel=0.05)
        p.cogwheel("brass", (0.4, -1.6, 0.6), 0.55, teeth=10, thick=0.2)
        p.rubble([(1.6, 1.4, 0.7, 0.4), (-1.2, -1.5, 0.6, 1.5), (3.9, -1.3, 0.6, 2.2)], "iron_rust", "ashlar_dark")
        return
    leg(-3.0, 5.6)
    leg(3.0, 5.6 if p.wear < 2 else 4.0)
    if p.variant == "scaffold":
        p.scaffolding(3.9, 1.7, 4.8, 3)
        p.materials(0, -2.6)
        return
    if p.wear < 2:
        p.box("iron_rust", (0, 0, 5.9), (7.6, 0.8, 0.7), bevel=0.06)
        for k in range(6):
            p.beam("iron", (-3.2 + k * 1.1, -0.44, 5.6), (-2.7 + k * 1.1, -0.44, 6.2), 0.09, 0.09)
        p.box("iron", (0.9, 0, 6.6), (1.6, 1.3, 0.8), bevel=0.08)
        p.cogwheel("brass", (0.9, -0.8, 6.6), 0.5, teeth=12, thick=0.16)
        if p.variant != "frame":
            low = 2.2 if p.wear == 0 else 0.6
            p.beam("iron", (0.9, 0, low + 0.5), (0.9, 0, 5.6), 0.07, 0.07)
            p.box("iron_rust" if p.wear else "copper", (0.9, 0, low), (1.4, 1.1, 1.0), rot=(0, 0.2 * p.wear, 0.3), bevel=0.08)
            p.box("lava", (0.9, 0, low + 0.5), (1.0, 0.75, 0.06), rot=(0, 0.2 * p.wear, 0.3))
        p.lamp(-3.0, -1.5, 0.2, 2.4)
    else:
        p.beam("iron_rust", (-3.6, 0, 5.9), (3.3, 0, 4.0), 0.7, 0.7)
        p.cyl("copper", (1.0, -1.9, 0.5), 0.6, 0.5, 1.2, segs=10, rot=(0, math.pi / 2, 0.4))
        p.rubble([(-0.6, -1.4, 0.6, 1.5), (3.9, 1.4, 0.6, 2.2)], "iron_rust", "ashlar_dark")
    if p.wear == 1 and not p.building_site:
        p.rubble([(2.0, -1.5, 0.45, 0.5), (-1.8, 1.5, 0.4, 1.5)], "iron_rust", "ashlar_dark")
    if p.variant == "frame":
        p.scaffolding(3.9, 1.7, 6.2, 3)


def machine_press(p):
    p.box("ashlar_dark", (0, 0, 0.2), (3.6, 2.8, 0.4), bevel=0.06)
    if p.variant == "destroyed":
        p.box("iron_rust", (-0.7, 0.2, 0.8), (1.6, 1.5, 0.9), rot=(0.1, 0.25, 0.2), bevel=0.08)
        p.cyl("copper", (0.7, -1.0, 0.7), 0.5, 0.45, 1.9, segs=12, rot=(math.pi / 2 - 0.2, 0.3, 1.1))
        p.cogwheel("brass", (1.9, 0.9, 0.35), 0.7, teeth=12, thick=0.2, axis="Z")
        p.rubble([(-2.1, -1.0, 0.6, 0.4), (0.4, 1.7, 0.5, 1.1), (2.3, -1.1, 0.5, 2.0)], "iron_rust", "ashlar_dark")
        return
    if p.variant == "scaffold":
        p.box("iron_rust", (0, 0, 0.8), (2.2, 1.7, 0.8), bevel=0.08)
        p.scaffolding(2.2, 1.8, 3.8)
        p.materials(3.4, -0.6)
        return
    p.box("iron_rust", (0, 0.1, 0.9), (2.6, 1.9, 1.0), bevel=0.1)
    for sx in (-1, 1):
        p.cyl("iron", (sx * 1.15, 0.1, 1.3), 0.2, 0.2, 2.3 if p.wear < 2 or sx < 0 else 1.2, segs=10)
    if p.wear < 2:
        p.box("iron_rust", (0, 0.1, 3.7), (3.1, 1.6, 0.7), bevel=0.1)
        drop = 0.0 if p.wear == 0 else 0.5
        p.cyl("brass", (0, 0.1, 2.2 - drop), 0.32, 0.32, 1.3, segs=12)
        p.box("iron", (0, 0.1, 2.05 - drop), (1.5, 1.2, 0.4), bevel=0.05)
        if p.variant != "frame":
            p.cyl("copper", (0.8, 0.1, 4.05), 0.5, 0.5, 0.9, segs=12)
            p.dome("copper", (0.8, 0.1, 4.95), 0.5, 0.35, segs=12, rings=4)
            p.cogwheel("brass", (-0.9, -0.85, 3.7), 0.55, teeth=12, thick=0.18)
    else:
        p.box("iron_rust", (-0.3, 0.1, 2.9), (3.0, 1.6, 0.7), rot=(0, 0.45, 0), bevel=0.1)
        p.cyl("copper", (1.7, -1.4, 0.5), 0.5, 0.5, 1.1, segs=12, rot=(math.pi / 2, 0, 0.5))
        p.rubble([(-2.1, -1.0, 0.5, 0.4), (2.2, 1.0, 0.5, 1.1)], "iron_rust", "ashlar_dark")
    p.box("lava", (0, -0.4, 1.44), (0.9, 0.5, 0.08))
    p.wheel((-1.35, -0.5, 1.0), 0.28, (0, math.pi / 2, 0))
    p.pipe("copper", [(1.3, 0.6, 0.6), (1.7, 0.9, 1.6), (1.2, 0.9, 2.6)], 0.11)
    if p.wear >= 1 and not p.building_site:
        p.rubble([(1.9, -1.2, 0.35, 0.4), (-1.9, 1.0, 0.3, 1.1)], "iron_rust", "brass")
        p.cracks([((-0.9, -0.86, 1.3), (-0.4, -0.86, 0.9)), ((0.5, -0.86, 1.2), (0.9, -0.86, 0.6))], "lava")
    if p.variant == "frame":
        p.scaffolding(2.2, 1.8, 5.0)


build({"steam_furnace": steam_furnace, "coal_walkway": coal_walkway, "gantry_crane": gantry_crane, "machine_press": machine_press})
