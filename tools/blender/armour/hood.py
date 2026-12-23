"""A cloth hood that hugs the skull: its brow overhangs the forehead, the sides drape down into the scarf."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, shell, surface_rim

LODS = [{"across": 30, "along": 14, "rim": 6}, {"across": 16, "along": 8, "rim": 4}, {"across": 10, "along": 5, "rim": 0}]

CENTRE = (0.0, 0.055, -0.008)
HALF_WIDTH, HEIGHT, DEPTH, DRAPE = 0.130, 0.170, 0.160, 0.180
OPENING = math.radians(66)
REACH_ROUND_FACE = math.radians(142)


def surface(u, v):
    around = (2 * u - 1) * REACH_ROUND_FACE
    back = OPENING + (math.pi - OPENING) * v
    top, side = math.cos(around), math.sin(around)
    ring = max(math.sin(back), 0.0) ** 0.85
    brow = max(top, 0.0) ** 2 * (1.0 - v) ** 3
    crease = 0.004 * math.cos(9 * around) * ring * (1.0 - v)
    spread = side if top > 0 else math.copysign(abs(side) ** 0.35, side)
    fall = HEIGHT * ring * top if top > 0 else DRAPE * top * (ring + (1.0 - ring) * v) * (1.0 - 0.34 * math.exp(-((v - 0.42) / 0.24) ** 2))
    x = CENTRE[0] + (HALF_WIDTH + crease) * ring * spread
    y = CENTRE[1] + fall - 0.030 * brow + 0.030 * max(top, 0.0) * math.exp(-((v - 0.45) / 0.22) ** 2)
    z = CENTRE[2] + DEPTH * math.cos(back) + 0.052 * brow - 0.030 * max(top, 0.0) * math.exp(-((v - 0.62) / 0.2) ** 2) + 0.018 * (1.0 - v) * abs(side)
    return (x, y, z), (side * ring, max(top, 0.0) * ring, math.cos(back) - 0.02)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("hood", "PRIMARY", [shell(surface, d["across"], d["along"], 0.0065)])
    if d["rim"]:
        model.add("trim", "ACCENT", [surface_rim(surface, 0.0, d["across"], 0.0040, 0.0042, d["rim"])])


if __name__ == "__main__":
    finish("hood", LODS, build)
