"""Flat roofs as one walkable roofscape: parapets around every flat roof except where it meets a neighbour's roof, flashing
across the joint where both roofs are level, and a short flight of steps where one roof sits up to a storey-fraction higher.
"""

import math

import numpy as np

from .buildings import FLAT_ROOF_SURFACE, SIDE_YAW, Placer, bay_origin, bays_on
from .kit import BAY

SIDE_CORNERS = {0: ((0.0, 0.0), (1.0, 0.0)), 1: ((1.0, 0.0), (1.0, -1.0)), 2: ((1.0, -1.0), (0.0, -1.0)), 3: ((0.0, -1.0), (0.0, 0.0))}
SIDE_NORMAL = {0: (0.0, 1.0), 1: (1.0, 0.0), 2: (0.0, -1.0), 3: (-1.0, 0.0)}
LINK_SIDES = (1, 3)
END_TOLERANCE = 0.15
FLASHING = "iron"
STEP_MATERIAL = "ashlar_dark"


def emit_parapets(d, b):
    p = Placer(d)
    y = b.top()
    for side in range(4):
        skip = b.parapet_skip[side]
        count = bays_on(b, side)
        i = 0
        while i < count:
            if i in skip:
                i += 1
                continue
            run = 1
            while i + run < count and (i + run) not in skip:
                run += 1
            ox, oy, oz = bay_origin(b, side, i, y)
            p.put(b, d.kit_glb(b.style, f"parapetrun_{run}"), ox, oy, oz, SIDE_YAW[side], storey=127)
            i += run


def roof_y(b):
    return b.base_y + b.top() + FLAT_ROOF_SURFACE


def _side_xz(b, side, t0, t1):
    (ax, az), (cx, cz) = SIDE_CORNERS[side]
    lx0, lz0 = ax * b.W, az * b.D
    lx1, lz1 = cx * b.W, cz * b.D
    length = math.hypot(lx1 - lx0, lz1 - lz0)
    p0 = b.world(lx0 + (lx1 - lx0) * t0 / length, 0.0, lz0 + (lz1 - lz0) * t0 / length)
    p1 = b.world(lx0 + (lx1 - lx0) * t1 / length, 0.0, lz0 + (lz1 - lz0) * t1 / length)
    return np.array([p0[0], p0[2]]), np.array([p1[0], p1[2]])


def _inward(b, side):
    nx, nz = SIDE_NORMAL[side]
    o, q = b.world(0.0, 0.0, 0.0), b.world(-nx, 0.0, -nz)
    return np.array([q[0] - o[0], q[2] - o[2]])


def _well_bays(b, side):
    if not b.roof_access or side != 3:
        return set()
    sx, sz = b.stairwell()
    return {b.bd - 1 - sz, b.bd - 2 - sz}


def _project(b, side, point):
    a, c = _side_xz(b, side, 0.0, bays_on(b, side) * BAY)
    e = c - a
    length = float(np.linalg.norm(e))
    t = float(np.dot(point - a, e) / max(length, 1e-9))
    foot = a + e * (t / max(length, 1e-9))
    return t, float(np.linalg.norm(point - foot)), foot


def _bridgeable(a, sa, b, sb):
    pairs = []
    blocked_b = _well_bays(b, sb)
    length_b = bays_on(b, sb) * BAY
    for i in range(bays_on(a, sa)):
        if i in _well_bays(a, sa):
            continue
        p0, p1 = _side_xz(a, sa, i * BAY, (i + 1) * BAY)
        t0, g0, f0 = _project(b, sb, p0)
        t1, g1, f1 = _project(b, sb, p1)
        lo, hi = min(t0, t1), max(t0, t1)
        if lo < -END_TOLERANCE or hi > length_b + END_TOLERANCE or max(g0, g1) > 0.8:
            continue
        bays_b = {k for k in range(bays_on(b, sb)) if k * BAY < hi - END_TOLERANCE and (k + 1) * BAY > lo + END_TOLERANCE}
        if bays_b & blocked_b:
            continue
        pairs.append((i, bays_b, p0, p1, f0, f1))
    return pairs


def link_pair(d, a, b):
    if a.roof != "flat" or b.roof != "flat":
        return False
    rise = roof_y(b) - roof_y(a)
    if abs(rise) > 1.8:
        return False
    for sa in LINK_SIDES:
        for sb in LINK_SIDES:
            pairs = _bridgeable(a, sa, b, sb)
            if not pairs:
                continue
            if abs(rise) <= 0.5:
                for i, bays_b, p0, p1, f0, f1 in pairs:
                    _flashing(d, a, sa, b, sb, p0, p1, f0, f1)
                    a.parapet_skip[sa].add(i)
                    b.parapet_skip[sb].update(bays_b)
                return True
            i, bays_b, p0, p1, f0, f1 = _front_pair(a, sa, pairs)
            low, high = (a, b) if rise > 0 else (b, a)
            low_edge = (p0, p1) if low is a else (f0, f1)
            high_edge = (f0, f1) if low is a else (p0, p1)
            low_side = sa if low is a else sb
            high_side = sb if low is a else sa
            if low.bd < 3:
                return False
            _steps(d, low, low_side, high, high_side, low_edge, high_edge)
            a.parapet_skip[sa].add(i)
            b.parapet_skip[sb].update(bays_b)
            return True
    return False


def _front_pair(a, side, pairs):
    front = bays_on(a, side) - 1 if side == 3 else 0
    return min(pairs, key=lambda q: abs(q[0] - front))


def _flashing(d, a, sa, b, sb, p0, p1, f0, f1):
    ia, ib = _inward(a, sa) * 0.25, _inward(b, sb) * 0.25
    ya, yb = roof_y(a), roof_y(b)
    q = [(p0 + ia, ya), (p1 + ia, ya), (f1 + ib, yb), (f0 + ib, yb)]
    pts = [(float(c[0]), float(y), float(c[1])) for c, y in q]
    d.structure.quad(FLASHING, *pts, facing=(0, 1, 0))


def _steps(d, low, low_side, high, high_side, low_edge, high_edge):
    l0, l1 = low_edge
    h0, h1 = high_edge
    along = l1 - l0
    span = float(np.linalg.norm(along))
    along = along / max(span, 1e-9)
    inward = _inward(low, low_side)
    y_low, y_high = roof_y(low), roof_y(high)
    rise = y_high - y_low
    count = max(2, int(math.ceil(rise / 0.22)))
    riser = rise / count
    width = span - 2 * 0.3
    centre = (l0 + l1) / 2
    yaw = math.atan2(inward[0], inward[1])
    ih = _inward(high, high_side) * 0.25
    hc = (h0 + h1) / 2
    plate = [centre + along * width / 2, centre - along * width / 2, hc - along * width / 2 + ih, hc + along * width / 2 + ih]
    d.structure.poly(FLASHING, [(float(c[0]), y_high, float(c[1])) for c in plate], facing=(0, 1, 0))
    for k in range(count - 1):
        top = y_high - (k + 1) * riser
        depth = 0.3
        mid = centre + inward * (0.3 * k + depth / 2)
        d.structure.obox(STEP_MATERIAL, (float(mid[0]), (top + y_low) / 2, float(mid[1])), (width, top - y_low, depth), yaw)
