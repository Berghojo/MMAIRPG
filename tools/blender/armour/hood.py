import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Dome, Model, finish, shell, smoothstep, surface_rim

LODS = [{"across": 24, "along": 14}, {"across": 14, "along": 8}, {"across": 8, "along": 4}]

DOME = Dome((0.0, 0.1, -0.01), 1.0, (0.112, 0.128, 0.128))


def surface(u, v):
    th = 0.0 + 2.15 * v
    ph = math.pi / 2 + 0.8 + (2 * math.pi - 1.6) * u
    return DOME.at(th, ph)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("hood", "PRIMARY", [shell(surface, d["across"], d["along"], 0.005)])


if __name__ == "__main__":
    finish("hood", LODS, build)
