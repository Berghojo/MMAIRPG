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

CASE_X = 0.068
CASE_Z = -0.145


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    frame_parts = [
        box((0.0, 0.06, CASE_Z + 0.032), (0.125, 0.145, 0.012), 0.005, 1 if d["bars"] else 0),
        box((0.0, 0.06, CASE_Z - 0.015), (0.024, 0.13, 0.024), 0.004, 1 if d["bars"] else 0),
    ]
    trim, glow = [], []
    for sx in (-1.0, 1.0):
        at = translate(sx * CASE_X, 0.06, CASE_Z - 0.018) @ rotate(-90, "X")
        frame_parts.append(lathe([
            (0.0, -0.175), (0.038, -0.175), (0.048, -0.160), (0.048, -0.135), (0.036, -0.135)
        ], d["round"], at))
        frame_parts.append(lathe([
            (0.036, 0.135), (0.048, 0.135), (0.048, 0.160), (0.036, 0.178), (0.014, 0.190), (0.0, 0.190)
        ], d["round"], at))
        glow.append(tube(0.034, -0.136, 0.136, d["round"], 0.0, at))
        if d["bars"]:
            for z_band in (-0.132, 0.0, 0.132):
                trim.append(lathe([
                    (0.038, z_band - 0.008), (0.045, z_band - 0.006),
                    (0.045, z_band + 0.006), (0.038, z_band + 0.008)
                ], d["round"], at))
            for k in range(d["bars"]):
                a = 2 * math.pi * k / d["bars"]
                trim.append(tube(0.0032, -0.136, 0.136, 5, 0.0,
                                 translate(sx * CASE_X + 0.041 * math.cos(a), 0.06, CASE_Z - 0.018 + 0.041 * math.sin(a)) @ rotate(-90, "X")))
    if d["coil"]:
        trim.append(sweep(0.0085, [
            (-CASE_X, 0.24, CASE_Z - 0.018),
            (-0.032, 0.285, CASE_Z - 0.025),
            (0.032, 0.285, CASE_Z - 0.025),
            (CASE_X, 0.24, CASE_Z - 0.018)
        ], d["coil"]))
        dial_at = translate(0.0, 0.06, CASE_Z - 0.042) @ rotate(180, "Y")
        trim.append(lathe([(0.018, 0.0), (0.026, 0.0), (0.026, 0.010), (0.018, 0.010)], d["round"], dial_at))
        glow.append(lathe([(0.0, 0.005), (0.018, 0.005), (0.018, 0.009), (0.0, 0.011)], d["round"], dial_at))
    model.add("frame", "PRIMARY", frame_parts)
    model.add("tubes", "GLOW", glow)
    if trim:
        model.add("cage", "ACCENT", trim)
    model.add("straps", "STRAP", [box((x, 0.08, -0.105), (0.014, 0.19, 0.004), 0.0, 1) for x in (-0.11, 0.11)])


if __name__ == "__main__":
    finish("aether_pack", LODS, build)
