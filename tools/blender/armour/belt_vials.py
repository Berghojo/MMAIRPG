import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, frame, rotate, torso_normal, torso_point, tube

LODS = [{"sides": 10, "caps": True}, {"sides": 7, "caps": True}, {"sides": 5, "caps": False}]

VIALS = (-0.72, -0.88)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    glass, trim = [], []
    for angle in VIALS:
        at = frame(torso_point(angle, 0.0, 0.014), torso_normal(angle)) @ rotate(-90, "X")
        glass.append(tube(0.0105, -0.025, 0.036, d["sides"], 0.002, at))
        if d["caps"]:
            trim.append(tube(0.012, 0.035, 0.048, d["sides"], 0.001, at))
            trim.append(tube(0.012, -0.038, -0.024, d["sides"], 0.001, at))
    model.add("glass", "GLOW", glass)
    if trim:
        model.add("caps", "TRIM", trim)


if __name__ == "__main__":
    finish("belt_vials", LODS, build)
