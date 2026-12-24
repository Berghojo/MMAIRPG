"""Thin open hair strips: the engine draws single strands on them (strandAt in shaders_mesh.hpp).

Every strip has its own number; the UV layer "strip" holds number + 0..1 across and 0 (root) .. 1 (tip) along. Closed
parts of the same model (the scalp cap) carry no strip number and stay solid.
"""
import math

import bpy
from mathutils import Matrix, Vector

from hair_kit import scalp_cap, smoothstep
from hair_strands import angles, comb, hairline, on_scalp, scalp_roots, spread
from mm_export import NO_STRIP, STRIP_LAYER
from mm_kit import material

EDGE = 0.012
ROOT_LIFT, ROOT_REACH = 0.0003, 0.011
HEAD_CENTRE = Vector((0.0, 0.110, -0.016))


def from_head(p):
    return p - HEAD_CENTRE


class Strips:
    def __init__(self, first_number=0):
        self.vertices, self.faces, self.texture = [], [], []
        self.number = first_number

    def add(self, points, outward, width, roll=0.0, bow=0.0, taper=0.35):
        """One strip through `points`; `bow` arches it in the middle (share of the width), `roll` turns it about its axis."""
        last = len(points) - 1
        columns = (-1.0, 0.0, 1.0) if bow else (-1.0, 1.0)
        start = len(self.vertices)
        for i, p in enumerate(points):
            t = i / last
            tangent = (points[min(i + 1, last)] - points[max(i - 1, 0)]).normalized()
            out = Vector(outward(p))
            out = (out - tangent * out.dot(tangent)).normalized()
            if roll:
                out = Matrix.Rotation(roll, 3, tangent) @ out
            side = tangent.cross(out)
            half = 0.5 * width * (0.38 + 0.62 * smoothstep(0.0, 0.28, t)) * (1.0 - taper * t * t)
            for c in columns:
                self.vertices.append(p + side * (c * half) + out * (bow * half * (1.0 - c * c)))
                self.texture.append((self.number + EDGE + (0.5 + 0.5 * c) * (1.0 - 2.0 * EDGE), t))
        wide = len(columns)
        for i in range(last):
            for c in range(wide - 1):
                a = start + i * wide + c
                self.faces.append((a, a + 1, a + wide + 1, a + wide))
        self.number += 1

    def solid(self, bm):
        """A closed bmesh part without strands."""
        start = len(self.vertices)
        bm.verts.index_update()
        self.vertices.extend(v.co.copy() for v in bm.verts)
        self.texture.extend([NO_STRIP] * len(bm.verts))
        self.faces.extend(tuple(start + v.index for v in face.verts) for face in bm.faces)
        bm.free()

    def moved(self, place):
        self.vertices = [place(p) for p in self.vertices]

    def into(self, model, name="hair"):
        mesh = bpy.data.meshes.new(f"{name}@{model.lod}")
        mesh.from_pydata(self.vertices, [], self.faces)
        layer = mesh.uv_layers.new(name=STRIP_LAYER)
        mesh["mm_open"] = True
        for loop in mesh.loops:
            layer.data[loop.index].uv = self.texture[loop.vertex_index]
        mesh.shade_smooth()
        obj = bpy.data.objects.new(mesh.name, mesh)
        mesh.materials.append(material("HAIR"))
        model.collection.objects.link(obj)


def scalp_strips(strips, roots, steps, width, *, inside, flow, length, lift, stop=None, max_y=None, salt=0.0, bow=0.0, wave=0.0, root_lift=ROOT_LIFT):
    """Strips combed over the skull. `length(i, n)` in metres and `lift(i, n, t)` above the scalp are the
    style's; every strip rises out of the skin within ROOT_REACH."""
    for i, root in scalp_roots(roots):
        if not inside(root):
            continue
        reach = length(i, root)
        path = comb(root, flow, reach, steps, stop)
        if len(path) < 3:
            continue
        last = len(path) - 1
        points = []
        for k, n in enumerate(path):
            t = k / last
            risen = smoothstep(0.0, ROOT_REACH, reach * k / steps)
            p = on_scalp(n, root_lift + risen * (lift(i, root, t) - root_lift), max_y)
            if wave and 0 < k:
                ahead = (path[k] - path[k - 1]).normalized()
                p += n.cross(ahead) * (wave * t * math.sin(5.0 * t + 6.283 * spread(i, salt + 0.21)))
            points.append(p)
        strips.add(points, from_head, width * (0.75 + 0.5 * spread(i, salt)), 0.5 * (spread(i, salt + 0.43) - 0.5), bow)


def above_hairline(shape, margin=0.0):
    def inside(n):
        az, el = angles(n)
        return el > hairline(az, shape) + margin
    return inside


def under_hair(detail, lift, shape, max_y=None):
    """The dark cap below the strips; it ends short of the hairline so the edge is drawn by strands alone."""
    margin = 0.10 if detail["layers"] else 0.0
    return scalp_cap(detail["cap_u"], detail["cap_v"], lift, lambda az: hairline(az, shape) + margin, max_y)
