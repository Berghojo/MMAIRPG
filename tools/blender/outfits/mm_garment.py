"""Garments modelled on the engine's reference body in bind pose: fitted shells lifted off the body surface between cut
planes, free-hanging panels lofted round slices of the body, both two-sided where they open. Writes the model (.mmm,
through mm_export), its binding to the body (.mmb: per vertex four body vertices with weights, the lift along their
normal, the remaining slide and a share of an anchor bone) and the .blend.

Reference bodies: mm_charview --archetype 0 --naked --body-obj build/outfit_reference/body_m.obj (archetype 4: body_f).
Run:  python -I tools/blender/outfits/<garment>.py [out_dir]"""
import math
import os
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))

import bpy
from mathutils.kdtree import KDTree

import mm_export
from mm_kit import arguments, material, new_scene
from mm_sculpt import Body, smoothstep

ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
MAGIC = b"MMGB"
VERSION = 1
SKIN_VERTICES = 4
MAX_LIFT = 0.03
BIND_SOFTNESS = 0.01
ROLLED_EDGE = 0.0012
SIDES = ("_l", "_r")
TORSO = ("pelvis", "spine", "chest", "neck", "shoulder")
ARM = ("upperarm", "forearm")
LEG = ("thigh", "shin")
MIRROR = np.array([-1.0, 1.0, 1.0])


def base_name(bone):
    return bone[:-2] if bone.endswith(SIDES) else bone


def bones_of(bases):
    found = []
    for b in bases:
        found += [b + "_l", b + "_r"] if b in ("shoulder", "upperarm", "forearm", "hand", "thigh", "shin", "foot") else [b]
    return found


def glb_reference_path(gender):
    return os.path.join(ROOT, "build", "outfit_reference_glb", f"body_{gender}.obj")


def reference_path(gender):
    folder = os.environ.get("MM_GARMENT_BODIES", os.path.join(ROOT, "build", "outfit_reference"))
    return os.path.join(folder, f"body_{gender}.obj")


class Reference:
    """The reference body: welded positions and normals, dominant bone per vertex, render vertex per welded one."""

    def __init__(self, path):
        self.path = path
        body = Body(path)
        self.p = body.rest
        self.n = body.normals()
        self.faces = body.faces
        self.render_count = len(body.welded)
        self.render_of = np.zeros(len(self.p), int)
        self.render_of[body.welded[::-1]] = np.arange(self.render_count)[::-1]
        self.bones = body.bones
        self.skin_index = body.bone_index
        self.skin_weight = body.bone_weight
        names = {index: name for name, (index, _) in body.bones.items()}
        self.bone_names = [names[i] for i in range(len(names))]
        dominant = body.bone_index[np.arange(len(self.p)), np.argmax(body.bone_weight, axis=1)]
        self.dominant = np.array([self.bone_names[d] for d in dominant])
        self.base = np.array([base_name(n) for n in self.dominant])
        self.left = np.where(np.char.endswith(self.dominant, "_r"), False,
                             np.where(np.char.endswith(self.dominant, "_l"), True, self.p[:, 0] >= 0))
        self.trees = {}
        self.edges = None

    def joint(self, name):
        return self.bones[name][1].copy()

    def bone_index(self, name):
        return self.bones[name][0]

    def slice(self, y, bases, left=None):
        """The body's cross-section at height y through edges touching the given bones, as (x, z) points."""
        if self.edges is None:
            f = self.faces
            self.edges = np.unique(np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), axis=1), axis=0)
        a, b = self.edges[:, 0], self.edges[:, 1]
        ya, yb = self.p[a, 1], self.p[b, 1]
        mask = ((ya - y) * (yb - y) <= 0) & (ya != yb) & (np.isin(self.base[a], bases) | np.isin(self.base[b], bases))
        if left is not None:
            mask &= self.left[a] == left
        a, b = a[mask], b[mask]
        t = (y - self.p[a, 1]) / (self.p[b, 1] - self.p[a, 1])
        points = self.p[a] + (self.p[b] - self.p[a]) * t[:, None]
        return points[:, [0, 2]]

    def tree(self, region, y_range):
        key = (region, y_range)
        if key not in self.trees:
            mask = np.isin(self.dominant, bones_of(region))
            if y_range:
                mask &= (self.p[:, 1] >= y_range[0]) & (self.p[:, 1] <= y_range[1])
            indices = np.nonzero(mask)[0]
            tree = KDTree(len(indices))
            for k, i in enumerate(indices):
                tree.insert(self.p[i], k)
            tree.balance()
            self.trees[key] = (tree, indices)
        return self.trees[key]


class Cut:
    """Keeps the side of a plane its normal points to; given for the left side (+X) and mirrored for the right."""

    def __init__(self, point, normal):
        self.point = np.asarray(point, float)
        normal = np.asarray(normal, float)
        self.normal = normal / np.linalg.norm(normal)

    def mirrored(self):
        return Cut(self.point * MIRROR, self.normal * MIRROR)

    def distance(self, p):
        return (p - self.point) @ self.normal

    def project(self, p):
        return p - self.normal * self.distance(p)


