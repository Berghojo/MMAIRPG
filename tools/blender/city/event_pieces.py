"""Things heroes work on during world events: devices with moving parts, rubble, barricades, loads and wagons (fixed models).

A piece with several stages is written once per stage as assets/models/events/<name>_<stage>.glb, from untouched to done;
moving parts are modelled around their pivot at the origin. Which marker word of an event shows which piece stands in
assets/effects/event_props.json. Run: python -I tools/blender/city/event_pieces.py [piece ...]; MM_PREVIEW=<dir> adds renders.
"""

import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "structures")]
import bpy  # noqa: E402
import city_kit  # noqa: E402
from sector_kit import Sector  # noqa: E402

OUT_DIR = os.path.join(city_kit.ROOT, "assets", "models", "events")
UP = math.pi / 2


def rounded(points, steps=5):
    """The same way through all points, bent softly instead of kinked."""
    ends = [points[0], *points, points[-1]]
    way = []
    for a, b, c, d in zip(ends, ends[1:], ends[2:], ends[3:]):
        for k in range(steps):
            t = k / steps
            way.append(tuple(0.5 * (2 * q + (r - o) * t + (2 * o - 5 * q + 4 * r - s) * t * t + (3 * q - o - 3 * r + s) * t ** 3) for o, q, r, s in zip(a, b, c, d)))
    return [*way, tuple(points[-1])]


class Prop(Sector):
    def __init__(self, name):
        super().__init__(name, "intact")
        self.name = name

    def save(self):
        city_kit.hero.OUT_DIR = OUT_DIR
        os.makedirs(OUT_DIR, exist_ok=True)
        self.export(f"{self.name}.glb")
        print(f"{self.name}: {sum(len(o.data.polygons) for o in bpy.context.scene.objects if o.type == 'MESH')} Dreiecke")
        if os.environ.get("MM_PREVIEW"):
            city_kit._preview(self.name, os.environ["MM_PREVIEW"])

    def tube(self, mat, points, radius, sides=6, closed=False, taper=1.0):
        super().tube(mat, points if closed or len(points) < 3 else rounded(points), radius, sides, closed, taper)

    def cart_wheel(self, center, radius, spokes, width):
        city_kit.Piece.wheel(self, center, radius, axle="Y", spokes=spokes, width=width)

    def plinth(self, half_x, half_y, height=0.14):
        self.box("ashlar_dark", (0, 0, height / 2), (2 * half_x, 2 * half_y, height), bevel=0.03)
        for sx in (-1, 1):
            for sy in (-1, 1):
                self.cyl("iron", (sx * (half_x - 0.1), sy * (half_y - 0.1), height), 0.045, 0.04, 0.05, segs=6)

    def bolted_ring(self, mat, center, radius, thick, bolts=8, axis="Z", bolt="iron"):
        """Flange with bolts; the axis names the direction the pipe runs in."""
        turn = {"Z": (0, 0, 0), "X": (0, UP, 0), "Y": (UP, 0, 0)}[axis]
        shift = {"Z": (0, 0, thick / 2), "X": (thick / 2, 0, 0), "Y": (0, -thick / 2, 0)}[axis]
        self.cyl(mat, tuple(c - s for c, s in zip(center, shift)), radius, radius, thick, segs=22, rot=turn)
        for k in range(bolts):
            a = 2 * math.pi * k / bolts + 0.2
            u, v = math.cos(a) * radius * 0.84, math.sin(a) * radius * 0.84
            off = {"Z": (u, v, 0), "X": (0, u, v), "Y": (u, 0, v)}[axis]
            start = tuple(c + o - s * 1.5 for c, o, s in zip(center, off, shift))
            self.cyl(bolt, start, thick * 0.32, thick * 0.32, thick * 1.5, segs=6, rot=turn, smooth=False)

    def signal(self, x, y, z, lit):
        """Lamp in a cage: red while there is work to do, amber when it is done."""
        self.cyl("brass", (x, y, z), 0.075, 0.085, 0.05, segs=14)
        self.ball("lamp_glow" if lit else "neon_red", (x, y, z + 0.12), (0.11, 0.11, 0.15), detail=2)
        for k in range(4):
            a = UP * k + 0.4
            c, s = math.cos(a) * 0.075, math.sin(a) * 0.075
            self.tube("iron", [(x + c, y + s, z + 0.04), (x + c, y + s, z + 0.15), (x, y, z + 0.23)], 0.008, sides=4)

    def dial(self, x, y, z, radius, share, mat="brass"):
        """Round gauge facing the front."""
        self.cyl(mat, (x, y, z), radius, radius, 0.05, segs=22, rot=(UP, 0, 0))
        self.cyl("fabric_cream", (x, y - 0.045, z), radius * 0.84, radius * 0.84, 0.012, segs=22, rot=(UP, 0, 0))
        for k in range(9):
            a = math.radians(225 - 270 * k / 8)
            self.beam("iron", (x + math.cos(a) * radius * 0.6, y - 0.062, z + math.sin(a) * radius * 0.6), (x + math.cos(a) * radius * 0.76, y - 0.062, z + math.sin(a) * radius * 0.76), 0.012, 0.006)
        a = math.radians(225 - 270 * share)
        self.beam("neon_red" if share > 0.7 else "iron", (x, y - 0.068, z), (x + math.cos(a) * radius * 0.7, y - 0.068, z + math.sin(a) * radius * 0.7), 0.018, 0.008)
        self.torus_ring(mat, (x, y - 0.055, z), radius * 0.92, radius * 0.09, segs=24, tube_segs=6, rot=(UP, 0, 0))

    def rope_wound(self, x, y, z, radius, width, turns=9, thick=0.022):
        for k in range(turns):
            self.loop_rope("straw", (x - width / 2 + width * (k + 0.5) / turns, y, z), radius, thick, tilt=(0, UP, 0), segs=18, sides=5)

    def stones(self, blocks, mats=("ashlar", "ashlar_dark", "brick_red")):
        for k, (x, y, z, size, turn) in enumerate(blocks):
            self.box(mats[k % len(mats)], (x, y, z), (size * 1.3, size * 0.85, size * 0.7), rot=(0.2 * math.sin(turn * 3), 0.25 * math.cos(turn * 2), turn), bevel=0.035)


def valve(p, stage):
    p.plinth(0.85, 0.5)
    for sx in (-1, 1):
        p.tube("copper", [(sx * 0.62, 0, 0.05), (sx * 0.62, 0, 0.62), (sx * 0.56, 0, 0.82), (sx * 0.36, 0, 0.92), (0, 0, 0.92)], 0.15, sides=16)
        p.bolted_ring("brass", (sx * 0.62, 0, 0.22), 0.24, 0.06)
        p.bolted_ring("brass", (sx * 0.34, 0, 0.92), 0.23, 0.06, axis="X")
    p.ball("brass", (0, 0, 0.92), (0.58, 0.52, 0.56))
    p.cyl("brass", (0, 0, 1.12), 0.15, 0.11, 0.2, segs=16)
    p.bolted_ring("iron", (0, 0, 1.18), 0.19, 0.05, bolts=6)
    p.cyl("iron", (0, 0, 1.3), 0.04, 0.04, 0.2, segs=10)
    p.dial(0.0, -0.24, 0.92, 0.17, 0.95 if stage == 0 else 0.35)
    p.beam("iron", (-0.62, 0.0, 0.5), (0.62, 0.0, 0.5), 0.05, 0.05)
    p.tube("copper", [(-0.62, 0.1, 0.55), (-0.62, 0.32, 0.6), (-0.62, 0.36, 1.2), (-0.62, 0.3, 1.34)], 0.045, sides=9)
    p.signal(-0.62, 0.3, 1.36, stage == 1)


def valve_wheel(p, _):
    p.torus_ring("boards_red", (0, 0, 0), 0.34, 0.032, segs=30, tube_segs=8)
    for k in range(5):
        a = 2 * math.pi * k / 5
        p.tube("boards_red", [(0, 0, -0.02), (math.cos(a) * 0.18, math.sin(a) * 0.18, 0.015), (math.cos(a) * 0.34, math.sin(a) * 0.34, 0)], 0.022, sides=7)
    p.cyl("brass", (0, 0, -0.05), 0.075, 0.06, 0.1, segs=12)
    p.cyl("iron", (0, 0, 0.05), 0.035, 0.03, 0.04, segs=6)


