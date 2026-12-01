import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, lathe, rivet, rotate, sweep, translate, tube

LODS = [
    {"round": 20, "coil": 10, "bars": 8},
    {"round": 12, "coil": 6, "bars": 4},
    {"round": 7, "coil": 0, "bars": 0},
]

CASE_X = 0.075
CASE_Z = -0.15


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    frame_parts = [box((0.0, 0.07, CASE_Z + 0.03), (0.15, 0.15, 0.012), 0.004, 1 if d["bars"] else 0)]
    trim, glow = [], []
    for sx in (-1.0, 1.0):
        at = translate(sx * CASE_X, 0.07, CASE_Z - 0.02) @ rotate(-90, "X")
        frame_parts.append(tube(0.048, -0.17, -0.15, d["round"], 0.004, at))
        frame_parts.append(tube(0.048, 0.15, 0.17, d["round"], 0.004, at))
        glow.append(tube(0.037, -0.15, 0.15, d["round"], 0.0, at))
        for k in range(d["bars"]):
            a = 2 * math.pi * k / d["bars"]
            trim.append(tube(0.0035, -0.15, 0.15, 5, 0.0, translate(sx * CASE_X + 0.044 * math.cos(a), 0.07, CASE_Z - 0.02 + 0.044 * math.sin(a)) @ rotate(-90, "X")))
    if d["coil"]:
        trim.append(sweep(0.009, [(-CASE_X, 0.24, CASE_Z - 0.02), (-0.03, 0.3, CASE_Z - 0.03), (0.03, 0.3, CASE_Z - 0.03), (CASE_X, 0.24, CASE_Z - 0.02)], d["coil"]))
    model.add("frame", "PRIMARY", frame_parts)
    model.add("tubes", "GLOW", glow)
    if trim:
        model.add("cage", "ACCENT", trim)
    model.add("straps", "STRAP", [box((x, 0.12, -0.1), (0.014, 0.22, 0.004), 0.0, 1) for x in (-0.12, 0.12)])


if __name__ == "__main__":
    finish("aether_pack", LODS, build)