class Hole:
    """Keeps what lies outside an upright elliptic cylinder (radii in x and z round centre (x, z)) or below the plane
    y = top - tilt * (z - centre z): a neck or arm hole whose rim rises at the back."""

    def __init__(self, centre, radii, top, tilt=0.0):
        self.centre = np.asarray(centre, float)
        self.radii = np.asarray(radii, float)
        self.top = top
        self.tilt = tilt

    def mirrored(self):
        return Hole(self.centre * MIRROR[[0, 2]], self.radii, self.top, self.tilt)

    def parts(self, p):
        p = np.atleast_2d(p)
        rel = (p[:, [0, 2]] - self.centre) / self.radii
        r = np.linalg.norm(rel, axis=1)
        radial = (r - 1.0) * self.radii.min()
        below = self.top - self.tilt * (p[:, 2] - self.centre[1]) - p[:, 1]
        return rel, r, radial, below

    def distance(self, p):
        _, _, radial, below = self.parts(p)
        return np.maximum(radial, below)

    def project(self, p):
        rel, r, radial, below = self.parts(p)
        q = np.array(p, float)
        if radial[0] >= below[0]:
            q[[0, 2]] = self.centre + rel[0] / max(r[0], 1e-9) * self.radii
        else:
            q[1] = self.top - self.tilt * (q[2] - self.centre[1])
        return q


def keep_below(y, tilt=0.0):
    return Cut((0, y, 0), (0, -1, tilt))


def keep_above(y, tilt=0.0):
    return Cut((0, y, 0), (0, 1, tilt))


def across(ref, head, tail, t, towards_head=True):
    a, b = ref.joint(head), ref.joint(tail)
    axis = (b - a) / np.linalg.norm(b - a)
    return Cut(a + (b - a) * t, -axis if towards_head else axis)


class Mesh:
    def __init__(self, v, f):
        self.v = np.asarray(v, float).reshape(-1, 3)
        self.f = np.asarray(f, int).reshape(-1, 3)

    def normals(self):
        a, b, c = (self.v[self.f[:, k]] for k in range(3))
        face = np.cross(b - a, c - a)
        n = np.zeros_like(self.v)
        for k in range(3):
            np.add.at(n, self.f[:, k], face)
        return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)

    def boundary_edges(self):
        edges = np.concatenate([self.f[:, [0, 1]], self.f[:, [1, 2]], self.f[:, [2, 0]]])
        keys = np.sort(edges, axis=1)
        _, inverse, counts = np.unique(keys, axis=0, return_inverse=True, return_counts=True)
        return edges[counts[inverse.reshape(-1)] == 1]

    def mirrored(self):
        return Mesh(self.v * MIRROR, self.f[:, ::-1])

    def triangles(self):
        return len(self.f)


def merge(*meshes):
    v, f, offset = [], [], 0
    for m in meshes:
        v.append(m.v)
        f.append(m.f + offset)
        offset += len(m.v)
    return Mesh(np.concatenate(v), np.concatenate(f))


def symmetric(half):
    return merge(half, half.mirrored())


def vertex_neighbours(n, edges):
    i, j = edges[:, 0], edges[:, 1]
    count = np.bincount(np.concatenate([i, j]), minlength=n).astype(float)
    return i, j, count


def laplacian(p, i, j, count):
    total = np.zeros_like(p)
    np.add.at(total, i, p[j])
    np.add.at(total, j, p[i])
    return total / np.maximum(count, 1)[:, None]


def components(f, n):
    parent = np.arange(n)

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    for a, b, c in f:
        for u, w in ((a, b), (b, c)):
            ru, rw = find(u), find(w)
            if ru != rw:
                parent[ru] = rw
    return np.array([find(x) for x in range(n)])


