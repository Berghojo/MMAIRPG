import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from hair_kit import Model, finish_hair, scalp_cap, smoothstep
from hair_strands import angles, comb, hairline, scalp_lock, scalp_roots, spread
from mathutils import Vector

LODS = [
    {"cap_u": 28, "cap_v": 14, "roots": 460, "steps": 6, "width": 0.0058},
    {"cap_u": 18, "cap_v": 9, "roots": 190, "steps": 4, "width": 0.0092},
    {"cap_u": 10, "cap_v": 5, "roots": 0, "steps": 0, "width": 0.0},
]
CROWN_WHORL = Vector((0.16, 0.86, -0.48)).normalized()
FRONT = 0.38


def growth(n):
    """Away from the whorl at the crown, swept to the right over the forehead, straight down at the sides and nape."""
    top = smoothstep(0.35, 0.85, n.y)
    forehead = smoothstep(0.10, 0.75, n.z) * smoothstep(0.15, 0.5, n.y)
    return (n - CROWN_WHORL).normalized() * (0.4 + 0.6 * top) + Vector((-0.85, 0.05, 0.1)) * forehead + Vector((0.0, -1.0, 0.0)) * (1.0 - top) * 0.8


def past_fringe(n):
    az, el = angles(n)
    return el < hairline(az, FRONT) - (0.17 if abs(az) < 0.8 else 0.10)


def build_cropped(lod, under_hat=False):
    d = LODS[lod]
    model = Model(lod)
    max_y = 0.156 if under_hat else None
    hair = [scalp_cap(d["cap_u"], d["cap_v"], lift=0.0065 if under_hat else 0.0095, hairline_el=FRONT, nape_el=-0.52, ear_clear=True, max_y=max_y)]
    for i, root in scalp_roots(d["roots"]):
        az, el = angles(root)
        if el < hairline(az, FRONT) + 0.02 or (under_hat and el > 0.40):
            continue
        top = smoothstep(0.35, 0.85, root.y)
        front = smoothstep(0.2, 0.8, root.z) * smoothstep(0.3, 0.6, root.y)
        length = 0.026 - 0.010 * smoothstep(0.0, -0.45, el) + 0.024 * top + 0.010 * front + 0.010 * spread(i, 0.3)
        path = comb(root, growth, length, d["steps"], past_fringe)
        if len(path) < 3:
            continue
        base = 0.0060 if under_hat else 0.0085
        nape = smoothstep(0.0, -0.45, el)
        base -= 0.0022 * nape
        rise = (0.0025 if under_hat else 0.0035 + 0.0075 * top + 0.0045 * front) * (0.6 + 0.7 * spread(i, 0.7))
        hair.append(scalp_lock(
            path,
            lambda t, r=rise: base + r * math.sin(math.pi * (0.12 + 0.70 * t)),
            d["width"] * (0.75 + 0.5 * spread(i)),
            0.0030,
            max_y,
        ))
    model.add("hair", "HAIR", hair)


def main():
    finish_hair("hair_cropped", LODS, lambda lod: build_cropped(lod, False))
    finish_hair("hair_cropped_hat", LODS, lambda lod: build_cropped(lod, True))


if __name__ == "__main__":
    main()
