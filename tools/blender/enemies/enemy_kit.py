"""Hand-modelling kit for skinned enemy models: pieces are placed on a real bind-pose body (mm_charview --body-obj),
skinned to the humanoid rig, reduced to three LODs, baked into the faction atlas and written as .glb.

Engine metres, +Y up, +Z forward, +X = the character's left. Angles run from the front (+Z) towards +X.
"""
import json
import math
import os
import struct
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import mm_kit as mk  # noqa: E402
from mm_curved import curved_bmesh  # noqa: E402
from mm_detail import SHELL_FACTOR, near, round_segments  # noqa: E402

from enemy_materials import MATERIALS, build_material  # noqa: E402

PARENTS = {
    "pelvis": None, "spine": "pelvis", "chest": "spine", "neck": "chest", "head": "neck",
    "shoulder_l": "chest", "upperarm_l": "shoulder_l", "forearm_l": "upperarm_l", "hand_l": "forearm_l",
    "thigh_l": "pelvis", "shin_l": "thigh_l", "foot_l": "shin_l",
    "shoulder_r": "chest", "upperarm_r": "shoulder_r", "forearm_r": "upperarm_r", "hand_r": "forearm_r",
    "thigh_r": "pelvis", "shin_r": "thigh_r", "foot_r": "shin_r",
}
BONES = list(PARENTS)
COAT_BONES = {"coat_front": (0.0, 0.12), "coat_back": (0.0, -0.13), "coat_l": (0.14, 0.0), "coat_r": (-0.14, 0.0)}
ATLAS_TILES = 2
LODS = 3
NEAR_DETAIL = 5
CLOTH = 0.012
DRAPE_CLEARANCE = 0.5
SHARP_DEGREES = 38.0
BAKE_MARGIN = 6
PATCH_GAP = 2.0
PATCH_BEND = 70.0
OPEN_VIEW = 0.25
HIDDEN_SCALE = 0.25
HEAD_SCALE = 1.35
FAR = 2.0


def mirrored(name):
    if name.endswith("_l"):
        return name[:-2] + "_r"
    if name.endswith("_r"):
        return name[:-2] + "_l"
    return name


def smooth(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3 - 2 * t)


