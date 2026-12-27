import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import box, frame, lathe, tube

LODS = [{"sides": 10, "rivets": True, "braces": True, "bevel": 0.02}, {"sides": 7, "rivets": False, "braces": True, "bevel": 0.012}, {"sides": 5, "rivets": False, "braces": False, "bevel": 0.0}]

# centre x, half width, height: five shield plates of a wall of 2 m, the tallest in the middle
PLATES = [(-0.82, 0.17, 1.55), (-0.42, 0.2, 1.95), (0.0, 0.21, 2.3), (0.42, 0.2, 1.95), (0.82, 0.17, 1.55)]
POSTS = [(-0.62, 1.8), (-0.21, 2.15), (0.21, 2.15), (0.62, 1.8)]
RIVET_ROWS = (0.35, 0.85, 1.35)
FRONT = 0.07


def plate(x, half_width, height, bevel):
    return box((x, height / 2 - 0.08, 0), (half_width, height / 2 + 0.08, 0.045), bevel)


def crown(x, half_width, height, bevel):
    return box((x, height, 0), (half_width + 0.02, 0.05, 0.075), bevel)


def band(y, bevel):
    return box((0, y, FRONT), (0.98, 0.045, 0.02), bevel)


def post(x, height, sides):
    profile = [(0, -0.15), (0.065, -0.15), (0.065, height - 0.1), (0.09, height - 0.08), (0.09, height), (0.045, height + 0.07), (0, height + 0.09)]
    return lathe(profile, sides, frame((x, 0, 0), (0, 1, 0)))


def rivet(x, y, side):
    return lathe([(0, 0), (0.024, 0), (0.014, 0.018), (0, 0.02)], 6, frame((x, y, side * 0.045), (0, 0, side)))


def brace(x):
    return tube(0.035, 0, 0.95, 6, matrix=frame((x, 0.0, -0.55), (0, 0.85, 0.5)))


def furnace_eye(sides):
    return [
        lathe([(0, 0), (0.15, 0), (0.15, 0.05), (0.11, 0.06), (0, 0.06)], sides + 4, frame((0, 1.72, 0.04), (0, 0, 1))),
    ]


def build(model, lod):
    d = LODS[lod]
    model.add("plates", "METAL", [plate(*p, d["bevel"]) for p in PLATES])
    trim = [post(*p, d["sides"]) for p in POSTS] + [crown(*p, d["bevel"]) for p in PLATES] + [band(y, d["bevel"]) for y in (0.6, 1.1)] + furnace_eye(d["sides"])
    if d["rivets"]:
        trim += [rivet(x + offset, y, side) for x, half_width, _ in PLATES for y in RIVET_ROWS for offset in (-0.65 * half_width, 0.65 * half_width) for side in (-1, 1)]
    if d["braces"]:
        trim += [brace(x) for x in (-0.62, 0.62)]
    model.add("frame", "TRIM", trim)
    model.add("slits", "GLOW", [box((x, height * 0.72, 0), (half_width * 0.55, 0.018, 0.052)) for x, half_width, height in PLATES if x] + [lathe([(0, 0), (0.085, 0), (0.06, 0.02), (0, 0.03)], d["sides"], frame((0, 1.72, 0.1), (0, 0, 1)))])


if __name__ == "__main__":
    author("brass_wall", len(LODS), build, views=((0.6, 1.4, 4.2), (-3.0, 1.6, -2.2)), target=(0, 1.0, 0.0), lens=45)
