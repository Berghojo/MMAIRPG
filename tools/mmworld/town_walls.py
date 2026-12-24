"""Sides and backs of the hand-modelled town houses, dressed once every house of the district stands.

A wall that meets a neighbour is a plain fire wall. A wall open to view wears the pieces of the street front: the full
double-height order where a street or square is near, plain storeys with a cornice towards courtyards.
"""

import math

import numpy as np

from . import kit
from .buildings import SIDE_YAW, WALL_SIDE, Placer, bay_origin, bays_on, town_front_storey, town_storeys
from .kit import BAY
from .terrain import point_in_polygon

CELL = 24.0
PROBE = 1.1
BURIED = 1.4
STREET_VIEW = 15.0
EYE = 1.5


class HouseGrid:
    def __init__(self, buildings):
        self.cells = {}
        for b in buildings:
            outline = b.footprint()
            top = b.base_y + b.top()
            x0, x1 = min(p[0] for p in outline), max(p[0] for p in outline)
            z0, z1 = min(p[1] for p in outline), max(p[1] for p in outline)
            for cx in range(int(x0 // CELL), int(x1 // CELL) + 1):
                for cz in range(int(z0 // CELL), int(z1 // CELL) + 1):
                    self.cells.setdefault((cx, cz), []).append((b, outline, top))

    def cover(self, own, x, z):
        """Roof height of the highest other house standing on this spot, or -inf."""
        best = -math.inf
        for b, outline, top in self.cells.get((int(x // CELL), int(z // CELL)), ()):
            if b is not own and top > best and _inside(outline, x, z):
                best = top
        return best


def _inside(outline, x, z):
    sign = 0
    for (ax, az), (bx, bz) in zip(outline, outline[1:] + outline[:1]):
        cross = (bx - ax) * (z - az) - (bz - az) * (x - ax)
        if cross * sign < 0:
            return False
        sign = sign or cross
    return True


def _probes(b, side):
    name = next(key for key, index in WALL_SIDE.items() if index == side)
    out = []
    for i in range(bays_on(b, side)):
        lx, lz, nx, nz = b._side_point(name, i + 0.5)
        near, far = b.world(lx + nx * PROBE, 0.0, lz + nz * PROBE), b.world(lx + nx * STREET_VIEW * 0.6, 0.0, lz + nz * STREET_VIEW * 0.6)
        out.append(((near[0], near[2]), (far[0], far[2])))
    return out


def _faces_street(d, points):
    for x, z in points:
        for st in d.streets_near(x - STREET_VIEW, z - STREET_VIEW, x + STREET_VIEW, z + STREET_VIEW):
            reach = st.width / 2 + STREET_VIEW * 0.5
            if ((st.pts[:, 0] - x) ** 2 + (st.pts[:, 1] - z) ** 2).min() < reach * reach:
                return True
        for poly, _, _ in d.plazas:
            if point_in_polygon(np.array([x]), np.array([z]), poly)[0]:
                return True
    return False


def _street_storey(d, b, near):
    """Lowest storey of this side that is not buried in the terrain."""
    ground = min(float(d.terrain.height(x, z)) for x, z in near)
    storey = 0
    while storey < b.floors - 1 and ground > b.base_y + b.storey_base(storey) + BURIED:
        storey += 1
    return storey


def _open_runs(b, grid, near, eye):
    """[(first bay, bays)] of neighbouring bays that no other house covers, wide enough for a modelled piece."""
    fewest, most = kit.TOWN_FRONT_BAYS
    runs, first = [], None
    for i in range(len(near) + 1):
        if i < len(near) and grid.cover(b, *near[i]) < eye:
            first = i if first is None else first
        elif first is not None:
            if fewest <= i - first <= most:
                runs.append((first, i - first))
            first = None
    return runs


def _fire_wall(d, p, b, side, storeys, first, bays):
    for k in storeys:
        x, y, z = bay_origin(b, side, first, b.storey_base(k))
        p.put(b, d.module_run(b.style, "blank", b.storey_height(k), bays), x, y, z, SIDE_YAW[side], storey=k)


def dress_side(d, p, b, side, grid):
    probes = _probes(b, side)
    near = [q[0] for q in probes]
    street = _street_storey(d, b, near)
    runs = _open_runs(b, grid, near, b.base_y + b.storey_base(street) + EYE)
    bays = bays_on(b, side)
    if not runs:
        _fire_wall(d, p, b, side, range(b.floors), 0, bays)
        return
    _fire_wall(d, p, b, side, range(street), 0, bays)
    covered_from = 0
    for first, count in runs + [(bays, 0)]:
        if first > covered_from:
            _fire_wall(d, p, b, side, range(street, b.floors), covered_from, first - covered_from)
        covered_from = first + count
    for first, count in runs:
        grand = _faces_street(d, [q for pair in probes[first:first + count] for q in pair])
        for piece, storey in town_storeys(b, street, "side_ground", grand):
            x, y, z = bay_origin(b, side, first, b.storey_base(storey))
            p.put(b, d.kit_glb(b.style, f"{piece}_{count}"), x, y, z, SIDE_YAW[side], storey=storey)


def has_town_walls(b):
    return town_front_storey(b) is not None and all(side == "front" for side, _, _ in b.doors)


def finish_walls(d):
    houses = [(k, b) for k, b in enumerate(d.buildings) if has_town_walls(b)]
    if not houses:
        return
    grid = HouseGrid(d.buildings)
    p = Placer(d)
    for index, b in houses:
        d.owner = index
        for side in (1, 2, 3):
            dress_side(d, p, b, side, grid)
    d.owner = None
