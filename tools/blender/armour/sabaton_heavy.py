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
CENTRE_Y = -0.044
RADIUS_X = 0.062
RADIUS_Y = 0.054
PLATE = 0.0032


def lame_surface(index):
    z0 = 0.004 + 0.034 * index

    def surface(u, v):
        a = (u - 0.5) * 2.6
        taper = 1.0 - 0.08 * (index / 3.0)
        keel = 0.0045 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 2.2)
        ridge = 0.0025 * math.sin(math.pi * v) + keel
        rx = (RADIUS_X * taper + 0.0025 * index) + ridge * 0.4
        ry = (RADIUS_Y * taper + 0.0025 * index) + ridge
        point = (rx * math.sin(a), CENTRE_Y + ry * math.cos(a), z0 + 0.044 * v)
        return point, (math.sin(a), math.cos(a), 0.18)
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