class Figure:
    def __init__(self, name, body_obj, shape=None):
        self.name = name
        self.load(body_obj)
        self.reshape(shape or {})
        self.parents = dict(PARENTS)
        self.pieces = []
        self.far = set()
        for bone, (x, z) in COAT_BONES.items():
            self.joint(bone, "pelvis", self.joints["pelvis"] + Vector((x, -0.02, z)))

    def load(self, path):
        verts, uvs, faces = [], [], []
        for line in open(path):
            parts = line.split()
            if not parts:
                continue
            if parts[0] == "v":
                verts.append([float(x) for x in parts[1:4]])
            elif parts[0] == "vt":
                uvs.append([float(x) for x in parts[1:3]])
            elif parts[0] == "f":
                faces.append([int(p.split("/")[0]) - 1 for p in parts[1:4]])
        self.v, self.uv, self.f = np.array(verts), np.array(uvs), np.array(faces)
        raw = np.loadtxt(path + ".weights")
        self.w = np.zeros((len(self.v), len(BONES)))
        for k in range(4):
            np.add.at(self.w, (np.arange(len(self.v)), raw[:, 2 * k].astype(int)), raw[:, 2 * k + 1])
        self.w /= np.maximum(self.w.sum(axis=1, keepdims=True), 1e-6)
        self.joints, self.rot = {}, {}
        for line in open(path + ".bones"):
            p = line.split()
            self.joints[p[0]] = Vector([float(x) for x in p[2:5]])
        for line in open(path + ".frames"):
            p = line.split()
            values = [float(x) for x in p[-12:]]
            self.rot[p[0]] = Matrix([values[0:3], values[4:7], values[8:11]])

    def reshape(self, shape):
        """Scales each bone's flesh in its own frame (girth x, length y, girth z); children follow their joints."""
        old, new, moved = dict(self.joints), {}, np.zeros_like(self.v)
        for i, bone in enumerate(BONES):
            spec = shape.get(bone, (1, 1, 1))
            shift = Vector(shape.get(bone + ".shift", (0, 0, 0)))
            parent = PARENTS[bone]
            if parent:
                carried = self.scaling(parent, shape.get(parent, (1, 1, 1))) @ (old[bone] - old[parent])
                new[bone] = new[parent] + carried + shift
            else:
                new[bone] = old[bone] + shift
            m = np.array(self.scaling(bone, spec))
            moved += self.w[:, i:i + 1] * (np.array(new[bone]) + (self.v - np.array(old[bone])) @ m.T)
        self.v, self.joints = moved, new
        lowest = self.v[:, 1].min()
        self.v[:, 1] -= lowest
        for j in self.joints.values():
            j.y -= lowest
        self.refresh()

    def scaling(self, bone, s):
        r = self.rot[bone]
        return r @ Matrix.Diagonal(s) @ r.transposed()

    def refresh(self):
        points = [Vector(p) for p in self.v]
        self.bvh = BVHTree.FromPolygons(points, self.f.tolist())
        arm = sum(self.w[:, BONES.index(b)] for b in BONES if b.startswith(("upperarm", "forearm", "hand")))
        self.core = BVHTree.FromPolygons(points, self.f[(arm[self.f] < 0.5).all(axis=1)].tolist())
        self.worn = None
        self.worn_points, self.worn_faces = [], []
        self.kd = KDTree(len(self.v))
        for i, p in enumerate(self.v):
            self.kd.insert(Vector(p), i)
        self.kd.balance()
        a, b, c = (self.v[self.f[:, k]] for k in range(3))
        n = np.zeros_like(self.v)
        for k in range(3):
            np.add.at(n, self.f[:, k], np.cross(b - a, c - a))
        # vertices split at UV seams share a normal, otherwise offset shells tear open there
        keys = {}
        owner = np.array([keys.setdefault(tuple(np.round(p, 5)), i) for i, p in enumerate(self.v)])
        summed = np.zeros_like(n)
        np.add.at(summed, owner, n)
        n = summed[owner]
        self.n = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)

    def joint(self, name, parent, position):
        """An extra bone (tail, sack, coat tails): bind orientation of its parent; what a hand lets hang or holds upright binds upright."""
        self.parents[name] = parent
        self.joints[name] = Vector(position)
        self.rot[name] = Matrix.Identity(3) if name.startswith(("dangle_hand", "hold_hand")) else self.rot[parent].copy()

    # ---- surface queries -------------------------------------------------------------------------------------------

    def limb(self, bone, child=None):
        ends = {"hand_l": 0.17, "hand_r": 0.17, "head": -0.2}
        a = self.joints[bone]
        if child:
            return a, self.joints[child]
        axis = self.rot[bone] @ Vector((0, -1, 0))
        return a, a + axis * ends.get(bone, 0.2)

    def torso(self):
        z = 0.5 * (self.joints["spine"].z + self.joints["neck"].z)
        return Vector((0, 0, z)), Vector((0, 1, z))

    def surface(self, axis, t, angle, lift=0.0):
        """Outermost body point around an axis (metres along it for the torso axis, fraction for limbs)."""
        a, b = axis
        along = (b - a).normalized()
        front = (Vector((0, 0, 1)) - along * along.z).normalized()
        side = along.cross(front) if along.y > 0 else front.cross(along)
        side = side if side.x > 0 else -side
        direction = side * math.sin(angle) + front * math.cos(angle)
        centre = a + (b - a) * t
        hit, _, _, _ = self.core.ray_cast(centre + direction * FAR, -direction, FAR)
        base = hit if hit is not None else centre + direction * 0.05
        if self.worn:
            cloth, _, _, _ = self.worn.ray_cast(centre + direction * FAR, -direction, FAR)
            if cloth is not None and 0.0 < (cloth - base).dot(direction) < 0.09:
                base = cloth - direction * CLOTH
        return base + direction * lift, direction

    def wear(self, points, faces):
        """Later straps and plates lie on this garment (nominally CLOTH thick) instead of on the skin."""
        base = len(self.worn_points)
        self.worn_points += [Vector(p) for p in points]
        self.worn_faces += [[base + i for i in f] for f in faces]
        self.worn = BVHTree.FromPolygons(self.worn_points, self.worn_faces)

    def limb_surface(self, axis, t, angle, lift=0.0, reach=0.22):
        a, b = axis
        along = (b - a).normalized()
        front = (Vector((0, 0, 1)) - along * along.z).normalized()
        side = along.cross(front)
        outward = 1.0 if a.x >= 0 else -1.0
        side = side if side.x * outward > 0 else -side
        direction = side * math.sin(angle) + front * math.cos(angle)
        centre = a + (b - a) * t
        p, _, _, _ = self.bvh.ray_cast(centre, direction, reach)
        base = p if p is not None else centre + direction * 0.05
        if self.worn:
            cloth, _, _, _ = self.worn.ray_cast(centre, direction, reach)
            if cloth is not None and 0.0 < (cloth - base).dot(direction) < 0.06:
                base = cloth - direction * CLOTH
        return base + direction * lift, direction

    # ---- adding pieces ---------------------------------------------------------------------------------------------

    def soft_weights(self, points, neighbours=6):
        out = np.zeros((len(points), len(BONES)))
        for i, p in enumerate(points):
            total = 0.0
            for _, index, distance in self.kd.find_n(Vector(p), neighbours):
                k = 1.0 / (distance + 0.004)
                out[i] += self.w[index] * k
                total += k
            out[i] /= total
        return out

    def add(self, bm, material, bone=None, mirror=False, max_lod=2, weights=None, far=False):
        """bone: rigid on that bone; None: weights of the nearest body; weights: callable(point) -> {bone: w}.
        `far`: a plain stand-in that only the cheaper levels show."""
        if far:
            self.far.add(len(self.pieces))
        pieces = bm if isinstance(bm, list) else [bm]
        bm = mk.merge(pieces)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
        if material not in MATERIALS:
            raise SystemExit(f"unknown material {material}")
        points = np.array([v.co for v in bm.verts])
        bm.verts.index_update()
        faces = [[v.index for v in f.verts] for f in bm.faces]
        bm.free()
        if weights is not None:
            influence = [weights(Vector(p)) for p in points]
        elif bone:
            influence = [{bone: 1.0}] * len(points)
        else:
            influence = self.influences(self.soft_weights(points))
        self.pieces.append((points, faces, material, influence, max_lod, None))
        if mirror:
            flipped = points * np.array([-1, 1, 1])
            other = [{mirrored(b): w for b, w in inf.items()} for inf in influence]
            self.pieces.append((flipped, [list(reversed(f)) for f in faces], material, other, max_lod, None))

    @staticmethod
    def influences(table):
        out = []
        for row in table:
            top = np.argsort(row)[-4:]
            out.append({BONES[k]: float(row[k]) for k in top if row[k] > 0.004})
        return out

    def body(self, keep, material="skin", lift=0.0, max_lod=2, warp=None, drape=0):
        """The body faces whose corners all pass keep(point, weights dict), pushed out along the smooth normal.
        `drape` relaxes the cloth that many times so it spans the hollows between the muscles instead of copying them."""
        names = {b: i for i, b in enumerate(BONES)}
        ok = np.array([bool(keep(p, lambda b, row=row: row[names[b]])) for p, row in zip(self.v, self.w)])
        chosen = self.f[ok[self.f].all(axis=1)]
        used = np.unique(chosen)
        index = {int(k): i for i, k in enumerate(used)}
        lifts = np.array([lift(self.v[k]) if callable(lift) else lift for k in used])
        points = self.v[used] + self.n[used] * lifts[:, None]
        if warp:
            points = np.array([warp(Vector(p), Vector(self.n[k])) for p, k in zip(points, used)])
        faces = [[index[int(k)] for k in f] for f in chosen]
        if drape:
            points = self.draped(points, faces, self.v[used], self.n[used], lifts, drape)
            self.wear(points, faces)
        uv = [[tuple(self.uv[int(k)]) for k in f] for f in chosen] if material == "skin" else None
        self.pieces.append((points, faces, material, self.influences(self.w[used]), max_lod, uv))

    @staticmethod
    def draped(points, faces, skin, normals, lifts, rounds):
        keys = {}
        owner = np.array([keys.setdefault(tuple(np.round(p, 5)), i) for i, p in enumerate(skin)])
        f = owner[np.array(faces)]
        edges = np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]])
        both = np.sort(edges, axis=1)
        _, inverse, counts = np.unique(both, axis=0, return_inverse=True, return_counts=True)
        rim = np.zeros(len(points), dtype=bool)
        rim[edges[counts[inverse.reshape(-1)] == 1].ravel()] = True
        for _ in range(rounds):
            total, degree = np.zeros_like(points), np.zeros(len(points))
            for a, b in (edges.T, edges.T[::-1]):
                np.add.at(total, a, points[b])
                np.add.at(degree, a, 1)
            mean = total / np.maximum(degree, 1)[:, None]
            moved = np.where((degree > 0)[:, None] & ~rim[:, None], mean, points)
            height = ((moved - skin) * normals).sum(axis=1)
            points = moved + normals * np.maximum(lifts * DRAPE_CLEARANCE - height, 0.0)[:, None]
        return points[owner]

    # ---- shapes ----------------------------------------------------------------------------------------------------

    def band(self, axis, t0, t1, material, lift=0.004, thickness=0.006, angles=(-math.pi, math.pi), nu=20, nv=2,
             bone=None, mirror=False, max_lod=2, torso=False, bulge=0.0, slope=0.0, weights=None):
        """A strap, belt, bracer or plate wrapped over the body between two positions of an axis."""
        query = self.surface if torso else self.limb_surface
        closed = abs(angles[1] - angles[0]) > 2 * math.pi - 1e-3

        def at(u, v):
            angle = angles[0] + (angles[1] - angles[0]) * (u % 1.0 if closed else u)
            t = t0 + (t1 - t0) * v + slope * math.sin(angle)
            return query(axis, t, angle, lift + bulge * math.sin(math.pi * v))

        self.add(mk.shell(at, nu, nv, thickness), material, bone, mirror, max_lod, weights)

    def skirt(self, material, top, hem, angles, nu=40, nv=7, lift=0.012, flare=0.10, folds=9, fold_depth=0.018,
              thickness=0.006, jag=None, max_lod=2, stiff=0.0, settled=False):
        """Cloth hanging from the waist to `hem` (height, or a function of the angle): over hips and thighs, with folds.
        `settled` lets it fall in the cloth solver instead of cutting the folds in; a surface(u, v) takes the place of the cut."""
        axis = self.torso()
        hem_at = hem if callable(hem) else (lambda a: hem)
        cache = {}
        finer = SHELL_FACTOR if near() else 1
        columns, rows = nu * finer, nv * finer

        def tatter(i):
            whole, part = divmod(i, finer)
            return jag(whole) if part == 0 else jag(whole) * (1 - part / finer) + jag(whole + 1) * part / finer

        def column(i):
            if i in cache:
                return cache[i]
            angle = angles[0] + (angles[1] - angles[0]) * i / columns
            low, reach, points = hem_at(angle) + (tatter(i) if jag else 0.0), 0.0, []
            for j in range(rows + 1):
                v = j / rows
                y = top + (low - top) * v
                hit, direction = self.surface(axis, y, angle, 0.0)
                centre = Vector((0, y, axis[0].z))
                radius = (hit - centre).length if y > self.joints["shin_l"].y - 0.12 else 0.0
                reach = max(reach, min(radius, 0.42) + lift)
                wave = 0.0 if settled else fold_depth * v * math.cos(folds * angle)
                points.append((centre + direction * (reach + flare * v ** 1.4 + wave), direction))
            cache[i] = points
            return points

        surface = lambda u, v: column(round(u * columns))[round(v * rows)]  # noqa: E731
        if callable(settled):
            surface, nu, nv = settled, max(3, round(nu * 1.5)), 20
        elif settled:
            from true_form import hung_between
            surface, nu, nv = hung_between([[p for p, _ in column(i)] for i in range(columns + 1)], 1.6 * fold_depth, Vector((0, (top + hem_at(angles[0])) / 2, axis[0].z)), nu, nv)
        self.add(mk.shell(surface, nu, nv, thickness), material,
                 weights=lambda p: self.coat_weights(p, top, stiff), max_lod=max_lod)

    def coat_weights(self, p, top, stiff=0.0):
        free = smooth(0.02, 0.3, top - p.y) * (1.0 - stiff)
        angle = math.atan2(p.x, p.z - self.joints["pelvis"].z)
        share = {"coat_front": max(0.0, math.cos(angle)) ** 2, "coat_back": max(0.0, -math.cos(angle)) ** 2,
                 "coat_l": max(0.0, math.sin(angle)) ** 2, "coat_r": max(0.0, -math.sin(angle)) ** 2}
        out = {b: w * free for b, w in share.items() if w * free > 0.004}
        out["pelvis"] = 1.0 - sum(out.values())
        return out


