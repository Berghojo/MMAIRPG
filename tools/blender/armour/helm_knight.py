"""The dark steel set's closed helm: keeled face, pointed skull, guarded eye slits, visor on cog hinges, twin breathing
filters and hoses, docs/concept/set_nachtstahl.png."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from helm_fittings import VISOR, Fittings
from plate_kit import Model, finish, lifted, shell, smoothstep, sweep

LODS = [{"round": 32, "rows": 14, "trim": 6}, {"round": 20, "rows": 8, "trim": 4}, {"round": 12, "rows": 6, "trim": 0}]
PROFILE = [(-0.118, 0.60), (-0.070, 0.86), (0.000, 0.99), (0.070, 1.02), (0.130, 0.96), (0.180, 0.74), (0.225, 0.40), (0.262, 0.12), (0.290, 0.012)]
HALF_WIDTH, FRONT, BACK, Z = 0.116, 0.128, 0.128, -0.002


def reach(y):
    for (y0, r0), (y1, r1) in zip(PROFILE, PROFILE[1:]):
        if y <= y1:
            return r0 + (r1 - r0) * smoothstep(0.0, 1.0, (y - y0) / (y1 - y0)) if y1 - y0 < 0.03 else r0 + (r1 - r0) * (y - y0) / (y1 - y0)
    return PROFILE[-1][1]


def skull(a, y):
    r, front = reach(y), max(math.cos(a), 0.0)
    keel = 0.026 * front ** 7 * smoothstep(-0.13, 0.02, y) * (1.0 - smoothstep(0.16, 0.28, y))
    chin = -0.030 * front ** 3 * smoothstep(-0.03, -0.12, y) if y < -0.03 else 0.0
    depth = FRONT if math.cos(a) > 0 else BACK
    point = (HALF_WIDTH * r * math.sin(a), y + chin, Z + depth * r * math.cos(a) + keel)
    return point, (math.sin(a), 0.35 if y > 0.15 else 0.0, math.cos(a))


def surface(u, v):
    return skull(2 * math.pi * u, PROFILE[0][0] + (PROFILE[-1][0] - PROFILE[0][0]) * v)


def strip(from_angle, to_angle, low, high, lift):
    def face(u, v):
        a = from_angle + (to_angle - from_angle) * u
        point, normal = skull(a, low(u) + (high(u) - low(u)) * v)
        return lifted(point, normal, lift), normal
    return face


def line(stops, lift, count):
    path = []
    for k in range(count + 1):
        at = k / count * (len(stops) - 1)
        i = min(int(at), len(stops) - 2)
        a, y = (stops[i][j] + (stops[i + 1][j] - stops[i][j]) * (at - i) for j in (0, 1))
        point, normal = skull(a, y)
        path.append(lifted(point, normal, lift))
    return path


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("skull", "PRIMARY", [shell(surface, d["round"], d["rows"], 0.006)])
    slits = [shell(strip(side * 0.10, side * 0.80, lambda u: 0.046 + 0.010 * u, lambda u: 0.060 + 0.020 * u, 0.003), 8 if lod < 2 else 3, 1, 0.003) for side in (-1, 1)]
    model.add("slits", "STRAP", slits)
    if not d["trim"]:
        return
    fit = Fittings(model, lod, skull, "PRIMARY", "ACCENT", "STRAP")
    fit.plate(-1.40, 1.40, lambda u: -0.100 + 0.018 * abs(2 * u - 1), lambda u: 0.040 + 0.014 * abs(2 * u - 1), 0.006, across=24, along=6)
    fit.plate(-1.40, 1.40, lambda u: 0.078 + 0.018 * abs(2 * u - 1), lambda u: 0.128 - 0.016 * abs(2 * u - 1), 0.006, across=24, along=3)
    fit.eyes(0.10, 0.80, lambda t: 0.046 + 0.010 * t, lambda t: 0.060 + 0.020 * t, 4, 0.010)
    fit.rivets([(-1.25, 0.094), (0.0, 0.088), (1.25, 0.094)], 14, VISOR)
    for side in (-1, 1):
        fit.hinge(side)
        fit.sieve(side, 0.16, 0.012, 4, 3)
        fit.filter(side, 0.88, -0.050, 0.029)
        fit.hose([(side * 1.12, -0.056), (side * 1.70, -0.052), (side * 2.30, -0.010), (side * 2.62, 0.070)])
        fit.seam(side * 2.10, 0.100, 0.215, 0.09, 6)
        fit.rivets([(side * 0.12, 0.135), (side * 0.16, 0.235)], 6)
    fit.dial(2.05, 0.066, 0.017)
    fit.louvres(-2.10, 0.080)
    fit.nape(-0.010)
    trims = [sweep(0.0058, line([(0.0, -0.100), (0.0, 0.020), (0.0, 0.120), (0.0, 0.200), (0.0, 0.280)], 0.004, 14), d["trim"]),
             sweep(0.0050, line([(math.pi, -0.080), (math.pi, 0.080), (math.pi, 0.200), (math.pi, 0.280)], 0.004, 12), d["trim"]),
             sweep(0.0055, line([(-math.pi, -0.108), (0.0, -0.108), (math.pi, -0.108)], 0.004, 28), d["trim"])]
    model.add("trim", "ACCENT", trims)


if __name__ == "__main__":
    finish("helm_knight", LODS, build)
