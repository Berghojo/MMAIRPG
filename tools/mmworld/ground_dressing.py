"""Small things on the finished ground: drains in the gutters, covers on the carriageway, litter along the pavement, weeds at the walls."""

import math

from .buildings import fixed_hash
from .foundations import SIDES, _inside_neighbour, _wall_bay
from .paving import GUTTER_WIDTH, KERB_RISE

GULLY_SPACING, GULLY_GRADE = 23.0, 0.055
COVER_SPACING, COVER_GRADE = 47.0, 0.035
LITTER_SPACING, LITTER_GRADE = 19.0, 0.035
LITTER_FROM_EDGE = 0.55
SHORTEST_STREET = 18.0
WALL_REACH = 0.56
WALL_HALF_LENGTH = 1.1
WALL_UNEVEN = 0.05
WALL_SHARE = 0.34
WALL_CEILING = 0.6
DOOR_MARGIN = 1
LITTER = {
    "innenstadt": ("litter_leaves", "litter_papers", "litter_leaves"),
    "hafenviertel": ("litter_straw", "litter_papers", "litter_leaves"),
    "industriebezirk": ("litter_papers", "litter_straw"),
    "wissenschaftsbezirk": ("litter_leaves", "litter_papers"),
    "aussenbezirk": ("litter_leaves", "litter_straw", "litter_leaves"),
    "dietiefe": ("litter_papers", "litter_straw"),
    "atoxic": ("litter_papers",),
}
WALL_PIECES = {
    "industriebezirk": ("crack_weeds", "litter_papers", "crack_weeds"),
    "dietiefe": ("litter_papers", "litter_straw"),
    "atoxic": ("litter_papers",),
}
GREEN_WALLS = ("crack_weeds", "crack_weeds", "litter_leaves")


def _share(*key):
    """One fixed number from 0 to 1 per place."""
    return fixed_hash(*key) / 2.0 ** 32


def _grade(street, s, reach=1.2):
    before, after = street.point(s - reach)[1], street.point(s + reach)[1]
    return abs(after - before) / (2.0 * reach)


def _kerb_runs(street, side, s, reach):
    first = max(0, int((s - reach) / street.spacing))
    last = min(len(street.kerb_free[side]), int((s + reach) / street.spacing) + 1)
    return last > first and bool(street.kerb_free[side][first:last].all())


def _set(d, kind, x, y, z, yaw):
    if any(x0 < x < x1 and z0 < z < z1 for x0, z0, x1, z1 in d.keep_clear):
        return False
    d.prop(kind, x, z, yaw, y, "deco")
    return True


def dress_streets(d):
    count = 0
    litter = LITTER[d.id]
    for number, street in enumerate(d.streets):
        if not hasattr(street, "kerb_free") or street.length < SHORTEST_STREET:
            continue
        half = street.width / 2

        def spot(s, off):
            x, y, z, t = street.point(s)
            return x - t[1] * off, y, z + t[0] * off, t

        for k in range(int((street.length - 6.0) // GULLY_SPACING) + 1):
            s = 5.0 + k * GULLY_SPACING
            for side in (1, -1):
                if _grade(street, s) > GULLY_GRADE or not _kerb_runs(street, side, s, 1.0):
                    continue
                x, y, z, t = spot(s, side * (street.road_half - GUTTER_WIDTH * 0.62))
                count += _set(d, "gully_grate", x, y - 0.006, z, math.atan2(-t[1] * side, t[0] * side))
        for k in range(int((street.length - 14.0) // COVER_SPACING) + 1):
            s = 13.0 + k * COVER_SPACING
            if s < street.length - 4.0 and _grade(street, s) < COVER_GRADE:
                x, y, z, t = spot(s, street.road_half * (0.38 if (number + k) % 2 else -0.38))
                count += _set(d, "manhole_cover", x, y, z, _share(number, k) * math.tau)
        for k in range(int((street.length - 8.0) // LITTER_SPACING) + 1):
            s = 7.0 + k * LITTER_SPACING
            side = 1 if (number + k) % 2 else -1
            if s > street.length - 3.0 or _grade(street, s) > LITTER_GRADE or not _kerb_runs(street, side, s, 1.6):
                continue
            x, y, z, t = spot(s, side * (half - LITTER_FROM_EDGE))
            count += _set(d, litter[(number + k) % len(litter)], x, y + KERB_RISE, z, math.atan2(t[1] * side, -t[0] * side))
    return count


def dress_walls(d, ground):
    count = 0
    pieces = WALL_PIECES.get(d.id, GREEN_WALLS)
    for number, (b, own) in enumerate(zip(d.buildings, d.building_footprints)):
        doors = {(side, bay) for side, bay, floor in b.doors if floor == 0}
        for s, side in enumerate(SIDES):
            for bay in range(b.bw if s in (0, 2) else b.bd):
                chance = _share(number, s, bay)
                if chance > WALL_SHARE or any((side, bay + k) in doors for k in range(-DOOR_MARGIN, DOOR_MARGIN + 1)):
                    continue
                (x0, z0), (x1, z1), (nx, nz) = _wall_bay(b, side, bay)
                length = math.hypot(x1 - x0, z1 - z0)
                tx, tz = (x1 - x0) / length, (z1 - z0) / length
                mx, mz = (x0 + x1) / 2 + nx * WALL_REACH, (z0 + z1) / 2 + nz * WALL_REACH
                foot = [b.world(mx + tx * w, 0.0, mz + tz * w) for w in (-WALL_HALF_LENGTH, 0.0, WALL_HALF_LENGTH)]
                levels = [ground.level(p[0], p[2], b.base_y + WALL_CEILING)[0] for p in foot]
                if max(levels) - min(levels) > WALL_UNEVEN or _inside_neighbour(d, b, own, foot[1][0], foot[1][2]):
                    continue
                if any(bool(wet(foot[1][0], foot[1][2])) for wet in d.wet):
                    continue
                out = b.world(nx, 0.0, nz)
                zero = b.world(0.0, 0.0, 0.0)
                kind = pieces[int(chance / WALL_SHARE * 997) % len(pieces)]
                count += _set(d, kind, foot[1][0], levels[1], foot[1][2], math.atan2(out[0] - zero[0], out[2] - zero[2]))
    return count


def dress_ground(d, ground):
    on_streets, at_walls = dress_streets(d), dress_walls(d, ground)
    print(f"  {d.id}: Kleinteile am Boden {on_streets} auf Strassen, {at_walls} an Mauern")
