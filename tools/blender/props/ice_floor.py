import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import frame, lathe

LODS = [{"sides": 5, "inner": True}, {"sides": 4, "inner": True}, {"sides": 3, "inner": False}]

# degrees, distance from the middle, height, girth: frost that has grown outwards over a floor of 1 m radius
RIM = [
    (4, 0.95, 0.2, 0.05), (27, 0.88, 0.13, 0.04), (49, 0.97, 0.24, 0.055), (76, 0.91, 0.15, 0.045), (101, 0.96, 0.21, 0.05), (124, 0.87, 0.12, 0.04),
    (150, 0.95, 0.23, 0.055), (173, 0.9, 0.14, 0.045), (199, 0.97, 0.2, 0.05), (226, 0.88, 0.16, 0.045), (248, 0.95, 0.25, 0.055), (275, 0.9, 0.13, 0.04),
    (300, 0.96, 0.21, 0.05), (331, 0.89, 0.17, 0.045),
]
INNER = [(15, 0.55, 0.08, 0.035), (88, 0.62, 0.1, 0.04), (139, 0.45, 0.07, 0.03), (212, 0.58, 0.09, 0.04), (287, 0.5, 0.08, 0.035), (340, 0.3, 0.06, 0.03)]


def spike(degrees, distance, height, girth, sides):
    a = math.radians(degrees)
    out = (math.sin(a), math.cos(a))
    profile = [(0, -0.05), (girth, -0.05), (girth * 0.8, height * 0.45), (0, height)]
    return lathe(profile, sides, frame((out[0] * distance, 0, out[1] * distance), (out[0] * 0.55, 1, out[1] * 0.55)))


def build(model, lod):
    d = LODS[lod]
    model.add("rim", "GLOW", [spike(*s, d["sides"]) for s in RIM])
    if d["inner"]:
        model.add("inner", "TRIM", [spike(*s, d["sides"]) for s in INNER])


if __name__ == "__main__":
    author("ice_floor", len(LODS), build, views=((0.3, 1.2, 2.2), (-1.6, 0.6, 1.2)), target=(0, 0.05, 0.0), lens=45)
