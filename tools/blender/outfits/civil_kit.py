"""Shared parts of the civilian garments (docs/ZIVILKLEIDUNG.md): fitted shells with open fronts, pieces draped round
hips and legs (with the tail slit at the back), decals cast onto a shell, ribbons laid on the body, lofted hard parts and
heads measured on the reference body. Every garment is built three times (LOD 0, 1, 2); each call chooses its own
resolution, small parts simply stay out of the farther levels.

Run a script of tools/blender/outfits/civil_*.py: python -I <script>.py [out_dir]; MM_PIECES=id,id limits the ids.
Writes civil_<id>_{m,f}.mmm/.mmb/.blend."""
import math
import os
import sys
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

from mm_garment import (FINE, Cut, Garment, Hole, Mesh, across, body_radius, decimated, fitted, hemmed, keep_above, keep_below,
                        merge, panel, smooth_open)
from set_kit import Limb, Trunk, box, buckle, fan, loft, reduced, refined, unit

__all__ = ["Civil", "Cut", "Surface", "FITS", "Limb", "Trunk", "Hole", "across", "fitted", "keep_above", "keep_below", "merge",
           "panel", "box", "buckle", "loft", "fan", "refined", "unit", "Mesh", "np", "math", "run", "pick", "both",
           "body_radius", "UP", "OUT", "FRONT", "tube", "ribbon", "grid_mesh", "cylinder", "disc_studs", "revolve", "TORSO", "ARMS"]

UP, OUT, FRONT = np.array([0.0, 1.0, 0.0]), np.array([1.0, 0.0, 0.0]), np.array([0.0, 0.0, 1.0])
LOD_BUDGETS = (8000, 2400, 500)
LONG_BUDGET = 12000
LONG_PIECES = ("coat_long", "coat_frock", "coat_patched", "coat_uniform", "coat_lab", "robe_cleric", "cloak_travel", "skirt_long",
               "skirt_layered")
LOD_INFLATE = (0.0, 0.0022, 0.006)
INNER_INFLATE = (0.0, 0.0015, 0.0055)
OUTER_INFLATE = (0.0, 0.0050, 0.018)
OUTER_PIECES = ("jacket", "coat", "robe")
TORSO = ("pelvis", "spine", "chest", "neck", "shoulder")
ARMS = ("upperarm", "forearm", "hand")
BONE_PAIRS = ("shoulder", "upperarm", "forearm", "hand", "thigh", "shin", "foot")

FITS = {
    "m": SimpleNamespace(waist=1.03, neck=Hole((0.0, 0.062), (0.080, 0.078), 1.500, 0.34), open_neck=Hole((0.0, 0.070), (0.084, 0.088), 1.495, 0.55),
                         shoulder=1.455, chest=1.33, armpit=1.29, female=False),
    "f": SimpleNamespace(waist=1.07, neck=Hole((0.0, 0.066), (0.070, 0.074), 1.515, 0.45), open_neck=Hole((0.0, 0.076), (0.074, 0.086), 1.512, 0.65),
                         shoulder=1.470, chest=1.35, armpit=1.30, female=True),
}


def pick(lod, near, middle, far):
    return (near, middle, far)[lod]


def both(half):
    return merge(half, half.mirrored())


def grid_mesh(grid, outward, thickness=0.006, rimless=False):
    g = np.asarray(grid, float)
    if not rimless:
        return panel(g, thickness, outward)
    rows, cols = g.shape[0] - 1, g.shape[1] - 1
    return panel(g, thickness, outward, open_rows=([False] * cols, [False] * cols), open_cols=([False] * rows, [False] * rows))


def about(centre):
    """Outward direction from a point."""
    return lambda p: p - np.asarray(centre, float)


def radial(centre_z):
    """Outward direction from the upright axis through (0, centre_z)."""
    return lambda p: np.stack([p[:, 0], np.zeros(len(p)), p[:, 2] - centre_z], axis=1)


