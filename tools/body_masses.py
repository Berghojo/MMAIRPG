"""Bone-anchored muscle masses for the concept body fit (used by tools/body_segments.py).

The cross-section profiles scale whole segments; the forms that make a body read as muscular sit on top of them. Every
mass is a smooth dome placed relative to the rig (tools/muscle_anatomy.py bellies on the limbs and torso, tubes between
landmarks round the neck and shoulder girdle) and moves the skin along its smoothed normal, so it is linear in its
bounded amount and rides with the skeleton. Fitted masses (`FITTED_MASSES`, limits per gender) follow the silhouettes:
trapezius, deltoid heads, pectoral, latissimus, biceps, triceps, forearm, glute, hip arch, quadriceps, hamstrings, calf.
`hals.neigung` tilts the neck by moving its base and collar back while the head stays put. Landmarks the silhouette cannot see
(pit of the neck, clavicle, sternocleidomastoid, acromion, scapular spine, lower trapezius) are fixed sculpted forms
with a height per gender (`sculpt`).
"""
from dataclasses import dataclass

import numpy as np
from scipy import sparse
from scipy.spatial import cKDTree

import muscle_anatomy as anatomy
from muscle_anatomy import Belly

MASS_UNIT = 0.1
NORMAL_SMOOTHING_STEPS = 6
MASS_SMOOTHING_STEPS = 3
SMOOTHING_BLEND = 0.6
WELD_PRECISION = 1e5
MIDLINE = 0.006
TUBE_PLATEAU = 0.15
HEAD_CORE_SHARE = 0.95
BELOW_CHIN = 0.012
FEMININE_SCULPT = 1
MASCULINE_SCULPT = 0
BACK = np.array([0.0, 0.0, -1.0])
UP = np.array([0.0, 1.0, 0.0])
TRAPEZIUS_REACH_BELOW = 0.09
TRAPEZIUS_REACH_ABOVE = 0.085
TRAPEZIUS_FRONT_EDGE = (0.008, 0.05)
NECK_SIDE_BAND = (0.015, 0.035)
TRAPEZIUS_NAPE_CLEARANCE = 1.2
TRAPEZIUS_AT_SPINE = 0.35
TRAPEZIUS_SLOPE_POWER = 1.4
NECK_BASE_RADII = np.array([0.13, 0.14, 0.16])
NECK_BASE_PLATEAU = 0.25

ARMPIT_ARM_SHARE = (0.3, 0.7)
ARMPIT_RADIUS = 0.05
ARMPIT_SEAM_HEIGHT = 0.06
ARMPIT_PLATEAU = 0.3
ARMPIT_STEPS = 16
ARMPIT_TORSO_SHARE = 0.2
ARMPIT_TISSUE_EDGES = (0.004, 0.02)
MASS_ARMPIT_CLEARANCE = (0.01, 0.055)
ARMPIT_FOLD_DEGREES = 80.0
ARMPIT_UNFOLD_STEPS = 60

UNIT_HEIGHT = (1000.0, 1000.0)
TORSO_LEGS = "legs"
ARM_TORSO = "torso"


def unit_belly(region, around, along, size, parts="", turn=0.0, sharpness=2.0):
    return Belly(region, around, along, size, UNIT_HEIGHT, sharpness=sharpness, turn=turn, parts=parts)


