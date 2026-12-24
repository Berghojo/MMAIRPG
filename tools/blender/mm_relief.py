"""Hand-laid muscle relief on the engine's MakeHuman body: the strokes a modeller lays on the skin when detailing a
sculpt (muscle bellies, the grooves between them, ridges of tendon and bone). Points are picked on the bind-pose body
that `mm_charview --naked --body-obj` exports (rays from a bone or the torso axis to the skin), strokes are authored for
the left side (+X) and mirrored. The resolved strokes are the asset (`write_strokes`, metres in bind space);
`relief_height` evaluates them anywhere on the skin, as a height along the smooth bind normal."""
import json

import numpy as np

WELD_QUANTUM = 1e-5
MIRROR = np.array([-1.0, 1.0, 1.0])
FRONT = np.array([0.0, 0.0, 1.0])
CHILD_JOINT = {"shoulder": "upperarm", "upperarm": "forearm", "forearm": "hand", "thigh": "shin", "shin": "foot"}
TORSO_SHARE = 0.5
TORSO_BAND = 0.02
RAY_EPSILON = 1e-7
EDGE_TOLERANCE = 1e-6
STROKE_SPACING = 0.006
FACING_EDGES = (-0.05, 0.5)
GROOVE_REACH = 3.0
BELLY_DEPTH_REACH = 0.7
BELLY_BOX = 1.25
END_TAPER = 0.2
MILLIMETRE = 1e-3


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def unit(v):
    return v / max(np.linalg.norm(v), 1e-12)


def vertex_normals(positions, faces):
    a, b, c = (positions[faces[:, k]] for k in range(3))
    face = np.cross(b - a, c - a)
    normals = np.zeros_like(positions)
    for k in range(3):
        np.add.at(normals, faces[:, k], face)
    return normals / np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-12)


class SurfacePoint:
    def __init__(self, position, normal):
        self.p = np.asarray(position, float)
        self.n = unit(np.asarray(normal, float))

    def mirrored(self):
        return SurfacePoint(self.p * MIRROR, self.n * MIRROR)

    def lifted(self, millimetres):
        return SurfacePoint(self.p + self.n * millimetres * MILLIMETRE, self.n)


