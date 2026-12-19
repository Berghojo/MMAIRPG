"""Courtyards and back lots: the ground the street rows leave between them becomes gardens with trees and shrubs, and
yards with crates, barrels and benches close to the houses. Placement is a fixed lattice filtered by what the district
already holds (streets, squares, water, reserved monument pads, buildings, door approaches, footpaths, props, steep
ground), so it is a pure function of the authored layout.
"""

import math

import numpy as np

from .city import tree
from .terrain import point_in_polygon

CELL = 2.0
REACH = 34.0
STREET_MARGIN = 1.4
BUILDING_MARGIN = 0.9
YARD_BAND = 4.0
DOOR_CLEAR = 3.0
PATH_CLEAR = 1.2
PROP_CLEAR = 1.6
MAX_SLOPE = 0.45
LATTICE = 2
TREE_FREE = 2
STREET_EDGE = 1

YARD_THEMES = {
    "innenstadt": (("tree_a", "tree_b", "cypress", "tree_autumn"), ("bush_wild", "hedge_trimmed", "planter_baroque"), ("bench", "crates", "barrels")),
    "industriebezirk": (("tree_soot",), ("planter_iron", "bush_moss"), ("crates", "barrels", "crates")),
    "hafenviertel": (("tree_coastal",), ("bush_coastal", "bush_wild"), ("crates", "barrels", "bench")),
    "dietiefe": (("tree_soot", "mushroom_giant"), ("bush_moss", "fungus_cluster"), ("crates", "barrels")),
    "wissenschaftsbezirk": (("tree_botanical", "cypress"), ("planter_botanical", "hedge_trimmed"), ("bench", "crates")),
    "aussenbezirk": (("tree_autumn", "tree_a", "conifer"), ("bush_wild",), ("barrels", "crates", "bench")),
    "atoxic": (("mushroom_giant",), ("planter_atoxic", "fungus_cluster"), ("crates", "barrels")),
}
TREE_NAMES = ("prop_tree", "prop_conifer", "prop_cypress", "prop_mushroom_giant")


class Grid:
    def __init__(self, bounds):
        x0, z0, x1, z1 = bounds
        self.cell = 4.0 if max(x1 - x0, z1 - z0) > 2200.0 else CELL
        self.xs = np.arange(x0 + self.cell / 2, x1, self.cell)
        self.zs = np.arange(z0 + self.cell / 2, z1, self.cell)
        self.shape = (len(self.zs), len(self.xs))

    def window(self, x0, z0, x1, z1):
        i0, i1 = np.searchsorted(self.xs, x0), np.searchsorted(self.xs, x1)
        j0, j1 = np.searchsorted(self.zs, z0), np.searchsorted(self.zs, z1)
        return i0, i1, j0, j1

    def disc(self, mask, x, z, r):
        i0, i1, j0, j1 = self.window(x - r, z - r, x + r, z + r)
        if i0 >= i1 or j0 >= j1:
            return
        gx, gz = np.meshgrid(self.xs[i0:i1], self.zs[j0:j1])
        mask[j0:j1, i0:i1] |= (gx - x) ** 2 + (gz - z) ** 2 <= r * r

    def polygon(self, mask, poly, grow=0.0):
        px = [p[0] for p in poly]
        pz = [p[1] for p in poly]
        i0, i1, j0, j1 = self.window(min(px) - grow, min(pz) - grow, max(px) + grow, max(pz) + grow)
        if i0 >= i1 or j0 >= j1:
            return
        gx, gz = np.meshgrid(self.xs[i0:i1], self.zs[j0:j1])
        inside = point_in_polygon(gx, gz, poly)
        if grow > 0:
            from .terrain import polygon_distance
            inside |= polygon_distance(gx, gz, poly) <= grow
        mask[j0:j1, i0:i1] |= inside


def _segment_discs(grid, mask, a, b, r):
    length = math.hypot(b[0] - a[0], b[1] - a[1])
    steps = max(1, int(length / r))
    for k in range(steps + 1):
        t = k / steps
        grid.disc(mask, a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, r)


