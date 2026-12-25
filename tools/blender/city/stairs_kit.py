"""Treppenbausatz: Victorian timber switchback staircases with stringers, bullnose treads, newel posts and brass rails."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

BAY = 3.0
STAIR_STRIP = 1.2
STAIR_RUN = 2.6
STAIR_RISER_MAX = 0.225


def build_stair(rise, tag):
    p = Piece(f"stair_{tag}")
    half = rise / 2.0
    steps = max(4, int(math.ceil(half / STAIR_RISER_MAX - 1e-6)))
    step_h = half / steps
    tread = STAIR_RUN / steps
    land_y0 = STAIR_STRIP + STAIR_RUN
    land_y1 = land_y0 + 1.38

    lanes = (
        (0.18, 1.44, STAIR_STRIP, 1.0, 0.0),
        (1.56, 2.82, land_y0, -1.0, half),
    )
    for lane, (x0, x1, y_start, d, z_base) in enumerate(lanes):
        cx = 0.5 * (x0 + x1)
        w = x1 - x0
        y_end = y_start + d * STAIR_RUN
        for k in range(steps):
            ya = y_start + d * k * tread
            yb = ya + d * tread
            ym = 0.5 * (ya + yb)
            z1 = z_base + (k + 1) * step_h
            p.box("planks_dark", (cx, ym, z1 - 0.044 - (step_h - 0.044) * 0.5), (w - 0.06, tread, max(0.02, step_h - 0.044)))
            p.box("planks", (cx, ym - d * 0.018, z1 - 0.022), (w, tread + 0.036, 0.044))

        for sx in (x0 + 0.035, x1 - 0.035):
            p.beam("timber", (sx, y_start, z_base + 0.02), (sx, y_end, z_base + half + 0.02), 0.08, 0.24)

        rx = x0 - 0.055 if lane == 0 else x1 + 0.055
        p.beam("brass", (rx, y_start, z_base + 0.94), (rx, y_end, z_base + half + 0.94), 0.065, 0.055)
        for py, pz in ((y_start, z_base), (y_end, z_base + half)):
            p.box("timber", (rx, py, pz + 0.50), (0.095, 0.095, 1.00))
            p.dome("brass", (rx, py, pz + 1.00), 0.055, 0.065, segs=8, rings=2)
        for k in range(1, steps, 2):
            by = y_start + d * (k + 0.5) * tread
            bz = z_base + (k + 0.5) * step_h
            p.box("iron", (rx, by, bz + 0.47), (0.026, 0.026, 0.92))

        inner_x = x1 + 0.04 if lane == 0 else x0 - 0.04
        p.beam("brass", (inner_x, y_start, z_base + 0.94), (inner_x, y_end, z_base + half + 0.94), 0.05, 0.045)
        for py, pz in ((y_start, z_base), (y_end, z_base + half)):
            p.box("timber", (inner_x, py, pz + 0.50), (0.075, 0.075, 1.00))
        for k in range(1, steps, 2):
            by = y_start + d * (k + 0.5) * tread
            bz = z_base + (k + 0.5) * step_h
            p.box("iron", (inner_x, by, bz + 0.47), (0.024, 0.024, 0.92))

    p.box("planks", (1.50, 0.5 * (land_y0 + land_y1), half - 0.04), (2.64, land_y1 - land_y0, 0.08))
    p.box("timber", (1.50, 0.5 * (land_y0 + land_y1), half - 0.15), (2.68, land_y1 - land_y0 + 0.04, 0.14))
    p.finish(1800, glb_rel=f"any/stair_{tag}.glb")


def build_stairwell_rail():
    p = Piece("stairwell_rail")
    segs = (
        ((BAY, STAIR_STRIP), (BAY, 2 * BAY - 0.05)),
        ((0.0, 2 * BAY - 0.05), (BAY, 2 * BAY - 0.05)),
    )
    for (ax, ay), (bx, by) in segs:
        p.beam("brass", (ax, ay, 0.95), (bx, by, 0.95), 0.075, 0.06)
        p.beam("brass", (ax, ay, 0.14), (bx, by, 0.14), 0.045, 0.035)
        p.beam("timber", (ax, ay, 0.04), (bx, by, 0.04), 0.08, 0.08)
        n = max(2, int(math.hypot(bx - ax, by - ay) / 0.36))
        for k in range(1, n):
            t = k / n
            x, y = ax + (bx - ax) * t, ay + (by - ay) * t
            p.box("iron", (x, y, 0.54), (0.026, 0.026, 0.82))
            p.box("brass", (x, y, 0.54), (0.042, 0.042, 0.05))
    for nx, ny in ((BAY, STAIR_STRIP), (BAY, 2 * BAY - 0.05), (0.0, 2 * BAY - 0.05)):
        p.box("timber", (nx, ny, 0.50), (0.095, 0.095, 1.00))
        p.dome("brass", (nx, ny, 1.00), 0.058, 0.068, segs=8, rings=2)
    p.finish(750, glb_rel="any/stairwell_rail.glb")


build_stair(3.4, "34")
build_stair(4.0, "40")
build_stair(8.0, "80")
build_stairwell_rail()