FITTED_MASSES = {
    "delta.vorn": [unit_belly("upperarm", 35.0, 0.23, (0.17, 0.15, 0.30, 0.23), ARM_TORSO)],
    "delta.mitte": [unit_belly("upperarm", 90.0, 0.25, (0.17, 0.17, 0.30, 0.25), ARM_TORSO)],
    "delta.hinten": [unit_belly("upperarm", 145.0, 0.23, (0.15, 0.17, 0.30, 0.23), ARM_TORSO)],
    "bizeps": [unit_belly("upperarm", 0.0, 0.58, (0.22, 0.20, 0.34, 0.30))],
    "trizeps": [unit_belly("upperarm", -140.0, 0.42, (0.18, 0.16, 0.34, 0.30)),
                unit_belly("upperarm", 130.0, 0.40, (0.16, 0.18, 0.30, 0.30))],
    "unterarm": [unit_belly("forearm", 70.0, 0.22, (0.16, 0.16, 0.26, 0.36)),
                 unit_belly("forearm", -40.0, 0.28, (0.20, 0.18, 0.28, 0.36)),
                 unit_belly("forearm", 125.0, 0.30, (0.14, 0.14, 0.28, 0.34))],
    "brustmuskel": [unit_belly("torso", 34.0, 0.69, (0.18, 0.20, 0.16, 0.18), turn=-12.0)],
    "latissimus": [unit_belly("torso", 118.0, 0.52, (0.12, 0.15, 0.30, 0.16), turn=-25.0)],
    "gesaess": [unit_belly("torso", 150.0, -0.06, (0.16, 0.16, 0.14, 0.18), TORSO_LEGS)],
    "hueftbogen": [unit_belly("torso", 95.0, 0.04, (0.14, 0.14, 0.12, 0.16), TORSO_LEGS)],
    "quadrizeps": [unit_belly("thigh", 5.0, 0.45, (0.22, 0.22, 0.42, 0.42)),
                   unit_belly("thigh", 65.0, 0.50, (0.14, 0.18, 0.42, 0.40))],
    "beinbeuger": [unit_belly("thigh", 180.0, 0.50, (0.24, 0.24, 0.40, 0.38))],
    "wade": [unit_belly("shin", -145.0, 0.28, (0.12, 0.12, 0.24, 0.16)),
             unit_belly("shin", 145.0, 0.25, (0.10, 0.12, 0.20, 0.14))],
}

MASCULINE_RANGES = {
    "trapez": (0.10, 0.40), "delta.vorn": (0.06, 0.30), "delta.mitte": (0.10, 0.24), "delta.hinten": (0.06, 0.30),
    "bizeps": (0.05, 0.18), "trizeps": (0.05, 0.18), "unterarm": (0.03, 0.12), "brustmuskel": (0.05, 0.18),
    "latissimus": (-0.08, 0.18), "gesaess": (0.04, 0.20), "hueftbogen": (-0.10, 0.10), "quadrizeps": (0.05, 0.20),
    "beinbeuger": (0.04, 0.18), "wade": (0.05, 0.16), "hals.neigung": (0.0, 0.25),
}
FEMININE_RANGES = {
    "trapez": (0.04, 0.24), "delta.vorn": (0.02, 0.14), "delta.mitte": (0.04, 0.18), "delta.hinten": (0.02, 0.14),
    "bizeps": (0.01, 0.07), "trizeps": (0.01, 0.07), "unterarm": (0.0, 0.05), "brustmuskel": (0.0, 0.0),
    "latissimus": (-0.05, 0.07), "gesaess": (0.02, 0.30), "hueftbogen": (-0.10, 0.16), "quadrizeps": (0.02, 0.12),
    "beinbeuger": (0.01, 0.10), "wade": (0.02, 0.09), "hals.neigung": (0.0, 0.20),
}
LOWER_TRAPEZIUS = Belly("torso", 168.0, 0.72, (0.06, 0.10, 0.22, 0.16), (1000.0, 1000.0))
LOWER_TRAPEZIUS_MM = (5.0, 2.5)


@dataclass(frozen=True)
class Tube:
    start: str
    end: str
    radius: tuple
    height_mm: tuple


SCULPTED_TUBES = [
    Tube("mastoid", "notch_side", (0.018, 0.015), (5.0, 2.5)),
    Tube("notch_side", "acromion_front", (0.016, 0.016), (4.5, 3.0)),
    Tube("notch", "notch", (0.024, 0.024), (-6.0, -4.0)),
    Tube("acromion", "acromion", (0.024, 0.024), (2.5, 1.5)),
    Tube("acromion_back", "scapula_inner", (0.016, 0.014), (2.5, 1.2)),
]