def switch(p, stage):
    p.plinth(0.55, 0.38)
    p.box("boards_green", (0, 0.08, 0.92), (0.82, 0.42, 1.52), bevel=0.04)
    p.box("iron", (0, 0.08, 1.72), (0.94, 0.54, 0.08), bevel=0.02)
    for sx in (-1, 1):
        for z in (0.3, 0.9, 1.5):
            p.cyl("brass", (sx * 0.36, -0.13, z), 0.022, 0.018, 0.03, segs=6, rot=(UP, 0, 0))
    p.box("iron", (0, -0.14, 0.98), (0.3, 0.05, 0.74), bevel=0.015)
    p.box("iron_rust", (0, -0.17, 0.98), (0.07, 0.03, 0.6))
    p.dial(-0.27, -0.13, 1.42, 0.1, 0.1 if stage == 0 else 0.6)
    p.dial(0.27, -0.13, 1.42, 0.1, 0.05 if stage == 0 else 0.55)
    p.signal(0, 0.08, 1.76, stage == 1)
    for k, x in enumerate((-0.28, 0.0, 0.28)):
        p.cyl("fabric_cream", (x, 0.2, 1.76), 0.05, 0.035, 0.13, segs=12)
        p.tube("iron", [(x, 0.2, 1.88), (x * 1.3, 0.42, 1.82), (x * 1.5, 0.52, 1.1), (x * 1.6, 0.6, 0.06), (x * 2.2, 0.95 + 0.1 * k, 0.03)], 0.028, sides=7)
    for x in (-0.24, 0.24):
        p.cyl("brass" if stage else "iron_rust", (x, -0.13, 0.58), 0.045, 0.045, 0.32, segs=12)
        for z in (0.58, 0.72, 0.88):
            p.box("iron", (x, -0.13, z), (0.12, 0.06, 0.03))


def switch_lever(p, _):
    p.cyl("iron", (-0.09, 0, 0), 0.055, 0.055, 0.18, segs=14, rot=(0, UP, 0))
    p.beam("iron", (0, 0, 0), (0, -0.05, 0.44), 0.06, 0.035)
    p.cyl("boards_red", (0, -0.05, 0.42), 0.032, 0.045, 0.17, segs=12)
    p.ball("boards_red", (0, -0.05, 0.61), (0.1, 0.1, 0.1), detail=2)


def flywheel(p, _):
    p.torus_ring("iron", (0, 0, 0), 0.5, 0.055, segs=36, tube_segs=8, rot=(UP, 0, 0))
    p.torus_ring("brass", (0, 0, 0), 0.43, 0.02, segs=36, tube_segs=6, rot=(UP, 0, 0))
    for k in range(6):
        a = math.pi * k / 3
        p.beam("iron", (0, 0, 0), (math.cos(a) * 0.48, 0, math.sin(a) * 0.48), 0.05, 0.04)
    p.cyl("brass", (0, 0.09, 0), 0.1, 0.1, 0.18, segs=16, rot=(UP, 0, 0))
    p.cyl("timber", (0.3, -0.02, 0.05), 0.026, 0.03, 0.2, segs=10, rot=(UP, 0, 0))


def pump(p, stage):
    p.plinth(1.0, 0.6)
    p.cyl("copper", (-0.5, 0, 0.14), 0.36, 0.36, 1.1, segs=26)
    p.dome("brass", (-0.5, 0, 1.24), 0.36, 0.22)
    for z in (0.2, 0.7, 1.2):
        p.bolted_ring("brass", (-0.5, 0, z), 0.4, 0.05, bolts=10)
    p.cyl("iron", (0.36, 0, 0.14), 0.24, 0.24, 0.66, segs=22)
    p.bolted_ring("brass", (0.36, 0, 0.82), 0.29, 0.06)
    p.cyl("brass", (0.36, 0, 0.84), 0.05, 0.05, 0.36, segs=10)
    for sy in (-1, 1):
        p.beam("iron", (0.36, sy * 0.24, 0.14), (0.36, sy * 0.13, 1.3), 0.07, 0.07)
    p.beam("iron", (0.36, -0.36, 1.22), (0.36, 0.2, 1.22), 0.07, 0.07)
    p.tube("copper", [(-0.16, 0, 0.42), (0.12, 0, 0.42)], 0.09, sides=12)
    p.tube("copper", [(0.6, 0, 0.36), (0.86, 0, 0.36), (0.94, 0, 0.26), (0.94, 0, 0.04)], 0.1, sides=12)
    p.tube("copper", [(-0.5, 0.2, 1.38), (-0.5, 0.34, 1.6), (-0.5, 0.5, 1.5), (-0.5, 0.52, 0.04)], 0.07, sides=10)
    p.dial(-0.5, -0.36, 0.95, 0.14, 0.95 if stage == 0 else 0.45)
    p.signal(-0.5, 0, 1.44, stage == 1)
    if stage == 0:
        p.turned("water", (0.2, -0.75, 0.0), ((0.5, 0.0), (0.42, 0.012)), segs=18, squash=0.7)


def generator(p, stage):
    p.plinth(1.15, 0.62)
    for x in (-0.72, 0.42):
        p.box("iron", (x, 0, 0.3), (0.16, 0.8, 0.34), bevel=0.02)
    p.cyl("boards_green", (-0.82, 0, 0.78), 0.46, 0.46, 1.36, segs=30, rot=(0, UP, 0))
    for x in (-0.8, -0.4, 0.05, 0.5):
        p.bolted_ring("brass", (x, 0, 0.78), 0.5, 0.05, bolts=12, axis="X")
    for k in range(7):
        a = 0.5 + 2.1 * k / 6
        p.beam("copper", (-0.34, -math.cos(a) * 0.49, 0.78 + math.sin(a) * 0.49), (0.0, -math.cos(a) * 0.49, 0.78 + math.sin(a) * 0.49), 0.05, 0.03)
    p.cyl("iron", (0.5, 0, 0.78), 0.14, 0.12, 0.3, segs=16, rot=(0, UP, 0))
    p.beam("iron", (0.7, -0.4, 0.78), (0.7, 0.3, 0.78), 0.08, 0.08)
    for sy in (-1, 1):
        p.beam("iron", (0.7, sy * 0.28, 0.14), (0.7, sy * 0.2, 0.86), 0.08, 0.08)
    p.cyl("iron_rust", (-0.55, 0.18, 1.18), 0.09, 0.08, 0.7, segs=14)
    p.torus_ring("brass", (-0.55, 0.18, 1.88), 0.1, 0.022, segs=16, tube_segs=6)
    p.box("boards_red", (0.1, 0, 1.32), (0.42, 0.3, 0.16), bevel=0.03)
    for x in (-0.02, 0.22):
        p.cyl("fabric_cream", (x, 0, 1.4), 0.045, 0.03, 0.14, segs=12)
    p.signal(0.1, 0, 1.4, stage == 1)
    p.dial(-0.62, -0.46, 1.02, 0.12, 0.05 if stage == 0 else 0.6)


def beacon(p, stage):
    p.turned("ashlar_dark", (0, 0, 0), ((0.42, 0), (0.42, 0.12), (0.3, 0.2), (0.24, 0.34), (0.16, 0.42)), segs=12, smooth=False)
    p.cyl("iron", (0, 0, 0.4), 0.07, 0.05, 1.9, segs=12)
    for z in (0.55, 1.3, 2.1):
        p.torus_ring("brass", (0, 0, z), 0.08, 0.022, segs=16, tube_segs=6)
    p.tube("iron", [(0, 0, 2.2), (0.06, 0, 2.5), (0.26, 0, 2.66), (0.46, 0, 2.6), (0.5, 0, 2.44)], 0.03, sides=8)
    x, z = 0.5, 1.92
    p.cyl("brass", (x, 0, z), 0.13, 0.17, 0.06, segs=8, smooth=False)
    p.cyl("lamp_glow" if stage else "glass_dark", (x, 0, z + 0.06), 0.1, 0.13, 0.32, segs=8, smooth=False)
    for k in range(8):
        a = math.pi * k / 4
        p.beam("iron", (x + math.cos(a) * 0.12, math.sin(a) * 0.12, z + 0.05), (x + math.cos(a) * 0.15, math.sin(a) * 0.15, z + 0.39), 0.016, 0.016)
    p.turned("copper", (x, 0, z + 0.38), ((0.2, 0), (0.17, 0.04), (0.08, 0.13), (0.03, 0.16)), segs=8, smooth=False)
    p.box("planks", (0, -0.08, 1.5), (0.62, 0.04, 0.2), rot=(0, 0.05, 0), bevel=0.01)
    p.tube("copper", [(-0.12, 0.05, 0.3), (-0.1, 0.05, 1.0), (-0.05, 0.05, 1.8)], 0.018, sides=6)


FALLEN = ((-1.1, -0.5, 0.2, 0.55, 0.3), (0.2, -0.95, 0.18, 0.5, 1.2), (1.15, -0.2, 0.2, 0.55, 2.1), (0.7, 0.8, 0.2, 0.6, 0.8), (-0.6, 0.85, 0.2, 0.55, 2.7), (-0.25, -0.15, 0.22, 0.6, 1.7),
          (0.5, 0.15, 0.25, 0.6, 0.2), (-0.8, 0.2, 0.5, 0.5, 1.0), (0.2, 0.5, 0.55, 0.5, 2.3), (0.15, -0.4, 0.58, 0.5, 0.6), (0.85, 0.25, 0.6, 0.45, 1.5), (-0.3, 0.2, 0.85, 0.5, 2.0),
          (0.35, 0.05, 0.95, 0.42, 0.9), (0.0, 0.3, 1.2, 0.36, 0.4))


