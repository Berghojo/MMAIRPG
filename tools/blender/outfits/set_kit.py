"""Parts of the class sets: shells pulled over the body, bands and brass-rimmed plates laid round the real limbs, buckles,
pouches, two-sided coat tails with embroidery. Every shape is modelled for the left side at full detail; the farther
LODs are reduced from it."""
import math

import bpy
import numpy as np

from mm_garment import FINE, MIRROR, Garment, Mesh, base_name, body_radius, hip_centre, hull, merge, panel, ray_radius, symmetric

UP, OUT, FRONT = np.array([0.0, 1.0, 0.0]), np.array([1.0, 0.0, 0.0]), np.array([0.0, 0.0, 1.0])
LOD_COUNT = 3
LOD_SHARE = (1.0, 0.42, 0.11)
FEWEST_TRIANGLES = 12
DENSITY = 5
PLATE_COLUMNS, PLATE_ROWS = 9, 3
TAIL_ROWS = 4
SECTION_REACH = 0.022
TORSO_BONES = ("pelvis", "spine", "chest")
HIP_BONES = ("pelvis", "spine", "thigh")


def unit(v):
    return v / max(np.linalg.norm(v), 1e-9)


def refined(rows, steps):
    """Smooth in-between rows (Catmull-Rom) through authored number rows; the authored ones stay exact."""
    k = np.asarray(rows, float)
    ends = np.concatenate([[2 * k[0] - k[1]], k, [2 * k[-1] - k[-2]]])
    out = []
    for i in range(len(k) - 1):
        a, b, c, d = ends[i:i + 4]
        for t in np.arange(steps) / steps:
            out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return out + [k[-1]]


def reduced(shell, triangles, mirrored=True):
    """Reduces a shell to about `triangles`; openings may shrink a little, bands cover them."""
    if shell.triangles() <= triangles:
        return shell
    mesh = bpy.data.meshes.new("faceted")
    mesh.from_pydata(shell.v.tolist(), [], shell.f.tolist())
    obj = bpy.data.objects.new("faceted", mesh)
    bpy.context.scene.collection.objects.link(obj)
    modifier = obj.modifiers.new("faceted", "DECIMATE")
    modifier.ratio = triangles / shell.triangles()
    modifier.use_collapse_triangulate = True
    modifier.use_symmetry = mirrored
    modifier.symmetry_axis = "X"
    evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    result = evaluated.to_mesh()
    result.calc_loop_triangles()
    v = np.array([vertex.co[:] for vertex in result.vertices])
    f = np.array([tri.vertices[:] for tri in result.loop_triangles])
    evaluated.to_mesh_clear()
    bpy.data.objects.remove(obj)
    bpy.data.meshes.remove(mesh)
    return Mesh(v, f)


def loft(rings, outward, closed=True, caps=(False, False)):
    """Facets between rings of equal point count, single-sided, facing outward(points)."""
    rings = [np.asarray(r, float) for r in rings]
    n = len(rings[0])
    v = np.concatenate(rings)
    f = []
    for j in range(len(rings) - 1):
        for i in range(n if closed else n - 1):
            a, b = j * n + i, j * n + (i + 1) % n
            f += [(a, b, b + n), (a, b + n, a + n)]
    shape = Mesh(v, f)
    corner = shape.v[shape.f]
    normal = np.cross(corner[:, 1] - corner[:, 0], corner[:, 2] - corner[:, 0])
    if (normal * outward(corner.mean(axis=1))).sum() < 0:
        shape.f = shape.f[:, ::-1]
    parts = [shape]
    for wanted, ring, towards in ((caps[0], rings[0], rings[0].mean(axis=0) - rings[-1].mean(axis=0)),
                                  (caps[1], rings[-1], rings[-1].mean(axis=0) - rings[0].mean(axis=0))):
        if wanted:
            parts.append(fan(ring, ring.mean(axis=0), towards))
    return merge(*parts)


def fan(outline, tip, towards):
    outline = np.asarray(outline, float)
    n = len(outline)
    f = np.array([(i, (i + 1) % n, n) for i in range(n)])
    v = np.concatenate([outline, [tip]])
    normal = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]]).sum(axis=0)
    return Mesh(v, f if normal @ towards > 0 else f[:, ::-1])