class Prop(Figure):
    """A rigid scene prop: the same pieces, materials, LODs and bakes without a body or skin."""

    def __init__(self, name):
        self.name = name
        self.pieces = []
        self.far = set()
        self.parents, self.joints, self.rot = {"root": None}, {"root": Vector()}, {"root": Matrix.Identity(3)}

    def put(self, bm, material, max_lod=2):
        self.add(bm, material, "root", max_lod=max_lod)


# ---- hard-surface helpers ----------------------------------------------------------------------------------------------


def on(point, normal, up=(0, 1, 0)):
    """Frame at a surface point: local +Z along the normal, +Y as close to `up` as possible."""
    z = Vector(normal).normalized()
    up = Vector(up)
    if abs(up.dot(z)) > 0.95:
        up = Vector((0, 0, 1))
    x = up.cross(z).normalized()
    y = z.cross(x)
    m = Matrix.Identity(4)
    for r in range(3):
        m[r][0], m[r][1], m[r][2], m[r][3] = x[r], y[r], z[r], point[r]
    return m


def dome(radius, height, segments=8, rings=3, matrix=None):
    profile = [(radius * math.cos(a), height * math.sin(a)) for a in [math.pi / 2 * k / rings for k in range(rings)]]
    return mk.lathe([(0, -0.001)] + profile + [(0, height)], segments, matrix, rounded=True)


