"""The Bollwerk's crown after docs/concept/rassen_klassen_uebersicht.png: a broad brass band that rises to a crest over the
brow, a ridge running back over the head, a gem in front and rivets round the band."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lathe, rivet, shell, surface_rim, sweep, translate

LODS = [{"round": 40, "tube": 6, "gem": 12, "rivets": True}, {"round": 20, "tube": 4, "gem": 8, "rivets": False}, {"round": 10, "tube": 0, "gem": 0, "rivets": False}]

BAND_Y, HEIGHT = 0.128, 0.026
RX, RZ, Z_OFF = 0.101, 0.117, -0.010
CREST = 0.034


def crest_at(around):
    front = max(0.0, math.cos(around))
    return HEIGHT + CREST * math.exp(-((1.0 - front) / 0.045) ** 1.0) + 0.012 * math.exp(-((1.0 - front - 0.30) / 0.09) ** 2)


def band(u, v):
    around = 2 * math.pi * u
    swell = 0.004 * math.sin(math.pi * v)
    y = BAND_Y - 0.010 * max(0.0, math.cos(around)) ** 2 + crest_at(around) * v
    lean = -0.012 * v
    return ((RX + swell + lean) * math.sin(around), y, (RZ + swell + lean * 0.6) * math.cos(around) + Z_OFF), (math.sin(around), 0.2, math.cos(around))


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("band", "ACCENT", [shell(band, d["round"], 3 if lod < 2 else 1, 0.006)])
    if not d["tube"]:
        return
    model.add("rims", "ACCENT", [surface_rim(band, v, d["round"], 0.003, 0.0042, d["tube"]) for v in (0.0, 1.0)])
    ridge = [(0.0, 0.196, 0.076), (0.0, 0.214, 0.040), (0.0, 0.217, 0.0), (0.0, 0.208, -0.045), (0.0, 0.182, -0.092), (0.0, 0.150, -0.121)]
    model.add("ridge", "ACCENT", [sweep(0.0085, ridge, d["tube"])])
    model.add("gem", "GLOW", [lathe([(0, 0), (0.0095, 0.0), (0.0090, 0.004), (0, 0.009)], d["gem"], translate(0.0, BAND_Y + 0.016, RZ + Z_OFF + 0.004))])
    model.add("bezel", "ACCENT", [lathe([(0.0090, -0.002), (0.0150, 0.0), (0.0140, 0.006), (0.0092, 0.006)], d["gem"], translate(0.0, BAND_Y + 0.016, RZ + Z_OFF + 0.002))])
    if d["rivets"]:
        rivets = []
        for k in range(1, 14):
            point, normal = band(k / 14, 0.45)
            rivets.append(rivet(point, normal, 0.0050, 6))
        model.add("rivets", "ACCENT", rivets)


if __name__ == "__main__":
    finish("circlet_valkyrie", LODS, build)
