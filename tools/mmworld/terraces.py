"""Steep ground inside a town, cut into terraces: level steps along the contour lines, each held by a wall with piers and a parapet.

Streets, squares, houses and event places stay as they are. Towards them the steps fade back into the slope, and the walls taper with them.
"""

import math

import contourpy
import numpy as np
from scipy import ndimage

from .retaining import DARK_COPING, PARAPET, THICKNESS, RetainingWall
from .stages import stage_spots
from .terrain import polygon_distance, segment_distance

STEP = 4.0
GRID = 2.0
STEEP_FROM = 0.42
SLOPE_BLUR = 3.0
FADE = 2.0
SMALLEST_REACH = 5.0
HOUSE_MARGIN = 1.5
ROAD_MARGIN = 1.5
SPOT_MARGIN = 0.5
SEGMENT = 3.0
FAINTEST_WALL = 0.14
SHORTEST_WALL = 9.0
WALL_FOOT = 0.3
WALK_MATERIAL = "flagstone"
WALK_LIFT = 0.02
PLANT_GAP, PLANT_BEHIND = 3.6, 1.7
IVY_GAP = 5.0
WALL_BACK = 0.6
FULL_SHARE = 0.8
TREE_FROM_WALL, TREE_SHIFT = 1.6, 2.6
PLANTS = ("cypress", "hedge_trimmed")


class Terraces:
    """Where and how strongly the ground is stepped, on one regular grid over the town."""

    def __init__(self, xs, zs, slope, free):
        self.x0, self.z0, self.slope = float(xs[0]), float(zs[0]), slope
        self.xs, self.zs = xs, zs
        gz, gx = np.gradient(slope, GRID)
        self.gx, self.gz = gx, gz
        steep = ndimage.gaussian_filter(np.hypot(gx, gz), SLOPE_BLUR / GRID) > STEEP_FROM
        reach = ndimage.distance_transform_edt(free & steep) * GRID
        parts, count = ndimage.label(reach > 0)
        widest = ndimage.maximum(reach, parts, np.arange(count + 1)) if count else np.zeros(1)
        share = np.clip((reach - GRID / 2) / FADE, 0.0, 1.0) * (np.asarray(widest)[parts] >= SMALLEST_REACH)
        self.share = ndimage.gaussian_filter(share, 1.0) * (reach > 0)

    def sample(self, grid, x, z):
        x, z = np.broadcast_arrays(np.asarray(x, np.float64), np.asarray(z, np.float64))
        at = [(z.ravel() - self.z0) / GRID, (x.ravel() - self.x0) / GRID]
        return ndimage.map_coordinates(grid, at, order=1, mode="constant", cval=0.0).reshape(x.shape)

    def stepped(self, x, z, slope):
        """Ground height at a terrain vertex: the riser lies just behind the wall face, below the walk."""
        share = self.sample(self.share, x, z)
        grade = np.hypot(self.sample(self.gx, x, z), self.sample(self.gz, x, z))
        step = (np.floor((slope - grade * WALL_FOOT) / STEP) + 0.5) * STEP
        return step, share

    def walls(self):
        """Contour lines as (points, height), points every SEGMENT metres."""
        lines = contourpy.contour_generator(self.xs, self.zs, np.where(self.share > 0, self.slope, np.nan))
        for k in range(math.ceil(np.nanmin(self.slope) / STEP), math.floor(np.nanmax(self.slope) / STEP) + 1):
            for line in lines.lines(k * STEP):
                along = np.concatenate([[0.0], np.cumsum(np.hypot(*np.diff(line, axis=0).T))])
                if along[-1] < SHORTEST_WALL:
                    continue
                s = np.linspace(0.0, along[-1], max(2, round(along[-1] / SEGMENT)) + 1)
                yield np.column_stack([np.interp(s, along, line[:, 0]), np.interp(s, along, line[:, 1])]), k * STEP


def _free_ground(d, xs, zs, X, Z, height):
    """Ground of the town that no street, square, building or event uses."""
    masonry = np.asarray(d.ground_material(X, Z, height, np.full(X.shape, 0.5))).astype(str)
    free = np.char.startswith(masonry, "ashlar")

    def block(x, z, radius):
        i0, i1 = np.searchsorted(xs, (x - radius, x + radius))
        j0, j1 = np.searchsorted(zs, (z - radius, z + radius))
        free[j0:j1, i0:i1] &= np.hypot(X[j0:j1, i0:i1] - x, Z[j0:j1, i0:i1] - z) > radius

    for ring in d.building_footprints:
        window = _window(xs, zs, np.asarray(ring), HOUSE_MARGIN)
        free[window] &= polygon_distance(X[window], Z[window], ring) > HOUSE_MARGIN
    for x, z, radius in stage_spots(d.id):
        block(x, z, radius + SPOT_MARGIN)
    for entry in d.terrain.clearances:
        if entry[0] == "polygon":
            ring = np.asarray(entry[1])
            window = _window(xs, zs, ring, ROAD_MARGIN)
            free[window] &= polygon_distance(X[window], Z[window], entry[1]) > ROAD_MARGIN
            continue
        _, line, _, half, _ = entry
        for a, b in zip(line[:-1], line[1:]):
            window = _window(xs, zs, np.array([a, b]), half + ROAD_MARGIN)
            free[window] &= segment_distance(X[window], Z[window], *a, *b)[0] > half + ROAD_MARGIN
    return free


