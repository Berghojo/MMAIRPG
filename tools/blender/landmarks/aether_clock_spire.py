"""Aetheruhr (skyline): a slender clock tower whose lantern turns inside great brass rings.

Concept: docs/concept/city_aetherhaven.png, title panel (tower on the left bank) and the armillary wheel of the Wissenschaftsbezirk.
26 m wide, 152 m high. Run: python -I tools/blender/landmarks/aether_clock_spire.py   (MM_PREVIEW=<dir> adds Cycles renders)
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from mm_landmark import Landmark  # noqa: E402

from mathutils import Matrix, Vector  # noqa: E402  isort:skip

FLOOR = 1.2


def octagon(m, radius, z0, z1, opening, sill, spring, glass="amber_window", pinnacle=0.0):
    sides = 8
    apothem, width = radius * math.cos(math.pi / sides), 2 * radius * math.sin(math.pi / sides)
    for k in range(sides):
        a = 2 * math.pi * k / sides
        with m.push(math.sin(a) * apothem, -math.cos(a) * apothem, 0.0, a):
            m.bay(width, z0, z1, opening, sill, spring, glass=glass, lights=2, steps=8)
        b = a + math.pi / sides
        x, y = math.sin(b) * radius, -math.cos(b) * radius
        m.loft("ashlar", (x, y, z0), [(0.9, 0.0), (0.9, (z1 - z0) * 0.6), (0.65, (z1 - z0) * 0.66), (0.65, z1 - z0)], 6)
        if pinnacle:
            m.pinnacle(x, y, z1, 1.0, pinnacle)
    m.loft("ashlar", (0, 0, z1 - 0.3), [(radius, 0.0), (radius + 0.9, 0.7), (radius + 0.9, 1.4)], sides, math.pi / 8)
    m.loft("brass", (0, 0, z1 + 0.5), [(radius + 1.0, 0.0), (radius + 1.0, 0.3)], sides, math.pi / 8, cap=False)


def base(m):
    m.rect_loft("ashlar_dark", (0, 0), [(13.0, 13.0, -6.0), (13.0, 13.0, FLOOR - 0.3), (12.6, 12.6, FLOOR)])
    m.ring_facade((0, 0), 9.4, 9.4, 3, 3, FLOOR, 16.0, 3.0, FLOOR + 1.0, FLOOR + 8.0, pilaster=1.0, lights=2, steps=8)
    m.cornice((0, 0), 9.4, 9.4, 15.8, 1.1, 1.6, band="brass")
    m.balustrade_ring((0, 0), 9.8, 9.8, 17.4, 4.0)
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.rect_loft("ashlar", (sx * 9.6, sy * 9.6), [(1.7, 1.7, FLOOR), (1.7, 1.7, 14.0), (1.3, 1.3, 15.5), (1.3, 1.3, 20.0)])
            m.spire(sx * 9.6, sy * 9.6, 20.0, 1.7, 12.0, crockets=4)
            m.flying_buttress((sx * 9.0, sy * 9.0, 19.0), (sx * 4.8, sy * 4.8, 34.0), 0.9, 8)


def shaft(m):
    octagon(m, 7.6, 16.0, 38.0, 2.4, 19.0, 32.0)
    octagon(m, 6.9, 39.0, 62.0, 2.2, 42.0, 56.0, pinnacle=6.0)
    half = 6.6
    m.ring_facade((0, 0), half, half, 1, 1, 63.0, 80.0, 0.4, 63.6, 64.0, lights=1, hood=False)
    m.cornice((0, 0), half, half, 79.6, 1.2, 1.6, band="brass")
    for k in range(4):
        a = k * math.pi / 2
        with m.push(math.sin(a) * half, -math.cos(a) * half, 0.0, a):
            m.clock(5.2, 71.4)
            m.gable_roof(-half, half, -0.3, half, 81.0, 89.0)
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.loft("ashlar", (sx * half, sy * half, 60.0), [(0.6, 0.0), (1.6, 3.0), (1.6, 22.0), (2.0, 22.8), (2.0, 23.6)], 8, math.pi / 8)
            m.spire(sx * half, sy * half, 83.6, 1.8, 13.0, crockets=4)


def ring(m, center, radius, tilt, turn, thickness, teeth=0):
    steps = 48
    rotation = Matrix.Rotation(turn, 3, "Z") @ Matrix.Rotation(tilt, 3, "X")
    at = [Vector(center) + rotation @ Vector((math.cos(2 * math.pi * k / steps) * radius, math.sin(2 * math.pi * k / steps) * radius, 0.0)) for k in range(steps)]
    for k in range(steps):
        m.beam("brass", at[k], at[(k + 1) % steps], thickness, thickness)
    for k in range(teeth):
        a = 2 * math.pi * k / teeth
        out = rotation @ Vector((math.cos(a), math.sin(a), 0.0))
        m.beam("brass", Vector(center) + out * radius, Vector(center) + out * (radius + thickness * 1.6), thickness, thickness)


def lantern(m):
    m.loft("ashlar", (0, 0, 84.0), [(5.4, 0.0), (5.4, 6.0)], 8, math.pi / 8)
    octagon(m, 4.8, 90.0, 104.0, 2.2, 91.4, 99.0, glass="lamp_glow", pinnacle=7.0)
    middle = (0.0, 0.0, 99.0)
    ring(m, middle, 12.5, math.pi / 2, math.radians(20), 0.75, teeth=36)
    ring(m, middle, 11.2, math.radians(62), math.radians(75), 0.55)
    ring(m, middle, 10.0, math.radians(24), math.radians(-30), 0.45)
    for k in range(4):
        a = math.pi / 4 + k * math.pi / 2
        m.beam("iron", (math.cos(a) * 5.0, math.sin(a) * 5.0, 88.0), (math.cos(a) * 9.4, math.sin(a) * 9.4, 95.0), 0.5, 0.7)
    m.dome(0, 0, 105.0, 5.0, 7.0, "copper", ribs=8, rings=6)
    m.lantern(0, 0, 111.5, 1.9, 12.0, "copper")
    m.spire(0, 0, 122.0, 1.5, 26.0, crockets=5)


def main():
    m = Landmark("aether_clock_spire")
    base(m)
    shaft(m)
    lantern(m)
    m.export()


if __name__ == "__main__":
    main()
