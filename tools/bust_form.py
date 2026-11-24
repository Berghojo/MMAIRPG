"""Anatomical female bust of the concept body fit (used by tools/fit_concept_body.py).

Replaces the conical morph-target mound. The flat-chest body is the chart: a smooth in-plane warp carries the nipple and
the painted skin to its place, lateral to the midclavicular line and high on the chest, and a thin-plate surface through
the skin around the breast tissue rebuilds the ribcage under the mound, so the upper chest runs without a shelf. On that wall sits one dome per side, a power of one
minus the squared elliptical radius around the nipple, so the apex stays round and the mound fades tangentially from the
sternal edge to the midaxillary line with a soft axillary tail. Only its height follows the measured apex. A soft inframammary fold is
strongest under the centre of the mound and fades towards the sternum and the side.
"""
import numpy as np
from scipy.interpolate import PchipInterpolator, RBFInterpolator

import body_masses
import torso_widths
from body_masses import SkinGraph, smoothstep
from muscle_anatomy import HEAD, TORSO

FEMININE_BUST_CONTOUR = {17: 3.8, 18: 5.0, 19: 6.2, 20: 7.4, 21: 8.5, 22: 9.5, 23: 10.3, 24: 10.6, 25: 10.1, 26: 9.3,
                         27: 8.6, 28: 8.2, 29: 8.1, 30: 8.0, 31: 7.9}
APEX_LEVELS = (23, 24)
UPPER_POLE_POWER = 1.35
LOWER_POLE_POWER = 1.25
NIPPLE_LEVEL = 23.2
MOUND_TOP_LEVEL = 16.6
MOUND_BOTTOM_LEVEL = 29.0
CHEST_PATCH_LEVEL = 24.0
CHEST_PATCH_HALF_LEVELS = 7.5
CHEST_PATCH_HALF_WIDTH = 0.165
CHEST_PATCH_BLEND = (0.76, 1.04)
WALL_ANCHOR_RING = (1.08, 1.75)
WALL_SMOOTHING = 1e-5
ANCHOR_PRECISION = 1e4
NIPPLE_CLAVICLE_SHARE = 0.52
STERNAL_EDGE = 0.012
LATERAL_EDGE = 0.15
AXILLARY_TAIL = 0.25
WARP_SIDE = 0.175
WARP_IDENTITY_REACH = 0.1
WARP_LEVELS = (17.0, 34.5)
WARP_SIDE_FADE = (0.10, 0.20)
WARP_DEPTH_FADE = (-0.08, 0.0)
FRONT_EDGES = (0.0, 0.02)
WALL_BLUR_PASSES = 2
OFFSET_BLUR_PASSES = 2
FACING_EDGES = (0.25, 0.6)
CENTRAL_CHEST_FADE = (0.10, 0.145)
TISSUE_EDGES = (0.001, 0.008)
FOLD_DEPTH = 0.004
FOLD_WIDTH = 0.16
FOLD_LOWER_EDGES = (0.25, 0.85)
TORSO_SHARE = 0.5
DOME_RELAX = 0.6
POLE_BLEND = 0.6
RING_LIMIT = 3.0


def nipple_vertices(vertices, torso):
    tips = []
    for side in (1.0, -1.0):
        candidates = np.flatnonzero((np.sign(vertices[:, 0]) == side) & (torso > TORSO_SHARE))
        tips.append(candidates[np.argmax(vertices[candidates, 2])])
    return tips