def rubble(p, stage):
    left = (14, 9, 5, 0)[stage]
    spread = (1.0, 0.86, 0.66, 0.0)[stage]
    if left:
        p.turned("dirt", (0, 0, 0), ((1.75 * spread, 0), (1.35 * spread, 0.16), (0.8 * spread, 0.34 * spread), (0.1, 0.42 * spread)), segs=16, squash=0.86, smooth=False)
        p.stones(FALLEN[:left])
        for k in range(left * 2):
            a, r = k * 2.4, 0.5 + 1.25 * spread * ((k * 7) % 11) / 11
            p.lump(("brick_red", "ashlar_dark", "ashlar")[k % 3], (math.cos(a) * r, math.sin(a) * r * 0.86, 0.12), (0.18, 0.14, 0.12), turn=(k, k * 0.6, k * 1.3))
    beams = ((-1.3, -0.7, 0.2, 0.9, 0.5, 1.25), (1.3, -0.6, 0.15, -0.5, 0.7, 1.1), (0.1, -1.2, 0.1, 0.5, 0.9, 1.4))
    for ax, ay, az, bx, by, bz in beams[: (3, 2, 1, 0)[stage]]:
        p.beam("timber", (ax, ay, az), (bx, by, bz), 0.17, 0.15)
    if stage == 0:
        p.tube("iron_rust", [(-0.6, 0.6, 0.6), (-0.8, 0.9, 1.0), (-1.2, 1.1, 1.1), (-1.6, 1.0, 0.7)], 0.05, sides=8)
        p.box("planks_dark", (0.95, -0.75, 0.62), (0.9, 0.05, 1.3), rot=(0.9, 0.2, 0.5))
    stacked = (0, 5, 9, 14)[stage]
    for k in range(stacked):
        layer, slot = divmod(k, 5) if k < 10 else (2, k - 10)
        p.box(("ashlar", "ashlar_dark")[k % 2], (-1.05 + slot * 0.52 + 0.12 * (layer % 2), 1.75, 0.15 + 0.29 * layer), (0.49, 0.4, 0.27), rot=(0, 0, 0.03 * math.sin(k * 5)), bevel=0.03)
    if stage == 3:
        for k in range(3):
            p.beam("timber", (1.5, 1.1 - 0.22 * k, 0.1 + 0.02 * k), (1.62, -0.9 - 0.2 * k, 0.1 + 0.02 * k), 0.17, 0.15)
        for k in range(12):
            a = k * 2.4
            p.lump("ashlar_dark", (math.cos(a) * 0.9, math.sin(a) * 0.8, 0.03), (0.12, 0.1, 0.06), turn=(k, k, k))


def barricade(p, stage):
    if stage == 0:
        for k in range(5):
            p.beam("timber", (-1.5 + 0.05 * k, 0.5 - 0.24 * k, 0.09), (1.2 - 0.06 * k, 0.62 - 0.24 * k, 0.09), 0.18, 0.16)
        for x, y, yaw in ((1.7, 0.3, 0.2), (1.9, -0.35, 1.4)):
            p.sack("fabric_cream", (x, y, 0), 0.32, 0.5, yaw=yaw)
        p.crate((-1.95, 0, 0.3), (0.6, 0.6, 0.6), rot=(0, 0, 0.3))
        return
    for x in (-1.5, 0.0, 1.5):
        p.beam("timber", (x - 0.34, -0.62, 0.0), (x + 0.1, 0.42, 1.55), 0.15, 0.15)
        p.beam("timber", (x + 0.34, -0.62, 0.0), (x - 0.1, 0.42, 1.55), 0.15, 0.15)
        p.beam("timber", (x, 0.95, 0.0), (x, 0.3, 1.25), 0.14, 0.14)
        p.loop_rope("straw", (x, 0.27, 1.32), 0.17, 0.022, tilt=(0.9, 0, 0))
    rows = (0, 2, 4, 4)[stage]
    for k in range(rows):
        z = 0.32 + 0.33 * k
        y = -0.52 + 0.68 * z
        p.box(("planks", "planks_dark")[k % 2], (0.06 * (-1) ** k, y - 0.1, z), (3.9 - 0.2 * (k % 2), 0.07, 0.28), rot=(-0.6, 0.02 * (-1) ** k, 0), bevel=0.01)
        for x in (-1.5, 0.0, 1.5):
            for dx in (-0.06, 0.06):
                p.cyl("iron", (x + dx, y - 0.12, z), 0.02, 0.02, 0.04, segs=6, rot=(UP, 0, 0))
    if stage >= 2:
        for k in range(7):
            p.sack("fabric_cream", (-1.65 + 0.55 * k, -1.0, 0), 0.32, 0.5, yaw=0.3 * k, lean=(0.08 * (-1) ** k, 0))
    if stage == 3:
        for k in range(6):
            p.sack("fabric_cream", (-1.38 + 0.55 * k, -0.98, 0.4), 0.3, 0.46, yaw=0.4 * k + 1, lean=(0.1, 0.08 * (-1) ** k))
        p.box("iron", (-0.75, 0.12, 1.08), (1.25, 0.05, 0.8), rot=(-0.6, 0, 0.0), bevel=0.02)
        p.box("iron_rust", (0.85, 0.12, 1.08), (1.2, 0.05, 0.76), rot=(-0.6, 0, 0.0), bevel=0.02)
        p.cyl("timber", (1.95, 0.2, 0), 0.05, 0.04, 2.5, segs=8)
        p.cloth("fabric_red", [[(1.95 + 0.14 * k, 0.2 + 0.06 * math.sin(k * 1.3), 2.42 - 0.6 * j - 0.02 * k) for k in range(8)] for j in range(2)])


def building_site(p, stage):
    p.materials(-1.9, -0.9)
    for sx in (-1, 1):
        p.beam("timber", (sx * 1.35, -1.0, 0.0), (0, 0.2, 3.5), 0.13, 0.13)
    p.beam("timber", (0, 1.5, 0.0), (0, 0.2, 3.5), 0.13, 0.13)
    p.loop_rope("straw", (0, 0.2, 3.36), 0.16, 0.026)
    p.cyl("iron", (-0.07, 0.2, 3.1), 0.12, 0.12, 0.14, segs=16, rot=(0, UP, 0))
    load = (0.7, 1.5, 2.1, 2.7)[stage]
    p.tube("straw", [(0, 0.09, 3.1), (0, 0.09, load + 0.25)], 0.018, sides=6)
    p.tube("straw", [(0, 0.31, 3.1), (0.5, 0.9, 1.4), (0.9, 1.4, 0.06)], 0.018, sides=6)
    if stage < 3:
        p.tube("iron", [(0, 0.09, load + 0.26), (0.07, 0.09, load + 0.18), (0.02, 0.09, load + 0.1)], 0.02, sides=6)
        p.box("ashlar", (0, 0.09, load - 0.1), (0.62, 0.4, 0.36), bevel=0.03)
        for sx in (-1, 1):
            p.tube("straw", [(sx * 0.32, 0.09, load - 0.29), (sx * 0.32, 0.09, load + 0.08), (0, 0.09, load + 0.24)], 0.014, sides=5)
    p.box("ashlar_dark", (0, 0.2, 0.1), (2.5, 0.72, 0.2), bevel=0.03)
    for row in range((1, 3, 5, 7)[stage]):
        for k in range(5):
            x = -1.0 + 0.5 * k + (0.12 if row % 2 else -0.12)
            if 0.22 < x < 0.3 and stage < 3 and row > 2:
                continue
            p.box("ashlar" if (k + row) % 4 else "ashlar_dark", (x, 0.2, 0.34 + 0.28 * row), (0.48, 0.52, 0.265), bevel=0.02)
    if stage == 3:
        p.box("ashlar_dark", (0, 0.2, 2.26), (2.7, 0.68, 0.14), bevel=0.03)
        p.cloth("fabric_green", [[(-0.4 + 0.2 * k, -0.18 - 0.03 * math.sin(k), 2.2 - 0.34 * j) for k in range(5)] for j in range(3)])
    p.box("planks_dark", (1.7, -0.2, 0.62), (0.9, 0.5, 0.06), bevel=0.01)
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.beam("timber", (1.7 + sx * 0.5, -0.2 + sy * 0.28, 0), (1.7 + sx * 0.32, -0.2 + sy * 0.16, 0.6), 0.06, 0.06)
    p.box("iron", (1.62, -0.2, 0.7), (0.3, 0.09, 0.09), bevel=0.02)
    p.cyl("timber", (1.6, -0.2, 0.69), 0.02, 0.02, 0.4, segs=8, rot=(0, UP, 0.4))
    p.turned("iron", (1.95, -0.12, 0.65), ((0.09, 0), (0.12, 0.2), (0.1, 0.2)), segs=14)


