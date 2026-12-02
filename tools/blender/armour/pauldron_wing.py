import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, blade, finish, rivet, rotate, translate

LODS = [{"rim": True, "rivets": 4, "bevel": 1}, {"rim": True, "rivets": 0, "bevel": 0}, {"rim": False, "rivets": 0, "bevel": 0}]

WING = [(-0.048, 0.0), (0.052, 0.008), (0.068, 0.088), (0.012, 0.072), (-0.028, 0.092), (-0.056, 0.048)]
TRIM = [(-0.052, 0.0), (0.056, 0.008), (0.074, 0.094), (0.045, 0.082), (0.035, 0.020), (-0.052, 0.016)]


def place():
    return translate(0.036, 0.105, -0.018) @ rotate(math.degrees(0.42), "Y") @ rotate(math.degrees(-0.22), "Z") @ rotate(-90, "Y")


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("wing", "PRIMARY", [blade([(-x, y) for x, y in WING], half_thickness=0.0055, matrix=place())])
    if d["rim"]:
        pieces = [blade([(-x, y) for x, y in TRIM], half_thickness=0.0038, matrix=place() @ translate(0.0, 0.0, -0.004))]
        for k in range(d["rivets"]):
            x, y = -0.024 + 0.02 * k, 0.032 + 0.012 * (k % 2)
            pieces.append(rivet((0, 0, 0), (0, 0, 1), 0.0045, 6))
            pieces[-1].transform(place() @ translate(x, y, 0.0058))
        model.add("trim", "ACCENT", pieces)


if __name__ == "__main__":
    finish("pauldron_wing", LODS, build)
