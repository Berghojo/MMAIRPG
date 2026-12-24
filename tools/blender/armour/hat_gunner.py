import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lathe, rotate, shell, sweep, translate

LODS = [{"round": 32, "band": 24, "goggles": 16}, {"round": 18, "band": 14, "goggles": 10}, {"round": 10, "band": 0, "goggles": 0}]

BRIM = 0.225
CROWN = 0.103
CROWN_HEIGHT = 0.118
BASE_Y = 0.158
FRONT_REACH = 0.72
FRONT_LIFT = 0.012
Z_SHIFT = -0.012


def brim_surface(u, v):
    a = 2 * math.pi * u
    ca, sa = math.cos(a), math.sin(a)
    front = max(0.0, ca) ** 1.5
    reach = 1.0 - (1.0 - FRONT_REACH) * front
    r = CROWN * 1.01 + (BRIM - CROWN * 1.01) * v * reach
    x = r * sa
    z = r * ca * 1.11 + Z_SHIFT
    front_dip = (FRONT_LIFT if ca > 0.0 else -0.022) * (v ** 1.6) * (ca ** 2)
    side_curl = 0.020 * (v ** 2.1) * (sa ** 2)
    y = BASE_Y + front_dip + side_curl
    return (x, y, z), (0.0, 1.0, 0.0)


def crown_surface(u, v):
    a = 2 * math.pi * u
    ca, sa = math.cos(a), math.sin(a)
    taper = 1.04 - 0.18 * v - 0.08 * (v ** 2)
    pinch = 1.0 - 0.16 * max(0.0, ca) * (v ** 1.4) * (1.0 - abs(ca) ** 2)
    r = CROWN * taper * pinch
    x = r * sa
    z = r * ca * 1.11 + Z_SHIFT
    y = BASE_Y + CROWN_HEIGHT * v
    if v > 0.85:
        dip = 0.014 * ((v - 0.85) / 0.15) * (1.0 - 0.6 * abs(ca))
        y -= dip
    return (x, y, z), (sa, 0.15, ca)


def lid_surface(u, v):
    (x, y, z), _ = crown_surface(u, 1.0)
    inward = 1.0 - v
    dent = 0.010 * math.sin(0.5 * math.pi * v)
    centre_y = BASE_Y + CROWN_HEIGHT - 0.009
    return (x * inward, y * inward + centre_y * v - dent * (1.0 - 0.4 * v), (z - Z_SHIFT) * inward + Z_SHIFT), (0.0, 1.0, 0.0)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    lid = shell(lid_surface, d["round"], 3 if lod < 2 else 1, 0.004)
    crown = shell(crown_surface, d["round"], 6 if lod < 2 else 3, 0.005)
    brim = shell(brim_surface, d["round"], 5 if lod < 2 else 2, 0.005)
    model.add("hat", "PRIMARY", [crown, lid, brim])
    if d["band"]:
        trim, lenses = [], []
        band_ring = [(CROWN * 1.04 * math.sin(2 * math.pi * k / d["band"]), BASE_Y + 0.015, CROWN * 1.04 * 1.11 * math.cos(2 * math.pi * k / d["band"]) + Z_SHIFT)
                     for k in range(d["band"])]
        trim.append(sweep(0.012, band_ring, 6, closed=True))
        brim_edge = [brim_surface(k / d["round"], 1.0)[0] for k in range(d["round"])]
        trim.append(sweep(0.0032, brim_edge, 5, closed=True))
        for sx in (-1.0, 1.0):
            at = translate(sx * 0.035, BASE_Y + 0.026, CROWN * 1.10 + Z_SHIFT + 0.006) @ rotate(-8, "X") @ rotate(sx * 18, "Y")
            cup = lathe([
                (0.016, 0.0), (0.022, 0.0), (0.024, 0.005), (0.024, 0.018),
                (0.019, 0.021), (0.016, 0.018), (0.016, 0.005)
            ], d["goggles"], at)
            trim.append(cup)
            lenses.append(lathe([(0.0, 0.012), (0.0165, 0.012), (0.0165, 0.017), (0.0, 0.020)], d["goggles"], at))
        trim.append(sweep(0.004, [(-0.014, BASE_Y + 0.026, CROWN * 1.11 + Z_SHIFT + 0.016),
                                  (0.0, BASE_Y + 0.030, CROWN * 1.11 + Z_SHIFT + 0.020),
                                  (0.014, BASE_Y + 0.026, CROWN * 1.11 + Z_SHIFT + 0.016)], 5))
        model.add("band", "ACCENT", trim)
        model.add("lenses", "GLOW", lenses)


if __name__ == "__main__":
    finish("hat_gunner", LODS, build)
