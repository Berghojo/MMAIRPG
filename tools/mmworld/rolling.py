"""Open ground that is not flat: low mounds and hollows on lawns, fields and wasteland.

Streets, squares, houses, water, lamps, event places and everything with a foundation keep their ground; the mounds fade out before them.
Plants are carried along.
"""

import math

import numpy as np
from scipy import ndimage

from .landmarks import LANDMARK_RADIUS
from .stages import stage_spots
from .terraces import _window
from .terrain import fbm_2d, polygon_distance, segment_distance, smoothstep

GRID = 2.0
OPEN_GROUND = ("grass", "field", "dirt", "ballast", "rock_dark")
STEEP_FROM = 0.88
MOUND, MOUND_SCALE = 2.1, 21.0
HUMMOCK, HUMMOCK_SCALE, HUMMOCK_CELL = 0.55, 8.0, 2.0
FADE = 7.0
HOUSE_MARGIN, ROAD_MARGIN, SPOT_MARGIN, WATER_MARGIN = 2.5, 1.5, 1.0, 3.0
PROP_MARGIN, LIGHT_MARGIN, BUILT_MARGIN = 3.0, 2.5, 2.0
SHORE_RISE = 1.5
BUILT_BELOW, BUILT_ABOVE = 1.0, 2.5
PLANTS = ("tree_", "bush_", "conifer", "cypress", "crack_weeds", "mushroom_giant", "fungus_cluster")


def _is_plant(glb):
    name = glb.rsplit("/", 1)[-1].removesuffix(".glb").removeprefix("prop_")
    return name.startswith(PLANTS)


def _mesh_points(mesh, only=None):
    for mat, part in mesh.parts.items():
        if part.idx and (only is None or mat == only):
            yield mat, np.asarray(part.pos, np.float64).reshape(-1, 3), np.asarray(part.idx, np.int64).reshape(-1, 3)


