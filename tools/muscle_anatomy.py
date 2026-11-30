"""Procedural anatomy of the retired muscle relief bake, still used by the concept fit's muscle masses (tools/body_masses.py).

Each body region (torso, upper arms, forearms, thighs, shins) gets a frame along its bone from the rig's joints:
`along` runs from the proximal joint (0) to the distal one (1), `around` is the elliptic angle round the region's
cross-section (centre and half-extents measured from the mesh along the bone, smoothed), 0 = front; on the torso positive
towards the body's left (+x), on the limbs positive towards the outside. On the torso the coordinate flattens at the
midline, so the relief has no slope across the spine's UV seam. Muscles are placed in these coordinates, sized in
fractions of the region's length (round the body as arc length), so they follow the skeleton and the silhouette when
the body changes. A belly is a dome with separate radii in each direction; a groove is a smooth trough along a polyline.
Every feature only acts on the body parts it belongs to (part shares of the skin weights). Heights are millimetres
per gender (masculine, feminine).
"""
from dataclasses import dataclass, field

import numpy as np

TORSO, ARM_L, ARM_R, HEAD, LEG_L, LEG_R, HAND_L, HAND_R = range(8)
MASCULINE, FEMININE = range(2)
FRONT = np.array([0.0, 0.0, 1.0])
LEFT = np.array([1.0, 0.0, 0.0])
PROFILE_KNOTS = 32
PROFILE_SMOOTHING = 2.5
CORE_SHARE = 0.6
MIN_SAMPLES = 8
EXTENT_PERCENTILE = 2.0
GROOVE_END_TAPER = 0.2
THIGH_VALLEY_WIDTH = 0.045
THIGH_VALLEY_TAPER = 0.45
PART_SHARE_EDGES = (0.15, 0.7)
MIDLINE_SOFTENING = 0.004


@dataclass
class Belly:
    region: str
    around: float
    along: float
    size: tuple
    height: tuple
    sharpness: float = 2.0
    turn: float = 0.0
    parts: str = ""


@dataclass
class Groove:
    region: str
    points: list
    width: float
    depth: tuple
    parts: str = ""
    taper: float = GROOVE_END_TAPER


@dataclass
class Region:
    name: str
    start: np.ndarray
    end: np.ndarray
    lateral: np.ndarray
    parts: list
    mirrored: bool = False
    profile: dict = field(default_factory=dict)

    def __post_init__(self):
        axis = self.end - self.start
        self.length = np.linalg.norm(axis)
        self.axis = axis / self.length
        front = FRONT - self.axis * (FRONT @ self.axis)
        self.front = front / np.linalg.norm(front)
        side = self.lateral - self.axis * (self.lateral @ self.axis) - self.front * (self.lateral @ self.front)
        self.side = side / np.linalg.norm(side)

    def along(self, points):
        return (points - self.start) @ self.axis / self.length

    def measure(self, vertices, share):
        core = vertices[share > CORE_SHARE]
        t = self.along(core)
        offset = core - self.start
        width, depth = offset @ self.side, offset @ self.front
        knots = np.linspace(t.min(), t.max(), PROFILE_KNOTS)
        step = knots[1] - knots[0]
        rows, measured = [], []
        for knot in knots:
            near = np.abs(t - knot) < step
            if near.sum() < MIN_SAMPLES:
                continue
            low_w, high_w = np.percentile(width[near], [EXTENT_PERCENTILE, 100 - EXTENT_PERCENTILE])
            low_d, high_d = np.percentile(depth[near], [EXTENT_PERCENTILE, 100 - EXTENT_PERCENTILE])
            centre_w = 0.0 if self.mirrored else 0.5 * (low_w + high_w)
            half_w = max(high_w - centre_w, centre_w - low_w) if self.mirrored else 0.5 * (high_w - low_w)
            rows.append([centre_w, 0.5 * (low_d + high_d), half_w, 0.5 * (high_d - low_d)])
            measured.append(knot)
        rows = np.stack([np.interp(knots, measured, np.array(rows)[:, k]) for k in range(4)], 1)
        rows = smoothed(np.array(rows), PROFILE_SMOOTHING)
        self.profile = {"knots": knots, "rows": rows}

    def cross_section(self, t):
        knots, rows = self.profile["knots"], self.profile["rows"]
        return [np.interp(t, knots, rows[:, k]) for k in range(4)]

    def radius(self, t):
        _, _, half_w, half_d = self.cross_section(t)
        return 0.5 * (half_w + half_d)

    def coordinates(self, points):
        t = self.along(points)
        centre_w, centre_d, half_w, half_d = self.cross_section(t)
        offset = points - self.start
        across = offset @ self.side
        if self.mirrored:
            across = flattened_at_midline(across)
        around = np.arctan2((across - centre_w) / half_w, (offset @ self.front - centre_d) / half_d)
        return around, t, 0.5 * (half_w + half_d) / self.length


