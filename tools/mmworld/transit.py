"""Steam train, station platform and lift shaft models (fixed designs, no variation).

Frames match game/game.cpp (addTrain) and game/content/maps.hpp:
  train: origin on the rail head under the boarding door, cars along local +X, platform side +Z.
  platform: origin at the boarding spot on the platform top; the track centre runs at z = -TRAIN_SETBACK,
  the rail head TRAIN_PLATFORM_HEIGHT below the platform.
  lift shaft: origin on the floor at the cage centre, open towards +Z (the exit side).
"""

import math

import numpy as np

from .mesh import Mesh

TRAIN_SETBACK = 2.6
TRAIN_PLATFORM_HEIGHT = 0.95
CAR_WIDTH = 2.7
CAR_FLOOR = 1.05
PLATFORM_LENGTH = 46.0
PLATFORM_DEPTH = 6.0
TRACK_HALF_LENGTH = 95.0


def wheel(m, centre, radius, width, side):
    cx, cy, cz = centre
    segs = 14
    rim_r, hub_r = radius, radius * 0.22
    for s in range(segs):
        a0, a1 = 2 * math.pi * s / segs, 2 * math.pi * (s + 1) / segs
        for r_out, r_in, mat in ((rim_r, rim_r * 0.84, "iron"),):
            p = [(cx + math.cos(a) * r, cy + math.sin(a) * r) for a, r in ((a0, r_out), (a1, r_out), (a1, r_in), (a0, r_in))]
            z = cz + side * width / 2
            m.poly(mat, [(x, y, z) for x, y in p] if side > 0 else [(x, y, z) for x, y in p[::-1]])
            mid = (a0 + a1) / 2
            m.quad(mat, (p[1][0], p[1][1], cz - width / 2), (p[0][0], p[0][1], cz - width / 2), (p[0][0], p[0][1], cz + width / 2),
                   (p[1][0], p[1][1], cz + width / 2), facing=(math.cos(mid), math.sin(mid), 0))
    for s in range(6):
        a = math.pi * s / 3
        m.segment_box("iron_rust", (cx + math.cos(a) * hub_r, cy + math.sin(a) * hub_r, cz), (cx + math.cos(a) * rim_r * 0.86, cy + math.sin(a) * rim_r * 0.86, cz),
                      0.07, width * 0.6)
    m.cylinder("brass", (cx, cy, cz - width * 0.4), hub_r, width * 0.8, 10)


def bogie(m, x, wheel_r=0.46):
    for dx in (-0.9, 0.9):
        for side in (-1, 1):
            wheel(m, (x + dx, wheel_r, side * 0.72), wheel_r, 0.12, side)
    m.box("iron", (x - 1.5, 0.35, -0.85), (x + 1.5, 0.62, 0.85))