NEIGHBOURS = {"upperarm": {"shoulder"}, "forearm": {"upperarm"}, "thigh": set(), "shin": {"thigh"}}


class Limb:
    """The left limb between two joints: polygonal cross-sections of the body round it. Angle 0 faces forward, pi/2 out."""

    def __init__(self, ref, head, tail, sides=18):
        self.a, self.b = ref.joint(head), ref.joint(tail)
        self.axis = unit(self.b - self.a)
        self.length = np.linalg.norm(self.b - self.a)
        self.front = unit(FRONT - self.axis * (FRONT @ self.axis))
        self.out = unit(OUT - self.axis * (OUT @ self.axis) - self.front * (OUT @ self.front))
        self.sides = sides
        near = {base_name(head), base_name(tail)} | NEIGHBOURS[base_name(head)]
        self.points = ref.p[ref.left & np.isin(ref.base, list(near))]

    def angles(self, sides=None):
        n = sides or self.sides
        return (np.arange(n) + 0.5) * 2 * math.pi / n

    def centre(self, t):
        return self.a + (self.b - self.a) * t

    def radius(self, t, angles):
        rel = self.points - self.centre(t)
        reach = SECTION_REACH
        while True:
            near = rel[np.abs(rel @ self.axis) < reach]
            if len(near) >= 8 or reach > 0.2:
                break
            reach *= 1.5
        flat = np.stack([near @ self.out, near @ self.front], axis=1)
        return ray_radius(hull(flat), np.zeros(2), np.asarray(angles))

    def ring(self, t, ease, angles=None, tilt=0.0):
        angles = self.angles() if angles is None else np.asarray(angles)
        r = self.radius(t, angles) + ease
        spread = r[:, None] * (np.sin(angles)[:, None] * self.out + np.cos(angles)[:, None] * self.front)
        return self.centre(t) + spread - self.axis * (tilt * np.cos(angles))[:, None]

    def outward(self, p):
        rel = p - self.a
        return rel - (rel @ self.axis)[:, None] * self.axis

    def tube(self, stations, tilt=0.0):
        """stations: [(t along the limb, distance from the skin)]"""
        return loft([self.ring(t, ease, tilt=tilt) for t, ease in stations], self.outward)

    def band(self, t, width, ease, thick=0.008, tilt=0.0):
        half = 0.5 * width / self.length
        bevel = 0.35 * half
        return self.tube([(t - half, ease - 0.004), (t - half + bevel, ease + thick), (t + half - bevel, ease + thick), (t + half, ease - 0.004)], tilt)

    def frame(self, t, angle, ease):
        """Point off the skin with its (across, along, outward) axes."""
        r = float(self.radius(t, [angle])[0]) + ease
        normal = math.sin(angle) * self.out + math.cos(angle) * self.front
        return self.centre(t) + normal * r, (unit(np.cross(self.axis, normal)), self.axis, normal)

    def plate(self, stations, thick, ridge=0.0):
        """A plate wrapped round the limb. stations: [(t, ease, from angle, to angle)]; ridge lifts its middle line."""
        return panel(self.plate_grid(stations, ridge), thick, self.outward)

    def plate_grid(self, stations, ridge=0.0):
        crest = (1.0 - np.abs(np.linspace(-1.0, 1.0, PLATE_COLUMNS))) ** 1.3 * ridge
        return [self.ring(t, ease + crest, np.linspace(a0, a1, PLATE_COLUMNS)) for t, ease, a0, a1 in refined(stations, PLATE_ROWS)]


