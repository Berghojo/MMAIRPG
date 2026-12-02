import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, lathe, rotate, translate

LODS = [{"round": 28, "bevel": 2}, {"round": 16, "bevel": 1}, {"round": 8, "bevel": 0}]

CROWN = 0.108
CROWN_HEIGHT = 0.07
BASE_Y = 0.125


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    lift = rotate(-90, "X")
    crown = lathe(list(reversed([(0, BASE_Y + CROWN_HEIGHT), (0.06, BASE_Y + CROWN_HEIGHT - 0.004), (CROWN * 0.95, BASE_Y + CROWN_HEIGHT - 0.016),
                                 (CROWN * 1.06, BASE_Y + 0.02), (CROWN * 1.08, BASE_Y), (CROWN * 1.08 - 0.006, BASE_Y), (CROWN * 0.98, BASE_Y + 0.03),
                                 (CROWN * 0.9, BASE_Y + CROWN_HEIGHT - 0.02), (0, BASE_Y + CROWN_HEIGHT - 0.02)])), d["round"], lift)
    bill = box((0.0, 0.0, 0.0), (0.075, 0.003, 0.05), 0.002, d["bevel"], translate(0.0, BASE_Y - 0.004, CROWN * 1.05 + 0.04) @ rotate(-12, "X"))
    model.add("cap", "PRIMARY", [crown, bill])


if __name__ == "__main__":
    finish("cap_flat", LODS, build)
