"""Hand sculpting on the engine's MakeHuman body: brushes a modeller uses (inflate, grab, cross-section scaling along a
limb or the torso, relax), applied to the reference body that `mm_charview --naked --body-obj` exports in bind space.
Every stroke is authored for the left side (+X) and mirrored. The result is written as the engine's body shape table
(per render vertex offsets, "MMCF" version 4)."""
import struct

import numpy as np

WELD_QUANTUM = 1e-5
LEFT_BONES = ("shoulder_l", "upperarm_l", "forearm_l", "hand_l", "thigh_l", "shin_l", "foot_l")


def smooth_falloff(x):
    x = np.clip(x, 0.0, 1.0)
    return (1.0 - x * x) ** 2


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def mirrored_name(name):
    return name[:-2] + "_r" if name.endswith("_l") else name


class Body:
    def __init__(self, obj_path):
        positions, faces = [], []
        for line in open(obj_path):
            if line.startswith("v "):
                positions.append([float(x) for x in line.split()[1:4]])
            elif line.startswith("f "):
                faces.append([int(token.split("/")[0]) - 1 for token in line.split()[1:4]])
        self.render_rest = np.array(positions)
        keys = np.round(self.render_rest / WELD_QUANTUM).astype(np.int64)
        _, first, self.welded = np.unique(keys, axis=0, return_index=True, return_inverse=True)
        self.welded = self.welded.reshape(-1)
        self.rest = self.render_rest[first]
        self.p = self.rest.copy()
        self.faces = self.welded[np.array(faces)]
        self.bones = {}
        for line in open(obj_path + ".bones"):
            fields = line.split()
            self.bones[fields[0]] = (int(fields[1]), np.array([float(x) for x in fields[2:5]]))
        weights = np.loadtxt(obj_path + ".weights")[first]
        self.bone_index = weights[:, 0::2].astype(int)
        self.bone_weight = weights[:, 1::2]
        self.bone_weight = self.bone_weight / np.maximum(self.bone_weight.sum(axis=1, keepdims=True), 1e-9)
        edges = np.concatenate([self.faces[:, [0, 1]], self.faces[:, [1, 2]], self.faces[:, [2, 0]]])
        self.edges = np.unique(np.sort(edges, axis=1), axis=0)

    def joint(self, name):
        return self.bones[name][1].copy()

    def weight(self, names):
        indices = [self.bones[n][0] for n in names]
        return (np.isin(self.bone_index, indices) * self.bone_weight).sum(axis=1)

    def normals(self):
        a, b, c = (self.p[self.faces[:, k]] for k in range(3))
        face = np.cross(b - a, c - a)
        n = np.zeros_like(self.p)
        for k in range(3):
            np.add.at(n, self.faces[:, k], face)
        return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)

    def offsets(self):
        return (self.p - self.rest)[self.welded]


def sides(position):
    position = np.asarray(position, float)
    return (position, position * np.array([-1.0, 1.0, 1.0]))


def inflate(body, centre, radii, amount, mask=None, symmetric=True):
    """Pushes the skin out along its normal (negative: in) inside an ellipsoid of `radii` round `centre`."""
    normals = body.normals()
    for c in (sides(centre) if symmetric else (np.asarray(centre, float),)):
        d = np.linalg.norm((body.p - c) / np.asarray(radii), axis=1)
        w = smooth_falloff(d) * (1.0 if mask is None else mask)
        body.p += normals * (amount * w)[:, None]


def grab(body, centre, radii, move, mask=None, symmetric=True):
    """Moves the skin inside an ellipsoid round `centre` by `move` (mirrored in X for the right side)."""
    move = np.asarray(move, float)
    for k, c in enumerate(sides(centre) if symmetric else (np.asarray(centre, float),)):
        d = np.linalg.norm((body.p - c) / np.asarray(radii), axis=1)
        w = smooth_falloff(d) * (1.0 if mask is None else mask)
        body.p += (move * (np.array([-1.0, 1.0, 1.0]) if k == 1 else 1.0))[None, :] * w[:, None]


def direction_shares(angle):
    """How much of the front, outward, back and inward station value applies at `angle` (0 = front, pi/2 = out)."""
    c, s = np.cos(angle), np.sin(angle)
    return np.maximum(c, 0) ** 2, np.maximum(s, 0) ** 2, np.maximum(-c, 0) ** 2, np.maximum(-s, 0) ** 2


def station_scale(stations, t, angle):
    """stations: [(t, front, out, back, in)] radial scale factors along the segment, smoothly interpolated."""
    table = np.array(stations, float)
    shares = direction_shares(angle)
    scale = np.zeros_like(t)
    for k in range(4):
        scale += shares[k] * np.interp(t, table[:, 0], table[:, k + 1])
    return scale


