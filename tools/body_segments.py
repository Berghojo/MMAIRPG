"""Smooth, fold-free shape controls for the MakeHuman body (used by tools/fit_concept_body.py).

The torso, neck, upper arms, forearms, thighs and shins each get cross-section profiles along their bone axis
(piecewise linear over evenly spaced knots). Per knot a profile scales the cross-section round its centre line
separately outwards and inwards (width, seen from the front) and forwards and backwards (depth, seen from the side);
the torso and neck are left/right symmetric, the limbs mirrored. On the torso and neck the width moves the flanks and the
depth the front and back, blended by the direction round the centre line (cos^2), so narrowing the ribcage seen from
the front does not squeeze the breasts or pecs. The neck may change only a little (a thick neck is
not how the sheet's trapezius slope is built: that belongs to the upper torso). A vertex moves by its skin weights' share of each
segment, so joints blend. The displacement is linear in the parameters (`jacobian`), and a scale stays a scale, so the
surface cannot fold as long as the parameters stay above -1.

The breasts (or pecs) are not part of the cross-section: scaling them round the torso's centre line squeezed a lateral
bust flat and narrow whenever the fit narrowed the ribcage. With a bust region (`BustRegion`) the torso profiles are
evaluated on the chest wall (the same body with a flat chest slider, blended in softly round each breast because the male
slider also moves the ribcage), so the wall stays smooth and the tissue on top of it rides along unchanged, without a
seam round the breast. Four own parameters shape it: `bust.groesse`
scales the tissue (never smaller: the cup size is the look's chest slider), `bust.hoch` lifts it, `bust.straffung` lifts
it the more the further it projects (a firmer, higher apex instead of a low lower pole) and `bust.innen` moves it towards
the centre line. Pecs get tighter limits (`PEC_RANGES`): they stay where the ribcage puts them. Muscle masses and the
neck and shoulder landmarks sit on top of the profiles (tools/body_masses.py).
"""
import numpy as np
from scipy import sparse

import body_masses

SEGMENTS = [
    ("torso", "pelvis", "neck", ["pelvis", "spine", "chest", "shoulder"], 12, True),
    ("neck", "neck", "head", ["neck"], 3, True),
    ("upperarm", "upperarm", "forearm", ["upperarm"], 6, False),
    ("forearm", "forearm", "hand", ["forearm"], 6, False),
    ("thigh", "thigh", "shin", ["thigh"], 8, False),
    ("shin", "shin", "foot", ["shin"], 8, False),
]
PARAMETER_RANGE = (-0.4, 0.8)
SEGMENT_RANGES = {"neck": (-0.3, 0.0), "upperarm": (-0.6, 0.8), "forearm": (-0.6, 0.8)}
SYMMETRIC_CHANNELS = ["breite", "vorn", "hinten"]
LIMB_CHANNELS = ["aussen", "innen", "vorn", "hinten"]
CORE_SHARE = 0.5
DEPTH = np.array([0.0, 0.0, 1.0])
BUST_TISSUE_RADII = np.array([0.11, 0.14, 0.16])
BUST_TISSUE_PLATEAU = 0.35
BUST_SHIFT_RADII = np.array([0.16, 0.21, 0.22])
BUST_SHIFT_PLATEAU = 0.3
BUST_REACH = 0.1
BUST_CHANNELS = ["groesse", "hoch", "straffung", "innen"]
BUST_RANGES = {"groesse": (0.0, 0.35), "hoch": (-0.3, 0.35), "straffung": (0.0, 0.6), "innen": (-0.2, 0.15)}
PEC_RANGES = {"groesse": (0.0, 0.35), "hoch": (-0.15, 0.15), "straffung": (0.0, 0.6), "innen": (0.0, 0.0)}
TORSO_BONES = ["pelvis", "spine", "chest", "shoulder"]


def load_rig(path):
    joints = {}
    for line in open(path):
        name, bone, x, y, z = line.split()
        joints[name] = (int(bone), np.array([float(x), float(y), float(z)]))
    return joints


def load_weights(path):
    raw = np.loadtxt(path).reshape(-1, 4, 2)
    return raw[:, :, 0].astype(int), raw[:, :, 1]


def bone_share(bones, weights, indices):
    return (np.isin(bones, indices) * weights).sum(1)


