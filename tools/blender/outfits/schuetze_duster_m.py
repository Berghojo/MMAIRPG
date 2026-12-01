"""The Schuetze's long duster (docs/concept/classes_turnaround_all.png, top row): red-brown leather to mid-shin,
fitted over chest and arms, open in front below the belt and split at the back, with a stand collar and a broad belt.
Room is left for the pauldrons, bracers and knee cops that are worn over it."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import ARM, Garment, Hole, across, around, body_radius, decimated, edge_band, fitted, hemmed, \
    keep_above, merge, panel, smooth_closed, smooth_open, symmetric
from mm_sculpt import smoothstep

NAME = "schuetze_duster_m"
LODS = [
    {"ratio": 0.42, "rows": 26, "cols": 20, "ring": 40, "collar": (5, 16)},
    {"ratio": 0.17, "rows": 12, "cols": 10, "ring": 20, "collar": (2, 8)},
    {"ratio": 0.05, "rows": 4, "cols": 5, "ring": 10, "collar": (0, 0)},
]
WAIST = 1.0
NECK_Y, NECK_TILT = 1.475, 0.45
NECK_CENTRE, NECK_RADII = (0.0, 0.055), (0.088, 0.092)
WRIST_AT = 0.93
BODY_EASE, SLEEVE_EASE = 0.014, 0.009
SKIRT_TOP, HEM = WAIST + 0.045, 0.27
SKIRT_EASE = 0.022
HEM_FLARE = 0.07
FRONT_GAP = (0.16, 0.52)
SPLIT_TOP, BACK_GAP = 0.78, 0.16
CLOTH = 0.006
PIPING = 0.012
BELT_LOW, BELT_HIGH = WAIST - 0.012, WAIST + 0.052
COLLAR_HEIGHT, COLLAR_FLARE, COLLAR_GAP = 0.075, 0.018, 0.34
SKIRT_BONES = ("pelvis", "spine", "thigh", "shin")
FINE = np.linspace(0.0, math.pi, 91)


def neckline():
    return Hole(NECK_CENTRE, NECK_RADII, NECK_Y, NECK_TILT)


def coat_body(g):
    ref = g.ref
    wrist = across(ref, "forearm_l", "hand_l", WRIST_AT)
    rules = {
        "pelvis": [keep_above(WAIST)], "spine": [keep_above(WAIST), neckline()], "chest": [neckline()],
        "neck": [neckline()], "shoulder": [neckline()], "upperarm": [], "forearm": [wrist], "hand": [wrist],
    }
    return fitted(ref, rules, lambda p, base: np.where(np.isin(base, ARM), SLEEVE_EASE, BODY_EASE))


def skirt_centre(ref):
    points = ref.slice(WAIST, ("pelvis", "spine"))
    return np.array([0.0, (points[:, 1].min() + points[:, 1].max()) / 2])


def skirt_radii(ref, centre, heights):
    """Hull radius of the hips and legs per height on FINE angles, never narrowing downwards, flaring to the hem."""
    table = []
    previous = None
    for y in heights:
        r = body_radius(ref, y, SKIRT_BONES, centre, FINE) + SKIRT_EASE
        if previous is not None:
            r = np.maximum(r, previous)
        previous = r
        table.append(r)
    table = np.array(table)
    depth = smoothstep(SKIRT_TOP, HEM, heights)
    side = np.sin(FINE) ** 2 + 0.6 * np.maximum(-np.cos(FINE), 0) ** 2
    table += HEM_FLARE * depth[:, None] ** 1.6 * (0.45 + 0.55 * side)[None, :]
    for k in range(len(table)):
        table[k] = smooth_open(table[k], 6)
    return table


def skirt_half(ref, rows, cols):
    centre = skirt_centre(ref)
    heights = np.linspace(SKIRT_TOP, HEM, rows + 1)
    radii = skirt_radii(ref, centre, heights)
    grid = []
    for y, radius in zip(heights, radii):
        depth = smoothstep(SKIRT_TOP, HEM, y)
        front = FRONT_GAP[0] + (FRONT_GAP[1] - FRONT_GAP[0]) * depth
        back = BACK_GAP * smoothstep(SPLIT_TOP, HEM, y) if y < SPLIT_TOP else 0.0
        angles = np.linspace(front, math.pi - back, cols + 1)
        r = np.interp(angles, FINE, radius)
        x = r * np.sin(angles)
        if back == 0.0:
            x[-1] = 0.0
        grid.append(np.stack([x, np.full(cols + 1, y), centre[1] + r * np.cos(angles)], axis=1))
    split = [heights[j + 1] < SPLIT_TOP for j in range(rows)]
    outward = around(centre[1])
    cloth = panel(grid, CLOTH, outward, open_cols=(None, split))
    piping = [panel(edge_band(grid, edge, PIPING, CLOTH * 0.5, outward), 0.002, outward) for edge in ("bottom", "first")]
    return cloth, merge(*piping)


def ring_band(ref, y_low, y_high, bases, centre, segments, ease):
    angles = np.linspace(0.0, 2 * math.pi, segments + 1)
    rows = []
    for y in (y_low, y_high):
        r = smooth_closed(body_radius(ref, y, bases, centre, angles[:-1]), 2)
        r = np.append(r, r[0]) + ease
        rows.append(np.stack([centre[0] + r * np.sin(angles), np.full(segments + 1, y), centre[1] + r * np.cos(angles)], axis=1))
    return rows


def belt(ref, segments):
    centre = skirt_centre(ref)
    angles = np.linspace(0.0, 2 * math.pi, segments + 1)
    top = skirt_radii(ref, centre, np.array([SKIRT_TOP]))[0]
    r = np.interp(np.abs(np.angle(np.exp(1j * angles))), FINE, top) + CLOTH + 0.004
    rows = [np.stack([r * np.sin(angles), np.full(segments + 1, y), centre[1] + r * np.cos(angles)], axis=1)
            for y in (BELT_HIGH, BELT_LOW)]
    return panel(rows, 0.008, around(centre[1]),
                 open_cols=([False] * 1, [False] * 1))


def collar_half(rows, cols):
    centre = np.array(NECK_CENTRE)
    angles = np.linspace(COLLAR_GAP, math.pi, cols + 1)
    grid = []
    for j in range(rows + 1):
        t = j / rows
        grow = BODY_EASE + COLLAR_FLARE * t * t
        x = (NECK_RADII[0] + grow) * np.sin(angles)
        z = centre[1] + (NECK_RADII[1] + grow) * np.cos(angles)
        y = NECK_Y - NECK_TILT * (z - centre[1]) - 0.015 + COLLAR_HEIGHT * t * (0.75 + 0.25 * -np.cos(angles))
        x[-1] = 0.0
        grid.append(np.stack([x, y, z], axis=1))
    return panel(grid, 0.005, around(centre[1]), open_cols=(None, [False] * rows))


def build(g, lod, settings, body):
    torso_region = ("pelvis", "spine", "chest", "neck", "shoulder", "upperarm", "forearm")
    coat = hemmed(decimated(body, settings["ratio"]), CLOTH) if lod < 2 else decimated(body, settings["ratio"])
    g.add(lod, "coat", "CLOTH", coat, torso_region)
    skirt, piping = skirt_half(g.ref, settings["rows"], settings["cols"])
    hanging = dict(region=("pelvis", "spine", "thigh"), region_y=(0.62, 1.2), anchor="pelvis",
                   anchor_curve=[(SKIRT_TOP, 0.0), (0.8, 0.35), (HEM, 0.6)])
    g.add(lod, "skirt", "CLOTH", symmetric(skirt), **hanging)
    if lod < 2:
        g.add(lod, "piping", "TRIM", symmetric(piping), **hanging)
    g.add(lod, "belt", "LEATHER", belt(g.ref, settings["ring"]), ("pelvis", "spine"))
    rows, cols = settings["collar"]
    if rows:
        g.add(lod, "collar", "CLOTH", symmetric(collar_half(rows, cols)), ("neck", "chest", "shoulder"))


def main():
    g = Garment(NAME, "m", len(LODS))
    body = coat_body(g)
    print(f"coat body: {len(body.v)} vertices, {body.triangles()} triangles")
    for lod, settings in enumerate(LODS):
        build(g, lod, settings, body)
    g.export()


if __name__ == "__main__":
    main()
