"""Paving of streets and squares: carriageway, gutter, kerb and pavement along a street, borders, bands and a compass star on a square.

Streets are paved after all of them are laid out, so kerbs end at the carriageway of a crossing street and meet at its corners.
"""

import math

import numpy as np

from .terrain import point_in_polygon, polygon_distance
from .textures import MATERIALS

PAVED = {
    "cobble": {"road": "cobble", "gutter": "cobble_gutter", "kerb": "ashlar_kerb", "walk": "flagstone"},
    "cobble_dark": {"road": "cobble_dark", "gutter": "cobble_gutter", "kerb": "ashlar_kerb_dark", "walk": "flagstone_dark"},
}
SQUARES = {
    "flagstone": {"field": "cobble_fan", "border": "flagstone", "band": "ashlar_kerb", "light": "ashlar", "dark": "cobble_gutter"},
    "cobble": {"field": "cobble_fan", "border": "flagstone", "band": "ashlar_kerb", "light": "ashlar", "dark": "cobble_gutter"},
    "cobble_dark": {"field": "cobble_fan_dark", "border": "flagstone_dark", "band": "ashlar_kerb_dark", "light": "ashlar", "dark": "cobble_gutter"},
}
STREET_MATERIALS = ("cobble", "cobble_dark", "cobble_fan", "cobble_fan_dark", "cobble_gutter", "flagstone", "flagstone_dark", "ashlar_kerb", "ashlar_kerb_dark")
WALK_WIDTHS = ((11.0, 1.9), (8.5, 1.45), (7.0, 1.1), (5.0, 0.8))
KERB_WIDTH = 0.25
KERB_RISE = 0.05
GUTTER_WIDTH = 0.30
GUTTER_DROP = 0.025
PIECES_PER_SEGMENT = 4
CORNER_SEARCH = 14.0
OTHER_LEVEL = 1.2
SQUARE_MARGIN = 0.15
DOOR_REACH, SUNKEN_DOOR = 2.0, 0.1
POINTS_AT_ONCE = 48
BORDER_WIDTH = 1.25
BORDER_BAND = 0.25
STRIPE_SPACING = 9.0
STRIPE_LIFT = 0.012
STAR_LIFT = 0.024
SILL_GRADE, SILL_SPACING, SILL_WIDTH, SILL_RISE, SILL_STONES = 0.11, 1.5, 0.28, 0.045, 4
STAR_POINTS = 16
STAR_REACH = 0.42
STAR_LARGEST = 8.0
STAR_SMALLEST = 2.5


def walk_width(width):
    return next((walk for least, walk in WALK_WIDTHS if width >= least), 0.0)


def _strip(mesh, material, inner0, inner1, outer1, outer0, across, along):
    """One quad whose stones follow the street: `across` and `along` are the metres at its edges."""
    tile = MATERIALS[material]["tile"]
    points = [np.asarray(p, np.float64) for p in (inner0, inner1, outer1, outer0)]
    uvs = [(across[0] / tile, along[0] / tile), (across[0] / tile, along[1] / tile),
           (across[1] / tile, along[1] / tile), (across[1] / tile, along[0] / tile)]
    normal = np.cross(points[1] - points[0], points[3] - points[0])
    length = np.linalg.norm(normal)
    if length < 1e-9:
        return
    normal /= length
    order = (0, 1, 2, 0, 2, 3)
    if normal[1] < 0.0:
        normal, order = -normal, (0, 2, 1, 0, 3, 2)
    mesh.raw(material, points, [normal] * 4, uvs, order)


