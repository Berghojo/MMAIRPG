import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Dome, Model, finish, shell, smoothstep, surface_rim

LODS = [{"across": 24, "along": 14}, {"across": 14, "along": 8}, {"across": 8, "along": 4}]

DOME = Dome((0.0, 0.112, -0.005), (1.0, 0.0, 0.0), (0.118, 0.142, 0.135), up=(0.0, 0.0, -1.0), forward=(0.0, 1.0, 0.0))


def surface(u, v):
    ph = -0.5 * math.pi + 2.0 * math.pi * u
    s = math.sin(ph)
    th_rim = 2.08 + 0.36 * s - 0.80 * max(0.0, -s)
    th = 0.0005 + (th_rim - 0.0005) * v
    return DOME.at(th, ph)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("hood", "PRIMARY", [shell(surface, d["across"], d["along"], 0.005)])


if __name__ == "__main__":
    finish("hood", LODS, build)
