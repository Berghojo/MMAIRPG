import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, blade, finish, lathe, rotate, sweep, translate

LODS = [{"ring": 32, "tube": 8, "gem": 12, "feathers": 3}, {"ring": 18, "tube": 5, "gem": 8, "feathers": 2}, {"ring": 10, "tube": 4, "gem": 0, "feathers": 1}]

BAND_Y = 0.141
RX = 0.089
RZ = 0.104
Z_OFF = -0.007
TIARA_PEAK = [(0.0, 0.0), (0.026, 0.005), (0.016, 0.026), (0.0, 0.042), (-0.016, 0.026), (-0.026, 0.005)]
FEATHER_SHAPES = [
    [(0.0, -0.004), (0.024, 0.002), (0.056, 0.024), (0.064, 0.034), (0.040, 0.026), (0.016, 0.012)],
    [(0.0, -0.002), (0.020, 0.005), (0.046, 0.032), (0.050, 0.042), (0.028, 0.028), (0.010, 0.012)],
    [(0.0, -0.004), (0.018, -0.002), (0.042, 0.010), (0.046, 0.018), (0.024, 0.012), (0.008, 0.004)],
]


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    ring = []
    for k in range(d["ring"]):
        a = 2 * math.pi * k / d["ring"]
        front = max(0.0, math.cos(a))
        dip = -0.012 * (front ** 2)
        ring.append((RX * math.sin(a), BAND_Y + dip, RZ * math.cos(a) + Z_OFF))
    accent = [sweep(0.0045, ring, d["tube"], closed=True)]
    crest = blade(TIARA_PEAK, half_thickness=0.0025,
                  matrix=translate(0.0, BAND_Y - 0.011, RZ + Z_OFF + 0.002) @ rotate(-12, "X") @ rotate(-90, "Y"))
    accent.append(crest)
    wings = []
    for sx in (-1.0, 1.0):
        for fi in range(d["feathers"]):
            shape = FEATHER_SHAPES[fi]
            pts = [(-x, y) for x, y in shape]
            ang_y = -18 if sx > 0 else 198
            ang_z = 8 + fi * 6
            mat = (translate(sx * (RX - 0.002), BAND_Y + 0.002 - fi * 0.003, Z_OFF + 0.028 - fi * 0.010)
                   @ rotate(ang_y, "Y") @ rotate(-90, "Y") @ rotate(sx * ang_z, "X"))
            wings.append(blade(pts, half_thickness=0.002, matrix=mat))
    model.add("band", "ACCENT", accent)
    model.add("wings", "ACCENT", wings)
    if d["gem"]:
        bezel_at = translate(0.0, BAND_Y - 0.004, RZ + Z_OFF + 0.005)
        model.add("gem", "GLOW", [lathe([(0, 0), (0.0085, 0.0), (0.009, 0.004), (0, 0.011)], d["gem"], bezel_at)])


if __name__ == "__main__":
    finish("circlet_valkyrie", LODS, build)
