import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from hair_kit import Model, catmull_rom, finish_hair, smoothstep
from hair_strands import on_scalp, spread
from hair_strips import Strips, above_hairline, from_head, scalp_strips, under_hair
from mathutils import Vector
from mm_kit import lathe, rotate, translate

LODS = [
    {"cap_u": 28, "cap_v": 12, "steps": 8, "layers": ((420, 0.0150, 0.0), (420, 0.0120, 1.0), (130, 0.0060, 1.8)),
     "bangs": 46, "bang_width": 0.0095, "framing": 9, "tail": 110, "tail_steps": 12, "tail_width": 0.0150, "band": 16},
    {"cap_u": 18, "cap_v": 8, "steps": 5, "layers": ((230, 0.0220, 0.0), (160, 0.0180, 1.2)),
     "bangs": 14, "bang_width": 0.0150, "framing": 3, "tail": 34, "tail_steps": 7, "tail_width": 0.0230, "band": 8},
    {"cap_u": 10, "cap_v": 5, "steps": 0, "layers": (), "bangs": 0, "bang_width": 0.0, "framing": 0, "tail": 7, "tail_steps": 4, "tail_width": 0.0460, "band": 0},
]
PARTING_AZ = 0.34


def toward_tie(tie_el):
    tie = Vector((0.0, math.sin(tie_el), -math.cos(tie_el)))
    return lambda n: tie - n


def bangs(strips, detail, base, max_y):
    """From the side parting: most sweep across the forehead to the right temple, the rest tuck behind the left."""
    count, steps = detail["bangs"], max(detail["steps"], 4)
    for k in range(count):
        share = (k + 0.5) / count
        left = share > 0.66
        side = 1.0 if left else -1.0
        across = (share - 0.66) / 0.34 if left else share / 0.66
        reach = 0.60 + 0.20 * across if left else 1.12 - 0.16 * across
        end = 0.02 + 0.30 * across - 0.16 * spread(k, 0.3)
        points = []
        for step in range(steps + 1):
            t = step / steps
            az = PARTING_AZ + side * (0.05 + reach * t ** 0.85)
            el = (0.60 + 0.30 * across) * (1.0 - t ** 1.7) + end * t ** 1.7
            height = base + 0.0012 + 0.0055 * math.sin(math.pi * (0.06 + 0.72 * t)) * (0.8 + 0.6 * spread(k, 0.7)) + 0.0008 * (k % 4)
            points.append(on_scalp(Vector((math.sin(az) * math.cos(el), math.sin(el), math.cos(az) * math.cos(el))), height, max_y))
        strips.add(points, from_head, detail["bang_width"] * (0.7 + 0.6 * spread(k)), 0.35 * (spread(k, 0.43) - 0.5))


def face_framing(strips, detail):
    """Loose strands from the temples past the cheekbones, ending beside the jaw."""
    steps = detail["steps"]
    for side in (-1.0, 1.0):
        for k in range(detail["framing"]):
            back, length = 0.0022 * k, 1.0 - 0.30 * spread(k)
            root = on_scalp(Vector((side * math.sin(0.98 + 0.02 * k), 0.16, math.cos(0.98 + 0.02 * k))).normalized(), 0.001)
            curl = 0.004 * math.sin(2.4 * k)
            ctrl = [root, root + Vector((side * 0.0055, -0.024, 0.003 - back)), root + Vector((side * (0.0065 + curl), -0.062 * length, 0.004 - back)),
                    root + Vector((side * (0.0010 + curl), -0.100 * length, 0.007 - back)), root + Vector((side * (-0.0070 - 2.0 * curl), -0.138 * length, 0.012 - back))]
            strips.add([catmull_rom(ctrl, t / steps) for t in range(steps + 1)], lambda p, s=side: Vector((s, 0.0, 0.55)), 0.0075 * (0.7 + 0.6 * spread(k, 0.2)),
                       0.9 * (spread(k, 0.6) - 0.5))


def tail(strips, detail, under_hat, tie_y, tie_z):
    """A full tail: strips leave the band as one bundle, swell, and thin out to staggered tips."""
    count, steps = detail["tail"], detail["tail_steps"]
    for i in range(count):
        ang = 2.399963 * i
        ring = math.sqrt((i + 0.5) / count)
        x, z = ring * math.cos(ang), ring * math.sin(ang)
        length = (0.94 if under_hat else 1.0) * (1.06 - 0.34 * ring * spread(i, 0.4))
        rise = 0.008 if under_hat else 0.030
        sway = 0.009 * math.sin(2.2 * x + 0.8) + 0.006 * (spread(i, 0.9) - 0.5)
        ctrl = [Vector((0.010 * x, tie_y + 0.009 * z, tie_z)), Vector((0.020 * x, tie_y + rise + 0.011 * z, tie_z - 0.036 - 0.006 * z)),
                Vector((0.031 * x + sway, tie_y - 0.066 * length, tie_z - 0.068 - 0.020 * z)),
                Vector((0.034 * x + sway, tie_y - 0.195 * length, tie_z - 0.070 - 0.022 * z)),
                Vector((0.022 * x - sway, tie_y - 0.350 * length, tie_z - 0.050 - 0.014 * z))]
        points = [catmull_rom(ctrl, k / steps) for k in range(steps + 1)]
        outward = Vector((x, 0.15, -z)) if ring > 0.25 else Vector((0.0, 0.2, -1.0))
        strips.add(points, lambda p, o=outward: o, detail["tail_width"] * (0.75 + 0.5 * spread(i)), 0.6 * (spread(i, 0.55) - 0.5), taper=0.25)


def build_ponytail(lod, under_hat=False):
    detail = LODS[lod]
    model = Model(lod)
    max_y = 0.158 if under_hat else None
    base = 0.0022 if under_hat else 0.0040
    tie_el = -0.14 if under_hat else 0.62
    tie_y, tie_z = (0.112, -0.119) if under_hat else (0.184, -0.101)
    flow = toward_tie(tie_el)
    strips = Strips()
    strips.solid(under_hair(detail, base, "long", max_y))

    def to_tie(n):
        return math.acos(max(-1.0, min(1.0, n.dot(flow(n) + n)))) * 0.095

    for roots, width, height in detail["layers"]:
        def lift(i, n, t, height=height):
            arch = 0.0016 + 0.0030 * smoothstep(0.3, 0.9, n.y)
            return base + arch * (0.35 + 0.8 * height) * (0.75 + 0.5 * spread(i, 0.7)) * (1.0 - 0.4 * t)
        scalp_strips(strips, roots, detail["steps"], width, inside=lambda n: above_hairline("long")(n) and to_tie(n) > 0.016, flow=flow,
                     length=lambda i, n: min(to_tie(n) * 0.96, 0.120), lift=lift, max_y=max_y, salt=0.17 * height, wave=0.0010, root_lift=0.0024)
    if detail["bangs"]:
        bangs(strips, detail, base, max_y)
        face_framing(strips, detail)
    tail(strips, detail, under_hat, tie_y, tie_z)
    strips.into(model)
    if detail["band"]:
        at = translate(0.0, tie_y, tie_z - 0.006) @ rotate(16.0 if not under_hat else -10.0, "X")
        model.add("band", "LEATHER", [lathe([(0.012, -0.010), (0.018, -0.009), (0.020, -0.003), (0.020, 0.004), (0.018, 0.010), (0.012, 0.011)], detail["band"], at)])


def main():
    finish_hair("hair_ponytail", LODS, lambda lod: build_ponytail(lod, False))
    finish_hair("hair_ponytail_hat", LODS, lambda lod: build_ponytail(lod, True))


if __name__ == "__main__":
    main()