def shoring(p, stage):
    lean = (0.2, 0.1, 0.0)[stage]
    for row in range(8):
        for k in range(4 if row < 6 else 3):
            z = 0.17 + 0.32 * row
            x = -0.95 + 0.6 * k + (0.14 if row % 2 else -0.1)
            p.box("ashlar" if (row * 3 + k) % 5 else "brick_red", (x, 0.45 - z * lean, z), (0.58, 0.46, 0.305), rot=(lean, 0, 0.02 * math.sin(row + k)), bevel=0.025)
    if stage < 2:
        p.cracks([((-0.5, 0.2 - 0.3 * lean, 0.3), (-0.25, 0.2 - 0.9 * lean, 0.95)), ((-0.25, 0.2 - 0.9 * lean, 0.95), (-0.45, 0.2 - 1.6 * lean, 1.6)), ((-0.25, 0.2 - 0.9 * lean, 0.95), (0.3, 0.2 - 1.3 * lean, 1.35))])
    p.box("planks_dark", (0, 0.14 - 1.6 * lean, 1.65), (2.3, 0.08, 0.3), rot=(lean, 0, 0), bevel=0.01)
    if stage == 0:
        p.beam("timber", (-1.5, -0.9, 0.08), (1.0, -1.15, 0.08), 0.17, 0.17)
        p.beam("timber", (-1.3, -1.2, 0.08), (1.3, -1.4, 0.08), 0.17, 0.17)
        p.beam("timber", (0.75, -1.5, 0.0), (0.72, -0.28, 1.5), 0.17, 0.17)
    else:
        for x in (-0.8, 0.8) if stage == 1 else (-0.8, 0.0, 0.8):
            foot, head = -1.6, 0.06 - 1.6 * lean
            p.beam("timber", (x, foot, 0.08), (x, head, 1.62), 0.17, 0.17)
            p.box("planks_dark", (x, foot, 0.05), (0.5, 0.6, 0.1), bevel=0.01)
            p.cyl("iron", (x, foot + 0.32, 0.38), 0.075, 0.075, 0.34, segs=12, rot=(0.82, 0, 0))
            p.torus_ring("brass", (x, foot + 0.52, 0.55), 0.14, 0.018, segs=18, tube_segs=6, rot=(0.82, 0, 0))
    p.stones(((-1.3, -0.2, 0.12, 0.3, 0.7), (1.35, 0.0, 0.12, 0.34, 2.0), (1.1, -0.5, 0.08, 0.2, 1.2)))


def pipe_leak(p, stage):
    for x in (-1.45, 1.45):
        p.box("ashlar_dark", (x, 0, 0.24), (0.42, 0.6, 0.48), bevel=0.03)
        p.box("iron", (x, 0, 0.74), (0.12, 0.7, 0.1), bevel=0.01)
    p.cyl("copper", (-2.0, 0, 0.74), 0.27, 0.27, 1.75, segs=26, rot=(0, UP, 0))
    p.cyl("copper", (0.25, 0, 0.74), 0.27, 0.27, 1.75, segs=26, rot=(0, UP, 0))
    for x in (-1.95, -0.95, 0.95, 1.95):
        p.bolted_ring("brass", (x, 0, 0.74), 0.35, 0.07, axis="X")
    p.cyl("iron_rust" if stage < 2 else "copper", (-0.25, 0, 0.74), 0.262, 0.262, 0.5, segs=26, rot=(0, UP, 0))
    if stage < 2:
        for k, (x, a) in enumerate(((-0.12, 0.2), (0.0, 0.75), (0.12, 1.25), (-0.05, 1.7))):
            c, s = math.cos(a), math.sin(a)
            p.solid("iron_rust", [(x - 0.09, -c * 0.26, 0.74 + s * 0.26), (x + 0.09, -c * 0.26, 0.74 + s * 0.26), (x + 0.02, -math.cos(a + 0.3) * 0.25, 0.74 + math.sin(a + 0.3) * 0.25)],
                    [(x - 0.07, -c * 0.4, 0.78 + s * 0.4), (x + 0.06, -c * 0.42, 0.76 + s * 0.42), (x + 0.02, -c * 0.44, 0.82 + s * 0.44)])
        p.ball("molten", (0, -0.16, 0.88), (0.34, 0.18, 0.26), detail=2)
        p.turned("water", (0.1, -0.7, 0), ((0.62, 0), (0.54, 0.012)), segs=20, squash=0.7)
    if stage >= 1:
        for x in ((-0.24,) if stage == 1 else (-0.24, 0.0, 0.24)):
            p.torus_ring("iron", (x, 0, 0.74), 0.29, 0.035, segs=26, tube_segs=6, rot=(0, UP, 0))
            p.box("iron", (x, -0.02, 1.06), (0.09, 0.16, 0.08), bevel=0.01)
            p.cyl("brass", (x, 0.08, 1.06), 0.022, 0.022, 0.22, segs=6, rot=(UP, 0, 0))
    if stage == 2:
        p.cyl("brass", (-0.32, 0, 0.74), 0.285, 0.285, 0.64, segs=26, rot=(0, UP, 0))
    p.tube("copper", [(1.1, 0.0, 0.98), (1.1, 0.0, 1.3)], 0.04, sides=8)
    p.dial(1.1, 0.0, 1.42, 0.13, (0.98, 0.7, 0.4)[stage])
    p.box("boards_blue", (-0.95, -0.85, 0.14), (0.5, 0.26, 0.26), rot=(0, 0, 0.3), bevel=0.02)
    p.beam("iron", (-1.15, -0.92, 0.3), (-0.75, -0.8, 0.3), 0.03, 0.03)


def winch(p, stage):
    p.plinth(0.9, 0.62)
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.beam("timber", (sx * 0.62, sy * 0.5, 0.12), (sx * 0.62, 0, 1.05), 0.14, 0.12)
        p.box("iron", (sx * 0.62, 0, 0.92), (0.16, 0.26, 0.26), bevel=0.02)
    p.beam("timber", (-0.7, 0.5, 0.2), (0.7, 0.5, 0.2), 0.12, 0.12)
    if stage == 0:
        p.tube("straw", [(0.1, 0.22, 0.9), (0.2, 0.9, 0.5), (0.5, 1.5, 0.06), (1.0, 1.7, 0.04), (1.2, 1.3, 0.04), (0.8, 1.15, 0.05)], 0.03, sides=7)
        p.coil("straw", (-0.4, 1.35, 0), 0.32, 0.03, 4)
    else:
        p.tube("straw", [(0.1, 0.22, 0.94), (0.1, 1.2, 0.5), (0.1, 1.9, 0.12)], 0.03, sides=7)
        p.tube("iron", [(0.1, 1.85, 0.0), (0.1, 1.95, 0.32), (0.1, 2.1, 0.3)], 0.045, sides=8)
    p.box("iron", (0.1, 1.95, 0.03), (0.5, 0.4, 0.06), bevel=0.01)
    p.signal(-0.62, 0, 1.08, stage == 1)


def winch_drum(p, _):
    p.cyl("planks_dark", (-0.5, 0, 0), 0.18, 0.18, 1.0, segs=22, rot=(0, UP, 0))
    for x in (-0.44, 0.44):
        p.cyl("iron", (x - 0.02, 0, 0), 0.32, 0.32, 0.04, segs=26, rot=(0, UP, 0))
    p.rope_wound(0, 0, 0, 0.21, 0.78, turns=14, thick=0.028)
    p.cyl("iron", (-0.95, 0, 0), 0.035, 0.035, 1.9, segs=10, rot=(0, UP, 0))
    for sx, side in ((-1, 1), (1, -1)):
        p.beam("iron", (sx * 0.93, 0, 0), (sx * 0.93, 0, side * 0.42), 0.06, 0.03)
        p.cyl("timber", (sx * 0.93 - (0 if sx > 0 else 0.24), 0, side * 0.42), 0.03, 0.035, 0.24, segs=10, rot=(0, UP, 0))
    p.cogwheel("brass", (0.5, 0, 0), 0.26, teeth=18, thick=0.05, axis="X")


def instrument(p, stage):
    for k in range(3):
        a = 2 * math.pi * k / 3 + UP
        p.beam("timber", (math.cos(a) * 0.62, math.sin(a) * 0.62, 0), (math.cos(a) * 0.08, math.sin(a) * 0.08, 1.05), 0.065, 0.05)
        p.cyl("brass", (math.cos(a) * 0.62, math.sin(a) * 0.62, 0), 0.02, 0.05, 0.12, segs=8)
    p.torus_ring("brass", (0, 0, 0.5), 0.33, 0.014, segs=26, tube_segs=5)
    p.cyl("brass", (0, 0, 1.02), 0.2, 0.16, 0.08, segs=22)
    p.box("planks", (0, 0.02, 1.4), (0.74, 0.3, 0.66), bevel=0.04)
    p.cyl("fabric_cream", (0, -0.13, 1.42), 0.25, 0.25, 0.02, segs=30, rot=(UP, 0, 0))
    p.torus_ring("brass", (0, -0.15, 1.42), 0.27, 0.024, segs=32, tube_segs=6, rot=(UP, 0, 0))
    for k in range(12):
        a = math.pi * k / 6
        p.beam("iron", (math.cos(a) * 0.2, -0.152, 1.42 + math.sin(a) * 0.2), (math.cos(a) * 0.235, -0.152, 1.42 + math.sin(a) * 0.235), 0.014, 0.006)
    for x, glass in ((-0.24, "sapphire_glow"), (0.24, "reactor")):
        p.cyl("brass", (x, 0.02, 1.73), 0.06, 0.06, 0.04, segs=14)
        p.cyl(glass if stage else "glass_dark", (x, 0.02, 1.77), 0.045, 0.045, 0.22, segs=14)
        p.dome("brass", (x, 0.02, 1.99), 0.05, 0.04)
    p.cyl("brass", (0, 0.02, 1.73), 0.02, 0.02, 0.32, segs=8)
    p.torus_ring("copper", (0, 0.02, 2.14), 0.11, 0.014, segs=24, tube_segs=5, rot=(UP, 0, 0))
    p.ball("lamp_glow" if stage else "neon_red", (0, 0.02, 2.14), (0.09, 0.09, 0.09), detail=2)
    p.box("iron", (0, -0.14, 1.12), (0.5, 0.05, 0.08), bevel=0.01)
    for k in range(4):
        p.cyl("brass", (-0.18 + 0.12 * k, -0.16, 1.12), 0.03, 0.026, 0.035, segs=12, rot=(UP, 0, 0))


