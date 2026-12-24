"""The standing neck guard of the pauldrons (docs/concept/classes_turnaround_all.png): a tall plate between shoulder and
neck, rising to a point in the middle, with a brass border and a raised brass spine. It is bound to the collarbone, not
to the arm, so a raised arm does not swing its point into the head."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lifted, rivet, shell, surface_rim, sweep

LODS = [
    {"across": 14, "along": 5, "rim": 6, "rivets": True},
    {"across": 8, "along": 3, "rim": 4, "rivets": False},
    {"across": 4, "along": 1, "rim": 0, "rivets": False},
]
FOOT_X, FOOT_Y = 0.160, 0.072
HALF_DEPTH = 0.094
HEIGHT, CORNER_HEIGHT = 0.080, 0.022
LEAN = 0.030
WRAP = 0.050
BELLY = 0.010
PLATE = 0.0050
RIM_RADIUS = 0.0042


def surface(u, v):
    s = 2 * u - 1
    height = CORNER_HEIGHT + (HEIGHT - CORNER_HEIGHT) * (1 - abs(s)) ** 1.5
    belly = BELLY * 4 * v * (1 - v)
    x = FOOT_X - LEAN * v * (1 - 0.4 * abs(s)) + WRAP * abs(s) ** 2.2 + belly
    return (x, FOOT_Y + height * v - 0.016 * s * s, s * HALF_DEPTH * (1 - 0.10 * v)), (1.0, 0.22, 0.45 * s)


def border(samples):
    left = [lifted(*surface(0.0, k / samples), PLATE * 0.5) for k in range(samples)]
    top = [lifted(*surface(k / (2 * samples), 1.0), PLATE * 0.5) for k in range(2 * samples + 1)]
    right = [lifted(*surface(1.0, 1 - k / samples), PLATE * 0.5) for k in range(1, samples + 1)]
    return left + top + right


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("plate", "PRIMARY", [shell(surface, d["across"], d["along"], PLATE)])
    if not d["rim"]:
        return
    trim = [sweep(RIM_RADIUS, border(d["across"] // 2), d["rim"]),
            sweep(0.0034, [lifted(*surface(0.5, 0.1 + 0.88 * k / 6), PLATE) for k in range(7)], d["rim"]),
            surface_rim(surface, 0.42, d["across"], PLATE, 0.0026, d["rim"])]
    if d["rivets"]:
        for u in (0.12, 0.3, 0.7, 0.88):
            point, normal = surface(u, 0.62)
            trim.append(rivet(lifted(point, normal, PLATE), normal, 0.0046))
    model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("pauldron_guard", LODS, build)
