"""Chunky low-poly hair after docs/concept/schuetze_klassenwahl.png: solid faceted locks over a dark cap, no strips.

hair_choppy: short cut, the top combed back to the right with a ragged fringe. hair_bob: layered short cut with a side parting,
thick curved locks, tips flicked outwards and a fringe swept across the forehead."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from hair_kit import Model, catmull_rom, finish_hair, scalp_cap, skull_point_normal, smoothstep
from hair_strands import angles, comb, hairline, on_scalp, scalp_roots, slim_lock
from hair_cropped import growth, past_fringe
from hair_strips import from_head
import bmesh
from mathutils import Vector
from mm_kit import frame, merge, tube

LODS = [
    {"cap": (16, 7), "roots": 120, "steps": 3, "every": 1},
    {"cap": (12, 5), "roots": 60, "steps": 2, "every": 2},
    {"cap": (10, 4), "roots": 0, "steps": 0, "every": 3},
]
CAP_LIFT = 0.007


def cap(detail, shape):
    return scalp_cap(*detail["cap"], CAP_LIFT if detail["roots"] else 0.014, lambda az: hairline(az, shape) + 0.02)


def build_choppy(lod):
    detail = LODS[lod]
    pieces = [cap(detail, "short")]
    for i, root in scalp_roots(detail["roots"]) if detail["roots"] else []:
        az, el = angles(root)
        if el < hairline(az, "short") + 0.05:
            continue
        top = smoothstep(0.35, 0.85, root.y)
        front = smoothstep(0.2, 0.8, root.z) * smoothstep(0.3, 0.6, root.y)
        path = comb(root, growth, 0.034 + 0.024 * top + 0.010 * front + 0.004 * (i % 3), detail["steps"], past_fringe)
        if len(path) < 2:
            continue
        last = len(path) - 1
        peak = 0.008 + 0.010 * top - 0.007 * front + 0.002 * (i % 2)
        points = [on_scalp(n, 0.002 + peak * math.sin(math.pi * (0.18 + 0.60 * k / last))) for k, n in enumerate(path)]
        width = (0.015 + 0.004 * top) * (1.0 if lod == 0 else 1.4)
        pieces.append(slim_lock(points, from_head, width, 0.007 + 0.003 * top))
    Model(lod).add("hair", "HAIR", merge(pieces))


PARTING = 0.30
# (azimuth, height where it leaves the skull, tip height, flick outwards, lift, half width)
UNDER_LAYER = [
    (0.98, 0.10, 0.020, -0.004, 0.012, 0.020), (1.30, 0.05, -0.012, 0.002, 0.014, 0.022), (1.66, 0.02, -0.020, 0.004, 0.014, 0.024),
    (2.04, 0.00, -0.024, 0.006, 0.013, 0.024), (2.42, -0.05, -0.030, 0.004, 0.013, 0.024), (2.80, -0.10, -0.034, 0.000, 0.013, 0.024),
    (3.14, -0.10, -0.044, -0.002, 0.013, 0.024), (-0.98, 0.10, 0.012, -0.004, 0.012, 0.020), (-1.30, 0.05, -0.014, 0.004, 0.014, 0.022),
    (-1.66, 0.02, -0.022, 0.006, 0.014, 0.024), (-2.04, 0.00, -0.026, 0.004, 0.013, 0.024), (-2.42, -0.05, -0.030, 0.004, 0.013, 0.024),
    (-2.80, -0.10, -0.036, 0.000, 0.013, 0.024),
]
MIDDLE_LAYER = [
    (1.14, 0.34, 0.040, 0.034, 0.025, 0.027), (1.52, 0.30, 0.026, 0.046, 0.026, 0.029), (1.92, 0.26, 0.020, 0.046, 0.026, 0.030),
    (2.34, 0.22, 0.014, 0.034, 0.025, 0.030), (2.78, 0.18, 0.004, 0.019, 0.025, 0.031), (-1.16, 0.34, 0.034, 0.040, 0.025, 0.027),
    (-1.54, 0.30, 0.024, 0.056, 0.026, 0.029), (-1.94, 0.26, 0.018, 0.053, 0.026, 0.030), (-2.36, 0.22, 0.012, 0.037, 0.025, 0.030),
    (-2.80, 0.18, 0.002, 0.019, 0.025, 0.031),
]
TOP_LAYER = [
    (0.98, 0.62, 0.088, 0.025, 0.034, 0.030), (1.36, 0.60, 0.074, 0.050, 0.036, 0.033), (1.80, 0.58, 0.066, 0.056, 0.037, 0.034),
    (2.26, 0.54, 0.060, 0.040, 0.037, 0.034), (2.72, 0.50, 0.048, 0.025, 0.036, 0.035), (3.16, 0.48, 0.040, 0.019, 0.036, 0.035),
    (-1.38, 0.60, 0.076, 0.059, 0.036, 0.033), (-1.82, 0.58, 0.068, 0.065, 0.037, 0.034), (-2.28, 0.54, 0.060, 0.043, 0.037, 0.034),
    (-2.74, 0.50, 0.046, 0.022, 0.036, 0.035),
]
# swept strokes over the forehead: (azimuth, elevation, lift) from the parting to the tip
SWEPT_FRINGE = [
    ([(PARTING, 0.88, 0.014), (0.16, 0.74, 0.027), (-0.12, 0.54, 0.032), (-0.44, 0.27, 0.031), (-0.74, -0.03, 0.028), (-0.94, -0.36, 0.024)], 0.030),
    ([(PARTING, 1.02, 0.018), (0.06, 0.88, 0.033), (-0.30, 0.66, 0.039), (-0.66, 0.36, 0.039), (-0.96, 0.05, 0.038), (-1.18, -0.20, 0.046)], 0.033),
    ([(PARTING, 1.20, 0.022), (-0.10, 1.04, 0.037), (-0.54, 0.80, 0.043), (-0.96, 0.50, 0.043), (-1.26, 0.22, 0.045), (-1.52, 0.02, 0.060)], 0.034),
    ([(PARTING, 1.36, 0.022), (-0.44, 1.20, 0.038), (-1.00, 0.94, 0.043), (-1.42, 0.62, 0.044), (-1.72, 0.36, 0.051), (-1.96, 0.20, 0.068)], 0.034),
    ([(PARTING, 0.88, 0.014), (0.46, 0.74, 0.026), (0.68, 0.48, 0.029), (0.86, 0.16, 0.027), (0.96, -0.14, 0.022), (0.96, -0.44, 0.014)], 0.027),
    ([(PARTING, 1.10, 0.018), (0.58, 0.94, 0.034), (0.90, 0.64, 0.037), (1.10, 0.30, 0.036), (1.24, 0.02, 0.040), (1.38, -0.18, 0.054)], 0.030),
]
TIP_BEND, SHORTENED = 0.026, 0.012
SECTION = [(-1.0, -0.35), (-0.62, 0.62), (0.0, 1.0), (0.62, 0.62), (1.0, -0.35)]


def full_lock(points, outward, width, thickness):
    """A thick closed lock with a rounded back: slim at the root, full in the middle, drawn to a pointed tip."""
    bm = bmesh.new()
    rings, last = [], len(points) - 1
    for i, p in enumerate(points):
        t = i / last
        tangent = (points[min(i + 1, last)] - points[max(i - 1, 0)]).normalized()
        out = outward(p)
        out = (out - tangent * out.dot(tangent)).normalized()
        side = tangent.cross(out)
        body = (0.45 + 0.55 * smoothstep(0.0, 0.35, t)) * max(0.04, 1.0 - t ** 4.5)
        rings.append([bm.verts.new(p + side * (sx * width * body) + out * (sy * thickness * body)) for sx, sy in SECTION])
    for a, b in zip(rings, rings[1:]):
        for k in range(len(SECTION)):
            m = (k + 1) % len(SECTION)
            bm.faces.new((a[k], a[m], b[m], b[k]))
    bm.faces.new(rings[0])
    bm.faces.new(tuple(reversed(rings[-1])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def layered_lock(azimuth, leaves, tip_y, flick, lift, samples):
    """From the parting over the crown, down the skull to elevation `leaves`, then free to `tip_y` with a flicked tip."""
    keys = [skull_point_normal(PARTING * (1.0 - share) + azimuth * share, el, height)[0]
            for share, el, height in ((0.40, 1.40, lift * 0.6), (0.86, 1.08, lift), (1.0, leaves + 0.24, lift), (1.0, leaves, lift))]
    hang = keys[-1]
    outward = Vector((math.sin(azimuth), 0.0, math.cos(azimuth)))
    backward = Vector((math.cos(azimuth), 0.0, -math.sin(azimuth))) * math.copysign(TIP_BEND * abs(math.sin(azimuth)), azimuth)
    tip_y += SHORTENED
    for share, out in ((0.55, 0.16), (1.0, 1.0)):
        keys.append(Vector((hang.x, hang.y + (tip_y - hang.y) * share, hang.z)) + (outward * flick + backward) * out)
    return [catmull_rom(keys, k / samples) for k in range(samples + 1)]


def build_bob(lod):
    """Layered short cut with a side parting after the body reference sheet: three layers of thick locks, tips flicked out."""
    detail = LODS[lod]
    samples = (9, 6, 4)[lod]
    wide = (1.0, 1.15, 1.7)[lod]
    lock = full_lock if lod < 2 else slim_lock
    pieces = [cap(detail, "long")]
    for layer in (UNDER_LAYER, MIDDLE_LAYER, TOP_LAYER)[:: 1 if lod < 2 else 2]:
        for k, (az, leaves, tip, flick, lift, width) in enumerate(layer):
            if lod == 2 and k % 2:
                continue
            pieces.append(lock(layered_lock(az, leaves, tip, flick, lift, samples), from_head, width * wide * 1.12, 0.015))
    for stroke, width in SWEPT_FRINGE[:: 1 if lod < 2 else 2]:
        keys = [skull_point_normal(az, el, lift)[0] for az, el, lift in stroke]
        pieces.append(lock([catmull_rom(keys, k / samples) for k in range(samples + 1)], from_head, width * wide, 0.012))
    Model(lod).add("hair", "HAIR", merge(pieces))


TIE = Vector((0.0, 0.205, -0.125))
TIED_LOCKS = [0.0, 0.36, 0.74, 1.10, 1.52, 1.92, 2.32, 2.74, math.pi]
TAIL_LOCKS = [(0.0, 0.0, 0.400, 0.034), (0.016, 0.010, 0.330, 0.028), (-0.016, 0.008, 0.350, 0.028), (0.010, -0.014, 0.290, 0.026), (-0.011, -0.013, 0.310, 0.026)]


def tied_lock(azimuth, samples):
    """From the hairline over the skull to the tie high at the back of the head."""
    edge, _ = skull_point_normal(azimuth, hairline(azimuth, "long") + 0.02, 0.003)
    keys = [edge]
    for share in (0.30, 0.62):
        towards = edge.lerp(TIE, share)
        n = from_head(towards).normalized()
        keys.append(on_scalp(n, 0.016))
    keys.append(TIE)
    return [catmull_rom(keys, k / samples) for k in range(samples + 1)]


def build_tied(lod):
    detail = LODS[lod]
    samples = (5, 4, 3)[lod]
    wide = (1.0, 1.2, 1.5)[lod]
    pieces = [cap(detail, "long")]
    azimuths = TIED_LOCKS if lod == 0 else TIED_LOCKS[::2]
    for az in azimuths + [-a for a in azimuths if 0.0 < a < math.pi]:
        pieces.append(slim_lock(tied_lock(az, samples), from_head, 0.026 * wide, 0.011))
    for x, z, length, width in TAIL_LOCKS[: (5, 3, 1)[lod]]:
        keys = [TIE, TIE + Vector((x, 0.018, -0.030 + z)), TIE + Vector((x * 1.6, -0.35 * length, -0.052 + z)), TIE + Vector((x * 1.2, -length, -0.030 + z))]
        pieces.append(slim_lock([catmull_rom(keys, k / samples) for k in range(samples + 1)], lambda p: p - Vector((0.0, p.y, -0.10)), width * wide, 0.014))
    model = Model(lod)
    model.add("hair", "HAIR", merge(pieces))
    if lod < 2:
        model.add("tie", "TRIM", tube(0.019, -0.010, 0.010, 6, 0.0, frame(TIE + Vector((0.0, 0.004, -0.008)), (0.0, 0.45, -1.0))))


def main():
    finish_hair("hair_choppy", LODS, build_choppy)
    finish_hair("hair_bob", LODS, build_bob)
    finish_hair("hair_tied", LODS, build_tied)


if __name__ == "__main__":
    main()
