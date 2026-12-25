"""Components and devices of the colossal encounters (single models without destruction states)."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sector_kit import props  # noqa: E402


def plinth(p, radius=0.9, mat="ashlar_dark"):
    p.cyl(mat, (0, 0, 0), radius, radius * 0.92, 0.25, segs=10, smooth=False)


def heat_conduit(p):
    plinth(p, 1.0)
    p.lathe("iron_rust", (0, 0, 0.25), [(0.8, 0), (0.7, 0.5), (0.75, 1.2), (0.5, 1.7)], segs=12)
    for k in range(5):
        a = k * math.tau / 5
        p.box("lava", (math.sin(a) * 0.74, -math.cos(a) * 0.74, 0.85), (0.24, 0.08, 0.7), rot=(0, 0, a))
        p.pipe("copper", [(math.sin(a + 0.6) * 0.9, math.cos(a + 0.6) * 0.9, 0.2), (math.sin(a + 0.6) * 0.85, math.cos(a + 0.6) * 0.85, 1.4), (0, 0, 2.1)], 0.08, 6)
    p.cyl("lava", (0, 0, 1.9), 0.3, 0.24, 0.5, segs=10)
    p.torus_ring("brass", (0, 0, 2.05), 0.5, 0.08, segs=18, tube_segs=5)


def bellows(p):
    p.box("timber", (0, 0, 0.2), (2.4, 1.6, 0.3), bevel=0.05)
    for k in range(4):
        p.box("fabric_red" if k % 2 else "planks_dark", (-0.2, 0, 0.55 + 0.28 * k), (1.7 - 0.12 * k, 1.3, 0.2), rot=(0, 0.06 * k, 0), bevel=0.04)
    p.box("planks", (-0.2, 0, 1.75), (1.8, 1.4, 0.14), rot=(0, 0.26, 0), bevel=0.04)
    p.cone("copper", (0.95, 0, 0.6), 0.34, 0.9, segs=10)
    p.box("lava", (1.12, 0, 0.6), (0.3, 0.3, 0.3))
    for sy in (-1, 1):
        p.beam("iron_rust", (-0.9, sy * 0.85, 0.2), (-0.4, sy * 0.85, 2.4), 0.12, 0.12)
    p.beam("iron_rust", (-0.4, -0.9, 2.35), (-0.4, 0.9, 2.35), 0.14, 0.14)
    p.cogwheel("brass", (-0.4, -1.0, 2.35), 0.36, teeth=10, thick=0.12)


def cooling_valve(p):
    plinth(p, 0.7)
    p.pipe("copper", [(-0.9, 0, 0.3), (-0.4, 0, 0.7), (0.4, 0, 0.7), (0.9, 0, 0.3)], 0.17, 10)
    p.cyl("iron", (0, 0, 0.7), 0.22, 0.18, 0.7, segs=10)
    p.wheel((0, -0.12, 1.5), 0.5, (math.pi / 2 - 0.35, 0, 0), "brass")
    p.box("neon_teal", (0, -0.23, 0.9), (0.2, 0.06, 0.34))
    p.cyl("neon_teal", (0.62, 0, 0.72), 0.1, 0.1, 0.5, segs=8)


def bombard_winch(p):
    p.box("timber", (0, 0, 0.2), (2.0, 1.6, 0.3), bevel=0.05)
    for sy in (-1, 1):
        p.beam("timber", (-0.7, sy * 0.7, 0.3), (0, sy * 0.7, 1.5), 0.16, 0.16)
        p.beam("timber", (0.7, sy * 0.7, 0.3), (0, sy * 0.7, 1.5), 0.16, 0.16)
        p.cogwheel("brass", (0, sy * 0.86, 1.4), 0.5, teeth=12, thick=0.12)
    p.cyl("iron", (0, 0.6, 1.4), 0.3, 0.3, 1.2, segs=12, rot=(math.pi / 2, 0, 0))
    p.cyl("iron_rust", (0.0, -0.1, 1.7), 0.3, 0.36, 1.5, segs=12, rot=(0.6, 0, 0))
    p.torus_ring("brass", (0, -0.95, 2.93), 0.36, 0.07, segs=16, tube_segs=5, rot=(0.6, 0, 0))
    p.box("fabric_blue", (0.95, 0, 0.9), (0.06, 0.9, 0.9))


def signal_flare(p):
    plinth(p, 0.6, "ashlar")
    for k in range(3):
        a = k * math.tau / 3
        p.beam("iron", (math.sin(a) * 0.5, math.cos(a) * 0.5, 0.2), (math.sin(a) * 0.12, math.cos(a) * 0.12, 1.4), 0.08, 0.08)
    p.lathe("copper", (0, 0, 1.3), [(0.12, 0), (0.42, 0.15), (0.48, 0.45), (0.36, 0.5)], segs=12)
    p.cone("neon_teal", (0, 0, 1.6), 0.32, 0.8, segs=8)
    p.box("brass", (0.35, -0.35, 0.8), (0.1, 0.1, 0.5), rot=(0.5, 0, 0))


def scrap_generator(p):
    p.box("iron_rust", (0, 0, 0.6), (1.8, 1.4, 1.0), rot=(0, 0.04, 0), bevel=0.08)
    p.cyl("copper", (-0.9, 0, 1.35), 0.5, 0.5, 1.6, segs=12, rot=(0, math.pi / 2, 0))
    p.torus_ring("brass", (-0.3, 0, 1.35), 0.53, 0.07, segs=18, tube_segs=4, rot=(0, math.pi / 2, 0))
    p.torus_ring("brass", (0.4, 0, 1.35), 0.53, 0.07, segs=18, tube_segs=4, rot=(0, math.pi / 2, 0))
    p.cogwheel("brass", (0.75, -0.05, 1.35), 0.6, teeth=12, thick=0.16, axis="X")
    p.box("lamp_glow", (0, -0.72, 0.7), (0.9, 0.06, 0.34))
    p.cyl("iron_rust", (-0.6, 0.3, 1.7), 0.14, 0.12, 0.9, segs=8)
    p.pipe("iron", [(0.9, 0.4, 0.3), (1.3, 0.4, 0.8), (0.8, 0.3, 1.4)], 0.08, 6)
    p.box("planks_dark", (0.3, -0.9, 0.25), (0.8, 0.5, 0.1), rot=(0.2, 0.1, 0.3))


def throne_chain(p):
    plinth(p, 1.1, "iron_rust")
    p.beam("iron_rust", (-0.5, 0, 0.2), (0.1, 0, 1.6), 0.4, 0.4)
    p.beam("iron_rust", (0.6, 0, 0.2), (0.0, 0, 1.6), 0.4, 0.4)
    p.torus_ring("iron", (0, 0, 1.9), 0.42, 0.12, segs=18, tube_segs=6, rot=(math.pi / 2, 0, 0))
    for k in range(4):
        p.torus_ring("iron", (0.35 + 0.36 * k, 0, 2.15 + 0.14 * k), 0.24, 0.07, segs=12, tube_segs=5, rot=(math.pi / 2 if k % 2 else 0.0, 0.35, 0))
    p.box("lamp_glow", (0.05, -0.28, 1.1), (0.24, 0.12, 0.4))
    p.cogwheel("brass", (-0.2, -0.4, 0.6), 0.36, teeth=10, thick=0.12)


def kill_switch(p):
    p.box("iron_rust", (0, 0, 0.7), (0.9, 0.5, 1.4), bevel=0.06)
    p.box("brass", (0, -0.27, 0.9), (0.66, 0.05, 0.8))
    p.beam("iron", (0, -0.3, 0.75), (0.22, -0.75, 1.25), 0.09, 0.09)
    p.dome("neon_red", (0.22, -0.75, 1.22), 0.13, 0.16, segs=10, rings=4)
    p.box("lamp_glow", (0, 0, 1.52), (0.3, 0.3, 0.2))
    p.box("planks_dark", (0, 0, 0.05), (1.3, 0.9, 0.1))


def metronome(p):
    plinth(p, 0.7, "ashlar")
    corners = [(-0.5, -0.4), (0.5, -0.4), (0.5, 0.4), (-0.5, 0.4)]
    for (x0, y0), (x1, y1) in zip(corners, corners[1:] + corners[:1]):
        p.beam("brass", (x0, y0, 0.25), (x0 * 0.35, y0 * 0.35, 2.1), 0.09, 0.09)
        p.beam("brass", (x0, y0, 0.3), (x1, y1, 0.3), 0.09, 0.09)
    p.box("plaster_cream", (0, 0.1, 0.6), (0.7, 0.4, 0.6), bevel=0.04)
    p.beam("iron", (0, -0.2, 0.6), (0.45, -0.2, 2.3), 0.05, 0.05)
    p.dome("sapphire_glow", (0.36, -0.2, 1.9), 0.16, 0.2, segs=10, rings=4)
    p.cyl("copper", (0, 0, 2.1), 0.22, 0.14, 0.2, segs=8)


def growth_node(p):
    p.lathe("foliage", (0, 0, 0), [(1.1, 0), (0.9, 0.35), (0.55, 0.8), (0.75, 1.3), (0.6, 1.8), (0.0, 2.1)], segs=12)
    for k in range(7):
        a = k * math.tau / 7
        c, s = math.cos(a), math.sin(a)
        pts = [(s * 0.5, c * 0.5, 0.9), (s * 1.0, c * 1.0, 0.55), (s * 1.5, c * 1.5, 0.12), (s * 2.0 - c * 0.3, c * 2.0 + s * 0.3, 0.06)]
        for q0, q1, w in zip(pts[:-1], pts[1:], (0.24, 0.18, 0.12)):
            p.beam("timber", q0, q1, w, w)
        p.beam("copper", (s * 0.62, c * 0.62, 1.0), (s * 0.5, c * 0.5, 2.2), 0.05, 0.05)
    for x, y, z, r in ((0.35, -0.5, 1.2, 0.24), (-0.4, -0.45, 1.5, 0.2), (0.0, -0.6, 0.75, 0.18), (0.45, 0.35, 1.6, 0.2)):
        p.dome("neon_teal", (x, y, z), r, r * 1.2, segs=8, rings=4)


def spore_heart(p):
    p.lathe("rock", (0, 0, 0), [(1.0, 0), (0.8, 0.3), (0.5, 0.5)], segs=10, smooth=False)
    p.lathe("plaster_cream", (0, 0, 0.3), [(0.3, 0), (0.26, 0.9), (0.34, 1.5)], segs=10)
    p.dome("fabric_red", (0, 0, 1.65), 1.2, 0.8, segs=16, rings=5)
    p.lathe("lamp_glow", (0, 0, 1.6), [(1.15, 0.05), (0.5, 0.1), (0.3, 0.2)], segs=14)
    for k in range(6):
        a = k * 1.05
        p.dome("plaster_cream", (math.sin(a) * 0.75, math.cos(a) * 0.75, 2.12), 0.17, 0.12, segs=7, rings=3)
    for x, y, h, r in ((1.0, -0.5, 0.7, 0.4), (-0.9, -0.6, 0.5, 0.32), (0.5, 0.9, 0.6, 0.35)):
        p.cyl("plaster_cream", (x, y, 0), 0.12, 0.1, h, segs=7)
        p.dome("fabric_red", (x, y, h), r, r * 0.7, segs=10, rings=4)


def sluice_gate(p):
    for sx in (-1, 1):
        p.box("rock", (sx * 0.8, 0, 0.8), (0.5, 0.7, 1.6), bevel=0.06)
    p.box("planks_dark", (0, 0, 0.75), (1.2, 0.16, 1.1))
    p.box("timber", (0, 0, 1.7), (2.3, 0.4, 0.26), bevel=0.04)
    p.cyl("iron", (0, 0, 1.3), 0.07, 0.07, 1.0, segs=8)
    p.wheel((0, 0, 2.35), 0.5, (0, 0, 0), "brass")
    p.box("neon_teal", (0, -0.12, 0.2), (1.1, 0.06, 0.24))


def corrupted_core(p):
    plinth(p, 1.1, "iron_rust")
    p.lathe("iron_rust", (0, 0, 0.25), [(0.9, 0), (0.65, 0.35), (0.6, 0.6)], segs=12)
    p.lathe("lava", (0, 0, 0.75), [(0.2, 0), (0.55, 0.35), (0.62, 0.75), (0.45, 1.2), (0.1, 1.45)], segs=12)
    for k in range(5):
        a = k * math.tau / 5
        s, c = math.sin(a), math.cos(a)
        pts = [(s * 0.6, c * 0.6, 0.6), (s * 0.85, c * 0.85, 1.3), (s * 0.6, c * 0.6, 2.05), (s * 0.12, c * 0.12, 2.45)]
        for q0, q1 in zip(pts[:-1], pts[1:]):
            p.beam("copper", q0, q1, 0.12, 0.12)
        p.beam("iron_rust", (s * 0.9, c * 0.9, 0.2), (s * 1.5, c * 1.5, 0.9), 0.1, 0.1)
    p.torus_ring("brass", (0, 0, 1.35), 0.95, 0.06, segs=24, tube_segs=4, rot=(0.25, 0.1, 0))


def reactor_breach(p):
    """Overloaded conduits that ring the reactor cathedral (radius 23 m) while the core melts down."""
    radius, count = 23.4, 10
    for k in range(count):
        a = k * math.tau / count + math.pi / count
        s, c = math.sin(a), math.cos(a)
        p.box("iron_rust", (s * radius, c * radius, 1.4), (2.0, 1.4, 2.8), rot=(0, 0, -a), bevel=0.12)
        p.box("lava", (s * (radius + 0.72), c * (radius + 0.72), 1.5), (1.1, 0.1, 1.5), rot=(0, 0, -a))
        p.pipe("copper", [(s * radius, c * radius, 2.8), (s * (radius - 0.6), c * (radius - 0.6), 7.0), (s * (radius - 3.0), c * (radius - 3.0), 10.5)], 0.4, 10)
        b = a + math.pi / count
        s1, c1 = math.sin(b), math.cos(b)
        p.beam("copper", (s * radius, c * radius, 5.0), (s1 * (radius + 0.6), c1 * (radius + 0.6), 5.6), 0.5, 0.5)
        a1 = a + math.tau / count
        p.beam("copper", (s1 * (radius + 0.6), c1 * (radius + 0.6), 5.6), (math.sin(a1) * radius, math.cos(a1) * radius, 5.0), 0.5, 0.5)
        p.box("lava", (s1 * (radius + 0.6), c1 * (radius + 0.6), 5.6), (1.2, 0.8, 0.8), rot=(0, 0.5, -b))
        p.cone("lava", (s * (radius - 0.6), c * (radius - 0.6), 7.0), 0.5, 1.8, segs=8)
        p.box("iron_rust", (s1 * (radius + 1.6), c1 * (radius + 1.6), 0.3), (1.3, 0.9, 0.5), rot=(0.2, 0.15, k * 0.9), bevel=0.06)


props({"heat_conduit": heat_conduit, "bellows": bellows, "cooling_valve": cooling_valve, "bombard_winch": bombard_winch, "signal_flare": signal_flare,
       "scrap_generator": scrap_generator, "throne_chain": throne_chain, "kill_switch": kill_switch, "metronome": metronome, "growth_node": growth_node,
       "spore_heart": spore_heart, "sluice_gate": sluice_gate, "corrupted_core": corrupted_core, "reactor_breach": reactor_breach})
