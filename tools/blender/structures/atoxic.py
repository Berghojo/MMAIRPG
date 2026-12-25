"""Destructible works around Atoxic's reactor cathedral: cooling pump, aether conduit, service bridge, regulator tower."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sector_kit import build  # noqa: E402


def cooling_pump(p):
    p.box("ashlar_dark", (0, 0, 0.2), (4.2, 4.0, 0.4), bevel=0.06)
    glow = "neon_teal" if p.wear < 2 else "lava"
    if p.variant == "destroyed":
        p.lathe("iron_rust", (-0.4, 0.2, 0.4), [(1.4, 0), (1.35, 0.8), (1.0, 1.1), (0.9, 0.6), (0.0, 0.5)], segs=14)
        p.cyl("lava", (-0.4, 0.2, 0.9), 0.8, 0.8, 0.08, segs=12)
        p.cogwheel("brass", (1.7, -1.5, 0.5), 0.8, teeth=14, thick=0.2, axis="Z")
        p.cyl("copper", (0.8, 1.2, 0.5), 0.26, 0.26, 2.0, segs=10, rot=(math.pi / 2, 0, 1.1))
        p.rubble([(-2.2, -1.3, 0.6, 0.4), (2.4, 0.8, 0.6, 1.2), (-0.2, -2.3, 0.5, 2.0), (-1.8, 1.9, 0.5, 0.8)], "iron_rust", "copper")
        return
    if p.variant == "scaffold":
        p.lathe("iron_rust", (0, 0, 0.4), [(1.4, 0), (1.4, 0.9), (1.1, 0.9), (1.1, 0)], segs=14)
        p.scaffolding(2.3, 2.2, 3.8)
        p.materials(3.7, -0.6)
        return
    p.lathe("copper", (0, 0, 0.4), [(1.4, 0), (1.5, 0.3), (1.5, 1.5), (1.2, 2.0), (0.6, 2.2)] if p.wear < 2 else [(1.4, 0), (1.5, 0.3), (1.45, 1.2), (1.2, 1.3)], segs=16)
    for z in (0.8, 1.7):
        p.torus_ring("brass", (0, 0, z), 1.52, 0.08, segs=22, tube_segs=5)
    for k in range(6):
        a = k * math.tau / 6 + 0.3
        p.box(glow, (math.sin(a) * 1.5, -math.cos(a) * 1.5, 1.25), (0.3, 0.06, 0.6), rot=(0, 0, a))
    if p.wear < 2:
        p.cyl("iron", (0, 0, 2.5), 0.4, 0.4, 0.7, segs=12)
        if p.variant != "frame":
            p.wheel((0, 0, 3.3), 1.05, (0, 0, 0), "brass")
            for k in range(6):
                a = k * math.tau / 6
                p.box("copper", (math.sin(a) * 0.62, math.cos(a) * 0.62, 3.3), (0.4, 0.75, 0.05), rot=(0.3, 0, -a))
    for sx in (-1, 1):
        if p.wear == 2 and sx > 0:
            p.cyl("copper", (1.7, -1.9, 0.3), 0.2, 0.2, 1.7, segs=10, rot=(math.pi / 2, 0, 0.5))
            continue
        p.pipe("copper", [(sx * 1.4, 0.6, 0.9), (sx * 2.0, 0.9, 1.0), (sx * 2.0, 1.7, 0.3)], 0.2, 10)
        p.wheel((sx * 1.75, -0.2, 1.2), 0.28, (0, math.pi / 2, 0), "iron_rust")
    if p.wear >= 1 and not p.building_site:
        p.cracks([((-0.8, -1.3, 1.8), (-0.4, -1.5, 1.2)), ((-0.4, -1.5, 1.2), (-0.7, -1.35, 0.7))], "neon_teal" if p.wear == 1 else "lava")
        p.rubble([(2.3, -1.3, 0.4, 0.4), (-2.3, 1.2, 0.4, 1.2)], "iron_rust", "copper")
    if p.variant == "frame":
        p.scaffolding(2.3, 2.2, 4.2)


def aether_conduit(p):
    glow = "neon_teal"

    def pylon(x, height, lean=0.0):
        p.box("ashlar_dark", (x, 0, 0.2), (1.5, 2.0, 0.4), bevel=0.05)
        for sy in (-1, 1):
            p.beam("iron_rust", (x, sy * 0.7, 0.3), (x + lean, sy * 0.45, height), 0.24, 0.24)
        p.box("brass", (x + lean, 0, height), (0.5, 1.5, 0.22), bevel=0.04)

    if p.variant == "destroyed":
        pylon(-3.4, 1.5, 0.3)
        pylon(3.4, 1.0, -0.2)
        p.cyl("copper", (-2.6, 0.3, 0.8), 0.45, 0.45, 2.2, segs=12, rot=(0, math.pi / 2 + 0.35, 0.2))
        p.cyl("copper", (0.9, -0.9, 0.45), 0.45, 0.45, 2.0, segs=12, rot=(0, math.pi / 2, -0.4))
        p.cyl("lava", (-0.65, 0.68, 0.18), 0.5, 0.5, 0.05, segs=12)
        p.rubble([(0.2, 1.4, 0.5, 0.3), (2.0, 1.2, 0.5, 1.2), (-1.4, -1.5, 0.45, 2.2)], "copper", "iron_rust")
        return
    pylon(-3.4, 3.0)
    pylon(3.4, 3.0 if p.wear < 2 else 1.9, 0.0 if p.wear < 2 else 0.25)
    if p.variant == "scaffold":
        p.scaffolding(4.2, 1.4, 3.8, 3)
        p.materials(0, -2.4)
        return
    if p.wear < 2:
        p.cyl("copper", (-4.3, 0, 3.55), 0.46, 0.46, 8.6 if p.variant != "frame" else 5.2, segs=14, rot=(0, math.pi / 2, 0))
        for k in range(7 if p.variant != "frame" else 4):
            x = -3.9 + k * 1.3
            p.torus_ring("brass", (x, 0, 3.55), 0.5, 0.08, segs=18, tube_segs=4, rot=(0, math.pi / 2, 0))
            if k < 6 and not (p.wear and k in (2, 3)) and p.variant != "frame":
                p.box(glow, (x + 0.65, -0.45, 3.55), (0.8, 0.06, 0.26))
                p.box(glow, (x + 0.65, 0.45, 3.55), (0.8, 0.06, 0.26))
        p.wheel((-1.9, -0.75, 3.55), 0.3, (math.pi / 2, 0, 0))
    else:
        p.cyl("copper", (-4.3, 0, 3.55), 0.46, 0.46, 3.0, segs=14, rot=(0, math.pi / 2, 0))
        p.torus_ring("brass", (-1.35, 0, 3.55), 0.5, 0.08, segs=18, tube_segs=4, rot=(0, math.pi / 2, 0))
        p.cyl("lava", (-1.32, 0, 3.55), 0.4, 0.4, 0.05, segs=12, rot=(0, math.pi / 2, 0))
        p.cyl("copper", (0.0, -0.6, 0.45), 0.45, 0.45, 2.4, segs=12, rot=(0, math.pi / 2 - 0.1, 0.3))
        p.cyl("copper", (3.6, 0, 2.4), 0.46, 0.46, 1.2, segs=12, rot=(0, math.pi / 2, 0))
    if p.wear >= 1 and not p.building_site:
        p.rubble([(0.2, 1.4, 0.4, 0.3), (1.6, -1.4, 0.4, 1.2)], "copper", "iron_rust")
        p.cracks([((-0.9, -0.47, 3.75), (-0.4, -0.47, 3.4)), ((-0.4, -0.47, 3.4), (0.1, -0.47, 3.6))], "lava") if p.wear == 1 else None
    if p.variant == "frame":
        p.scaffolding(4.2, 1.4, 4.4, 3)


def service_bridge(p):
    def tower(x, height, lean=0.0):
        for sx in (-0.35, 0.35):
            for sy in (-1, 1):
                p.beam("iron_rust", (x + sx, sy * 1.05, 0.2), (x + sx + lean, sy * 0.95, height), 0.16, 0.16)
        for k in range(int(height)):
            p.box("iron", (x + lean * (k + 0.6) / max(height, 1), 0, 0.6 + k), (0.7, 1.9, 0.06))
        p.box("ashlar_dark", (x, 0, 0.15), (1.4, 2.8, 0.3), bevel=0.05)

    if p.variant == "destroyed":
        tower(-3.4, 1.8, 0.4)
        tower(3.4, 1.1, -0.2)
        p.box("iron_rust", (-0.9, 0.2, 0.75), (3.9, 1.9, 0.16), rot=(0.05, 0.28, 0.1))
        p.beam("brass", (1.2, -1.1, 0.4), (3.0, 1.0, 0.5), 0.08, 0.08)
        p.rubble([(1.6, 1.4, 0.5, 0.3), (0.9, -1.6, 0.5, 1.2), (4.6, 0.8, 0.45, 2.2)], "iron_rust", "ashlar_dark")
        return
    tower(-3.4, 3.6)
    tower(3.4, 3.6 if p.wear < 2 else 2.2)
    if p.variant == "scaffold":
        p.scaffolding(4.2, 1.6, 4.4, 3)
        p.materials(0, -2.6)
        return
    if p.wear < 2:
        p.box("iron", (0, 0, 3.7), (8.0, 2.0, 0.16))
        for sy in (-1, 1):
            p.box("iron_rust", (0, sy * 1.0, 3.55), (8.0, 0.16, 0.36))
            if p.variant == "frame":
                continue
            for k in range(7):
                if p.wear and sy < 0 and k in (3, 4):
                    continue
                p.beam("brass", (-3.9 + k * 1.3, sy * 1.0, 3.75), (-3.9 + k * 1.3, sy * 1.0, 4.8), 0.06, 0.06)
            if not (p.wear and sy < 0):
                p.beam("brass", (-3.9, sy * 1.0, 4.8), (3.9, sy * 1.0, 4.8), 0.07, 0.07)
                p.beam("brass", (-3.9, sy * 1.0, 4.3), (3.9, sy * 1.0, 4.3), 0.04, 0.04)
        if p.variant != "frame":
            for x in (-3.4, 3.4):
                p.box("neon_teal", (x, -1.12, 3.0), (0.5, 0.08, 0.9))
            p.box("iron_rust", (0.6, 0.4, 4.2), (0.9, 0.7, 0.9), bevel=0.05)
            p.wheel((0.6, 0.0, 4.3), 0.26, (math.pi / 2, 0, 0))
    else:
        p.box("iron", (-2.0, 0, 3.4), (4.0, 2.0, 0.16), rot=(0, 0.16, 0))
        p.box("iron", (1.5, -0.2, 1.4), (3.6, 1.9, 0.16), rot=(0.08, -0.3, 0.1))
        p.beam("brass", (-3.9, 1.0, 4.6), (-0.2, 1.0, 3.9), 0.07, 0.07)
    if p.wear >= 1 and not p.building_site:
        p.rubble([(1.6, 1.6, 0.4, 0.3), (0.6, -1.7, 0.4, 1.2)], "iron_rust", "ashlar_dark")
    if p.variant == "frame":
        p.scaffolding(4.2, 1.6, 5.2, 3)


def regulator_tower(p):
    p.cyl("ashlar_dark", (0, 0, 0), 1.6, 1.5, 0.5, segs=10, smooth=False)
    if p.variant == "destroyed":
        p.lathe("iron_rust", (0, 0, 0.5), [(1.0, 0), (0.95, 0.9), (0.75, 1.1), (0.7, 0.3), (0, 0.25)], segs=12)
        p.cyl("iron_rust", (1.2, -0.9, 0.75), 0.7, 0.55, 3.0, segs=12, rot=(math.pi / 2 - 0.12, 0, 0.75))
        p.torus_ring("brass", (-1.6, -1.2, 0.25), 0.9, 0.08, segs=22, tube_segs=5, rot=(0.2, 0.15, 0))
        p.dome("lava", (3.6, -3.4, 0.35), 0.5, 0.6, segs=10, rings=4)
        p.rubble([(-1.7, 0.8, 0.6, 0.4), (1.7, 1.0, 0.5, 1.2), (-0.3, -2.0, 0.45, 2.0)], "iron_rust", "ashlar_dark")
        return
    if p.variant == "scaffold":
        p.lathe("iron_rust", (0, 0, 0.5), [(1.0, 0), (0.95, 1.6), (0.75, 1.6), (0.7, 0)], segs=12)
        p.scaffolding(1.8, 1.8, 4.8)
        p.materials(3.2, -0.5)
        return
    height = 5.6 if p.wear < 2 else 3.2
    p.lathe("iron_rust", (0, 0, 0.5), [(1.0, 0), (0.9, height * 0.4), (0.7, height * 0.8), (0.85, height)], segs=14)
    for k in range(4 if p.wear < 2 else 2):
        z = 1.3 + 1.3 * k
        p.torus_ring("brass", (0, 0, z), 1.05 - 0.06 * k, 0.09, segs=22, tube_segs=5)
    for k in range(4):
        a = k * math.pi / 2
        p.box("neon_teal" if p.wear < 2 else "lava", (math.sin(a) * 0.93, -math.cos(a) * 0.93, 2.0), (0.24, 0.1, 1.6), rot=(0, 0, a))
        p.beam("copper", (math.sin(a + 0.785) * 1.4, math.cos(a + 0.785) * 1.4, 0.4), (math.sin(a + 0.785) * 0.8, math.cos(a + 0.785) * 0.8, height * 0.8), 0.1, 0.1)
    if p.wear < 2:
        p.cyl("brass", (0, 0, 0.5 + height), 1.2, 1.2, 0.18, segs=16)
        if p.variant != "frame":
            p.dome("neon_teal" if p.wear == 0 else "lava", (0, 0, 0.7 + height), 0.8, 1.0, segs=14, rings=6)
            for k in range(6):
                a = k * math.tau / 6
                pts = [(math.sin(a) * r, math.cos(a) * r, 0.7 + height + z) for r, z in ((1.0, 0.0), (0.95, 0.6), (0.5, 1.15), (0.0, 1.35))]
                for q0, q1 in zip(pts[:-1], pts[1:]):
                    p.beam("brass", q0, q1, 0.08, 0.08)
            p.torus_ring("copper", (0, 0, 1.2 + height), 1.5, 0.05, segs=28, tube_segs=4, rot=(0.4, 0.2, 0))
    else:
        p.cyl("lava", (0, 0, 0.5 + height - 0.1), 0.6, 0.6, 0.08, segs=12)
        p.cyl("iron_rust", (1.4, -1.6, 0.6), 0.6, 0.5, 1.8, segs=12, rot=(math.pi / 2, 0, 0.6))
    if p.wear >= 1 and not p.building_site:
        p.cracks([((-0.5, -0.8, 3.4), (-0.2, -0.92, 2.5)), ((-0.2, -0.92, 2.5), (-0.5, -0.85, 1.5))], "lava")
        p.rubble([(-1.8, 0.8, 0.4, 0.4), (1.8, 0.9, 0.4, 1.2)], "iron_rust", "ashlar_dark")
    if p.variant == "frame":
        p.scaffolding(1.8, 1.8, 6.8)


build({"cooling_pump": cooling_pump, "aether_conduit": aether_conduit, "service_bridge": service_bridge, "regulator_tower": regulator_tower})