def smoothed(rows, sigma):
    reach = int(np.ceil(3 * sigma))
    kernel = np.exp(-0.5 * (np.arange(-reach, reach + 1) / sigma) ** 2)
    padded = np.pad(rows, ((reach, reach), (0, 0)), mode="edge")
    return np.stack([np.convolve(padded[:, k], kernel / kernel.sum(), mode="valid") for k in range(rows.shape[1])], 1)


def flattened_at_midline(across):
    return np.sign(across) * (np.sqrt(across * across + MIDLINE_SOFTENING ** 2) - MIDLINE_SOFTENING)


def wrapped(angle):
    return (angle + np.pi) % (2 * np.pi) - np.pi


def build_regions(vertices, parts, joints):
    regions = {"torso": Region("torso", joints["pelvis"], joints["neck"], LEFT, [TORSO], mirrored=True)}
    regions["torso"].measure(vertices, parts[:, TORSO])
    for suffix, sign, arm, leg in (("_l", 1.0, ARM_L, LEG_L), ("_r", -1.0, ARM_R, LEG_R)):
        lateral = LEFT * sign
        limbs = [("upperarm", "upperarm", "forearm", arm), ("forearm", "forearm", "hand", arm),
                 ("thigh", "thigh", "shin", leg), ("shin", "shin", "foot", leg)]
        for name, start, end, part in limbs:
            region = Region(name + suffix, joints[start + suffix], joints[end + suffix], lateral, [part])
            share = parts[:, part] * segment_share(region, vertices)
            region.measure(vertices, share)
            regions[name + suffix] = region
    return regions


def segment_share(region, vertices):
    t = region.along(vertices)
    return ((t > 0.05) & (t < 0.95)).astype(float)


EXTRA_PARTS = {"": [], "torso": [TORSO], "legs": [LEG_L, LEG_R], "arms": [ARM_L, ARM_R]}
MIDLINE_ANGLES = (0.0, 180.0, -180.0)


def element_parts(element, region):
    return region.parts + EXTRA_PARTS[element.parts]


def on_midline(element):
    angles = [element.around] if isinstance(element, Belly) else [around for around, _ in element.points]
    return all(angle in MIDLINE_ANGLES for angle in angles)


def regions_for(element, regions):
    if element.region == "torso":
        return [(regions["torso"], 1.0)] if on_midline(element) else [(regions["torso"], 1.0), (regions["torso"], -1.0)]
    return [(regions[element.region + suffix], 1.0) for suffix in ("_l", "_r")]


def relative(region, mirror, around_deg, along, points_coordinates):
    around, t, radius = points_coordinates
    du = wrapped(around - mirror * np.radians(around_deg)) * radius
    return du, t - along


def belly_shape(element, du, dv):
    turn = np.radians(element.turn)
    u = np.cos(turn) * du + np.sin(turn) * dv
    v = -np.sin(turn) * du + np.cos(turn) * dv
    inward, outward, down, up = element.size
    r = np.hypot(u / np.where(u < 0, inward, outward), v / np.where(v < 0, down, up))
    return np.clip(1.0 - r ** element.sharpness, 0.0, 1.0) ** 2


def groove_shape(element, region, mirror, coordinates):
    first_around, first_along = element.points[0]
    du, dv = relative(region, mirror, first_around, first_along, coordinates)
    du = du * mirror
    corners = []
    for around, along in element.points:
        radius = region.radius(along) / region.length
        corners.append((np.radians(around - first_around) * radius, along - first_along))
    lengths = [np.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(corners, corners[1:])]
    total = sum(lengths)
    distance = np.full(du.shape, np.inf)
    position = np.zeros(du.shape)
    walked = 0.0
    for (a, b), length in zip(zip(corners, corners[1:]), lengths):
        s = np.clip(((du - a[0]) * (b[0] - a[0]) + (dv - a[1]) * (b[1] - a[1])) / max(length * length, 1e-12), 0, 1)
        d = np.hypot(du - a[0] - s * (b[0] - a[0]), dv - a[1] - s * (b[1] - a[1]))
        closer = d < distance
        distance = np.where(closer, d, distance)
        position = np.where(closer, (walked + s * length) / max(total, 1e-12), position)
        walked += length
    ends = np.clip(position / element.taper, 0, 1) * np.clip((1 - position) / element.taper, 0, 1)
    ends = ends * ends * (3 - 2 * ends)
    return np.exp(-(distance / element.width) ** 2) * ends


