import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, blade, box, finish, lathe, rivet, rotate, scale, sweep, translate, tube

LODS = [
    {"round": 28, "pipe": 8, "rivets": 3, "slits": 4, "bevel": 1, "stacks": 8},
    {"round": 18, "pipe": 6, "rivets": 1, "slits": 4, "bevel": 0, "stacks": 6},
    {"round": 10, "pipe": 0, "rivets": 0, "slits": 1, "bevel": 0, "stacks": 0},
]

PROFILE = [(0, -0.045), (0.106, -0.045), (0.120, -0.005), (0.128, 0.04), (0.130, 0.11), (0.126, 0.175), (0.110, 0.225),
           (0.088, 0.262), (0.058, 0.286), (0.028, 0.298), (0, 0.304)]
SQUASH_X, SQUASH_Z = 0.91, 1.07
FACE = [(-0.072, 0.01), (-0.088, 0.11), (-0.078, 0.185), (0.0, 0.205), (0.078, 0.185), (0.088, 0.11), (0.072, 0.01),
        (0.045, -0.042), (0.0, -0.058), (-0.045, -0.042)]
FACE_Z = 0.132 * SQUASH_Z + 0.002


def facing(points):
    return [(-x, y) for x, y in points]


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    face_matrix = translate(0, 0, FACE_Z) @ rotate(-90, "Y")
    slits = []
    if d["slits"] > 1:
        slits.append(facing([(-0.056, 0.136), (0.056, 0.136), (0.052, 0.156), (0.0, 0.148), (-0.052, 0.156)])[::-1])
        for k in range(3):
            x = -0.028 + 0.028 * k
            slits.append(facing([(x - 0.005, 0.042), (x + 0.005, 0.042), (x + 0.005, 0.102), (x, 0.110), (x - 0.005, 0.102)])[::-1])
    else:
        slits.append(facing([(-0.055, 0.132), (0.055, 0.132), (0.055, 0.156), (-0.055, 0.156)])[::-1])
    dome = lathe([(r, z) for r, z in PROFILE], d["round"], rotate(-90, "X"))
    dome.transform(scale(SQUASH_X, 1.0, SQUASH_Z))
    parts = [dome, blade(facing(FACE), slits, 0.006, face_matrix)]
    model.add("shell", "PRIMARY", parts)
    glow = [box((0, 0.144, FACE_Z - 0.012), (0.062, 0.018, 0.003))]
    model.add("visor", "GLOW", glow)
    if lod > 1:
        return
    trim = []
    brow = [(0.141 * SQUASH_X * math.sin(a), 0.205, 0.141 * SQUASH_Z * math.cos(a))
            for a in [-1.9 + 3.8 * k / (d["round"]) for k in range(d["round"] + 1)]]
    trim.append(sweep(0.0085, brow, d["pipe"]))
    crest = [(0, 0.03 + 0.29 * math.cos(a) * 0.88, 0.29 * math.sin(a) * 0.5)
             for a in [-1.25 + 2.6 * k / 16 for k in range(17)]]
    trim.append(sweep(0.0085, crest, d["pipe"]))
    top = lathe([(0, 0.0), (0.022, 0.0), (0.022, 0.012), (0.012, 0.02), (0.012, 0.04), (0.028, 0.046), (0.028, 0.052), (0, 0.054)],
                10, rotate(-90, "X"))
    top.transform(translate(0, 0.28, -0.02))
    trim.append(top)
    for sx in (1.0, -1.0):
        vent = tube(0.026, 0.0, 0.02, 12, 0.004, translate(sx * 0.125, 0.08, 0.0) @ rotate(sx * 90, "Y"))
        trim.append(vent)
        if d["pipe"]:
            trim.append(sweep(0.0085, [(sx * 0.13, 0.06, 0.06), (sx * 0.14, 0.1, -0.03), (sx * 0.125, 0.2, -0.1), (sx * 0.06, 0.26, -0.11)], d["pipe"]))
        for k in range(d["rivets"]):
            trim.append(rivet((sx * 0.085, 0.02 + 0.06 * k, FACE_Z + 0.0065), (0, 0, 1), 0.006))
    for k in range(d["stacks"]):
        a = math.pi * (0.15 + 0.7 * k / max(1, d["stacks"] - 1))
        trim.append(rivet((0.14 * SQUASH_X * math.cos(a), 0.19, 0.14 * SQUASH_Z * math.sin(a)), (math.cos(a), 0.0, math.sin(a)), 0.0045))
    model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("helm_great", LODS, build)
