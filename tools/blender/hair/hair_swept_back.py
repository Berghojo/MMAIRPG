import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from hair_kit import Model, finish_hair, smoothstep
from hair_strands import angles, hairline, spread
from hair_strips import Strips, above_hairline, scalp_strips, under_hair
from mathutils import Vector

LODS = [
    {"cap_u": 28, "cap_v": 12, "steps": 8, "layers": ((560, 0.0150, 0.0), (640, 0.0110, 1.0), (260, 0.0070, 1.7))},
    {"cap_u": 18, "cap_v": 8, "steps": 5, "layers": ((260, 0.0230, 0.0), (220, 0.0180, 1.2))},
    {"cap_u": 10, "cap_v": 5, "steps": 0, "layers": ()},
]
BASE = 0.0045


def growth(n):
    """Combed back from the forehead over the crown, falling to the nape."""
    behind = smoothstep(0.2, -0.6, n.z)
    side = smoothstep(0.55, 0.1, n.y)
    back = Vector((0.30 * n.x, 0.22 * (1.0 - behind), -1.0)) * (1.0 - 0.75 * behind)
    return back + Vector((0.0, -1.0, 0.0)) * (behind + 0.35 * side)


def past_nape(n):
    az, el = angles(n)
    return el < hairline(az) - 0.07


def length(i, n):
    return 0.052 + 0.056 * smoothstep(0.1, 0.8, n.z) * smoothstep(0.1, 0.5, n.y) + 0.018 * spread(i, 0.3)


def build(lod):
    detail = LODS[lod]
    model = Model(lod)
    strips = Strips()
    strips.solid(under_hair(detail, BASE, "short"))
    for roots, width, height in detail["layers"]:
        def lift(i, n, t, height=height):
            front, top = smoothstep(0.1, 0.8, n.z), smoothstep(0.35, 0.85, n.y)
            volume = (0.0012 + 0.0040 * top + 0.0100 * front * top * top) * (0.4 + height) * (0.75 + 0.5 * spread(i, 0.7))
            side = 0.0020 * smoothstep(0.55, 0.0, n.y)
            return BASE - side + volume * (1.0 - 0.5 * t * t)
        scalp_strips(strips, roots, detail["steps"], width, inside=above_hairline("short"), flow=growth, length=length, lift=lift,
                     stop=past_nape, salt=0.17 * height, wave=0.0020, root_lift=0.0014)
    strips.into(model)


if __name__ == "__main__":
    finish_hair("hair_swept_back", LODS, build)