def smoothstep(low, high, x):
    t = np.clip((x - low) / (high - low), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def tube_weight(points, start, end, radius):
    axis = end - start
    span = axis @ axis
    t = np.zeros(len(points)) if span < 1e-12 else np.clip((points - start) @ axis / span, 0.0, 1.0)
    reach = radius[0] + (radius[1] - radius[0]) * t
    distance = np.linalg.norm(points - (start + t[:, None] * axis), axis=1)
    return 1 - smoothstep(TUBE_PLATEAU, 1.0, distance / reach)


class SkinGraph:
    def __init__(self, vertices, faces):
        keys = np.round(vertices * WELD_PRECISION).astype(np.int64)
        _, self.first, self.welded = np.unique(keys, axis=0, return_index=True, return_inverse=True)
        self.welded = self.welded.reshape(-1)
        corners = self.welded[faces]
        rows = np.concatenate([corners[:, 0], corners[:, 1], corners[:, 2]])
        cols = np.concatenate([corners[:, 1], corners[:, 2], corners[:, 0]])
        count = len(self.first)
        adjacency = sparse.coo_matrix((np.ones(len(rows)), (rows, cols)), shape=(count, count)).tocsr()
        adjacency = ((adjacency + adjacency.T) > 0).astype(float)
        degree = np.maximum(np.asarray(adjacency.sum(1)).ravel(), 1.0)
        self.average = sparse.diags(1.0 / degree) @ adjacency
        self.normals = self.smooth_normals(vertices, corners)

    def smooth_normals(self, vertices, corners):
        points = vertices[self.first]
        face_normals = np.cross(points[corners[:, 1]] - points[corners[:, 0]], points[corners[:, 2]] - points[corners[:, 0]])
        normals = np.zeros_like(points)
        for k in range(3):
            np.add.at(normals, corners[:, k], face_normals)
        for _ in range(NORMAL_SMOOTHING_STEPS):
            normals = (1 - SMOOTHING_BLEND) * normals + SMOOTHING_BLEND * (self.average @ normals)
        return normals / np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-12)

    def smoothed(self, values):
        merged = values[self.first]
        for _ in range(MASS_SMOOTHING_STEPS):
            merged = (1 - SMOOTHING_BLEND) * merged + SMOOTHING_BLEND * (self.average @ merged)
        return merged[self.welded]

    def displacement(self, height):
        return self.smoothed(height)[:, None] * self.normals[self.welded]


def armpit_seam(folded, parts):
    arm_share = parts[:, [anatomy.ARM_L, anatomy.ARM_R]].sum(1)
    low, high = ARMPIT_ARM_SHARE
    seam = folded[(arm_share > low) & (arm_share < high) & (parts[:, anatomy.TORSO] > ARMPIT_TORSO_SHARE)]
    return seam[seam[:, 1] < seam[:, 1].min() + ARMPIT_SEAM_HEIGHT]


def distance_to_armpit(vertices, parts):
    folded = np.column_stack([np.abs(vertices[:, 0]), vertices[:, 1], vertices[:, 2]])
    return cKDTree(armpit_seam(folded, parts)).query(folded)[0]


