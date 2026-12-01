import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, frame, limb_normal, limb_point, rivet, shell

LODS = [{"across": 20, "buckles": True}, {"across": 12, "buckles": True}, {"across": 6, "buckles": False}]

HEIGHTS = (0.11, 0.18, 0.25)
WIDTH = 0.014
PLATE = 0.0035
BUCKLE_ANGLE = 1.5


def strap(t):
    def surface(u, v):
        a = 2 * math.pi * u
        return limb_point(a, -(t + (v - 0.5) * WIDTH), 0.0035), limb_normal(a)
    return surface


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("straps", "STRAP", [shell(strap(t), d["across"], 1, PLATE) for t in HEIGHTS])
    if d["buckles"]:
        trim = []
        for t in HEIGHTS:
            point = limb_point(BUCKLE_ANGLE, -t, 0.0105)
            trim.append(box((0, 0, 0), (0.011, 0.0105, 0.0016), 0.0006, 1, frame(point, limb_normal(BUCKLE_ANGLE))))
        model.add("buckles", "ACCENT", trim)


if __name__ == "__main__":
    finish("boot_straps", LODS, build)
