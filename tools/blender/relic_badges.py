"""Emblems and small pointed plates of the world boss collections as solid pieces for rigid models (heads, weapons,
ornaments). A badge lies in the local XY plane of its place with +Y up and +Z outward."""
import math

import bpy  # noqa: F401 (makes mathutils importable)
import bmesh
import mathutils

from mm_kit import box, frame, lathe, ring, signed_volume, slab, sweep, translate, vec


def facing(point, normal, up=(0.0, 1.0, 0.0)):
    """A place on a surface that keeps its Y axis pointing up."""
    z = vec(normal).normalized()
    x = vec(up).cross(z)
    x = x.normalized() if x.length > 1e-4 else vec((1, 0, 0))
    y = z.cross(x)
    place = mathutils.Matrix((x, y, z)).transposed().to_4x4()
    place.translation = vec(point)
    return place


def flat(outline, half_thickness):
    """An (x, y) outline extruded across local Z."""
    piece = slab(outline, half_thickness)
    piece.transform(mathutils.Matrix(((0, 0, 1, 0), (0, 1, 0, 0), (1, 0, 0, 0), (0, 0, 0, 1))))
    bmesh.ops.recalc_face_normals(piece, faces=piece.faces)
    if signed_volume(piece) < 0:
        bmesh.ops.reverse_faces(piece, faces=list(piece.faces))
    return piece


def leaf_plate(root, tip, width, normal, thick=0.005, belly=0.18):
    """A pointed plate from root to tip, widest at `belly` of its length."""
    a, b = vec(root), vec(tip)
    along = b - a
    length = along.length
    y = along.normalized()
    x = y.cross(vec(normal)).normalized()
    z = x.cross(y)
    place = mathutils.Matrix((x, y, z)).transposed().to_4x4()
    place.translation = a
    piece = flat([(-0.45 * width, 0.0), (0.45 * width, 0.0), (width, belly * length), (0.60 * width, 0.62 * length), (0.0, length), (-0.60 * width, 0.62 * length), (-width, belly * length)], thick * 0.5)
    piece.transform(place)
    return piece


def horn(points, radius, segments):
    """A branch that thins out: one tapering tube per stretch."""
    parts = []
    for k, (a, b) in enumerate(zip(points, points[1:])):
        length = (vec(b) - vec(a)).length
        r0, r1 = (radius * (1.0 - 0.85 * t / (len(points) - 1)) for t in (k, k + 1))
        parts.append(lathe([(0, -0.3 * r0), (r0, 0), (r1, length), (0, length + 0.4 * r1)], segments, frame(a, vec(b) - vec(a))))
    return parts


def diamond(x, y, w, h, height):
    return lathe([(0, 0), (1.0, 0), (0, height)], 4, translate(x, y, 0) @ mathutils.Matrix.Diagonal((w, h, 1.0, 1.0)))


def cog(radius, teeth, thick, segments, hole=0.55):
    parts = [ring(radius * 0.86, radius * hole, 0.0, thick, segments)]
    for k in range(teeth):
        parts.append(box((radius * 0.92, 0, thick * 0.5), (radius * 0.09, radius * 0.11, thick * 0.5), 0.0, 1, mathutils.Matrix.Rotation(2 * math.pi * k / teeth, 4, "Z")))
    return parts


def cross_badge(s, near):
    t = 0.0045
    parts = [box((0, -0.12 * s, t), (0.060 * s, 0.76 * s, t)), box((0, 0.26 * s, t), (0.38 * s, 0.060 * s, t))]
    return parts + [diamond(x * s, y * s, 0.13 * s, 0.19 * s, 0.012) for x, y in ((0, 0.70), (0, -0.94), (0.42, 0.26), (-0.42, 0.26))]


