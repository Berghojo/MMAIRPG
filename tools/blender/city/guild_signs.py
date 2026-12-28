"""Zunftzeichen: wrought-iron brackets with a hanging sign that names the trade - key, boot, tankard, pretzel, cogwheel.

Origin on the wall at street level; the bracket reaches 1.1 m over the pavement at 3.3 m, the symbol hangs above head height.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

ARM, REACH, HANG = 3.36, 1.10, -0.66
CENTRE = 2.86


def bracket(p):
    p.box("iron", (0.0, -0.15, ARM - 0.12), (0.09, 0.05, 0.72))
    p.beam("iron", (0.0, -0.13, ARM), (0.0, -REACH, ARM), 0.045, 0.045)
    p.beam("iron", (0.0, -0.15, ARM - 0.42), (0.0, -0.58, ARM - 0.02), 0.032, 0.032)
    p.torus_ring("iron", (0.0, -0.33, ARM - 0.13), 0.085, 0.013, segs=14, tube_segs=5, rot=(0.0, math.pi / 2, 0.0))
    p.torus_ring("iron", (0.0, -REACH - 0.04, ARM + 0.03), 0.055, 0.013, segs=12, tube_segs=5, rot=(0.0, math.pi / 2, 0.0))
    p.lathe("brass", (0.0, -0.15, ARM + 0.24), [(0.0, 0.0), (0.045, 0.03), (0.03, 0.09), (0.0, 0.17)], segs=8)
    for y in (HANG - 0.2, HANG + 0.2):
        p.beam("iron", (0.0, y, ARM), (0.0, y, CENTRE + 0.29), 0.014, 0.014)


def shield(p, wood):
    p.cyl(wood, (-0.03, HANG, CENTRE), 0.31, 0.31, 0.06, segs=20, rot=(0.0, math.pi / 2, 0.0), smooth=False)
    p.torus_ring("brass", (0.0, HANG, CENTRE), 0.31, 0.028, segs=24, tube_segs=6, rot=(0.0, math.pi / 2, 0.0))


def key(p, x):
    p.torus_ring("brass", (x, HANG, CENTRE + 0.13), 0.075, 0.021, segs=14, tube_segs=6, rot=(0.0, math.pi / 2, 0.0))
    p.box("brass", (x, HANG, CENTRE - 0.07), (0.035, 0.04, 0.27))
    for z, size in ((-0.17, 0.10), (-0.11, 0.075)):
        p.box("brass", (x, HANG - size / 2, CENTRE + z), (0.035, size, 0.034))


def boot(p, x):
    p.box("timber", (x, HANG + 0.06, CENTRE + 0.05), (0.05, 0.12, 0.27))
    p.box("timber", (x, HANG - 0.02, CENTRE - 0.105), (0.05, 0.27, 0.095))
    p.box("brass", (x, HANG + 0.06, CENTRE + 0.18), (0.06, 0.14, 0.03))
    p.box("iron", (x, HANG - 0.02, CENTRE - 0.165), (0.055, 0.29, 0.025))


def tankard(p, x):
    p.box("brass", (x, HANG + 0.03, CENTRE - 0.02), (0.05, 0.21, 0.28))
    p.box("fabric_cream", (x, HANG + 0.03, CENTRE + 0.145), (0.06, 0.25, 0.06))
    p.torus_ring("brass", (x, HANG - 0.09, CENTRE - 0.02), 0.075, 0.017, segs=12, tube_segs=5, rot=(0.0, math.pi / 2, 0.0))


def pretzel(p, x):
    for y in (-0.085, 0.085):
        p.torus_ring("planks", (x, HANG + y, CENTRE + 0.03), 0.085, 0.029, segs=16, tube_segs=6, rot=(0.0, math.pi / 2, 0.0))
    p.beam("planks", (x, HANG - 0.10, CENTRE - 0.05), (x, HANG + 0.06, CENTRE - 0.17), 0.05, 0.05)
    p.beam("planks", (x, HANG + 0.10, CENTRE - 0.05), (x, HANG - 0.06, CENTRE - 0.17), 0.05, 0.05)


def cogwheel(p, x):
    p.torus_ring("brass", (x, HANG, CENTRE), 0.135, 0.032, segs=18, tube_segs=6, rot=(0.0, math.pi / 2, 0.0))
    for k in range(10):
        a = math.tau * k / 10
        p.box("brass", (x, HANG + math.cos(a) * 0.185, CENTRE + math.sin(a) * 0.185), (0.045, 0.055, 0.055), rot=(a, 0.0, 0.0))
    for k in range(3):
        a = math.pi * k / 3
        p.beam("brass", (x, HANG - math.cos(a) * 0.13, CENTRE - math.sin(a) * 0.13), (x, HANG + math.cos(a) * 0.13, CENTRE + math.sin(a) * 0.13), 0.025, 0.025)


SIGNS = {"key": (key, "boards_blue"), "boot": (boot, "fabric_cream"), "tankard": (tankard, "boards_green"),
         "pretzel": (pretzel, "boards_red"), "cogwheel": (cogwheel, "planks_dark")}

for name, (symbol, wood) in SIGNS.items():
    p = Piece(f"guild_sign_{name}")
    bracket(p)
    shield(p, wood)
    for x in (-0.05, 0.05):
        symbol(p, x)
    p.finish()
