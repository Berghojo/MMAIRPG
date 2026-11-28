"""Rear contour and bust form of the female concept body fit (used by tools/fit_concept_body.py).

The contour is the distance of the rear silhouette behind the thigh axis in percent of stature, by height below the
crown. Its targets keep the high, round glute of the silhouette fit before the body masses: a lumbar curve into one
apex near 46 percent and an undercurve into the thigh. `RearField` moves the back of the trunk in z until the side
views match, strongest over each lobe, fading towards the outer hip, with the fold under the lobe curving upwards to the
side and a soft central cleft. `FeminineForm` combines it with the bust refinement of tools/bust_form.py.
"""
import numpy as np
from scipy.interpolate import PchipInterpolator

import bust_form
import torso_widths
from body_masses import SkinGraph, smoothstep
from muscle_anatomy import LEG_L, LEG_R, TORSO

FEMININE_REAR = {34: 1.1, 36: 1.3, 38: 1.45, 40: 1.8, 41: 2.7, 42: 3.8, 44: 5.8, 46: 6.0, 48: 5.6, 49: 4.9, 50: 4.0,
                 51: 3.2, 52: 2.6, 54: 2.8, 56: 2.85, 58: 2.7}
THIGH_AXIS_PERCENT = 72.0
CHEST_PERCENT = 27.0
ROWS_AROUND = 2
MAX_REAR_ERROR = 1.5
MAX_REAR_SHIFT = 0.04
REAR_RELAX = 0.7
TRUNK_SHARE = 0.9
FADE_BEYOND = 3.0
OUTER_HIP_FADE = (0.72, 1.12)
CHEEK_RISE = (0.0, 0.4)
MEDIAL_SHARE = 0.6
FOLD_RISE = 0.02
CLEFT_DEPTH = 0.006
CLEFT_HALF_WIDTH = 0.028
CLEFT_BAND = (40.0, 44.0, 50.0, 54.0)


def row_edges(mask, row):
    filled = np.flatnonzero(mask[row])
    return filled[0], filled[-1]


def rear_profile(mask, levels, rows_around=ROWS_AROUND):
    rows = np.flatnonzero(mask.any(1))
    top, height = rows[0], rows[-1] - rows[0] + 1
    left, right = row_edges(mask, top + int(THIGH_AXIS_PERCENT / 100 * height))
    axis = 0.5 * (left + right)
    chest_left, chest_right = row_edges(mask, top + int(CHEST_PERCENT / 100 * height))
    rear_is_left = chest_right - axis > axis - chest_left
    contour = []
    for level in levels:
        centre = top + int(level / 100 * height)
        edges = np.array([row_edges(mask, row) for row in range(centre - rows_around, centre + rows_around + 1)])
        contour.append(axis - edges[:, 0].mean() if rear_is_left else edges[:, 1].mean() - axis)
    return 100 * np.array(contour) / height


def rear_error(measured):
    wanted = np.array([FEMININE_REAR[level] for level in sorted(FEMININE_REAR)])
    return np.clip(measured - wanted, -MAX_REAR_ERROR, MAX_REAR_ERROR)


class RearField:
    def __init__(self, vertices, faces, parts):
        self.vertices = vertices
        trunk_share = np.clip(parts[:, [TORSO, LEG_L, LEG_R]].sum(1), 0, 1)
        self.movable = SkinGraph(vertices, faces).smoothed(trunk_share)
        trunk = trunk_share > TRUNK_SHARE
        middle, back = torso_widths.depth_extent(vertices, trunk)
        self.rear = smoothstep(0.0, 1.0, (middle - vertices[:, 2]) / np.maximum(middle - back, 1e-3))
        self.lateral = np.abs(vertices[:, 0]) / torso_widths.FlankField.half_width(vertices, trunk)
        cheek = MEDIAL_SHARE + (1 - MEDIAL_SHARE) * smoothstep(*CHEEK_RISE, self.lateral)
        self.lobe = cheek * (1 - smoothstep(*OUTER_HIP_FADE, self.lateral))

    def contour_shift(self, change, crown, stature):
        levels = np.array(sorted(FEMININE_REAR), float)
        heights = crown - levels / 100 * stature
        fade = FADE_BEYOND / 100 * stature
        knots = np.concatenate([[heights[-1] - fade], heights[::-1], [heights[0] + fade]])
        curve = PchipInterpolator(knots, np.concatenate([[0.0], change[::-1], [0.0]]), extrapolate=False)
        return np.nan_to_num(curve(self.vertices[:, 1] - FOLD_RISE * stature * self.lateral ** 2))

    def cleft(self, crown, stature):
        percent = 100 * (crown - self.vertices[:, 1]) / stature
        start, full, end, gone = CLEFT_BAND
        band = smoothstep(start, full, percent) * (1 - smoothstep(end, gone, percent))
        return CLEFT_DEPTH * band * (1 - smoothstep(0.0, CLEFT_HALF_WIDTH, np.abs(self.vertices[:, 0])))

    def offsets(self, change, crown, stature):
        moved = np.zeros_like(self.vertices)
        forward = self.cleft(crown, stature) - self.contour_shift(change, crown, stature) * self.lobe
        moved[:, 2] = forward * self.rear * self.movable
        return moved


class FeminineForm:
    def __init__(self, vertices, flat, faces, parts, crown, stature):
        self.crown, self.stature = crown, stature
        self.rear = RearField(vertices, faces, parts)
        self.bust = bust_form.BustForm(vertices, flat, faces, parts, crown, stature)
        self.rear_change = np.zeros(len(FEMININE_REAR))
        self.rear_limits = np.full(len(FEMININE_REAR), MAX_REAR_SHIFT)
        self.bust_levels = [int(level) for level in self.bust.levels]
        self.rear_levels = sorted(FEMININE_REAR)

    def contour_levels(self):
        return self.bust_levels + self.rear_levels

    def split_contours(self, front, rear):
        return front[:len(self.bust_levels)], rear[len(self.bust_levels):]

    def update(self, front_contour, rear_contour_values):
        error = torso_widths.correction_step(rear_error(rear_contour_values), self.rear_change, self.rear_limits)
        self.rear_change = np.clip(self.rear_change - REAR_RELAX * error / 100 * self.stature, -self.rear_limits, self.rear_limits)
        self.bust.update(front_contour)

    def offsets(self):
        return self.rear.offsets(self.rear_change, self.crown, self.stature) + self.bust.offsets()
