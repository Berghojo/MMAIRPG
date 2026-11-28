#!/usr/bin/env python3
"""Bakes the painted underwear of the human bodies from cuts anchored to measured body landmarks.

    cmake --build build -j8 --target mm_charview mm_texbake
    uv run -q --with numpy --with pillow --with scipy python -I tools/bake_underwear.py build

Every texel of the body UVs gets its bind-space position and the garment is evaluated there in 3D, so both sides of a
UV seam agree and the cut stays symmetric. Output:

    assets/human/skin_underwear.dds         BC5 2048, layer 0 feminine, 1 masculine
        r  signed distance to the garment edge (0.5 = edge, inside > 0.5, EDGE_RANGE metres either side)
        g  shade: below METAL_SHADE fabric albedo x FABRIC_SHADE_SCALE, from METAL_SHADE up metal albedo
    assets/human/skin_underwear_normal.dds  BC5 1024, tangent-space fabric relief with metric slopes
    assets/human/underwear.mhu              "MMUW", u32 count, one byte per body vertex: UnderwearMark bits of the
                                            garment edges running within MARK_REACH (the skin simplifier keeps them)

The bake never touches assets/human/skin.dds on its own. --write-skin-fallback refills the coarse
fallback masks in its last layer (g briefs, 1 feminine, 0.5 masculine; b feminine top), and only if a skin rebake left
them empty.
"""
import io
import os
import struct
import subprocess
import sys
import tempfile
from dataclasses import dataclass

import numpy as np
from PIL import Image
from scipy.interpolate import CubicSpline, PchipInterpolator
from scipy.ndimage import gaussian_filter1d, median_filter
from scipy.spatial import cKDTree

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from bake_human_skin import dilate, raster

HUMAN_ASSETS = os.path.join(ROOT, "assets", "human")
SKIN_DDS = os.path.join(HUMAN_ASSETS, "skin.dds")
MATERIAL_DDS = os.path.join(HUMAN_ASSETS, "skin_underwear.dds")
NORMAL_DDS = os.path.join(HUMAN_ASSETS, "skin_underwear_normal.dds")
MARKS = os.path.join(HUMAN_ASSETS, "underwear.mhu")
WRITE_SKIN_FALLBACK = "--write-skin-fallback"

MATERIAL_SIZE = 2048
RELIEF_SIZE = 1024
GUTTER = 16
DDS_HEADER = 148
BC7_SRGB = 99
FEMININE_BRIEFS, FEMININE_TOP, MASCULINE_BRIEFS = 1, 2, 4
FEMININE_ARCHETYPE, MASCULINE_ARCHETYPE = 4, 0

EDGE_RANGE = 0.012
FALLBACK_EDGE = 0.0012
FALLBACK_PRESENT = 16
MARK_REACH = 0.02
SAME_SURFACE_REACH = 0.012
MIN_AREA_STRETCH = 0.01
OUTSIDE = 1.0

SLICE_HALF_HEIGHT = 0.012
TORSO_GAP = 0.05
TORSO_MARGIN = 0.02
PROFILE_STEP = 0.01
PROFILE_BELOW_CROTCH = 0.1
PROFILE_ABOVE_CROTCH = 0.9
HIP_SEARCH = (0.02, 0.2)
WAIST_SEARCH = (0.2, 0.42)
NECK_SEARCH = (0.62, 0.84)
NAVEL_SEARCH_ABOVE_CROTCH = 0.12
NAVEL_SEARCH_ABOVE_WAIST = 0.02
NAVEL_MIDLINE_REACH = 0.003
NAVEL_FALLBACK_SHARE = 0.67
BUST_SEARCH = (0.35, 0.6)
ARC_SAMPLES = 256
SIDE_BLEND = 0.55

FABRIC_ALBEDO = 0.062
FABRIC_SHADE_SCALE = 4.0
METAL_SHADE = 0.6
DARK_METAL_ALBEDO = 0.3
STITCH_RAISE = 0.00025
SEAM_ALBEDO = 0.03
SEAM_WIDTH = 0.0011
SEAM_DEPTH = 0.0005
STITCH_PERIOD = 0.0085
STITCH_ALBEDO = 0.085
STITCH_HALF_WIDTH = 0.0011
BAND_ALBEDO = 0.05
METAL_ALBEDO = 0.62
RIB_PERIOD = 0.0078
RIB_DEPTH = 0.0005
RIB_ALBEDO_SWING = 0.45
RELIEF_SLOPE_LIMIT = 0.9

TRUNKS_TOP = 0.7
TRUNKS_BAND = 0.028
TRUNKS_BELT = 0.0105
TRUNKS_BAND_RAISE = 0.0007
BELT_ALBEDO = 0.041
BELT_RAISE = 0.0004
TRUNKS_HEM_FRONT = ((0.0, -0.012), (0.08, -0.012), (0.26, 0.004), (0.55, 0.032), (0.82, 0.05), (1.05, 0.054), (1.6, 0.054))
TRUNKS_HEM_BACK = ((0.0, -0.016), (0.1, -0.018), (0.34, -0.012), (0.62, 0.012), (0.86, 0.04), (1.05, 0.054), (1.6, 0.054))
TRUNKS_RIB_START = (0.34, 0.7)
TRUNKS_RIB_FADE = 0.12
TRUNKS_PANEL_SEAM = 0.35
TRUNKS_HEM_BINDING = 0.0058
BUCKLE_RADIUS = 0.0095
BUCKLE_RING = 0.0027
BELT_STUD_RADIUS = 0.0029
BELT_STUD_ARCS = (0.3, 0.52)