def part_mask(parts, indices):
    share = parts[:, indices].sum(1)
    low, high = PART_SHARE_EDGES
    t = np.clip((share - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def relief(points, parts, regions, anatomy, gender):
    height = np.zeros(len(points))
    cache = {}
    for element in anatomy:
        for region, mirror in regions_for(element, regions):
            if region.name not in cache:
                cache[region.name] = region.coordinates(points)
            coordinates = cache[region.name]
            mask = part_mask(parts, element_parts(element, region))
            if isinstance(element, Belly):
                du, dv = relative(region, mirror, element.around, element.along, coordinates)
                shape = belly_shape(element, du * mirror, dv)
                height += element.height[gender] * 1e-3 * shape * mask
            else:
                height -= element.depth[gender] * 1e-3 * groove_shape(element, region, mirror, coordinates) * mask
    return height


def thigh_valley(points, depth):
    return Groove("thigh", points, THIGH_VALLEY_WIDTH, depth, taper=THIGH_VALLEY_TAPER)


def tendinous_line(along, half_width, rise, depth, width=0.012):
    return Groove("torso", [(-3.0, along), (half_width * 0.5, along - 0.004), (half_width, along + rise)], width, depth)


def abdominal_block(along, height, size=(0.05, 0.07, 0.048, 0.048)):
    return Belly("torso", 17.0, along, size, height, sharpness=2.5)


def serratus_finger(around, along, height):
    return Belly("torso", around, along, (0.05, 0.05, 0.03, 0.03), height, turn=25.0)


CHEST = [
    Belly("torso", 34.0, 0.69, (0.14, 0.17, 0.13, 0.15), (12.0, 0.0), sharpness=2.2, turn=-12.0),
    Groove("torso", [(4.0, 0.575), (20.0, 0.555), (40.0, 0.56), (58.0, 0.6), (70.0, 0.68)], 0.014, (5.0, 0.0)),
    Groove("torso", [(50.0, 0.92), (62.0, 0.8), (70.0, 0.72)], 0.016, (4.0, 1.0)),
    Groove("torso", [(8.0, 0.86), (30.0, 0.91), (52.0, 0.92)], 0.016, (2.0, 0.5)),
    Groove("torso", [(0.0, 0.55), (0.0, 0.84)], 0.012, (2.0, 0.5)),
]

ABDOMEN = [
    abdominal_block(0.50, (4.5, 0.0)),
    abdominal_block(0.40, (4.5, 0.0)),
    abdominal_block(0.305, (4.5, 0.0)),
    Belly("torso", 17.0, 0.375, (0.05, 0.07, 0.17, 0.19), (0.0, 0.9), sharpness=2.5),
    Belly("torso", 12.0, 0.12, (0.04, 0.06, 0.12, 0.08), (2.5, 1.2)),
    Groove("torso", [(0.0, 0.05), (0.0, 0.56)], 0.010, (2.5, 2.0)),
    tendinous_line(0.455, 30.0, 0.012, (3.0, 0.0)),
    tendinous_line(0.355, 30.0, 0.010, (3.0, 0.0)),
    tendinous_line(0.255, 28.0, 0.008, (2.0, 0.0)),
    Groove("torso", [(34.0, 0.55), (35.0, 0.40), (31.0, 0.25), (22.0, 0.08)], 0.014, (3.0, 1.6)),
    Groove("torso", [(40.0, 0.18), (26.0, 0.06), (12.0, -0.04)], 0.016, (4.0, 2.0)),
    Belly("torso", 47.0, 0.27, (0.06, 0.09, 0.16, 0.18), (6.0, 2.0)),
    serratus_finger(58.0, 0.54, (2.5, 0.0)),
    serratus_finger(60.0, 0.485, (2.5, 0.0)),
    serratus_finger(62.0, 0.43, (2.5, 0.0)),
]

BACK = [
    Groove("torso", [(180.0, -0.05), (180.0, 0.95)], 0.013, (4.0, 2.0)),
    Belly("torso", 165.0, 0.22, (0.04, 0.05, 0.24, 0.22), (10.0, 4.5)),
    Groove("torso", [(154.0, 0.02), (155.0, 0.25), (158.0, 0.44)], 0.016, (4.0, 1.8)),
    Belly("torso", 122.0, 0.50, (0.11, 0.13, 0.27, 0.14), (8.0, 3.0), turn=-25.0),
    Groove("torso", [(115.0, 0.60), (135.0, 0.44), (154.0, 0.28)], 0.016, (4.0, 1.6)),
    Belly("torso", 150.0, 0.94, (0.12, 0.07, 0.09, 0.07), (7.0, 3.0)),
    Belly("torso", 165.0, 0.78, (0.09, 0.09, 0.12, 0.09), (5.0, 2.2)),
    Belly("torso", 172.0, 0.60, (0.05, 0.045, 0.14, 0.09), (3.5, 1.5), turn=20.0),
    Groove("torso", [(178.0, 0.44), (166.0, 0.58), (152.0, 0.70), (140.0, 0.80)], 0.016, (3.0, 1.2)),
    Belly("torso", 142.0, 0.70, (0.06, 0.07, 0.07, 0.06), (7.0, 2.8)),
    Belly("torso", 120.0, 0.63, (0.045, 0.045, 0.04, 0.04), (6.0, 2.4)),
    Groove("torso", [(158.0, 0.86), (140.0, 0.83), (124.0, 0.80)], 0.014, (3.5, 1.4)),
    Groove("torso", [(162.0, 0.82), (158.0, 0.66), (142.0, 0.57)], 0.016, (3.5, 1.4)),
    Belly("torso", 150.0, -0.07, (0.12, 0.10, 0.10, 0.12), (4.0, 2.0), parts="legs"),
    Belly("torso", 110.0, 0.05, (0.06, 0.06, 0.06, 0.06), (2.5, 1.2)),
]

GLUTE_FORMS = [
    Groove("torso", [(180.0, 0.09), (180.0, -0.17)], 0.014, (0.0, 2.2), parts="legs"),
    Groove("torso", [(170.0, -0.135), (150.0, -0.125), (128.0, -0.08), (108.0, 0.0)], 0.03, (0.0, 2.4), parts="legs"),
    Belly("torso", 112.0, 0.045, (0.03, 0.03, 0.05, 0.05), (0.0, -0.7)),
]

ARMS = [
    Belly("upperarm", 30.0, 0.10, (0.10, 0.09, 0.30, 0.25), (7.0, 3.0), parts="torso"),
    Belly("upperarm", 90.0, 0.14, (0.10, 0.10, 0.34, 0.25), (7.0, 3.0), parts="torso"),
    Belly("upperarm", 150.0, 0.10, (0.09, 0.10, 0.30, 0.25), (6.0, 2.5), parts="torso"),
    Groove("upperarm", [(62.0, 0.0), (72.0, 0.3)], 0.025, (1.5, 0.6), parts="torso"),
    Groove("upperarm", [(122.0, 0.0), (112.0, 0.3)], 0.025, (1.5, 0.6), parts="torso"),
    Groove("upperarm", [(5.0, 0.30), (50.0, 0.42), (85.0, 0.50), (125.0, 0.42), (170.0, 0.30)], 0.03, (4.0, 1.6)),
    Belly("upperarm", 0.0, 0.58, (0.13, 0.13, 0.26, 0.24), (9.0, 3.5), sharpness=2.5),
    Groove("upperarm", [(-75.0, 0.25), (-80.0, 0.6), (-70.0, 0.9)], 0.03, (3.0, 1.2)),
    Groove("upperarm", [(75.0, 0.45), (70.0, 0.7), (45.0, 0.95)], 0.025, (3.5, 1.4)),
    Belly("upperarm", -140.0, 0.42, (0.10, 0.09, 0.24, 0.22), (8.0, 3.0)),
    Belly("upperarm", 130.0, 0.38, (0.10, 0.09, 0.20, 0.20), (8.0, 3.0)),
    Groove("upperarm", [(-175.0, 0.35), (-180.0, 0.62)], 0.03, (2.0, 0.8)),
    Groove("upperarm", [(-130.0, 0.66), (-180.0, 0.72), (-235.0, 0.62)], 0.04, (2.0, 0.8)),
    Belly("upperarm", 75.0, 0.72, (0.05, 0.05, 0.10, 0.10), (3.0, 1.2)),
    Belly("forearm", 70.0, 0.20, (0.09, 0.08, 0.22, 0.30), (7.0, 2.8)),
    Belly("forearm", 125.0, 0.30, (0.08, 0.08, 0.26, 0.30), (6.0, 2.4)),
    Belly("forearm", -40.0, 0.28, (0.12, 0.10, 0.25, 0.32), (7.0, 2.8)),
    Belly("forearm", -130.0, 0.30, (0.08, 0.08, 0.25, 0.30), (4.0, 1.6)),
    Groove("forearm", [(40.0, 0.05), (30.0, 0.4), (15.0, 0.7)], 0.025, (3.5, 1.4)),
    Groove("forearm", [(100.0, 0.05), (105.0, 0.6)], 0.025, (2.5, 1.0)),
    Groove("forearm", [(-100.0, 0.1), (-95.0, 0.6)], 0.025, (2.0, 0.8)),
    Groove("forearm", [(-40.0, 0.0), (20.0, 0.02), (60.0, 0.0)], 0.035, (1.0, 0.4)),
]

LEGS = [
    Belly("thigh", 0.0, 0.42, (0.09, 0.09, 0.35, 0.30), (5.0, 2.0)),
    Belly("thigh", 60.0, 0.50, (0.08, 0.12, 0.40, 0.38), (7.0, 2.8)),
    Belly("thigh", -40.0, 0.78, (0.09, 0.07, 0.13, 0.20), (9.0, 3.5)),
    thigh_valley([(30.0, 0.12), (32.0, 0.5), (25.0, 0.85)], (2.0, 0.5)),
    thigh_valley([(-20.0, 0.55), (-15.0, 0.88)], (1.6, 0.4)),
    thigh_valley([(50.0, 0.02), (20.0, 0.3), (-40.0, 0.65), (-70.0, 0.92)], (1.8, 0.3)),
    Belly("thigh", 5.0, 1.0, (0.055, 0.055, 0.05, 0.05), (5.0, 2.0)),
    thigh_valley([(-35.0, 0.90), (0.0, 0.93), (45.0, 0.90)], (1.5, 0.5)),
    Belly("thigh", -90.0, 0.25, (0.08, 0.08, 0.20, 0.15), (2.5, 1.0)),
    Belly("thigh", 150.0, 0.52, (0.09, 0.09, 0.34, 0.32), (7.0, 2.8)),
    Belly("thigh", -150.0, 0.52, (0.09, 0.09, 0.34, 0.32), (7.0, 2.8)),
    thigh_valley([(180.0, 0.25), (180.0, 0.9)], (2.0, 0.5)),
    thigh_valley([(105.0, 0.2), (105.0, 0.9)], (1.2, 0.3)),
    Groove("shin", [(-35.0, 0.03), (0.0, 0.06), (35.0, 0.03)], 0.02, (2.5, 1.0)),
    Belly("shin", -145.0, 0.28, (0.08, 0.07, 0.22, 0.13), (10.0, 4.0)),
    Belly("shin", 145.0, 0.25, (0.07, 0.08, 0.18, 0.12), (8.0, 3.2)),
    Groove("shin", [(180.0, 0.08), (180.0, 0.40)], 0.02, (3.0, 1.2)),
    Belly("shin", -115.0, 0.50, (0.05, 0.05, 0.12, 0.14), (3.0, 1.2)),
    Belly("shin", 115.0, 0.48, (0.05, 0.05, 0.12, 0.14), (3.0, 1.2)),
    Groove("shin", [(-105.0, 0.40), (-150.0, 0.47), (-180.0, 0.50), (-210.0, 0.47), (-255.0, 0.40)], 0.03, (2.0, 0.8)),
    Belly("shin", 40.0, 0.35, (0.04, 0.05, 0.25, 0.28), (5.0, 2.0)),
    Groove("shin", [(10.0, 0.08), (8.0, 0.72)], 0.018, (2.0, 0.8)),
    Groove("shin", [(75.0, 0.1), (80.0, 0.7)], 0.018, (2.0, 0.8)),
]

ANATOMY = CHEST + ABDOMEN + BACK + GLUTE_FORMS + ARMS + LEGS