def rivets(points, radius=0.006):
    return [dome(radius, radius * 0.7, 6, 2, on(p, n)) for p, n in points]


def ellipsoid(centre, radii, segments=14, rings=8, matrix=None):
    profile = [(math.sin(math.pi * k / rings), -math.cos(math.pi * k / rings)) for k in range(rings + 1)]
    profile[0], profile[-1] = (0, -1), (0, 1)
    bm = mk.lathe(profile, segments, Matrix.Diagonal((*radii, 1.0)))
    bm.transform(Matrix.Translation(centre))
    return mk.place(bm, matrix)


def tapered(path, radii, segments, squash=1.0):
    """A tube along `path` whose radius changes per point (tail, claw, horn, finger)."""
    segments = round_segments(segments, max(radii))
    bm = bmesh.new()
    pts = [Vector(p) for p in path]
    loops = []
    side = None
    for i, p in enumerate(pts):
        ahead = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        if side is None:
            side = ahead.cross(Vector((0, 1, 0)) if abs(ahead.y) < 0.9 else Vector((0, 0, 1)))
        side = (side - ahead * side.dot(ahead)).normalized()
        up = ahead.cross(side)
        loops.append([bm.verts.new(p + side * (radii[i] * math.cos(2 * math.pi * k / segments)) +
                                   up * (radii[i] * squash * math.sin(2 * math.pi * k / segments))) for k in range(segments)])
    for a, b in zip(loops, loops[1:]):
        for k in range(segments):
            n = (k + 1) % segments
            bm.faces.new((a[k], a[n], b[n], b[k]))
    bm.faces.new(list(reversed(loops[0])))
    bm.faces.new(loops[-1])
    if mk.signed_volume(bm) < 0:
        bmesh.ops.reverse_faces(bm, faces=list(bm.faces))
    return curved_bmesh(bm)


def loft(loops):
    """A closed body through equally sized vertex loops (shoes, skulls, sacks), capped at both ends."""
    bm = bmesh.new()
    rows = [[bm.verts.new(p) for p in loop] for loop in loops]
    for a, b in zip(rows, rows[1:]):
        for k in range(len(a)):
            n = (k + 1) % len(a)
            bm.faces.new((a[k], a[n], b[n], b[k]))
    bm.faces.new(list(reversed(rows[0])))
    bm.faces.new(rows[-1])
    if mk.signed_volume(bm) < 0:
        bmesh.ops.reverse_faces(bm, faces=list(bm.faces))
    return curved_bmesh(bm)


def oval(centre, width, up, down, segments=14, power=1.0, tilt=0.0):
    """A cross-section across +Z: half width, height above and below its centre; power < 1 gets boxier."""
    loop = []
    for k in range(segments):
        a = 2 * math.pi * k / segments
        c, s = math.cos(a), math.sin(a)
        x = width * math.copysign(abs(c) ** power, c)
        y = (up if s > 0 else down) * math.copysign(abs(s) ** power, s)
        loop.append(Vector(centre) + Vector((x, y * math.cos(tilt), y * math.sin(tilt))))
    return loop


def gear(radius, teeth, half_thickness, matrix, hole=0.35, depth=0.18):
    outline = []
    for k in range(teeth):
        for f, r in ((0.0, 1.0), (0.45, 1.0), (0.55, 1.0 - depth), (0.95, 1.0 - depth)):
            a = 2 * math.pi * (k + f) / teeth
            outline.append((radius * r * math.sin(a), radius * r * math.cos(a)))
    ring = [(radius * hole * math.sin(-2 * math.pi * k / 12), radius * hole * math.cos(-2 * math.pi * k / 12)) for k in range(12)]
    return mk.blade(outline, [ring], half_thickness, matrix @ Matrix.Rotation(-math.pi / 2, 4, "Y"))


def valve_wheel(radius, matrix, spokes=5, thick=0.011):
    rim = [(radius * math.cos(2 * math.pi * k / 18), radius * math.sin(2 * math.pi * k / 18), 0) for k in range(18)]
    parts = [mk.sweep(thick, rim, 6, matrix, closed=True), mk.tube(radius * 0.22, -thick, thick * 1.6, 10, 0.003, matrix)]
    for k in range(spokes):
        a = 2 * math.pi * k / spokes
        parts.append(mk.sweep(thick * 0.75, [(0, 0, 0), (radius * math.cos(a), radius * math.sin(a), 0)], 5, matrix))
    return parts