def tube(path, radius, sides=6, closed=False, caps=True):
    """A round (or flat, radius=(a, b)) tube along a path."""
    path = np.asarray(path, float)
    a, b = radius if isinstance(radius, tuple) else (radius, radius)
    n = len(path)
    rings = []
    previous = None
    for i in range(n):
        ahead = path[(i + 1) % n] - path[(i - 1) % n] if closed else path[min(i + 1, n - 1)] - path[max(i - 1, 0)]
        ahead = unit(ahead)
        helper = previous if previous is not None else (UP if abs(ahead @ UP) < 0.9 else FRONT)
        side = unit(np.cross(helper, ahead))
        previous = unit(np.cross(ahead, side))
        t = np.arange(sides) * 2 * math.pi / sides
        rings.append(path[i] + np.outer(np.cos(t), side) * a + np.outer(np.sin(t), previous) * b)
    if closed:
        rings.append(rings[0])
    axis = lambda p: p - path[np.argmin(((p[:, None, :] - path[None]) ** 2).sum(axis=2), axis=1)]
    return loft(rings, axis, caps=(caps and not closed, caps and not closed))


def cylinder(centre, axis, radius, length, sides=8, bevel=0.0, caps=(True, True)):
    centre, axis = np.asarray(centre, float), unit(np.asarray(axis, float))
    side = unit(np.cross(axis, FRONT if abs(axis @ FRONT) < 0.9 else UP))
    other = np.cross(axis, side)
    t = np.arange(sides) * 2 * math.pi / sides
    circle = np.outer(np.cos(t), side) + np.outer(np.sin(t), other)
    stations = [(-0.5, 1.0 - bevel), (-0.5 + bevel * 0.5, 1.0), (0.5 - bevel * 0.5, 1.0), (0.5, 1.0 - bevel)] if bevel else [(-0.5, 1.0), (0.5, 1.0)]
    rings = [centre + axis * (s * length) + circle * radius * r for s, r in stations]
    return loft(rings, lambda p: p - (centre + np.outer((p - centre) @ axis, axis)), caps=caps)


def revolve(profile, centre_z, sides, centre_x=0.0, squash=None):
    """A surface of revolution round an upright axis. profile: [(rx, rz, y)] from the top centre over the outside down
    and, for a brim, back under it; a radius of zero closes the end. squash(angle, rx, rz, y) may reshape a ring."""
    angles = np.arange(sides) * 2 * math.pi / sides
    v, rings = [], []
    for rx, rz, y in profile:
        if rx <= 1e-6 and rz <= 1e-6:
            rings.append([len(v)])
            v.append((centre_x, y, centre_z))
            continue
        ring = []
        for a in angles:
            px, pz, py = centre_x + rx * math.sin(a), centre_z + rz * math.cos(a), y
            if squash:
                px, py, pz = squash(a, px, py, pz)
            ring.append(len(v))
            v.append((px, py, pz))
        rings.append(ring)
    f = []
    for low, high in zip(rings, rings[1:]):
        for k in range(sides):
            n = (k + 1) % sides
            if len(low) == 1:
                f.append((low[0], high[k], high[n]))
            elif len(high) == 1:
                f.append((low[k], high[0], low[n]))
            else:
                f += [(low[k], high[k], high[n]), (low[k], high[n], low[n])]
    shape = Mesh(v, f)
    corner = shape.v[shape.f]
    volume = np.einsum("ij,ij->i", corner[:, 0], np.cross(corner[:, 1], corner[:, 2])).sum()
    if volume < 0:
        shape.f = shape.f[:, ::-1]
    return shape


def ribbon(points, normals, width, thickness=0.004):
    """A strap: points along its middle with the surface normals under them."""
    points, normals = np.asarray(points, float), np.asarray(normals, float)
    rows = []
    for i in range(len(points)):
        ahead = points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]
        side = unit(np.cross(normals[i], ahead)) * width / 2
        rows.append([points[i] - side, points[i] + side])
    table = {tuple(np.round(p, 6)): n for row, n in zip(rows, normals) for p in row}
    out = lambda p: np.array([table[tuple(np.round(q, 6))] for q in p])
    return panel(rows, thickness, out)


def disc_studs(points, normals, radius=0.008, height=0.006, sides=6):
    """Buttons: small domed discs."""
    parts = []
    for p, n in zip(points, normals):
        p, n = np.asarray(p, float), unit(np.asarray(n, float))
        side = unit(np.cross(UP + 0.01 * FRONT, n))
        up = np.cross(n, side)
        ring = [p + radius * (math.cos(a) * side + math.sin(a) * up) for a in np.arange(sides) * 2 * math.pi / sides]
        parts.append(fan(ring, p + n * height, n))
    return merge(*parts)


