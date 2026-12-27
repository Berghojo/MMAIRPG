"""Hard plates laid over a reference body: a plate is a panel between an upper and a lower outline over some angles around
a bone, follows the measured body underneath, and has a bevelled rim. Lengths are centimetres in the bone's own frame
(x outward on the left side, y towards the parent joint, z forward); angles are degrees from the front towards the outside."""
import struct

import numpy as np

SKIN, METAL, TRIM, EYES, FLESH, LIPS = 0, 4, 5, 6, 9, 10
LEFT_TO_RIGHT = 7
FIRST_LEFT_BONE, FIRST_RIGHT_BONE = 5, 12
PLATE_ROUNDS, ROUNDER, TUBE_ROUNDS = 1, 3, 2
CREASE_DEGREES = 24.0
CLEARANCE, CLOSE_BLUR = 0.35, (0.7, 0.10)


class Reference:
    """A body written by `mm_charview --naked --body-obj`: skin points with their main bones, and the bones' frames."""

    def __init__(self, path):
        self.points = 100 * np.array([[float(v) for v in line.split()[1:4]] for line in open(path) if line.startswith("v ")])
        self.frames, self.bones = {}, {}
        for line in open(path + ".frames"):
            name, index, *matrix = line.split()
            m = np.array(matrix, float).reshape(3, 4)
            self.frames[name], self.bones[name] = (m[:, :3], 100 * m[:, 3]), int(index)
        table = np.array([[float(v) for v in line.split()] for line in open(path + ".weights")])
        self.weight = np.zeros((len(self.points), len(self.bones)))
        for k in range(4):
            np.add.at(self.weight, (np.arange(len(self.points)), table[:, 2 * k].astype(int)), table[:, 2 * k + 1])

    def local(self, bone, points):
        turn, origin = self.frames[bone]
        return (points - origin) @ turn

    def world(self, bone, points):
        turn, origin = self.frames[bone]
        return points @ turn.T + origin

    def around(self, bone, others=(), least=0.45, blur=(1.3, 0.22), clear_of=()):
        """The form around `bone`; plates also stay outside the skin that belongs to the bones `clear_of`."""
        chosen = sum(self.weight[:, self.bones[b]] for b in (bone, *others)) >= least
        obstacle = sum(self.weight[:, self.bones[b]] for b in (bone, *others, *clear_of)) >= least
        return Limb(self.local(bone, self.points[chosen]), blur, self.local(bone, self.points[obstacle]))


class Limb:
    """The measured radius of a body part around its axis, smoothed until only the big form is left."""

    def __init__(self, points, blur, obstacle):
        self.points, self.blur, self.obstacle = points, blur, obstacle
        y = points[:, 1]
        self.heights = np.arange(y.min(), y.max() + 0.5, 0.5)
        middle = []
        for h in self.heights:
            near = points[np.abs(y - h) < 2.0]
            middle.append((near.min(0) + near.max(0)) / 2 if len(near) else (np.nan,) * 3)
        middle = np.array(middle)
        known = ~np.isnan(middle[:, 0])
        self.middle = np.stack([np.interp(self.heights, self.heights[known], middle[known, k]) for k in range(3)], 1)
        soft = np.exp(-0.5 * (np.arange(-8, 9) / 3.5) ** 2)
        for k in (0, 2):
            self.middle[:, k] = np.convolve(np.pad(self.middle[:, k], 8, "edge"), soft / soft.sum(), "valid")

    def centre(self, y):
        return np.stack([np.interp(y, self.heights, self.middle[:, k]) for k in (0, 2)], -1)

    def radius(self, angle, y):
        return self.measured(self.points, self.blur, angle, y)

    def measured(self, points, blur, angle, y):
        c = self.centre(points[:, 1])
        dx, dz = points[:, 0] - c[:, 0], points[:, 2] - c[:, 1]
        r, a = np.hypot(dx, dz), np.arctan2(dx, dz)
        turn = (a - angle[..., None] + np.pi) % (2 * np.pi) - np.pi
        w = np.exp(-0.5 * (((points[:, 1] - y[..., None]) / blur[0]) ** 2 + (turn / blur[1]) ** 2)) + 1e-12
        return (w * r).sum(-1) / w.sum(-1)

    def on(self, angle, y, lift):
        c = self.centre(y)
        r = np.maximum(self.radius(angle, y) + lift, self.measured(self.obstacle, CLOSE_BLUR, angle, y) + min(CLEARANCE, np.max(lift)))
        return np.stack([c[..., 0] + np.sin(angle) * r, y, c[..., 1] + np.cos(angle) * r], -1)


