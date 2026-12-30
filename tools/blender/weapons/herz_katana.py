"""The Ronin's great katana and scabbard in the Herzbrecher set: the standard blade in black steel with an ember line, an open
guard of two broken rings and a scabbard wound with cord.

Writes assets/models/weapons/herz_great_katana{,_scabbard}.mmm. Run: python -I herz_katana.py [out_dir]"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import great_katana as sword
import great_katana_scabbard as sheath
from mm_kit import Model, arguments, new_scene, save_and_export, sweep, translate, tube
from mm_steam import GRIP_Y
from rubin_katana import ruby_line


def broken_ring(radius, start, sweep_angle, count, z):
    turns = [start + sweep_angle * k / count for k in range(count + 1)]
    return [(radius * 0.62 * math.cos(a), GRIP_Y + radius * math.sin(a), z) for a in turns]


def open_guard(model, d):
    z, count = sword.GUARD_Z, 18 if d["rich"] else 9 if d["detail"] else 5
    sides = 6 if d["detail"] else 4
    model.add("guard_core", "METAL", tube(0.026, z - 0.012, z + 0.012, 6, 0.0, translate(0, GRIP_Y, 0)))
    model.add("guard_rings", "TRIM", [sweep(0.0060, broken_ring(0.062, 0.35 + turn, 2.45, count, z), sides) for turn in (0.0, math.pi)])
    model.add("guard_arms", "METAL", [sweep(0.0055, [(0, GRIP_Y + s * 0.022, z), (0, GRIP_Y + s * 0.060, z)], sides) for s in (1, -1)])


def build_sword(lod):
    d = sword.LODS[lod]
    model = Model(lod)
    sword.blade_iron(model, d)
    ruby_line(model, d)
    open_guard(model, d)
    sword.grip(model, d)


def build_scabbard(lod):
    sheath.build(lod)
    d = sword.LODS[lod]
    if not d["detail"]:
        return
    wound = []
    for k in range(4):
        z = 0.16 + 0.022 * k
        t = z / sword.BLADE_LENGTH
        wound.append(sweep(0.0055, [(0.026 * math.cos(a), sword.centre(t) + 0.050 * math.sin(a), z + 0.010 * math.sin(a)) for a in (2 * math.pi * n / 12 for n in range(12))], 5, closed=True))
    Model(lod).add("scabbard_cord", "CLOTH", wound)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "weapons")
    for name, build in (("herz_great_katana", build_sword), ("herz_great_katana_scabbard", build_scabbard)):
        new_scene(len(sword.LODS))
        for lod in range(len(sword.LODS)):
            build(lod)
        save_and_export(os.path.join(out_dir, name + ".blend"), os.path.join(out_dir, name + ".mmm"))


if __name__ == "__main__":
    main()