def fitted(ref, rules, ease, smooth=40, hold=0.85, min_faces=40, snap=np.inf):
    """The body surface where every vertex lies inside the cuts of its bone (rules: {bone base name: [Cut]}; bones
    not listed are left out), lifted by ease(points, bases) along the normal, relaxed so it bridges the body's
    hollows but never comes closer than hold * ease, its openings laid onto their cut planes
    where those pass within `snap`."""
    count = len(ref.p)
    keep = np.zeros(count, bool)
    nearest = np.full(count, -1)
    planes = []
    for base, cuts in rules.items():
        for left in (True, False):
            chosen = np.nonzero((ref.base == base) & (ref.left == left))[0]
            if not len(chosen):
                continue
            sided = [c if left else c.mirrored() for c in cuts]
            if not sided:
                keep[chosen] = True
                continue
            d = np.stack([c.distance(ref.p[chosen]) for c in sided], axis=1)
            keep[chosen] = (d >= 0).all(axis=1)
            nearest[chosen] = np.where(np.abs(d).min(axis=1) <= snap, len(planes) + np.argmin(np.abs(d), axis=1), -1)
            planes += sided
    faces = ref.faces[keep[ref.faces].all(axis=1)]
    used = np.unique(faces)
    remap = np.full(count, -1)
    remap[used] = np.arange(len(used))
    f = remap[faces]
    label = components(f, len(used))
    sizes = np.bincount(label[f[:, 0]], minlength=len(used))
    f = f[sizes[label[f[:, 0]]] >= min_faces]
    used2 = np.unique(f)
    remap2 = np.full(len(used), -1)
    remap2[used2] = np.arange(len(used2))
    f = remap2[f]
    source = used[used2]
    base = ref.base[source]
    p0 = ref.p[source]
    n0 = ref.n[source]
    shell = Mesh(p0.copy(), f)
    boundary = shell.boundary_edges()
    rim = np.unique(boundary)
    rim_plane = nearest[source[rim]]
    lift = np.broadcast_to(np.asarray(ease(p0, base), float), (len(p0),)).copy()

    def lay_rim(p):
        for k, v in enumerate(rim):
            if rim_plane[k] >= 0:
                p[v] = planes[rim_plane[k]].project(p[v])

    lay_rim(shell.v)
    shell.v += n0 * lift[:, None]
    all_edges = np.unique(np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), axis=1), axis=0)
    inner = vertex_neighbours(len(p0), all_edges)
    outer = vertex_neighbours(len(p0), np.unique(np.sort(boundary, axis=1), axis=0))
    on_rim = np.zeros(len(p0), bool)
    on_rim[rim] = True
    for _ in range(smooth):
        average = laplacian(shell.v, *inner)
        rim_average = laplacian(shell.v, *outer)
        average[on_rim] = rim_average[on_rim]
        shell.v += (average - shell.v) * 0.5
        gap = ((shell.v - p0) * n0).sum(axis=1)
        shell.v += n0 * np.maximum(hold * lift - gap, 0.0)[:, None]
        lay_rim(shell.v)
    return shell


def hull(points):
    pts = sorted(set(map(tuple, np.round(points, 6))))
    if len(pts) < 3:
        return np.array(pts)

    def turn(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])

    lower, upper = [], []
    for p in pts:
        while len(lower) >= 2 and turn(lower[-2], lower[-1], p) <= 0:
            lower.pop()
        lower.append(p)
    for p in reversed(pts):
        while len(upper) >= 2 and turn(upper[-2], upper[-1], p) <= 0:
            upper.pop()
        upper.append(p)
    return np.array(lower[:-1] + upper[:-1])


def ray_radius(polygon, centre, angles):
    """Distance from centre (x, z) to the polygon along each angle (0: front +Z, pi/2: +X)."""
    a = polygon
    b = np.roll(polygon, -1, axis=0)
    out = np.zeros(len(angles))
    for k, angle in enumerate(angles):
        d = np.array([math.sin(angle), math.cos(angle)])
        e = b - a
        w = a - centre
        denom = d[0] * e[:, 1] - d[1] * e[:, 0]
        with np.errstate(divide="ignore", invalid="ignore"):
            t = (w[:, 0] * e[:, 1] - w[:, 1] * e[:, 0]) / denom
            s = (w[:, 0] * d[1] - w[:, 1] * d[0]) / denom
        hit = (np.abs(denom) > 1e-12) & (s >= -1e-9) & (s <= 1 + 1e-9) & (t > 0)
        out[k] = t[hit].max() if hit.any() else 0.0
    return out


def smooth_closed(values, passes):
    for _ in range(passes):
        values = 0.25 * np.roll(values, 1) + 0.5 * values + 0.25 * np.roll(values, -1)
    return values


def smooth_open(values, passes):
    for _ in range(passes):
        inner = 0.25 * values[:-2] + 0.5 * values[1:-1] + 0.25 * values[2:]
        values = np.concatenate([values[:1], inner, values[-1:]])
    return values


def body_radius(ref, y, bases, centre, angles, left=None):
    """Radius of the convex hull of the body's cross-section at height y (the given bones) round centre (x, z)."""
    points = ref.slice(y, bases, left)
    if len(points) < 3:
        return np.zeros(len(angles))
    return ray_radius(hull(points), np.asarray(centre, float), angles)


def ring_points(y, centre, angles, radius):
    return np.stack([centre[0] + radius * np.sin(angles), np.full(len(angles), y), centre[1] + radius * np.cos(angles)], axis=1)


def grid_normals(g):
    du = np.gradient(g, axis=1)
    dv = np.gradient(g, axis=0)
    n = np.cross(du, dv)
    return n / np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-12)