class Trunk:
    """Rings round hips and chest: angle 0 faces forward, pi/2 left."""

    """`bridge` metres above and below a height count too, so stiff pieces span the chest instead of dipping under it."""

    def __init__(self, ref, centre_y=1.0, bones=HIP_BONES, bridge=0.0):
        self.ref, self.bones = ref, bones
        self.heights = np.linspace(-bridge, bridge, 5) if bridge else [0.0]
        self.measured = {}
        self.centre = hip_centre(ref, centre_y)

    def radius(self, y, angles):
        key = round(float(y), 4)
        if key not in self.measured:
            level = [body_radius(self.ref, y + dy, self.bones, self.centre, FINE) for dy in self.heights]
            self.measured[key] = 0.5 * (np.max(level, axis=0) + np.mean(level, axis=0))
        fine = self.measured[key]
        return np.interp(np.abs(np.angle(np.exp(1j * np.asarray(angles, float)))), FINE, fine)

    def point(self, y, angle, ease):
        r = float(self.radius(y, [angle])[0]) + ease
        return np.array([r * math.sin(angle), y, self.centre[1] + r * math.cos(angle)])

    def frame(self, y, angle, ease):
        normal = np.array([math.sin(angle), 0.0, math.cos(angle)])
        return self.point(y, angle, ease), (unit(np.cross(UP, normal)), UP, normal)

    def outward(self, p):
        return np.stack([p[:, 0], np.zeros(len(p)), p[:, 2] - self.centre[1]], axis=1)

    def band(self, height, width, ease, thick=0.012, sides=36):
        """A belt; height(angle) lets it hang to one side."""
        angles = (np.arange(sides) + 0.5) * 2 * math.pi / sides
        half = width / 2
        rows = [(half, ease - 0.004), (half * 0.6, ease + thick), (-half * 0.6, ease + thick), (-half, ease - 0.004)]
        return loft([[self.point(height(a) + dy, a, e) for a in angles] for dy, e in rows], self.outward)

    def tail(self, rows, cols, thick=0.007):
        """A coat tail. rows: [(y at the first edge, y at the last edge, from angle, to angle, ease)]"""
        cols *= 3
        widest = np.zeros(cols + 1)
        grid = []
        for y0, y1, a0, a1, ease in refined(rows, TAIL_ROWS):
            angles, heights = np.linspace(a0, a1, cols + 1), np.linspace(y0, y1, cols + 1)
            fold = 0.30 * max(ease - 0.03, 0.0) * np.cos(np.arange(cols + 1) * math.pi / 2.0)
            widest = np.maximum(widest, [float(self.radius(y, [a])[0]) for y, a in zip(heights, angles)])
            r = widest + ease + fold
            grid.append(np.stack([r * np.sin(angles), heights, self.centre[1] + r * np.cos(angles)], axis=1))
        return np.array(grid), panel(grid, thick, self.outward)


CALM_TRIM = 1.25


def border(grid, edge, width, outward, lift=0.0055, thick=0.004):
    """A trim strip along one border of a tail's grid, on its outer side: broad, and clear of the folds below it."""
    width *= CALM_TRIM
    g = np.asarray(grid, float)
    if edge in ("first", "last"):
        g = np.transpose(g, (1, 0, 2))
    if edge in ("bottom", "last"):
        g = g[::-1]
    step = g[1] - g[0]
    inner = g[0] + step * np.minimum(width / np.maximum(np.linalg.norm(step, axis=1, keepdims=True), 1e-9), 1.0)
    push = np.stack([outward(row) for row in (g[0], inner)])
    push /= np.maximum(np.linalg.norm(push, axis=2, keepdims=True), 1e-9)
    return panel(np.stack([g[0] - step * 0.01, inner]) + push * lift, thick, outward)


def box(place, half, bevel=0.0):
    """A block at place = (point, (across, along, outward)) standing on the point; bevel narrows its outer face."""
    point, (across, along, normal) = place
    w, h, d = half
    ring = np.array([(-1, -1), (1, -1), (1, 1), (-1, 1)], float)

    def layer(scale, depth):
        return np.array([point + across * x * w * scale + along * y * h * scale + normal * depth for x, y in ring])

    centre = point + normal * d
    return loft([layer(1.0, 0.0), layer(1.0, 2 * d * (1.0 - bevel)), layer(1.0 - bevel, 2 * d)], lambda p: p - centre, caps=(False, True))


