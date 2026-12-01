import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Dome, Model, finish, lifted, rivet, shell, surface_rim

LODS = [
    {"across": 14, "along": 7, "rim": 5, "rivets": 5},
    {"across": 8, "along": 4, "rim": 3, "rivets": 3},
    {"across": 5, "along": 2, "rim": 0, "rivets": 0},
]

PLATE = 0.0035
DOME = Dome((0.0, -0.052, 0.088), (0.0, 0.0, 1.0), (0.078, 0.04, 0.056), up=(0.0, 1.0, 0.0), forward=(1.0, 0.0, 0.0))


def cap(u, v):
    return DOME.at(0.1 + 1.25 * v, (u - 0.5) * 3.2)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("cap", "PRIMARY", [shell(cap, d["across"], d["along"], PLATE)])
    if not d["rim"]:
        return
    trim = [surface_rim(cap, 1.0, d["across"], 0.003, 0.0035, d["rim"])]
    for k in range(1, d["rivets"] + 1):
        point, normal = cap(k / (d["rivets"] + 1), 0.82)
        trim.append(rivet(lifted(point, normal, PLATE), normal, 0.0032))
    model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("boot_toecap", LODS, build)
