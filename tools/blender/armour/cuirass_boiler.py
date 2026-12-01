import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, frame, lathe, rivet, rotate, sweep, torso_normal, torso_point, translate, tube

LODS = [
    {"bezel": 24, "rivets": 10, "pipe": 6, "teeth": 12, "rib": 9},
    {"bezel": 14, "rivets": 6, "pipe": 4, "teeth": 8, "rib": 5},
    {"bezel": 8, "rivets": 0, "pipe": 0, "teeth": 6, "rib": 3},
]

GAUGE_ANGLE, GAUGE_Y = -0.42, 0.07


def gauge_frame(lift):
    return frame(torso_point(GAUGE_ANGLE, GAUGE_Y, lift), torso_normal(GAUGE_ANGLE))


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    at = gauge_frame(0.0)
    bezel = lathe([(0, -0.004), (0.058, -0.004), (0.062, 0.006), (0.06, 0.018), (0.048, 0.022), (0.044, 0.012), (0, 0.012)], d["bezel"], at)
    trim = [bezel]
    for k in range(d["rivets"]):
        b = k * 2 * math.pi / d["rivets"]
        trim.append(rivet((0, 0, 0), (0, 0, 1), 0.0045, 6))
        trim[-1].transform(at @ translate(0.052 * math.cos(b), 0.052 * math.sin(b), 0.02))
    needle = box((0.0, 0.0, 0.017), (0.003, 0.022, 0.002), 0.0)
    needle.transform(at @ rotate(34, "Z"))
    trim.append(needle)
    ribs = []
    for sx in (-1.0, 1.0):
        path = []
        for k in range(d["rib"]):
            u = k / (d["rib"] - 1)
            path.append(torso_point(sx * 0.68 * u, -0.02 + 0.17 * u, 0.007))
        ribs.append(sweep(0.0065, path, 6))
    trim += ribs
    cog = frame(torso_point(0.0, -0.01, 0.006), torso_normal(0.0))
    boss = lathe([(0, 0), (0.042, 0), (0.042, 0.006), (0.032, 0.006), (0.028, 0.014), (0, 0.014)], d["teeth"] * 2, cog)
    trim.append(boss)
    if d["pipe"]:
        pipe = [torso_point(0.55, 0.16, 0.012), torso_point(0.72, 0.2, 0.03), torso_point(0.9, 0.25, 0.034), torso_point(1.05, 0.29, 0.02)]
        trim.append(sweep(0.0095, pipe, d["pipe"]))
    model.add("trim", "ACCENT", trim)
    model.add("dial", "GLOW", [lathe([(0, 0.0), (0.044, 0.0), (0.044, 0.014), (0, 0.014)], d["bezel"], at)])


if __name__ == "__main__":
    finish("cuirass_boiler", LODS, build)