class _Ground:
    """Where a street's kerbs have to stop: the carriageways of other streets and the squares."""

    def __init__(self, d, street):
        self.d, self.street = d, street
        half = street.width / 2
        lo, hi = street.pts.min(axis=0) - half - CORNER_SEARCH, street.pts.max(axis=0) + half + CORNER_SEARCH
        others = [o for o in d.streets_near(lo[0], lo[1], hi[0], hi[1]) if o is not street]
        self.start = np.concatenate([np.zeros((0, 2))] + [o.pts[:-1] for o in others])
        self.step = np.concatenate([np.zeros((0, 2))] + [np.diff(o.pts, axis=0) for o in others])
        self.level = np.concatenate([np.zeros(0)] + [o.y[:-1] for o in others])
        self.rise = np.concatenate([np.zeros(0)] + [np.diff(o.y) for o in others])
        self.reach = np.concatenate([np.zeros(0)] + [np.full(len(o.pts) - 1, o.width / 2 - walk_width(o.width)) for o in others])
        self.squares = [(poly, y) for poly, y, _ in d.plazas
                        if min(p[0] for p in poly) < hi[0] and max(p[0] for p in poly) > lo[0]
                        and min(p[1] for p in poly) < hi[1] and max(p[1] for p in poly) > lo[1]]

    def open_road(self, points, heights):
        """For each point: does it lie on another carriageway or on a square?"""
        taken = np.zeros(len(points), bool)
        for poly, y in self.squares:
            near = np.abs(heights - y) < OTHER_LEVEL
            if near.any():
                inside = point_in_polygon(points[:, 0], points[:, 1], poly)
                taken |= near & (inside | (np.abs(polygon_distance(points[:, 0], points[:, 1], poly)) < SQUARE_MARGIN))
        ends = self.start + self.step
        low, high = np.minimum(self.start, ends) - self.reach[:, None], np.maximum(self.start, ends) + self.reach[:, None]
        for first in range(0, len(points), POINTS_AT_ONCE):
            part = slice(first, first + POINTS_AT_ONCE)
            p = points[part]
            near = np.flatnonzero(np.all((high >= p.min(axis=0)) & (low <= p.max(axis=0)), axis=1))
            if not len(near):
                continue
            a, step = self.start[near], self.step[near]
            share = ((p[:, None] - a) * step).sum(-1) / np.maximum((step * step).sum(-1), 1e-9)
            t = np.clip(share, 0.0, 1.0)
            away = np.hypot(p[:, 0, None] - (a[:, 0] + step[:, 0] * t), p[:, 1, None] - (a[:, 1] + step[:, 1] * t))
            level = np.abs(self.level[near] + self.rise[near] * t - heights[part, None]) < OTHER_LEVEL
            taken[part] |= ((away < self.reach[near]) & level).any(axis=1)
        return taken


def _doors(d):
    """Places in front of all house doors, collected once: paving starts when every house stands."""
    if getattr(d, "paved_doors", None) is None:
        d.paved_doors = np.array([door[:3] for record in d.records.values() for door in record["doors"]]).reshape(-1, 3)
    return d.paved_doors


def _before_sunken_door(d, points, heights):
    """For each point: is a door close by whose threshold lies below the street? The kerb is lowered there."""
    doors = _doors(d)
    lo, hi = points.min(axis=0) - DOOR_REACH, points.max(axis=0) + DOOR_REACH
    doors = doors[(doors[:, 0] > lo[0]) & (doors[:, 0] < hi[0]) & (doors[:, 2] > lo[1]) & (doors[:, 2] < hi[1])]
    away = np.hypot(points[:, None, 0] - doors[None, :, 0], points[:, None, 1] - doors[None, :, 2])
    below = heights[:, None] - doors[None, :, 1]
    return ((away < DOOR_REACH) & (below > SUNKEN_DOOR) & (below < OTHER_LEVEL)).any(axis=1)


def _runs(blocked):
    """Stretches of equal state as (first, last, blocked)."""
    first = 0
    for k in range(1, len(blocked) + 1):
        if k == len(blocked) or blocked[k] != blocked[first]:
            yield first, k, bool(blocked[first])
            first = k


