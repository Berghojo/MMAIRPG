"""Destructible buildings of the Wissenschaftsbezirk: observatory dome, clock pylon, glass laboratory, crystal array."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sector_kit import build  # noqa: E402
from carpentry import Frame, door  # noqa: E402
import foliage_kit as fk  # noqa: E402
from mathutils import Euler, Vector  # noqa: E402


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
    """Glasshouse laboratory: brass ribs with glazing bars, a ridge crest, tiled floor and a bench full of apparatus.
    Glass is opaque in the engine, so the lower panes are only their bars and the bench stays visible."""
    p.box("ashlar", (0, 0, 0.2), (6.6, 4.4, 0.4), bevel=0.06)
    HALF_X, HALF_Y, EAVES, RIDGE = 3.0, 1.9, 3.0, 4.4

    def rib(x, height=EAVES, rise=1.4):
        for sy in (-1, 1):
            p.beam("brass", (x, sy * HALF_Y, 0.4), (x, sy * HALF_Y, height), 0.13, 0.13)
            p.box("brass", (x, sy * HALF_Y, 0.46), (0.24, 0.24, 0.12), bevel=0.02)
            p.lump("brass", (x, sy * HALF_Y, height), (0.24, 0.24, 0.20), detail=2)
            if rise:
                p.beam("brass", (x, sy * HALF_Y, height), (x, 0, height + rise), 0.11, 0.11)
                p.tube("brass", [(x, sy * HALF_Y, height - 0.75), (x, sy * 1.55, height - 0.10), (x, sy * 0.95, height + 0.42)], 0.028, sides=5)

    def flask(x, y, z, r, liquid):
        p.turned("glass_teal", (x, y, z), ((r * 0.5, 0.0), (r, r * 0.6), (r * 0.95, r * 1.1), (r * 0.30, r * 1.9), (r * 0.26, r * 2.7), (r * 0.36, r * 2.8)), segs=14)
        p.turned(liquid, (x, y, z + r * 0.10), ((r * 0.52, 0.0), (r * 1.03, r * 0.52), (r * 1.01, r * 0.86), (0.01, r * 0.88)), segs=14)

    def shard(x, y, z, size, turn, lean):
        bm = p._bm("glass_teal")
        rim = [Vector((-0.5, 0, 0)), Vector((0.45, 0, -0.1)), Vector((0.2, 0, 0.8)), Vector((-0.3, 0, 0.5))]
        spin = Euler((lean, 0, turn), "XYZ").to_matrix()
        near = [bm.verts.new(Vector((x, y, z)) + spin @ (q * size)) for q in rim]
        far = [bm.verts.new(Vector((x, y, z)) + spin @ (q * size + Vector((0, 0.02, 0)))) for q in rim]
        bm.faces.new(near)
        bm.faces.new(far[::-1])
        for k in range(4):
            bm.faces.new((near[k], far[k], far[(k + 1) % 4], near[(k + 1) % 4]))

    if p.variant == "destroyed":
        for x, h in ((-3.0, 1.4), (-1.0, 0.9), (3.0, 1.8)):
            for sy in (-1, 1):
                p.beam("brass", (x, sy * 1.9, 0.4), (x + 0.2 * sy, sy * 1.7, h), 0.13, 0.13)
        for x, y, size, turn, lean in ((-2.4, -1.0, 0.8, 0.3, 1.2), (-1.4, -1.3, 0.6, 1.4, 1.4), (-0.6, 1.0, 0.7, 2.2, 1.1), (1.6, -1.5, 0.5, 0.9, 1.3), (2.4, 0.7, 0.8, 2.9, 0.9), (0.2, -2.6, 0.5, 0.2, 1.5), (3.7, 0.4, 0.4, 1.9, 1.4)):
            shard(x, y, 0.46 if abs(y) < 2 and abs(x) < 3.2 else 0.05, size, turn, lean)
        p.box("planks_dark", (1.0, 0.2, 0.80), (2.4, 0.9, 0.10), rot=(0.1, 0.25, 0.3))
        for sx in (-1, 1):
            p.box("timber", (1.0 + sx * 0.9, 0.2 + sx * 0.3, 0.55), (0.10, 0.10, 0.6), rot=(0.3, 0.6 * sx, 0.3))
        p.cyl("copper", (0.4, -1.2, 0.8), 0.4, 0.4, 1.1, segs=12, rot=(math.pi / 2, 0, 0.6))
        for k in range(3):
            p.torus_ring("brass", (0.4 + 0.19 * k + 0.02, -1.2 - 0.27 * k + 0.02, 0.8), 0.41, 0.03, segs=14, tube_segs=4, rot=(math.pi / 2, 0, 0.6))
        flask(2.2, -1.0, 0.42, 0.34, "sapphire_glow")
        p.beam("brass", (-2.6, 0.4, 0.5), (0.2, 1.4, 1.2), 0.13, 0.13)
        p.rubble([(-3.6, 1.0, 0.5, 0.4), (3.7, -0.7, 0.5, 1.1), (0.0, 2.4, 0.5, 1.8)], "ashlar", "brass")
        return
    if p.variant == "scaffold":
        for x in (-3.0, 0.0, 3.0):
            rib(x, 1.8, 0.0)
        p.scaffolding(3.6, 2.5, 3.8, 3)
        p.materials(4.8, -0.8)
        return
    end = HALF_X if p.wear < 2 else 0.0
    for k in range(5):
        if p.wear < 2 or k < 3:
            rib(-HALF_X + 1.5 * k)
    for row in range(4):
        for k in range(6):
            p.box("ashlar" if (row + k) % 2 else "ashlar_dark", (-2.5 + k, -1.35 + 0.9 * row, 0.405), (0.98, 0.88, 0.03))
    p.beam("brass", (-HALF_X, 0, RIDGE), (end, 0, RIDGE), 0.16, 0.16)
    for k in range(13 if p.wear < 2 else 7):
        x = -HALF_X + 0.5 * k
        p.turned("brass", (x, 0, RIDGE + 0.07), ((0.035, 0.0), (0.015, 0.05), (0.045, 0.12), (0.004, 0.26 if k % 3 else 0.42)), segs=7)
    for sy in (-1, 1):
        p.box("ashlar", (0, sy * HALF_Y, 0.70), (6.1, 0.25, 0.62), bevel=0.04)
        p.box("ashlar_dark", (0, sy * HALF_Y, 1.04), (6.2, 0.34, 0.09), bevel=0.02)
        for z in (EAVES, 1.12):
            p.beam("brass", (-HALF_X, sy * HALF_Y, z), (end, sy * HALF_Y, z), 0.12, 0.12)
        p.tube("copper", [(-HALF_X - 0.1, sy * 2.03, EAVES + 0.02), (end + 0.1, sy * 2.03, EAVES + 0.02)], 0.055, sides=6)
    for sx in (-1, 1):
        if sx > 0 and p.wear >= 2:
            continue
        for y in (-1.27, 1.27):
            p.box("ashlar", (sx * HALF_X, y, 0.70), (0.22, 1.05, 0.62), bevel=0.03)
        for y in (-0.62, 0.62):
            p.beam("brass", (sx * HALF_X, y, 0.4), (sx * HALF_X, y, 3.9), 0.08, 0.08)
        p.beam("brass", (sx * HALF_X, -HALF_Y, 2.55), (sx * HALF_X, HALF_Y, 2.55), 0.09, 0.09)
        p.turned("brass", (sx * HALF_X, 0, RIDGE + 0.05), ((0.08, 0.0), (0.05, 0.12), (0.14, 0.26), (0.05, 0.42), (0.01, 0.75)), segs=10)
    if p.variant != "frame":
        for k in range(4):
            x = -2.25 + 1.5 * k
            for sy in (-1, 1):
                broken = p.wear >= 1 and (k + (sy > 0)) % 2 == 0 or p.wear == 2 and k > 1
                gone = p.wear == 2 and k > 1
                if not gone:
                    for bar in (-0.25, 0.25):
                        p.beam("brass", (x + bar * 1.4, sy * HALF_Y, 1.1), (x + bar * 1.4, sy * HALF_Y, EAVES), 0.035, 0.035)
                        p.beam("brass", (x + bar * 1.4, sy * HALF_Y, EAVES + 0.04), (x + bar * 1.4, 0, RIDGE + 0.04), 0.035, 0.035)
                    p.beam("brass", (x - 0.7, sy * HALF_Y, 2.35), (x + 0.7, sy * HALF_Y, 2.35), 0.035, 0.035)
                    p.beam("brass", (x - 0.7, sy * HALF_Y / 2, 3.74), (x + 0.7, sy * HALF_Y / 2, 3.74), 0.035, 0.035)
                if broken:
                    if not gone:
                        shard(x - 0.35, sy * HALF_Y, 1.15, 0.55, 0.0, 0.0)
                        shard(x + 0.40, sy * HALF_Y, 1.15, 0.38, 0.1, 0.0)
                    continue
                p.box("glass_teal", (x, sy * HALF_Y, 2.65), (1.37, 0.03, 0.58))
                p.quad_block("glass_teal", [(x - 0.68, sy * 1.86, 3.03), (x + 0.68, sy * 1.86, 3.03), (x + 0.68, sy * 0.08, 4.33), (x - 0.68, sy * 0.08, 4.33)][:: sy], 0.025)
        for sx in (-1, 1):
            if p.wear == 0 or sx < 0 and p.wear == 1:
                for y in (-1.26, 1.26):
                    p.box("glass_teal", (sx * HALF_X, y, 2.22), (0.03, 1.18, 0.58))
                p.box("glass_teal", (sx * HALF_X, 0, 3.05), (0.03, 1.18, 0.92))
        if p.wear < 2:
            door(Frame(p, (HALF_X, 0, 0.4), (0, 0, math.pi / 2)), 0.0, 1.0, 2.05, leaf="boards_blue", frame="brass", ajar=0.0 if p.wear == 0 else 0.6)
        for k in range(3):
            p.box("planks_dark" if k % 2 else "timber", (0, 0.10 + 0.30 * k, 1.22), (4.0, 0.29, 0.07))
        for sx in (-1, 0, 1):
            for y in (0.05, 0.75):
                p.box("timber", (sx * 1.85, y, 0.80), (0.10, 0.10, 0.80))
        p.box("planks_dark", (0, 0.40, 0.66), (3.8, 0.70, 0.05))
        flask(-1.55, 0.35, 1.26, 0.24, "sapphire_glow")
        flask(0.20, 0.25, 1.26, 0.19, "molten")
        if p.wear < 2:
            flask(1.62, 0.45, 1.26, 0.22, "sapphire_glow")
        p.turned("copper", (-0.75, 0.42, 1.26), ((0.24, 0.0), (0.30, 0.12), (0.28, 0.34), (0.12, 0.50), (0.06, 0.70)), segs=18)
        p.tube("copper", [(-0.75, 0.42, 1.92), (-0.72, 0.42, 2.12), (-0.50, 0.40, 2.16), (-0.10, 0.32, 1.98), (0.18, 0.26, 1.84)], 0.030, sides=7)
        coil = [(0.85 + math.cos(k * 0.7) * 0.13, 0.5 + math.sin(k * 0.7) * 0.13, 1.35 + 0.018 * k) for k in range(36)]
        p.tube("brass", coil, 0.016, sides=5)
        p.cyl("iron", (0.85, 0.5, 1.26), 0.025, 0.025, 0.85, segs=6)
        p.cyl("iron", (0.85, 0.5, 1.25), 0.17, 0.15, 0.05, segs=12)
        p.cogwheel("brass", (1.18, 0.18, 1.30), 0.13, teeth=10, thick=0.05, axis="Z")
        for k in range(4):
            p.box(("fabric_red", "fabric_blue", "fabric_green", "planks_dark")[k], (-1.6 + 0.02 * k, 0.40, 0.72 + 0.07 * k), (0.42 - 0.03 * k, 0.30, 0.06), rot=(0, 0, 0.12 * k))
        p.box("planks", (0.95, 0.42, 0.82), (0.55, 0.40, 0.28))
        p.turned("copper", (-2.45, -1.25, 0.42), ((0.22, 0.0), (0.28, 0.35), (0.31, 0.38), (0.31, 0.43), (0.24, 0.43)), segs=12)
        fk.cluster(p, "foliage", (-2.45, -1.25, 1.10), (0.36, 0.36, 0.40), 26, 0.26, lowest=-0.5)
        if p.wear < 2:
            p.beam("iron", (-0.9, 0.0, RIDGE), (-0.9, 0.0, 3.35), 0.025, 0.025)
            p.turned("lamp_glow", (-0.9, 0.0, 3.00), ((0.08, 0.0), (0.13, 0.08), (0.13, 0.22), (0.08, 0.30)), segs=10)
            p.turned("brass", (-0.9, 0.0, 3.28), ((0.17, 0.0), (0.16, 0.03), (0.03, 0.10)), segs=10)
    if p.wear >= 1 and not p.building_site:
        for x, y, size, turn in ((1.4, -2.7, 0.55, 0.3), (2.1, -2.9, 0.40, 1.6), (0.6, -2.5, 0.35, 2.4), (-1.5, 2.6, 0.45, 0.8)):
            shard(x, y, 0.05, size, turn, 1.35)
        p.rubble([(3.7, -0.7, 0.4, 1.1), (-3.6, 1.2, 0.4, 0.4)], "ashlar", "brass")
    if p.wear == 2:
        p.beam("brass", (1.5, -1.9, 0.6), (3.0, -2.9, 0.2), 0.13, 0.13)
        p.beam("brass", (3.0, 1.9, 0.6), (2.0, 0.2, 1.4), 0.13, 0.13)
        p.beam("brass", (1.5, 1.9, 0.5), (1.6, 1.75, 2.0), 0.13, 0.13)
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
