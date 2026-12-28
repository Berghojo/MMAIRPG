"""Reusenstapel: stacked willow lobster pots with rope netting, cork buoys and a drying net over a beam rack."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("lobster_pot_pile")
LENGTH, HALF, RISE = 0.78, 0.29, 0.40


def pot(x, y, z, yaw, tilt, door):
    ca, sa = math.cos(yaw), math.sin(yaw)

    def at(lx, ly, lz):
        lz = lz + ly * tilt
        return (x + lx * ca - ly * sa, y + lx * sa + ly * ca, z + lz)

    p.solid("planks_dark", [at(-LENGTH / 2, -HALF, 0.0), at(LENGTH / 2, -HALF, 0.0), at(LENGTH / 2, HALF, 0.0), at(-LENGTH / 2, HALF, 0.0)],
            [at(-LENGTH / 2, -HALF, 0.035), at(LENGTH / 2, -HALF, 0.035), at(LENGTH / 2, HALF, 0.035), at(-LENGTH / 2, HALF, 0.035)])
    arc = [(HALF * math.cos(a), 0.03 + (RISE - 0.03) * math.sin(a)) for a in (math.pi * k / 8 for k in range(9))]
    for lx in (-LENGTH / 2 + 0.03, 0.0, LENGTH / 2 - 0.03):
        p.tube("timber", [at(lx, ly, lz) for ly, lz in arc], 0.020, sides=6)
    for k in (1, 2, 3, 4, 5, 6, 7):
        ly, lz = arc[k]
        p.tube("timber", [at(-LENGTH / 2, ly * 1.04, lz + 0.012), at(LENGTH / 2, ly * 1.04, lz + 0.012)], 0.011, sides=4)
    for side in (-1, 1):
        lx = side * (LENGTH / 2 - 0.03)
        p.tube("straw", [at(lx + side * 0.012 * math.sin(a * 2), 0.11 * math.cos(a), 0.19 + 0.11 * math.sin(a))
                         for a in (2 * math.pi * k / 10 for k in range(10))], 0.014, sides=4, closed=True)
        for k in range(1, 8):
            ly, lz = arc[k]
            a = math.pi * k / 8
            p.tube("straw", [at(lx, ly, lz), at(lx, 0.11 * math.cos(a), 0.19 + 0.11 * math.sin(a))], 0.006, sides=3)
    if door:
        for k in range(3):
            p.box("timber", at(-0.19 + k * 0.05, -HALF - 0.008, 0.11 + 0.02 * k), (0.035, 0.02, 0.17), rot=(0, 0, yaw))
        p.lump("straw", at(-0.14, -HALF - 0.02, 0.22), (0.05, 0.04, 0.05), detail=2)


pot(-0.66, 0.22, 0.02, 0.06, 0.0, True)
pot(0.17, 0.24, 0.02, -0.05, 0.0, False)
pot(0.96, 0.14, 0.02, 1.45, 0.0, True)
pot(-0.25, 0.22, 0.45, 0.10, 0.0, True)
pot(0.56, 0.24, 0.45, -0.14, 0.04, False)
pot(0.10, 0.20, 0.87, -0.04, -0.05, True)
pot(-0.78, -0.46, 0.02, -0.55, 0.0, False)


def buoy(x, y, z, r, lean, turn, pole):
    prof = ((r * 0.25, 0.0), (r * 0.82, r * 0.42), (r, r * 1.05), (r * 0.86, r * 1.65), (r * 0.30, r * 2.05))
    p.turned("fabric_red", (x, y, z), prof, segs=12, lean=(lean, turn))
    axis = (math.sin(turn), -math.sin(lean), math.cos(lean) * math.cos(turn))

    def along(d):
        return (x + axis[0] * d, y + axis[1] * d, z + axis[2] * d)

    p.turned("fabric_cream", along(r * 0.88), ((r * 1.02, 0.0), (r * 1.035, r * 0.18), (r * 1.01, r * 0.34)), segs=12, lean=(lean, turn))
    if pole:
        p.tube("timber", [along(r * 2.0), along(r * 2.0 + 0.62)], 0.018, sides=6)
        tip = along(r * 2.0 + 0.62)
        p.solid("fabric_red", [tip, (tip[0] + 0.22, tip[1], tip[2] - 0.07), (tip[0], tip[1], tip[2] - 0.14)],
                [(tip[0], tip[1] + 0.008, tip[2]), (tip[0] + 0.22, tip[1] + 0.008, tip[2] - 0.07), (tip[0], tip[1] + 0.008, tip[2] - 0.14)])
    p.loop_rope("straw", along(r * 2.1), r * 0.22, 0.011, tilt=(math.pi / 2 + lean, turn, 0), segs=9, sides=4)


buoy(0.62, -0.42, 0.0, 0.17, 0.10, -0.12, True)
buoy(0.95, -0.55, 0.06, 0.13, 1.25, 0.5, False)
buoy(0.30, -0.52, 0.0, 0.11, -0.08, 0.2, False)

p.box("timber", (-1.18, -0.06, 0.72), (0.09, 0.09, 1.44))
p.box("planks_dark", (-1.18, -0.06, 0.04), (0.22, 0.6, 0.08))
p.tube("timber", [(-1.22, -0.06, 1.38), (-0.52, -0.02, 1.36), (-0.14, 0.14, 1.27)], 0.032, sides=8)
for i in range(6):
    hang = [(-1.16 + 0.15 * i, -0.07, 1.36), (-1.17 + 0.16 * i, -0.20 - 0.015 * i, 0.98), (-1.19 + 0.19 * i, -0.30 - 0.03 * (i % 2), 0.56),
            (-1.22 + 0.24 * i, -0.46 - 0.05 * i, 0.12 + 0.03 * (i % 3))]
    p.tube("straw", hang, 0.008, sides=4)
for j, (z, y, drop) in enumerate(((1.14, -0.14, 0.02), (0.92, -0.22, 0.05), (0.70, -0.27, 0.07), (0.46, -0.34, 0.09), (0.25, -0.42, 0.06))):
    p.tube("straw", [(-1.20 - 0.004 * j + i * (0.155 + 0.018 * j), y - 0.01 * i * (j > 2) - 0.02 * (i % 2), z - drop * (i % 2)) for i in range(6)],
           0.008, sides=4)
for i in (0, 2, 4):
    p.lump("planks_dark", (-1.22 + 0.24 * i, -0.46 - 0.05 * i, 0.11 + 0.03 * (i % 3)), (0.09, 0.09, 0.07), detail=2)

buoy(-1.19, -0.20, 0.82, 0.09, 0.06, 0.0, False)
p.tube("straw", [(-1.19, -0.08, 1.38), (-1.19, -0.19, 1.02)], 0.01, sides=4)
p.coil("straw", (-0.08, -0.62, 0.0), 0.19, 0.024, 4, segs=18)
p.tube("straw", [(0.11, -0.62, 0.05), (0.16, -0.80, 0.025), (-0.22, -0.84, 0.025), (-0.46, -0.72, 0.025)], 0.022, sides=6)
p.stave_barrel((1.02, 0.62, 0.0), 0.19, 0.40, staves=11, lid=False, hoop="timber")
for k, (dx, dy) in enumerate(((0.0, 0.0), (0.07, 0.04), (-0.06, 0.05), (-0.02, -0.07))):
    p.turned("fabric_cream", (1.02 + dx, 0.62 + dy, 0.30), ((0.02, 0.0), (0.035, 0.07), (0.012, 0.15), (0.03, 0.19)), segs=8, lean=(dy * 3, dx * 3))
p.finish()