class OpenGround:
    def __init__(self, d):
        x0, z0, x1, z1 = d.bounds
        self.xs, self.zs = np.arange(x0, x1 + GRID, GRID), np.arange(z0, z1 + GRID, GRID)
        X, Z = np.meshgrid(self.xs, self.zs)
        self.X, self.Z = X, Z
        height = d.terrain.heights(X, Z)
        gz, gx = np.gradient(height, GRID)
        upright = 1.0 / np.sqrt(gx * gx + gz * gz + 1.0)
        ground = np.asarray(d.ground_material(X, Z, height, upright)).astype(str)
        self.free = np.isin(ground, OPEN_GROUND) & (upright > STEEP_FROM)
        self.height = height
        self._keep_town(d)
        self._keep_built(d)
        self._keep_props(d)
        reach = ndimage.distance_transform_edt(self.free) * GRID
        self.share = smoothstep(0.0, FADE, reach - GRID)

    def _keep(self, x, z, radius):
        window = _window(self.xs, self.zs, np.array([[x, z]]), radius)
        self.free[window] &= np.hypot(self.X[window] - x, self.Z[window] - z) > radius

    def _keep_town(self, d):
        for ring in d.building_footprints:
            window = _window(self.xs, self.zs, np.asarray(ring), HOUSE_MARGIN)
            self.free[window] &= polygon_distance(self.X[window], self.Z[window], ring) > HOUSE_MARGIN
        for x, z, radius in stage_spots(d.id):
            self._keep(x, z, radius + SPOT_MARGIN)
        for x0, z0, x1, z1 in d.keep_clear:
            self.free[_window(self.xs, self.zs, np.array([(x0, z0), (x1, z1)]), ROAD_MARGIN)] = False
        self._keep(d.spawn[0], d.spawn[2], 6.0)
        for entry in d.terrain.clearances:
            if entry[0] == "polygon":
                ring = np.asarray(entry[1])
                window = _window(self.xs, self.zs, ring, ROAD_MARGIN)
                self.free[window] &= polygon_distance(self.X[window], self.Z[window], entry[1]) > ROAD_MARGIN
                continue
            _, line, _, half, _ = entry
            for a, b in zip(line[:-1], line[1:]):
                window = _window(self.xs, self.zs, np.array([a, b]), half + ROAD_MARGIN)
                self.free[window] &= segment_distance(self.X[window], self.Z[window], *a, *b)[0] > half + ROAD_MARGIN

    def _keep_built(self, d):
        """Walls, fences, paths and banks that were modelled onto the old ground."""
        taken = np.zeros(self.free.shape, bool)
        for mesh in (d.structure, d.deco, d.collide, *d.extra_meshes):
            for mat, points, triangles in _mesh_points(mesh):
                corners = points[triangles]
                spots = np.concatenate([points, corners.mean(axis=1), (corners[:, 0] + corners[:, 1]) / 2, (corners[:, 1] + corners[:, 2]) / 2, (corners[:, 2] + corners[:, 0]) / 2])
                i = np.round((spots[:, 0] - self.xs[0]) / GRID).astype(np.int64)
                j = np.round((spots[:, 2] - self.zs[0]) / GRID).astype(np.int64)
                inside = (i >= 0) & (j >= 0) & (i < len(self.xs)) & (j < len(self.zs))
                i, j, y = i[inside], j[inside], spots[inside, 1]
                near = (y > self.height[j, i] - BUILT_BELOW) & (y < self.height[j, i] + BUILT_ABOVE)
                taken[j[near], i[near]] = True
                if mat.startswith("water"):
                    self._keep_water(corners)
        self.free &= ndimage.distance_transform_edt(~taken) * GRID > BUILT_MARGIN if taken.any() else True

    def _keep_water(self, corners):
        for tri in corners:
            ring = [(p[0], p[2]) for p in tri]
            window = _window(self.xs, self.zs, np.asarray(ring), WATER_MARGIN)
            wet = polygon_distance(self.X[window], self.Z[window], ring) < WATER_MARGIN
            self.free[window] &= ~(wet & (self.height[window] < tri[:, 1].max() + SHORE_RISE))

    def _keep_props(self, d):
        movable = {k for k, _ in d.grounded}
        for k, (glb, (x, y, z), *rest) in enumerate(d.instances):
            if rest[3] is not None or (k in movable and _is_plant(glb)):
                continue
            name = glb.rsplit("/", 1)[-1].removesuffix(".glb").removeprefix("prop_")
            self._keep(x, z, LANDMARK_RADIUS.get(name, 0.0) + PROP_MARGIN)
        for light in d.lights:
            x, _, z = light["pos"]
            self._keep(x, z, LIGHT_MARGIN)

    def lift(self, x, z, cell):
        """How far the ground moves at (x, z) on a height grid with this cell size."""
        x, z = np.broadcast_arrays(np.asarray(x, np.float64), np.asarray(z, np.float64))
        at = [(z.ravel() - self.zs[0]) / GRID, (x.ravel() - self.xs[0]) / GRID]
        share = ndimage.map_coordinates(self.share, at, order=1, mode="constant", cval=0.0).reshape(x.shape)
        rise = MOUND * fbm_2d(x, z, MOUND_SCALE, 2, 71)
        if cell <= HUMMOCK_CELL:
            rise = rise + HUMMOCK * fbm_2d(x, z, HUMMOCK_SCALE, 2, 73)
        return rise * share


def roll_open_ground(d):
    """Has to run after the terraces and before the ground is cut free below streets and walks."""
    ground = OpenGround(d)
    before = {k: float(d.terrain.height(x, z)) for k, _ in d.grounded for x, _, z in (d.instances[k][1],)}
    nodes = [float(d.terrain.height(n[0], n[2])) for n in d.nodes]
    for layer in d.terrain.layers:
        X, Z = np.meshgrid(layer.xs, layer.zs)
        layer.h = np.minimum(layer.h + ground.lift(X, Z, layer.cell), np.maximum(layer.ceil, layer.h))
    carried = 0
    for k, y0 in before.items():
        glb, (x, y, z), *rest = d.instances[k]
        moved = float(d.terrain.height(x, z)) - y0
        if moved:
            carried += 1
            d.instances[k] = (glb, (x, y + moved, z), *rest)
    for k, y0 in enumerate(nodes):
        x, y, z, *rest = d.nodes[k]
        moved = float(d.terrain.height(x, z)) - y0
        if moved and math.fabs(y - y0) < 0.5:
            d.nodes[k] = type(d.nodes[k])((x, y + moved, z, *rest))
    print(f"  {d.id}: bewegter Boden auf {(ground.share > 0).sum() * GRID * GRID / 1e4:.0f} ha, {carried} Pflanzen mitgefuehrt")
