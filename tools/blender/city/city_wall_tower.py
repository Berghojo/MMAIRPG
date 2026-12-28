"""Stadtmauerturm: round bastion tower with rusticated battered plinth, quoined shaft, machicolations, merlons, arched
windows, war banners and a shingled copper spire with dormers."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece, hero  # noqa: E402

FACETS = 16
FACET = math.tau / FACETS
FACET_FIT = math.cos(FACET / 2)
PLINTH_FOOT, PLINTH_HEAD = (-6.0, 7.80), (6.2, 6.75)
SHAFT_FOOT, SHAFT_HEAD = (6.2, 6.60), (26.8, 6.05)
STONE_PROUD, STONE_CHAMFER, STONE_JOINT = 0.11, 0.07, 0.07
COURSE_HEIGHT, LOWEST_COURSE, COURSES = 1.05, -2.3, 8
QUOIN_HEIGHT, QUOIN_FOOT, QUOINS = 1.0, 7.1, 18
WINDOW_HEADINGS = tuple(k * math.pi / 3.0 for k in range(6))
ROOF_FOOT, ROOF_HEIGHT, ROOF_RADIUS = 30.2, 8.6, 5.85
ROOF_TIERS, ROOF_FLARE, ROOF_SEGMENTS = 9, 0.17, 24

p = Piece("city_wall_tower")


def radius_at(z, foot, head):
    return foot[1] + (head[1] - foot[1]) * (z - foot[0]) / (head[0] - foot[0])


def box(mat, center, size, yaw=0.0):
    hero.Builder.box(p, mat, center, size, rot=(0.0, 0.0, yaw))


def beam(mat, p0, p1, w, h=None):
    hero.Builder.beam(p, mat, p0, p1, w, h)


def polar(angle, radius, z, along=0.0):
    return (math.cos(angle) * radius - math.sin(angle) * along, math.sin(angle) * radius + math.cos(angle) * along, z)


def stone(mat, angle, left, right, z0, z1, r0, r1):
    """A chamfered ashlar block proud of a sloping facet."""
    bm = p._bm(mat)
    back = [bm.verts.new(polar(angle, r - 0.18, z, a)) for a, z, r in ((left, z0, r0), (right, z0, r0), (right, z1, r1), (left, z1, r1))]
    front = [bm.verts.new(polar(angle, r + STONE_PROUD, z, a))
             for a, z, r in ((left + STONE_CHAMFER, z0 + STONE_CHAMFER, r0), (right - STONE_CHAMFER, z0 + STONE_CHAMFER, r0),
                             (right - STONE_CHAMFER, z1 - STONE_CHAMFER, r1), (left + STONE_CHAMFER, z1 - STONE_CHAMFER, r1))]
    bm.faces.new(front)
    bm.faces.new(back[::-1])
    for k in range(4):
        n = (k + 1) % 4
        bm.faces.new((back[k], back[n], front[n], front[k]))


def ring(mat, z, radius, height, top=None, segs=FACETS):
    p.cyl(mat, (0, 0, z), radius, radius if top is None else top, height, segs=segs, smooth=False)


ring("ashlar_dark", -6.0, 7.80, 12.2, 6.75)
ring("ashlar", 6.2, 6.60, 20.6, 6.05)
ring("ashlar_dark", 26.6, 6.30, 2.4, 7.15)
ring("ashlar_dark", 29.0, 5.65, 1.4, 5.45)

for course in range(COURSES):
    z0 = LOWEST_COURSE + course * COURSE_HEIGHT
    z1 = z0 + COURSE_HEIGHT - STONE_JOINT
    r0, r1 = (radius_at(z, PLINTH_FOOT, PLINTH_HEAD) * FACET_FIT for z in (z0, z1))
    half = radius_at(z1, PLINTH_FOOT, PLINTH_HEAD) * math.sin(FACET / 2) - 0.04
    for k in range(FACETS):
        angle = (k + 0.5) * FACET
        if course % 2:
            stone("ashlar_dark", angle, -half * 0.62, half * 0.62, z0, z1, r0, r1)
        else:
            stone("ashlar_dark", angle, -half, -STONE_JOINT, z0, z1, r0, r1)
            stone("ashlar_dark", angle, STONE_JOINT, half, z0, z1, r0, r1)

ring("ashlar", 6.05, 7.02, 0.30)
ring("brass", 6.35, 6.90, 0.22)
for z, deep, mat in ((9.0, 0.30, "ashlar_dark"), (15.8, 0.65, "ashlar_dark"), (16.45, 0.14, "brass"), (24.0, 0.34, "ashlar_dark")):
    ring(mat, z, radius_at(z, SHAFT_FOOT, SHAFT_HEAD) + 0.14, deep)

for rib in range(8):
    angle = rib * 2 * FACET
    for k in range(QUOINS):
        z = QUOIN_FOOT + k * QUOIN_HEIGHT
        long = 0.86 if k % 2 == 0 else 0.55
        r = radius_at(z, SHAFT_FOOT, SHAFT_HEAD)
        for yaw, sign in ((angle - FACET / 2, 1.0), (angle + FACET / 2, -1.0)):
            corner = r * math.sin(FACET / 2) * sign
            box("ashlar_dark", polar(yaw, r * FACET_FIT + 0.02, z + 0.45, corner - sign * (long / 2 - 0.06)), (0.20, long, QUOIN_HEIGHT - 0.12), yaw)


def arched_window(angle, z, width, height):
    surface = radius_at(z, SHAFT_FOOT, SHAFT_HEAD) + 0.02
    half, spring = width / 2, height - width / 2
    arc = [(-half * math.cos(t), spring + half * 1.15 * math.sin(t)) for t in (math.pi * k / 6 for k in range(7))]
    outline = [(half, 0.0), (-half, 0.0)] + arc
    bm = p._bm("amber_window")
    front = [bm.verts.new(polar(angle, surface + 0.12, z + h, a)) for a, h in outline]
    back = [bm.verts.new(polar(angle, surface - 0.20, z + h, a)) for a, h in outline]
    bm.faces.new(front)
    bm.faces.new(back[::-1])
    for k in range(len(outline)):
        n = (k + 1) % len(outline)
        bm.faces.new((back[k], back[n], front[n], front[k]))
    for (a0, h0), (a1, h1) in zip(arc[:-1], arc[1:]):
        beam("ashlar_dark", polar(angle, surface + 0.20, z + h0 + 0.16, a0 * 1.22), polar(angle, surface + 0.20, z + h1 + 0.16, a1 * 1.22), 0.34, 0.34)
    for sign in (-1.0, 1.0):
        for k in range(3):
            box("ashlar_dark", polar(angle, surface + 0.14, z + spring * (k + 0.5) / 3, sign * (half + 0.17)),
                (0.36, 0.34 + 0.14 * (k % 2), spring / 3 - 0.06), angle)
    box("ashlar_dark", polar(angle, surface + 0.24, z - 0.16), (0.58, width + 0.9, 0.28), angle)
    box("ashlar", polar(angle, surface + 0.30, z + height + 0.34), (0.40, 0.30, 0.56), angle)
    box("brass", polar(angle, surface + 0.16, z + height / 2), (0.08, 0.09, height), angle)
    for share in (0.34, 0.68):
        box("brass", polar(angle, surface + 0.16, z + height * share), (0.08, width, 0.09), angle)
    for sign in (-1.0, 1.0):
        box("ashlar_dark", polar(angle, surface + 0.12, z - 0.55, sign * half), (0.34, 0.24, 0.52), angle)


def arrow_slit(angle, z, surface):
    box("amber_window", polar(angle, surface + 0.03, z), (0.12, 0.20, 1.60), angle)
    box("amber_window", polar(angle, surface + 0.03, z + 0.20), (0.12, 0.70, 0.18), angle)
    for sign in (-1.0, 1.0):
        box("ashlar_dark", polar(angle, surface + 0.08, z, sign * 0.30), (0.24, 0.30, 1.90), angle)
    box("ashlar_dark", polar(angle, surface + 0.14, z + 1.08), (0.36, 1.10, 0.28), angle)
    box("ashlar_dark", polar(angle, surface + 0.14, z - 1.08), (0.36, 1.10, 0.28), angle)


for angle in WINDOW_HEADINGS:
    for z in (10.3, 19.3):
        arched_window(angle, z, 1.20, 2.90)
    arrow_slit(angle + math.pi / 6, 14.2, radius_at(14.2, SHAFT_FOOT, SHAFT_HEAD) * 0.995)


def banner(angle, top, width, drop):
    surface = radius_at(top, SHAFT_FOOT, SHAFT_HEAD) + 0.34
    half = width / 2
    cloth = [(-half, 0.0), (half, 0.0), (half, -drop), (0.0, -drop + half * 0.9), (-half, -drop)]
    for mat, shape, lift, thick in (("fabric_red", cloth, 0.0, 0.07),
                                    ("brass", [(-0.09, -0.5), (0.09, -0.5), (0.09, -drop * 0.62), (-0.09, -drop * 0.62)], 0.05, 0.05),
                                    ("brass", [(0.0, -drop * 0.22), (0.45, -drop * 0.34), (0.0, -drop * 0.46), (-0.45, -drop * 0.34)], 0.08, 0.05)):
        bm = p._bm(mat)
        front = [bm.verts.new(polar(angle, surface + lift + thick, top + h, a)) for a, h in shape]
        back = [bm.verts.new(polar(angle, surface + lift, top + h, a)) for a, h in shape]
        bm.faces.new(front)
        bm.faces.new(back[::-1])
        for k in range(len(shape)):
            n = (k + 1) % len(shape)
            bm.faces.new((back[k], back[n], front[n], front[k]))
    beam("brass", polar(angle, surface + 0.04, top + 0.06, -half - 0.3), polar(angle, surface + 0.04, top + 0.06, half + 0.3), 0.14)
    for sign in (-1.0, 1.0):
        beam("brass", polar(angle, surface - 0.5, top + 0.06, sign * half), polar(angle, surface + 0.04, top + 0.06, sign * half), 0.10)


for k in range(4):
    banner(math.pi / 6 + k * math.pi / 2 + (math.pi / 3 if k % 2 else 0.0), 23.4, 1.7, 6.0)

for k in range(2 * FACETS):
    angle = (k + 0.5) * FACET / 2
    fit = math.cos(FACET / 4)
    for z, reach, tall in ((25.3, 6.30, 0.60), (25.9, 6.62, 0.60), (26.5, 6.96, 0.62)):
        inner = 5.90
        box("ashlar_dark", polar(angle, (inner + reach) / 2 * fit, z + tall / 2), (reach - inner, 0.46, tall), angle)
ring("ashlar", 27.1, 7.12, 0.42)
ring("brass", 28.9, 7.28, 0.30)
ring("ashlar", 29.2, 7.05, 0.45)

for k in range(FACETS):
    angle = (k + 0.5) * FACET
    at = 6.85 * FACET_FIT - 0.12
    box("ashlar", polar(angle, at, 30.45), (0.95, 1.72, 1.70), angle)
    box("ashlar_dark", polar(angle, at, 31.42), (1.15, 1.95, 0.24), angle)
    p.cyl("ashlar_dark", polar(angle, at, 31.54), 0.62, 0.04, 0.50, segs=4, rot=(0.0, 0.0, angle), smooth=False)
    box("ashlar_dark", polar(angle, at + 0.48, 30.45), (0.06, 0.22, 1.05), angle)
    corner = k * FACET
    box("ashlar", polar(corner, 6.72, 29.95), (0.70, 0.95, 0.70), corner)

step = ROOF_HEIGHT / ROOF_TIERS
for tier in range(ROOF_TIERS):
    z = ROOF_FOOT + tier * step
    low = ROOF_RADIUS * (1.0 - tier / ROOF_TIERS) + ROOF_FLARE
    high = max(ROOF_RADIUS * (1.0 - (tier + 1) / ROOF_TIERS), 0.05)
    p.cyl("copper", (0, 0, z - 0.06), low, high, step + 0.06, segs=ROOF_SEGMENTS, smooth=False)
for k in range(8):
    angle = k * math.pi / 4.0 + math.pi / 8.0
    beam("brass", polar(angle, ROOF_RADIUS + 0.12, ROOF_FOOT + 0.1), polar(angle, 0.12, ROOF_FOOT + ROOF_HEIGHT), 0.17)
    p.cyl("brass", polar(angle, ROOF_RADIUS + 0.12, ROOF_FOOT), 0.16, 0.03, 0.85, segs=6)

for k in range(4):
    angle = k * math.pi / 2.0
    box("ashlar_dark", polar(angle, 3.90, 32.75), (1.55, 1.60, 2.30), angle)
    box("lamp_glow", polar(angle, 4.70, 32.65), (0.14, 0.90, 1.35), angle)
    box("brass", polar(angle, 4.78, 32.65), (0.10, 0.09, 1.45), angle)
    box("brass", polar(angle, 4.78, 32.80), (0.10, 0.95, 0.09), angle)
    box("brass", polar(angle, 4.80, 31.88), (0.30, 1.30, 0.16), angle)
    bm = p._bm("copper")
    eaves, ridge = 33.85, 35.15
    front = [bm.verts.new(polar(angle, 4.95, z, a)) for a, z in ((-1.05, eaves), (1.05, eaves), (0.0, ridge))]
    back = [bm.verts.new(polar(angle, 2.60, z, a)) for a, z in ((-1.05, eaves), (1.05, eaves), (0.0, ridge))]
    bm.faces.new(front)
    bm.faces.new(back[::-1])
    for i in range(3):
        n = (i + 1) % 3
        bm.faces.new((back[i], back[n], front[n], front[i]))
    for sign in (-1.0, 1.0):
        beam("brass", polar(angle, 5.00, eaves, sign * 1.10), polar(angle, 5.00, ridge + 0.04), 0.14)
    p.cyl("brass", polar(angle, 4.95, ridge), 0.09, 0.02, 0.75, segs=6)

p.cyl("brass", (0, 0, 38.5), 0.30, 0.07, 4.0, segs=8)
ring("brass", 38.55, 0.70, 0.16, segs=12)
p.dome("brass", (0, 0, 39.3), 0.55, 0.55, segs=10, rings=3)
p.dome("brass", (0, 0, 39.3), 0.55, -0.55, segs=10, rings=3)
for axis in (0.0, math.pi / 2.0):
    beam("brass", polar(axis, -0.9, 40.5), polar(axis, 0.9, 40.5), 0.08)
p.dome("brass", (0, 0, 41.1), 0.24, 0.24, segs=8, rings=2)
p.dome("brass", (0, 0, 41.1), 0.24, -0.24, segs=8, rings=2)
pennant = p._bm("fabric_red")
pennant.faces.new([pennant.verts.new(q) for q in ((0.08, 0.0, 42.3), (2.3, 0.0, 41.95), (1.6, 0.0, 41.75), (2.3, 0.0, 41.5), (0.08, 0.0, 41.4))])
p.finish()