class Surface:
    """The bind-pose skin, welded, with smooth normals, the rig's joints and the body part shares."""

    def __init__(self, obj_path):
        positions, faces = [], []
        for line in open(obj_path):
            if line.startswith("v "):
                positions.append([float(x) for x in line.split()[1:4]])
            elif line.startswith("f "):
                faces.append([int(token.split("/")[0]) - 1 for token in line.split()[1:4]])
        render = np.array(positions)
        keys = np.round(render / WELD_QUANTUM).astype(np.int64)
        _, first, welded = np.unique(keys, axis=0, return_index=True, return_inverse=True)
        self.p = render[first]
        self.faces = welded.reshape(-1)[np.array(faces)]
        self.n = vertex_normals(self.p, self.faces)
        self.parts = np.loadtxt(obj_path + ".parts")[first]
        self.joints = {}
        for line in open(obj_path + ".bones"):
            fields = line.split()
            self.joints[fields[0]] = np.array([float(x) for x in fields[2:5]])
        self.corners = [self.p[self.faces[:, k]] for k in range(3)]
        self.torso_centres = self.measure_torso_centres()

    def measure_torso_centres(self):
        torso = self.p[self.parts[:, 0] > TORSO_SHARE]
        bands = np.arange(torso[:, 1].min(), torso[:, 1].max(), TORSO_BAND)
        mids, centres = [], []
        for low in bands:
            inside = torso[(torso[:, 1] >= low) & (torso[:, 1] < low + TORSO_BAND)]
            if len(inside):
                mids.append(low + TORSO_BAND / 2)
                centres.append((inside[:, 2].max() + inside[:, 2].min()) / 2)
        return np.array(mids), np.array(centres)

    def hits(self, origin, direction):
        a, b, c = self.corners
        direction = unit(np.asarray(direction, float))
        e1, e2 = b - a, c - a
        h = np.cross(direction, e2)
        det = (e1 * h).sum(1)
        valid = np.abs(det) > RAY_EPSILON
        inverse = np.where(valid, 1.0 / np.where(valid, det, 1.0), 0.0)
        s = origin - a
        u = (s * h).sum(1) * inverse
        q = np.cross(s, e1)
        v = (q @ direction) * inverse
        t = (e2 * q).sum(1) * inverse
        hit = valid & (u >= -EDGE_TOLERANCE) & (v >= -EDGE_TOLERANCE) & (u + v <= 1 + EDGE_TOLERANCE)
        return hit, t, u, v, direction

    def surface_point(self, origin, direction, k, t, u, v):
        face = self.faces[k]
        normal = (1 - u[k] - v[k]) * self.n[face[0]] + u[k] * self.n[face[1]] + v[k] * self.n[face[2]]
        return SurfacePoint(origin + t[k] * direction, normal)

    def raycast(self, origin, direction):
        hit, t, u, v, direction = self.hits(origin, direction)
        hit &= t > RAY_EPSILON
        if not hit.any():
            raise ValueError(f"kein Treffer von {origin} in Richtung {direction}")
        return self.surface_point(origin, direction, np.argmin(np.where(hit, t, np.inf)), t, u, v)

    def project(self, point, normal):
        """The skin point nearest to `point` on the line through it along `normal`."""
        hit, t, u, v, direction = self.hits(point, normal)
        if not hit.any():
            raise ValueError(f"kein Treffer bei {point}")
        return self.surface_point(point, direction, np.argmin(np.where(hit, np.abs(t), np.inf)), t, u, v)

    def torso_along(self, t):
        pelvis, neck = self.joints["pelvis"][1], self.joints["neck"][1]
        return pelvis + t * (neck - pelvis)

    def torso(self, angle, t):
        """Skin point round the torso: `angle` degrees from the front towards the body's left, `t` from the pelvis
        joint (0) to the neck joint (1)."""
        y = self.torso_along(t)
        mids, centres = self.torso_centres
        origin = np.array([0.0, y, np.interp(y, mids, centres)])
        a = np.radians(angle)
        return self.raycast(origin, np.array([np.sin(a), 0.0, np.cos(a)]))

    def limb(self, bone, t, angle):
        """Skin point round a left limb segment: `t` from the bone's joint (0) to the next one (1), `angle` degrees
        round the bone from the front (0) to the outside (90), the back (180) and the inside (-90)."""
        start, end = self.joints[bone + "_l"], self.joints[CHILD_JOINT[bone] + "_l"]
        axis = unit(end - start)
        front = unit(FRONT - axis * (FRONT @ axis))
        out = np.cross(axis, front)
        if out[0] < 0:
            out = -out
        a = np.radians(angle)
        return self.raycast(start + t * (end - start), np.cos(a) * front + np.sin(a) * out)


def segment_steps(points, spacing):
    return [max(int(np.ceil(np.linalg.norm(b - a) / spacing)), 1) for a, b in zip(points, points[1:])]


def catmull_rom(points, steps):
    padded = [points[0]] + list(points) + [points[-1]]
    dense = []
    for k, count in enumerate(steps, start=1):
        p0, p1, p2, p3 = padded[k - 1], padded[k], padded[k + 1], padded[k + 2]
        for s in range(count):
            t = s / count
            dense.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t +
                                (-p0 + 3 * p1 - 3 * p2 + p3) * t * t * t))
    dense.append(points[-1])
    return dense


class Relief:
    """Collects strokes; every stroke is laid on the left side and mirrored unless it sits on the midline."""

    def __init__(self, surface):
        self.surface = surface
        self.strokes = []

    def belly(self, centre, toward, size, height, sharpness=2.0, mirrored=True):
        """A muscle belly: a dome on the skin round `centre`, its long axis pointing at `toward`.
        size = (length behind, length ahead, half width to the left of the axis, half width to the right), metres;
        height in millimetres; sharpness > 2 flattens the top and steepens the rim."""
        axis = unit((toward.p - centre.p) - centre.n * ((toward.p - centre.p) @ centre.n))
        side = np.cross(centre.n, axis)
        stroke = {"kind": "belly", "centre": centre.p, "normal": centre.n, "axis": axis, "side": side,
                  "size": np.asarray(size, float), "height": height * MILLIMETRE, "sharpness": sharpness}
        self.add(stroke, mirrored)

    def groove(self, points, width, depth, taper=END_TAPER, mirrored=True):
        """A crease through the skin points `points` (smoothed and laid onto the skin), `width` metres, `depth`
        millimetres; a negative depth raises a ridge."""
        steps = segment_steps([p.p for p in points], STROKE_SPACING)
        dense = catmull_rom([p.p for p in points], steps)
        normals = catmull_rom([p.n for p in points], steps)
        laid = [self.surface.project(p, n) for p, n in zip(dense, normals)]
        stroke = {"kind": "groove", "points": np.array([p.p for p in laid]), "normals": np.array([p.n for p in laid]),
                  "width": width, "depth": depth * MILLIMETRE, "taper": taper}
        self.add(stroke, mirrored)

    def ridge(self, points, width, height, taper=END_TAPER, mirrored=True):
        self.groove(points, width, -height, taper, mirrored)

    def add(self, stroke, mirrored):
        self.strokes.append(stroke)
        if mirrored:
            self.strokes.append({key: (value * MIRROR if isinstance(value, np.ndarray) and value.shape[-1:] == (3,) else value)
                                 for key, value in stroke.items()})


