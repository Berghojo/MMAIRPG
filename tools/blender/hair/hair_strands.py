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


def hairline(az, front=0.42, nape=-0.52):
    base = nape + (front - nape) * smoothstep(-0.25, 0.65, math.cos(az))
    base -= 0.16 * math.exp(-((abs(az) - 0.95) / 0.34) ** 2)
    return base + 0.30 * math.exp(-((abs(az) - 1.62) / 0.28) ** 2)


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
