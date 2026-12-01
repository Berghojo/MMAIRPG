import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lathe, lifted, rivet, shell, surface_rim

LODS = [
    {"across": 14, "rim": 5, "rivets": True},
    {"across": 8, "rim": 3, "rivets": False},
    {"across": 5, "rim": 0, "rivets": False},
]

LAMES = 4
CENTRE_Y = -0.04
RADIUS = 0.058
PLATE = 0.0035


def lame_surface(index):
    z0 = -0.005 + 0.036 * index

    def surface(u, v):
        a = (u - 0.5) * 2.7
        ridge = 0.003 * math.sin(math.pi * v)
        r = RADIUS + 0.0035 * index + ridge
        point = (r * math.sin(a), CENTRE_Y + r * math.cos(a) * 0.9, z0 + 0.046 * v)
        return point, (math.sin(a), math.cos(a), 0.15)
    return surface


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates, trim = [], []
    for i in range(LAMES):
        surface = lame_surface(i)
        plates.append(shell(surface, d["across"], 2, PLATE))
        if d["rim"]:
            trim.append(surface_rim(surface, 1.0, d["across"], 0.0025, 0.003, d["rim"]))
        if d["rivets"]:
            for u in (0.12, 0.88):
                point, normal = surface(u, 0.5)
                trim.append(rivet(lifted(point, normal, PLATE), normal, 0.0035))
    model.add("lames", "PRIMARY", plates)
    if trim:
        model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("sabaton_heavy", LODS, build)
