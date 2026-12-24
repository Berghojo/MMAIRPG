"""Destructible buildings of the Aussenbezirk: farmhouse, field bridge, wind pump, harvest engine."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sector_kit import build  # noqa: E402


def farmhouse(p):
    p.box("rock", (0, 0, 0.3), (6.6, 5.0, 0.6), bevel=0.08)
    if p.variant == "destroyed":
        p.box("plaster_cream", (-2.6, 0.9, 1.3), (0.4, 2.6, 1.5), rot=(0, 0.06, 0), bevel=0.05)
        p.box("plaster_cream", (1.6, 2.1, 1.0), (2.4, 0.35, 0.9), bevel=0.05)
        p.box("rock", (2.2, 0.9, 1.6), (1.0, 1.0, 2.2), rot=(0.04, 0.05, 0), bevel=0.08)
        p.quad_block("straw", [(-2.4, -1.9, 0.6), (1.0, -2.3, 0.6), (1.6, 0.3, 1.5), (-2.0, 0.5, 1.4)], 0.25)
        for x, y, lift in ((-1.2, 1.2, 0.9), (0.6, -0.9, 0.5), (2.5, -1.5, 0.4)):
            p.planks([(x, y, 2.6, lift * 2, 0.7)], "timber")
        p.quad_block("foliage", [(-3.4, -2.4, 0.1), (-1.6, -3.0, 0.1), (-1.2, -2.0, 0.6), (-2.8, -1.7, 0.5)], 0.2)
        p.rubble([(3.6, -0.9, 0.7, 0.4), (-3.7, 0.2, 0.6, 1.2), (0.4, -3.0, 0.5, 2.0)], "rock", "plaster_cream")
        return
    if p.variant == "scaffold":
        p.box("plaster_cream", (0, 0, 1.1), (5.6, 4.0, 1.0), bevel=0.06)
        p.scaffolding(3.4, 2.6, 4.2, 3)
        p.materials(4.8, -1.0)
        return
    p.box("plaster_cream", (0, 0, 1.9), (5.8, 4.2, 2.6), bevel=0.06)
    for sx in (-1, 0, 1):
        for sy in (-1, 1):
            p.beam("timber", (sx * 2.85, sy * 2.12, 0.6), (sx * 2.85, sy * 2.12, 3.2), 0.2, 0.2)
    for sy in (-1, 1):
        p.box("timber", (0, sy * 2.12, 3.15), (5.9, 0.2, 0.22))
        p.beam("timber", (-2.8, sy * 2.14, 0.8), (-1.6, sy * 2.14, 3.0), 0.14, 0.14)
        p.beam("timber", (2.8, sy * 2.14, 0.8), (1.6, sy * 2.14, 3.0), 0.14, 0.14)
    p.box("planks_dark", (0.75, -2.16, 1.6), (1.0, 0.12, 2.0))
    for x in (-1.1, 2.1):
        p.box("amber_window" if p.wear == 0 else "iron", (x, -2.16, 1.95), (0.8, 0.08, 0.8))
        for sx in (-1, 1):
            p.box("fabric_green", (x + sx * 0.58, -2.18, 1.95), (0.3, 0.06, 0.9))
    if p.variant == "frame":
        for k in range(5):
            x = -2.8 + 1.4 * k
            p.beam("timber", (x, -2.4, 3.1), (x, 0, 5.3), 0.16, 0.16)
            p.beam("timber", (x, 2.4, 3.1), (x, 0, 5.3), 0.16, 0.16)
        p.scaffolding(3.4, 2.6, 5.2, 3)
        return
    if p.wear < 2:
        p.gable_roof("straw", (0, 0, 3.2), 2.9, 2.1, 2.3, 0.5, 0.3)
        for sx in (-1, 1):
            p.quad_block("plaster_cream", [(sx * 2.8, -2.0, 3.2), (sx * 2.8, 2.0, 3.2), (sx * 2.8, 0.1, 5.3), (sx * 2.8, -0.1, 5.3)][:: sx], 0.02)
        p.box("rock", (1.7, 0.8, 5.0), (0.8, 0.8, 2.4), bevel=0.06)
    else:
        p.quad_block("straw", [(-3.3, 2.5, 2.8), (-3.3, 0, 5.4), (0.4, 0, 5.2), (0.2, 2.5, 2.7)], 0.3)
        p.quad_block("straw", [(0.2, -2.9, 0.7), (2.9, -2.6, 0.8), (2.6, -0.6, 3.1), (0.3, -0.5, 3.2)], 0.25)
        for x in (0.9, 2.2):
            p.beam("timber", (x, 2.2, 3.1), (x, 0.2, 5.0), 0.16, 0.16)
        p.box("rock", (1.7, 0.8, 3.9), (0.8, 0.8, 1.4), bevel=0.06)
        p.quad_block("foliage", [(-3.5, -2.3, 0.1), (-1.8, -2.8, 0.1), (-1.6, -2.1, 1.4), (-2.9, -2.1, 1.2)], 0.12)
        p.rubble([(3.7, -0.9, 0.6, 0.4), (-3.7, 0.6, 0.6, 1.2)], "rock", "plaster_cream")
    p.cyl("timber", (-3.2, -1.7, 0), 0.4, 0.4, 0.95, segs=10)
    if p.wear == 1:
        p.box("iron", (-1.0, -1.35, 4.25), (1.4, 0.1, 1.1), rot=(0.83, 0, 0.1))
        p.cracks([((-0.4, -2.12, 2.9), (-0.1, -2.12, 2.1)), ((-0.1, -2.12, 2.1), (-0.5, -2.12, 1.2))])
        p.rubble([(3.6, -0.9, 0.45, 0.4), (-3.7, 0.6, 0.4, 1.2)], "rock", "straw")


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
