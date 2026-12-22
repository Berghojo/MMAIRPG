import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from hair_kit import Model, catmull_rom, finish_hair, scalp_cap, smoothstep
from hair_strands import angles, comb, hairline, scalp_lock, scalp_roots, slim_lock, spread
from mathutils import Vector
from mm_kit import lathe, rotate, translate

LODS = [
    {"cap_u": 28, "cap_v": 14, "roots": 250, "steps": 7, "width": 0.0062, "bangs": 13, "tail": 40, "tail_steps": 11, "tail_width": 0.0072, "band": 14},
    {"cap_u": 18, "cap_v": 9, "roots": 120, "steps": 4, "width": 0.0095, "bangs": 6, "tail": 18, "tail_steps": 8, "tail_width": 0.0120, "band": 8},
    {"cap_u": 10, "cap_v": 5, "roots": 0, "steps": 0, "width": 0.0, "bangs": 0, "tail": 6, "tail_steps": 5, "tail_width": 0.0230, "band": 0},
]
FRONT = 0.38
PARTING_AZ = 0.34


def toward_tie(tie_el):
    tie = Vector((0.0, math.sin(tie_el), -math.cos(tie_el)))
    return lambda n: tie - n


def bang_paths(count, steps):
    """Strands from the side parting: most sweep across the forehead to the right temple, the rest tuck behind the left."""
    for k in range(count):
        share = (k + 0.5) / count
        left = share > 0.68
        side = 1.0 if left else -1.0
        across = (share - 0.68) / 0.32 if left else share / 0.68
        reach = 0.42 + 0.16 * across if left else 0.86 - 0.12 * across
        drop = 0.36 - 0.25 * (1.0 - across)
        path = []
        for step in range(steps + 1):
            t = step / steps
            az = PARTING_AZ + side * reach * t ** 0.9 * (1.0 if left else 1.35)
            el = (0.62 + 0.20 * across) * (1.0 - t ** 1.5) + drop * t ** 1.5
            path.append(Vector((math.sin(az) * math.cos(el), math.sin(el), math.cos(az) * math.cos(el))))
        yield k, path


def face_framing(steps, width):
    for side in (-1.0, 1.0):
        for k in range(6):
            back, length = 0.0035 * k, 1.0 - 0.12 * spread(k)
            ctrl = [(side * 0.071, 0.158, 0.044 - back), (side * 0.083, 0.116, 0.041 - back), (side * (0.080 - 0.001 * k), 0.158 - 0.090 * length, 0.045 - back),
                    (side * 0.070, 0.158 - 0.130 * length, 0.049 - back), (side * (0.060 + 0.002 * k), 0.158 - 0.160 * length, 0.052 - back)]
            yield slim_lock([catmull_rom(ctrl, t / steps) for t in range(steps + 1)], lambda p: p - Vector((0.0, p.y, -0.01)), width * (1.0 - 0.10 * k), 0.0024)


def tail_strands(d, under_hat, tie_y, tie_z):
    """A full tail: strands leave the band as one bundle, swell, and thin out to staggered tips."""
    count = d["tail"]
    for i in range(count):
        ang = 2.399963 * i
        ring = math.sqrt((i + 0.5) / count)
        x, z = ring * math.cos(ang), ring * math.sin(ang)
        length = (0.94 if under_hat else 1.0) * (1.02 - 0.24 * ring * spread(i, 0.4))
        rise = 0.010 if under_hat else 0.040
        sway = 0.008 * math.sin(2.2 * x + 0.8)
        ctrl = [(0.010 * x, tie_y + 0.008 * z, tie_z), (0.021 * x, tie_y + rise + 0.012 * z, tie_z - 0.038 - 0.006 * z),
                (0.037 * x + sway, tie_y - 0.070 * length, tie_z - 0.074 - 0.024 * z), (0.040 * x + sway, tie_y - 0.200 * length, tie_z - 0.074 - 0.026 * z),
                (0.017 * x - sway, tie_y - 0.350 * length, tie_z - 0.054 - 0.011 * z)]
        axis = Vector((0.0, 0.0, tie_z - 0.070))
        steps = d["tail_steps"]
        yield slim_lock([catmull_rom(ctrl, k / steps) for k in range(steps + 1)], lambda p: Vector((p.x, 0.0, p.z - axis.z)) + Vector((0.0, 0.0, -0.004)),
                        d["tail_width"] * (0.75 + 0.5 * spread(i)), 0.0042 if count > 10 else 0.012)


def build_ponytail(lod, under_hat=False):
    d = LODS[lod]
    model = Model(lod)
    max_y = 0.158 if under_hat else None
    base = 0.0066 if under_hat else 0.0088
    hair = [scalp_cap(d["cap_u"], d["cap_v"], lift=base, hairline_el=FRONT, nape_el=-0.52, ear_clear=True, max_y=max_y)]
    tie_el = -0.14 if under_hat else 0.62
    tie_y = 0.112 if under_hat else 0.184
    tie_z = -0.122 if under_hat else -0.106
    flow = toward_tie(tie_el)
    for i, root in scalp_roots(d["roots"]):
        az, el = angles(root)
        if el < hairline(az, FRONT) + 0.01:
            continue
        distance = math.acos(max(-1.0, min(1.0, root.dot(flow(root) + root)))) * 0.095
        path = comb(root, flow, min(distance * 0.94, 0.095), d["steps"])
        if distance < 0.018 or len(path) < 3:
            continue
        rise = 0.0022 + 0.0022 * spread(i, 0.7)
        hair.append(scalp_lock(path, lambda t, r=rise: base + r * math.sin(math.pi * (0.10 + 0.80 * t)), d["width"] * (0.8 + 0.4 * spread(i)), 0.0024, max_y))
    if d["bangs"]:
        for k, path in bang_paths(d["bangs"], d["steps"] + 1):
            hair.append(scalp_lock(path, lambda t, k=k: base + 0.0030 + 0.0045 * math.sin(math.pi * (0.1 + 0.8 * t)) + 0.0012 * (k % 3), d["width"] * 1.15, 0.0028, max_y))
        hair.extend(face_framing(d["steps"] + 1, d["width"] * 0.85))
    hair.extend(tail_strands(d, under_hat, tie_y, tie_z))

    model.add("hair", "HAIR", hair)

    if d["band"]:
        at = translate(0.0, tie_y, tie_z - 0.006) @ rotate(16.0 if not under_hat else -10.0, "X")
        band = lathe([
            (0.014, -0.011), (0.021, -0.010), (0.023, -0.003), (0.023, 0.004),
            (0.021, 0.011), (0.014, 0.012),
        ], d["band"], at)
        model.add("band", "LEATHER", [band])


def main():
    finish_hair("hair_ponytail", LODS, lambda lod: build_ponytail(lod, False))
    finish_hair("hair_ponytail_hat", LODS, lambda lod: build_ponytail(lod, True))


if __name__ == "__main__":
    main()