def pave_street(d, street, material):
    """Lays the cross section of one street. Every kerb line is tested in short pieces, equal pieces are laid as one."""
    paved = PAVED[material]
    mesh = d.structure
    half, walk = street.width / 2, walk_width(street.width)
    road = half - walk
    kerb = road + KERB_WIDTH
    middle = road - GUTTER_WIDTH
    n = len(street.pts) - 1
    share = (np.arange(PIECES_PER_SEGMENT) + 0.5) / PIECES_PER_SEGMENT
    ground = _Ground(d, street)
    blocked = {}
    for side in (1, -1):
        line = street.pts + street.normals * (road + 0.1) * side
        probes = (line[:-1, None] * (1 - share)[None, :, None] + line[1:, None] * share[None, :, None]).reshape(-1, 2)
        heights = (street.y[:-1, None] * (1 - share) + street.y[1:, None] * share).reshape(-1)
        blocked[side] = (ground.open_road(probes, heights) | _before_sunken_door(d, probes, heights)).reshape(n, PIECES_PER_SEGMENT)

    def at(i, t, off, lift):
        p = street.pts[i] * (1 - t) + street.pts[i + 1] * t + (street.normals[i] * (1 - t) + street.normals[i + 1] * t) * off
        return p[0], street.y[i] * (1 - t) + street.y[i + 1] * t + lift, p[1]

    def lay(name, i, t0, t1, off0, lift0, off1, lift1, side):
        along = (street._cum[i] + street._seg[i] * t0, street._cum[i] + street._seg[i] * t1)
        off0, off1 = off0 * side, off1 * side
        turned = name in (paved["gutter"], paved["kerb"], paved["walk"])
        corners = (at(i, t0, off0, lift0), at(i, t1, off0, lift0), at(i, t1, off1, lift1), at(i, t0, off1, lift1))
        if turned:
            _strip(mesh, name, corners[0], corners[3], corners[2], corners[1], along, (0.0, abs(off1 - off0)))
        else:
            _strip(mesh, name, *corners, (off0, off1), along)

    for i in range(n):
        lay(paved["road"], i, 0.0, 1.0, -middle, 0.0, middle, 0.0, 1)
        for side in (1, -1):
            for first, last, crossing in _runs(blocked[side][i]):
                t0, t1 = first / PIECES_PER_SEGMENT, last / PIECES_PER_SEGMENT
                if crossing or walk <= 0.0:
                    lay(paved["road"], i, t0, t1, middle, 0.0, half, 0.0, side)
                    continue
                lay(paved["gutter"], i, t0, t1, middle, 0.0, road, -GUTTER_DROP, side)
                _kerb_face(mesh, paved["kerb"], at(i, t0, road * side, -GUTTER_DROP), at(i, t1, road * side, -GUTTER_DROP),
                           KERB_RISE + GUTTER_DROP, street._cum[i] + street._seg[i] * t0, street._cum[i] + street._seg[i] * t1,
                           -street.normals[i] * side)
                lay(paved["kerb"], i, t0, t1, road, KERB_RISE, kerb, KERB_RISE, side)
                lay(paved["walk"], i, t0, t1, kerb, KERB_RISE, half, KERB_RISE, side)
    _lay_sills(d, street, paved["kerb"], road)
    street.kerb_free = {side: ~blocked[side].any(axis=1) for side in (1, -1)}
    street.road_half = road


