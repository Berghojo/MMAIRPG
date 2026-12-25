"""The great katana's back scabbard, authored in the sword's own frame so that the stowed blade fills it."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))

from great_katana import EDGE_SHARE, centre, station, width
from mm_kit import Model, arguments, new_scene, save_and_export, shell

LODS = [{"round": 16, "along": 22, "rich": True}, {"round": 10, "along": 10, "rich": True}, {"round": 6, "along": 5, "rich": False}]
MOUTH, END = 0.082, 1.035
HALF_THICKNESS, PADDING = 0.0165, 0.011
WALL = 0.002


def sleeve(start, end, lift):
    def surface(u, v):
        a = 2 * math.pi * u
        t = start + (end - start) * v
        middle = centre(t) + (0.5 - EDGE_SHARE) * width(min(t, 1.0))
        across, along = math.cos(a), math.sin(a)
        return ((HALF_THICKNESS + lift) * across, middle + (0.5 * width(min(t, 1.0)) + PADDING + lift) * along, station(t)), (across, along, 0.0)
    return surface


def end_plate(t, lift):
    def surface(u, v):
        point, _ = sleeve(t, t + 0.001, lift)(1.0 - u, 0.0)
        middle = centre(t) + (0.5 - EDGE_SHARE) * width(1.0)
        return (point[0] * v, middle + (point[1] - middle) * v, point[2] + 0.010 * (1.0 - v * v)), (0.0, 0.0, 1.0)
    return surface


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("body", "LEATHER", [shell(sleeve(MOUTH, END, 0.0), d["round"], d["along"], WALL)])
    fittings = [shell(sleeve(MOUTH - 0.004, MOUTH + 0.040, 0.003), d["round"], 1, WALL), shell(sleeve(0.90, END + 0.004, 0.003), d["round"], 2, WALL),
                shell(end_plate(END + 0.004, 0.005), d["round"], 1, WALL)]
    if d["rich"]:
        fittings += [shell(sleeve(t, t + 0.016, 0.004), d["round"], 1, WALL) for t in (0.185, 0.31, 0.86)]
    model.add("fittings", "TRIM", fittings)
    if d["rich"]:
        wraps = [shell(sleeve(t, t + 0.013, 0.003), d["round"], 1, WALL) for t in (0.215, 0.235, 0.255, 0.275)]
        model.add("cord", "CLOTH", wraps)


def main():
    out_dir = arguments()[0] if arguments() else os.path.join(HERE, "..", "..", "..", "assets", "models", "weapons")
    new_scene(len(LODS))
    for lod in range(len(LODS)):
        build(lod)
    save_and_export(os.path.join(out_dir, "great_katana_scabbard.blend"), os.path.join(out_dir, "great_katana_scabbard.mmm"))


if __name__ == "__main__":
    main()
