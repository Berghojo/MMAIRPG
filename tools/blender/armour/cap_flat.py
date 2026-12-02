import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, lathe, rotate, scale, translate

LODS = [{"round": 28, "bevel": 2}, {"round": 16, "bevel": 1}, {"round": 8, "bevel": 0}]

CROWN = 0.106
CROWN_HEIGHT = 0.075
BASE_Y = 0.156


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    lift = translate(0.0, 0.0, -0.008) @ scale(1.0, 1.0, 1.12) @ rotate(-90, "X")
    crown = lathe(list(reversed([(0, BASE_Y + CROWN_HEIGHT), (0.06, BASE_Y + CROWN_HEIGHT - 0.004), (CROWN * 0.95, BASE_Y + CROWN_HEIGHT - 0.016),
                                 (CROWN * 1.06, BASE_Y + 0.02), (CROWN * 1.06, BASE_Y), (CROWN * 1.06 - 0.006, BASE_Y), (CROWN * 0.98, BASE_Y + 0.03),
                                 (CROWN * 0.9, BASE_Y + CROWN_HEIGHT - 0.016), (0, BASE_Y + CROWN_HEIGHT - 0.014)])), d["round"], lift)
    bill = box((0.0, 0.0, 0.0), (0.075, 0.003, 0.05), 0.002, d["bevel"], translate(0.0, BASE_Y - 0.004, CROWN * 1.12 + 0.025) @ rotate(-12, "X"))
    model.add("cap", "PRIMARY", [crown, bill])


if __name__ == "__main__":
    finish("cap_flat", LODS, build)
