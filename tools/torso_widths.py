"""Front torso width targets of the concept body fit (used by tools/fit_concept_body.py).

Widths are percent of stature by height below the crown, read from the central run of the front silhouette: a smooth
line from ribcage through one waist minimum to the hip. After the silhouette fit `FlankField` moves the side walls of
the ribcage, waist and hip in x until the rendered widths match. The field is a monotone curve along the height times a
broad ramp from the midline to the flank, with masks smoothed over the skin: the breast tissue and the arms stay, the
skin of the armpit follows the torso, so a cross-section keeps its convex shape.
"""
import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.ndimage import gaussian_filter1d

from body_masses import SkinGraph, distance_to_armpit, smoothstep
from muscle_anatomy import ARM_L, ARM_R, HAND_L, HAND_R, LEG_L, LEG_R, TORSO

FEMININE_WIDTHS = {28: 13.8, 30: 12.6, 32: 12.2, 34: 12.7, 36: 13.7, 38: 15.0, 40: 16.4, 42: 17.9, 44: 19.2, 46: 20.1,
                   48: 20.6, 50: 20.7}
MASCULINE_WIDTHS = {26: 19.5, 28: 17.6, 30: 16.0, 32: 15.0, 34: 14.8, 36: 15.1, 38: 15.6, 40: 16.2, 42: 17.0, 44: 17.7,
                    46: 18.3, 48: 18.9, 50: 19.6}
FADE_BEYOND = 3.5
FLANK_EDGES = (0.0, 1.0)
TISSUE_EDGES = (0.004, 0.02)
ARM_FOLLOW_REACH = (0.04, 0.14)
TRUNK_SHARE = 0.9
MAX_ERROR_PER_PASS = 3.0
FEMININE_WAIST_TO_HIP = 0.67
ROW_SMOOTHING = 2.0
LEVEL_SMOOTHING = 0.6
MAX_WAIST_DEPTH_SCALE = 0.25
WAIST_DEPTH_REACH = 9.0
WAIST_SEARCH = (30.0, 44.0)
HIP_SEARCH = (44.0, 56.0)
FEMININE_WALL_LIMIT = 0.015
MASCULINE_WALL_LIMIT = 0.03
TOP_LEVEL_WALL_LIMIT = 0.012
HALF_WIDTH_BINS = 80
HALF_WIDTH_SMOOTHING = 1.5


def central_run(row, centre):
    filled = np.flatnonzero(row)
    if filled.size == 0:
        return None
    start = stop = filled[np.argmin(np.abs(filled - centre))]
    while start > 0 and row[start - 1]:
        start -= 1
    while stop < row.size - 1 and row[stop + 1]:
        stop += 1
    return start, stop