def hats(t, knots):
    position = np.clip((t - knots[0]) / (knots[1] - knots[0]), 0, len(knots) - 1 - 1e-6)
    low = position.astype(int)
    frac = position - low
    h = np.zeros((len(t), len(knots)))
    h[np.arange(len(t)), low] = 1 - frac
    h[np.arange(len(t)), np.minimum(low + 1, len(knots) - 1)] += frac
    return h


def smoothstep(low, high, x):
    t = np.clip((x - low) / (high - low), 0.0, 1.0)
    return t * t * (3 - 2 * t)


class BustRegion:
    def __init__(self, vertices, wall, tissue, torso_share):
        centres = np.array([self.tissue_centre(wall, tissue, side) for side in (1.0, -1.0)])
        shifts = np.stack([self.falloff(vertices, centre, BUST_SHIFT_RADII, BUST_SHIFT_PLATEAU) for centre in centres])
        regions = np.stack([self.falloff(vertices, centre, BUST_TISSUE_RADII, BUST_TISSUE_PLATEAU) for centre in centres])
        self.cup = (vertices - wall) * (regions.max(0) * torso_share)[:, None]
        self.wall = vertices - self.cup
        self.shift_weight = shifts.max(0) * torso_share
        nearest_centre = centres[shifts.argmax(0)]
        cleavage = np.clip(np.abs(vertices[:, 0]) / np.abs(nearest_centre[:, 0]), 0.0, 1.0)
        across = -np.sign(vertices[:, 0]) * cleavage
        self.inwards = np.stack([across, np.zeros(len(vertices)), np.zeros(len(vertices))], 1)

    @staticmethod
    def tissue_centre(wall, tissue, side):
        on_side = tissue * (np.sign(wall[:, 0]) == side)
        return on_side @ wall / on_side.sum()

    @staticmethod
    def falloff(vertices, centre, radii, plateau):
        distance = np.linalg.norm((vertices - centre) / radii, axis=1)
        return 1 - smoothstep(plateau, 1.0, distance)

    def columns(self):
        shift = self.shift_weight[:, None]
        projection = self.cup[:, 2:3]
        return [self.cup, shift * np.array([0.0, BUST_REACH, 0.0]),
                projection * np.array([0.0, 1.0, 0.0]), shift * BUST_REACH * self.inwards]


class Segment:
    def __init__(self, name, start, end, share, knots_count, symmetric, side, vertices):
        self.name, self.symmetric, self.side = name, symmetric, side
        self.origin = start
        axis = end - start
        self.length = np.linalg.norm(axis)
        self.axis = axis / self.length
        depth = DEPTH - self.axis * (DEPTH @ self.axis)
        self.depth = depth / np.linalg.norm(depth)
        width = np.cross(self.depth, self.axis)
        outward = 1.0 if side >= 0 else -1.0
        self.width = width if np.sign(width[0] or 1.0) == outward or symmetric else -width
        if symmetric:
            self.width = np.array([1.0, 0.0, 0.0])
        self.share = share
        core = share > CORE_SHARE
        t = self.along(vertices)
        self.knots = np.linspace(t[core].min(), t[core].max(), knots_count)
        h = hats(t, self.knots)
        rw, rd = self.radial(vertices)
        self.centre = np.zeros((knots_count, 2))
        for k in range(knots_count):
            near = core & (h[:, k] > 0.5)
            if near.any():
                self.centre[k] = [0.0 if symmetric else 0.5 * (rw[near].min() + rw[near].max()),
                                  0.5 * (rd[near].min() + rd[near].max())]

    def along(self, vertices):
        return (vertices - self.origin) @ self.axis / self.length

    def radial(self, vertices):
        offset = vertices - self.origin
        return offset @ self.width, offset @ self.depth

    def columns(self, vertices, bust=None):
        return self.radial_columns(bust.wall if bust is not None and self.symmetric else vertices)

    def radial_columns(self, vertices):
        h = hats(self.along(vertices), self.knots)
        rw, rd = self.radial(vertices)
        rw, rd = rw - h @ self.centre[:, 0], rd - h @ self.centre[:, 1]
        weighted = h * self.share[:, None]
        if self.symmetric:
            lateral = rw ** 2 / (rw ** 2 + rd ** 2 + 1e-12)
            radial = [(rw * lateral, self.width), (np.maximum(rd, 0) * (1 - lateral), self.depth),
                      (np.minimum(rd, 0) * (1 - lateral), self.depth)]
        else:
            radial = [(np.maximum(rw, 0), self.width), (np.minimum(rw, 0), self.width),
                      (np.maximum(rd, 0), self.depth), (np.minimum(rd, 0), self.depth)]
        return [(weighted * amount[:, None])[:, :, None] * direction[None, None, :] for amount, direction in radial]


