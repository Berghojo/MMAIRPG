"""How much finer the close-up level (LOD 0) is modelled than its authored key points. The authored numbers stay the
shape: curves run smoothly through them, hard corners get a chamfer that catches the light, facets that are meant as
facets (few segments) stay. Farther levels are built exactly as authored."""
import math

import mathutils

FACETED_BELOW = 7
SMOOTH_TURN = math.radians(38.0)
CURVE_STEPS = 3
CHORD = 0.004
CHAMFER_SHARE, WIDEST_CHAMFER = 0.16, 0.0022
SHELL_FACTOR = 2


class Level:
    near = False


def model_level(lod):
    Level.near = lod == 0


def near():
    return Level.near


def round_segments(segments, radius, rounded=None):
    """Segments round a circle of `radius` metres; `rounded` forces (or forbids) refining a shape with few segments."""
    wanted = segments >= FACETED_BELOW if rounded is None else rounded
    if not Level.near or not wanted:
        return segments
    return max(segments * 2, min(segments * 4, math.ceil(2 * math.pi * radius / CHORD)))


def vectors(points):
    return [mathutils.Vector(p) for p in points]


def turn(before, here, after):
    a, b = here - before, after - here
    if a.length < 1e-9 or b.length < 1e-9:
        return 0.0
    return a.angle(b)


def curve_point(before, start, end, after, t):
    """Catmull-Rom between start and end, with tangents no longer than the span so uneven key points do not overshoot."""
    span = (end - start).length

    def tangent(low, high):
        way = high - low
        return way.normalized() * span if way.length > 1e-9 else way

    a, b = tangent(before, end), tangent(start, after)
    t2, t3 = t * t, t * t * t
    return start * (2 * t3 - 3 * t2 + 1) + a * (t3 - 2 * t2 + t) + end * (3 * t2 - 2 * t3) + b * (t3 - t2)


def smoothed(points, closed=False, steps=CURVE_STEPS):
    """In-between points where the line bends gently; corners and straight runs stay as they are."""
    points = vectors(points)
    count = len(points)
    if not Level.near or count < 3:
        return points
    at = (lambda i: points[i % count]) if closed else (lambda i: points[min(max(i, 0), count - 1)])
    bends = [turn(at(i - 1), at(i), at(i + 1)) if closed or 0 < i < count - 1 else 0.0 for i in range(count)]
    gentle = [1e-3 < bend < SMOOTH_TURN for bend in bends]
    out = []
    for i in range(count if closed else count - 1):
        j = (i + 1) % count
        start, end = at(i), at(i + 1)
        out.append(start)
        if not gentle[i] and not gentle[j]:
            continue
        before = at(i - 1) if gentle[i] else start - (end - start)
        after = at(i + 2) if gentle[j] else end + (end - start)
        out += [curve_point(before, start, end, after, k / steps) for k in range(1, steps)]
    if not closed:
        out.append(points[-1])
    return out


def chamfered(points, closed=False, keep=lambda p: False):
    """Every hard corner becomes a small round one: three points on the arc between two cuts."""
    points = vectors(points)
    count = len(points)
    if not Level.near:
        return points
    out = []
    for i, here in enumerate(points):
        inner = closed or 0 < i < count - 1
        before, after = points[i - 1], points[(i + 1) % count]
        if not inner or keep(here) or turn(before, here, after) < SMOOTH_TURN:
            out.append(here)
            continue
        cut = min(CHAMFER_SHARE * min((here - before).length, (after - here).length), WIDEST_CHAMFER)
        a = here + (before - here).normalized() * cut
        b = here + (after - here).normalized() * cut
        out += [a, here * 0.5 + (a + b) * 0.25, b]
    return out


def outline(points):
    """A closed side outline of number pairs, curved and chamfered."""
    if not Level.near:
        return list(points)
    fine = chamfered(smoothed([(a, b, 0.0) for a, b in points], True), True)
    return [(p.x, p.y) for p in fine]


def profile(points, rounded):
    """A lathe profile of (radius, z); poles on the axis stay where they are."""
    if not Level.near or not rounded:
        return list(points)
    fine = chamfered(smoothed([(max(r, 0.0), z, 0.0) for r, z in points]), keep=lambda p: p.x <= 1e-9)
    return [(max(p.x, 0.0), p.y) for p in fine]
