"""Two long feathers and a gem brooch for the court hat (worn on top of hat_gunner), docs/concept/set_koenigsgold.png."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lathe, rotate, shell, sweep, translate

LODS = [{"along": 14, "across": 6, "quill": 6, "round": 14}, {"along": 8, "across": 4, "quill": 4, "round": 8}, {"along": 5, "across": 2, "quill": 0, "round": 0}]
ROOT = (-0.088, 0.196, 0.060)
FEATHERS = (dict(side=0.235, rise=0.150, back=0.150, width=0.052), dict(side=0.190, rise=0.075, back=0.090, width=0.044))


def quill(feather, t):
    return (ROOT[0] - feather["side"] * t, ROOT[1] + feather["rise"] * math.sin(math.pi * 0.72 * t), ROOT[2] - feather["back"] * t)


def vane(feather):
    def surface(u, v):
        (x, y, z), (x1, y1, _) = quill(feather, v), quill(feather, v + 0.01)
        length = math.hypot(x1 - x, y1 - y)
        along, up = ((x1 - x) / length, (y1 - y) / length), (-(y1 - y) / length, (x1 - x) / length)
        across = 2 * u - 1
        width = feather["width"] * max(math.sin(math.pi * min(v * 0.92 + 0.05, 1.0)), 0.0) ** 0.6 * (1.0 + 0.14 * math.cos(10 * math.pi * v))
        sweep_back = 0.35 * abs(across) * width
        return (x + up[0] * across * width + along[0] * sweep_back, y + up[1] * across * width + along[1] * sweep_back, z - 0.012 * abs(across)), (0.0, 0.0, 1.0)
    return surface


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("plume", "PRIMARY", [shell(vane(f), d["across"], d["along"], 0.006) for f in FEATHERS])
    if d["quill"]:
        model.add("quills", "ACCENT", [sweep(0.0030, [quill(f, k / 8) for k in range(8)], d["quill"]) for f in FEATHERS])
        at = translate(ROOT[0] + 0.002, ROOT[1] - 0.006, ROOT[2] + 0.004) @ rotate(-48, "Y")
        model.add("brooch", "ACCENT", [lathe([(0.0, 0.0), (0.024, 0.0), (0.026, 0.008), (0.016, 0.014), (0.0, 0.014)], d["round"], at)])
        model.add("stone", "GLOW", [lathe([(0.0, 0.012), (0.014, 0.013), (0.009, 0.021), (0.0, 0.023)], 6, at)])
    return model


if __name__ == "__main__":
    finish("hat_plume", LODS, build)