def _lay_sills(d, street, material, road):
    """Stone sills across a steep carriageway, as on the stepped lanes of old hill towns."""
    ground = _Ground(d, street)
    s = SILL_SPACING
    stations = []
    while s < street.length - SILL_SPACING:
        before, after = street.point(s - 0.5), street.point(s + 0.5)
        if abs(after[1] - before[1]) > SILL_GRADE:
            stations.append(s)
        s += SILL_SPACING
    if not stations:
        return
    reach = road - GUTTER_WIDTH

    def on_road(s, off, lift):
        """The road surface at `s` metres, on the same cross lines as its paving."""
        i = min(max(int(np.searchsorted(street._cum, s, side="right")) - 1, 0), len(street.pts) - 2)
        t = (s - street._cum[i]) / max(street._seg[i], 1e-9)
        x, z = street.pts[i] * (1 - t) + street.pts[i + 1] * t + (street.normals[i] * (1 - t) + street.normals[i + 1] * t) * off
        return x, street.y[i] * (1 - t) + street.y[i + 1] * t + lift, z

    probes = np.array([on_road(s, off, 0.0) for s in stations for off in (-reach, -reach / 2, 0.0, reach / 2, reach)])
    covered = ground.open_road(probes[:, [0, 2]], probes[:, 1]).reshape(len(stations), -1).any(axis=1)
    for s, blocked in zip(stations, covered):
        if blocked:
            continue
        near, far = s - SILL_WIDTH / 2, s + SILL_WIDTH / 2
        for left, right in zip(np.linspace(-reach, reach, SILL_STONES + 1)[:-1], np.linspace(-reach, reach, SILL_STONES + 1)[1:]):
            top = [on_road(near, left, SILL_RISE), on_road(near, right, SILL_RISE), on_road(far, right, SILL_RISE), on_road(far, left, SILL_RISE)]
            d.structure.quad(material, *top, facing=(0.0, 1.0, 0.0))
            for at, outward in ((near, -1.0), (far, 1.0)):
                along = street.point(s)[3]
                d.structure.quad(material, on_road(at, left, -SILL_RISE), on_road(at, right, -SILL_RISE), on_road(at, right, SILL_RISE), on_road(at, left, SILL_RISE),
                            facing=(along[0] * outward, 0.0, along[1] * outward))


def _kerb_face(mesh, material, foot0, foot1, rise, along0, along1, outward):
    tile = MATERIALS[material]["tile"]
    points = [np.asarray(p, np.float64) for p in (foot0, foot1, foot1, foot0)]
    points[2] = points[2] + (0.0, rise, 0.0)
    points[3] = points[3] + (0.0, rise, 0.0)
    normal = np.array([outward[0], 0.0, outward[1]])
    normal /= max(np.linalg.norm(normal), 1e-9)
    facing = np.cross(points[1] - points[0], points[3] - points[0])
    order = (0, 1, 2, 0, 2, 3) if float(np.dot(facing, normal)) > 0.0 else (0, 2, 1, 0, 3, 2)
    uvs = [(along0 / tile, 0.0), (along1 / tile, 0.0), (along1 / tile, rise / tile), (along0 / tile, rise / tile)]
    mesh.raw(material, points, [normal] * 4, uvs, order)


def _turn(poly):
    return sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(poly, poly[1:] + poly[:1]))


def is_convex(poly):
    turn = math.copysign(1.0, _turn(poly))
    n = len(poly)
    for i in range(n):
        a, b, c = poly[i], poly[(i + 1) % n], poly[(i + 2) % n]
        if turn * ((b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0])) < -1e-6:
            return False
    return True


def inset(poly, distance):
    """The convex outline moved inwards by the distance on every side."""
    turn = math.copysign(1.0, _turn(poly))
    n = len(poly)
    lines = []
    for i in range(n):
        a, b = np.asarray(poly[i], np.float64), np.asarray(poly[(i + 1) % n], np.float64)
        step = (b - a) / max(np.linalg.norm(b - a), 1e-9)
        lines.append((a + np.array([-step[1], step[0]]) * turn * distance, step))
    out = []
    for i in range(n):
        (p, r), (q, s) = lines[i - 1], lines[i]
        cross = r[0] * s[1] - r[1] * s[0]
        if abs(cross) < 1e-6:
            out.append(tuple(q))
            continue
        t = ((q[0] - p[0]) * s[1] - (q[1] - p[1]) * s[0]) / cross
        out.append(tuple(p + r * t))
    return out


def _clip_line(poly, origin, step):
    """Entry and exit of an endless line through a convex outline, or None."""
    lo, hi = -1e9, 1e9
    turn = math.copysign(1.0, _turn(poly))
    for a, b in zip(poly, poly[1:] + poly[:1]):
        e = (b[0] - a[0], b[1] - a[1])
        n = (-e[1] * turn, e[0] * turn)
        at = (origin[0] - a[0]) * n[0] + (origin[1] - a[1]) * n[1]
        way = step[0] * n[0] + step[1] * n[1]
        if abs(way) < 1e-9:
            if at < 0.0:
                return None
        elif way > 0.0:
            lo = max(lo, -at / way)
        else:
            hi = min(hi, -at / way)
    return (lo, hi) if hi - lo > 0.5 else None