def _masks(d, grid):
    near = np.zeros(grid.shape, bool)
    blocked = np.zeros(grid.shape, bool)
    for st in d.streets:
        for x, z in st.pts[::2]:
            grid.disc(near, float(x), float(z), st.width / 2 + REACH)
        for x, z in st.pts:
            grid.disc(blocked, float(x), float(z), st.width / 2 + STREET_MARGIN)
    for poly, _, _ in d.plazas:
        grid.polygon(blocked, poly, STREET_MARGIN)
    for x0, z0, x1, z1 in d.keep_clear:
        grid.polygon(blocked, [(x0, z0), (x1, z0), (x1, z1), (x0, z1)], 1.0)
    house = np.zeros(grid.shape, bool)
    yard = np.zeros(grid.shape, bool)
    for b in d.buildings:
        fp = b.footprint()
        grid.polygon(house, fp, BUILDING_MARGIN)
        grid.polygon(yard, fp, YARD_BAND)
    blocked |= house
    for a, b, _, kind in d.edges:
        if kind == STREET_EDGE or a in d.interior_nodes or b in d.interior_nodes:
            continue
        pa, pb = d.nodes[a], d.nodes[b]
        if math.hypot(pa[0] - pb[0], pa[2] - pb[2]) > 30.0:
            continue
        _segment_discs(grid, blocked, (pa[0], pa[2]), (pb[0], pb[2]), PATH_CLEAR)
    for record in d.records.values():
        for door in record["doors"]:
            grid.disc(blocked, door[0], door[2], DOOR_CLEAR)
    for inst in d.instances:
        if inst[5] is None:
            name = inst[0].rsplit("/", 1)[-1]
            grid.disc(blocked, inst[1][0], inst[1][2], 2.6 if name.startswith(TREE_NAMES) else PROP_CLEAR)
    gx, gz = np.meshgrid(grid.xs, grid.zs)
    for wet in d.wet:
        blocked |= np.asarray(wet(gx, gz), bool)
    return near, blocked, yard


def _steep(d, grid, cells):
    js, is_ = cells
    x, z = grid.xs[is_], grid.zs[js]
    c = grid.cell
    dx = np.abs(d.terrain.heights(x + c, z) - d.terrain.heights(x - c, z)) / (2 * c)
    dz = np.abs(d.terrain.heights(x, z + c) - d.terrain.heights(x, z - c)) / (2 * c)
    return np.maximum(dx, dz) > MAX_SLOPE


def _free_around(free, j, i, r):
    j0, j1, i0, i1 = j - r, j + r + 1, i - r, i + r + 1
    if j0 < 0 or i0 < 0 or j1 > free.shape[0] or i1 > free.shape[1]:
        return False
    return bool(free[j0:j1, i0:i1].all())


def furnish_yards(d):
    from .buildings import fixed_hash
    theme = YARD_THEMES.get(d.id)
    if theme is None:
        return 0
    trees, shrubs, clutter = theme
    grid = Grid(d.bounds)
    near, blocked, yard = _masks(d, grid)
    free = near & ~blocked
    js, is_ = np.nonzero(free)
    if len(js) == 0:
        return 0
    steep = _steep(d, grid, (js, is_))
    free[js[steep], is_[steep]] = False
    placed = 0
    taken = np.zeros(grid.shape, bool)
    for j in range(0, grid.shape[0], LATTICE):
        for i in range(0, grid.shape[1], LATTICE):
            if not free[j, i] or taken[j, i]:
                continue
            if not _free_around(free, j, i, 1):
                continue
            h = fixed_hash(d.id, "yard", i, j)
            x = float(grid.xs[i]) + ((h & 7) - 3.5) * 0.12
            z = float(grid.zs[j]) + (((h >> 3) & 7) - 3.5) * 0.12
            yaw = (h >> 6) % 360 * math.pi / 180.0
            if yard[j, i]:
                kind = clutter[(h >> 15) % len(clutter)] if (h >> 12) % 3 else shrubs[(h >> 15) % len(shrubs)]
                d.prop(kind, x, z, yaw, None, "solid" if kind in ("crates", "barrels", "bench") else "deco")
                taken[max(0, j - 1):j + 2, max(0, i - 1):i + 2] = True
            elif _free_around(free & ~taken, j, i, TREE_FREE) and (h >> 12) % 4:
                size = 0.85 + ((h >> 15) % 4) * 0.1
                tree(d, x, z, size, kind=trees[(h >> 18) % len(trees)], yaw=yaw)
                taken[max(0, j - 2):j + 3, max(0, i - 2):i + 3] = True
            else:
                d.prop(shrubs[(h >> 15) % len(shrubs)], x, z, yaw, None, "deco")
                taken[max(0, j - 1):j + 2, max(0, i - 1):i + 2] = True
            placed += 1
    return placed