def instrument_hand(p, _):
    p.beam("boards_red", (0, 0, -0.06), (0, 0, 0.2), 0.026, 0.01)
    p.cyl("brass", (0, 0.01, 0), 0.03, 0.03, 0.03, segs=12, rot=(UP, 0, 0))


def roots(p, stage):
    arms = ((0.0, 1.5, 0.9), (1.05, 1.3, 1.1), (2.0, 1.6, 0.8), (3.1, 1.35, 1.0), (4.1, 1.5, 0.9), (5.2, 1.4, 1.15))
    for k, (a, reach, rise) in enumerate(arms):
        c, s = math.cos(a), math.sin(a)
        if k < (6, 3, 0)[stage]:
            p.tube("bark", [(c * 0.15, s * 0.15, 0.5), (c * 0.4 - s * 0.15, s * 0.4 + c * 0.15, rise), (c * 0.85 + s * 0.1, s * 0.85 - c * 0.1, rise * 0.75), (c * reach * 0.85, s * reach * 0.85, 0.22), (c * reach, s * reach, -0.08)],
                   0.17, sides=10, taper=0.35)
            for j in range(4):
                u = 0.45 + 0.25 * j
                p.leaf("foliage", (c * u, s * u, rise * (0.95 - 0.16 * j)), (c * 0.4 - s * (-1) ** j, s * 0.4 + c * (-1) ** j, 0.6), 0.3, 0.14)
        else:
            p.tube("bark", [(c * 0.15, s * 0.15, 0.36), (c * 0.38, s * 0.38, 0.42), (c * 0.5, s * 0.5, 0.36)], 0.15, sides=10, taper=0.8)
            p.cyl("straw", (c * 0.5, s * 0.5, 0.36), 0.115, 0.115, 0.03, segs=10, rot=(0, UP + 0.3, a))
            p.tube("bark", [(c * 0.95, s * 0.95, 0.1), (c * 1.3 - s * 0.2, s * 1.3 + c * 0.2, 0.1), (c * 1.55 - s * 0.5, s * 1.55 + c * 0.5, 0.06)], 0.1, sides=8, taper=0.4)
    p.turned("bark", (0, 0, 0), ((0.62, 0), (0.42, 0.2), (0.36, 0.5), (0.4, 0.7 if stage < 2 else 0.5), (0.2, 0.92 if stage < 2 else 0.52)), segs=14, squash=0.9)
    if stage < 2:
        p.ball("fungus_glow", (0, 0, 0.86), (0.34, 0.32, 0.3), detail=2)
    else:
        p.cyl("straw", (0, 0, 0.5), 0.34, 0.34, 0.04, segs=16)
        p.beam("timber", (0.1, -0.1, 0.55), (0.5, -0.5, 1.15), 0.05, 0.04)
        p.box("iron", (0.06, -0.06, 0.6), (0.07, 0.3, 0.16), rot=(0.4, 0.3, 0.7), bevel=0.015)


def workbench(p, _):
    p.box("planks", (0, 0, 0.86), (2.1, 0.78, 0.09), bevel=0.015)
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.box("timber", (sx * 0.9, sy * 0.28, 0.41), (0.12, 0.12, 0.82), bevel=0.01)
        p.beam("timber", (sx * 0.9, -0.28, 0.24), (sx * 0.9, 0.28, 0.24), 0.08, 0.08)
    p.box("planks_dark", (0, 0, 0.27), (1.8, 0.56, 0.05))
    p.box("iron", (-0.72, -0.3, 0.98), (0.22, 0.26, 0.16), bevel=0.02)
    p.cyl("iron", (-0.72, -0.44, 0.98), 0.025, 0.025, 0.2, segs=8, rot=(UP, 0, 0))
    p.beam("iron", (-0.84, -0.62, 0.98), (-0.6, -0.62, 0.98), 0.02, 0.02)
    p.cogwheel("brass", (0.05, -0.05, 0.94), 0.17, teeth=14, thick=0.05, axis="Z")
    p.cogwheel("iron", (0.32, 0.12, 0.93), 0.11, teeth=11, thick=0.04, axis="Z")
    p.box("planks_dark", (0.75, 0.05, 1.03), (0.42, 0.28, 0.24), bevel=0.015)
    p.torus_ring("iron", (0.75, 0.05, 1.17), 0.1, 0.012, segs=16, tube_segs=5, rot=(UP, 0, 0))
    p.cyl("timber", (0.2, -0.28, 0.93), 0.018, 0.018, 0.36, segs=8, rot=(0, UP, 0.5))
    p.box("iron", (0.52, -0.12, 0.94), (0.1, 0.2, 0.07), rot=(0, 0, 0.5), bevel=0.01)
    p.box("timber", (-0.95, 0.34, 1.55), (0.08, 0.08, 1.4))
    p.box("timber", (0.95, 0.34, 1.55), (0.08, 0.08, 1.4))
    p.box("planks_dark", (0, 0.36, 1.55), (1.9, 0.04, 0.7))
    for k in range(5):
        x = -0.72 + 0.36 * k
        p.cyl("timber", (x, 0.31, 1.32), 0.016, 0.016, 0.34, segs=7)
        p.box("iron", (x, 0.31, 1.7), (0.16 - 0.02 * k, 0.05, 0.08), bevel=0.01)
    p.cloth("fabric_red", [[(-1.25 + 0.5 * k, 0.5 - 0.42 * j, 2.42 - 0.12 * j - 0.05 * math.sin(k * 1.4 + j)) for k in range(6)] for j in range(4)])
    p.hanging_lantern((0.0, -0.3, 1.95), 0.6)
    p.crate((1.5, 0.1, 0.28), (0.56, 0.56, 0.56), rot=(0, 0, 0.25))


def shelter(p, _):
    for sx in (-1, 1):
        p.cyl("timber", (sx * 1.5, 0.8, 0), 0.05, 0.045, 2.2, segs=9)
        p.cyl("timber", (sx * 1.5, -0.7, 0), 0.05, 0.045, 1.75, segs=9)
        p.tube("straw", [(sx * 1.5, -0.7, 1.7), (sx * 2.05, -1.3, 0.05)], 0.014, sides=5)
    p.cloth("fabric_cream", [[(-1.7 + 0.425 * k, 0.95 - 0.36 * j, 2.2 - 0.1 * j - 0.09 * math.sin(math.pi * k / 4) ** 2) for k in range(9)] for j in range(6)])
    for x, y, mat, yaw in ((-0.8, 0.35, "fabric_blue", 0.1), (0.7, 0.4, "fabric_green", -0.15)):
        p.box("straw", (x, y, 0.08), (0.75, 1.0, 0.16), rot=(0, 0, yaw), bevel=0.05)
        p.box(mat, (x, y - 0.1, 0.18), (0.8, 0.8, 0.05), rot=(0, 0, yaw), bevel=0.02)
    for x, y, z, w, mat, yaw in ((-1.55, -0.1, 0.2, 0.62, "planks", 0.3), (-1.5, -0.12, 0.52, 0.5, "boards_red", 0.1), (1.6, 0.1, 0.18, 0.6, "boards_blue", -0.4)):
        p.box(mat, (x, y, z), (w, 0.26, 0.36 if z < 0.4 else 0.28), rot=(0, 0, yaw), bevel=0.03)
        for side in (-0.3, 0.3):
            p.box("iron", (x + math.cos(yaw) * w * side, y + math.sin(yaw) * w * side, z), (0.04, 0.28, 0.38 if z < 0.4 else 0.3), rot=(0, 0, yaw))
    p.hanging_lantern((0.0, -0.4, 1.6), 0.7)
    p.sack("field", (1.2, -0.45, 0), 0.26, 0.5)
    p.barrel((-1.2, -0.75, 0), radius=0.24, height=0.6)