def buckle(place, half_w, half_h):
    """A square brass frame with its tongue, and the dark leather seen through it."""
    point, (across, along, normal) = place
    bar = 0.28 * min(half_w, half_h)
    axes = (across, along, normal)
    frame = [box((point + along * s * (half_h - bar), axes), (half_w, bar, 0.004), 0.25) for s in (-1, 1)]
    frame += [box((point + across * s * (half_w - bar), axes), (bar, half_h - bar, 0.004), 0.25) for s in (-1, 1)]
    frame.append(box((point, axes), (half_w * 0.8, bar * 0.6, 0.003)))
    return merge(*frame)


def crystal(place, radius, length, sides=6):
    point, (across, along, normal) = place

    def ring(at, scale):
        a = np.arange(sides) * 2 * math.pi / sides
        return point + along * at + (np.cos(a)[:, None] * across + np.sin(a)[:, None] * normal) * radius * scale

    body = loft([ring(-0.5 * length, 0.55), ring(-0.1 * length, 1.0), ring(0.25 * length, 0.8)], lambda p: p - point)
    return merge(body, fan(ring(-0.5 * length, 0.55), point - along * 0.75 * length, -along), fan(ring(0.25 * length, 0.8), point + along * 0.7 * length, along))


def gem_plate(outline, normal, height, inset=0.45):
    """A faceted plate: outline points, a raised inner polygon and straight facets between them."""
    outline = np.asarray(outline, float)
    centre = outline.mean(axis=0)
    inner = centre + (outline - centre) * inset + normal * height
    back = outline - normal * 0.012
    return merge(loft([back, outline, inner], lambda p: p - (centre - normal * 0.05)), fan(inner, inner.mean(axis=0) + normal * height * 0.15, normal))


def rim(grid, width, outward, edges=("first", "last", "top", "bottom"), lift=0.003, thick=0.005):
    """The raised brass edge of a plate."""
    return merge(*[border(grid, edge, width, outward, lift, thick) for edge in edges])


def embroidery(grid, strokes, width, outward, lift=0.0045):
    """Flat brass scrolls on a tail: strokes are (across, down) polylines in 0..1 of its grid."""
    g = np.asarray(grid, float)
    rows, cols = g.shape[0] - 1, g.shape[1] - 1

    def on_cloth(u, v):
        x, y = np.clip(u, 0, 1) * cols, np.clip(v, 0, 1) * rows
        i, j = min(int(x), cols - 1), min(int(y), rows - 1)
        s, t = x - i, y - j
        return (g[j, i] * (1 - s) + g[j, i + 1] * s) * (1 - t) + (g[j + 1, i] * (1 - s) + g[j + 1, i + 1] * s) * t

    parts = []
    for stroke in strokes:
        line = np.array([on_cloth(*p) for p in refined(stroke, 3)])
        out = outward(line)
        out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)
        ahead = np.gradient(line, axis=0)
        side = np.cross(ahead, out)
        side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-9)
        taper = (width / 2 * (0.35 + 0.65 * np.sin(np.linspace(0.0, math.pi, len(line)))))[:, None]
        parts.append(panel(np.stack([line - side * taper, line + side * taper], axis=1) + out[:, None] * lift, 0.002, outward))
    return merge(*parts)


def on_grid(grid, u, v):
    """Point on a plate's grid, `u` across and `v` down it (0..1)."""
    rows, cols = grid.shape[0] - 1, grid.shape[1] - 1
    x, y = np.clip(u, 0, 1) * cols, np.clip(v, 0, 1) * rows
    i, j = min(int(x), cols - 1), min(int(y), rows - 1)
    s, t = x - i, y - j
    return (grid[j, i] * (1 - s) + grid[j, i + 1] * s) * (1 - t) + (grid[j + 1, i] * (1 - s) + grid[j + 1, i + 1] * s) * t


