import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, frame, lathe, rivet, shell, torso_normal, torso_point

LODS = [{"across": 16, "ring": 20, "rivets": True}, {"across": 10, "ring": 12, "rivets": False}, {"across": 6, "ring": 0, "rivets": False}]

WIDTH = 0.032
TOP, BOTTOM = 0.17, -0.2
PLATE = 0.004


def diagonal(side, behind=False):
    def surface(u, v):
        a = side * (0.78 - 1.5 * u)
        if behind:
            a = 3.141592653589793 - a
        y = TOP + (BOTTOM - TOP) * u + (v - 0.5) * WIDTH
        return torso_point(a, y, 0.008), torso_normal(a)
    return surface


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    straps, trim = [], []
    for side in (1.0, -1.0):
        straps.append(shell(diagonal(side), d["across"], 1, PLATE))
        straps.append(shell(diagonal(-side, True), d["across"], 1, PLATE))
        if d["rivets"]:
            for t in (0.3, 0.7):
                point, normal = diagonal(side)(t, 0.5)
                trim.append(rivet(tuple(p + n * PLATE for p, n in zip(point, normal)), normal, 0.005))
    if d["ring"]:
        at = frame(torso_point(0.0, 0.07, 0.016), torso_normal(0.0))
        trim.append(lathe([(0.022, 0), (0.024, 0.004), (0.024, 0.008), (0.014, 0.008), (0.014, 0.004)], d["ring"], at))
    model.add("straps", "STRAP", straps)
    if trim:
        model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("harness_cross", LODS, build)