def panel(g, thickness, outward, open_rows=None, open_cols=None):
    """A two-sided cloth panel on the grid g[row][column] (rows down the garment): outer skin on the side outward(points)
    points to, lining `thickness` inside it, rims along the borders. open_rows / open_cols: per border (first, last) a
    mask over its segments where a rim closes the edge (default: everywhere)."""
    g = np.asarray(g, float)
    rows, cols, _ = g.shape
    n = grid_normals(g)
    if (n * (np.asarray(outward(g.reshape(-1, 3))).reshape(g.shape))).sum() < 0:
        n = -n
    inner = g - n * thickness
    v = np.concatenate([g.reshape(-1, 3), inner.reshape(-1, 3)])
    shift = rows * cols

    def at(j, i):
        return j * cols + i

    faces = []
    for j in range(rows - 1):
        for i in range(cols - 1):
            q = (at(j, i), at(j, i + 1), at(j + 1, i + 1), at(j + 1, i))
            faces += [(q[0], q[1], q[2]), (q[0], q[2], q[3])]
    outer = Mesh(v, faces)
    face_normal = np.cross(v[outer.f[:, 1]] - v[outer.f[:, 0]], v[outer.f[:, 2]] - v[outer.f[:, 0]])
    centre_normal = n.reshape(-1, 3)[outer.f[:, 0]]
    if (face_normal * centre_normal).sum() < 0:
        outer.f = outer.f[:, ::-1]
    f = [outer.f, outer.f[:, ::-1] + shift]
    rim = []
    borders = {
        "top": [(at(0, i), at(0, i + 1), at(1, i)) for i in range(cols - 1)],
        "bottom": [(at(rows - 1, i), at(rows - 1, i + 1), at(rows - 2, i)) for i in range(cols - 1)],
        "first": [(at(j, 0), at(j + 1, 0), at(j, 1)) for j in range(rows - 1)],
        "last": [(at(j, cols - 1), at(j + 1, cols - 1), at(j, cols - 2)) for j in range(rows - 1)],
    }
    masks = {"top": (open_rows or (None, None))[0], "bottom": (open_rows or (None, None))[1],
             "first": (open_cols or (None, None))[0], "last": (open_cols or (None, None))[1]}
    for border, segments in borders.items():
        mask = masks[border]
        for k, (a, b, inside) in enumerate(segments):
            if mask is not None and not mask[k]:
                continue
            quad = (a, b, b + shift, a + shift)
            normal = np.cross(v[quad[1]] - v[quad[0]], v[quad[3]] - v[quad[0]])
            middle = v[list(quad)].mean(axis=0)
            if normal @ (middle - v[inside]) < 0:
                quad = quad[::-1]
            rim += [(quad[0], quad[1], quad[2]), (quad[0], quad[2], quad[3])]
    if rim:
        f.append(np.array(rim))
    return Mesh(v, np.concatenate(f))


def edge_band(g, edge, width, lift, outward):
    """A strip `width` wide along one border of grid g (edge: "top", "bottom", "first", "last"), lifted off it."""
    g = np.asarray(g, float)
    if edge in ("first", "last"):
        g = np.transpose(g, (1, 0, 2))
    if edge in ("bottom", "last"):
        g = g[::-1]
    n = grid_normals(g)
    if (n * outward(g.reshape(-1, 3)).reshape(g.shape)).sum() < 0:
        n = -n
    rim, inner = g[0], g[1]
    step = np.linalg.norm(inner - rim, axis=1, keepdims=True)
    along = (inner - rim) / np.maximum(step, 1e-9)
    lifted = rim + n[0] * lift
    return np.stack([lifted - along * 0.001, lifted + along * width])


def hemmed(shell, thickness, band=1):
    """The shell with a rim round its openings and a lining `band` faces deep behind them, so the cloth shows
    thickness where it ends."""
    v, f = shell.v, shell.f
    n = shell.normals()
    boundary = shell.boundary_edges()
    if not len(boundary):
        return shell
    near = np.zeros(len(v), bool)
    near[boundary.ravel()] = True
    chosen = np.zeros(len(f), bool)
    for _ in range(band):
        chosen |= near[f].any(axis=1)
        near[f[chosen].ravel()] = True
    lined = np.unique(f[chosen])
    index = np.full(len(v), -1)
    index[lined] = len(v) + np.arange(len(lined))
    inner_v = v[lined] - n[lined] * thickness
    inner_f = index[f[chosen]][:, ::-1]
    rim = []
    for a, b in boundary:
        rim += [(b, a, index[a]), (b, index[a], index[b])]
    return Mesh(np.concatenate([v, inner_v]), np.concatenate([f, inner_f, np.array(rim)]))


def decimated(shell, ratio):
    """Blender's collapse decimation, openings kept in place, symmetric in X."""
    if ratio >= 1.0:
        return shell
    mesh = bpy.data.meshes.new("decimate")
    mesh.from_pydata(shell.v.tolist(), [], shell.f.tolist())
    obj = bpy.data.objects.new("decimate", mesh)
    bpy.context.scene.collection.objects.link(obj)
    rim = set(np.unique(shell.boundary_edges()).tolist())
    group = obj.vertex_groups.new(name="free")
    group.add([i for i in range(len(shell.v)) if i not in rim], 1.0, "REPLACE")
    modifier = obj.modifiers.new("decimate", "DECIMATE")
    modifier.ratio = ratio
    modifier.use_collapse_triangulate = True
    modifier.use_symmetry = True
    modifier.symmetry_axis = "X"
    modifier.vertex_group = "free"
    modifier.vertex_group_factor = 1000.0
    depsgraph = bpy.context.evaluated_depsgraph_get()
    evaluated = obj.evaluated_get(depsgraph)
    result = evaluated.to_mesh()
    result.calc_loop_triangles()
    v = np.array([vertex.co[:] for vertex in result.vertices])
    f = np.array([tri.vertices[:] for tri in result.loop_triangles])
    evaluated.to_mesh_clear()
    bpy.data.objects.remove(obj)
    bpy.data.meshes.remove(mesh)
    return Mesh(v, f)