def fields(grid, cells, outward, rise=0.009, bevel=0.011, steps=4):
    """Raised fields with chamfered edges, beaten out of a plate. cells: four corners (across, down) in 0..1 of its grid,
    starting at the upper first corner and going across."""
    g, parts = np.asarray(grid, float), []
    for corners in cells:
        c = np.asarray(corners, float)

        def across_down(s, t, c=c):
            return (c[0] * (1 - s) + c[1] * s) * (1 - t) + (c[3] * (1 - s) + c[2] * s) * t

        ends = [on_grid(g, *p) for p in c]
        wide = 0.5 * (np.linalg.norm(ends[1] - ends[0]) + np.linalg.norm(ends[2] - ends[3]))
        tall = 0.5 * (np.linalg.norm(ends[3] - ends[0]) + np.linalg.norm(ends[2] - ends[1]))
        ss, ts = (np.concatenate([[0.0], np.linspace(min(bevel / size, 0.4), 1.0 - min(bevel / size, 0.4), steps), [1.0]]) for size in (wide, tall))
        flat = np.array([[on_grid(g, *across_down(s, t)) for s in ss] for t in ts])
        away = outward(flat.reshape(-1, 3))
        away = (away / np.maximum(np.linalg.norm(away, axis=1, keepdims=True), 1e-9)).reshape(flat.shape)
        height = np.full(flat.shape[:2], rise)
        height[0] = height[-1] = height[:, 0] = height[:, -1] = -0.002
        parts.append(loft(list(flat + away * height[:, :, None]), outward, closed=False))
    return merge(*parts)


def mirrored_cells(cells):
    """The cells of one half (across 0..0.5) and their mirror images."""
    return list(cells) + [[(1.0 - u, v) for u, v in (c[1], c[0], c[3], c[2])] for c in cells]


"""A gauntlet of three lames, each flaring over the next."""
GAUNTLET = [(0.20, 0.014), (0.21, 0.046), (0.25, 0.044), (0.43, 0.032), (0.435, 0.041), (0.47, 0.039), (0.65, 0.026), (0.655, 0.035), (0.69, 0.032), (0.90, 0.022), (0.92, 0.010)]
GAUNTLET_SIDES = 10


FAR_GAUNTLET = [(0.20, 0.014), (0.22, 0.042), (0.90, 0.022), (0.92, 0.010)]


def hexagon(place, half_w, half_h, height, inset=0.5):
    point, (side, up, normal) = place
    outline = [point + side * x * half_w + up * y * half_h for x, y in ((0, 1), (1, 0.45), (1, -0.45), (0, -1), (-1, -0.45), (-1, 0.45))]
    return gem_plate(outline, normal, height, inset)


def lamed_gauntlet(limb, lod):
    """A forearm guard with flat sides, folded out of three lames instead of turned on a lathe."""
    return loft([limb.ring(t, ease, limb.angles(GAUNTLET_SIDES)) for t, ease in (FAR_GAUNTLET if lod == 2 else GAUNTLET)], limb.outward)


def lamed_tube(limb, start, end, count, ease, flare=0.011, sides=GAUNTLET_SIDES):
    """Lames all the way round a limb, each flaring over the next; ease = (at the start, at the end)."""
    stations, step = [(start, ease[0] - 0.010)], (end - start) / count
    for k in range(count):
        near, far = (ease[0] + (ease[1] - ease[0]) * (k + share) / count for share in (0.0, 1.0))
        stations += [(start + step * (k + 0.03), near + flare), (start + step * (k + 0.22), near + flare * 0.85), (start + step * (k + 0.97), far)]
    return loft([limb.ring(t, e, limb.angles(sides)) for t, e in stations + [(end, ease[1] - 0.010)]], limb.outward)


def chevrons(count, top, bottom, edge=0.06, middle=0.475, slope=0.06, gap=0.045):
    """Rows of fields on both sides of a middle ridge that slope towards it like the lames of a plate."""
    step = (bottom - top) / count
    rows = [(top + step * k, top + step * (k + 1) - gap) for k in range(count)]
    return mirrored_cells([[(edge, a), (middle, a + slope), (middle, b + slope), (edge, b)] for a, b in rows])


TORN = (0.00, 0.55, 0.15, 0.85, 0.30, 0.05, 0.70, 0.20, 1.00, 0.45, 0.10, 0.75, 0.25, 0.60, 0.00, 0.90, 0.35)