BRIEFS_HIP_RISE = 0.77
BRIEFS_DIP_FRONT = 0.51
BRIEFS_DIP_BACK = 0.74
BRIEFS_DIP_ROUNDING = 0.09
BRIEFS_LEG_FRONT = ((0.0, -0.04), (0.1, 0.03), (0.3, 0.27), (0.5, 0.51), (0.65, 0.606), (0.8, 0.686), (1.0, 0.742))
BRIEFS_LEG_BACK = ((0.0, -0.045), (0.04, 0.0), (0.2, 0.2), (0.4, 0.44), (0.6, 0.65), (0.72, 0.712), (0.85, 0.731), (1.0, 0.742))
BRIEFS_LINE_SAMPLES = 33
BRIEFS_BEYOND_HIP_ARC = 1.6
BRIEFS_STUD_DROP = 0.011
BRIEFS_SIDE_STUD_DROP = 0.006
BRIEFS_STUD_RADIUS = 0.0042
BRIEFS_SIDE_STUD_ARCS = (0.13, 0.25)
BRIEFS_SIDE_STUD_RADIUS = 0.0021

CUP_TOP = (0.005, 0.068)
CUP_OUTER = (0.042, -0.014)
CUP_BELOW = (0.006, -0.058)
CUP_INNER = (-0.073, -0.046)
CUP_OUTER_BULGE = 0.012
CUP_LOWER_BULGE = 0.009
CUP_INNER_BULGE = -0.004
CUP_EDGE_SAMPLES = 14
CUP_DEPTH_SHARE = 0.6
TOP_REFERENCE_TIP_X = 0.088
NECK_CENTRE_DROP = 0.02
HALTER_HALF_AT_CUP = 0.0034
HALTER_HALF_AT_NAPE = 0.0024
HALTER_CUP_INSET = 0.012
HALTER_FRONT_STOPS = (0.0, 0.2, 0.4, 0.6, 0.8)
HALTER_MIN_FRONT_FACING = 0.25
HALTER_NECK_ENTRY = (0.58, -0.012)
HALTER_WRAP_STOPS = (0.0, 0.25, 0.5, 0.75, 1.0)
HALTER_SURFACE_ABOVE_NECK = 0.015
HALTER_SURFACE_NEIGHBOURS = 24
HALTER_SURFACE_SIGMA = 0.014
HALTER_SNAP_PASSES = 3
HALTER_DRAFT_SAMPLES = 480
HALTER_SMOOTHING_SAMPLES = 22
HALTER_SAMPLE_STEP = 0.0004
HALTER_QUERY_REACH = 0.03
HALTER_SHEET_TOLERANCE = 0.015
UNDERBAND_DROP_FRONT = 0.052
UNDERBAND_DROP_BACK = 0.066
UNDERBAND_HALF_FRONT = 0.0048
UNDERBAND_HALF_BACK = 0.0165
UNDERBAND_TAPER = (0.44, 0.74)
UNDERBAND_STITCH_INSET = 0.0036
RING_RADIUS = 0.0098
RING_WIDTH = 0.0029
CLASP_RADIUS = 0.0062
CLASP_STUD_RADIUS = 0.0026


@dataclass(frozen=True)
class HalterLine:
    points: np.ndarray
    normals: np.ndarray
    half_widths: np.ndarray
    tree: cKDTree


@dataclass(frozen=True)
class Landmarks:
    crotch: float
    centre_z: float
    tip: np.ndarray
    hip_y: float
    hip_half_width: float
    hip_half_depth: float
    hip_z: float
    waist_y: float
    chest_half_width: float
    chest_half_depth: float
    chest_z: float
    neck_y: float
    neck_half_width: float
    neck_z: float
    profile_y: np.ndarray
    profile_half_width: np.ndarray
    navel_y: float
    halter: HalterLine

    def __iter__(self):
        return iter((self.crotch, self.centre_z, self.tip))

    @property
    def pelvis_height(self):
        return self.waist_y - self.crotch

    @property
    def navel_to_crotch(self):
        return self.navel_y - self.crotch

    def torso_limit(self, y):
        return np.interp(y, self.profile_y, self.profile_half_width) + TORSO_MARGIN


@dataclass
class Garment:
    distance: np.ndarray
    albedo: np.ndarray
    metal: np.ndarray
    height: np.ndarray


def load_obj(path):
    vertices, uvs, faces = [], [], []
    for line in open(path):
        if line.startswith("v "):
            vertices.append([float(x) for x in line.split()[1:4]])
        elif line.startswith("vt "):
            uvs.append([float(x) for x in line.split()[1:3]])
        elif line.startswith("f "):
            faces.append([int(t.split("/")[0]) - 1 for t in line.split()[1:4]])
    return np.array(vertices), np.array(uvs), np.array(faces)