def _window(xs, zs, points, margin):
    i0, i1 = np.searchsorted(xs, (points[:, 0].min() - margin, points[:, 0].max() + margin))
    j0, j1 = np.searchsorted(zs, (points[:, 1].min() - margin, points[:, 1].max() + margin))
    return slice(j0, j1), slice(i0, i1)


def _raise_walls(d, terraces):
    wall = RetainingWall(d, "ashlar")
    wall.railed = False
    wall.coping = DARK_COPING
    metres, plants, ivy = 0.0, [], []
    for points, height in terraces.walls():
        gx, gz = terraces.sample(terraces.gx, *points.T), terraces.sample(terraces.gz, *points.T)
        grade = np.maximum(np.hypot(gx, gz), 1e-3)
        up = np.column_stack([gx, gz]) / grade[:, None]
        share = terraces.sample(terraces.share, *points.T)
        fine = np.array([d.terrain.layers[-1].inside(*p) for p in points])
        depth = np.minimum(np.where(fine, 2.2, 3.6), np.maximum(STEP / grade - 0.4, 1.2))
        inner = points + up * depth[:, None]
        behind = terraces.sample(terraces.share, *inner.T)
        top, foot = height + share * STEP / 2, height - share * STEP / 2
        back = height + behind * STEP / 2 + (1.0 - behind) * grade * depth
        wall.gap()
        since_plant, since_ivy = PLANT_GAP / 2, IVY_GAP / 2
        for k in range(len(points) - 1):
            if min(share[k], share[k + 1]) < FAINTEST_WALL:
                wall.gap()
                continue
            out = -(up[k] + up[k + 1])
            wall.drop(points[k], points[k + 1], out, (top[k], top[k + 1]), (foot[k], foot[k + 1]))
            corners = [(points[k], top[k]), (points[k + 1], top[k + 1]), (inner[k + 1], back[k + 1]), (inner[k], back[k])]
            for tri in ((0, 1, 2), (0, 2, 3)):
                d.structure.poly(WALK_MATERIAL, [(corners[i][0][0], corners[i][1] + WALK_LIFT, corners[i][0][1]) for i in tri], facing=(0.0, 1.0, 0.0))
            length = float(np.linalg.norm(points[k + 1] - points[k]))
            metres += length
            since_plant += length
            since_ivy += length
            if min(share[k], share[k + 1]) < FULL_SHARE:
                continue
            facing = math.atan2(-up[k][0], -up[k][1])
            if since_plant >= PLANT_GAP:
                since_plant = 0.0
                plants.append((*(points[k] + up[k] * min(PLANT_BEHIND, (WALL_BACK + STEP / grade[k]) / 2)), facing))
            if since_ivy >= IVY_GAP:
                since_ivy = 0.0
                ivy.append((*((points[k] + points[k + 1]) / 2 - up[k] * THICKNESS), facing, (top[k] + top[k + 1]) / 2 + PARAPET))
    for k, (x, z, yaw) in enumerate(plants):
        d.prop(PLANTS[k % len(PLANTS)], x, z, yaw, None, "deco")
    for x, z, yaw, y in ivy:
        d.prop("wall_ivy", x, z, yaw, y, "deco")
    return metres


def _stand_on_steps(d, terraces, planted_from):
    """Trees that grew on the slope stand on the steps, clear of the walls."""
    for k, _ in d.grounded:
        glb, (x, y, z), *rest = d.instances[k]
        if float(terraces.sample(terraces.share, x, z)) <= 0.0:
            continue
        gx, gz = float(terraces.sample(terraces.gx, x, z)), float(terraces.sample(terraces.gz, x, z))
        grade = max(math.hypot(gx, gz), 1e-3)
        above = float(terraces.sample(terraces.slope, x, z)) % STEP / grade
        if k < planted_from and (above < TREE_FROM_WALL or STEP / grade - above < TREE_FROM_WALL):
            shift = TREE_SHIFT if above < TREE_FROM_WALL else -TREE_SHIFT
            x, z = x + gx / grade * shift, z + gz / grade * shift
        d.instances[k] = (glb, (x, float(d.terrain.height(x, z)) + STEP, z), *rest)


def cut_terraces(d):
    """Has to run after everything is placed and before the ground is cut free below streets and walks."""
    layer = d.terrain.layers[-2]
    xs, zs = layer.xs, layer.zs
    X, Z = np.meshgrid(xs, zs)
    slope = ndimage.gaussian_filter(d.terrain.heights(X, Z), 0.8)
    terraces = Terraces(xs, zs, slope, _free_ground(d, xs, zs, X, Z, slope))
    for l in d.terrain.layers[-2:]:
        LX, LZ = np.meshgrid(l.xs, l.zs)
        stepped, share = terraces.stepped(LX, LZ, terraces.sample(slope, LX, LZ))
        l.h = np.where(share > 0, np.minimum(stepped * share + l.h * (1.0 - share), l.ceil), l.h)
    planted_from = len(d.instances)
    metres = _raise_walls(d, terraces)
    _stand_on_steps(d, terraces, planted_from)
    print(f"  {d.id}: Terrassen auf {(terraces.share > 0).sum() * GRID * GRID / 1e4:.1f} ha, {metres:.0f} m Mauer, {len(d.instances) - planted_from} Pflanzen")
    return terraces