class Garment:
    """One garment being modelled: LOD collections of objects, each with the bones it binds to."""

    def __init__(self, name, gender, lod_count, reference=None):
        self.name = name
        self.gender = gender
        self.ref = Reference(reference or reference_path(gender))
        self.lod_count = lod_count
        new_scene(lod_count)
        self.add_reference()

    def add_reference(self):
        mesh = bpy.data.meshes.new("reference_body")
        mesh.from_pydata(self.ref.p.tolist(), [], self.ref.faces.tolist())
        mesh.shade_smooth()
        obj = bpy.data.objects.new("reference_body", mesh)
        obj.data.materials.append(material("REFERENCE"))
        collection = bpy.data.collections.new("REFERENCE")
        bpy.context.scene.collection.children.link(collection)
        collection.objects.link(obj)

    def add(self, lod, name, slot, shape, region, region_y=None, anchor=None, anchor_curve=None):
        """region: bone base names the vertices bind to (nearest body vertices of those bones, within region_y);
        anchor: a bone that takes anchor_curve [(y, share)] of the skinning (coat skirts hanging from the pelvis)."""
        mesh = bpy.data.meshes.new(f"{name}@{lod}")
        mesh.from_pydata(shape.v.tolist(), [], shape.f.tolist())
        mesh.validate()
        mesh.shade_smooth()
        crease = math.radians(40.0)
        if hasattr(mesh, "set_sharp_from_angle"):
            mesh.set_sharp_from_angle(angle=crease)
        else:
            mesh.use_auto_smooth = True
            mesh.auto_smooth_angle = crease
        obj = bpy.data.objects.new(f"{name}@{lod}", mesh)
        obj.data.materials.append(material(slot))
        obj["mm_slot"] = slot
        if lod == 0:
            obj[mm_export.CURVED] = ROLLED_EDGE
        obj["mm_region"] = ",".join(region)
        if region_y:
            obj["mm_region_y"] = list(region_y)
        if anchor:
            obj["mm_anchor"] = anchor
            obj["mm_anchor_curve"] = [x for pair in anchor_curve for x in pair]
        bpy.data.collections[f"LOD{lod}"].objects.link(obj)
        return obj

    def bind(self, position, obj):
        region = tuple(obj["mm_region"].split(","))
        region_y = tuple(obj["mm_region_y"]) if "mm_region_y" in obj else None
        tree, indices = self.ref.tree(region, region_y)
        found = tree.find_n(position, SKIN_VERTICES)
        welded = [indices[k] for _, k, _ in found]
        weight = np.array([1.0 / (d + BIND_SOFTNESS) ** 2 for _, _, d in found])
        weight /= weight.sum()
        surface = (self.ref.p[welded] * weight[:, None]).sum(axis=0)
        normal = (self.ref.n[welded] * weight[:, None]).sum(axis=0)
        normal /= max(np.linalg.norm(normal), 1e-9)
        offset = np.asarray(position) - surface
        lift = float(np.clip(offset @ normal, -MAX_LIFT, MAX_LIFT))
        slide = offset - normal * lift
        anchor_bone, share = 255, 0
        if "mm_anchor" in obj:
            curve = np.array(obj["mm_anchor_curve"], float).reshape(-1, 2)
            order = np.argsort(curve[:, 0])
            share = int(round(255 * float(np.clip(np.interp(position[1], curve[order, 0], curve[order, 1]), 0, 1))))
            anchor_bone = self.ref.bone_index(obj["mm_anchor"])
        record = struct.pack("<4f", lift, *slide) + struct.pack("<BBH", anchor_bone, share, 0)
        for w, k in zip(weight, welded):
            record += struct.pack("<If", int(self.ref.render_of[k]), float(w))
        return record

    def owners(self, collections):
        depsgraph = bpy.context.evaluated_depsgraph_get()
        identity = np.eye(4)
        found = {}
        import mathutils
        for lod, collection in enumerate(collections):
            for obj in collection.all_objects:
                if obj.type != "MESH" or obj.hide_render:
                    continue
                for slot, tris in mm_export.triangles_by_slot(obj, depsgraph, mathutils.Matrix(identity.tolist())).items():
                    for corners in tris:
                        for p, *_ in corners:
                            found.setdefault((lod, slot, (round(p.x, 6), round(p.y, 6), round(p.z, 6))), obj)
        return found

    def export(self, out_dir=None, blend=True):
        out_dir = out_dir or (arguments()[0] if arguments() else os.path.join(ROOT, "assets", "models", "outfits"))
        os.makedirs(out_dir, exist_ok=True)
        stem = os.path.join(out_dir, self.name)
        collections = mm_export.lod_collections()
        parts, vents = mm_export.collect(collections)
        mm_export.write(stem + ".mmm", parts, vents, len(collections))
        owners = self.owners(collections)
        out = bytearray(MAGIC) + struct.pack("<4I", VERSION, self.ref.render_count, len(parts), len(collections))
        for part in parts:
            for lod in range(len(collections)):
                soup = part.lods.get(lod, mm_export.Soup())
                out += struct.pack("<I", len(soup.positions))
                for p in soup.positions:
                    out += self.bind(p, owners[(lod, part.slot, p)])
        with open(stem + ".mmb", "wb") as f:
            f.write(out)
        if blend:
            bpy.context.preferences.filepaths.save_version = 0
            bpy.ops.wm.save_as_mainfile(filepath=stem + ".blend", compress=True)
        counts = mm_export.triangle_counts(parts, len(collections))
        print(f"{stem}: {len(parts)} parts, triangles per LOD {counts}")
        return counts