def carriage(m, x0, x1, livery):
    length = x1 - x0
    floor, eave, roof = CAR_FLOOR, CAR_FLOOR + 2.35, CAR_FLOOR + 2.95
    hw = CAR_WIDTH / 2
    m.box("iron", (x0, floor - 0.28, -hw + 0.05), (x1, floor, hw - 0.05))
    m.box(livery, (x0, floor, -hw), (x1, floor + 0.95, hw))
    m.box("brass", (x0 - 0.02, floor + 0.95, -hw - 0.02), (x1 + 0.02, floor + 1.05, hw + 0.02))
    win_w, pier = 1.05, 0.42
    n = int((length - 1.2) // (win_w + pier))
    start = x0 + (length - n * (win_w + pier) + pier) / 2
    xs = [start + k * (win_w + pier) for k in range(n)]
    for side in (-1, 1):
        z = side * hw
        last = x0
        for wx in xs:
            m.quad(livery, *_wall_quad(last, wx, floor + 1.05, eave, z, side))
            m.quad("glass_lit", *_wall_quad(wx, wx + win_w, floor + 1.05, floor + 2.0, z - side * 0.04, side))
            m.quad(livery, *_wall_quad(wx, wx + win_w, floor + 2.0, eave, z, side))
            last = wx + win_w
        m.quad(livery, *_wall_quad(last, x1, floor + 1.05, eave, z, side))
    for x, sgn in ((x0, -1), (x1, 1)):
        m.poly(livery, [(x, floor, hw), (x, floor, -hw), (x, eave, -hw), (x, eave, hw)], facing=(sgn, 0, 0))
        m.poly(livery, [(x, eave, hw), (x, eave, -hw), (x, roof, 0)], facing=(sgn, 0, 0))
    m.quad("copper", (x0 - 0.15, eave, hw + 0.12), (x1 + 0.15, eave, hw + 0.12), (x1 + 0.15, roof, 0), (x0 - 0.15, roof, 0), facing=(0, 1, 1))
    m.quad("copper", (x1 + 0.15, eave, -hw - 0.12), (x0 - 0.15, eave, -hw - 0.12), (x0 - 0.15, roof, 0), (x1 + 0.15, roof, 0), facing=(0, 1, -1))
    m.box("brass", (x0 + 0.6, roof - 0.05, -0.08), (x1 - 0.6, roof + 0.08, 0.08))
    bogie(m, x0 + 2.4)
    bogie(m, x1 - 2.4)
    m.box("iron", (x1, floor - 0.1, -0.25), (x1 + 0.35, floor + 0.15, 0.25))


def _wall_quad(xa, xb, ya, yb, z, side):
    if side > 0:
        return (xa, ya, z), (xb, ya, z), (xb, yb, z), (xa, yb, z)
    return (xb, ya, z), (xa, ya, z), (xa, yb, z), (xb, yb, z)


def locomotive(m, x0, x1):
    hw = CAR_WIDTH / 2
    frame_y = 0.95
    m.box("iron", (x0, frame_y - 0.3, -hw + 0.1), (x1, frame_y, hw - 0.1))
    boiler_r = 1.0
    boiler_x0, boiler_x1 = x0 + 1.2, x1 - 4.2
    cy = frame_y + boiler_r + 0.05
    segs = 18
    for s in range(segs):
        a0, a1 = 2 * math.pi * s / segs, 2 * math.pi * (s + 1) / segs
        p0 = (cy + math.cos(a0) * boiler_r, math.sin(a0) * boiler_r)
        p1 = (cy + math.cos(a1) * boiler_r, math.sin(a1) * boiler_r)
        mid = (a0 + a1) / 2
        m.quad("iron", (boiler_x1, p0[0], p0[1]), (boiler_x1, p1[0], p1[1]), (boiler_x0, p1[0], p1[1]), (boiler_x0, p0[0], p0[1]),
               facing=(0, math.cos(mid), math.sin(mid)))
    m.poly("brass", [(boiler_x0, cy + math.cos(2 * math.pi * s / segs) * boiler_r, -math.sin(2 * math.pi * s / segs) * boiler_r) for s in range(segs)],
           facing=(-1, 0, 0))
    for bx in np.linspace(boiler_x0 + 0.3, boiler_x1 - 0.3, 5):
        for s in range(segs):
            a0, a1 = 2 * math.pi * s / segs, 2 * math.pi * (s + 1) / segs
            r = boiler_r + 0.04
            mid = (a0 + a1) / 2
            m.quad("brass", (bx + 0.1, cy + math.cos(a0) * r, math.sin(a0) * r), (bx + 0.1, cy + math.cos(a1) * r, math.sin(a1) * r),
                   (bx - 0.1, cy + math.cos(a1) * r, math.sin(a1) * r), (bx - 0.1, cy + math.cos(a0) * r, math.sin(a0) * r),
                   facing=(0, math.cos(mid), math.sin(mid)))
    stack_x = boiler_x0 + 1.0
    m.cylinder("iron", (stack_x, cy + boiler_r - 0.1, 0), 0.32, 1.3, 12, top_radius=0.42)
    m.cylinder("brass", (stack_x, cy + boiler_r + 1.15, 0), 0.5, 0.18, 12)
    m.dome("brass", (boiler_x0 + 3.2, cy + boiler_r - 0.05, 0), 0.38, 0.45, 12, 4)
    m.dome("brass", (boiler_x0 + 4.6, cy + boiler_r - 0.05, 0), 0.3, 0.35, 12, 4)
    m.box("iron", (boiler_x0 - 0.35, frame_y - 0.2, -hw), (boiler_x0, frame_y + 0.45, hw))
    m.poly("brass", [(boiler_x0 - 1.1, frame_y - 0.55, 0), (boiler_x0 - 0.35, frame_y - 0.2, -hw), (boiler_x0 - 0.35, frame_y - 0.2, hw)], facing=(0, 1, 0))
    m.quad("iron", (boiler_x0 - 0.35, frame_y - 0.2, hw), (boiler_x0 - 0.35, 0.15, hw), (boiler_x0 - 1.1, 0.15, 0), (boiler_x0 - 1.1, frame_y - 0.55, 0),
           facing=(-1, 0, 1))
    m.quad("iron", (boiler_x0 - 1.1, frame_y - 0.55, 0), (boiler_x0 - 1.1, 0.15, 0), (boiler_x0 - 0.35, 0.15, -hw), (boiler_x0 - 0.35, frame_y - 0.2, -hw),
           facing=(-1, 0, -1))
    m.cylinder("lamp_glow", (boiler_x0 - 0.05, cy + 0.2, 0), 0.22, 0.3, 10)
    cab_x0 = boiler_x1
    m.box("planks_dark", (cab_x0, frame_y, -hw), (x1 - 0.6, frame_y + 2.7, hw), faces="xXyzZ")
    m.box("glass_lit", (cab_x0 - 0.02, frame_y + 1.5, -0.9), (cab_x0, frame_y + 2.2, -0.3))
    m.box("glass_lit", (cab_x0 - 0.02, frame_y + 1.5, 0.3), (cab_x0, frame_y + 2.2, 0.9))
    m.box("copper", (cab_x0 - 0.3, frame_y + 2.7, -hw - 0.15), (x1 - 0.3, frame_y + 2.9, hw + 0.15))
    for i, wx in enumerate((x0 + 2.2, x0 + 4.0, x0 + 5.8)):
        for side in (-1, 1):
            wheel(m, (wx, 0.78, side * 0.8), 0.78, 0.14, side)
    for side in (-1, 1):
        m.segment_box("brass", (x0 + 2.2, 0.78, side * 0.92), (x0 + 5.8, 0.78, side * 0.92), 0.06, 0.12)
    bogie(m, x1 - 1.6, 0.4)
    m.box("iron", (x1 - 0.6, frame_y - 0.1, -0.25), (x1, frame_y + 0.15, 0.25))


def train():
    m = Mesh()
    locomotive(m, -22.0, -7.2)
    carriage(m, -6.6, 6.6, "fabric_red")
    carriage(m, 7.2, 20.4, "fabric_green")
    return m


def train_doors():
    m = Mesh()
    hw = CAR_WIDTH / 2
    m.box("brass", (-0.62, CAR_FLOOR, hw - 0.02), (0.62, CAR_FLOOR + 2.15, hw + 0.06))
    m.box("glass_lit", (-0.45, CAR_FLOOR + 1.2, hw + 0.06), (0.45, CAR_FLOOR + 1.9, hw + 0.08))
    return m


def track(m, x0, x1, z, rail_top):
    m.box("ballast", (x0, rail_top - 0.75, z - 1.6), (x1, rail_top - 0.3, z + 1.6), faces="Yxz")
    for x in np.arange(x0 + 0.3, x1, 0.65):
        m.box("planks_dark", (x - 0.13, rail_top - 0.32, z - 1.25), (x + 0.13, rail_top - 0.16, z + 1.25), faces="YxXzZ")
    for rz in (-0.72, 0.72):
        m.box("rail", (x0, rail_top - 0.16, z + rz - 0.04), (x1, rail_top, z + rz + 0.04), faces="YzZ")


def station_platform(length=PLATFORM_LENGTH, depth=PLATFORM_DEPTH, track_half=TRACK_HALF_LENGTH, canopy=True):
    m = Mesh()
    edge = -TRAIN_SETBACK + CAR_WIDTH / 2 + 0.12
    rail_top = -TRAIN_PLATFORM_HEIGHT
    m.box("flagstone", (-length / 2, -1.25, edge), (length / 2, 0.0, edge + depth), faces="YxXz")
    m.box("ashlar", (-length / 2, -1.25, edge - 0.02), (length / 2, -0.05, edge + 0.3), faces="z")
    m.box("brass", (-length / 2, -0.05, edge), (length / 2, 0.02, edge + 0.35), faces="Yz")
    track(m, -track_half, track_half, -TRAIN_SETBACK, rail_top)
    if canopy:
        for x in np.linspace(-length / 2 + 2, length / 2 - 2, 7):
            for z in (edge + 1.4, edge + depth - 0.8):
                m.cylinder("iron", (x, 0, z), 0.13, 4.6, 10)
                m.cylinder("brass", (x, 4.4, z), 0.2, 0.3, 10)
        z0, z1 = edge - 0.6, edge + depth + 0.2
        zm = (z0 + z1) / 2
        m.quad("slate", (-length / 2, 4.7, z0), (length / 2, 4.7, z0), (length / 2, 5.9, zm), (-length / 2, 5.9, zm), facing=(0, 1, -1))
        m.quad("slate", (length / 2, 4.7, z1), (-length / 2, 4.7, z1), (-length / 2, 5.9, zm), (length / 2, 5.9, zm), facing=(0, 1, 1))
        m.quad("iron", (length / 2, 4.68, z0), (-length / 2, 4.68, z0), (-length / 2, 5.88, zm), (length / 2, 5.88, zm), facing=(0, -1, 0))
        m.quad("iron", (-length / 2, 4.68, z1), (length / 2, 4.68, z1), (length / 2, 5.88, zm), (-length / 2, 5.88, zm), facing=(0, -1, 0))
        m.box("iron", (-length / 2, 4.5, z0), (length / 2, 4.7, z1), faces="xXzZ")
        for x in (-length / 4, length / 4):
            m.box("iron", (x - 0.05, 3.0, edge + 1.35), (x + 0.05, 4.5, edge + 1.45))
            m.box("planks_dark", (x - 1.6, 2.6, edge + 1.3), (x + 1.6, 3.2, edge + 1.5))
    for x in np.linspace(-length / 2 + 6, length / 2 - 6, 4):
        m.box("planks", (x - 1.0, 0.42, edge + depth - 1.2), (x + 1.0, 0.5, edge + depth - 0.7))
        for dx in (-0.85, 0.85):
            m.box("iron", (x + dx - 0.05, 0.0, edge + depth - 1.15), (x + dx + 0.05, 0.42, edge + depth - 0.75))
    return m


def platform_collision(length=PLATFORM_LENGTH, depth=PLATFORM_DEPTH):
    m = Mesh()
    edge = -TRAIN_SETBACK + CAR_WIDTH / 2 + 0.12
    m.box("flagstone", (-length / 2, -1.25, edge - 0.02), (length / 2, 1.2, edge + 0.02), faces="xXyYzZ")
    return m


def lift_shaft():
    m = Mesh()
    half, height = 1.85, 13.0
    for x in (-half, half):
        for z in (-half, half):
            m.box("iron", (x - 0.14, 0, z - 0.14), (x + 0.14, height, z + 0.14))
    for y in np.arange(3.6, height, 3.2):
        for (ax, az), (bx, bz) in (((-half, -half), (half, -half)), ((-half, -half), (-half, half)), ((half, -half), (half, half))):
            m.segment_box("iron", (ax, y, az), (bx, y, bz), 0.12, 0.18)
        m.segment_box("iron", (-half, y - 3.2, -half), (half, y, -half), 0.08, 0.08)
        m.segment_box("iron", (half, y - 3.2, -half), (-half, y, -half), 0.08, 0.08)
    m.box("brass", (-half - 0.3, height, -half - 0.3), (half + 0.3, height + 0.35, half + 0.3))
    for s in range(16):
        a = 2 * math.pi * s / 16
        m.segment_box("iron", (0, height + 2.2, 0), (math.cos(a) * 1.5, height + 2.2 + math.sin(a) * 1.5, 0), 0.06, 0.1)
    m.cylinder("brass", (0, height + 0.35, -0.2), 0.12, 1.7, 8)
    m.box("plaster_grey", (-half - 0.2, -0.02, -half - 0.2), (half + 0.2, 0.06, half + 0.2), faces="Y")
    m.box("brick_soot", (-half - 0.6, 0, -half - 0.6), (half + 0.6, 3.2, -half - 0.2))
    m.box("brick_soot", (-half - 0.6, 0, -half - 0.2), (-half - 0.2, 3.2, half))
    m.box("brick_soot", (half + 0.2, 0, -half - 0.2), (half + 0.6, 3.2, half))
    m.box("brass", (-half - 0.6, 3.2, -half - 0.6), (half + 0.6, 3.45, half + 0.2))
    m.cylinder("lamp_glow", (0, 3.0, half + 0.1), 0.18, 0.35, 8)
    return m