def smoothstep(low, high, value):
    t = np.clip((value - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def slice_half_width(p, y):
    across = np.sort(np.abs(p[np.abs(p[:, 1] - y) < SLICE_HALF_HEIGHT, 0]))
    if len(across) == 0:
        return 0.0
    gaps = np.nonzero(np.diff(across) > TORSO_GAP)[0]
    return across[gaps[0]] if len(gaps) else across[-1]


def torso_profile(p, crotch):
    heights = np.arange(crotch - PROFILE_BELOW_CROTCH, crotch + PROFILE_ABOVE_CROTCH, PROFILE_STEP)
    widths = np.array([slice_half_width(p, y) for y in heights])
    return heights, median_filter(widths, size=5, mode="nearest")


def extreme_in(heights, widths, crotch, search, pick):
    inside = (heights >= crotch + search[0]) & (heights <= crotch + search[1])
    heights_inside, widths_inside = heights[inside], widths[inside]
    extreme = pick(widths_inside)
    return heights_inside[extreme], widths_inside[extreme]


def depth_at(p, y, half_width):
    near = p[(np.abs(p[:, 1] - y) < SLICE_HALF_HEIGHT) & (np.abs(p[:, 0]) <= half_width)]
    return 0.5 * (near[:, 2].max() - near[:, 2].min()), 0.5 * (near[:, 2].max() + near[:, 2].min())


def navel_height(p, crotch, waist_y, hip_z):
    on_midline = np.abs(p[:, 0]) < NAVEL_MIDLINE_REACH
    in_belly = (p[:, 1] > crotch + NAVEL_SEARCH_ABOVE_CROTCH) & (p[:, 1] < waist_y + NAVEL_SEARCH_ABOVE_WAIST)
    belly = p[on_midline & in_belly & (p[:, 2] > hip_z)]
    belly = belly[np.argsort(belly[:, 1])]
    depth = belly[:, 2]
    dips = np.nonzero((depth[1:-1] < depth[:-2]) & (depth[1:-1] < depth[2:]))[0] + 1
    if len(dips) == 0:
        return crotch + NAVEL_FALLBACK_SHARE * (waist_y - crotch)
    return belly[dips[np.argmin(depth[dips])], 1]


def cup_apex(tip):
    return np.array(CUP_TOP) * abs(tip[0]) / TOP_REFERENCE_TIP_X + np.array([abs(tip[0]), tip[1]])


def snapped_to_surface(points, surface, tree, neck_z):
    for _ in range(HALTER_SNAP_PASSES):
        reach, nearest = tree.query(points, k=HALTER_SURFACE_NEIGHBOURS)
        weights = np.exp(-0.5 * (reach / HALTER_SURFACE_SIGMA) ** 2) + 1e-9
        weights /= weights.sum(1, keepdims=True)
        centroid = (surface[nearest] * weights[..., None]).sum(1)
        spread = surface[nearest] - centroid[:, None]
        scatter = np.einsum("ni,nij,nik->njk", weights, spread, spread)
        normals = np.linalg.eigh(scatter)[1][..., 0]
        outward = points - np.array([0.0, 0.0, neck_z])
        outward[:, 1] = 0.0
        normals *= np.where((normals * outward).sum(1, keepdims=True) < 0, -1.0, 1.0)
        points = points - normals * ((points - centroid) * normals).sum(1, keepdims=True)
    return points, normals


def halter_wrap_stops():
    entry_azimuth, entry_height = HALTER_NECK_ENTRY
    progress = np.array(HALTER_WRAP_STOPS)
    return (entry_azimuth + (1 - entry_azimuth) * progress) * np.pi, entry_height * (1 - progress) ** 2


def front_stops_on_surface(front, surface, tree, neck_z):
    chest = surface[surface[:, 2] > neck_z]
    _, nearest = cKDTree(chest[:, :2]).query(front, k=4)
    stops = np.column_stack([front, chest[nearest, 2].max(1)])
    for _ in range(HALTER_SNAP_PASSES):
        snapped, normals = snapped_to_surface(stops, surface, tree, neck_z)
        stops[:, 2] += ((snapped - stops) * normals).sum(1) / np.maximum(normals[:, 2], HALTER_MIN_FRONT_FACING)
    return stops


def halter_control_points(surface, tree, tip, neck_y, neck_z):
    azimuth, height = halter_wrap_stops()
    radius = np.array([slice_half_width(surface, neck_y + rise) for rise in height])
    wrap = np.stack([radius * np.sin(azimuth), neck_y + height, neck_z + radius * np.cos(azimuth)], 1)
    apex = cup_apex(tip)
    toward_neck = wrap[0, :2] - apex
    inset_start = apex - toward_neck / np.linalg.norm(toward_neck) * HALTER_CUP_INSET
    stops = np.array(HALTER_FRONT_STOPS)[:, None]
    front = np.vstack([inset_start, apex + stops[1:] * toward_neck])
    return np.vstack([front_stops_on_surface(front, surface, tree, neck_z), wrap])


def spline_through_nape(control):
    mirrored = control[-2::-1] * np.array([-1.0, 1.0, 1.0])
    through = np.vstack([control, mirrored])
    chord = np.concatenate([[0.0], np.cumsum(np.linalg.norm(np.diff(through, axis=0), axis=1))])
    return CubicSpline(chord, through)(np.linspace(0.0, chord[len(control) - 1], HALTER_DRAFT_SAMPLES))


def smoothed_through_nape(path):
    mirrored = path[-2::-1] * np.array([-1.0, 1.0, 1.0])
    return gaussian_filter1d(np.vstack([path, mirrored]), HALTER_SMOOTHING_SAMPLES, axis=0, mode="nearest")[:len(path)]


def resampled_by_length(path):
    lengths = np.concatenate([[0.0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
    even = np.arange(0.0, lengths[-1], HALTER_SAMPLE_STEP)
    return np.column_stack([np.interp(even, lengths, path[:, axis]) for axis in range(3)])


def halter_line(vertices, tip, neck_y, neck_z):
    upper_body = (vertices[:, 1] > tip[1]) & (vertices[:, 1] < neck_y + HALTER_SURFACE_ABOVE_NECK)
    surface = vertices[upper_body]
    tree = cKDTree(surface)
    draft = spline_through_nape(halter_control_points(surface, tree, tip, neck_y, neck_z))
    snapped, _ = snapped_to_surface(draft, surface, tree, neck_z)
    smooth, _ = snapped_to_surface(smoothed_through_nape(snapped), surface, tree, neck_z)
    points, normals = snapped_to_surface(resampled_by_length(smoothed_through_nape(smooth)), surface, tree, neck_z)
    half_widths = np.linspace(HALTER_HALF_AT_CUP, HALTER_HALF_AT_NAPE, len(points))
    return HalterLine(points, normals, half_widths, cKDTree(points))


def landmarks(p):
    midline = p[np.abs(p[:, 0]) < 1e-3]
    crotch = midline[:, 1].min()
    near = midline[midline[:, 1] < crotch + 0.01]
    centre_z = 0.5 * (near[:, 2].min() + near[:, 2].max())
    chest = (p[:, 0] > 0.03) & (p[:, 1] > crotch + BUST_SEARCH[0]) & (p[:, 1] < crotch + BUST_SEARCH[1])
    tip = p[chest][np.argmax(p[chest][:, 2])]
    heights, widths = torso_profile(p, crotch)
    hip_y, hip_half_width = extreme_in(heights, widths, crotch, HIP_SEARCH, np.argmax)
    waist_y, _ = extreme_in(heights, widths, crotch, WAIST_SEARCH, np.argmin)
    neck_y, neck_half_width = extreme_in(heights, widths, crotch, NECK_SEARCH, np.argmin)
    hip_half_depth, hip_z = depth_at(p, hip_y, hip_half_width)
    chest_half_width = float(np.interp(tip[1] - UNDERBAND_DROP_BACK, heights, widths))
    chest_half_depth, chest_z = depth_at(p, tip[1] - UNDERBAND_DROP_BACK, chest_half_width)
    _, neck_z = depth_at(p, neck_y - NECK_CENTRE_DROP, neck_half_width)
    return Landmarks(crotch, centre_z, tip, hip_y, hip_half_width, hip_half_depth, hip_z, waist_y, chest_half_width,
                     chest_half_depth, chest_z, neck_y, neck_half_width, neck_z, heights, widths,
                     navel_height(p, crotch, waist_y, hip_z), halter_line(p, tip, neck_y, neck_z))


def ellipse_arc(across, half_width, half_depth):
    angles = np.linspace(0, np.pi / 2, ARC_SAMPLES)
    speed = np.hypot(half_width * np.cos(angles), half_depth * np.sin(angles))
    lengths = np.concatenate([[0.0], np.cumsum(0.5 * (speed[1:] + speed[:-1]) * np.diff(angles))])
    inside = np.interp(np.clip(across / half_width, 0, 1), np.sin(angles), lengths)
    return inside + np.maximum(across - half_width, 0.0), lengths[-1]


@dataclass
class Unrolled:
    arc: np.ndarray
    rise: np.ndarray
    backness: np.ndarray
    is_front: np.ndarray
    quarter: float


def unroll_pelvis(p, marks):
    across = np.abs(p[:, 0])
    arc, quarter = ellipse_arc(across, marks.hip_half_width, marks.hip_half_depth)
    forward = (p[:, 2] - marks.hip_z) / marks.hip_half_depth
    angle = np.arctan2(across / marks.hip_half_width, forward)
    backness = smoothstep(np.pi / 2 - SIDE_BLEND, np.pi / 2 + SIDE_BLEND, angle)
    return Unrolled(arc / quarter, p[:, 1] - marks.crotch, backness, forward >= 0, quarter)


class CutLine:
    def __init__(self, knots):
        at, value = np.array(knots).T
        self.curve = PchipInterpolator(at, value, extrapolate=True)
        self.slope = self.curve.derivative()

    def __call__(self, at):
        return self.curve(at)


def blended_cut(front, back, unrolled, scale):
    at = unrolled.arc
    value = ((1 - unrolled.backness) * front(at) + unrolled.backness * back(at)) * scale
    slope = ((1 - unrolled.backness) * front.slope(at) + unrolled.backness * back.slope(at)) * scale / unrolled.quarter
    return value, np.sqrt(1 + slope * slope)


def between_cuts(rise, low, low_stretch, high, high_stretch):
    return np.maximum((low - rise) / low_stretch, (rise - high) / high_stretch)


def only_on_torso(distance, p, marks):
    return np.maximum(distance, np.abs(p[:, 0]) - marks.torso_limit(p[:, 1]))


TRUNKS_HEM = (CutLine(TRUNKS_HEM_FRONT), CutLine(TRUNKS_HEM_BACK))


def trunks_cut(p, marks):
    unrolled = unroll_pelvis(p, marks)
    hem, hem_stretch = blended_cut(*TRUNKS_HEM, unrolled, 1.0)
    top = np.full(len(p), TRUNKS_TOP * marks.pelvis_height)
    distance = between_cuts(unrolled.rise, hem, hem_stretch, top, 1.0)
    return only_on_torso(distance, p, marks), unrolled, hem, top


def masculine_briefs(p, marks):
    return trunks_cut(p, marks)[0]


def softened_v(across, dip):
    rounded = np.sqrt(across * across + BRIEFS_DIP_ROUNDING ** 2) - BRIEFS_DIP_ROUNDING
    return dip + (BRIEFS_HIP_RISE - dip) * rounded / (np.sqrt(1 + BRIEFS_DIP_ROUNDING ** 2) - BRIEFS_DIP_ROUNDING)


def line_seen_from_front(height_at, marks):
    across = np.linspace(0.0, 1.0, BRIEFS_LINE_SAMPLES)
    arc, quarter = ellipse_arc(across * marks.hip_half_width, marks.hip_half_width, marks.hip_half_depth)
    heights = height_at(across)
    return CutLine(tuple(zip(np.append(arc / quarter, BRIEFS_BEYOND_HIP_ARC), np.append(heights, heights[-1]))))


def leg_height(knots):
    return PchipInterpolator(*np.array(knots).T)


def briefs_lines(marks):
    top = tuple(line_seen_from_front(lambda across: softened_v(across, dip), marks) for dip in (BRIEFS_DIP_FRONT, BRIEFS_DIP_BACK))
    leg = tuple(line_seen_from_front(leg_height(knots), marks) for knots in (BRIEFS_LEG_FRONT, BRIEFS_LEG_BACK))
    return top, leg


def briefs_cut(p, marks):
    unrolled = unroll_pelvis(p, marks)
    top_lines, leg_lines = briefs_lines(marks)
    top, top_stretch = blended_cut(*top_lines, unrolled, marks.navel_to_crotch)
    leg, leg_stretch = blended_cut(*leg_lines, unrolled, marks.navel_to_crotch)
    distance = between_cuts(unrolled.rise, leg, leg_stretch, top, top_stretch)
    return only_on_torso(distance, p, marks), unrolled, top_lines[0]


def feminine_briefs(p, marks):
    return briefs_cut(p, marks)[0]


def segment_distance(px, py, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    t = np.clip(((px - a[0]) * dx + (py - a[1]) * dy) / (dx * dx + dy * dy), 0, 1)
    return np.hypot(px - a[0] - t * dx, py - a[1] - t * dy)


def bowed_edge(start, end, bulge):
    start, end = np.array(start), np.array(end)
    along = end - start
    outward = np.array([-along[1], along[0]]) / np.linalg.norm(along)
    control = 0.5 * (start + end) + outward * 2 * bulge
    t = np.linspace(0, 1, CUP_EDGE_SAMPLES, endpoint=False)[:, None]
    return (1 - t) ** 2 * start + 2 * t * (1 - t) * control + t ** 2 * end


def cup_outline(marks):
    scale = abs(marks.tip[0]) / TOP_REFERENCE_TIP_X
    relative = np.concatenate([bowed_edge(CUP_TOP, CUP_OUTER, CUP_OUTER_BULGE), bowed_edge(CUP_OUTER, CUP_BELOW, CUP_LOWER_BULGE),
                               bowed_edge(CUP_BELOW, CUP_INNER, CUP_LOWER_BULGE), bowed_edge(CUP_INNER, CUP_TOP, CUP_INNER_BULGE)])
    return relative * scale + np.array([abs(marks.tip[0]), marks.tip[1]])


def polygon_distance(px, py, polygon):
    low, high = polygon.min(0) - EDGE_RANGE * 2, polygon.max(0) + EDGE_RANGE * 2
    near = (px > low[0]) & (px < high[0]) & (py > low[1]) & (py < high[1])
    result = np.full(px.shape, OUTSIDE)
    if not near.any():
        return result
    x, y = px[near], py[near]
    starts, ends = polygon, np.roll(polygon, -1, axis=0)
    closest = np.full(x.shape, np.inf)
    inside = np.zeros(x.shape, dtype=bool)
    for a, b in zip(starts, ends):
        closest = np.minimum(closest, segment_distance(x, y, a, b))
        crosses = (a[1] > y) != (b[1] > y)
        inside ^= crosses & (x < a[0] + (y - a[1]) * (b[0] - a[0]) / (b[1] - a[1] + 1e-12))
    result[near] = np.where(inside, -closest, closest)
    return result


def chest_angle(p, marks):
    forward = (p[:, 2] - marks.chest_z) / marks.chest_half_depth
    return np.arctan2(np.abs(p[:, 0]) / marks.chest_half_width, forward)


def underband_cut(p, marks):
    angle = chest_angle(p, marks) / np.pi
    toward_back = smoothstep(UNDERBAND_TAPER[0], UNDERBAND_TAPER[1], angle)
    centre = marks.tip[1] - (UNDERBAND_DROP_FRONT + (UNDERBAND_DROP_BACK - UNDERBAND_DROP_FRONT) * toward_back)
    half = UNDERBAND_HALF_FRONT + (UNDERBAND_HALF_BACK - UNDERBAND_HALF_FRONT) * toward_back
    return only_on_torso(np.abs(p[:, 1] - centre) - half, p, marks), centre


def halter_distance(p, line):
    mirrored = np.column_stack([np.abs(p[:, 0]), p[:, 1], p[:, 2]])
    reach, nearest = line.tree.query(mirrored, distance_upper_bound=HALTER_QUERY_REACH, workers=-1)
    distance = np.full(len(p), OUTSIDE)
    found = np.isfinite(reach)
    closest = nearest[found]
    offset = mirrored[found] - line.points[closest]
    above_skin = (offset * line.normals[closest]).sum(1)
    across = np.linalg.norm(offset - line.normals[closest] * above_skin[:, None], axis=1)
    distance[found] = np.where(np.abs(above_skin) < HALTER_SHEET_TOLERANCE, across - line.half_widths[closest], OUTSIDE)
    return distance


def feminine_top(p, marks):
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    cup_plane = marks.tip[2] - CUP_DEPTH_SHARE * (marks.tip[2] - marks.chest_z)
    cups = np.maximum(polygon_distance(x, y, cup_outline(marks)), cup_plane - z)
    return np.minimum(np.minimum(cups, underband_cut(p, marks)[0]), halter_distance(p, marks.halter))


def plain_garment(distance):
    return Garment(distance, np.full(distance.shape, FABRIC_ALBEDO), np.zeros(distance.shape), np.zeros(distance.shape))


def blend_in(garment, weight, albedo, height):
    garment.albedo += (albedo - garment.albedo) * weight
    garment.height += height * weight


def line_mask(offset, half_width):
    return 1 - smoothstep(half_width * 0.5, half_width * 1.5, np.abs(offset))


def add_seam(garment, offset, weight=1.0):
    seam = line_mask(offset, SEAM_WIDTH) * weight
    blend_in(garment, seam, SEAM_ALBEDO, -SEAM_DEPTH)


def add_stitches(garment, offset, along, weight=1.0):
    dash = smoothstep(-0.2, 0.2, np.sin(2 * np.pi * along / STITCH_PERIOD))
    stitch = line_mask(offset, STITCH_HALF_WIDTH) * dash * weight
    blend_in(garment, stitch, STITCH_ALBEDO, STITCH_RAISE)


def add_disc(garment, px, py, centre, radius, selected, albedo=METAL_ALBEDO):
    reach = np.hypot(px - centre[0], py - centre[1])
    disc = (1 - smoothstep(radius - 0.0007, radius + 0.0007, reach)) * selected
    dome = np.sqrt(np.clip(1 - (reach / radius) ** 2, 0, 1)) * radius * 0.16
    blend_metal(garment, disc, dome, reach - radius, selected, albedo)


def add_ring(garment, px, py, centre, radius, width, selected):
    reach = np.hypot(px - centre[0], py - centre[1])
    offset = np.abs(reach - radius) - width * 0.5
    ring = (1 - smoothstep(-0.0005, 0.0005, offset)) * selected
    dome = np.sqrt(np.clip(1 - ((reach - radius) / (width * 0.5)) ** 2, 0, 1)) * width * 0.2
    blend_metal(garment, ring, dome, offset, selected)


def blend_metal(garment, weight, raised, offset, selected, albedo=METAL_ALBEDO):
    garment.albedo += (albedo - garment.albedo) * weight
    garment.metal = np.maximum(garment.metal, weight)
    garment.height = garment.height * (1 - weight) + (garment.height + raised) * weight
    garment.distance = np.where(selected > 0, np.minimum(garment.distance, offset), garment.distance)


def trunks(p, marks):
    distance, unrolled, hem, top = trunks_cut(p, marks)
    garment = plain_garment(distance)
    arc_metres = unrolled.arc * unrolled.quarter
    add_trunks_ribs(garment, unrolled, hem, top)
    add_trunks_band(garment, unrolled, top, arc_metres)
    add_trunks_hem(garment, unrolled, hem)
    add_trunks_hardware(garment, p, unrolled, top)
    return garment


def add_trunks_ribs(garment, unrolled, hem, top):
    panel_edge = TRUNKS_RIB_START[0] + (TRUNKS_RIB_START[1] - TRUNKS_RIB_START[0]) * unrolled.backness
    side = smoothstep(panel_edge, panel_edge + TRUNKS_RIB_FADE, unrolled.arc)
    below_band = 1 - smoothstep(top - TRUNKS_BAND - 0.012, top - TRUNKS_BAND - 0.004, unrolled.rise)
    above_hem = smoothstep(hem + TRUNKS_HEM_BINDING, hem + TRUNKS_HEM_BINDING + 0.006, unrolled.rise)
    weight = side * below_band * above_hem
    phase = 2 * np.pi * (unrolled.rise - hem) / RIB_PERIOD
    wave = 0.5 + 0.5 * np.cos(phase)
    garment.height += RIB_DEPTH * wave * weight
    garment.albedo *= 1 + RIB_ALBEDO_SWING * (wave - 0.5) * weight
    add_seam(garment, (unrolled.arc - panel_edge) * unrolled.quarter, TRUNKS_PANEL_SEAM * below_band * above_hem)


def add_trunks_band(garment, unrolled, top, arc_metres):
    below_top = top - unrolled.rise
    band = smoothstep(TRUNKS_BAND + 0.0006, TRUNKS_BAND - 0.0006, below_top) * (below_top > -0.003)
    blend_in(garment, band, BAND_ALBEDO, TRUNKS_BAND_RAISE)
    add_seam(garment, below_top - TRUNKS_BAND)
    belt_offset = below_top - TRUNKS_BAND * 0.5
    belt = line_mask(belt_offset, TRUNKS_BELT * 0.5)
    blend_in(garment, belt, BELT_ALBEDO, BELT_RAISE)
    add_stitches(garment, belt_offset - TRUNKS_BELT * 0.5 - 0.002, arc_metres)
    add_stitches(garment, belt_offset + TRUNKS_BELT * 0.5 + 0.002, arc_metres)


def add_trunks_hem(garment, unrolled, hem):
    above_hem = unrolled.rise - hem
    add_seam(garment, above_hem - TRUNKS_HEM_BINDING)


def add_trunks_hardware(garment, p, unrolled, top):
    arc_metres = unrolled.arc * unrolled.quarter
    band_centre = top - TRUNKS_BAND * 0.5
    x = p[:, 0]
    front = unrolled.is_front.astype(float)
    add_ring(garment, x, unrolled.rise, (0.0, band_centre[0]), BUCKLE_RADIUS, BUCKLE_RING, front)
    for stud_arc in BELT_STUD_ARCS:
        add_disc(garment, arc_metres, unrolled.rise, (stud_arc * unrolled.quarter, band_centre[0]), BELT_STUD_RADIUS, front)


def briefs(p, marks):
    distance, unrolled, front_top = briefs_cut(p, marks)
    garment = plain_garment(distance)
    arc_metres = unrolled.arc * unrolled.quarter
    front = unrolled.is_front.astype(float)
    stud_rise = front_top(0.0) * marks.navel_to_crotch - BRIEFS_STUD_DROP
    add_disc(garment, p[:, 0], unrolled.rise, (0.0, stud_rise), BRIEFS_STUD_RADIUS, front)
    for stud_arc in BRIEFS_SIDE_STUD_ARCS:
        stud_top = front_top(stud_arc) * marks.navel_to_crotch - BRIEFS_SIDE_STUD_DROP
        add_disc(garment, arc_metres, unrolled.rise, (stud_arc * unrolled.quarter, stud_top), BRIEFS_SIDE_STUD_RADIUS, front)
    return garment


def top_garment(p, marks):
    garment = plain_garment(feminine_top(p, marks))
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    band_distance = underband_cut(p, marks)[0]
    behind = z < marks.chest_z
    on_band = (band_distance < 0) & behind
    blend_in(garment, on_band.astype(float), BAND_ALBEDO, BELT_RAISE)
    add_stitches(garment, np.where(behind, np.abs(band_distance + UNDERBAND_STITCH_INSET), OUTSIDE), x)
    ring_y = marks.tip[1] - UNDERBAND_DROP_FRONT
    in_front = (z >= marks.chest_z).astype(float)
    add_ring(garment, x, y, (0.0, ring_y), RING_RADIUS, RING_WIDTH, in_front)
    clasp_y = marks.tip[1] - UNDERBAND_DROP_BACK
    add_disc(garment, x, y, (0.0, clasp_y), CLASP_RADIUS, behind.astype(float), DARK_METAL_ALBEDO)
    add_disc(garment, x, y, (0.0, clasp_y), CLASP_STUD_RADIUS, behind.astype(float))
    return garment


def merge(first, second):
    use_second = second.distance < first.distance
    return Garment(*(np.where(use_second, getattr(second, name), getattr(first, name))
                     for name in ("distance", "albedo", "metal", "height")))


def feminine_set(p, marks):
    return merge(briefs(p, marks), top_garment(p, marks))


def texel_positions(vertices, uvs, faces, size):
    position = np.zeros((size, size, 3))
    island = np.zeros((size, size), dtype=bool)
    raster(uvs[faces], vertices[faces], size, position, island)
    return position, island


def neighbour_valid(position, island, axis, step):
    close = np.linalg.norm(np.roll(position, -step, axis) - position, axis=-1) < SAME_SURFACE_REACH
    return island & np.roll(island, -step, axis) & close


def central_difference(field, position, island, axis):
    ahead = neighbour_valid(position, island, axis, 1)
    behind = neighbour_valid(position, island, axis, -1)
    forward = np.where(ahead[..., None], np.roll(field, -1, axis) - field, 0.0)
    backward = np.where(behind[..., None], field - np.roll(field, 1, axis), 0.0)
    count = ahead.astype(float) + behind.astype(float)
    return (forward + backward) / np.maximum(count, 1.0)[..., None], count > 0


def metric_slopes(height, position, island):
    stacked = np.concatenate([height[..., None], position], -1)
    per_u, defined_u = central_difference(stacked, position, island, 1)
    per_v, defined_v = central_difference(stacked, position, island, 0)
    size = height.shape[0]
    per_u, per_v = per_u * size, -per_v * size
    height_u, height_v = per_u[..., 0], per_v[..., 0]
    guu = (per_u[..., 1:] ** 2).sum(-1)
    guv = (per_u[..., 1:] * per_v[..., 1:]).sum(-1)
    gvv = (per_v[..., 1:] ** 2).sum(-1)
    determinant = guu * gvv - guv * guv
    defined = defined_u & defined_v & (determinant > MIN_AREA_STRETCH * np.maximum(guu, gvv) ** 2)
    scale = np.sqrt(np.maximum(guu, gvv) / np.where(defined, determinant, 1.0))
    slope_u = np.where(defined, -height_u * scale, 0.0)
    slope_v = np.where(defined, -height_v * scale, 0.0)
    return np.clip(slope_u, -RELIEF_SLOPE_LIMIT, RELIEF_SLOPE_LIMIT), np.clip(slope_v, -RELIEF_SLOPE_LIMIT, RELIEF_SLOPE_LIMIT)


def to_srgb(c):
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)


def bake_material(vertices, uvs, faces, evaluate):
    position, island = texel_positions(vertices, uvs, faces, MATERIAL_SIZE)
    garment = evaluate(position[island], landmarks(vertices))
    channels = np.zeros((MATERIAL_SIZE, MATERIAL_SIZE, 2))
    channels[island] = np.stack([np.clip(0.5 - garment.distance / (2 * EDGE_RANGE), 0, 1), encoded_shade(garment)], -1)
    grown, _ = dilate(channels, island, GUTTER)
    return encode_masks(grown)[::-1]


def bake_relief(vertices, uvs, faces, evaluate):
    position, island = texel_positions(vertices, uvs, faces, RELIEF_SIZE)
    garment = evaluate(position[island], landmarks(vertices))
    height = np.zeros((RELIEF_SIZE, RELIEF_SIZE))
    height[island] = garment.height
    slope_u, slope_v = metric_slopes(height, position, island)
    normal = np.stack([slope_u, slope_v, np.ones_like(slope_u)], -1)
    normal = normal / np.linalg.norm(normal, axis=-1, keepdims=True) * 0.5 + 0.5
    grown, _ = dilate(normal, island, GUTTER)
    return encode_normal(grown)[::-1]


def encoded_shade(garment):
    fabric = np.clip(garment.albedo * FABRIC_SHADE_SCALE, 0, METAL_SHADE - 0.08)
    metal = METAL_SHADE + (1 - METAL_SHADE) * np.clip(garment.albedo, 0, 1)
    return fabric * (1 - garment.metal) + metal * garment.metal


def encode_masks(channels):
    encoded = np.zeros(channels.shape[:2] + (4,), dtype=np.uint8)
    encoded[..., :2] = np.round(np.clip(channels, 0, 1) * 255)
    encoded[..., 3] = 255
    return encoded


def encode_normal(relief):
    encoded = np.empty(relief.shape[:2] + (4,), dtype=np.uint8)
    encoded[..., :3] = np.round(np.clip(relief, 0, 1) * 255)
    encoded[..., 3] = 255
    return encoded


def write_raw_layers(path, layers):
    with open(path, "wb") as out:
        out.write(b"MMRA" + struct.pack("<III", layers[0].shape[1], layers[0].shape[0], len(layers)))
        for layer in layers:
            out.write(layer.tobytes())


def mip_chain_bytes(width, height, mips):
    return sum(max(1, (width >> i) // 4) * max(1, (height >> i) // 4) * 16 for i in range(mips))


def read_layer(dds, layer, chain, top_bytes):
    header = bytearray(dds[:DDS_HEADER])
    struct.pack_into("<I", header, 28, 1)
    struct.pack_into("<I", header, 128 + 12, 1)
    start = DDS_HEADER + layer * chain
    image = Image.open(io.BytesIO(bytes(header) + dds[start:start + top_bytes]))
    return np.asarray(image.convert("RGBA")).copy()


def fallback_coverage(vertices, uvs, faces, marks, pattern, size):
    position, island = texel_positions(vertices, uvs, faces, size)
    coverage = np.zeros((size, size))
    coverage[island] = np.clip(0.5 - pattern(position[island], marks) / FALLBACK_EDGE, 0, 1)
    return coverage, island


def grow_into_gutter(value, hit):
    grown, _ = dilate(value[..., None], hit, GUTTER)
    return grown[..., 0]


def fallback_masks(feminine, masculine, size):
    fv, fuv, ff = feminine
    mv, muv, mf = masculine
    fl, ml = landmarks(fv), landmarks(mv)
    tanga, fhit = fallback_coverage(fv, fuv, ff, fl, feminine_briefs, size)
    top, _ = fallback_coverage(fv, fuv, ff, fl, feminine_top, size)
    shorts, mhit = fallback_coverage(mv, muv, mf, ml, masculine_briefs, size)
    return grow_into_gutter(np.maximum(tanga, 0.5 * shorts), fhit | mhit), grow_into_gutter(top, fhit)


def write_missing_fallback_masks(feminine, masculine, texbake, workdir):
    dds = open(SKIN_DDS, "rb").read()
    height, width = struct.unpack("<II", dds[12:20])
    mips = struct.unpack("<I", dds[28:32])[0]
    fmt, _, _, layers, _ = struct.unpack("<5I", dds[128:DDS_HEADER])
    assert fmt == BC7_SRGB, fmt
    chain = mip_chain_bytes(width, height, mips)
    assert len(dds) == DDS_HEADER + chain * layers
    last = read_layer(dds, layers - 1, chain, mip_chain_bytes(width, height, 1))
    if last[..., 1:3].max() > FALLBACK_PRESENT:
        return
    briefs_mask, top_mask = fallback_masks(feminine, masculine, width)
    last[..., 1] = np.round(to_srgb(briefs_mask[::-1]) * 255)
    last[..., 2] = np.round(to_srgb(top_mask[::-1]) * 255)
    raw, baked = os.path.join(workdir, "underwear_layer.rgba"), os.path.join(workdir, "underwear_layer.dds")
    open(raw, "wb").write(b"MMRA" + struct.pack("<III", width, height, 1) + last.tobytes())
    subprocess.run([texbake, "--rgba", raw, "--dds", baked], check=True, stdout=subprocess.DEVNULL)
    layer = open(baked, "rb").read()
    assert len(layer) == DDS_HEADER + chain
    open(SKIN_DDS, "wb").write(dds[:DDS_HEADER + (layers - 1) * chain] + layer[DDS_HEADER:])


def write_marks(feminine_vertices, masculine_vertices):
    fl, ml = landmarks(feminine_vertices), landmarks(masculine_vertices)
    marks = np.zeros(len(feminine_vertices), dtype=np.uint8)
    marks |= np.where(np.abs(feminine_briefs(feminine_vertices, fl)) < MARK_REACH, FEMININE_BRIEFS, 0).astype(np.uint8)
    marks |= np.where(np.abs(feminine_top(feminine_vertices, fl)) < MARK_REACH, FEMININE_TOP, 0).astype(np.uint8)
    marks |= np.where(np.abs(masculine_briefs(masculine_vertices, ml)) < MARK_REACH, MASCULINE_BRIEFS, 0).astype(np.uint8)
    open(MARKS, "wb").write(b"MMUW" + struct.pack("<I", len(marks)) + marks.tobytes())
    return marks


def export_body(build, archetype, path):
    subprocess.run([os.path.join(build, "mm_charview"), "--archetype", str(archetype), "--naked", "--body-obj", path],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return load_obj(path)


def main():
    build = sys.argv[1]
    texbake = os.path.join(build, "mm_texbake")
    with tempfile.TemporaryDirectory() as workdir:
        feminine = export_body(build, FEMININE_ARCHETYPE, os.path.join(workdir, "feminine.obj"))
        masculine = export_body(build, MASCULINE_ARCHETYPE, os.path.join(workdir, "masculine.obj"))
        assert len(feminine[0]) == len(masculine[0])
        material_raw, normal_raw = os.path.join(workdir, "material.rgba"), os.path.join(workdir, "normal.rgba")
        write_raw_layers(material_raw, [bake_material(*feminine, feminine_set), bake_material(*masculine, trunks)])
        write_raw_layers(normal_raw, [bake_relief(*feminine, feminine_set), bake_relief(*masculine, trunks)])
        subprocess.run([texbake, "--rgba-masks", material_raw, "--dds", MATERIAL_DDS], check=True)
        subprocess.run([texbake, "--rgba-normal", normal_raw, "--dds", NORMAL_DDS], check=True)
        if WRITE_SKIN_FALLBACK in sys.argv[2:]:
            write_missing_fallback_masks(feminine, masculine, texbake, workdir)
        marks = write_marks(feminine[0], masculine[0])
    print(f"Unterwaesche: {(marks > 0).sum()} von {len(marks)} Vertices an Schnittkanten markiert")


if __name__ == "__main__":
    main()
