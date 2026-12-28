"""Frachtstapel: roped shipping crates and burlap sacks on a pallet, one side under a patched tarpaulin."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("cargo_crate_stack")


def shipping_crate(x, y, z, w, d, h, yaw, mark):
    ca, sa = math.cos(yaw), math.sin(yaw)

    def at(lx, ly, lz):
        return (x + lx * ca - ly * sa, y + lx * sa + ly * ca, z + lz)

    boards = max(3, round(h / 0.17))
    for k in range(boards):
        bz = h * (k + 0.5) / boards
        p.box("planks", at(0, 0, bz), (w - 0.05 - 0.012 * (k % 2), d - 0.05, h / boards - 0.012), rot=(0, 0, yaw))
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.box("timber", at(sx * (w / 2 - 0.045), sy * (d / 2 - 0.045), h / 2), (0.09, 0.09, h), rot=(0, 0, yaw))
            for lz in (0.06, h - 0.06):
                p.lump("timber", at(sx * (w / 2 - 0.045), sy * (d / 2 + 0.004), lz), (0.032, 0.032, 0.032))
    for lz in (0.04, h - 0.04):
        for sy in (-1, 1):
            p.box("timber", at(0, sy * (d / 2 - 0.02), lz), (w - 0.16, 0.05, 0.08), rot=(0, 0, yaw))
        for sx in (-1, 1):
            p.box("timber", at(sx * (w / 2 - 0.02), 0, lz), (0.05, d - 0.16, 0.08), rot=(0, 0, yaw))
    p.beam("timber", at(-w / 2 + 0.09, -d / 2 + 0.01, 0.09), at(w / 2 - 0.09, -d / 2 + 0.01, h - 0.09), 0.06, 0.03)
    if mark:
        p.box("fabric_cream", at(w * 0.16, -d / 2 - 0.002, h * 0.30), (0.20, 0.012, 0.13), rot=(0, 0, yaw))
        p.box("timber", at(w * 0.16, -d / 2 - 0.012, h * 0.30), (0.12, 0.008, 0.03), rot=(0, 0, yaw))


for x in (-1.12, -0.38, 0.38, 1.12):
    p.box("timber", (x, 0.02, 0.035), (0.14, 1.56, 0.07))
for k in range(9):
    p.box("planks", (0, -0.70 + k * 0.175, 0.095), (2.46, 0.15, 0.05))

BASE = 0.12
shipping_crate(-0.62, 0.20, BASE, 0.94, 0.84, 0.82, 0.04, True)
shipping_crate(0.36, 0.28, BASE, 0.88, 0.78, 0.74, -0.07, False)
shipping_crate(-0.50, 0.24, BASE + 0.82, 0.70, 0.66, 0.60, -0.16, True)
shipping_crate(-0.54, 0.25, BASE + 1.42, 0.42, 0.40, 0.34, 0.22, False)
shipping_crate(0.02, -0.46, BASE, 0.50, 0.42, 0.40, 0.18, True)

for x, lean in ((-0.82, 0.05), (-0.20, -0.04)):
    top = BASE + 1.42
    path = [(x, -0.34 + lean, BASE), (x, -0.25 + lean, BASE + 0.84), (x, -0.13, top + 0.02), (x + 0.02, 0.57, top + 0.02),
            (x, 0.66, BASE + 0.84), (x, 0.66, BASE)]
    p.tube("straw", path, 0.018, sides=6)
    p.lump("straw", (x, -0.265 + lean, BASE + 0.62), (0.075, 0.06, 0.07), detail=2)
    p.tube("straw", [(x, -0.27 + lean, BASE + 0.62), (x + 0.05, -0.30 + lean, BASE + 0.44), (x + 0.02, -0.31 + lean, BASE + 0.30)], 0.014, sides=5)

p.sack("fabric_cream", (-0.92, -0.46, BASE), 0.24, 0.62, yaw=0.3, lean=(0.04, -0.06))
p.sack("fabric_cream", (-0.47, -0.52, BASE), 0.22, 0.54, yaw=-0.4, lean=(-0.05, 0.08))
p.sack("fabric_cream", (-0.72, -0.40, BASE + 0.50), 0.18, 0.40, yaw=1.6, lean=(1.45, 0.0))

X0, X1 = 0.02, 1.20


def drape_row(y, top, side, wave):
    return [(X0 - 0.02, y, top - 0.07 + wave), (0.12, y, top + 0.035), (0.46, y, top + 0.02 + wave * 0.4), (0.82, y, top + 0.035),
            (0.92 + wave, y, top - 0.10), (0.96 - wave, y, top * 0.66), (1.02 + wave * 1.5, y, side + 0.22), (1.14 + wave, y, side)]


top = BASE + 0.76
p.cloth("fabric_green", [drape_row(-0.19, top * 0.55, 0.20, 0.03)[:1] + drape_row(-0.19, top, 0.20, -0.02)[1:],
                         drape_row(-0.12, top, 0.14, 0.015), drape_row(0.08, top, 0.24, -0.03), drape_row(0.30, top, 0.13, 0.035),
                         drape_row(0.52, top, 0.22, -0.02), drape_row(0.70, top, 0.13, 0.01), drape_row(0.76, top - 0.05, 0.22, 0.02)])
p.cloth("fabric_green", [[(0.12, -0.19, top + 0.035), (0.46, -0.19, top + 0.02), (0.82, -0.19, top + 0.035), (0.93, -0.19, top - 0.1)],
                         [(0.14, -0.215, 0.52), (0.46, -0.25, 0.40), (0.82, -0.225, 0.56), (0.98, -0.23, 0.36)]])
p.box("fabric_cream", (0.62, 0.34, top + 0.042), (0.24, 0.2, 0.008), rot=(0, 0, 0.3))
for x, y in ((1.14, -0.12), (1.15, 0.30), (1.14, 0.70)):
    p.loop_rope("straw", (x, y, 0.19), 0.03, 0.008, tilt=(math.pi / 2, 0, math.pi / 2), segs=8, sides=4)
    p.tube("straw", [(x, y, 0.17), (x + 0.04, y, 0.10), (x + 0.02, y, 0.06)], 0.012, sides=5)

p.coil("straw", (0.66, -0.55, BASE), 0.21, 0.028, 4, segs=20)
p.tube("straw", [(0.87, -0.55, 0.15), (0.92, -0.70, 0.145), (0.62, -0.74, 0.145), (0.40, -0.72, 0.145)], 0.026, sides=6)
p.stave_barrel((0.96, -0.30, BASE), 0.19, 0.42, staves=12, wood=("planks", "timber"), hoop="timber", yaw=0.3)
p.sack("fabric_cream", (0.34, 0.30, BASE + 0.76), 0.17, 0.34, yaw=0.5, lean=(0.0, 0.12))
p.tube("timber", [(1.16, -0.62, 0.14), (0.80, -0.80, 0.16)], 0.02, sides=8)
p.tube("timber", [(0.82, -0.79, 0.16), (0.78, -0.74, 0.22), (0.82, -0.70, 0.20)], 0.014, sides=6)
p.finish()
