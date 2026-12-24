"""The copper set's leather cap: a round crown, a short curved peak and goggles pushed up, docs/concept/set_kupfer.png."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lathe, rotate, shell, sweep, translate

LODS = [{"round": 28, "rows": 7, "goggles": 16}, {"round": 16, "rows": 4, "goggles": 10}, {"round": 10, "rows": 3, "goggles": 0}]
HALF_WIDTH, HALF_DEPTH, RIM_Y, HEIGHT, Z = 0.108, 0.128, 0.112, 0.092, -0.002


def crown(u, v):
    a, lift = 2 * math.pi * u, 0.5 * math.pi * v
    puff = math.cos(lift) ** 0.62 * (1.0 + 0.05 * math.sin(math.pi * v))
    seam = 1.0 - 0.012 * abs(math.cos(3 * a)) ** 12
    point = (HALF_WIDTH * puff * seam * math.sin(a), RIM_Y + 0.010 * math.cos(a) + HEIGHT * math.sin(lift), Z + HALF_DEPTH * puff * seam * math.cos(a))
    return point, (math.sin(a) * math.cos(lift), math.sin(lift) + 0.05, math.cos(a) * math.cos(lift))


def peak(u, v):
    a = (2 * u - 1) * 1.05
    reach = 0.048 * v * math.cos(a * 1.25) ** 0.7
    return ((HALF_WIDTH + reach * 0.5) * math.sin(a), RIM_Y + 0.012 * math.cos(a) - 0.016 * v * v * math.cos(a) - 0.004 * v, Z + (HALF_DEPTH + reach) * math.cos(a)), (0.0, 1.0, 0.0)


def ring(y, grow, count):
    return [((HALF_WIDTH + grow) * math.sin(2 * math.pi * k / count), y + 0.010 * math.cos(2 * math.pi * k / count), Z + (HALF_DEPTH + grow) * math.cos(2 * math.pi * k / count)) for k in range(count)]


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("crown", "PRIMARY", [shell(crown, d["round"], d["rows"], 0.005), shell(peak, 12 if lod < 2 else 6, 3 if lod < 2 else 1, 0.005)])
    if not d["goggles"]:
        return
    model.add("strap", "STRAP", [sweep(0.0095, ring(RIM_Y + 0.030, -0.001, d["round"]), 6, closed=True)])
    cups, lenses = [], []
    for side in (-1.0, 1.0):
        at = translate(side * 0.036, RIM_Y + 0.045, Z + HALF_DEPTH - 0.014) @ rotate(-22, "X") @ rotate(side * 20, "Y")
        cups.append(lathe([(0.0, 0.0), (0.030, 0.0), (0.032, 0.008), (0.031, 0.024), (0.024, 0.027), (0.022, 0.018), (0.0, 0.018)], d["goggles"], at))
        lenses.append(lathe([(0.0, 0.017), (0.0225, 0.017), (0.0225, 0.021), (0.0, 0.024)], d["goggles"], at))
    cups.append(sweep(0.0050, [(-0.010, RIM_Y + 0.052, Z + HALF_DEPTH + 0.004), (0.010, RIM_Y + 0.052, Z + HALF_DEPTH + 0.004)], 5))
    model.add("goggles", "ACCENT", cups)
    model.add("lenses", "GLOW", lenses)


if __name__ == "__main__":
    finish("cap_worker", LODS, build)