def figure_rows(mask):
    rows = np.flatnonzero(mask.any(1))
    top, height = rows[0], rows[-1] - rows[0] + 1
    return top, height, np.flatnonzero(mask[top:top + height // 20].any(0)).mean()


def row_widths(mask):
    top, height, head = figure_rows(mask)
    spans = [central_run(mask[y], head) for y in range(top, top + height)]
    widths_by_row = np.array([0 if span is None else span[1] - span[0] + 1 for span in spans]) * 100.0 / height
    return gaussian_filter1d(widths_by_row, ROW_SMOOTHING, mode="nearest")


def at_percent(widths_by_row, percent):
    return np.interp(np.asarray(percent) / 100, np.arange(len(widths_by_row)) / len(widths_by_row), widths_by_row)


def width_error(mask, widths):
    levels = np.array(sorted(widths), float)
    error = at_percent(row_widths(mask), levels) - np.array([widths[level] for level in sorted(widths)])
    return np.clip(error, -MAX_ERROR_PER_PASS, MAX_ERROR_PER_PASS)


def correction_step(error, change, limits):
    saturated = (np.abs(change) >= limits) & (np.sign(change) == -np.sign(error))
    return gaussian_filter1d(np.where(saturated, 0.0, error), LEVEL_SMOOTHING, mode="nearest")


def ellipse_girth(width, depth):
    a, b = width / 2, depth / 2
    h = ((a - b) / (a + b)) ** 2
    return np.pi * (a + b) * (1 + 3 * h / (10 + np.sqrt(4 - 3 * h)))


def widest_or_narrowest(front, search, pick):
    levels = np.arange(search[0], search[1], 0.25)
    return levels[pick(at_percent(front, levels))]


def waist_to_hip(front_mask, side_masks):
    front = row_widths(front_mask)
    side = np.mean([at_percent(row_widths(mask), np.arange(101.0)) for mask in side_masks], 0)
    waist = widest_or_narrowest(front, WAIST_SEARCH, np.argmin)
    hip = widest_or_narrowest(front, HIP_SEARCH, np.argmax)
    girth = [ellipse_girth(at_percent(front, level), np.interp(level, np.arange(101.0), side)) for level in (waist, hip)]
    return girth[0] / girth[1]


def wall_limits(feminine, level_count):
    limits = np.full(level_count, FEMININE_WALL_LIMIT if feminine else MASCULINE_WALL_LIMIT)
    limits[0] = min(limits[0], TOP_LEVEL_WALL_LIMIT)
    return limits


class FlankField:
    def __init__(self, vertices, faces, parts, tissue):
        self.vertices = vertices
        limbs = np.clip(parts[:, [ARM_L, ARM_R, HAND_L, HAND_R]].sum(1), 0, 1)
        beyond_armpit = smoothstep(*ARM_FOLLOW_REACH, distance_to_armpit(vertices, parts))
        free = (1 - limbs * beyond_armpit) * (1 - smoothstep(*TISSUE_EDGES, tissue))
        self.movable = SkinGraph(vertices, faces).smoothed(free)
        trunk = parts[:, [TORSO, LEG_L, LEG_R]].sum(1) > TRUNK_SHARE
        self.flank = smoothstep(*FLANK_EDGES, np.abs(vertices[:, 0]) / self.half_width(vertices, trunk))

    @staticmethod
    def half_width(vertices, body):
        low, high = vertices[body, 1].min(), vertices[body, 1].max()
        bins = np.clip(((vertices[body, 1] - low) / (high - low) * HALF_WIDTH_BINS).astype(int), 0, HALF_WIDTH_BINS - 1)
        widest = np.zeros(HALF_WIDTH_BINS)
        np.maximum.at(widest, bins, np.abs(vertices[body, 0]))
        filled = widest > 0
        centres = low + (np.arange(HALF_WIDTH_BINS) + 0.5) / HALF_WIDTH_BINS * (high - low)
        smooth = gaussian_filter1d(np.interp(centres, centres[filled], widest[filled]), HALF_WIDTH_SMOOTHING)
        return np.maximum(np.interp(vertices[:, 1], centres, smooth), 1e-3)

    def offsets(self, change, widths, crown, stature):
        levels = np.array(sorted(widths), float)
        heights = crown - levels / 100 * stature
        fade = FADE_BEYOND / 100 * stature
        knots = np.concatenate([[heights[-1] - fade], heights[::-1], [heights[0] + fade]])
        curve = PchipInterpolator(knots, np.concatenate([[0.0], change[::-1], [0.0]]), extrapolate=False)
        along = np.nan_to_num(curve(self.vertices[:, 1]))
        moved = np.zeros_like(self.vertices)
        moved[:, 0] = np.sign(self.vertices[:, 0]) * along * self.flank * self.movable
        return moved


def depth_extent(vertices, trunk):
    low, high = vertices[trunk, 1].min(), vertices[trunk, 1].max()
    bins = np.clip(((vertices[trunk, 1] - low) / (high - low) * HALF_WIDTH_BINS).astype(int), 0, HALF_WIDTH_BINS - 1)
    front, back = np.full(HALF_WIDTH_BINS, -np.inf), np.full(HALF_WIDTH_BINS, np.inf)
    np.maximum.at(front, bins, vertices[trunk, 2])
    np.minimum.at(back, bins, vertices[trunk, 2])
    filled = np.isfinite(front)
    centres = low + (np.arange(HALF_WIDTH_BINS) + 0.5) / HALF_WIDTH_BINS * (high - low)
    middle = gaussian_filter1d(np.interp(centres, centres[filled], 0.5 * (front[filled] + back[filled])), HALF_WIDTH_SMOOTHING)
    rear = gaussian_filter1d(np.interp(centres, centres[filled], back[filled]), HALF_WIDTH_SMOOTHING)
    return np.interp(vertices[:, 1], centres, middle), np.interp(vertices[:, 1], centres, rear)


class WaistDepthField:
    def __init__(self, vertices, faces, parts, tissue):
        self.vertices = vertices
        free = parts[:, TORSO] * (1 - smoothstep(*TISSUE_EDGES, tissue))
        self.movable = SkinGraph(vertices, faces).smoothed(free)
        self.midline = depth_extent(vertices, parts[:, TORSO] > TRUNK_SHARE)[0]

    def offsets(self, scale, waist_percent, crown, stature):
        waist_height = crown - waist_percent / 100 * stature
        band = 1 - smoothstep(0.0, 1.0, np.abs(self.vertices[:, 1] - waist_height) / (WAIST_DEPTH_REACH / 100 * stature))
        moved = np.zeros_like(self.vertices)
        moved[:, 2] = np.maximum(self.vertices[:, 2] - self.midline, 0.0) * scale * band * self.movable
        return moved