def anchor_badge(s, near):
    t = 0.0045
    arms = [(0.62 * s * math.sin(a), (-0.28 - 0.52 * math.cos(a)) * s, t) for a in [-1.35 + 2.7 * k / 8 for k in range(9)]]
    eye = [(0.15 * s * math.cos(a), (0.80 + 0.15 * math.sin(a)) * s, t) for a in [2 * math.pi * k / 10 for k in range(10)]]
    parts = [box((0, -0.08 * s, t), (0.065 * s, 0.70 * s, t)), box((0, 0.42 * s, t), (0.34 * s, 0.055 * s, t)), sweep(0.065 * s, arms, 5), sweep(0.045 * s, eye, 5, closed=True)]
    return parts + [diamond(side * 0.62 * s, -0.30 * s, 0.16 * s, 0.22 * s, 0.012) for side in (-1, 1)]


def wheel_badge(s, near):
    return cog(s, 10 if near else 8, 0.010, 16 if near else 10) + [lathe([(0, 0.0), (0.34 * s, 0.0), (0.34 * s, 0.012), (0.18 * s, 0.018), (0, 0.018)], 10)] + [
        box((0, 0, 0.005), (0.07 * s, 0.70 * s, 0.004), 0.0, 1, mathutils.Matrix.Rotation(math.pi * k / 3, 4, "Z")) for k in range(3)]


def clock_badge(s, near):
    parts = cog(s, 12 if near else 8, 0.008, 20 if near else 12, 0.76)
    for angle, long in ((0.0, 0.66), (-1.05, 0.46)):
        parts.append(box((0, long * s * 0.5, 0.006), (0.055 * s, long * s * 0.5, 0.004), 0.0, 1, mathutils.Matrix.Rotation(angle, 4, "Z")))
    parts += [box((0, 0.64 * s, 0.004), (0.035 * s, 0.13 * s, 0.003), 0.0, 1, mathutils.Matrix.Rotation(math.pi / 2 * k, 4, "Z")) for k in range(4)]
    return parts + [lathe([(0, 0), (0.14 * s, 0), (0.14 * s, 0.012), (0, 0.014)], 8)]


def sprig_badge(s, near):
    parts = [box((0, -0.35 * s, 0.003), (0.035 * s, 0.55 * s, 0.003))]
    for angle, long, y in ((0.0, 0.70, 0.15), (0.85, 0.52, -0.10), (-0.85, 0.52, -0.10), (0.85, 0.44, -0.45), (-0.85, 0.44, -0.45)):
        parts.append(leaf_plate((0, y * s, 0.003), (math.sin(angle) * long * s, (y + math.cos(angle) * long) * s, 0.003), 0.14 * s, (0, 0, 1), 0.008, 0.35))
    return parts


def sun_badge(s, near):
    """A black sun: a thin ring with four long and four short rays."""
    parts = [ring(0.62 * s, 0.50 * s, 0.0, 0.009, 20 if near else 12), lathe([(0, 0), (0.40 * s, 0), (0.34 * s, 0.008), (0, 0.011)], 14 if near else 8)]
    for k in range(8 if near else 4):
        a = math.pi * k / 4 if near else math.pi * k / 2
        reach = (1.30 if k % 4 == 0 else 1.02 if k % 2 == 0 else 0.86) if near else 1.15
        way = (math.sin(a), math.cos(a))
        parts.append(leaf_plate((0.60 * s * way[0], 0.60 * s * way[1], 0.004), (reach * s * way[0], reach * s * way[1], 0.004), 0.10 * s, (0, 0, 1), 0.007, 0.2))
    return parts


BADGES = {"finsternis": sun_badge, "erzbischof": cross_badge, "schmiedefuerst": wheel_badge, "admiral": anchor_badge, "schrottbaron": wheel_badge, "uhrwerkmonarch": clock_badge, "hueter": sprig_badge, "reaktorkoloss": wheel_badge}


def badge(kind, place, size, lod=0):
    parts = BADGES[kind](size, lod == 0)
    for part in parts:
        part.transform(place)
    return parts