class ArmpitRelaxer:
    def __init__(self, vertices, faces, parts, breast_tissue):
        self.graph = SkinGraph(vertices, faces)
        near = 1 - smoothstep(ARMPIT_PLATEAU, 1.0, distance_to_armpit(vertices, parts) / ARMPIT_RADIUS)
        off_breast = 1 - smoothstep(*ARMPIT_TISSUE_EDGES, breast_tissue)
        self.blend = SMOOTHING_BLEND * (near * off_breast)[self.graph.first][:, None]
        self.in_armpit = near[self.graph.first] > 0
        self.corners = self.graph.welded[faces]
        self.edge_ends, self.edge_faces = self.shared_edges(self.corners)

    @staticmethod
    def shared_edges(corners):
        edges = np.sort(np.concatenate([corners[:, [0, 1]], corners[:, [1, 2]], corners[:, [2, 0]]]), axis=1)
        owners = np.tile(np.arange(len(corners)), 3)
        order = np.lexsort((edges[:, 1], edges[:, 0]))
        edges, owners = edges[order], owners[order]
        shared = (edges[1:] == edges[:-1]).all(1)
        return edges[:-1][shared], np.column_stack([owners[:-1][shared], owners[1:][shared]])

    def relaxed(self, offsets):
        merged = offsets[self.graph.first]
        for _ in range(ARMPIT_STEPS):
            merged = merged + self.blend * (self.graph.average @ merged - merged)
        return merged[self.graph.welded]

    def fold_vertices(self, points):
        corners = points[self.corners]
        normals = np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0])
        normals /= np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-12)
        cosine = (normals[self.edge_faces[:, 0]] * normals[self.edge_faces[:, 1]]).sum(1)
        folded = np.unique(self.edge_ends[cosine < np.cos(np.radians(ARMPIT_FOLD_DEGREES))])
        return folded[self.in_armpit[folded]]

    def unfolded(self, rest, offsets):
        merged = offsets[self.graph.first]
        base = rest[self.graph.first]
        for _ in range(ARMPIT_UNFOLD_STEPS):
            folded = self.fold_vertices(base + merged)
            if folded.size == 0:
                break
            points = base + merged
            merged[folded] += SMOOTHING_BLEND * ((self.graph.average @ points)[folded] - points[folded])
        return merged[self.graph.welded]


def nearest_skin(vertices, point):
    return vertices[np.argmin(np.linalg.norm(vertices - point, axis=1))]


def chin_height(vertices, joints, head_share):
    face = (head_share > HEAD_CORE_SHARE) & (vertices[:, 2] > joints["head"][2])
    return vertices[face, 1].min()


def pit_of_neck(vertices, joints, head_share):
    low, high = joints["chest"][1], joints["head"][1]
    axis_z = np.interp(vertices[:, 1], [low, high], [joints["chest"][2], joints["head"][2]])
    front = (np.abs(vertices[:, 0]) < MIDLINE) & (vertices[:, 2] > axis_z)
    below_chin = vertices[:, 1] < chin_height(vertices, joints, head_share) - BELOW_CHIN
    near_neck = front & (vertices[:, 1] > joints["shoulder_l"][1] - 0.06) & below_chin
    candidates = vertices[near_neck]
    return candidates[np.argmin(candidates[:, 2])]


def side_landmarks(vertices, joints, notch):
    head, neck, arm = joints["head"], joints["neck"], joints["upperarm_l"]
    on_skin = lambda offset_from, offset: nearest_skin(vertices, offset_from + np.array(offset))
    return {
        "notch": notch,
        "notch_side": nearest_skin(vertices, notch + np.array([0.016, 0.002, -0.002])),
        "mastoid": on_skin(head, (0.056, -0.012, -0.036)),
        "acromion": on_skin(arm, (-0.008, 0.038, -0.012)),
        "acromion_front": on_skin(arm, (-0.018, 0.030, 0.038)),
        "acromion_back": on_skin(arm, (-0.015, 0.022, -0.06)),
        "scapula_inner": on_skin(neck, (0.075, -0.085, -0.095)),
    }


def mirrored(point):
    return point * np.array([-1.0, 1.0, 1.0])