GENDERS = ("m", "f")


def export_sculpt(stem, make):
    """Models the garment on both sculpt bodies (make(garment, "sculpt_<gender>", LODS)) and writes <stem>_{m,f}."""
    counts = {}
    for gender in GENDERS:
        g = Garment(f"{stem}_{gender}", gender, len(LODS))
        make(g, f"sculpt_{gender}", LODS)
        counts[gender] = g.export()
    return counts

def around(centre_z):
    """Outward direction from the vertical axis through (0, centre_z)."""
    return lambda p: np.stack([p[:, 0], np.zeros(len(p)), p[:, 2] - centre_z], axis=1)


SKIRT_BONES = ("pelvis", "spine", "thigh", "shin")
HANGING_BONES = ("pelvis", "spine", "thigh")
FINE = np.linspace(0.0, math.pi, 91)


def hip_centre(ref, y=1.0):
    """Centre (x, z) of the torso/hips cross-section at height y."""
    points = ref.slice(y, ("pelvis", "spine", "chest"))
    if len(points) == 0:
        points = ref.slice(1.0, ("pelvis", "spine", "chest"))
    return np.array([0.0, (points[:, 1].min() + points[:, 1].max()) / 2])


def hanging_radii(ref, centre, heights, ease, flare):
    """Hull radius of the hips and legs per height on FINE angles, never narrowing downwards, flaring to the last
    height (most at the sides and back)."""
    table = []
    previous = None
    for y in heights:
        r = body_radius(ref, y, SKIRT_BONES, centre, FINE) + ease
        if previous is not None:
            r = np.maximum(r, previous)
        previous = r
        table.append(r)
    table = np.array(table)
    depth = smoothstep(heights[0], heights[-1], heights) if len(heights) > 1 else np.zeros(1)
    side = np.sin(FINE) ** 2 + 0.6 * np.maximum(-np.cos(FINE), 0) ** 2
    table += flare * depth[:, None] ** 1.6 * (0.45 + 0.55 * side)[None, :]
    for k in range(len(table)):
        table[k] = smooth_open(table[k], 6)
    return table


def hanging(ref, top, hem, rows, cols, span, ease=0.022, flare=0.07, thickness=0.006, piping=(), piping_width=0.012,
            centre_y=1.0, pleats=0.0, pleat_freq=5.0, hem_curve=None):
    """Cloth hanging round the hips and legs on the left (x >= 0) from `top` down to `hem`: span(y) gives the angles
    round the hips it covers at height y (0 the front, pi the back); a span reaching 0 or pi meets its mirror image
    there. piping: borders ("top", "bottom", "first", "last") edged with a band. Returns (cloth, piping or None)."""
    centre = hip_centre(ref, centre_y)
    heights = np.linspace(top, hem, rows + 1)
    radii = hanging_radii(ref, centre, heights, ease, flare)
    grid, spans = [], []
    for row_idx, (y_base, radius) in enumerate(zip(heights, radii)):
        v = row_idx / max(rows, 1)
        a0, a1 = span(y_base)
        angles = np.linspace(a0, a1, cols + 1)
        r = np.interp(angles, FINE, radius)
        if pleats > 0.0 and rows > 4:
            edge_taper = np.sin(np.linspace(0.0, math.pi, cols + 1)) ** 0.65
            fold = pleats * (v ** 1.35) * edge_taper * np.sin(angles * pleat_freq + 0.4)
            r = r + fold
        if hem_curve is not None:
            y_col = np.array([top + (hem_curve(float(a)) - top) * v for a in angles])
        else:
            y_col = np.full(cols + 1, y_base)
        x = r * np.sin(angles)
        if a0 <= 0.0:
            x[0] = 0.0
        if a1 >= math.pi:
            x[-1] = 0.0
        grid.append(np.stack([x, y_col, centre[1] + r * np.cos(angles)], axis=1))
        spans.append((a0, a1))
    first = [max(spans[j][0], spans[j + 1][0]) > 0.0 for j in range(rows)]
    last = [min(spans[j][1], spans[j + 1][1]) < math.pi for j in range(rows)]
    outward = around(centre[1])
    cloth = panel(grid, thickness, outward, open_cols=(first, last))
    bands = [panel(edge_band(grid, edge, piping_width, thickness * 0.5, outward), 0.0022, outward) for edge in piping]
    return cloth, (merge(*bands) if bands else None)