class Surface:
    """Rays and nearest points against a mesh, to lay details on it."""

    def __init__(self, v, f):
        self.tree = BVHTree.FromPolygons([tuple(p) for p in v], [tuple(t) for t in f])
        self.normals = Mesh(v, f).normals()

    def cast(self, origin, direction, lift=0.0):
        hit = self.tree.ray_cast(Vector(origin), Vector(direction))
        if hit[0] is None:
            near = self.tree.find_nearest(Vector(origin) + Vector(direction))
            hit = (near[0], near[1])
        point, normal = np.array(hit[0]), np.array(hit[1])
        if normal @ np.asarray(direction) > 0:
            normal = -normal
        return point + normal * lift, normal

    def front(self, x, y, lift=0.0):
        return self.cast((x, y, 1.0), (0, 0, -1), lift)

    def back(self, x, y, lift=0.0):
        return self.cast((x, y, -1.0), (0, 0, 1), lift)

    def side(self, y, z, lift=0.0, sign=1.0):
        return self.cast((sign * 1.0, y, z), (-sign, 0, 0), lift)

    def nearest(self, guide, lift):
        near = self.tree.find_nearest(Vector(guide))
        point, normal = np.array(near[0]), np.array(near[1])
        if normal @ (np.asarray(guide, float) - point) < 0:
            normal = -normal
        return point + normal * lift, normal

    def path(self, guides, lift, steps=4, soften=3):
        """Guide points near the surface, refined and dropped onto it."""
        dense = np.array(refined(guides, steps))
        dropped = [self.nearest(g, lift) for g in dense]
        points = np.array([p for p, _ in dropped])
        normals = np.array([n for _, n in dropped])
        for k in range(3):
            points[:, k] = smooth_open(points[:, k], soften)
            normals[:, k] = smooth_open(normals[:, k], soften + 2)
        normals /= np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-9)
        return points, normals

    def patch(self, x, y, w, h, lift, rows=2, cols=3, back=False, thickness=0.006):
        """A sewn-on piece of cloth on the front (or back) of the surface."""
        cast = self.back if back else self.front
        grid = [[cast(x + s * w / 2, y - t * h / 2, lift)[0] for s in np.linspace(-1, 1, cols + 1)] for t in np.linspace(-1, 1, rows + 1)]
        sign = -1.0 if back else 1.0
        return panel(grid, thickness, lambda p: np.tile(sign * FRONT, (len(p), 1)))


class FullTrunk(Trunk):
    """A trunk that spans the largest section near each height, so stiff pieces never dip below the body."""

    def radius(self, y, angles):
        key = round(float(y), 4)
        if key not in self.measured:
            self.measured[key] = np.max([body_radius(self.ref, y + dy, self.bones, self.centre, FINE) for dy in self.heights], axis=0)
        return np.interp(np.abs(np.angle(np.exp(1j * np.asarray(angles, float)))), FINE, self.measured[key])