def _band(mesh, material, outer, inner, y):
    n = len(outer)
    along = 0.0
    for i in range(n):
        a, b, c, e = outer[i], outer[(i + 1) % n], inner[(i + 1) % n], inner[i]
        length = math.dist(a, b)
        width = math.dist(a, e)
        _strip(mesh, material, (a[0], y, a[1]), (e[0], y, e[1]), (c[0], y, c[1]), (b[0], y, b[1]), (along, along + length), (0.0, width))
        along += length


def _star(mesh, paved, centre, y, radius, turn):
    x, z = centre

    def on(share, angle):
        return x + math.sin(angle + turn) * radius * share, y, z + math.cos(angle + turn) * radius * share

    slice_ = 2.0 * math.pi / STAR_POINTS
    for k in range(STAR_POINTS * 2):
        a0, a1 = k * slice_ / 2, (k + 1) * slice_ / 2
        mesh.poly(paved["dark"], [on(0.0, 0.0), on(0.92, a0), on(0.92, a1)], facing=(0, 1, 0))
        _strip(mesh, paved["band"], on(0.92, a0), on(1.0, a0), on(1.0, a1), on(0.92, a1), (a0 * radius, a1 * radius), (0.0, 0.08 * radius))
    for k in range(STAR_POINTS):
        a = k * slice_
        tip = 0.90 if k % 4 == 0 else 0.68 if k % 2 == 0 else 0.46
        waist = 0.20
        for side in (-1, 1):
            shade = paved["light"] if side > 0 else paved["border"]
            mesh.poly(shade, [(q[0], q[1] + STRIPE_LIFT, q[2]) for q in (on(0.0, 0.0), on(tip, a), on(waist, a + side * slice_ / 2))], facing=(0, 1, 0))


def pave_square(d, poly, y, material):
    """Border, bands and star of a square; an outline that is not convex keeps a plain field."""
    paved = SQUARES[material]
    mesh = d.structure
    poly = [tuple(map(float, p)) for p in poly]
    centre = tuple(np.mean(np.asarray(poly), axis=0))
    if not is_convex(poly):
        mesh.poly(paved["field"], [(x, y, z) for x, z in poly], facing=(0, 1, 0))
        return
    room = min(abs(float(polygon_distance(np.array([centre[0]]), np.array([centre[1]]), poly)[0])), 60.0)
    edge = min(BORDER_WIDTH, room * 0.2)
    inner = inset(poly, edge)
    field = inset(poly, edge + BORDER_BAND)
    _band(mesh, paved["border"], poly, inner, y)
    _band(mesh, paved["band"], inner, field, y)
    mesh.poly(paved["field"], [(x, y, z) for x, z in field], facing=(0, 1, 0))
    longest = max(range(len(poly)), key=lambda i: math.dist(poly[i], poly[(i + 1) % len(poly)]))
    a, b = np.asarray(poly[longest]), np.asarray(poly[(longest + 1) % len(poly)])
    step = (b - a) / np.linalg.norm(b - a)
    side = np.array([-step[1], step[0]])
    for way, across in ((step, side), (side, step)):
        for k in range(-12, 13):
            origin = np.asarray(centre) + across * (k + 0.5) * STRIPE_SPACING
            span = _clip_line(field, origin, way)
            if span is None:
                continue
            p, q = origin + way * span[0], origin + way * span[1]
            w = across * KERB_WIDTH / 2
            level = y + STRIPE_LIFT
            _strip(mesh, paved["band"], (p[0] - w[0], level, p[1] - w[1]), (p[0] + w[0], level, p[1] + w[1]),
                   (q[0] + w[0], level, q[1] + w[1]), (q[0] - w[0], level, q[1] - w[1]), (span[0], span[1]), (0.0, KERB_WIDTH))
    radius = min(room * STAR_REACH, STAR_LARGEST)
    if radius >= STAR_SMALLEST:
        _star(mesh, paved, centre, y + STAR_LIFT, radius, math.atan2(step[0], step[1]))
