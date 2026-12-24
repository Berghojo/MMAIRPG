"""Fine hair: many slim tapered locks combed over the scalp along an authored growth direction."""
import math

import bmesh
from mathutils import Vector

from hair_kit import skull_point_normal, smoothstep

GOLDEN_ANGLE = math.pi * (3.0 - math.sqrt(5.0))
GOLDEN_SHARE = 0.6180339887
SKULL_RADIUS = 0.095


def spread(index, salt=0.0):
    """An even, repeatable spread of 0..1 over neighbouring locks."""
    return (index * GOLDEN_SHARE + salt) % 1.0


def scalp_roots(count):
    """Evenly spaced unit directions over the whole skull; the style keeps the ones inside its hairline."""
    for i in range(count):
        y = 1.0 - 2.0 * (i + 0.5) / count
        r = math.sqrt(max(0.0, 1.0 - y * y))
        yield i, Vector((r * math.sin(GOLDEN_ANGLE * i), y, r * math.cos(GOLDEN_ANGLE * i)))


def angles(n):
    return math.atan2(n.x, n.z), math.asin(max(-1.0, min(1.0, n.y)))


HAIRLINE = {
    "short": ((0.0, 0.44), (0.35, 0.45), (0.62, 0.47), (0.84, 0.36), (0.98, 0.12), (1.06, -0.12), (1.14, -0.36), (1.26, -0.34),
              (1.36, -0.16), (1.60, -0.14), (1.78, -0.20), (1.92, -0.42), (2.15, -0.60), (2.60, -0.68), (3.1416, -0.70)),
    "long": ((0.0, 0.43), (0.35, 0.43), (0.62, 0.42), (0.84, 0.32), (0.98, 0.12), (1.08, -0.10), (1.18, -0.30), (1.28, -0.24),
             (1.38, -0.16), (1.60, -0.15), (1.76, -0.22), (1.90, -0.48), (2.15, -0.70), (2.60, -0.76), (3.1416, -0.74)),
}


def hairline(az, shape="short"):
    """Elevation of the edge of the hair: forehead, corner, temple, sideburn, above the ear, behind it, nape."""
    points = HAIRLINE[shape]
    az = min(abs(az), math.pi)
    for (a0, e0), (a1, e1) in zip(points, points[1:]):
        if az <= a1:
            return e0 + (e1 - e0) * smoothstep(a0, a1, az)
    return points[-1][1]


def on_scalp(n, lift, max_y=None):
    az, el = angles(n)
    return skull_point_normal(az, el, lift, max_y=max_y)[0]


def comb(root, flow, length, steps, stop=None):
    """Follows `flow(direction)` over the skull from `root` for `length` metres."""
    n = root.normalized()
    path = [n]
    for _ in range(steps):
        d = flow(n)
        d = d - n * d.dot(n)
        if d.length < 1e-5:
            break
        n = (n + d.normalized() * (length / SKULL_RADIUS / steps)).normalized()
        if stop is not None and stop(n):
            break
        path.append(n)
    return path


def slim_lock(points, outward, width, thickness):
    """A closed three-sided ribbon through `points`, full in the lower middle and drawn out to a fine tip."""
    bm = bmesh.new()
    rings = []
    last = len(points) - 1
    for i, p in enumerate(points):
        t = i / last
        tangent = (points[min(i + 1, last)] - points[max(i - 1, 0)]).normalized()
        out = outward(p)
        out = (out - tangent * out.dot(tangent)).normalized()
        side = tangent.cross(out)
        body = (0.14 + 0.86 * smoothstep(0.0, 0.32, t)) * (1.0 - 0.93 * t ** 2.6)
        w, h = width * body, thickness * body
        rings.append([bm.verts.new(p + side * (sx * w) + out * (sy * h)) for sx, sy in ((-1.0, -0.3), (0.0, 1.0), (1.0, -0.3))])
    for a, b in zip(rings, rings[1:]):
        for k in range(3):
            m = (k + 1) % 3
            bm.faces.new((a[k], a[m], b[m], b[k]))
    bm.faces.new(rings[0])
    bm.faces.new(tuple(reversed(rings[-1])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def rooted(lift, depth=0.0045):
    """Lets a lock grow out of the under-hair instead of starting on top of it."""
    return lambda t: lift(t) - depth * (1.0 - smoothstep(0.0, 0.22, t))


def scalp_lock(path, lift, width, thickness, max_y=None):
    last = max(1, len(path) - 1)
    height = rooted(lift)
    points = [on_scalp(n, height(i / last), max_y) for i, n in enumerate(path)]
    return slim_lock(points, lambda p: p - Vector((0.0, 0.110, -0.016)), width, thickness)