class Civil(Garment):
    def __init__(self, name, gender):
        super().__init__(name, gender, 3)
        self.fit = FITS[gender]
        self.female = gender == "f"
        self.cache = {}
        self.counter = 0
        for obj in list(bpy.data.collections["REFERENCE"].objects):
            bpy.data.objects.remove(obj)

    def cached(self, key, make):
        if key not in self.cache:
            self.cache[key] = make()
        return self.cache[key]

    def body(self, bones=TORSO):
        def make():
            ref = self.ref
            keep = np.isin(ref.base, bones)
            faces = ref.faces[keep[ref.faces].all(axis=1)]
            return Surface(ref.p, faces)
        return self.cached(("body",) + tuple(bones), make)

    def trunk(self, centre_y=1.0, bones=("pelvis", "spine", "chest", "thigh"), bridge=0.0):
        return self.cached(("trunk", centre_y, bones, bridge), lambda: Trunk(self.ref, centre_y, bones, bridge))

    def chest_trunk(self):
        return self.cached("chest_trunk", lambda: FullTrunk(self.ref, 1.25, ("pelvis", "spine", "chest", "shoulder"), 0.012))

    def limb(self, head, tail, sides):
        return self.cached(("limb", head, sides), lambda: Limb(self.ref, head, tail, sides))

    def arm(self, sides=14):
        return self.limb("upperarm_l", "forearm_l", sides)

    def fore(self, sides=14):
        return self.limb("forearm_l", "hand_l", sides)

    def thigh(self, sides=16):
        return self.limb("thigh_l", "shin_l", sides)

    def shin(self, sides=14):
        return self.limb("shin_l", "foot_l", sides)

    def part(self, lod, name, slot, shape, region, **binding):
        self.counter += 1
        return self.add(lod, f"{name}_{self.counter}", slot, shape, region, **binding)

    def soft(self, lod, slot, shape, region=("pelvis", "spine", "chest", "neck", "shoulder", "upperarm", "forearm"), **binding):
        self.part(lod, "soft", slot, shape, region, **binding)

    def stiff(self, lod, slot, shape, bone, region=None):
        """A part that follows one bone as a whole."""
        self.part(lod, "stiff", slot, shape, region or (bone.split("_l")[0].split("_r")[0],), anchor=bone, anchor_curve=[(0.0, 1.0), (2.5, 1.0)])

    def pair(self, lod, slot, half, bone, region=None):
        """A limb part modelled on the left and mirrored."""
        if bone in BONE_PAIRS:
            self.stiff(lod, slot, half, bone + "_l", region or (bone,))
            self.stiff(lod, slot, half.mirrored(), bone + "_r", region or (bone,))
        else:
            self.stiff(lod, slot, both(half), bone, region)

    def shell(self, key, rules, ease, smooth=30):
        return self.cached(("shell", key), lambda: fitted(self.ref, rules, ease, smooth=smooth))

    def shaped(self, shell, lod, targets, thickness=0.004):
        """The shell at this LOD's triangle target, pushed out a little when coarse, hemmed where it opens."""
        target = targets[lod]
        if shell.triangles() > target:
            shell = reduced(shell, target, False) if lod == 2 else decimated(shell, target / shell.triangles())
        push = (OUTER_INFLATE if self.name.split("_")[1] in OUTER_PIECES else INNER_INFLATE)[lod]
        if push:
            shell = Mesh(shell.v + shell.normals() * push, shell.f)
        return hemmed(shell, thickness) if lod < 2 else shell

    def drape(self, rows, nx, ny, slit=None, pleats=0.0, pleat_count=12, centre_y=1.0, hull_bones=("pelvis", "spine", "thigh", "shin"),
              hem=None):
        """Cloth hanging round the left half of hips and legs, as a grid. rows: [(y, a0, a1, ease)] from the top;
        the radius never narrows downwards. slit: (half width at the top, half width at the bottom) of the opening at
        the back middle (only where a1 reaches round the back)."""
        trunk = self.trunk(centre_y)
        centre = trunk.centre
        keys = np.asarray(rows, float)
        depth = np.linspace(0.0, 1.0, ny + 1)
        at = np.linspace(0.0, 1.0, len(keys))
        samples = np.array([[np.interp(t, at, keys[:, k]) for k in range(4)] for t in depth])
        widest = np.zeros(len(FINE))
        grid = []
        for k, (y, a0, a1, ease) in enumerate(samples):
            here = body_radius(self.ref, max(y, 0.3), hull_bones, centre, FINE)
            widest = np.maximum(widest, smooth_open(here, 6))
            end = a1
            if slit and a1 > math.pi - 0.02:
                half = slit[0] + (slit[1] - slit[0]) * min(1.0, depth[k] * 4.0)
                r_back = widest[-1] + ease
                end = math.pi - math.asin(min(0.9, half / r_back))
            angles = np.linspace(a0, end, nx + 1)
            r = np.interp(angles, FINE, widest) + ease
            if pleats:
                fold = np.cos(angles * pleat_count)
                fold[0], fold[-1] = 1.0, 1.0
                r = r + pleats * depth[k] ** 0.8 * fold
            yy = np.full(nx + 1, y)
            if hem is not None:
                yy = yy + depth[k] ** 2 * np.array([hem(float(a)) for a in angles])
            x = r * np.sin(angles)
            x[angles <= 1e-4] = 0.0
            grid.append(np.stack([x, yy, centre[1] + r * np.cos(angles)], axis=1))
        return np.array(grid), trunk.outward

    def hang(self, lod, slot, grid, outward, top, hem, thickness=0.006, mirrored=True):
        """Binds a draped grid: the thighs, and the pelvis growing downwards."""
        shape = grid_mesh(grid, outward, thickness, rimless=lod == 2)
        middle = min(0.8, (top + hem) / 2)
        self.part(lod, "drape", slot, both(shape) if mirrored else shape, ("pelvis", "spine", "thigh"), region_y=(0.56, top + 0.15),
                  anchor="pelvis", anchor_curve=[(top, 0.0), (middle, 0.34), (hem, 0.58)])

    def band_on(self, lod, slot, grid, outward, edge, width, mirrored=True, lift=0.004, top=1.0, hem=0.3):
        """A trim band along one border of a draped grid, bound like it."""
        g = np.asarray(grid, float)
        if edge in ("first", "last"):
            g = np.transpose(g, (1, 0, 2))
        if edge in ("bottom", "last"):
            g = g[::-1]
        step = g[1] - g[0]
        inner = g[0] + step * np.minimum(width / np.maximum(np.linalg.norm(step, axis=1, keepdims=True), 1e-9), 1.0)
        push = np.stack([outward(row) for row in (g[0], inner)])
        push /= np.maximum(np.linalg.norm(push, axis=2, keepdims=True), 1e-9)
        strip = panel(np.stack([g[0] - step * 0.004, inner]) + push * lift, 0.003, outward)
        self.hang_mesh(lod, slot, both(strip) if mirrored else strip, top, hem)

    def hang_mesh(self, lod, slot, shape, top, hem):
        middle = min(0.8, (top + hem) / 2)
        self.part(lod, "hem", slot, shape, ("pelvis", "spine", "thigh"), region_y=(0.56, top + 0.15), anchor="pelvis",
                  anchor_curve=[(top, 0.0), (middle, 0.34), (hem, 0.58)])

    def head_shape(self):
        """The head at hat height: top, centre depth and half axes of the skull."""
        def make():
            p = self.ref.p[self.ref.base == "head"]
            top = p[:, 1].max()
            near = p[(p[:, 1] > top - 0.085) & (p[:, 1] < top - 0.05)]
            z0, z1 = near[:, 2].min(), near[:, 2].max()
            return SimpleNamespace(top=top, z=(z0 + z1) / 2, rx=np.abs(near[:, 0]).max(), rz=(z1 - z0) / 2, brow=top - 0.075)
        return self.cached("head", make)

    def keep_budgets(self, budget):
        """Collapses the largest parts of a level until it fits its triangle budget."""
        for lod, limit in enumerate(budget):
            objects = [o for o in bpy.data.collections[f"LOD{lod}"].objects if o.type == "MESH"]
            for _ in range(8):
                sizes = {o: evaluated_triangles(o) for o in objects}
                excess = sum(sizes.values()) - limit
                if excess <= 0:
                    break
                large = sorted(objects, key=lambda o: -sizes[o])
                large = [o for o in large if sizes[o] > (60 if lod < 2 else 20)][:max(3, len(objects) // 3)]
                total = sum(sizes[o] for o in large)
                if not large or total == 0:
                    break
                ratio = max(0.45, 1.0 - (excess * 1.04) / total)
                for o in large:
                    modifier = o.modifiers.new(f"budget{len(o.modifiers)}", "DECIMATE")
                    modifier.ratio = ratio
                    modifier.use_collapse_triangulate = True


def evaluated_triangles(obj):
    evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = evaluated.to_mesh()
    mesh.calc_loop_triangles()
    count = len(mesh.loop_triangles)
    evaluated.to_mesh_clear()
    return count


def budgets(name):
    long = LONG_BUDGET if name in LONG_PIECES else LOD_BUDGETS[0]
    return (long, LOD_BUDGETS[1], LOD_BUDGETS[2])


def run(pieces):
    """pieces: {id: make(garment, lod)}; MM_PIECES=a,b picks some."""
    wanted = [p for p in os.environ.get("MM_PIECES", "").split(",") if p] or list(pieces)
    genders = os.environ.get("MM_GENDERS", "mf")
    summary = []
    for name in wanted:
        if name not in pieces:
            continue
        for gender in genders:
            g = Civil(f"civil_{name}_{gender}", gender)
            for lod in range(3):
                pieces[name](g, lod)
            g.keep_budgets(budgets(name))
            summary.append((g.name, g.export()))
    for name, counts in summary:
        print(f"TRIS {name} {counts}")
