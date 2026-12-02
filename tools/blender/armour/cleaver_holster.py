import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, rivet, rotate, translate

LODS = [
    {"bevel": 2, "studs": True, "loops": True},
    {"bevel": 1, "studs": True, "loops": False},
    {"bevel": 0, "studs": False, "loops": False},
]

THROAT = (0.092, 0.025, -0.098)
TILT = 12.0


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    place = translate(*THROAT) @ rotate(TILT, "Z")
    leather = [box((0.0, -0.03, 0.0), (0.046, 0.072, 0.018), 0.007, d["bevel"], place),
               box((0.0, 0.052, 0.0), (0.052, 0.018, 0.022), 0.005, d["bevel"], place)]
    model.add("sheath", "LEATHER", leather)
    straps = [box((0.0, 0.0, 0.0), (0.011, 0.055, 0.004), 0.0, 1, translate(THROAT[0] * 0.85, THROAT[1] + 0.078, THROAT[2] + 0.012)),
              box((0.0, -0.098, 0.0), (0.046, 0.007, 0.022), 0.0, 1, place)]
    if d["loops"]:
        straps.append(box((0.0, 0.018, 0.0), (0.052, 0.006, 0.026), 0.0, 1, place))
    model.add("straps", "STRAP", straps)
    trim = []
    if d["studs"]:
        for y in (0.02, -0.05):
            stud = rivet((0, 0, 0), (0, 0, -1), 0.007, 6)
            stud.transform(place @ translate(0.0, y, -0.0215))
            trim.append(stud)
        trim.append(box((0.0, 0.07, -0.0265), (0.03, 0.008, 0.003), 0.001, 1, place))
    model.add("studs", "ACCENT", trim)


if __name__ == "__main__":
    finish("cleaver_holster", LODS, build)
