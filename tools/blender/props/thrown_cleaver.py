import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import blade, box, lathe, scale, translate, tube
from mm_steam import collar, rivet, stud_row

LODS = [
    {"round": 14, "hole": 16, "belly": 12, "detail": True},
    {"round": 8, "hole": 8, "belly": 6, "detail": True},
    {"round": 5, "hole": 0, "belly": 3, "detail": False},
]

SIZE = 0.62
CENTRE_Z, CENTRE_Y = 0.3, -0.12
TIP = (0.785, -0.305)
EDGE_HEEL = (0.095, -0.275)
SPINE_Y = -0.012
HEEL_Z = 0.078
HOLE = (0.45, -0.108, 0.026)


def half_thickness(z, y):
    t = min(1.0, max(0.0, (y + 0.29) / 0.19))
    return 0.0012 + 0.0046 * t * t * (3 - 2 * t)


def outline(belly):
    edge = []
    for k in range(1, belly + 1):
        t = k / belly
        edge.append((EDGE_HEEL[0] + (TIP[0] - 0.02 - EDGE_HEEL[0]) * t, -0.29 - 0.032 * math.sin(math.pi * t) * (1 - 0.4 * t)))
    return [(HEEL_Z, SPINE_Y - 0.045), (HEEL_Z + 0.004, -0.2), EDGE_HEEL] + edge + [TIP, (0.69, SPINE_Y), (HEEL_Z + 0.03, SPINE_Y)]


def place():
    return scale(SIZE, SIZE, SIZE) @ translate(0.0, -CENTRE_Y, -CENTRE_Z)


def build(model, lod):
    d = LODS[lod]
    z, y, r = HOLE
    holes = [[(z + r * math.cos(2 * math.pi * k / d["hole"]), y - r * math.sin(2 * math.pi * k / d["hole"])) for k in range(d["hole"])]] if d["hole"] else []
    model.add("blade", "METAL", blade(outline(d["belly"]), holes, half_thickness, place()))
    brass = [box((0, SPINE_Y + 0.003, 0.4), (0.0075, 0.0055, 0.31), 0.0015 if d["detail"] else 0.0, 1)]
    brass[0].transform(place())
    handle = [tube(0.0155, -0.075, 0.053, d["round"], 0.002, translate(0, -0.06, 0)), box((0, -0.054, 0.066), (0.011, 0.027, 0.013), 0.003, 1)]
    for piece in handle:
        piece.transform(place())
    model.add("grip", "LEATHER", handle[0])
    brass.append(handle[1])
    if d["detail"]:
        pommel = lathe([(0, -0.1), (0.016, -0.09), (0.017, -0.075), (0, -0.07)], d["round"], translate(0, -0.06, 0))
        pommel.transform(place())
        brass.append(pommel)
        for side in (1, -1):
            for zz, yy in ((0.1, -0.18), (0.1, -0.06), (0.145, -0.12)):
                brass.append(rivet((side * (half_thickness(0, -0.118) + 0.002), yy, zz), (side, 0, 0), 0.0055, 6))
                brass[-1].transform(place())
    model.add("brass", "TRIM", brass)


if __name__ == "__main__":
    author("thrown_cleaver", len(LODS), build, views=((0.9, 0.2, 0.3), (-0.7, 0.4, 0.2)), target=(0, 0, 0.0), lens=45)