def front_lapels(ref, top_y, waist_y, rows=8, cols=4, top_a0=0.14, top_a1=0.62, bot_a0=0.05, bot_a1=0.22,
                 ease=0.022, thickness=0.005, piping_width=0.010, centre_y=1.22):
    """Folded-back coat lapel panel on the left chest (x >= 0) with brass/accent trim along its outer edge."""
    centre = hip_centre(ref, centre_y)
    heights = np.linspace(top_y, waist_y, rows + 1)
    grid = []
    for row_idx, y in enumerate(heights):
        v = row_idx / max(rows, 1)
        base_r = body_radius(ref, y, ("pelvis", "spine", "chest"), centre, FINE)
        a0 = top_a0 + (bot_a0 - top_a0) * v
        a1 = top_a1 + (bot_a1 - top_a1) * (v ** 0.85)
        angles = np.linspace(a0, a1, cols + 1)
        u = np.linspace(0.0, 1.0, cols + 1)
        lift = ease + 0.006 * np.sin(u * math.pi) * (1.0 - 0.5 * v) + 0.004 * (u ** 1.5) * (1.0 - v)
        r = np.interp(angles, FINE, base_r) + lift
        grid.append(np.stack([r * np.sin(angles), np.full(cols + 1, y), centre[1] + r * np.cos(angles)], axis=1))
    outward = around(centre[1])
    lapel = panel(grid, thickness, outward)
    trim = panel(edge_band(grid, "last", piping_width, thickness * 0.55, outward), 0.002, outward)
    return lapel, trim


def belt_buckle(ref, y_mid, half_w=0.036, half_h=0.030, ease=0.032, centre_y=1.0):
    """Sculpted rectangular/beveled brass buckle plate at the front centre of the belt."""
    centre = hip_centre(ref, centre_y)
    front_r = float(body_radius(ref, y_mid, SKIRT_BONES, centre, np.array([0.0]))[0]) + ease
    angles = np.linspace(-half_w / max(front_r, 0.1), half_w / max(front_r, 0.1), 5)
    ys = np.linspace(y_mid + half_h, y_mid - half_h, 5)
    grid = []
    for j, y in enumerate(ys):
        v = abs(j - 2) / 2.0
        row = []
        for i, a in enumerate(angles):
            u = abs(i - 2) / 2.0
            dome = 0.006 * (1.0 - 0.5 * max(u, v))
            r = front_r + dome
            row.append([r * math.sin(a), y, centre[1] + r * math.cos(a)])
        grid.append(row)
    return panel(grid, 0.005, around(centre[1]))


