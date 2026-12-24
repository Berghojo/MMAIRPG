"""What a titan leaves behind: heaps of house rubble, falling masonry, scaffold bays for whole houses, the breach in the paving."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sector_kit import props  # noqa: E402


def mound(p, mat, rings, segs=13):
    """A low heap with an uneven outline: rings of (radius, height)."""
    p.lathe(mat, (0, 0, -0.15), rings, segs=segs)


SHARDS = [(0.45, 0.3, 0.5), (1.0, 1.9, 0.62), (1.35, 3.4, 0.44), (1.6, 5.0, 0.7), (1.9, 0.9, 0.5), (2.1, 2.5, 0.75), (2.25, 4.1, 0.42), (2.4, 5.6, 0.6), (2.6, 0.2, 0.66),
          (2.75, 1.5, 0.45), (2.9, 3.0, 0.58), (3.0, 4.6, 0.72), (3.15, 5.9, 0.4), (3.3, 0.8, 0.52), (3.4, 2.1, 0.38), (3.5, 3.6, 0.6), (3.6, 5.2, 0.46)]


def shards(p, mat, height, turn=0.0):
    """Broken bricks bedded in the slope of a heap of the given height."""
    for k, (r, a, size) in enumerate(SHARDS):
        a += turn
        z = height * max(0.0, 1.0 - r / 3.8) ** 1.2
        p.box(mat if k % 4 else "ashlar", (math.sin(a) * r, math.cos(a) * r, z + size * 0.16), (size * 1.5, size, size * 0.75), rot=(0.5 * math.sin(a * 3), 0.6 * math.cos(a * 2), a * 1.7), bevel=0.04)


def brick_blocks(p, blocks, mat="brick_soot"):
    """Lumps of wall that still hold together: (x, y, z, width, depth, height, tilt, roll, turn)."""
    for x, y, z, w, d, h, tilt, roll, turn in blocks:
        p.box(mat, (x, y, z), (w, d, h), rot=(tilt, roll, turn), bevel=0.06)
        p.box("ashlar", (x + 0.1, y - 0.05, z + h * 0.5 + 0.03), (w * 0.8, d * 0.9, 0.1), rot=(tilt, roll, turn), bevel=0.02)


def house_rubble_wall(p):
    """The front fell outwards: slabs of wall with a window frame, floor beams, one iron stove."""
    mound(p, "brick_soot", [(3.6, 0), (2.7, 0.3), (1.5, 0.75), (0.6, 0.95), (0.0, 1.0)])
    shards(p, "brick_soot", 1.25)
    brick_blocks(p, [(-1.6, 0.9, 1.0, 2.2, 0.5, 1.6, 0.9, 0.2, 0.4), (1.5, -0.7, 0.9, 1.9, 0.5, 1.4, -0.8, 0.1, 1.2), (0.2, 1.6, 0.7, 1.3, 0.5, 1.0, 0.5, -0.6, 2.4)])
    p.box("ashlar", (-0.4, -1.6, 0.75), (1.7, 0.22, 0.2), rot=(0.4, 0.3, 0.2), bevel=0.03)
    p.box("ashlar", (0.5, -1.4, 1.1), (0.2, 0.22, 1.7), rot=(0.7, 0.4, 0.2), bevel=0.03)
    for a, b in (((-2.8, -1.2, 0.3), (0.6, 0.4, 2.3)), ((2.6, 1.6, 0.2), (-0.3, -0.2, 2.0)), ((-0.8, 2.7, 0.2), (1.2, -0.6, 1.8))):
        p.beam("timber", a, b, 0.22, 0.26)
    p.rubble([(-3.2, 1.5, 0.7, 0.3), (3.1, -1.7, 0.8, 1.4), (2.3, 2.3, 0.6, 2.2), (-2.2, -2.5, 0.75, 0.9), (0.9, -3.1, 0.5, 2.8), (-3.6, -0.6, 0.45, 1.9)], "brick_soot")
    p.planks([(2.7, 0.4, 2.2, 0.7, 0.3), (-1.2, -2.9, 1.8, 2.1, 0.2), (0.2, 3.1, 2.0, 1.0, 0.25)])


def house_rubble_roof(p):
    """The roof came down in one piece and broke over the heap."""
    mound(p, "brick_soot", [(3.7, 0), (2.8, 0.25), (1.6, 0.65), (0.7, 0.85), (0.0, 0.9)])
    shards(p, "brick_soot", 1.1, 0.7)
    p.box("slate", (-0.9, 0.5, 1.35), (4.0, 2.6, 0.16), rot=(0.42, 0.14, 0.35))
    p.box("slate", (1.7, -1.1, 0.95), (2.6, 2.0, 0.16), rot=(-0.5, 0.3, 0.9))
    for k in range(4):
        x = -2.4 + 1.05 * k
        p.beam("timber", (x, -0.9 + 0.35 * k, 0.6), (x + 0.5, 1.9 + 0.35 * k, 1.9), 0.16, 0.2)
    p.cyl("brick_soot", (2.6, 1.5, 0.5), 0.5, 0.46, 1.9, segs=8, smooth=False, rot=(1.35, 0.0, 0.5))
    p.torus_ring("iron", (-2.9, -1.7, 0.45), 0.55, 0.07, segs=14, tube_segs=4, rot=(0.9, 0.2, 0))
    p.rubble([(3.5, -0.2, 0.7, 0.8), (-3.4, 0.8, 0.8, 2.1), (0.4, -2.9, 0.65, 1.3), (1.1, 3.2, 0.7, 0.2), (-1.9, 2.9, 0.5, 2.6)], "ashlar")
    p.planks([(-3.1, -0.6, 2.4, 0.2, 0.3), (2.2, 2.9, 2.0, 1.7, 0.2)])


def house_scaffold(p):
    """One bay of 4 m x 3.6 m that stacks upwards along a house wall."""
    for x in (-2.0, 2.0):
        for y in (-0.7, 0.7):
            p.cyl("timber", (x, y, 0), 0.08, 0.08, 3.7, segs=6)
    for y in (-0.7, 0.7):
        p.beam("timber", (-2.2, y, 3.3), (2.2, y, 3.3), 0.1, 0.12)
        p.beam("timber", (-2.2, y, 1.5), (2.2, y, 1.5), 0.08, 0.08)
    p.beam("timber", (-2.0, -0.7, 0.2), (2.0, -0.7, 3.2), 0.07, 0.07)
    p.box("planks_dark", (0, 0, 3.42), (4.2, 1.3, 0.08))
    p.box("planks", (0.4, -0.72, 3.62), (3.6, 0.05, 0.3))
    p.box("ashlar", (-1.1, 0.1, 3.62), (0.7, 0.45, 0.32), rot=(0, 0, 0.3), bevel=0.03)
    p.cyl("brass", (1.3, 0.15, 3.46), 0.17, 0.2, 0.34, segs=8)
    p.beam("iron", (1.95, -0.75, 3.7), (1.95, -0.75, 0.4), 0.04, 0.04)


def fallen_wall(p):
    """A slab of front wall with its window, as it leaves the house."""
    for x, y0, y1 in ((-1.35, 0, 3.4), (1.35, 0, 2.8)):
        p.box("brick_soot", (x, 0, (y0 + y1) / 2 - 1.6), (1.0, 0.45, y1 - y0), bevel=0.05)
    p.box("brick_soot", (0, 0, -1.25), (2.0, 0.45, 0.9), bevel=0.05)
    p.box("brick_soot", (0.15, 0, 1.35), (1.7, 0.45, 0.7), rot=(0, 0.12, 0), bevel=0.05)
    p.box("ashlar", (0, -0.12, -0.72), (2.0, 0.6, 0.18), bevel=0.02)
    p.box("ashlar", (0, -0.12, 0.98), (1.9, 0.55, 0.2), bevel=0.02)
    p.box("iron", (0, 0, 0.1), (0.07, 0.07, 1.6))
    p.box("iron", (0, 0, 0.2), (1.7, 0.07, 0.07))


def fallen_roof(p):
    """A roof section with rafters and torn slates."""
    p.box("slate", (0, 0, 0.12), (3.6, 2.4, 0.14))
    p.box("slate", (1.4, 1.4, 0.1), (1.1, 0.7, 0.12), rot=(0.2, 0, 0.1))
    for x in (-1.4, -0.45, 0.5, 1.45):
        p.beam("timber", (x, -1.6, -0.05), (x, 1.9, -0.05), 0.14, 0.18)
    p.beam("timber", (-2.1, -0.6, -0.2), (2.1, -0.6, -0.2), 0.14, 0.14)
    p.box("copper", (0, -1.25, 0.16), (3.7, 0.22, 0.2), bevel=0.02)


def fallen_beams(p):
    """Floor beams, a stone cornice and loose masonry tumbling together."""
    p.beam("timber", (-1.8, -0.3, 0.1), (1.7, 0.4, 0.5), 0.24, 0.28)
    p.beam("timber", (-1.2, 0.7, -0.3), (1.4, -0.6, 0.0), 0.22, 0.24)
    p.box("ashlar", (0.3, 0.2, -0.3), (2.0, 0.6, 0.45), rot=(0.4, 0.2, 0.6), bevel=0.06)
    p.box("brick_soot", (-1.0, -0.5, 0.5), (0.9, 0.5, 0.7), rot=(0.7, 0.3, 0.2), bevel=0.05)
    p.box("brick_soot", (1.2, 0.8, 0.4), (0.8, 0.45, 0.6), rot=(0.2, 0.9, 1.2), bevel=0.05)
    p.box("planks_dark", (0.0, -0.1, 0.75), (2.6, 0.9, 0.08), rot=(0.25, 0.1, 0.4))


SLABS = [(0.0, 0.62, 0.30), (0.5, 0.78, 0.22), (0.95, 0.58, 0.34), (1.45, 0.72, 0.26), (1.95, 0.66, 0.31), (2.5, 0.80, 0.20), (3.0, 0.60, 0.33),
         (3.55, 0.74, 0.27), (4.05, 0.64, 0.30), (4.6, 0.79, 0.23), (5.1, 0.59, 0.35), (5.7, 0.71, 0.25)]


def titan_breach(p):
    """Upheaved paving around the place a titan stands in; radius 1, scaled to its girth."""
    for k, (a, tilt, size) in enumerate(SLABS):
        s, c = math.sin(a), math.cos(a)
        p.box("ashlar_dark" if k % 3 else "ashlar", (s * 1.0, c * 1.0, 0.06), (size, 0.26, 0.05), rot=(tilt, 0, -a), bevel=0.008)
        p.box("ashlar_dark", (s * 1.16, c * 1.16, 0.02), (size * 0.6, 0.16, 0.05), rot=(tilt * 0.45, 0.1, -a + 0.2), bevel=0.008)
        b = a + 0.26
        p.box("ashlar", (math.sin(b) * 1.22, math.cos(b) * 1.22, 0.012), (0.09, 0.07, 0.05), rot=(0.3, 0.2, b), bevel=0.006)
    p.lathe("ashlar_dark", (0, 0, -0.03), [(1.34, 0), (1.12, 0.05), (0.98, 0.085), (0.9, 0.0)], segs=26)


props({"house_rubble_wall": house_rubble_wall, "house_rubble_roof": house_rubble_roof, "house_scaffold": house_scaffold, "fallen_wall": fallen_wall,
       "fallen_roof": fallen_roof, "fallen_beams": fallen_beams, "titan_breach": titan_breach})