def limb(body, head, tail, stations, bones, fade=0.12):
    """Scales the cross-sections of a limb segment from joint `head` to joint `tail` (left side names, mirrored):
    each skin point keeps its direction from the bone axis, its distance is multiplied by the station value for its
    position along the segment (t 0..1) and its direction (front, outward, back, inward)."""
    for side in (1.0, -1.0):
        name = (lambda n: n) if side > 0 else mirrored_name
        a, b = body.joint(name(head)), body.joint(name(tail))
        axis = b - a
        length = np.linalg.norm(axis)
        axis /= length
        rel = body.p - a
        t = rel @ axis / length
        radial = rel - np.outer(rel @ axis, axis)
        front = np.array([0.0, 0.0, 1.0]) - axis[2] * axis
        front /= np.linalg.norm(front)
        out = np.cross(axis, front)
        if out[0] * side < 0:
            out = -out
        angle = np.arctan2(radial @ out, radial @ front)
        mask = body.weight([name(b) for b in bones])
        lo, hi = stations[0][0], stations[-1][0]
        mask = mask * smoothstep(lo - fade, lo, t) * (1 - smoothstep(hi, hi + fade, t))
        scale = station_scale(stations, t, angle)
        body.p += radial * ((scale - 1.0) * mask)[:, None]


def torso(body, levels, bones, centre_z):
    """Scales the torso's horizontal cross-sections round the vertical axis through (0, centre_z(y)):
    levels: [(y, front, out, back)] (out = sideways, both sides alike)."""
    table = np.array(levels, float)
    y = body.p[:, 1]
    cz = centre_z(y)
    radial = np.stack([body.p[:, 0], np.zeros_like(y), body.p[:, 2] - cz], axis=1)
    angle = np.arctan2(np.abs(radial[:, 0]), radial[:, 2])
    shares = direction_shares(angle)
    scale = (shares[0] * np.interp(y, table[:, 0], table[:, 1]) + shares[1] * np.interp(y, table[:, 0], table[:, 2]) +
             shares[2] * np.interp(y, table[:, 0], table[:, 3]))
    mask = body.weight(bones) * smoothstep(table[0, 0] - 0.04, table[0, 0], y) * (1 - smoothstep(table[-1, 0], table[-1, 0] + 0.04, y))
    body.p += radial * ((scale - 1.0) * mask)[:, None]


def relax(body, mask, iterations, strength=0.5):
    """Laplacian relax of the skin where `mask` > 0 (irons out dents and shelves left by the base mesh)."""
    i, j = body.edges[:, 0], body.edges[:, 1]
    count = np.bincount(np.concatenate([i, j]), minlength=len(body.p)).astype(float)
    for _ in range(iterations):
        total = np.zeros_like(body.p)
        np.add.at(total, i, body.p[j])
        np.add.at(total, j, body.p[i])
        average = total / np.maximum(count, 1)[:, None]
        body.p += (average - body.p) * (strength * mask)[:, None]


def evened_out(body, values, passes):
    i, j = body.edges[:, 0], body.edges[:, 1]
    count = np.bincount(np.concatenate([i, j]), minlength=len(values)) + 1.0
    count = count.reshape((-1,) + (1,) * (values.ndim - 1))
    for _ in range(passes):
        total = values.copy()
        np.add.at(total, i, values[j])
        np.add.at(total, j, values[i])
        values = total / count
    return values


def landmark_front(body, x_range, y_range):
    """The most forward skin point with |x| and y in the given ranges (the bust apex, the kneecap)."""
    p = body.p
    inside = (np.abs(p[:, 0]) >= x_range[0]) & (np.abs(p[:, 0]) <= x_range[1]) & (p[:, 1] >= y_range[0]) & (p[:, 1] <= y_range[1])
    k = np.argmax(np.where(inside, p[:, 2], -np.inf))
    return np.array([abs(p[k, 0]), p[k, 1], p[k, 2]])


def torso_centre(body, bones):
    """centre_z(y): the middle between front and back of the torso skin per 2 cm band of the reference."""
    torso_mask = body.weight(bones) > 0.5
    y = body.rest[torso_mask, 1]
    z = body.rest[torso_mask, 2]
    bands = np.arange(y.min(), y.max() + 0.02, 0.02)
    centres = []
    for lo in bands:
        inside = (y >= lo) & (y < lo + 0.02)
        centres.append((z[inside].max() + z[inside].min()) / 2 if inside.any() else np.nan)
    centres = np.array(centres)
    valid = ~np.isnan(centres)
    mids = bands[valid] + 0.01
    values = centres[valid]
    return lambda q: np.interp(q, mids, values)


def write_shape_table(path, bodies):
    """The engine's body shape table: per body (female, male) head translation, shoulder inset, arm length, head scale,
    torso length and an offset per render vertex. bodies: [(shoulder_inset, arm_length, head_scale, torso_length, offsets)]."""
    with open(path, "wb") as f:
        f.write(b"MMCF" + struct.pack("<II", 4, len(bodies[0][4])))
        for shoulder_inset, arm_length, head_scale, torso_length, offsets in bodies:
            f.write(np.zeros(3, "<f4").tobytes() + np.array([shoulder_inset, arm_length, head_scale, torso_length], "<f4").tobytes() +
                    offsets.astype("<f4").tobytes())