def raider_camp(p, _):
    p.crate((-0.9, 0.2, 0.36), (0.72, 0.72, 0.72), rot=(0, 0, 0.4))
    p.crate((-0.75, 0.95, 0.3), (0.6, 0.6, 0.6), rot=(0, 0, 1.1), planks="planks_dark")
    p.crate((-0.86, 0.3, 0.98), (0.5, 0.5, 0.46), rot=(0, 0, 0.8))
    p.barrel((0.0, 0.85, 0), radius=0.32, height=0.84)
    p.cyl("planks_dark", (0.55, 0.2, 0.3), 0.28, 0.28, 0.8, segs=16, rot=(0, UP, 0.7))
    for sx in (-1, 1):
        p.beam("timber", (1.6 + sx * 0.3, 0.7, 0), (1.6 - sx * 0.05, 0.7, 2.6), 0.1, 0.1)
    p.beam("timber", (0.9, 0.7, 2.2), (2.3, 0.7, 2.2), 0.09, 0.09)
    p.cloth("fabric_red", [[(1.0 + 0.24 * k, 0.66 + 0.05 * math.sin(k * 1.5 + j), 2.16 - 0.32 * j + (0.14 * (k % 2) if j == 4 else 0)) for k in range(6)] for j in range(5)])
    p.torus_ring("iron", (1.6, 0.6, 1.62), 0.26, 0.04, segs=24, tube_segs=6, rot=(UP, 0, 0))
    p.beam("iron", (1.38, 0.6, 1.4), (1.82, 0.6, 1.84), 0.05, 0.03)
    p.beam("iron", (1.38, 0.6, 1.84), (1.82, 0.6, 1.4), 0.05, 0.03)
    for k in range(9):
        a = 2 * math.pi * k / 9
        p.lump("rock_dark", (0.2 + math.cos(a) * 0.46, -0.85 + math.sin(a) * 0.46, 0.08), (0.24, 0.2, 0.2), turn=(k, k * 0.7, a))
    for k in range(4):
        a = math.pi * k / 4
        p.beam("bark_soot", (0.2 - math.cos(a) * 0.36, -0.85 - math.sin(a) * 0.36, 0.08), (0.2 + math.cos(a) * 0.3, -0.85 + math.sin(a) * 0.3, 0.2), 0.09, 0.08)
    p.ball("molten", (0.2, -0.85, 0.12), (0.42, 0.42, 0.16), detail=2)
    p.loop_rope("iron", (-1.5, -0.4, 0.06), 0.3, 0.03, segs=22)
    p.sack("field", (-1.55, 0.35, 0), 0.3, 0.55, yaw=0.5)
    p.sack("fabric_cream", (-0.2, 1.5, 0), 0.28, 0.5, yaw=1.0, lean=(0.2, 0.1))


def loot(p, _):
    p.sack("field", (0, 0, 0), 0.36, 0.72, yaw=0.3, lean=(0.12, 0.1))
    p.sack("fabric_cream", (0.55, 0.2, 0), 0.24, 0.42, yaw=1.3)
    for k in range(16):
        a, r = k * 2.4, 0.42 + 0.045 * k
        p.cyl("brass", (math.cos(a) * r, math.sin(a) * r * 0.8, 0.01), 0.045, 0.045, 0.014, segs=12, rot=(0.1 * (k % 3), 0.12 * (k % 2), 0))
    p.turned("brass", (-0.5, 0.25, 0), ((0.1, 0), (0.04, 0.05), (0.03, 0.2), (0.1, 0.28), (0.12, 0.42), (0.1, 0.42)), segs=16, lean=(0, 0.1))
    p.cogwheel("copper", (-0.3, -0.45, 0.03), 0.16, teeth=12, thick=0.05, axis="Z")


def load_tools(p, _):
    p.box("boards_red", (0, 0, 0.22), (0.78, 0.42, 0.36), bevel=0.03)
    for x in (-0.38, 0.38):
        p.box("iron", (x, 0, 0.22), (0.05, 0.45, 0.4), bevel=0.01)
        p.box("timber", (x, 0, 0.52), (0.05, 0.12, 0.34))
    p.cyl("timber", (-0.44, 0, 0.66), 0.03, 0.03, 0.88, segs=10, rot=(0, UP, 0))
    for k, (x, y, lean) in enumerate(((-0.22, 0.08, 0.3), (0.0, -0.08, -0.25), (0.2, 0.06, 0.2))):
        p.cyl("timber", (x, y, 0.3), 0.02, 0.018, 0.42, segs=8, rot=(0, lean, 0))
        p.box("iron", (x + math.sin(lean) * 0.42, y, 0.3 + math.cos(lean) * 0.42), (0.2 - 0.03 * k, 0.07, 0.08), rot=(0, lean, 0), bevel=0.012)
    p.torus_ring("iron", (0.12, -0.24, 0.24), 0.1, 0.02, segs=16, tube_segs=6, rot=(UP, 0, 0))


def load_ammo(p, _):
    for z, yaw in ((0.18, 0.0), (0.54, 0.08)):
        p.box("boards_green", (0, 0, z), (0.92, 0.46, 0.34), rot=(0, 0, yaw), bevel=0.02)
        for x in (-0.3, 0.3):
            p.box("iron", (x, 0, z), (0.05, 0.49, 0.36), rot=(0, 0, yaw))
        p.box("brass", (0, -0.24, z + 0.08), (0.12, 0.03, 0.1), bevel=0.01)
    for k in range(5):
        x = -0.3 + 0.15 * k
        p.cyl("brass", (x, -0.05, 0.72), 0.05, 0.05, 0.2, segs=14)
        p.cone("copper", (x, -0.05, 0.92), 0.05, 0.12, segs=14)


def load_parts(p, _):
    p.box("planks_dark", (0, 0, 0.09), (1.0, 0.72, 0.08), bevel=0.01)
    for y in (-0.26, 0.26):
        p.box("timber", (0, y, 0.03), (1.0, 0.1, 0.06))
    p.cogwheel("brass", (-0.2, 0.08, 0.2), 0.32, teeth=18, thick=0.12, axis="Z")
    p.cogwheel("iron", (0.28, -0.12, 0.18), 0.2, teeth=13, thick=0.1, axis="Z")
    p.tube("copper", [(-0.4, -0.26, 0.18), (0.1, -0.28, 0.2), (0.2, -0.24, 0.3), (0.2, -0.2, 0.52)], 0.055, sides=10)
    p.bolted_ring("brass", (0.2, -0.2, 0.52), 0.1, 0.04, bolts=6)
    p.cyl("iron", (0.3, 0.2, 0.13), 0.11, 0.11, 0.36, segs=18)
    p.dome("brass", (0.3, 0.2, 0.49), 0.11, 0.06)
    p.tube("straw", [(-0.5, 0.0, 0.1), (-0.3, 0.0, 0.42), (0.0, 0.02, 0.38), (0.34, 0.1, 0.58), (0.5, 0.02, 0.1)], 0.016, sides=6)


def load_coil(p, _):
    for z in (0.03, 0.5):
        p.cyl("planks", (0, 0, z), 0.42, 0.42, 0.05, segs=24)
        p.torus_ring("iron", (0, 0, z + 0.025), 0.42, 0.018, segs=26, tube_segs=5)
    p.cyl("timber", (0, 0, 0.05), 0.12, 0.12, 0.62, segs=14)
    for k in range(9):
        p.torus_ring("brass", (0, 0, 0.1 + 0.047 * k), 0.3 + 0.012 * (k % 2), 0.028, segs=26, tube_segs=6)
    p.tube("brass", [(0.3, 0.05, 0.4), (0.5, -0.1, 0.3), (0.62, -0.25, 0.1), (0.5, -0.4, 0.03)], 0.024, sides=7)


def load_keg(p, _):
    p.stave_barrel((0, 0, 0), 0.3, 0.72, hoop="brass")
    p.box("boards_red", (0, -0.3, 0.36), (0.26, 0.03, 0.22), bevel=0.01)
    p.tube("straw", [(0.05, 0, 0.7), (0.07, 0.02, 0.84), (0.16, 0.0, 0.92), (0.24, -0.04, 0.86)], 0.014, sides=6)


def load_sacks(p, _):
    p.sack("fabric_cream", (-0.26, 0.05, 0), 0.3, 0.62, yaw=0.2, lean=(0.05, 0.06))
    p.sack("field", (0.3, 0.1, 0), 0.29, 0.58, yaw=1.1, lean=(0.03, -0.1))
    p.sack("fabric_cream", (0.05, -0.32, 0), 0.27, 0.5, yaw=2.0, lean=(0.16, 0))
    p.lump("straw", (0.36, -0.38, 0.02), (0.3, 0.24, 0.08))


def load_milk(p, _):
    for x, y, h in ((-0.22, 0.05, 0.72), (0.24, 0.1, 0.72), (0.05, -0.3, 0.62)):
        p.turned("rail", (x, y, 0), ((0.17, 0), (0.19, 0.03), (0.19, h * 0.6), (0.11, h * 0.8), (0.11, h * 0.9), (0.14, h * 0.92), (0.14, h), (0.05, h * 1.05)), segs=20)
        p.torus_ring("brass", (x, y, h * 0.6), 0.19, 0.014, segs=22, tube_segs=5)
        for sx in (-1, 1):
            p.tube("iron", [(x + sx * 0.12, y, h * 0.82), (x + sx * 0.22, y, h * 0.8), (x + sx * 0.23, y, h * 0.62), (x + sx * 0.18, y, h * 0.58)], 0.016, sides=6)


