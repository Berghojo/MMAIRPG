import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, frame, lathe, rivet, shell, torso_normal, torso_point

LODS = [{"across": 16, "ring": 20, "rivets": True}, {"across": 10, "ring": 12, "rivets": False}, {"across": 6, "ring": 0, "rivets": False}]

WIDTH = 0.034
TOP, BOTTOM = 0.175, -0.195
PLATE = 0.0045
LIFT = 0.019


def diagonal(side, behind=False):
    def surface(u, v):
        a = side * (0.76 - 1.48 * u)
        if behind:
            a = 3.141592653589793 - a
        y = TOP + (BOTTOM - TOP) * u + (v - 0.5) * WIDTH
        return torso_point(a, y, LIFT), torso_normal(a)
    return surface


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    straps, trim = [], []
    for side in (1.0, -1.0):
        straps.append(shell(diagonal(side), d["across"], 1, PLATE))
        straps.append(shell(diagonal(-side, True), d["across"], 1, PLATE))
        if d["rivets"]:
            for t in (0.18, 0.36, 0.68, 0.84):
                point, normal = diagonal(side)(t, 0.5)
                trim.append(rivet(tuple(p + n * PLATE for p, n in zip(point, normal)), normal, 0.0046))
    if d["ring"]:
        at = frame(torso_point(0.0, 0.055, LIFT + PLATE + 0.002), torso_normal(0.0))
        trim.append(lathe([(0.026, 0), (0.029, 0.004), (0.029, 0.010), (0.017, 0.010), (0.017, 0.004)], d["ring"], at))
        trim.append(lathe([(0.0, 0.0), (0.017, 0.0), (0.017, 0.005), (0.0, 0.008)], d["ring"], at))
        back_at = frame(torso_point(3.141592653589793, 0.055, LIFT + PLATE + 0.002), torso_normal(3.141592653589793))
        trim.append(lathe([(0.022, 0), (0.025, 0.004), (0.025, 0.009), (0.014, 0.009), (0.014, 0.004)], d["ring"], back_at))
    model.add("straps", "STRAP", straps)
    if trim:
        model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("harness_cross", LODS, build)
