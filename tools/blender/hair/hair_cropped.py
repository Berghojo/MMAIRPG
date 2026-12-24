import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from hair_kit import Model, finish_hair, smoothstep
from hair_strands import angles, hairline, spread
from hair_strips import Strips, above_hairline, scalp_strips, under_hair
from mathutils import Vector

LODS = [
    {"cap_u": 28, "cap_v": 12, "steps": 6, "layers": ((620, 0.0150, 0.0), (760, 0.0120, 1.0), (300, 0.0070, 1.9))},
    {"cap_u": 18, "cap_v": 8, "steps": 4, "layers": ((330, 0.0210, 0.0), (260, 0.0170, 1.2))},
    {"cap_u": 10, "cap_v": 5, "steps": 0, "layers": ()},
]
CROWN_WHORL = Vector((0.16, 0.86, -0.48)).normalized()


def growth(n):
    """Away from the whorl at the crown, swept to the right over the forehead, straight down at the sides and nape."""
    top = smoothstep(0.35, 0.85, n.y)
    forehead = smoothstep(0.10, 0.75, n.z) * smoothstep(0.15, 0.5, n.y)
    return (n - CROWN_WHORL).normalized() * (0.4 + 0.6 * top) + Vector((-0.95, 0.10, 0.05)) * forehead + Vector((0.0, -1.0, 0.0)) * (1.0 - top) * 0.8


def past_fringe(n):
    az, el = angles(n)
    return el < hairline(az) - (0.16 if abs(az) < 0.8 else 0.06)


def top_and_front(n):
    return smoothstep(0.35, 0.85, n.y), smoothstep(0.2, 0.8, n.z) * smoothstep(0.3, 0.6, n.y)


def build_cropped(lod, under_hat=False):
    detail = LODS[lod]
    model = Model(lod)
    max_y = 0.156 if under_hat else None
    base = 0.0025 if under_hat else 0.0045
    strips = Strips()
    strips.solid(under_hair(detail, base, "short", max_y))

    def length(i, n):
        top, front = top_and_front(n)
        nape = smoothstep(0.0, -0.45, angles(n)[1])
        return 0.030 - 0.012 * nape + 0.026 * top + 0.012 * front + 0.012 * spread(i, 0.3)

    for roots, width, height in detail["layers"]:
        def lift(i, n, t, height=height):
            top, front = top_and_front(n)
            nape = smoothstep(0.0, -0.45, angles(n)[1])
            volume = 0.0016 if under_hat else 0.0016 + 0.0052 * top + 0.0046 * front
            side = 0.0022 * smoothstep(0.55, 0.0, n.y)
            return base - 0.0010 * nape - side + (volume * (0.35 + height) * (0.7 + 0.6 * spread(i, 0.7)) * (1.0 - 0.45 * t))
        scalp_strips(strips, roots, detail["steps"], width, inside=lambda n: above_hairline("short")(n) and not (under_hat and n.y > 0.42),
                     flow=growth, length=length, lift=lift, stop=past_fringe, max_y=max_y, salt=0.17 * height, wave=0.0025)
    strips.into(model)


def main():
    finish_hair("hair_cropped", LODS, lambda lod: build_cropped(lod, False))
    finish_hair("hair_cropped_hat", LODS, lambda lod: build_cropped(lod, True))


if __name__ == "__main__":
    main()
