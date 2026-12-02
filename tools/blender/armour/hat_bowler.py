import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lathe, rotate, scale, translate

LODS = [{"round": 28, "band": 20}, {"round": 16, "band": 12}, {"round": 8, "band": 0}]

BRIM = 0.14
CROWN = 0.102
CROWN_HEIGHT = 0.105
BASE_Y = 0.162


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    lift = translate(0.0, 0.0, -0.014) @ scale(1.0, 1.0, 1.12) @ rotate(-90, "X")
    crown = lathe(list(reversed([(0, BASE_Y + CROWN_HEIGHT), (0.048, BASE_Y + CROWN_HEIGHT - 0.006), (CROWN * 0.88, BASE_Y + CROWN_HEIGHT - 0.026),
                   (CROWN, BASE_Y + 0.042), (CROWN * 1.02, BASE_Y), (CROWN * 1.02 - 0.006, BASE_Y), (CROWN * 0.92, BASE_Y + 0.042),
                   (CROWN * 0.82, BASE_Y + CROWN_HEIGHT - 0.03), (0, BASE_Y + CROWN_HEIGHT - 0.014)])), d["round"], lift)
    brim_profile = [(CROWN * 1.02, BASE_Y - 0.004), (BRIM * 0.82, BASE_Y - 0.005), (BRIM, BASE_Y + 0.01), (BRIM + 0.004, BASE_Y + 0.014),
                    (BRIM + 0.004, BASE_Y + 0.018), (BRIM * 0.82, BASE_Y + 0.002), (CROWN * 1.02, BASE_Y + 0.002)]
    brim = lathe(brim_profile, d["round"], lift)
    model.add("hat", "PRIMARY", [crown, brim])
    if d["band"]:
        trim = [lathe([(CROWN * 1.025, BASE_Y + 0.004), (CROWN * 1.055, BASE_Y + 0.005), (CROWN * 1.055, BASE_Y + 0.025), (CROWN * 1.025, BASE_Y + 0.026)], d["band"], lift)]
        model.add("band", "ACCENT", trim)


if __name__ == "__main__":
    finish("hat_bowler", LODS, build)