def corset_panel(ref, top_y, bot_y, rows=12, cols=22, ease=0.008, plunge=0.075, waist_dip=0.035,
                 thickness=0.005, piping_width=0.011, centre_y=1.24):
    centre = hip_centre(ref, centre_y)
    angles = np.linspace(0.0, math.pi, cols + 1)
    grid = []
    for row_idx in range(rows + 1):
        v = row_idx / max(rows, 1)
        row = []
        for col_idx, a in enumerate(angles):
            front = max(0.0, math.cos(a))
            side = math.sin(a)
            cup_arch = 0.032 * math.exp(-((a - 0.42) / 0.28) ** 2)
            cleavage_dip = -plunge * math.exp(-(a / 0.22) ** 2)
            back_drop = -0.045 * max(0.0, -math.cos(a)) ** 1.4
            y_top = top_y + cup_arch + cleavage_dip + back_drop
            y_bot = bot_y - waist_dip * (front ** 2.0) + 0.015 * (side ** 2)
            y = y_top + (y_bot - y_top) * v
            base_r = float(body_radius(ref, y, ("pelvis", "spine", "chest"), centre, np.array([a]))[0])
            rib = 0.0032 * abs(math.sin(a * 6.0)) * math.sin(v * math.pi)
            r = base_r + ease + rib
            x = 0.0 if col_idx in (0, cols) else r * math.sin(a)
            row.append([x, y, centre[1] + r * math.cos(a)])
        grid.append(row)
    outward = around(centre[1])
    open_first = [False] * rows
    open_last = [False] * rows
    body_mesh = panel(grid, thickness, outward, open_cols=(open_first, open_last))
    top_trim = panel(edge_band(grid, "top", piping_width, thickness * 0.55, outward), 0.0024, outward)
    bot_trim = panel(edge_band(grid, "bottom", piping_width, thickness * 0.55, outward), 0.0024, outward)
    trims = [top_trim, bot_trim]
    if cols >= 8:
        for bone_col in (0, max(1, cols // 5), max(2, cols * 2 // 5)):
            if bone_col + 1 <= cols:
                rib_grid = []
                for row_idx in range(rows + 1):
                    p0 = np.asarray(grid[row_idx][bone_col], float)
                    p1 = np.asarray(grid[row_idx][min(bone_col + 1, cols)], float)
                    d = p1 - p0
                    dl = max(float(np.linalg.norm(d)), 1e-6)
                    w = min(piping_width * 0.65, dl * 0.65)
                    n0 = outward(p0[None])[0]
                    q0 = p0 + n0 * (thickness * 0.52)
                    q1 = p0 + d * (w / dl) + n0 * (thickness * 0.52)
                    rib_grid.append([q0, q1])
                trims.append(panel(rib_grid, 0.0022, outward))
    return body_mesh, merge(*trims)


def corset_straps(ref, top_y=1.36, neck_y=1.475, width=0.018, ease=0.012, thickness=0.0035, centre_y=1.35):
    centre = hip_centre(ref, centre_y)
    steps = 8
    grid = []
    for j in range(steps + 1):
        t = j / steps
        y = top_y + (neck_y - top_y) * t
        a_mid = 0.42 + 0.14 * math.sin(t * math.pi) - 0.16 * t
        half_a = width / 0.14
        row = []
        for a in (a_mid - half_a, a_mid + half_a):
            r = float(body_radius(ref, y, ("spine", "chest", "neck", "shoulder"), centre, np.array([a]))[0]) + ease
            row.append([r * math.sin(a), y, centre[1] + r * math.cos(a)])
        grid.append(row)
    return panel(grid, thickness, around(centre[1]))


def hanging_binding(top, hem):
    """Binding of cloth hanging from the hips: the thighs above the knees, a growing share of the pelvis downwards."""
    middle = min(0.8, (top + hem) / 2)
    return dict(region=HANGING_BONES, region_y=(0.62, top + 0.2), anchor="pelvis",
                anchor_curve=[(top, 0.0), (middle, 0.35), (hem, 0.6)])


def belt(ref, low, high, segments, ease, thickness=0.008, centre_y=1.0):
    """A closed band round the hips between low and high, ease off the hull of both heights."""
    centre = hip_centre(ref, centre_y)
    angles = np.linspace(0.0, 2 * math.pi, segments + 1)
    half = np.abs(np.angle(np.exp(1j * angles[:-1])))
    r = np.maximum(*[np.interp(half, FINE, body_radius(ref, y, SKIRT_BONES, centre, FINE)) for y in (low, high)])
    r = np.append(smooth_closed(r, 2), 0.0) + ease
    r[-1] = r[0]
    rows = [np.stack([r * np.sin(angles), np.full(segments + 1, y), centre[1] + r * np.cos(angles)], axis=1) for y in (high, low)]
    return panel(rows, thickness, around(centre[1]))


def stand_collar(hole, rows, cols, height, flare, gap, ease, thickness=0.005, back_rise=0.25):
    """Left half of a collar standing on the neck hole, open `gap` radians either side of the front."""
    angles = np.linspace(gap, math.pi, cols + 1)
    grid = []
    for j in range(rows + 1):
        t = j / rows
        grow = ease + flare * t * t
        x = (hole.radii[0] + grow) * np.sin(angles)
        z = hole.centre[1] + (hole.radii[1] + grow) * np.cos(angles)
        y = hole.top - hole.tilt * (z - hole.centre[1]) - 0.015 + height * t * (1 - back_rise + back_rise * -np.cos(angles))
        x[-1] = 0.0
        grid.append(np.stack([x, y, z], axis=1))
    return panel(grid, thickness, around(hole.centre[1]), open_cols=(None, [False] * rows))


def clamp_sole(shell, floor=0.0):
    """Flattens everything below the floor onto it: the sole of a boot."""
    shell.v[:, 1] = np.maximum(shell.v[:, 1], floor)
    return shell


LODS = [
    {"ratio": 0.42, "rows": 26, "cols": 20, "ring": 40, "collar": (5, 16)},
    {"ratio": 0.17, "rows": 12, "cols": 10, "ring": 20, "collar": (2, 8)},
    {"ratio": 0.05, "rows": 4, "cols": 5, "ring": 10, "collar": (0, 0)},
]
TORSO_REGION = ("pelvis", "spine", "chest", "neck", "shoulder", "upperarm", "forearm")


def jacket(ref, neck, waist, wrist_at=0.93, ease=0.014, sleeve_ease=0.009, sleeve_cap=None, sleeveless=False, tilt=0.0):
    """A fitted body from `waist` (rising tilt per metre to the front) up to the neck hole, with sleeves to wrist_at
    along the forearm, caps to sleeve_cap along the upper arm, or none."""
    hem = keep_above(waist, tilt)
    rules = {"pelvis": [hem], "spine": [hem, neck], "chest": [hem, neck], "neck": [neck], "shoulder": [neck]}
    if sleeve_cap is not None:
        rules["upperarm"] = [across(ref, "upperarm_l", "forearm_l", sleeve_cap)]
    elif not sleeveless:
        wrist = across(ref, "forearm_l", "hand_l", wrist_at)
        rules.update({"upperarm": [], "forearm": [wrist], "hand": [wrist]})
    return fitted(ref, rules, lambda p, base: np.where(np.isin(base, ARM), sleeve_ease, ease))


def bodice(ref, top, bottom, ease=0.008, top_tilt=0.0, bottom_tilt=0.0):
    """A strapless bodice round chest and waist between two (tilted) planes."""
    cuts = [keep_below(top, top_tilt), keep_above(bottom, bottom_tilt)]
    return fitted(ref, {"pelvis": cuts, "spine": cuts, "chest": cuts}, lambda p, base: ease, smooth=30)


def finished(shell, lod, settings, thickness):
    """The LOD's decimation of a fitted shell, hemmed where it opens except on the far LOD."""
    shape = decimated(shell, settings["ratio"])
    return hemmed(shape, thickness) if lod < 2 else shape
