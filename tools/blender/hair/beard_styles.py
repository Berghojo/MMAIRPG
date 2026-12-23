"""Beards of short strands growing out of the real face: moustache, corners of the mouth, chin and jaw up to the ear.

Reference face: mm_charview --archetype 6 --naked --body-obj build/outfit_reference/face_m.obj (MM_REFERENCE_FACE
overrides). Lengths are metres in the local frame of the head bone; the beard line is measured from the tip of the nose. The finished strands go through the
inverse of HumanBody::headPoint (face_m.obj.head), which the engine applies again for every face.

Run:  python -I beard_styles.py [out_dir]"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from hair_kit import Model, finish_hair, smoothstep
from hair_strands import scalp_roots, slim_lock, spread
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
FACE = os.environ.get("MM_REFERENCE_FACE", os.path.join(ROOT, "build", "outfit_reference", "face_m.obj"))
LAYOUT_EYE_Y, LAYOUT_EYE_Z = 0.1, 0.078
LIPS_CENTRE, LIPS_HALF = -0.0325, (0.0290, 0.0095)
CHIN = -0.060
LODS = [
    {"roots": 1900, "steps": 2, "broad": 1.2},
    {"roots": 850, "steps": 1, "broad": 2.0},
    {"roots": 180, "steps": 1, "broad": 3.4},
]
THICKER_AT_MOUTH = 3
STYLES = {
    "beard_short": {"length": 0.012, "chin": 0.004, "width": 0.0015, "lift": 0.0026, "jaw": True},
    "beard_groomed": {"length": 0.016, "chin": 0.010, "width": 0.0017, "lift": 0.0036, "jaw": True},
    "beard_full": {"length": 0.024, "chin": 0.026, "width": 0.0021, "lift": 0.0058, "jaw": True},
    "beard_goatee": {"length": 0.014, "chin": 0.012, "width": 0.0016, "lift": 0.0032, "jaw": False},
}


class Face:
    def __init__(self, path):
        head = next(line.split() for line in open(path + ".frames") if line.startswith("head "))
        values = [float(x) for x in head[2:14]]
        into_head = Matrix((values[0:4], values[4:8], values[8:12], (0, 0, 0, 1))).inverted()
        points, faces = [], []
        for line in open(path):
            if line.startswith("v "):
                points.append(into_head @ Vector([float(x) for x in line.split()[1:4]]))
            elif line.startswith("f "):
                faces.append([int(x.split("/")[0]) - 1 for x in line.split()[1:]])
        self.eye_y, self.eye_z, self.sx, self.sy_up, self.sy_low, self.sz_front, self.sz_back = \
            [float(x) for x in open(path + ".head").read().split()]
        near = [-0.12 < p.y < 0.25 and abs(p.x) < 0.12 for p in points]
        faces = [f for f in faces if all(near[i] for i in f)]
        self.tree = BVHTree.FromPolygons(points, faces)
        front = [p for p, keep in zip(points, near) if keep and abs(p.x) < 0.01 and p.y < 0.12]
        self.nose = max(front, key=lambda p: p.z)
        self.centre = Vector((0.0, self.nose.y - 0.034, self.nose.z - 0.098))

    def outermost(self, direction):
        start = self.centre + direction * 0.25
        hit, normal, _, _ = self.tree.ray_cast(start, -direction, 0.25)
        return (hit, normal) if hit else (None, None)

    def into_layout(self, p):
        y, z = p.y - self.eye_y, p.z - self.eye_z
        return Vector((p.x / self.sx, LAYOUT_EYE_Y + y / (self.sy_up if y >= 0.0 else self.sy_low),
                       LAYOUT_EYE_Z + z / (self.sz_front if z >= 0.0 else self.sz_back)))

    def closest(self, p):
        hit, normal, _, _ = self.tree.find_nearest(p)
        return hit, normal


def in_moustache(side, down):
    return side < 0.034 and -0.022 - 0.18 * side < down < -0.0125 - 0.24 * max(0.0, side - 0.006)


def on_lips(side, down):
    return (side / LIPS_HALF[0]) ** 2 + ((down - LIPS_CENTRE) / LIPS_HALF[1]) ** 2 < 1.0


def cheek_line(azimuth):
    """Upper edge of the beard: from under the corner of the mouth in a shallow curve up to the ear."""
    return -0.036 + 0.062 * smoothstep(0.42, 1.42, azimuth) ** 1.25


def neck_line(azimuth):
    """Lower edge: just under the chin, rising with the jawbone towards the ear."""
    return -0.071 + 0.036 * smoothstep(0.35, 1.45, azimuth)


def beard_density(style, side, down, azimuth, normal):
    if on_lips(side, down):
        return 0.0
    if in_moustache(side, down):
        return 1.0
    if azimuth > 1.52 or down < neck_line(azimuth):
        return 0.0
    around_mouth = 0.024 < side < 0.037 and -0.052 < down < -0.022
    chin = side < 0.030 and down < -0.0455
    soul_patch = side < 0.006 and down < -0.0415
    if around_mouth or chin or soul_patch:
        return 1.0
    if not style["jaw"]:
        return 0.0
    line = cheek_line(azimuth)
    return smoothstep(line + 0.003, line - 0.009, down)


def at_mouth(side, down):
    return in_moustache(side, down) or (side < 0.037 and -0.066 < down < -0.022)


def beard_roots(count):
    """Even roots over the head, then a denser second sowing that only counts around the mouth and on the chin."""
    for i, direction in scalp_roots(count):
        yield i, direction, False
    for i, direction in scalp_roots(count * THICKER_AT_MOUTH):
        yield i + count, direction, True


def growth(side, sign, down):
    if in_moustache(side, down):
        return Vector((sign * (0.55 + 0.4 * smoothstep(0.0, 0.02, side)), -0.62, 0.0))
    towards_chin = smoothstep(0.02, 0.06, side)
    return Vector((-sign * 0.30 * towards_chin, -1.0, 0.35 * towards_chin))


def strand(face, root, normal, direction, length, lift, steps):
    points = [root - normal * 0.0012]
    p, n = root, normal
    for k in range(1, steps + 1):
        along = direction - n * direction.dot(n)
        if along.length < 1e-5:
            return None
        ahead = p + along.normalized() * (length / steps)
        p, n = face.closest(ahead)
        points.append(p + n * (lift * math.sin(0.5 * math.pi * min(1.0, 1.5 * k / steps))))
    return points


def build_beard(face, name, lod):
    style, detail = STYLES[name], LODS[lod]
    strands = []
    for i, direction, only_mouth in beard_roots(detail["roots"]):
        if direction.y > 0.75 or direction.z < -0.15:
            continue
        root, normal = face.outermost(direction)
        if root is None:
            continue
        side, sign, down = abs(root.x), math.copysign(1.0, root.x), root.y - face.nose.y
        if only_mouth and not at_mouth(side, down):
            continue
        azimuth = math.atan2(side, root.z - face.centre.z)
        if beard_density(style, side, down, azimuth, normal) <= spread(i, 0.37):
            continue
        moustache = in_moustache(side, down)
        at_chin = smoothstep(CHIN + 0.024, CHIN, down) * smoothstep(0.040, 0.008, side)
        length = (0.0062 if moustache else style["length"] + style["chin"] * at_chin) * (0.75 + 0.5 * spread(i, 0.11))
        flow = growth(side, sign, down) + Vector(((0.12 if moustache else 0.34) * (spread(i, 0.71) - 0.5), 0.0, 0.0))
        points = strand(face, root, normal, flow, length, style["lift"] * (0.65 + 0.7 * spread(i, 0.53)), detail["steps"])
        if points is None:
            continue
        width = style["width"] * detail["broad"] * (0.8 if moustache else 1.0)
        lock = slim_lock(points, lambda p: face.closest(p)[1], width, 0.45 * width)
        for vertex in lock.verts:
            vertex.co = face.into_layout(vertex.co)
        strands.append(lock)
    model = Model(lod)
    model.add("beard", "HAIR", strands)
    return model


def main():
    face = Face(FACE)
    for name in STYLES:
        finish_hair(name, LODS, lambda lod, name=name: build_beard(face, name, lod))


if __name__ == "__main__":
    main()