class MassField:
    def __init__(self, vertices, faces, parts, joints, head_share, ranges, feminine):
        self.graph = SkinGraph(vertices, faces)
        self.vertices = vertices
        self.parts = parts
        self.joints = joints
        self.head_share = head_share
        self.regions = anatomy.build_regions(vertices, parts, joints)
        notch = pit_of_neck(vertices, joints, head_share)
        self.landmarks = side_landmarks(vertices, joints, notch)
        self.names = list(ranges)
        self.ranges = [ranges[name] for name in self.names]
        self.sculpt_index = FEMININE_SCULPT if feminine else MASCULINE_SCULPT
        self.armpit_clearance = smoothstep(*MASS_ARMPIT_CLEARANCE, distance_to_armpit(vertices, parts))

    def belly_height(self, bellies):
        return anatomy.relief(self.vertices, self.parts, self.regions, bellies, anatomy.MASCULINE) * self.armpit_clearance

    def tube_height(self, start, end, radius):
        right = tube_weight(self.vertices, self.landmarks[start], self.landmarks[end], radius)
        left = tube_weight(self.vertices, mirrored(self.landmarks[start]), mirrored(self.landmarks[end]), radius)
        hands = self.parts[:, [anatomy.HAND_L, anatomy.HAND_R]].sum(1)
        return np.maximum(right, left) * (1 - hands) * (1 - self.head_share)

    def shoulder_top_at_neck(self, neck_x):
        lateral = np.abs(self.vertices[:, 0])
        low, high = NECK_SIDE_BAND
        beside_neck = (lateral > neck_x + low) & (lateral < neck_x + high) & (self.head_share < 0.5)
        return self.vertices[beside_neck, 1].max()

    def trapezius(self):
        neck_x = abs(self.landmarks["mastoid"][0])
        acromion = self.landmarks["acromion"]
        toward_shoulder = np.clip((np.abs(self.vertices[:, 0]) - neck_x) / (acromion[0] - neck_x), 0.0, 1.0)
        neck_top = self.shoulder_top_at_neck(neck_x)
        slope_line = neck_top + toward_shoulder * (acromion[1] - neck_top)
        above_line = self.vertices[:, 1] - slope_line
        vertical = smoothstep(-TRAPEZIUS_REACH_BELOW, 0.0, above_line) * (1 - smoothstep(0.0, TRAPEZIUS_REACH_ABOVE, above_line))
        behind_pit = self.landmarks["notch"][2] - self.vertices[:, 2]
        depth = smoothstep(*TRAPEZIUS_FRONT_EDGE, behind_pit)
        off_spine = smoothstep(0.0, TRAPEZIUS_NAPE_CLEARANCE * neck_x, np.abs(self.vertices[:, 0]))
        beside_spine = TRAPEZIUS_AT_SPINE + (1 - TRAPEZIUS_AT_SPINE) * off_spine
        hands = self.parts[:, [anatomy.HAND_L, anatomy.HAND_R]].sum(1)
        return (1 - toward_shoulder) ** TRAPEZIUS_SLOPE_POWER * vertical * depth * beside_spine * (1 - hands) * (1 - self.head_share)

    def trapezius_column(self):
        return self.graph.smoothed(self.trapezius())[:, None] * UP

    def neck_tilt(self):
        head_y, neck_y = self.joints["head"][1], self.joints["neck"][1]
        towards_base = 1 - smoothstep(neck_y, head_y, self.vertices[:, 1])
        distance = np.linalg.norm((self.vertices - self.joints["neck"]) / NECK_BASE_RADII, axis=1)
        collar = 1 - smoothstep(NECK_BASE_PLATEAU, 1.0, distance)
        return self.graph.smoothed(collar * towards_base * (1 - self.head_share))[:, None] * BACK

    def column(self, name):
        if name == "hals.neigung":
            return MASS_UNIT * self.neck_tilt()
        if name == "trapez":
            return MASS_UNIT * self.trapezius_column()
        return MASS_UNIT * self.graph.displacement(self.belly_height(FITTED_MASSES[name]))

    def columns(self):
        return [self.column(name) for name in self.names]

    def sculpt(self):
        height = 1e-3 * LOWER_TRAPEZIUS_MM[self.sculpt_index] * self.belly_height([LOWER_TRAPEZIUS])
        for tube in SCULPTED_TUBES:
            height = height + 1e-3 * tube.height_mm[self.sculpt_index] * self.tube_height(tube.start, tube.end, tube.radius)
        return self.graph.displacement(height)
