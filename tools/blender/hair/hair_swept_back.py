import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from hair_kit import Model, finish_hair, scalp_cap, smoothstep
from hair_strands import angles, comb, hairline, scalp_lock, scalp_roots, spread
from mathutils import Vector

LODS = [
    {"cap_u": 28, "cap_v": 14, "roots": 420, "steps": 7, "width": 0.0062},
    {"cap_u": 18, "cap_v": 9, "roots": 160, "steps": 4, "width": 0.0100},
    {"cap_u": 10, "cap_v": 5, "roots": 0, "steps": 0, "width": 0.0},
]
FRONT = 0.46


def growth(n):
    """Combed back from the forehead over the crown, falling to the nape."""
    behind = smoothstep(0.2, -0.6, n.z)
    return Vector((0.35 * n.x, 0.25 * (1.0 - behind), -1.0)) * (1.0 - 0.75 * behind) + Vector((0.0, -1.0, 0.0)) * behind


def past_nape(n):
    az, el = angles(n)
    return el < hairline(az, FRONT, -0.56) - 0.10


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    hair = [scalp_cap(d["cap_u"], d["cap_v"], lift=0.0095, hairline_el=FRONT, nape_el=-0.56, ear_clear=True)]
    for i, root in scalp_roots(d["roots"]):
        az, el = angles(root)
        if el < hairline(az, FRONT, -0.56) + 0.01:
            continue
        front = smoothstep(0.1, 0.8, root.z)
        top = smoothstep(0.35, 0.85, root.y)
        path = comb(root, growth, 0.046 + 0.040 * front + 0.014 * spread(i, 0.3), d["steps"], past_nape)
        if len(path) < 3:
            continue
        volume = (0.004 + 0.010 * top + 0.012 * front * top) * (0.65 + 0.6 * spread(i, 0.7))
        hair.append(scalp_lock(path, lambda t, v=volume: 0.0085 + v * math.sin(math.pi * (0.08 + 0.90 * t)), d["width"] * (0.75 + 0.5 * spread(i)), 0.0032))
    model.add("hair", "HAIR", hair)


if __name__ == "__main__":
    finish_hair("hair_swept_back", LODS, build)