# ---- assembly, LODs, bake, export --------------------------------------------------------------------------------------


def assemble(fig, lod, stand_ins=True):
    verts, faces, mats, infl, uvs = [], [], [], [], []
    names = []
    for number, (points, piece_faces, material, influence, max_lod, uv) in enumerate(fig.pieces):
        if lod > max_lod or (number in fig.far and not stand_ins):
            continue
        if material not in names:
            names.append(material)
        base = len(verts)
        verts.extend(points.tolist())
        infl.extend(influence)
        for k, f in enumerate(piece_faces):
            faces.append([base + i for i in f])
            mats.append(names.index(material))
            uvs.append(uv[k] if uv else [(0.0, 0.0)] * len(f))
    mesh = bpy.data.meshes.new(f"{fig.name}@{lod}")
    mesh.from_pydata(verts, [], faces)
    for n in names:
        mesh.materials.append(build_material(n))
    mesh.polygons.foreach_set("material_index", mats)
    skin_uv = mesh.uv_layers.new(name="skin")
    skin_uv.data.foreach_set("uv", [c for face in uvs for corner in face for c in corner])
    mesh.uv_layers.new(name="atlas")
    mesh.shade_smooth()
    mesh.set_sharp_from_angle(angle=math.radians(SHARP_DEGREES))
    obj = bpy.data.objects.new(mesh.name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    for bone in fig.parents:
        obj.vertex_groups.new(name=bone)
    for i, inf in enumerate(infl):
        for bone, w in inf.items():
            obj.vertex_groups[bone].add([i], w, "REPLACE")
    return obj


def activate(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def twin_pieces(fig):
    """Index of every piece that is the mirror image of the one before it: both sides share one patch of the atlas."""
    return {i + 1 for i, (one, other) in enumerate(zip(fig.pieces, fig.pieces[1:]))
            if len(one[0]) == len(other[0]) and np.array_equal(other[0], one[0] * np.array([-1, 1, 1])) and np.abs(one[0][:, 0]).max() > 1e-6}


def openness(obj, chosen):
    """How far a face can look before it meets another surface, 0 (inside of a plate) to 1 (outer skin)."""
    mesh = obj.data
    tree = BVHTree.FromPolygons([v.co for v in mesh.vertices], [tuple(p.vertices) for p in mesh.polygons])
    out = np.ones(len(mesh.polygons))
    for i in chosen:
        polygon = mesh.polygons[i]
        normal = polygon.normal
        if normal.length < 0.5:
            continue
        side = normal.orthogonal().normalized()
        other = normal.cross(side)
        seen = 0.0
        for lean in (Vector(), side, -side, other, -other):
            hit = tree.ray_cast(polygon.center + normal * 0.0015, (normal + lean * 0.9).normalized(), OPEN_VIEW)
            seen += 1.0 if hit[0] is None else hit[3] / OPEN_VIEW
        out[i] = seen / 5
    return out


def corner_uv(mesh):
    uv = np.empty(len(mesh.loops) * 2)
    mesh.uv_layers["atlas"].data.foreach_get("uv", uv)
    return uv.reshape(-1, 2)


def patches(owner, vertex, uv):
    """Patch number of every polygon: polygons sharing a vertex at the same place of the atlas belong together."""
    _, spot = np.unique(np.column_stack([vertex, np.round(uv * 1e6)]).astype(np.int64), axis=0, return_inverse=True)
    spot = spot.reshape(-1)
    label = np.arange(owner.max() + 1)
    while True:
        lowest = np.full(spot.max() + 1, len(label))
        np.minimum.at(lowest, spot, label[owner])
        smaller = label.copy()
        np.minimum.at(smaller, owner, lowest[spot])
        smaller = smaller[smaller]
        if np.array_equal(smaller, label):
            return label
        label = smaller


def scale_islands(fig, obj, chosen):
    """Hidden faces get few texels, the head gets more than the rest."""
    mesh = obj.data
    count = len(mesh.polygons)
    seen, area, sides = openness(obj, chosen), np.empty(count), np.empty(count, dtype=np.int32)
    mesh.polygons.foreach_get("area", area)
    mesh.polygons.foreach_get("loop_total", sides)
    vertex = np.empty(len(mesh.loops), dtype=np.int32)
    mesh.loops.foreach_get("vertex_index", vertex)
    owner, uv = np.repeat(np.arange(count), sides), corner_uv(mesh)
    patch = patches(owner, vertex, uv)
    view = np.bincount(patch, area * seen, count) / np.maximum(np.bincount(patch, area, count), 1e-12)
    scale = np.array([HIDDEN_SCALE + (1 - HIDDEN_SCALE) * smooth(0.10, 0.50, v) for v in view])[patch]
    on_head = np.concatenate([np.full(len(faces), influence[0].get("head", 0.0) > 0.5) for _, faces, _, influence, _, _ in fig.pieces])
    scale[on_head] *= HEAD_SCALE
    mesh.uv_layers["atlas"].data.foreach_set("uv", (uv * scale[owner][:, None]).ravel())


def unwrap(fig, obj, tile, tile_pixels):
    """One patch per outer surface, sized by what can be seen of it; mirrored pieces lie on the same patch."""
    twins, chosen, copies, stand_ins, at = twin_pieces(fig), [], [], [], 0
    for i, piece in enumerate(fig.pieces):
        count = len(piece[1])
        if i in fig.far:
            stand_ins.append((at, count))
        elif i in twins:
            copies.append((at, count))
        else:
            chosen.extend(range(at, at + count))
        at += count
    activate(obj)
    mesh = obj.data
    mesh.uv_layers.active = mesh.uv_layers["atlas"]
    pick = np.zeros(len(mesh.polygons), dtype=bool)
    pick[chosen] = True

    def select():
        mesh.vertices.foreach_set("select", np.zeros(len(mesh.vertices), dtype=bool))
        mesh.edges.foreach_set("select", np.zeros(len(mesh.edges), dtype=bool))
        mesh.polygons.foreach_set("select", pick)
        mesh.update()
        bpy.context.scene.tool_settings.use_uv_select_sync = False
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_mode(type="FACE")

    select()
    bpy.ops.uv.smart_project(angle_limit=math.radians(PATCH_BEND), island_margin=0.0, area_weight=0.2, correct_aspect=False, scale_to_bounds=False)
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode="OBJECT")
    scale_islands(fig, obj, chosen)
    select()
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, scale=True, rotate_method="CARDINAL", margin_method="ADD", margin=PATCH_GAP / tile_pixels, shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    size = 1.0 / ATLAS_TILES
    ox, oy = (tile % ATLAS_TILES) * size, (tile // ATLAS_TILES) * size
    layer = mesh.uv_layers["atlas"].data
    uv = corner_uv(mesh) * (size * 0.996) + np.array([ox + size * 0.002, oy + size * 0.002])
    for start, count in copies:
        for i in range(start, start + count):
            theirs, ours = mesh.polygons[i - count].loop_indices, mesh.polygons[i].loop_indices
            uv[list(ours)] = uv[list(reversed(theirs))]
    for start, count in stand_ins:
        borrow_patch(mesh, uv, pick, start, count)
    layer.foreach_set("uv", uv.ravel())
    print(f"atlas: {atlas_use(uv, mesh, pick):.0%} of the tile used")


def borrow_patch(mesh, uv, pick, start, count):
    """Lays the faces of a stand-in small onto the largest painted face of the same material: nothing is baked for them."""
    material = mesh.polygons[start].material_index

    def spread(polygon):
        ring = uv[list(polygon.loop_indices)]
        after = np.roll(ring, -1, axis=0)
        return abs((ring[:, 0] * after[:, 1] - ring[:, 1] * after[:, 0]).sum()) / 2

    largest = max((p for p in mesh.polygons if pick[p.index] and p.material_index == material), key=spread)
    centre, reach = uv[list(largest.loop_indices)].mean(axis=0), 0.2 * math.sqrt(spread(largest))
    faces = [mesh.polygons[i] for i in range(start, start + count)]
    points = np.array([mesh.vertices[v].co for f in faces for v in f.vertices])
    points = (points - points.mean(axis=0)) / np.abs(points - points.mean(axis=0)).max()
    flat = points @ np.array([[0.8, 0.1], [0.3, 0.7], [-0.5, 0.6]])
    uv[[loop for f in faces for loop in f.loop_indices]] = centre + flat * reach


def atlas_use(uv, mesh, pick):
    total = 0.0
    for polygon in mesh.polygons:
        if pick[polygon.index]:
            ring = uv[list(polygon.loop_indices)]
            after = np.roll(ring, -1, axis=0)
            total += abs((ring[:, 0] * after[:, 1] - ring[:, 1] * after[:, 0]).sum()) / 2
    return total * ATLAS_TILES ** 2


def reduced(source, fig, lod, target):
    """A cheaper level cut from LOD0: small pieces dropped by the author, the rest collapsed; UVs and weights stay."""
    obj = source.copy()
    obj.data = source.data.copy()
    obj.name = obj.data.name = f"{fig.name}@{lod}"
    bpy.context.scene.collection.objects.link(obj)
    keep = []
    for number, (_, piece_faces, _, _, max_lod, _) in enumerate(fig.pieces):
        keep.extend([max_lod >= lod and (lod > 0 or number not in fig.far)] * len(piece_faces))
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[f for f, k in zip(bm.faces, keep) if not k], context="FACES")
    bmesh.ops.triangulate(bm, faces=bm.faces)
    count = len(bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    activate(obj)
    if count > target:
        mod = obj.modifiers.new("cut", "DECIMATE")
        mod.ratio = target / count
        bpy.ops.object.modifier_apply(modifier=mod.name)
    return obj


BAKES = {"albedo": "EMIT", "orm": "EMIT", "emissive": "EMIT", "normal": "NORMAL"}


def bake(obj, tile, folder, prefix, tile_pixels, samples, kinds=tuple(BAKES)):
    """Bakes the authored materials into this enemy's quarter of the faction atlas; the other quarters are kept.
    Everything else is hidden: the cheaper levels lie on the same surface and would count as crevices everywhere."""
    for other in bpy.context.scene.objects:
        other.hide_render = other != obj
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    scene.cycles.use_denoising = False
    scene.render.bake.margin = BAKE_MARGIN
    scene.render.bake.use_clear = False
    activate(obj)
    size = tile_pixels * ATLAS_TILES
    for kind in kinds:
        bake_type = BAKES[kind]
        scene.cycles.samples = min(samples, 4) if kind == "emissive" else samples
        image = bpy.data.images.new(f"bake_{kind}", size, size, alpha=False, float_buffer=False, is_data=kind != "albedo" and kind != "emissive")
        for material in obj.data.materials:
            nodes = material.node_tree.nodes
            nodes["TARGET"].image = image
            nodes.active = nodes["TARGET"]
            links = material.node_tree.links
            if bake_type == "EMIT":
                links.new(nodes[f"OUT_{kind}"].outputs[0], nodes["EMIT"].inputs["Color"])
                links.new(nodes["EMIT"].outputs[0], nodes["SURFACE"].inputs["Surface"])
            else:
                links.new(nodes["BSDF"].outputs[0], nodes["SURFACE"].inputs["Surface"])
        bpy.ops.object.bake(type=bake_type, margin=BAKE_MARGIN)
        pixels = np.empty(size * size * 4, dtype=np.float32)
        image.pixels.foreach_get(pixels)
        store(np.clip(pixels.reshape(size, size, 4)[:, :, :3], 0, 1), tile, os.path.join(folder, f"{prefix}_{kind}.png"), tile_pixels, kind)
        bpy.data.images.remove(image)
    for other in bpy.context.scene.objects:
        other.hide_render = False


def store(pixels, tile, path, tile_pixels, kind):
    from PIL import Image
    size = tile_pixels * ATLAS_TILES
    fill = {"normal": (128, 128, 255), "orm": (255, 200, 0)}.get(kind, (0, 0, 0))
    atlas = Image.open(path).convert("RGB") if os.path.exists(path) else Image.new("RGB", (size, size), fill)
    atlas = np.array(atlas)
    # atlas rows run top-down like glTF's v, Blender's bottom-up
    data = (pixels[::-1] * 255.0 + 0.5).astype(np.uint8)
    x0, y1 = (tile % ATLAS_TILES) * tile_pixels, size - (tile // ATLAS_TILES) * tile_pixels
    region = (slice(y1 - tile_pixels, y1), slice(x0, x0 + tile_pixels))
    atlas[region] = data[region]
    Image.fromarray(atlas).save(path, optimize=True)


def mesh_arrays(obj, bones):
    mesh = obj.data
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    mesh.uv_layers.active = mesh.uv_layers["atlas"]
    mesh.calc_tangents(uvmap="atlas")
    n = len(mesh.loops)
    vi = np.empty(n, dtype=np.int32)
    mesh.loops.foreach_get("vertex_index", vi)
    co = np.empty(len(mesh.vertices) * 3)
    mesh.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    normal, tangent, sign, uv = np.empty(n * 3), np.empty(n * 3), np.empty(n), np.empty(n * 2)
    mesh.loops.foreach_get("normal", normal)
    mesh.loops.foreach_get("tangent", tangent)
    mesh.loops.foreach_get("bitangent_sign", sign)
    mesh.uv_layers["atlas"].data.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2).copy()
    uv[:, 1] = 1.0 - uv[:, 1]
    joints = np.zeros((len(mesh.vertices), 4), dtype=np.uint8)
    weights = np.zeros((len(mesh.vertices), 4), dtype=np.float32)
    order = {obj.vertex_groups[b].index: i for i, b in enumerate(bones)}
    for v in mesh.vertices:
        top = sorted(((g.weight, order[g.group]) for g in v.groups if g.weight > 1e-4), reverse=True)[:4] or [(1.0, 0)]
        total = sum(w for w, _ in top)
        for k, (w, b) in enumerate(top):
            joints[v.index, k], weights[v.index, k] = b, w / total
    corner = np.concatenate([co[vi], normal.reshape(-1, 3), tangent.reshape(-1, 3), sign[:, None], uv], axis=1).astype(np.float32)
    packed = np.round(np.concatenate([vi[:, None].astype(np.float64), corner], axis=1), 4)
    _, first, inverse = np.unique(packed, axis=0, return_index=True, return_inverse=True)
    c = corner[first]
    return {"POSITION": c[:, 0:3], "NORMAL": c[:, 3:6], "TANGENT": c[:, 6:10], "TEXCOORD_0": c[:, 10:12],
            "JOINTS_0": joints[vi[first]], "WEIGHTS_0": weights[vi[first]]}, inverse.reshape(-1).astype(np.uint32)


def write_glb(path, fig, lods, prefix):
    bones = list(fig.parents)
    rigid = isinstance(fig, Prop)
    blob, views, accessors = bytearray(), [], []

    def accessor(data, kind, component, bounds=False):
        while len(blob) % 4:
            blob.append(0)
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": data.nbytes})
        blob.extend(data.tobytes())
        entry = {"bufferView": len(views) - 1, "componentType": component, "count": len(data), "type": kind}
        if bounds:
            entry["min"], entry["max"] = data.min(axis=0).tolist(), data.max(axis=0).tolist()
        accessors.append(entry)
        return len(accessors) - 1

    kinds = {"POSITION": ("VEC3", 5126), "NORMAL": ("VEC3", 5126), "TANGENT": ("VEC4", 5126), "TEXCOORD_0": ("VEC2", 5126),
             "JOINTS_0": ("VEC4", 5121), "WEIGHTS_0": ("VEC4", 5126)}
    world = {b: Matrix.Translation(fig.joints[b]) @ fig.rot[b].to_4x4() for b in bones}
    nodes = []
    for b in bones:
        parent = fig.parents[b]
        local = world[parent].inverted() @ world[b] if parent else world[b]
        nodes.append({"name": b, "matrix": [local[r][c] for c in range(4) for r in range(4)]})
    for b in bones:
        children = [i for i, other in enumerate(bones) if fig.parents[other] == b]
        if children:
            nodes[bones.index(b)]["children"] = children
    inverse = np.array([[world[b].inverted()[r][c] for c in range(4) for r in range(4)] for b in bones], dtype=np.float32)
    skin = {"joints": list(range(len(bones))), "inverseBindMatrices": accessor(inverse, "MAT4", 5126), "skeleton": 0}
    meshes, roots, counts = [], [0], []
    for lod, obj in enumerate(lods):
        attributes, indices = mesh_arrays(obj, bones)
        primitive = {"attributes": {k: accessor(v, *kinds[k], bounds=k == "POSITION") for k, v in attributes.items() if not (rigid and k in ("JOINTS_0", "WEIGHTS_0"))},
                     "indices": accessor(indices, "SCALAR", 5125), "material": 0}
        meshes.append({"name": f"{fig.name}_LOD{lod}", "primitives": [primitive]})
        nodes.append({"name": f"LOD{lod}", "mesh": lod} if rigid else {"name": f"LOD{lod}", "mesh": lod, "skin": 0})
        roots.append(len(nodes) - 1)
        counts.append(len(indices) // 3)
    order = ["albedo", "normal", "orm", "emissive"]
    material = {"name": prefix, "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicRoughnessTexture": {"index": 2},
                                                        "metallicFactor": 1.0, "roughnessFactor": 1.0},
                "normalTexture": {"index": 1}, "occlusionTexture": {"index": 2}, "emissiveTexture": {"index": 3},
                "emissiveFactor": [1.0, 1.0, 1.0]}
    doc = {"asset": {"version": "2.0", "generator": "MMAIRPG enemy_kit"}, "scene": 0, "scenes": [{"nodes": roots}], "nodes": nodes,
           "meshes": meshes, "skins": [skin], "materials": [material],
           "textures": [{"source": i, "sampler": 0} for i in range(4)], "samplers": [{"magFilter": 9729, "minFilter": 9987}],
           "images": [{"uri": f"{prefix}_{k}.png"} for k in order], "accessors": accessors, "bufferViews": views,
           "buffers": [{"byteLength": len(blob)}]}
    if rigid:
        del doc["skins"]
    text = json.dumps(doc, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    blob.extend(b"\0" * (-len(blob) % 4))
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 28 + len(text) + len(blob)))
        f.write(struct.pack("<II", len(text), 0x4E4F534A) + text)
        f.write(struct.pack("<II", len(blob), 0x004E4942) + blob)
    print(f"{path}: {len(bones)} bones, triangles per LOD {counts}")


def preview(obj, path, height, yaws=(0, 35, 180), pixels=560):
    """Neutral studio turntable (Cycles, CPU) with the source materials."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = int(os.environ.get("MM_PREVIEW_SAMPLES", "24"))
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = int(pixels * 0.9), pixels
    scene.view_settings.view_transform = "Standard"
    world = scene.world or bpy.data.worlds.new("studio")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.053, 0.06, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 1.0
    for m in obj.data.materials:
        m.node_tree.links.new(m.node_tree.nodes["BSDF"].outputs[0], m.node_tree.nodes["SURFACE"].inputs["Surface"])
    rig = []
    for direction, energy, size, colour in (((2.2, 3.2, 3.0), 260, 1.6, (1, 0.93, 0.84)), ((-3, 1.8, 1.8), 90, 2.5, (0.75, 0.85, 1)),
                                            ((-1.2, 3.0, -3.2), 240, 1.2, (1, 0.9, 0.8))):
        light = bpy.data.lights.new("key", "AREA")
        light.energy, light.size, light.color = energy, size, colour
        lamp = bpy.data.objects.new("key", light)
        lamp.matrix_world = Matrix.Translation(direction) @ (Vector(direction) - Vector((0, height * 0.55, 0))).to_track_quat("Z", "Y").to_matrix().to_4x4()
        scene.collection.objects.link(lamp)
        rig.append(lamp)
    camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    camera.data.lens = 70
    scene.collection.objects.link(camera)
    scene.camera = camera
    for yaw in yaws:
        a = math.radians(yaw)
        target = Vector((0, height * 0.5, 0))
        eye = target + Vector((math.sin(a), 0.12, math.cos(a))) * height * 2.25
        z = (eye - target).normalized()
        x = Vector((0, 1, 0)).cross(z).normalized()
        y = z.cross(x)
        camera.matrix_world = Matrix(((x.x, y.x, z.x, eye.x), (x.y, y.y, z.y, eye.y), (x.z, y.z, z.z, eye.z), (0, 0, 0, 1)))
        scene.render.filepath = f"{path}_{yaw:03d}.png"
        bpy.ops.render.render(write_still=True)
    for thing in rig + [camera]:
        bpy.data.objects.remove(thing)


def finish(fig, tile, budgets, prefix="rustjack", tile_pixels=1024, folder_name="rustjack", kind="enemies"):
    """MM_PREVIEW=<dir>: only render the turntable. Otherwise bake, cut LODs and write .glb and .blend."""
    source = assemble(fig, 0, stand_ins=not os.environ.get("MM_PREVIEW"))
    height = max(v.co.y for v in source.data.vertices)
    print(f"{fig.name}: {sum(len(p.vertices) - 2 for p in source.data.polygons)} triangles, {height:.2f} m")
    if os.environ.get("MM_PREVIEW"):
        preview(source, os.path.join(os.environ["MM_PREVIEW"], fig.name), height, [int(y) for y in os.environ.get("MM_YAWS", "0,35,180").split(",")])
        return
    root = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
    folder = os.path.join(root, "assets", "models", kind, folder_name)
    os.makedirs(folder, exist_ok=True)
    unwrap(fig, source, tile, tile_pixels)
    budgets = (budgets[0] * NEAR_DETAIL, *budgets[1:])
    lods = [reduced(source, fig, lod, budgets[lod]) for lod in range(LODS)]
    bpy.data.objects.remove(source)
    bake(lods[0], tile, folder, prefix, tile_pixels, int(os.environ.get("MM_SAMPLES", "24")))
    write_glb(os.path.join(folder, fig.name + ".glb"), fig, lods, prefix)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(folder, fig.name + ".blend"), compress=True)


def body_path():
    """The body every enemy was modelled on; the heroes' one has moved on since and would change their build."""
    return os.environ.get("MM_REFERENCE_BODY", os.path.join(os.path.dirname(os.path.abspath(__file__)), "reference_body", "b0.obj"))