def load_ingots(p, _):
    p.box("planks_dark", (0, 0, 0.05), (0.9, 0.66, 0.08), bevel=0.01)
    for layer, count in ((0, 4), (1, 3), (2, 2)):
        for k in range(count):
            x = (k - (count - 1) / 2) * 0.21
            z = 0.09 + 0.13 * layer
            p.solid("rail" if (k + layer) % 3 else "copper", [(x - 0.1, -0.28, z), (x + 0.1, -0.28, z), (x + 0.1, 0.28, z), (x - 0.1, 0.28, z)], [(x - 0.07, -0.24, z + 0.125), (x + 0.07, -0.24, z + 0.125), (x + 0.07, 0.24, z + 0.125), (x - 0.07, 0.24, z + 0.125)])


def load_cloth(p, _):
    for k, (y, z, mat) in enumerate(((-0.2, 0.17, "fabric_cream"), (0.18, 0.17, "fabric_blue"), (0.0, 0.46, "fabric_cream"))):
        p.cyl(mat, (-0.55, y, z), 0.17, 0.17, 1.1, segs=20, rot=(0, UP, 0))
        p.cyl("timber", (-0.66, y, z), 0.045, 0.045, 1.32, segs=10, rot=(0, UP, 0))
        for x in (-0.3, 0.3):
            p.torus_ring("straw", (x, y, z), 0.175, 0.016, segs=20, tube_segs=5, rot=(0, UP, 0))


def load_case(p, _):
    p.box("planks", (0, 0, 0.24), (0.7, 0.46, 0.44), bevel=0.03)
    for x in (-0.32, 0.32):
        for z in (0.05, 0.43):
            for y in (-0.21, 0.21):
                p.box("brass", (x, y, z), (0.09, 0.09, 0.08), bevel=0.012)
    p.box("fabric_blue", (0, 0, 0.475), (0.56, 0.34, 0.04), bevel=0.01)
    p.ball("sapphire_glow", (0.12, 0, 0.56), (0.17, 0.17, 0.17))
    p.torus_ring("brass", (0.12, 0, 0.56), 0.105, 0.016, segs=22, tube_segs=6)
    p.cyl("fabric_cream", (-0.2, -0.14, 0.52), 0.035, 0.035, 0.3, segs=12, rot=(-UP, 0, 0.2))
    p.box("brass", (0, -0.24, 0.32), (0.12, 0.03, 0.12), bevel=0.01)


def load_plough(p, _):
    p.tube("timber", [(-0.95, 0, 0.72), (-0.4, 0, 0.5), (0.3, 0, 0.42), (0.9, 0, 0.5)], 0.055, sides=9)
    p.tube("timber", [(-1.0, 0.3, 0.86), (-0.6, 0.18, 0.62), (0.0, 0.02, 0.42)], 0.04, sides=8)
    p.tube("timber", [(-1.0, -0.3, 0.86), (-0.6, -0.18, 0.62), (0.0, -0.02, 0.42)], 0.04, sides=8)
    p.solid("rail", [(-0.1, -0.02, 0.05), (0.42, -0.02, 0.0), (0.1, 0.02, 0.42), (-0.2, 0.02, 0.38)], [(-0.2, -0.24, 0.08), (0.44, 0.0, 0.0), (0.12, 0.05, 0.42), (-0.3, -0.12, 0.4)])
    p.beam("iron", (0.3, 0, 0.44), (0.42, 0, 0.02), 0.05, 0.03)
    p.cart_wheel((0.82, 0.0, 0.2), 0.2, spokes=6, width=0.05)
    p.beam("iron", (0.82, 0, 0.2), (0.82, 0, 0.5), 0.04, 0.03)


def cart_axle(p, _):
    p.beam("iron", (0, -0.92, 0), (0, 0.92, 0), 0.08, 0.08)
    for sy in (-1, 1):
        p.cart_wheel((0, sy * 0.86, 0), 0.47, spokes=10, width=0.1)
        p.cyl("brass", (0, sy * 0.9 + 0.05, 0), 0.07, 0.07, 0.1, segs=12, rot=(UP, 0, 0))


def cart(p):
    for sy in (-1, 1):
        p.box("timber", (0, sy * 0.52, 0.66), (2.9, 0.12, 0.14), bevel=0.01)
        for x in (-1.4, -0.7, 0.0, 0.7, 1.4):
            p.box("timber", (x, sy * 0.72, 0.98), (0.08, 0.08, 0.5), bevel=0.01)
        for z in (0.92, 1.12):
            p.box("planks", (0, sy * 0.76, z), (3.0, 0.045, 0.16), bevel=0.01)
    for x in (-0.95, 0.95):
        for sy in (-1, 1):
            p.box("iron", (x, sy * 0.6, 0.55), (0.14, 0.1, 0.22), bevel=0.015)
    p.box("planks_dark", (0, 0, 0.77), (3.0, 1.5, 0.08), bevel=0.01)
    for sy in (-1, 1):
        p.beam("timber", (1.45, sy * 0.4, 0.66), (2.5, sy * 0.12, 0.8), 0.09, 0.09)
    p.cyl("timber", (2.5, 0.42, 0.8), 0.04, 0.04, 0.84, segs=9, rot=(UP, 0, 0))
    p.cyl("iron", (-1.5, 0.62, 0.9), 0.02, 0.02, 0.75, segs=7)
    p.hanging_lantern((-1.62, 0.62, 1.5), 0.55)
    p.beam("iron", (-1.5, 0.62, 1.64), (-1.64, 0.62, 1.64), 0.025, 0.025)


def cart_goods(p):
    p.crate((-0.9, 0.2, 1.16), (0.7, 0.7, 0.7), rot=(0, 0, 0.1))
    p.crate((-0.8, -0.3, 1.02), (0.5, 0.44, 0.42), planks="planks_dark")
    p.barrel((0.05, 0.3, 0.81), radius=0.3, height=0.8)
    p.barrel((0.1, -0.36, 0.81), radius=0.27, height=0.72)
    p.sack("fabric_cream", (0.85, 0.2, 0.81), 0.32, 0.64)
    p.sack("field", (0.95, -0.35, 0.81), 0.28, 0.56, yaw=1.2)
    p.tube("straw", [(-1.3, -0.76, 1.2), (-0.8, -0.3, 1.5), (-0.6, 0.3, 1.6), (0.1, 0.76, 1.2)], 0.02, sides=6)


def cart_medicine(p):
    for x in (-0.9, 0.0, 0.9):
        p.box("fabric_cream", (x, 0.28, 1.08), (0.76, 0.6, 0.54), bevel=0.03)
        p.box("boards_red", (x, -0.03, 1.1), (0.28, 0.03, 0.09))
        p.box("boards_red", (x, -0.03, 1.1), (0.09, 0.03, 0.28))
    for k in range(8):
        x = -1.15 + 0.33 * k
        p.cyl("glass_teal" if k % 2 else "sapphire_glow", (x, -0.4, 0.82), 0.08, 0.08, 0.3, segs=14)
        p.cyl("brass", (x, -0.4, 1.12), 0.045, 0.045, 0.07, segs=12)
    p.cloth("fabric_cream", [[(-1.4 + 0.4 * k, 0.6 - 0.3 * j, 1.42 + 0.06 * math.sin(k * 1.2 + j) - (0.05 * j * j)) for k in range(8)] for j in range(4)])


def cart_metal(p):
    for k in range(6):
        p.box("iron_rust" if k % 3 == 1 else "rail", (0.03 * (k % 2), 0.02 * k - 0.05, 0.85 + 0.055 * k), (2.6, 1.2, 0.035), rot=(0, 0, 0.03 * math.sin(k * 2)), bevel=0.008)
    for x in (-0.7, 0.7):
        p.tube("straw", [(x, -0.76, 1.0), (x, -0.6, 1.2), (x, 0.0, 1.2), (x, 0.66, 1.2), (x, 0.76, 1.0)], 0.02, sides=6)
    for k in range(3):
        p.cyl("copper", (-1.1, -0.35 + 0.3 * k, 1.3), 0.11, 0.11, 2.2, segs=16, rot=(0, UP, 0))


def cart_reactor(p):
    p.cyl("iron", (-1.1, 0, 1.36), 0.5, 0.5, 2.2, segs=32, rot=(0, UP, 0))
    for x in (-1.05, -0.35, 0.35, 1.05):
        p.bolted_ring("brass", (x, 0, 1.36), 0.55, 0.08, bolts=14, axis="X")
    for k in range(5):
        a = 0.3 + 2.5 * k / 4
        p.beam("reactor", (-0.2, -math.cos(a) * 0.5, 1.36 + math.sin(a) * 0.5), (0.2, -math.cos(a) * 0.5, 1.36 + math.sin(a) * 0.5), 0.09, 0.05)
    for x in (-0.75, 0.75):
        p.box("timber", (x, 0, 0.9), (0.2, 1.3, 0.2), bevel=0.02)
    p.dial(0.7, -0.5, 1.5, 0.12, 0.6)


