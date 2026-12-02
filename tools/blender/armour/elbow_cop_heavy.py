import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Dome, Model, finish, lifted, rivet, shell, surface_rim, sweep

LODS = [
    {"across": 16, "along": 8, "rim": 6, "fan": 5},
    {"across": 10, "along": 5, "rim": 4, "fan": 3},
    {"across": 6, "along": 3, "rim": 0, "fan": 0},
]

PLATE = 0.0055
DOME = Dome((0.0, 0.0, -0.024), (0.0, 0.0, -1.0), (0.056, 0.066, 0.064), up=(0.0, 1.0, 0.0), forward=(1.0, 0.0, 0.0))


def cop_surface(u, v):
    pt, nrm = DOME.at(0.35 + 1.82 * v, (u - 0.5) * 2.15)
    ridge = 0.007 * math.sin(math.pi * v) * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.45)
    return tuple(p + n * ridge for p, n in zip(pt, nrm)), nrm


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("cop", "PRIMARY", [shell(cop_surface, d["across"], d["along"], PLATE)])
    if not d["rim"]:
        return
    trim = [surface_rim(cop_surface, 1.0, d["across"], 0.004, 0.005, d["rim"]),
            surface_rim(cop_surface, 0.0, d["across"], 0.004, 0.004, d["rim"])]
    point, normal = cop_surface(0.5, 0.15)
    trim.append(rivet(lifted(point, normal, PLATE), normal, 0.015, 10))
    for k in range(d["fan"]):
        point, normal = cop_surface(0.15 + 0.7 * k / max(1, d["fan"] - 1), 0.6)
        trim.append(rivet(lifted(point, normal, PLATE), normal, 0.005))
    model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("elbow_cop_heavy", LODS, build)
