"""Shared shapes for the destructible buildings of the world events (fixed models, no seeds).

Every building is authored six times: intact, damaged, heavy, destroyed, scaffold (cleared, scaffolding up) and frame
(rising again behind the scaffolding). Run a district with Blender's Python module:
python -I tools/blender/structures/<district>.py [building ...]
Blender coordinates: metres, Z up, the front looks towards -Y (the engine's +Z). Writes
assets/models/structures/<building>_<variant>.glb; MM_PREVIEW=<dir> adds a render per variant.
"""

import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "city"))

import bpy  # noqa: E402
import city_kit  # noqa: E402
from mathutils import Euler, Vector  # noqa: E402

VARIANTS = ("intact", "damaged", "heavy", "destroyed", "scaffold", "frame")
WEAR = {"intact": 0, "damaged": 1, "heavy": 2, "destroyed": 3, "scaffold": 3, "frame": 1}
OUT_DIR = os.path.join(city_kit.ROOT, "assets", "models", "structures")
MAX_TRIANGLES = 4400


class Sector(city_kit.Piece):
    def __init__(self, building, variant):
        super().__init__(f"{building}_{variant}")
        self.variant = variant
        self.wear = WEAR[variant]
        self.building_site = variant in ("scaffold", "frame")

    def rubble(self, stones, mat="ashlar", dust="ashlar_dark"):
        """Fallen blocks: (x, y, size, turn)."""
        for k, (x, y, size, turn) in enumerate(stones):
            self.box(mat if k % 3 else dust, (x, y, size * 0.32), (size * 1.25, size * 0.85, size * 0.72), rot=(0.18 * math.sin(turn * 3), 0.22 * math.cos(turn * 2), turn), bevel=0.05)

    def planks(self, boards, mat="timber"):
        """Broken boards: (x, y, length, turn, lift)."""
        for x, y, length, turn, lift in boards:
            self.box(mat, (x, y, 0.1 + lift * 0.5), (length, 0.2, 0.07), rot=(0.1, lift * 0.35, turn))

    def cracks(self, lines, mat="iron"):
        for a, b in lines:
            self.beam(mat, a, b, 0.05, 0.05)

    def scaffolding(self, half_x, half_y, height, bays=2):
        """Timber poles with two work floors around a footprint."""
        for sx in (-1, 1):
            for sy in (-1, 1):
                self.cyl("timber", (sx * half_x, sy * half_y, 0), 0.09, 0.08, height, segs=7)
        for k in range(1, bays):
            x = -half_x + 2 * half_x * k / bays
            for sy in (-1, 1):
                self.cyl("timber", (x, sy * half_y, 0), 0.08, 0.07, height, segs=7)
        for level in (0.46, 0.9):
            z = height * level
            for sy in (-1, 1):
                self.beam("timber", (-half_x - 0.3, sy * half_y, z), (half_x + 0.3, sy * half_y, z), 0.12, 0.12)
                self.box("planks_dark", (0, sy * (half_y - 0.28), z + 0.1), (2 * half_x + 0.5, 0.56, 0.07))
            for sx in (-1, 1):
                self.beam("timber", (sx * half_x, -half_y - 0.3, z), (sx * half_x, half_y + 0.3, z), 0.12, 0.12)
        self.beam("timber", (-half_x, -half_y, 0.2), (half_x, -half_y, height * 0.9), 0.08, 0.08)
        self.beam("timber", (half_x, half_y, 0.2), (-half_x, half_y, height * 0.9), 0.08, 0.08)
        self.lamp(half_x + 0.35, -half_y - 0.35, 0, 1.7)

    def materials(self, x, y):
        """Building supplies beside the site."""
        for k in range(3):
            self.box("planks", (x, y, 0.1 + 0.13 * k), (2.0, 0.6 - 0.1 * k, 0.1), rot=(0, 0, 0.12 * k))
        self.box("ashlar", (x + 0.2, y + 0.9, 0.22), (0.8, 0.5, 0.44), rot=(0, 0, 0.3), bevel=0.04)
        self.box("ashlar", (x - 0.7, y + 0.95, 0.22), (0.7, 0.5, 0.44), rot=(0, 0, -0.2), bevel=0.04)

    def pipe(self, mat, points, radius, segs=8):
        """Pipe through the points with a flange at every bend."""
        for a, b in zip(points[:-1], points[1:]):
            d = Vector(b) - Vector(a)
            turn = d.to_track_quat("Z", "Y").to_euler("XYZ")
            self.cyl(mat, a, radius, radius, d.length, segs=segs, rot=tuple(turn))
            self.torus_ring("brass", a, radius * 1.15, radius * 0.22, segs=segs, tube_segs=4, rot=tuple(turn))

    def wheel(self, center, radius, rot=(0.0, 0.0, 0.0), mat="brass"):
        """Hand wheel of a valve."""
        self.torus_ring(mat, center, radius, radius * 0.12, segs=18, tube_segs=5, rot=rot)
        axis = Euler(rot, "XYZ").to_matrix()
        for k in range(3):
            a = k * math.pi / 3
            d = axis @ Vector((math.cos(a) * radius, math.sin(a) * radius, 0))
            c = Vector(center)
            self.beam(mat, tuple(c - d), tuple(c + d), radius * 0.14, radius * 0.14)

    def gable_roof(self, mat, center, half_x, half_y, rise, over=0.35, thick=0.14):
        """Two roof slabs with the ridge along X; center z is the eaves height."""
        x, y, z = center
        drop = over * rise / half_y
        for side in (-1, 1):
            self.quad_block(mat, [(x - half_x - over, y + side * (half_y + over), z - drop), (x + half_x + over, y + side * (half_y + over), z - drop),
                                  (x + half_x + over, y, z + rise), (x - half_x - over, y, z + rise)][:: side], thick)

    def save(self):
        city_kit.hero.OUT_DIR = OUT_DIR
        self.export(f"{self.name}.glb")
        count = sum(len(o.data.polygons) for o in bpy.context.scene.objects if o.type == "MESH")
        print(f"{self.name}: {count} Dreiecke")
        assert count <= MAX_TRIANGLES, f"{self.name}: {count} > {MAX_TRIANGLES} Dreiecke"
        if os.environ.get("MM_PREVIEW"):
            city_kit._preview(self.name, os.environ["MM_PREVIEW"])


def props(pieces):
    """Single models without states: devices, boss components."""
    wanted = [a for a in sys.argv[1:] if a in pieces] or list(pieces)
    for name in wanted:
        piece = Sector(name, "intact")
        piece.name = name
        pieces[name](piece)
        piece.save()


def build(buildings):
    wanted = [a for a in sys.argv[1:] if a in buildings] or list(buildings)
    for name in wanted:
        for variant in VARIANTS:
            piece = Sector(name, variant)
            buildings[name](piece)
            piece.save()