def cart_crystal(p):
    p.box("straw", (0, 0, 0.92), (2.7, 1.3, 0.24), bevel=0.06)
    for x, y, h, r, tilt, yaw in ((-0.9, 0.1, 0.9, 0.2, 0.15, 0.2), (-0.45, -0.25, 0.65, 0.15, -0.3, 1.0), (0.0, 0.15, 1.1, 0.23, 0.05, 0.5), (0.45, -0.2, 0.7, 0.16, 0.35, 2.0), (0.9, 0.15, 0.85, 0.19, -0.12, 0.9), (-0.2, -0.4, 0.4, 0.1, 0.5, 0.0)):
        p.turned("cavern_sapphire", (x, y, 0.95), ((r * 0.7, 0), (r, h * 0.2), (r * 0.9, h * 0.72), (0.02, h)), segs=6, lean=(tilt, tilt * 0.6), yaw=yaw, smooth=False)
    for y in (-0.7, 0.7):
        p.box("fabric_blue", (0, y, 1.14), (2.8, 0.05, 0.16), bevel=0.02)


def cart_timber(p):
    for layer, count in ((0, 5), (1, 4), (2, 3)):
        for k in range(count):
            y = (k - (count - 1) / 2) * 0.27
            p.cyl("bark", (-1.6, y, 0.95 + 0.235 * layer), 0.135, 0.125, 3.2, segs=14, rot=(0, UP, 0))
            for x in (-1.62, 1.6):
                p.cyl("straw", (x, y, 0.95 + 0.235 * layer), 0.11, 0.11, 0.025, segs=14, rot=(0, UP, 0))
    for x in (-0.8, 0.8):
        p.tube("iron", [(x, -0.76, 0.95), (x, -0.5, 1.36), (x, 0, 1.58), (x, 0.5, 1.36), (x, 0.76, 0.95)], 0.025, sides=6)


def cart_stone(p):
    for layer, (nx, ny) in enumerate(((4, 2), (3, 2), (2, 1))):
        for i in range(nx):
            for j in range(ny):
                p.box("ashlar" if (i + j + layer) % 3 else "ashlar_dark", ((i - (nx - 1) / 2) * 0.68, (j - (ny - 1) / 2) * 0.6, 0.98 + 0.33 * layer), (0.64, 0.55, 0.31), rot=(0, 0, 0.03 * math.sin(i * 3 + j)), bevel=0.03)


def cart_harvest(p):
    p.box("straw", (0, 0, 1.0), (2.8, 1.4, 0.4), bevel=0.1)
    for k in range(7):
        p.turned("straw", (-1.1 + 0.37 * k, 0.32 * (-1) ** k, 1.12), ((0.12, 0), (0.09, 0.3), (0.2, 0.62), (0.05, 0.7)), segs=10, lean=(0.15 * (-1) ** k, 0.1))
    for k in range(9):
        p.ball("foliage_autumn" if k % 3 else "boards_green", (-1.0 + 0.25 * k, -0.42 + 0.2 * (k % 3), 1.24), (0.32, 0.32, 0.26), detail=2)


def cart_core(p):
    p.box("timber", (-0.7, 0, 0.92), (0.24, 1.3, 0.24), bevel=0.02)
    p.box("timber", (0.7, 0, 0.92), (0.24, 1.3, 0.24), bevel=0.02)
    p.cyl("rock_dark", (-1.5, 0, 1.36), 0.4, 0.4, 2.4, segs=26, rot=(0, UP, 0))
    for x, mat in ((-1.0, "copper"), (-0.45, "cavern_sapphire"), (0.2, "brass")):
        p.cyl(mat, (x, 0, 1.36), 0.408, 0.408, 0.14, segs=26, rot=(0, UP, 0))
    p.cyl("iron", (0.9, 0, 1.36), 0.42, 0.1, 0.55, segs=18, rot=(0, UP, 0))
    for k in range(6):
        a = math.pi * k / 3
        p.beam("rail", (0.92, math.cos(a) * 0.42, 1.36 + math.sin(a) * 0.42), (1.42, math.cos(a + 0.5) * 0.12, 1.36 + math.sin(a + 0.5) * 0.12), 0.06, 0.05)


def kettle(p, stage):
    for k in range(9):
        a = 2 * math.pi * k / 9
        p.lump("rock_dark", (math.cos(a) * 0.72, math.sin(a) * 0.72, 0.1), (0.3, 0.26, 0.24), turn=(k, k * 0.7, a))
    for k in range(5):
        a = math.pi * k / 5
        p.beam("bark_soot", (-math.cos(a) * 0.55, -math.sin(a) * 0.55, 0.06), (math.cos(a) * 0.5, math.sin(a) * 0.5, 0.2), 0.11, 0.1)
    p.ball("molten", (0, 0, 0.14), (0.8, 0.8, 0.22), detail=2)
    for k in range(3):
        a = 2 * math.pi * k / 3 + 0.5
        p.beam("iron", (math.cos(a) * 0.95, math.sin(a) * 0.95, 0), (math.cos(a) * 0.05, math.sin(a) * 0.05, 2.5), 0.07, 0.07)
    p.tube("iron", [(0, 0, 2.45), (0, 0, 1.55)], 0.022, sides=6)
    p.turned("iron", (0, 0, 0.42), ((0.18, 0), (0.42, 0.08), (0.56, 0.3), (0.54, 0.56), (0.6, 0.62), (0.6, 0.68), (0.52, 0.68)), segs=28)
    p.cyl("reactor" if stage else "field", (0, 0, 1.04), 0.51, 0.51, 0.03, segs=26)
    p.tube("iron", [(-0.58, 0, 1.02), (-0.42, 0, 1.36), (0, 0, 1.56), (0.42, 0, 1.36), (0.58, 0, 1.02)], 0.024, sides=7)
    p.box("planks", (1.25, -0.3, 0.62), (0.7, 0.5, 0.06), bevel=0.01)
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.box("timber", (1.25 + sx * 0.28, -0.3 + sy * 0.18, 0.3), (0.06, 0.06, 0.6))
    for x, y, mat in ((1.08, -0.35, "glass_teal"), (1.26, -0.22, "sapphire_glow"), (1.42, -0.38, "fungus_glow")):
        p.cyl(mat, (x, y, 0.65), 0.06, 0.06, 0.18, segs=12)
        p.cyl("brass", (x, y, 0.83), 0.035, 0.035, 0.05, segs=10)


def kettle_ladle(p, _):
    p.tube("timber", [(0.24, 0, -0.35), (0.32, 0, 0.3), (0.42, 0, 0.95)], 0.03, sides=8)
    p.turned("timber", (0.23, 0, -0.42), ((0.05, 0), (0.12, 0.05), (0.13, 0.12)), segs=12)


def drop_off(p, _):
    for k in range(7):
        p.box("planks" if k % 3 else "planks_dark", (-1.2 + 0.4 * k, 0, 0.16), (0.38, 2.2, 0.06), bevel=0.01)
    for y in (-0.95, 0, 0.95):
        p.box("timber", (0, y, 0.07), (2.8, 0.14, 0.13))
    for sx in (-1, 1):
        p.cyl("timber", (sx * 1.4, 1.1, 0), 0.05, 0.045, 2.3, segs=9)
        p.hanging_lantern((sx * 1.4, 0.88, 1.8), 0.6)
        p.beam("iron", (sx * 1.4, 1.1, 1.96), (sx * 1.4, 0.86, 1.96), 0.03, 0.03)
    p.cloth("fabric_blue", [[(-1.36 + 0.34 * k, 1.1, 2.24 - 0.26 * j - 0.18 * math.sin(math.pi * k / 8)) for k in range(9)] for j in range(3)])
    p.box("planks", (1.75, 0.2, 0.9), (0.6, 0.05, 0.42), rot=(-0.3, 0, 0.3), bevel=0.01)
    p.box("fabric_cream", (1.74, 0.16, 0.91), (0.48, 0.02, 0.32), rot=(-0.3, 0, 0.3))
    p.beam("timber", (1.76, 0.24, 0), (1.76, 0.24, 0.9), 0.07, 0.07)


STAGES = {
    "valve": (valve, 2), "switch": (switch, 2), "pump": (pump, 2), "generator": (generator, 2), "beacon": (beacon, 2), "rubble": (rubble, 4), "barricade": (barricade, 4),
    "building_site": (building_site, 4), "shoring": (shoring, 3), "pipe_leak": (pipe_leak, 3), "winch": (winch, 2), "instrument": (instrument, 2), "roots": (roots, 3), "kettle": (kettle, 2),
}
SINGLE = {f.__name__: f for f in (cart_axle, valve_wheel, switch_lever, flywheel, winch_drum, instrument_hand, kettle_ladle, workbench, shelter, raider_camp, loot, load_tools, load_ammo, load_parts, load_coil,
                                  load_keg, load_sacks, load_milk, load_ingots, load_cloth, load_case, load_plough, drop_off)}
CARTS = {f.__name__: f for f in (cart_goods, cart_medicine, cart_metal, cart_reactor, cart_crystal, cart_timber, cart_stone, cart_harvest, cart_core)}


def main():
    wanted = sys.argv[1:] or [*STAGES, *SINGLE, *CARTS]
    for name in wanted:
        if name in STAGES:
            shape, count = STAGES[name]
            for stage in range(count):
                piece = Prop(f"{name}_{stage}")
                shape(piece, stage)
                piece.save()
            continue
        piece = Prop(name)
        if name in CARTS:
            cart(piece)
            CARTS[name](piece)
        else:
            SINGLE[name](piece, 0)
        piece.save()


main()
