import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lathe, rotate, shell, torso_normal, torso_point, translate

LODS = [{"across": 18, "loops": 9, "round": 8}, {"across": 10, "loops": 5, "round": 5}, {"across": 6, "loops": 0, "round": 0}]

WIDTH = 0.04
TOP, BOTTOM = 0.17, -0.19
PLATE = 0.0045


def band(u, v):
    a = 0.8 - 1.55 * u
    y = TOP + (BOTTOM - TOP) * u + (v - 0.5) * WIDTH
    return torso_point(a, y, 0.009), torso_normal(a)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("strap", "STRAP", [shell(band, d["across"], 1, PLATE)])
    if not d["loops"]:
        return
    cartridges, caps = [], []
    for k in range(d["loops"]):
        u = 0.12 + 0.76 * k / max(1, d["loops"] - 1)
        point, normal = band(u, 0.5)
        centre = tuple(p + n * 0.016 for p, n in zip(point, normal))
        place = translate(centre[0], centre[1] - 0.02, centre[2]) @ rotate(-90, "X")
        cartridges.append(lathe([(0, 0), (0.0085, 0), (0.0085, 0.032), (0.006, 0.036), (0, 0.04)], d["round"], place))
        caps.append(lathe([(0.0092, 0.0), (0.0092, 0.008), (0, 0.008)], d["round"], place))
    model.add("cartridges", "TRIM", cartridges)
    model.add("caps", "ACCENT", caps)


if __name__ == "__main__":
    finish("bandolier", LODS, build)