def reshaped(grid, drop, start=0.45):
    """The grid with its lower part pulled down (or up, negative) by drop(share across 0..1); rows above `start` stay."""
    g = np.array(grid, float)
    depth = np.linspace(0.0, 1.0, len(g))
    pull = np.clip((depth - start) / (1.0 - start), 0.0, 1.0)[:, None] ** 1.5
    g[:, :, 1] -= pull * np.array([drop(s) for s in np.linspace(0.0, 1.0, g.shape[1])])[None, :]
    return g


def pointed(grid, drop):
    """A hem that ends in a point in the middle."""
    return reshaped(grid, lambda s: drop * (1.0 - abs(2.0 * s - 1.0)))


def torn(grid, depth):
    """A ragged hem with authored rips."""
    count = np.asarray(grid).shape[1]
    return reshaped(grid, lambda s: -depth * TORN[int(round(s * (count - 1))) % len(TORN)], 0.55)


def cog(place, radius, teeth=10, height=0.007, hole=0.42):
    """A gear lying on its place: toothed rim, open middle and a raised hub."""
    point, (across, along, normal) = place
    outline = []
    for k in range(teeth):
        for turn, reach in ((0.05, 0.80), (0.20, 1.0), (0.50, 1.0), (0.65, 0.80)):
            a = 2 * math.pi * (k + turn) / teeth
            outline.append((math.cos(a) * reach, math.sin(a) * reach))
    outline = np.array(outline)
    inner = outline / np.linalg.norm(outline, axis=1, keepdims=True) * hole

    def layer(flat, depth):
        return point + radius * (flat[:, :1] * across + flat[:, 1:] * along) + normal * depth

    rows = [layer(outline, -0.004), layer(outline, height), layer(inner, height), layer(inner, -0.004)]
    ring = loft(rows[:2], lambda p: p - point)
    face = loft(rows[1:3], lambda p: np.tile(normal, (len(p), 1)))
    bore = loft(rows[2:], lambda p: point - p)
    return merge(ring, face, bore)


def studs(points, outward, radius=0.006, height=0.005):
    """Small round-headed rivets."""
    parts = []
    for p in points:
        p = np.asarray(p, float)
        n = unit(outward(p[None])[0])
        side = unit(np.cross(UP + 0.01 * FRONT, n))
        up = np.cross(n, side)
        ring = [p + radius * (math.cos(a) * side + math.sin(a) * up) for a in np.arange(6) * math.pi / 3]
        parts.append(fan(ring, p + n * height, n))
    return merge(*parts)


SCROLL = [[(0.10, 0.93), (0.10, 0.80), (0.20, 0.72), (0.30, 0.78), (0.27, 0.86), (0.19, 0.85)],
          [(0.14, 0.93), (0.30, 0.92), (0.42, 0.86), (0.52, 0.90), (0.50, 0.95), (0.44, 0.94)],
          [(0.10, 0.78), (0.09, 0.66), (0.15, 0.58), (0.21, 0.62), (0.18, 0.67)]]


class SetGarment(Garment):
    """`look` gives parts of a shared pattern another material slot, None leaves the part out."""

    def __init__(self, name, gender, look=None):
        super().__init__(name, gender, LOD_COUNT)
        self.look = look or {}

    def soft(self, lod, name, slot, shape, region, **binding):
        slot = self.look.get(name, slot)
        if slot:
            self.add(lod, name, slot, self.at_distance(shape, lod), region, **binding)

    def at_distance(self, shape, lod):
        return shape if lod == 0 else reduced(shape, max(FEWEST_TRIANGLES, shape.triangles() * LOD_SHARE[lod]), False)

    def rigid(self, lod, name, slot, half, bone, region=None, mirrored=True):
        """A stiff piece that follows one bone; modelled on the left and mirrored."""
        slot = self.look.get(name, slot)
        if not slot:
            return
        half = self.at_distance(half, lod)
        paired = bone in ("shoulder", "upperarm", "forearm", "hand", "thigh", "shin", "foot")
        sides = [("_l", half)] + ([("_r", half.mirrored())] if mirrored else [])
        for side, shape in sides:
            self.add(lod, name + side, slot, shape, region or (bone,), anchor=bone + side if paired else bone, anchor_curve=[(0.0, 1.0), (2.5, 1.0)])


def both(half):
    return symmetric(half)
