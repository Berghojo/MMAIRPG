import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, lathe, rivet, rotate, scale, shell, sweep, translate, tube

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


def visor_surface(y0, y1, stand, brow_beak=0.0):
    def surface(u, v):
        a = (2 * u - 1) * 0.72
        y = y0 + (y1 - y0) * v
        keel = max(0.0, 1.0 - abs(2 * u - 1) * 1.35)
        taper = 1.0 - 0.14 * max(0.0, 0.04 - y) / 0.10
        r = (0.130 + stand + 0.024 * (keel ** 1.55) + brow_beak * (1.0 - v) ** 1.5 * keel) * taper
        x = r * SQUASH_X * math.sin(a)
        z = r * SQUASH_Z * math.cos(a)
        nx = math.sin(a) / SQUASH_X
        nz = math.cos(a) / SQUASH_Z
        inv = 1.0 / max(math.hypot(nx, nz), 1e-6)
        return (x, y, z), (nx * inv, 0.0, nz * inv)
    return surface


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    dome = lathe([(r, z) for r, z in PROFILE], d["round"], rotate(-90, "X"))
    dome.transform(scale(SQUASH_X, 1.0, SQUASH_Z))
    u_seg = 16 if lod == 0 else 10 if lod == 1 else 6
    v_lo = 6 if lod == 0 else 4 if lod == 1 else 2
    v_hi = 4 if lod == 0 else 2 if lod == 1 else 1
    lower_visor = visor_surface(-0.052, 0.134, 0.006, 0.0)
    upper_brow = visor_surface(0.156, 0.214, 0.008, 0.012)
    parts = [dome, shell(lower_visor, u_seg, v_lo, 0.0055), shell(upper_brow, u_seg, v_hi, 0.0055)]
    model.add("shell", "PRIMARY", parts)
    glow = [box((0, 0.145, FACE_Z - 0.004), (0.068, 0.015, 0.012))]
    model.add("visor", "GLOW", glow)
    if lod > 1:
        return
    trim = []
    brow = [(0.141 * SQUASH_X * math.sin(a), 0.205, 0.141 * SQUASH_Z * math.cos(a))
            for a in [-1.9 + 3.8 * k / d["round"] for k in range(d["round"] + 1)]]
    trim.append(sweep(0.0085, brow, d["pipe"]))
    crest = [(0, 0.03 + 0.29 * math.cos(a) * 0.88, 0.29 * math.sin(a) * 0.5)
             for a in [-1.25 + 2.6 * k / 16 for k in range(17)]]
    trim.append(sweep(0.0085, crest, d["pipe"]))
    top = lathe([(0, 0.0), (0.022, 0.0), (0.022, 0.012), (0.012, 0.02), (0.012, 0.04), (0.028, 0.046), (0.028, 0.052), (0, 0.054)],
                10, rotate(-90, "X"))
    top.transform(translate(0, 0.28, -0.02))
    trim.append(top)
    visor_keel = [tuple(p + n * 0.0075 for p, n in zip(*lower_visor(0.5, k / 6))) for k in range(7)]
    trim.append(sweep(0.0044, visor_keel, d["pipe"]))
    lower_rim = [tuple(p + n * 0.0068 for p, n in zip(*lower_visor(k / u_seg, 1.0))) for k in range(u_seg + 1)]
    trim.append(sweep(0.0038, lower_rim, d["pipe"]))
    upper_rim = [tuple(p + n * 0.0068 for p, n in zip(*upper_brow(k / u_seg, 0.0))) for k in range(u_seg + 1)]
    trim.append(sweep(0.0040, upper_rim, d["pipe"]))
    for u_bar in (0.30, 0.40, 0.60, 0.70):
        bar = [tuple(p + n * 0.0068 for p, n in zip(*lower_visor(u_bar, 0.22 + 0.50 * k / 4))) for k in range(5)]
        trim.append(sweep(0.0028, bar, max(4, d["pipe"] - 2)))
    for sx in (1.0, -1.0):
        vent = tube(0.026, 0.0, 0.02, 12, 0.004, translate(sx * 0.125, 0.08, 0.0) @ rotate(sx * 90, "Y"))
        trim.append(vent)
        if d["pipe"]:
            trim.append(sweep(0.0085, [(sx * 0.13, 0.06, 0.06), (sx * 0.14, 0.1, -0.03), (sx * 0.125, 0.2, -0.1), (sx * 0.06, 0.26, -0.11)], d["pipe"]))
        for k in range(d["rivets"]):
            u_r = 0.08 if sx < 0 else 0.92
            pt, nm = lower_visor(u_r, 0.18 + 0.64 * k / max(1, d["rivets"] - 1))
            trim.append(rivet(tuple(p + n * 0.006 for p, n in zip(pt, nm)), nm, 0.0052))
    for k in range(d["stacks"]):
        a = math.pi * (0.15 + 0.7 * k / max(1, d["stacks"] - 1))
        trim.append(rivet((0.14 * SQUASH_X * math.cos(a), 0.19, 0.14 * SQUASH_Z * math.sin(a)), (math.cos(a), 0.0, math.sin(a)), 0.0045))
    model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("helm_great", LODS, build)