def write_strokes(path, bodies):
    """bodies: {"female": [strokes], "male": [strokes]}."""
    def plain(stroke):
        return {key: (np.round(value, 5).tolist() if isinstance(value, np.ndarray) else
                      round(value, 6) if isinstance(value, float) else value) for key, value in stroke.items()}
    with open(path, "w") as f:
        json.dump({name: [plain(s) for s in strokes] for name, strokes in bodies.items()}, f, separators=(",", ":"))
        f.write("\n")


def read_strokes(path):
    with open(path) as f:
        bodies = json.load(f)
    return {name: [{key: (np.array(value) if isinstance(value, list) else value) for key, value in stroke.items()}
                   for stroke in strokes] for name, strokes in bodies.items()}


def facing(normals, direction):
    return smoothstep(FACING_EDGES[0], FACING_EDGES[1], normals @ direction)


def belly_height(stroke, points, normals):
    size = stroke["size"]
    reach = size.max()
    offset = points - stroke["centre"]
    near = np.all(np.abs(offset) < BELLY_BOX * reach, axis=1)
    height = np.zeros(len(points))
    if not near.any():
        return height
    offset, n = offset[near], normals[near]
    u = offset @ stroke["axis"]
    v = offset @ stroke["side"]
    w = offset @ stroke["normal"]
    v = np.sign(v) * np.hypot(v, w)
    length = np.where(u < 0, size[0], size[1])
    width = np.where(v < 0, size[3], size[2])
    r = np.hypot(u / length, v / width)
    shape = np.clip(1.0 - r ** stroke["sharpness"], 0.0, 1.0) ** 2
    depth_mask = 1.0 - smoothstep(0.5 * BELLY_DEPTH_REACH * reach, BELLY_DEPTH_REACH * reach, np.abs(w))
    height[near] = stroke["height"] * shape * depth_mask * facing(n, stroke["normal"])
    return height


def groove_height(stroke, points, normals):
    line, line_normals = stroke["points"], stroke["normals"]
    reach = GROOVE_REACH * stroke["width"]
    near = np.all((points > line.min(0) - reach) & (points < line.max(0) + reach), axis=1)
    height = np.zeros(len(points))
    if not near.any():
        return height
    p, n = points[near], normals[near]
    a, b = line[:-1], line[1:]
    segment = b - a
    lengths = np.linalg.norm(segment, axis=1)
    walked = np.concatenate([[0.0], np.cumsum(lengths)])
    best = np.full(len(p), np.inf)
    position = np.zeros(len(p))
    normal = np.zeros_like(p)
    for k in range(len(segment)):
        s = np.clip(((p - a[k]) @ segment[k]) / max(lengths[k] ** 2, 1e-12), 0.0, 1.0)
        d = np.linalg.norm(p - a[k] - s[:, None] * segment[k], axis=1)
        closer = d < best
        best = np.where(closer, d, best)
        position = np.where(closer, walked[k] + s * lengths[k], position)
        normal[closer] = (1 - s[closer, None]) * line_normals[k] + s[closer, None] * line_normals[k + 1]
    along = position / max(walked[-1], 1e-12)
    ends = smoothstep(0.0, stroke["taper"], along) * smoothstep(0.0, stroke["taper"], 1.0 - along)
    profile = np.exp(-(best / stroke["width"]) ** 2) * ends * smoothstep(FACING_EDGES[0], FACING_EDGES[1], (n * normal).sum(1))
    height[near] = -stroke["depth"] * profile
    return height


def relief_height(strokes, points, normals):
    """Height of the relief (metres along the smooth bind normal) at skin points with their unit normals."""
    height = np.zeros(len(points))
    for stroke in strokes:
        height += (belly_height if stroke["kind"] == "belly" else groove_height)(stroke, points, normals)
    return height