def between(values):
    """The values with one more between every two, on a line that curves through them."""
    v = np.asarray(values, float)
    if len(v) < 3:
        return np.insert(v, 1, v.mean())
    before = np.r_[2 * v[0] - v[1], v[:-2]]
    after = np.r_[v[2:], 2 * v[-1] - v[-2]]
    middle = (9 * (v[:-1] + v[1:]) - before - after) / 16
    return np.insert(v, np.arange(1, len(v)), middle)


class Kit:
    """Collects the pieces of one body for one level of detail (0 nearest)."""

    def __init__(self, reference, detail):
        self.reference, self.detail = reference, detail
        self.pieces = {}

    def add(self, slot, bone, points, faces, edge):
        world, index = self.reference.world(bone, np.asarray(points, float)), self.reference.bones[bone]
        faces = np.asarray(faces)
        self.pieces.setdefault(slot, []).append((world, faces, np.asarray(edge, float), index))
        if index >= FIRST_LEFT_BONE:
            self.pieces[slot].append((world * (-1, 1, 1), faces[:, ::-1], np.asarray(edge, float), index + LEFT_TO_RIGHT))

    def both(self, slot, bone, points, faces, edge):
        """A piece beside the middle line on a bone of the trunk, and its mirror image."""
        self.add(slot, bone, points, faces, edge)
        turn = np.asarray(points, float) * (-1, 1, 1)
        self.add(slot, bone, turn, np.asarray(faces)[:, ::-1], edge)

    def plate(self, slot, bone, limb, angles, top, bottom, lift=0.6, rows=3, bevel=0.35, depth=0.9, keel=0.0, paired=False, bow=0.0):
        """`top` and `bottom` give the outline's height at every angle; `keel` raises the middle row of angles to a ridge,
        `bow` the middle of the height."""
        angles, top, bottom = (np.array(v, float) for v in (angles, top, bottom))
        if self.detail == 2 and len(angles) > 3:
            pick = [0, len(angles) // 2, len(angles) - 1]
            angles, top, bottom = angles[pick], top[pick], bottom[pick]
        if self.detail == 0:
            for _ in range(PLATE_ROUNDS):
                angles, top, bottom = between(angles), between(top), between(bottom)
        rows = [max(rows * 2, 4), max(1, rows - 1), 1][self.detail]
        a = np.radians(angles)
        reach = np.mean(limb.radius(a, (top + bottom) / 2))
        inset_a = min(0.45 * abs(a[1] - a[0]), bevel / reach)
        ga = np.r_[a[0], a[0] + inset_a, a[1:-1], a[-1] - inset_a, a[-1]]
        t, b = np.interp(ga, a, top), np.interp(ga, a, bottom)
        inset_v = bevel / np.maximum(np.abs(t - b), 1e-3)
        v = np.array([0.0, -1.0, *np.linspace(0, 1, rows + 1)[1:-1], -2.0, 1.0])
        share = np.where(v[:, None] == -1, inset_v[None], np.where(v[:, None] == -2, 1 - inset_v[None], v[:, None]))
        y = t[None] + (b - t)[None] * share
        aa = np.broadcast_to(ga[None], y.shape)
        across = np.abs(np.linspace(-1, 1, 201))
        crest = np.interp(ga, np.linspace(a[0], a[-1], 201), 1 - across) * keel
        outer = lift + crest[None] + bow * (1 - (2 * share - 1) ** 2)
        rim = np.zeros(y.shape, bool)
        rim[[0, -1]] = rim[:, [0, -1]] = True
        face = limb.on(aa, y, np.where(rim, outer - bevel, outer))
        nr, nc = y.shape
        at = np.arange(nr * nc).reshape(nr, nc)
        quads = [(at[i, j], at[i, j + 1], at[i + 1, j + 1], at[i + 1, j]) for i in range(nr - 1) for j in range(nc - 1)]
        ring = [*at[0, :], *at[1:, -1], *at[-1, -2::-1], *at[-2:0:-1, 0]]
        points, edge = face.reshape(-1, 3), np.where(rim, 0.35, 0.0).reshape(-1)
        inner = np.zeros(y.shape, bool)
        inner[[1, -2], 1:-1] = inner[1:-1, [1, -2]] = True
        edge = np.where(inner.reshape(-1), 1.0, edge)
        if self.detail < 2:
            low = limb.on(aa.reshape(-1)[ring], y.reshape(-1)[ring], outer.reshape(-1)[ring] - bevel - depth)
            first = len(points)
            points = np.r_[points, low]
            edge = np.r_[edge, np.full(len(low), -1.0)]
            n = len(ring)
            quads += [(ring[(k + 1) % n], ring[k], first + k, first + (k + 1) % n) for k in range(n)]
        faces = np.array([f for q in quads for f in ((q[0], q[2], q[1]), (q[0], q[3], q[2]))])
        (self.both if paired else self.add)(slot, bone, points, faces, edge)

    def lathe(self, slot, bone, centre, axis, profile, sides=14, squash=1.0, start=0.0, teeth=0.0, paired=False):
        """Turned part: `profile` lists (distance along `axis`, radius); `teeth` pushes every second side pair out."""
        near = self.detail == 0
        sides = [sides * ROUNDER, max(8, sides // 2), 6][self.detail]
        axis = np.array(axis, float) / np.linalg.norm(axis)
        up = np.array((0, 1, 0) if abs(axis[1]) < 0.9 else (0, 0, 1), float)
        u = np.cross(up, axis)
        u /= np.linalg.norm(u)
        w = np.cross(axis, u)
        turn = np.arange(sides) / sides * 2 * np.pi + start
        points, edge = [], []
        slope = np.gradient(np.array([p[1] for p in profile], float))
        for k, (s, r) in enumerate(profile):
            rr = np.full(sides, r, float)
            if teeth and near and 0 < k < len(profile) - 1:
                rr += teeth * (np.arange(sides) % (4 * ROUNDER) < 2 * ROUNDER)
            points.append(np.array(centre) + s * axis + rr[:, None] * (np.cos(turn)[:, None] * u + np.sin(turn)[:, None] * w * squash))
            edge.append(np.full(sides, 0.9 if 0 < k < len(profile) - 1 and slope[k] <= 0 else 0.0))
        points = np.concatenate(points)
        faces = []
        for k in range(len(profile) - 1):
            for i in range(sides):
                p, q = k * sides + i, k * sides + (i + 1) % sides
                faces += [(p, q, q + sides), (p, q + sides, p + sides)]
        last = (len(profile) - 1) * sides
        faces += [(last, last + i, last + i + 1) for i in range(1, sides - 1)]
        (self.both if paired else self.add)(slot, bone, points, faces, np.concatenate(edge))

    def block(self, slot, bone, sections, chamfer=0.6, paired=False):
        """A bevelled bar along z: rows (z, middle x, half width below, half width above, bottom, top)."""
        points, edge = [], []
        for z, x, low, high, bottom, top in sections:
            c = min(chamfer, 0.45 * (top - bottom), 0.45 * min(low, high))
            ring = [(x - low + c, bottom), (x + low - c, bottom), (x + low, bottom + c), (x + high, top - c), (x + high - c, top), (x - high + c, top),
                    (x - high, top - c), (x - low, bottom + c)]
            points += [(px, py, z) for px, py in ring]
            edge += [-0.6, -0.6, 0.1, 0.8, 0.8, 0.8, 0.8, 0.1]
        n, faces = 8, []
        for k in range(len(sections) - 1):
            for i in range(n):
                p, q = k * n + i, k * n + (i + 1) % n
                faces += [(p, q, q + n), (p, q + n, p + n)]
        last = (len(sections) - 1) * n
        faces += [(last, last + i, last + i + 1) for i in range(1, n - 1)] + [(0, i + 1, i) for i in range(1, n - 1)]
        (self.both if paired else self.add)(slot, bone, points, faces, edge)

    def tube(self, slot, bone, path, ring_every, sides, bulge=0.0):
        """A tapered hose or tail through rows (x, y, z, radius)."""
        from mm_clay import curve_points
        rows = curve_points(path, [ring_every * TUBE_ROUNDS, max(2, ring_every // 3), 1][self.detail])
        sides = [sides * ROUNDER, max(6, sides // 2), 4][self.detail]
        p, r = rows[:, :3], rows[:, 3].copy()
        way = np.gradient(p, axis=0)
        way /= np.linalg.norm(way, axis=1)[:, None]
        side = np.cross(way, (1.0, 0.0, 0.0))
        side /= np.linalg.norm(side, axis=1)[:, None]
        other = np.cross(way, side)
        groove = (np.arange(len(p)) % (2 * TUBE_ROUNDS) < TUBE_ROUNDS) & (self.detail == 0)
        r *= np.where(groove, 1 - bulge, 1.0)
        turn = np.arange(sides) / sides * 2 * np.pi
        points = (p[:, None] + r[:, None, None] * (np.cos(turn)[None, :, None] * side[:, None] + np.sin(turn)[None, :, None] * other[:, None])).reshape(-1, 3)
        faces = []
        for k in range(len(p) - 1):
            for i in range(sides):
                a, b = k * sides + i, k * sides + (i + 1) % sides
                faces += [(a, b, b + sides), (a, b + sides, a + sides)]
        self.add(slot, bone, points, faces, np.repeat(np.where(groove, -0.14, 0.0), sides))


def creased(points, faces, edge, bone, crease=CREASE_DEGREES):
    """Splits vertices where planes meet at more than `crease` degrees and turns every face outward side out."""
    corner = points[faces]
    normal = np.cross(corner[:, 1] - corner[:, 0], corner[:, 2] - corner[:, 0])
    area = np.linalg.norm(normal, axis=1)
    keep = area > 1e-7
    faces, normal = faces[keep], normal[keep]
    unit = normal / np.linalg.norm(normal, axis=1)[:, None]
    touching = [[] for _ in points]
    for f, face in enumerate(faces):
        for v in face:
            touching[v].append(f)
    limit = np.cos(np.radians(crease))
    out, made, triangles = [], {}, []
    for f, face in enumerate(faces):
        triangle = []
        for v in face:
            near = [g for g in touching[v] if unit[g] @ unit[f] >= limit]
            n = normal[near].sum(0)
            n /= np.linalg.norm(n)
            key = (int(v), *np.round(n * 40).astype(int))
            if key not in made:
                made[key] = len(out)
                out.append((points[v], n, edge[v], bone))
            triangle.append(made[key])
        triangles.append(triangle)
    return out, np.array(triangles)


def packed(pieces, smooth):
    vertices, indices = [], []
    for points, faces, edge, bone in pieces:
        made, triangles = creased(points, faces, edge, bone, 75.0 if smooth else CREASE_DEGREES)
        indices.append(triangles + len(vertices))
        vertices += made
    body = b"".join(struct.pack("<hhhbbbbffB", *np.round(p * 100).astype(int), *np.round(n * 127).astype(int), int(round(127 * e)), 0.0, 0.0, bone)
                    for p, n, e, bone in vertices)
    flat = np.concatenate(indices).reshape(-1).astype("<u4")
    return struct.pack("<I", len(vertices)) + body + struct.pack("<I", len(flat)) + flat.tobytes(), len(flat) // 3


def write(path, kits, smooth_slots=()):
    fixed = 0
    slots = sorted({slot for kit in kits for slot in kit.pieces})
    report, parts = [], []
    for slot in slots:
        part = struct.pack("<II", slot, fixed)
        for kit in kits:
            data, count = packed(kit.pieces[slot], slot in smooth_slots)
            report.append(count)
            part += data
        parts.append(part)
    with open(path, "wb") as file:
        file.write(b"MMHD" + struct.pack("<II18f", 2, len(parts), *([0.0] * 18)) + b"".join(parts))
    print(path.rsplit("/", 1)[-1], "triangles per slot and level:", report)
