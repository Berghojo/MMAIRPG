"""The Ronin's great katana and scabbard in the Rubinglut set: the standard sword's blade in black lacquer with a glowing
ruby line instead of the brass inlay, a guard of gold-edged crescents and a scabbard with gold crescents.

Writes assets/models/weapons/rubin_great_katana{,_scabbard}.mmm. Run: python -I rubin_katana.py [out_dir]"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import great_katana as sword
import great_katana_scabbard as sheath
from mm_kit import Model, arguments, box, frame, new_scene, save_and_export, translate, tube
from mm_steam import GRIP_Y
from set_weapons import gem, horns


def ruby_line(model, d):
    pieces = 26 if d["rich"] else 12 if d["detail"] else 4
    line = []
    for side in (1, -1):
        for k in range(pieces):
            t = 0.05 + 0.78 * (k + 0.5) / pieces
            y = sword.edge_y(t) + 0.72 * sword.width(t)
            slope = math.atan2(2 * sword.CURVE_RISE * t, sword.BLADE_LENGTH)
            place = frame((side * (sword.half_thickness(sword.station(t), y) + 0.0006), y, sword.station(t)), (0, math.sin(slope), math.cos(slope)))
            line.append(box((0, 0, 0), (0.0010, 0.0050, 0.41 * sword.BLADE_LENGTH / pieces), 0.0, 1, place))
    model.add("ruby_line", "GLOW", line)


def crescent_guard(model, d):
    sizes = {"near": d["rich"], "mid": d["detail"]}
    z = sword.GUARD_Z
    horns(model, "guard_horns", [((z, GRIP_Y - 0.014), (-1.95, -0.15), 0.155, 0.017), ((z, GRIP_Y + 0.014), (1.95, 0.15), 0.125, 0.015)], sizes)
    model.add("guard_core", "METAL", tube(0.027, z - 0.013, z + 0.013, 6, 0.0, translate(0, GRIP_Y, 0)))
    if d["detail"]:
        model.add("guard_rings", "TRIM", [tube(0.031, z + s * 0.013 - 0.003, z + s * 0.013 + 0.003, 6, 0.0, translate(0, GRIP_Y, 0)) for s in (1, -1)])
        model.add("guard_rubies", "GLOW", [gem((s * 0.023, GRIP_Y, z), (s, 0, 0), 0.011, 0.012, 6) for s in (1, -1)])


def build_sword(lod):
    d = sword.LODS[lod]
    model = Model(lod)
    sword.blade_iron(model, d)
    ruby_line(model, d)
    crescent_guard(model, d)
    sword.grip(model, d)


def build_scabbard(lod):
    sheath.build(lod)
    d = sword.LODS[lod]
    sizes = {"near": d["rich"], "mid": d["detail"]}
    horns(Model(lod), "scabbard_horns", [((0.20, sword.centre(0.10) + 0.045), (0.95, 0.10), 0.22, 0.020), ((0.34, sword.centre(0.20) + 0.045), (0.95, 0.15), 0.17, 0.017)], sizes)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "weapons")
    for name, build in (("rubin_great_katana", build_sword), ("rubin_great_katana_scabbard", build_scabbard)):
        new_scene(len(sword.LODS))
        for lod in range(len(sword.LODS)):
            build(lod)
        save_and_export(os.path.join(out_dir, name + ".blend"), os.path.join(out_dir, name + ".mmm"))


if __name__ == "__main__":
    main()
