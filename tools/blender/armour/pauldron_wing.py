import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, blade, finish, rivet, rotate, translate

LODS = [{"rim": True, "rivets": 4, "bevel": 1}, {"rim": True, "rivets": 0, "bevel": 0}, {"rim": False, "rivets": 0, "bevel": 0}]

WING = [(-0.055, 0.0), (0.065, 0.01), (0.11, 0.155), (0.025, 0.115), (-0.03, 0.165), (-0.07, 0.07)]
TRIM = [(-0.058, 0.0), (0.068, 0.01), (0.116, 0.162), (0.088, 0.142), (0.05, 0.025), (-0.058, 0.02)]


def place():
    return translate(0.045, 0.125, -0.028) @ rotate(math.degrees(0.50), "Y") @ rotate(math.degrees(-0.30), "Z") @ rotate(-90, "Y")


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("wing", "PRIMARY", [blade([(-x, y) for x, y in WING], half_thickness=0.0065, matrix=place())])
    if d["rim"]:
        pieces = [blade([(-x, y) for x, y in TRIM], half_thickness=0.0042, matrix=place() @ translate(0.0, 0.0, -0.0045))]
        for k in range(d["rivets"]):
            x, y = -0.03 + 0.03 * k, 0.05 + 0.02 * (k % 2)
            pieces.append(rivet((0, 0, 0), (0, 0, 1), 0.005, 6))
            pieces[-1].transform(place() @ translate(x, y, 0.0065))
        model.add("trim", "ACCENT", pieces)


if __name__ == "__main__":
    finish("pauldron_wing", LODS, build)
