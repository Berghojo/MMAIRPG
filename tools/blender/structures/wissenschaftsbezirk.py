"""Destructible buildings of the Wissenschaftsbezirk: observatory dome, clock pylon, glass laboratory, crystal array."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sector_kit import build  # noqa: E402
from mathutils import Vector  # noqa: E402


def observatory_dome(p):
    p.cyl("ashlar_dark", (0, 0, 0), 3.0, 2.9, 0.4, segs=16, smooth=False)
    if p.variant == "destroyed":
        for k in range(5):
            a = 0.6 + k * 0.62
            p.box("plaster_cream", (math.sin(a) * 2.4, math.cos(a) * 2.4, 0.8 + 0.25 * (k % 3)), (1.4, 0.5, 1.0 + 0.5 * (k % 3)), rot=(0, 0, -a), bevel=0.05)
        p.dome("copper", (-0.9, -1.3, 0.3), 1.5, 0.7, segs=14, rings=4)
        p.cyl("brass", (0.5, 0.2, 0.7), 0.35, 0.28, 2.6, segs=12, rot=(1.25, 0, 0.7))
        p.torus_ring("brass", (1.7, -1.9, 0.35), 0.8, 0.07, segs=20, tube_segs=4, rot=(0.3, 0.2, 0))
        p.rubble([(2.9, -0.4, 0.7, 0.4), (-2.9, 0.4, 0.7, 1.2), (0.4, -2.9, 0.6, 2.0), (1.8, 2.3, 0.6, 0.9)], "plaster_cream", "ashlar_dark")
        return
    if p.variant == "scaffold":
        p.lathe("plaster_cream", (0, 0, 0.4), [(2.6, 0), (2.6, 0.9), (2.2, 0.9), (2.2, 0)], segs=16, smooth=False)
        p.scaffolding(3.1, 3.1, 4.6, 3)
        p.materials(4.5, -1.0)
        return
    p.cyl("plaster_cream", (0, 0, 0.4), 2.6, 2.55, 2.8, segs=16)
    p.torus_ring("brass", (0, 0, 3.25), 2.65, 0.14, segs=28, tube_segs=5)
    p.cyl("ashlar_dark", (0, 0, 0.4), 2.72, 2.72, 0.35, segs=16)
    for k in range(6):
        a = k * math.tau / 6
        if k == 0:
            p.box("planks_dark", (0, -2.6, 1.45), (1.1, 0.14, 2.0))
            p.arch("brass", (0, -2.66, 2.4), 1.4, 0.5, 0.18, 0.14, segs=8)
        else:
            p.window(math.sin(a) * 2.55, -math.cos(a) * 2.55, 1.0, 0.8, 1.7, a, "amber_window" if p.wear == 0 else "iron", "brass")
    if p.wear < 2:
        if p.variant == "frame":
            for k in range(8):
                a = k * math.tau / 8
                pts = [(math.sin(a) * 2.5 * math.cos(t), math.cos(a) * 2.5 * math.cos(t), 3.3 + 2.2 * math.sin(t)) for t in (0, 0.5, 1.0, 1.5)]
                for q0, q1 in zip(pts[:-1], pts[1:]):
                    p.beam("brass", q0, q1, 0.09, 0.09)
        else:
            p.dome("copper", (0, 0, 3.3), 2.5, 2.2, segs=20, rings=6, ribs=8)
            p.box("iron", (0.0, -1.6, 4.7), (0.8, 1.9, 0.9), rot=(-0.75, 0, 0), bevel=0.05)
            p.cyl("brass", (0, -1.2, 4.3), 0.4, 0.34, 3.0 if p.wear == 0 else 1.6, segs=14, rot=(0.85, 0, 0))
            if p.wear == 0:
                p.cyl("sapphire_glow", (0, -3.44, 6.26), 0.3, 0.3, 0.05, segs=14, rot=(0.85, 0, 0))
    else:
        p.lathe("copper", (0, 0, 3.3), [(2.5, 0), (2.4, 0.6), (2.0, 1.2), (1.95, 1.15), (2.3, 0.5), (2.4, 0)], segs=18)
        p.cyl("brass", (-0.3, -0.2, 3.0), 0.4, 0.34, 2.6, segs=14, rot=(0.5, 0.7, 0))
        p.quad_block("copper", [(1.6, -3.3, 0.1), (2.9, -2.6, 0.15), (2.6, -1.9, 0.9), (1.7, -2.4, 0.8)], 0.08)
        p.rubble([(3.0, 0.5, 0.6, 0.4), (-2.9, -1.2, 0.6, 1.2), (0.6, -3.2, 0.5, 2.0)], "plaster_cream", "ashlar_dark")
    if p.wear == 1 and not p.building_site:
        p.cracks([((-1.5, -2.15, 3.0), (-1.2, -2.32, 2.1)), ((-1.2, -2.32, 2.1), (-1.6, -2.1, 1.2)), ((1.9, -1.8, 2.8), (2.1, -1.6, 1.8))])
        p.rubble([(2.9, -1.2, 0.45, 0.4), (-2.9, 0.8, 0.4, 1.4)], "copper", "plaster_cream")
    if p.variant == "frame":
        p.scaffolding(3.1, 3.1, 5.4, 3)


def clock_pylon(p):
    p.box("ashlar_dark", (0, 0, 0.25), (2.3, 2.3, 0.5), bevel=0.08)

    def dial(z, side=0.86, stopped=False):
        for yaw in range(4):
            a = yaw * math.pi / 2
            out = (math.sin(a), -math.cos(a))
            c = (out[0] * side, out[1] * side, z)
            p.cyl("fabric_cream", (out[0] * (side - 0.05), out[1] * (side - 0.05), z), 0.62, 0.62, 0.1, segs=18, rot=(math.pi / 2, 0, a))
            p.torus_ring("brass", c, 0.66, 0.08, segs=20, tube_segs=5, rot=(math.pi / 2, 0, a))
            tip = 0.45
            for angle, reach in ((0.9 if not stopped else 0.1, tip), (2.6 if not stopped else 0.0, 0.32)):
                dx = math.sin(angle) * reach
                p.beam("iron", (c[0] * 1.08, c[1] * 1.08, z), (c[0] * 1.08 + math.cos(a) * dx, c[1] * 1.08 + math.sin(a) * dx, z + math.cos(angle) * reach), 0.05, 0.05)

    if p.variant == "destroyed":
        p.box("plaster_cream", (0, 0, 0.95), (1.5, 1.5, 0.9), rot=(0.05, 0.1, 0.1), bevel=0.08)
        p.box("plaster_cream", (0.9, -2.2, 0.75), (1.5, 2.6, 1.4), rot=(0.12, 0.3, 0.4), bevel=0.08)
        p.cyl("fabric_cream", (2.1, -1.2, 0.2), 0.62, 0.62, 0.1, segs=18, rot=(0.3, 0.2, 0))
        p.torus_ring("brass", (2.1, -1.2, 0.3), 0.66, 0.08, segs=20, tube_segs=5, rot=(0.3, 0.2, 0))
        p.cogwheel("brass", (-1.7, -1.2, 0.35), 0.5, teeth=12, thick=0.16, axis="Z")
        p.rubble([(-1.6, 0.9, 0.6, 0.4), (1.4, 1.2, 0.6, 1.2), (-0.6, -2.4, 0.5, 2.0)], "plaster_cream", "ashlar_dark")
        return
    if p.variant == "scaffold":
        p.box("plaster_cream", (0, 0, 1.3), (1.6, 1.6, 1.6), bevel=0.08)
        p.scaffolding(1.6, 1.6, 4.8)
        p.materials(2.9, -0.5)
        return
    shaft = 5.4 if p.wear < 2 else 3.6
    p.box("plaster_cream", (0, 0, 0.5 + shaft / 2), (1.6, 1.6, shaft), bevel=0.08)
    for z in (1.0, 3.4):
        p.box("brass", (0, 0, z), (1.72, 1.72, 0.12))
    p.box("sapphire_glow", (0, -0.82, 2.2), (0.3, 0.05, 1.6))
    if p.wear < 2:
        dial(4.9, 0.86, p.wear == 1)
        p.box("ashlar_dark", (0, 0, 6.0), (2.0, 2.0, 0.25), bevel=0.05)
        if p.variant != "frame":
            p.cone("copper", (0, 0, 6.1), 1.15, 1.7, segs=8, smooth=False)
            p.torus_ring("brass", (0, 0, 8.0), 0.5, 0.05, segs=18, tube_segs=4, rot=(0.6, 0.3, 0))
            p.dome("sapphire_glow", (0, 0, 7.85), 0.2, 0.3, segs=8, rings=4)
    else:
        p.box("plaster_cream", (0.3, 0.1, 4.3), (1.2, 1.3, 0.8), rot=(0.2, 0.25, 0.2), bevel=0.08)
        p.cyl("fabric_cream", (1.3, -1.7, 0.3), 0.62, 0.62, 0.1, segs=18, rot=(0.9, 0.2, 0.4))
        p.cogwheel("brass", (-1.5, -1.5, 0.35), 0.5, teeth=12, thick=0.16, axis="Z")
        p.rubble([(-1.6, 0.6, 0.5, 0.4), (1.6, 0.9, 0.6, 1.2)], "plaster_cream", "ashlar_dark")
    if p.wear >= 1 and not p.building_site:
        p.cracks([((-0.6, -0.83, 3.6), (-0.2, -0.83, 2.7)), ((-0.2, -0.83, 2.7), (-0.6, -0.83, 1.7)), ((0.83, 0.5, 3.0), (0.83, 0.1, 1.9))])
        p.rubble([(1.7, -0.5, 0.4, 0.4)], "plaster_cream", "brass")
    if p.variant == "frame":
        p.scaffolding(1.6, 1.6, 6.8)


def glass_lab(p):
    p.box("ashlar", (0, 0, 0.2), (6.6, 4.4, 0.4), bevel=0.06)

    def rib(x, height=3.0, rise=1.4):
        for sy in (-1, 1):
            p.beam("brass", (x, sy * 1.9, 0.4), (x, sy * 1.9, height), 0.13, 0.13)
            p.beam("brass", (x, sy * 1.9, height), (x, 0, height + rise), 0.12, 0.12)

    if p.variant == "destroyed":
        for x, h in ((-3.0, 1.4), (-1.0, 0.9), (3.0, 1.8)):
            for sy in (-1, 1):
                p.beam("brass", (x, sy * 1.9, 0.4), (x + 0.2 * sy, sy * 1.7, h), 0.13, 0.13)
        p.quad_block("sapphire_glow", [(-2.6, -1.2, 0.45), (-1.2, -1.6, 0.5), (-0.9, -0.5, 0.8), (-2.2, -0.2, 0.5)], 0.04)
        p.box("planks_dark", (1.0, 0.2, 0.75), (2.4, 0.9, 0.12), rot=(0.1, 0.25, 0.3))
        p.cyl("copper", (0.4, -1.2, 0.6), 0.4, 0.4, 1.1, segs=12, rot=(math.pi / 2, 0, 0.6))
        p.dome("sapphire_glow", (2.2, -1.0, 0.45), 0.4, 0.5, segs=10, rings=4)
        p.rubble([(-3.6, 1.0, 0.5, 0.4), (3.7, -0.7, 0.5, 1.1), (0.0, 2.4, 0.5, 1.8)], "ashlar", "brass")
        return
    if p.variant == "scaffold":
        for x in (-3.0, 0.0, 3.0):
            rib(x, 1.8, 0.0)
        p.scaffolding(3.6, 2.5, 3.8, 3)
        p.materials(4.8, -0.8)
        return
    for k in range(5):
        x = -3.0 + 1.5 * k
        if p.wear < 2 or k < 3:
            rib(x)
    p.beam("brass", (-3.0, 0, 4.4), (3.0 if p.wear < 2 else 0.0, 0, 4.4), 0.16, 0.16)
    for sy in (-1, 1):
        p.box("ashlar", (0, sy * 1.9, 0.75), (6.1, 0.25, 0.7), bevel=0.04)
        p.beam("brass", (-3.0, sy * 1.9, 3.0), (3.0 if p.wear < 2 else 0.0, sy * 1.9, 3.0), 0.12, 0.12)
    if p.variant != "frame":
        for k in range(4):
            x = -2.25 + 1.5 * k
            for sy in (-1, 1):
                broken = p.wear >= 1 and (k + (sy > 0)) % 2 == 0 or p.wear == 2 and k > 1
                if broken:
                    continue
                p.box("sapphire_glow", (x, sy * 1.9, 2.05), (1.3, 0.04, 1.75))
                p.quad_block("sapphire_glow", [(x - 0.65, sy * 1.85, 3.06), (x + 0.65, sy * 1.85, 3.06), (x + 0.65, sy * 0.1, 4.32), (x - 0.65, sy * 0.1, 4.32)][:: sy], 0.03)
        p.box("planks_dark", (0, 0.4, 1.2), (4.0, 0.9, 0.12))
        for k, (x, r) in enumerate(((-1.5, 0.3), (-0.5, 0.22), (0.6, 0.34), (1.5, 0.24))):
            p.lathe("sapphire_glow" if k % 2 else "copper", (x, 0.4, 1.26), [(r * 0.6, 0.0), (r, r), (r * 0.4, 2 * r), (r * 0.3, 2.8 * r)], segs=10)
    if p.wear >= 1 and not p.building_site:
        p.quad_block("sapphire_glow", [(1.0, -2.9, 0.05), (1.9, -3.0, 0.08), (2.1, -2.4, 0.3), (1.2, -2.3, 0.1)], 0.03)
        p.rubble([(3.7, -0.7, 0.4, 1.1), (-3.6, 1.2, 0.4, 0.4)], "ashlar", "brass")
    if p.wear == 2:
        p.beam("brass", (1.5, -1.9, 0.6), (3.0, -2.9, 0.2), 0.13, 0.13)
        p.beam("brass", (3.0, 1.9, 0.6), (2.0, 0.2, 1.4), 0.13, 0.13)
    if p.variant == "frame":
        p.scaffolding(3.6, 2.5, 4.8, 3)


def crystal_array(p):
    p.cyl("ashlar", (0, 0, 0), 1.7, 1.6, 0.35, segs=12, smooth=False)
    if p.variant == "scaffold":
        p.scaffolding(1.9, 1.9, 2.8)
        p.materials(3.2, -0.5)
        return
    crystals = [(0, 0, 2.6, 0.42, 0.0, 0.0), (0.9, 0.2, 1.7, 0.3, 0.12, 0.2), (-0.7, 0.6, 1.9, 0.3, -0.2, 0.15), (-0.5, -0.8, 1.5, 0.28, 0.15, -0.2), (0.5, -0.9, 1.3, 0.24, 0.2, 0.2)]
    for k, (x, y, h, r, ax, ay) in enumerate(crystals):
        if p.variant == "frame" and k > 2:
            continue
        if p.wear == 2 and k in (0, 2):
            h *= 0.45
        if p.variant == "destroyed":
            if k < 3:
                p.cyl("sapphire_glow", (x * 1.9, y * 1.9 - 0.4, 0.3), r, r * 0.8, h * 0.6, segs=6, rot=(math.pi / 2 - 0.1, 0, k * 1.9), smooth=False)
            continue
        p.cyl("sapphire_glow", (x, y, 0.3), r, r * 0.86, h * 0.72, segs=6, rot=(ax, ay, 0), smooth=False)
        tip = Vector((math.sin(ay) * h * 0.72 * math.cos(ax), -math.sin(ax) * h * 0.72, h * 0.72 * math.cos(ax) * math.cos(ay)))
        if not (p.wear == 2 and k in (0, 2)):
            p.cone("sapphire_glow", (x + tip.x, y + tip.y, 0.28 + tip.z), r * 0.84, h * 0.28, segs=6, smooth=False)
    if p.variant == "destroyed":
        p.torus_ring("brass", (0.4, -0.3, 0.6), 1.5, 0.08, segs=26, tube_segs=5, rot=(0.25, 0.2, 0))
        p.rubble([(-1.9, 0.3, 0.5, 0.4), (1.9, 0.6, 0.45, 1.3)], "ashlar", "brass")
        return
    for k in range(4):
        a = k * math.pi / 2 + math.pi / 4
        p.beam("brass", (math.sin(a) * 1.4, math.cos(a) * 1.4, 0.3), (math.sin(a) * 1.4, math.cos(a) * 1.4, 1.5), 0.1, 0.1)
    p.torus_ring("brass", (0, 0, 1.5), 1.42, 0.08, segs=26, tube_segs=5, rot=(0.0 if p.wear == 0 else 0.2, 0, 0))
    if p.wear < 2 and p.variant != "frame":
        p.torus_ring("copper", (0, 0, 2.2), 1.05, 0.05, segs=24, tube_segs=4, rot=(0.5, 0.3, 0))
    if p.wear >= 1 and not p.building_site:
        p.rubble([(-1.9, 0.3, 0.35, 0.4), (1.9, 0.6, 0.3, 1.3)], "sapphire_glow", "ashlar")
    if p.variant == "frame":
        p.scaffolding(1.9, 1.9, 3.4)


build({"observatory_dome": observatory_dome, "clock_pylon": clock_pylon, "glass_lab": glass_lab, "crystal_array": crystal_array})