class BustForm:
    def __init__(self, vertices, flat, faces, tissue, parts, joints, crown, stature):
        self.crown, self.stature = crown, stature
        self.torso = parts[:, TORSO]
        notch = body_masses.pit_of_neck(vertices, joints, parts[:, HEAD])
        acromion = body_masses.side_landmarks(vertices, joints, notch)["acromion"]
        self.nipple_x = NIPPLE_CLAVICLE_SHARE * abs(acromion[0])
        self.nipple_y = self.height_at(NIPPLE_LEVEL)
        trunk = self.torso > TORSO_SHARE
        middle = torso_widths.depth_extent(vertices, trunk)[0]
        self.graph = SkinGraph(flat, faces)
        self.facing = smoothstep(*FACING_EDGES, self.graph.normals[self.graph.welded][:, 2])
        self.front = smoothstep(*FRONT_EDGES, vertices[:, 2] - middle)
        carried = flat + self.nipple_warp(flat, nipple_vertices(vertices, self.torso))
        carried, wall = self.rebuilt_wall(flat, carried, tissue)
        self.base = self.blurred(np.column_stack([carried[:, 0], carried[:, 1], wall]) - vertices)
        self.ring, self.lower_share, self.fold = self.dome_shape(carried)
        self.levels = np.array(sorted(FEMININE_BUST_CONTOUR), float)
        self.apex = np.isin(self.levels, APEX_LEVELS)
        self.dome_height = 0.0

    def blurred(self, offsets):
        for _ in range(OFFSET_BLUR_PASSES):
            offsets = self.graph.smoothed(offsets)
        return offsets

    def height_at(self, level):
        return self.crown - level / 100 * self.stature

    def nipple_warp(self, flat, tips):
        tip = np.abs(flat[tips]).mean(0)
        identity = [WARP_SIDE, WARP_SIDE + WARP_IDENTITY_REACH]
        reach = np.minimum(np.abs(flat[:, 0]), identity[1])
        across = PchipInterpolator([0.0, tip[0]] + identity, [0.0, self.nipple_x] + identity)(reach) - reach
        top, bottom = self.height_at(WARP_LEVELS[0]), self.height_at(WARP_LEVELS[1])
        span = np.clip(flat[:, 1], bottom, top)
        along = PchipInterpolator([bottom, tip[1], top], [bottom, self.nipple_y, top])(span) - span
        height_share = (flat[:, 1] - tip[1]) / np.where(flat[:, 1] > tip[1], top - tip[1], tip[1] - bottom)
        height_fade = (1 - np.minimum(np.abs(height_share), 1.0) ** 2) ** 2
        side_fade = 1 - smoothstep(*WARP_SIDE_FADE, np.abs(flat[:, 0]))
        carried_skin = self.torso * smoothstep(*WARP_DEPTH_FADE, flat[:, 2])
        return np.column_stack([np.sign(flat[:, 0]) * across * height_fade, along * side_fade, np.zeros(len(flat))]) * carried_skin[:, None]

    def chest_radius(self, flat):
        across = flat[:, 0] / CHEST_PATCH_HALF_WIDTH
        along = (flat[:, 1] - self.height_at(CHEST_PATCH_LEVEL)) / (CHEST_PATCH_HALF_LEVELS / 100 * self.stature)
        return np.hypot(across, along)

    def rebuilt_wall(self, flat, carried, tissue):
        radius = self.chest_radius(flat)
        anchors = (radius > WALL_ANCHOR_RING[0]) & (radius < WALL_ANCHOR_RING[1]) & (self.front > 0.5) & (self.torso > TORSO_SHARE)
        _, unique = np.unique(np.round(flat[anchors] * ANCHOR_PRECISION).astype(np.int64), axis=0, return_index=True)
        points = flat[anchors][unique]
        surface = RBFInterpolator(points[:, :2], points[:, 2], kernel="thin_plate_spline", smoothing=WALL_SMOOTHING)
        central = 1 - smoothstep(*CENTRAL_CHEST_FADE, np.abs(flat[:, 0]))
        carries_tissue = np.maximum(central, smoothstep(*TISSUE_EDGES, tissue))
        inside = (1 - smoothstep(*CHEST_PATCH_BLEND, radius)) * carries_tissue * self.front * self.facing * self.torso
        change = np.zeros(len(flat))
        moved = inside > 0
        change[moved] = inside[moved] * (surface(carried[moved, :2]) - flat[moved, 2])
        for _ in range(WALL_BLUR_PASSES):
            change = self.graph.smoothed(change)
        return carried, flat[:, 2] + change

    def dome_shape(self, carried):
        up = self.height_at(MOUND_TOP_LEVEL) - self.nipple_y
        down = self.nipple_y - self.height_at(MOUND_BOTTOM_LEVEL)
        along = carried[:, 1] - self.nipple_y
        vertical = along / np.where(along >= 0, up, down)
        across = np.abs(carried[:, 0]) - self.nipple_x
        outer = (LATERAL_EDGE - self.nipple_x) * (1 + AXILLARY_TAIL * np.maximum(vertical, 0.0))
        horizontal = across / np.where(across < 0, self.nipple_x - STERNAL_EDGE, outer)
        ring = np.minimum(np.hypot(horizontal, vertical), RING_LIMIT)
        sine = vertical / np.maximum(ring, 1e-3)
        lower_share = 1 - smoothstep(-POLE_BLEND, POLE_BLEND, sine)
        lower = smoothstep(*FOLD_LOWER_EDGES, -sine)
        fold = -FOLD_DEPTH * np.exp(-((ring - 1) / FOLD_WIDTH) ** 2) * lower
        return np.minimum(ring, 1.0), lower_share, fold

    def wanted(self):
        return np.array([FEMININE_BUST_CONTOUR[int(level)] for level in self.levels])

    def apex_error(self, measured):
        return float(np.mean((measured - self.wanted())[self.apex])) / 100 * self.stature

    def start_from_wall(self, measured):
        self.dome_height = max(-self.apex_error(measured), 0.0)

    def update(self, measured):
        self.dome_height = max(self.dome_height - DOME_RELAX * self.apex_error(measured), 0.0)

    def offsets(self):
        rise = 1 - self.ring * self.ring
        profile = (1 - self.lower_share) * rise ** UPPER_POLE_POWER + self.lower_share * rise ** LOWER_POLE_POWER
        moved = self.base.copy()
        moved[:, 2] += (self.dome_height * profile + self.fold) * self.front * self.torso
        return moved
