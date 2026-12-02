import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lathe, rotate, scale, translate

LODS = [{"round": 28, "band": 20}, {"round": 16, "band": 12}, {"round": 8, "band": 0}]

BRIM = 0.22
CROWN = 0.104
CROWN_HEIGHT = 0.12
BASE_Y = 0.16


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    lift = translate(0.0, 0.0, -0.012) @ scale(1.0, 1.0, 1.12) @ rotate(-90, "X")
    crown = lathe(list(reversed([(0, BASE_Y + CROWN_HEIGHT), (0.05, BASE_Y + CROWN_HEIGHT - 0.003), (CROWN * 0.92, BASE_Y + CROWN_HEIGHT - 0.012),
                   (CROWN, BASE_Y + 0.05), (CROWN * 1.04, BASE_Y), (CROWN * 1.04 - 0.006, BASE_Y), (CROWN * 0.94, BASE_Y + 0.05),
                   (CROWN * 0.88, BASE_Y + CROWN_HEIGHT - 0.015), (0, BASE_Y + CROWN_HEIGHT - 0.015)])), d["round"], lift)
    brim_profile = [(CROWN * 1.04, BASE_Y - 0.004), (BRIM * 0.6, BASE_Y - 0.01), (BRIM, BASE_Y + 0.008), (BRIM + 0.004, BASE_Y + 0.012),
                    (BRIM + 0.004, BASE_Y + 0.016), (BRIM * 0.6, BASE_Y - 0.002), (CROWN * 1.04, BASE_Y + 0.002)]
    brim = lathe(brim_profile, d["round"], lift)
    model.add("hat", "PRIMARY", [crown, brim])
    if d["band"]:
        trim = [lathe([(CROWN * 1.045, BASE_Y + 0.004), (CROWN * 1.075, BASE_Y + 0.005), (CROWN * 1.075, BASE_Y + 0.03), (CROWN * 1.045, BASE_Y + 0.031)], d["band"], lift)]
        for sx in (-1.0, 1.0):
            cup = lathe([(0.0, 0.0), (0.019, 0.0), (0.022, 0.004), (0.022, 0.018), (0.016, 0.018), (0.016, 0.006), (0.0, 0.006)], 14,
                        translate(sx * 0.034, BASE_Y + 0.024, CROWN * 1.10 - 0.008) @ rotate(sx * 16, "Y"))
            trim.append(cup)
        model.add("band", "ACCENT", trim)


if __name__ == "__main__":
    finish("hat_gunner", LODS, build)
