"""Female bust refinement of the concept body fit (used by tools/fit_concept_body.py).

Keeps the fitted bust of the body morphs (volume, size, firmness, cleavage) and only refines it. The cup, the difference
between the fitted body and the same body with a flat chest, is smoothed over the skin so the apex is round instead of
conical and the fold under the mound is soft, then scaled to most of its peak projection, since the dome adds volume around the apex. The mound is lifted by about one
percent of stature. The upper pole is filled forward over each breast column, clear of the jugular notch, until the side contour rises on every
row from the pit of the neck into the apex along a smooth ramp that ends flat at the apex.
"""
import numpy as np
from scipy.interpolate import PchipInterpolator

import torso_widths
from body_masses import SkinGraph, smoothstep
from muscle_anatomy import TORSO

CONTOUR_LEVELS = tuple(range(14, 32))
RAMP_START_LEVEL = 17
RAMP_START_SLOPE = 0.9
CUP_BLUR_PASSES = 2
APEX_BASE_SLOPE = 1.0
APEX_PROJECTION_SHARE = 0.8
LIFT_SHARE = 0.01
LIFT_LEVELS = (14.0, 20.0, 31.0, 38.0)
LIFT_SIDE_FADE = (0.13, 0.2)
LIFT_DEPTH_FADE = (-0.04, 0.02)
LIFT_BLUR_PASSES = 2
COLUMN_EDGES = (0.035, 0.085)
NOTCH_EDGES = (0.015, 0.045)
FACING_EDGES = (0.2, 0.55)
FRONT_EDGES = (0.0, 0.02)
TORSO_SHARE = 0.5
FILL_RELAX = 0.8
FILL_BLUR_PASSES = 2
MAX_FILL = 0.03


def nipple_vertices(vertices, torso):
    tips = []
    for side in (1.0, -1.0):
        candidates = np.flatnonzero((np.sign(vertices[:, 0]) == side) & (torso > TORSO_SHARE))
        tips.append(candidates[np.argmax(vertices[candidates, 2])])
    return tips


def flat_topped_rise(t, start_slope):
    return start_slope * (t - 2 * t ** 2 + t ** 3) + 3 * t ** 2 - 2 * t ** 3


def ramp(start_level, start_value, apex_level, apex_value, levels):
    span = apex_level - start_level
    t = np.clip((np.asarray(levels, float) - start_level) / span, 0.0, 1.0)
    rise = max(apex_value - start_value, 1e-6)
    return start_value + rise * flat_topped_rise(t, RAMP_START_SLOPE * span / rise)


class BustForm:
    def __init__(self, vertices, flat, faces, parts, crown, stature):
        self.vertices, self.crown, self.stature = vertices, crown, stature
        torso = parts[:, TORSO]
        self.graph = SkinGraph(vertices, faces)
        middle = torso_widths.depth_extent(vertices, torso > TORSO_SHARE)[0]
        front = smoothstep(*FRONT_EDGES, vertices[:, 2] - middle)
        facing = smoothstep(*FACING_EDGES, self.graph.normals[self.graph.welded][:, 2])
        nipple_x = np.abs(vertices[nipple_vertices(vertices, torso), 0]).mean()
        column = 1 - smoothstep(*COLUMN_EDGES, np.abs(np.abs(vertices[:, 0]) - nipple_x))
        column *= smoothstep(*NOTCH_EDGES, np.abs(vertices[:, 0]))
        self.fill_weight = self.blurred(column * front * facing * torso, FILL_BLUR_PASSES)
        self.base = flat + self.rounded_cup(vertices - flat) + self.lift(middle, torso) - vertices
        self.levels = np.array(CONTOUR_LEVELS, float)
        self.fill = np.zeros(len(self.levels))
        self.target = None

    def blurred(self, values, passes):
        for _ in range(passes):
            values = self.graph.smoothed(values)
        return values

    def rounded_cup(self, cup):
        smooth = self.blurred(cup, CUP_BLUR_PASSES)
        share = np.clip(smooth[:, 2] / smooth[:, 2].max(), 0.0, 1.0)
        domed = flat_topped_rise(share, APEX_BASE_SLOPE)
        gain = np.where(share > 0, domed / np.maximum(share, 1e-6), APEX_BASE_SLOPE)
        return smooth * (gain * APEX_PROJECTION_SHARE * cup[:, 2].max() / smooth[:, 2].max())[:, None]

    def lift(self, middle, torso):
        level = 100 * (self.crown - self.vertices[:, 1]) / self.stature
        top, full, last, gone = LIFT_LEVELS
        band = smoothstep(top, full, level) * (1 - smoothstep(last, gone, level))
        side = 1 - smoothstep(*LIFT_SIDE_FADE, np.abs(self.vertices[:, 0]))
        front = smoothstep(*LIFT_DEPTH_FADE, self.vertices[:, 2] - middle)
        moved = np.zeros_like(self.vertices)
        moved[:, 1] = LIFT_SHARE * self.stature * self.blurred(band * side * front * torso, LIFT_BLUR_PASSES)
        return moved

    def height_at(self, level):
        return self.crown - level / 100 * self.stature

    def ramp_target(self, measured):
        apex = int(np.argmax(measured))
        start = int(np.searchsorted(self.levels, RAMP_START_LEVEL))
        target = measured.copy()
        rows = slice(start, apex + 1)
        target[rows] = np.maximum(measured[rows], ramp(self.levels[start], measured[start], self.levels[apex], measured[apex], self.levels[rows]))
        return target

    def start(self, measured):
        self.target = self.ramp_target(measured)

    def update(self, measured):
        error = (self.target - measured) / 100 * self.stature
        self.fill = np.clip(self.fill + FILL_RELAX * error, 0.0, MAX_FILL)

    def fill_curve(self):
        heights = self.height_at(self.levels)
        curve = PchipInterpolator(heights[::-1], self.fill[::-1], extrapolate=False)
        return np.nan_to_num(curve(self.vertices[:, 1] + self.base[:, 1]))

    def offsets(self):
        moved = self.base.copy()
        moved[:, 2] += self.fill_curve() * self.fill_weight
        return moved