class BodyShape:
    def __init__(self, vertices, rig_path, weights_path, bust=None, muscles=None):
        joints = load_rig(rig_path)
        bones, weights = load_weights(weights_path)
        self.count = len(vertices)
        self.names, self.blocks, self.segments, self.ranges = [], [], [], []
        columns = 0
        for name, start, end, bone_names, knots, symmetric in SEGMENTS:
            channels = SYMMETRIC_CHANNELS if symmetric else LIMB_CHANNELS
            first = columns
            for side, suffix in ((0, ""),) if symmetric else ((1, "_l"), (-1, "_r")):
                ids = [joints[b + s][0] for b in bone_names for s in ([suffix] if suffix else ["", "_l", "_r"]) if b + s in joints]
                share = bone_share(bones, weights, ids)
                segment = Segment(name, joints[start + suffix if start + suffix in joints else start][1],
                                  joints[end + suffix if end + suffix in joints else end][1], share, knots, symmetric, side, vertices)
                self.segments.append((segment, first))
            for channel in channels:
                self.names += [f"{name}.{channel}.{k}" for k in range(knots)]
                self.ranges += [SEGMENT_RANGES.get(name, PARAMETER_RANGE)] * knots
                self.blocks.append((first + channels.index(channel) * knots, knots))
            columns += len(channels) * knots
        self.bust = None
        if bust is not None:
            wall, tissue, bust_ranges = bust
            torso_share = bone_share(bones, weights, [joints[b][0] for b in self.torso_bone_names(joints)])
            self.bust = BustRegion(vertices, wall, tissue, torso_share)
            self.bust_first = columns
            for channel in BUST_CHANNELS:
                self.names.append(f"bust.{channel}")
                self.ranges.append(bust_ranges[channel])
            columns += len(BUST_CHANNELS)
        self.masses = None
        self.sculpt = np.zeros((self.count, 3))
        if muscles is not None:
            faces, parts, ranges, feminine = muscles
            positions = {name: position for name, (_, position) in joints.items()}
            head_share = bone_share(bones, weights, [joints["head"][0]])
            self.masses = body_masses.MassField(vertices, faces, parts, positions, head_share, ranges, feminine)
            self.mass_first = columns
            self.names += self.masses.names
            self.ranges += self.masses.ranges
            columns += len(self.masses.names)
            self.sculpt = self.masses.sculpt()
        self.parameters = columns
        self.lower, self.upper = np.array(self.ranges).T
        self.jacobian = self.build_jacobian(vertices)
        self.core = sum(segment.share for segment, _ in self.segments) > CORE_SHARE

    @staticmethod
    def torso_bone_names(joints):
        return [b + s for b in TORSO_BONES for s in ("", "_l", "_r") if b + s in joints]

    def build_jacobian(self, vertices):
        rows, cols, values = [], [], []
        vertex_rows = np.arange(self.count) * 3

        def add(column, displacement):
            for axis in range(3):
                value = displacement[:, axis]
                used = np.abs(value) > 1e-9
                rows.append(vertex_rows[used] + axis)
                cols.append(np.full(used.sum(), column))
                values.append(value[used])

        for segment, first in self.segments:
            for c, block in enumerate(segment.columns(vertices, self.bust)):
                knots = block.shape[1]
                for k in range(knots):
                    add(first + c * knots + k, block[:, k])
        if self.bust is not None:
            for c, displacement in enumerate(self.bust.columns()):
                add(self.bust_first + c, displacement)
        if self.masses is not None:
            for c, displacement in enumerate(self.masses.columns()):
                add(self.mass_first + c, displacement)
        return sparse.coo_matrix((np.concatenate(values), (np.concatenate(rows), np.concatenate(cols))),
                                 shape=(self.count * 3, self.parameters)).tocsr()

    def smoothness(self):
        rows = []
        for first, knots in self.blocks:
            for k in range(1, knots - 1):
                row = np.zeros(self.parameters)
                row[first + k - 1:first + k + 2] = [1.0, -2.0, 1.0]
                rows.append(row)
        return np.array(rows)

    def clamped(self, parameters):
        return np.clip(parameters, self.lower, self.upper)

    def offsets(self, parameters):
        return (self.jacobian @ parameters).reshape(self.count, 3) + self.sculpt
