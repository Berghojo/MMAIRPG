"""Shared shapes for the hand-modelled city pieces in this folder (one script per piece, a fixed model, no seeds).

Run a piece with Blender's Python module: python -I tools/blender/city/<piece>.py
Blender coordinates: metres, Z up, the front of a piece looks towards -Y (the engine's +Z). Writes
assets/models/env/kit/any/prop_<piece>.glb and assets/models/city/<piece>.blend; MM_PREVIEW=<dir> adds a render.
"""

import math
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(ROOT, "tools")]

import blender_hero_assets as hero  # noqa: E402
import bpy  # noqa: E402
from mathutils import Vector  # noqa: E402

from fine_shapes import FineBuilder  # noqa: E402

BLEND_DIR = os.path.join(ROOT, "assets", "models", "city")
DARK = (0.0, 0.0, 0.0)
WINDOW_ARC = 12
WINDOW_BAR = 0.075
NARROWEST_MULLIONED, CROSS_BAR_EVERY = 0.9, 1.1


def _matte(color, tex, rough=0.8, metal=0.0, double_sided=False):
    return (color, metal, rough, DARK, 0.0, tex, double_sided)


def _glow(color, light, strength):
    return (color, 0.0, 0.22, light, strength, None, True)


hero.MAT_SPECS.update({
    "brick": _matte((0.50, 0.26, 0.19), "brick"),
    "brick_red": _matte((0.54, 0.27, 0.20), "brick_red"),
    "plaster_ochre": _matte((0.74, 0.55, 0.32), "plaster_ochre"),
    "plaster_grey": _matte((0.52, 0.52, 0.50), "plaster_grey"),
    "planks": _matte((0.50, 0.36, 0.22), "planks"),
    "boards_green": _matte((0.22, 0.36, 0.29), "boards_green", 0.8),
    "boards_blue": _matte((0.24, 0.34, 0.45), "boards_blue", 0.8),
    "boards_red": _matte((0.51, 0.21, 0.17), "boards_red", 0.8),
    "roof_tile": _matte((0.50, 0.22, 0.15), "roof_tile"),
    "flagstone": _matte((0.54, 0.52, 0.48), "flagstone", 0.82),
    "ballast": _matte((0.36, 0.34, 0.32), "ballast", 0.94),
    "rail": _matte((0.46, 0.47, 0.50), "rail", 0.34, 0.85),
    "rock": _matte((0.46, 0.44, 0.40), "rock"),
    "dirt": _matte((0.30, 0.24, 0.18), "dirt", 0.95),
    "bark": _matte((0.32, 0.24, 0.18), "bark", 0.92),
    "bark_birch": _matte((0.76, 0.72, 0.66), "bark_birch", 0.85),
    "bark_soot": _matte((0.22, 0.20, 0.20), "bark_soot", 0.92),
    "straw": _matte((0.80, 0.63, 0.30), "field", 0.95),
    "field": _matte((0.66, 0.54, 0.30), "field", 0.92),
    "water": _matte((0.18, 0.44, 0.56), "water", 0.14),
    "fabric_blue": _matte((0.16, 0.24, 0.43), "fabric_blue", 0.85, 0.0, True),
    "fabric_green": _matte((0.16, 0.34, 0.22), "fabric_green", 0.85, 0.0, True),
    "foliage": _matte((0.24, 0.36, 0.16), "foliage_lush", 0.9, double_sided=True),
    "foliage_autumn": _matte((0.72, 0.36, 0.14), "foliage_autumn", 0.88),
    "foliage_blossom": _matte((0.68, 0.36, 0.44), "foliage_blossom", 0.88),
    "foliage_soot": _matte((0.24, 0.28, 0.22), "foliage_soot", 0.92, double_sided=True),
    "foliage_pine": _matte((0.16, 0.30, 0.18), "foliage_pine", 0.90, double_sided=True),
    "fungus_cap": _matte((0.16, 0.48, 0.50), "fungus_cap", 0.72),
    "fungus_glow": _glow((0.28, 0.92, 0.84), (0.24, 0.90, 0.82), 1.6),
    "glass_teal": _matte((0.24, 0.54, 0.54), "glass_teal", 0.18, 0.15, True),
    "glass_dark": _matte((0.12, 0.16, 0.20), "glass_dark", 0.15, 0.20),
    "glass_lit": _glow((0.96, 0.84, 0.58), (0.98, 0.80, 0.45), 1.5),
    "neon_red": _glow((1.0, 0.16, 0.22), (1.0, 0.12, 0.2), 2.6),
    "neon_teal": _glow((0.2, 0.9, 0.85), (0.2, 0.9, 0.85), 1.8),
    "molten": _glow((1.0, 0.45, 0.1), (1.0, 0.42, 0.08), 2.0),
    "cavern_lava": _glow((1.0, 0.36, 0.05), (1.0, 0.34, 0.05), 0.55),
    "cavern_molten": _glow((1.0, 0.45, 0.1), (1.0, 0.4, 0.08), 0.4),
    "cavern_sapphire": _glow((0.24, 0.56, 0.96), (0.26, 0.62, 1.0), 0.35),
    "lightning": _glow((0.7, 0.88, 1.0), (0.6, 0.82, 1.0), 3.0),
})


class Piece(FineBuilder):
    def steps(self, mat, center, size, count, rise=0.3, tread=0.45):
        """Stepped plinth rising to center z; size is the top step."""
        x, y, z = center
        for k in range(count):
            grow = 2 * tread * k
            top = z - rise * k
            self.box(mat, (x, y, top - rise / 2), (size[0] + grow, size[1] + grow, rise))

    def window(self, x, y, z, width, height, yaw, glass="amber_window", frame="brass", pointed=False):
        """Arched window standing on z, looking outward along yaw (0 = -Y)."""
        out = Vector((math.sin(yaw), -math.cos(yaw), 0.0))
        side = Vector((math.cos(yaw), math.sin(yaw), 0.0))
        at = Vector((x, y, z))
        body = height - width * 0.5
        rise = width * (0.85 if pointed else 0.5)
        arc = []
        for k in range(WINDOW_ARC + 1):
            u = k / WINDOW_ARC
            lift = (1.0 - abs(2.0 * u - 1.0)) ** 0.72 if pointed else math.sin(math.pi * u)
            arc.append(at + side * (0.5 - u) * width + Vector((0, 0, body + rise * lift)))
        pane = [at - side * width / 2, at + side * width / 2] + arc
        bm = self._bm(glass)
        bm.faces.new([bm.verts.new(q + out * 0.08) for q in pane])
        for q0, q1 in zip(arc[:-1], arc[1:]):
            self.beam(frame, tuple(q0 + out * 0.12), tuple(q1 + out * 0.12), 0.26, 0.24)
        for sgn in (-1, 1):
            foot = at + side * sgn * (width / 2 + 0.1) + out * 0.10
            self.box(frame, tuple(foot + Vector((0, 0, body / 2))), (0.22, 0.28, body), rot=(0, 0, yaw))
        self.box(frame, tuple(at + out * 0.2 + Vector((0, 0, -0.12))), (width + 0.7, 0.5, 0.24), rot=(0, 0, yaw))
        if width >= NARROWEST_MULLIONED and body > width * 0.5:
            self.window_bars(frame, at, side, out, yaw, width, body, rise)

    def window_bars(self, frame, at, side, out, yaw, width, body, rise):
        """Glazing bars, a keystone over the arch and two brackets under the sill."""
        up = Vector((0, 0, 1))
        front = out * 0.12
        self.box(frame, tuple(at + front + up * (body + rise) / 2), (WINDOW_BAR, WINDOW_BAR, body + rise), rot=(0, 0, yaw))
        rows = max(1, round(body / CROSS_BAR_EVERY))
        for k in range(1, rows + 1):
            self.box(frame, tuple(at + front + up * body * k / rows), (width, WINDOW_BAR, WINDOW_BAR), rot=(0, 0, yaw))
        self.box(frame, tuple(at + out * 0.16 + up * (body + rise + 0.06)), (width * 0.17, 0.34, 0.42), rot=(0, 0, yaw))
        for sign in (-1, 1):
            self.box(frame, tuple(at + side * sign * (width * 0.5 + 0.1) + out * 0.16 - up * 0.36), (0.2, 0.32, 0.26), rot=(0, 0, yaw))

    def hall(self, center, size, height, wall="ashlar", trim="ashlar_dark", glass="amber_window", bays=(5, 3), storeys=1, pointed=False,
             frame="brass", door=False, open_portals=(), portal_w=3.8, portal_h=4.8, floor_mat="ashlar_dark",
             ramp_len=2.6, ramp_drop=1.6):
        """Rectangular block on center z with cornices, pilasters between the bays and arched windows on all four sides."""
        x, y, z = center
        w, d = size
        if open_portals:
            self.hollow_room(wall, floor_mat, wall, (x, y, z), (w, d, height), wall_t=0.9, portals=open_portals,
                             portal_w=portal_w, portal_h=portal_h, frame_mat=trim, ramp_len=ramp_len, ramp_drop=ramp_drop)
        else:
            self.box(wall, (x, y, z + height / 2), (w, d, height), bevel=0.12)
            self.box(trim, (x, y, z + 0.45), (w + 0.7, d + 0.7, 0.9), bevel=0.08)
        self.box(trim, (x, y, z + height - 0.2), (w + 1.1, d + 1.1, 0.5), bevel=0.1)
        self.box(frame, (x, y, z + height + 0.12), (w + 0.7, d + 0.7, 0.16))
        level = height / storeys
        for s in range(1, storeys):
            if open_portals:
                for sy in (-1, 1):
                    self.box(trim, (x, y + sy * (d / 2 + 0.15), z + level * s), (w + 0.6, 0.35, 0.32))
                for sx in (-1, 1):
                    self.box(trim, (x + sx * (w / 2 + 0.15), y, z + level * s), (0.35, d + 0.6, 0.32))
            else:
                self.box(trim, (x, y, z + level * s), (w + 0.6, d + 0.6, 0.32))
        side_map = {0.0: "S", math.pi: "N", math.pi / 2: "E", -math.pi / 2: "W"}
        for yaw, run, off, count in ((0.0, w, d / 2, bays[0]), (math.pi, w, d / 2, bays[0]), (math.pi / 2, d, w / 2, bays[1]),
                                     (-math.pi / 2, d, w / 2, bays[1])):
            out = Vector((math.sin(yaw), -math.cos(yaw), 0.0))
            side = Vector((math.cos(yaw), math.sin(yaw), 0.0))
            pitch = run / count
            s_code = side_map[yaw]
            for k in range(count + 1):
                offset_along = (k - count / 2) * pitch * (1 - 0.3 / max(run, 1))
                if s_code in open_portals and abs(offset_along) < portal_w * 0.52:
                    continue
                p = Vector((x, y, 0)) + out * (off + 0.12) + side * offset_along
                self.box(trim, (p.x, p.y, z + height / 2), (0.55, 0.42, height - 0.6), rot=(0, 0, yaw))
            for s in range(storeys):
                for k in range(count):
                    offset_along = (k + 0.5 - count / 2) * pitch
                    if s == 0 and ((door and yaw == 0.0 and k == count // 2) or (s_code in open_portals and abs(offset_along) < portal_w * 0.65)):
                        continue
                    p = Vector((x, y, 0)) + out * off + side * offset_along
                    self.window(p.x, p.y, z + level * s + 1.5, min(2.4, pitch * 0.46), level - 2.6, yaw, glass, frame, pointed)

    def portal(self, x, y, z, width, height, yaw=0.0, leaf="planks_dark", frame="ashlar_dark", open_door=False):
        out = Vector((math.sin(yaw), -math.cos(yaw), 0.0))
        side = Vector((math.cos(yaw), math.sin(yaw), 0.0))
        at = Vector((x, y, z)) + out * 0.2
        if not open_door:
            self.box(leaf, tuple(at + Vector((0, 0, height / 2))), (width, 0.3, height), rot=(0, 0, yaw))
        for sgn in (-1, 1):
            self.box(frame, tuple(at + side * sgn * (width / 2 + 0.35) + Vector((0, 0, height / 2))), (0.7, 0.9, height), rot=(0, 0, yaw))
            if not open_door:
                self.box("brass", tuple(at + side * sgn * width * 0.2 + out * 0.2 + Vector((0, 0, height * 0.42))), (0.16, 0.14, 0.7), rot=(0, 0, yaw))
        self.arch(frame, tuple(at + Vector((0, 0, height))), width + 1.0, width * 0.42, 0.9, 0.7, segs=10, rot_z=yaw)
        self.arch("lamp_glow", tuple(at + Vector((0, 0, height))), width * 0.7, width * 0.25, 0.25, 0.4, segs=8, rot_z=yaw)

    def gable(self, mat, center, size, height, along="X", overhang=0.6, ends="ashlar"):
        """Pitched roof over a w x d block, ridge along the X or Y axis, with closed gable ends."""
        x, y, z = center
        w, d = size
        run, span = (w, d) if along == "X" else (d, w)

        def at(r, s, h):
            return (x + r, y + s, z + h) if along == "X" else (x + s, y + r, z + h)

        slope = math.hypot(span / 2, height)
        for sgn in (-1, 1):
            r = run / 2 + overhang
            low = (span / 2 + overhang * span / 2 / slope, -overhang * height / slope)
            thick = 0.28
            self.quad_block(mat, [at(-r, sgn * low[0], low[1]), at(r, sgn * low[0], low[1]), at(r, 0, height), at(-r, 0, height)], thick)
            bm = self._bm(ends)
            edge = sgn * run / 2
            bm.faces.new([bm.verts.new(at(edge, s, h)) for s, h in ((-span / 2, 0), (span / 2, 0), (0, height))])
        self.beam("brass", at(-run / 2 - overhang, 0, height + 0.3), at(run / 2 + overhang, 0, height + 0.3), 0.26, 0.26)

    def quad_block(self, mat, corners, thick):
        """A flat slab over four corners, thickened downwards."""
        bm = self._bm(mat)
        top = [bm.verts.new((p[0], p[1], p[2] + thick)) for p in corners]
        low = [bm.verts.new(p) for p in corners]
        bm.faces.new(top)
        bm.faces.new(low[::-1])
        for k in range(4):
            n = (k + 1) % 4
            bm.faces.new((low[k], low[n], top[n], top[k]))

    def turret(self, base, radius, height, roof, wall="ashlar", trim="brass", roof_mat="copper", glass="amber_window", segs=10):
        x, y, z = base
        self.cyl(wall, base, radius, radius * 0.94, height, segs=segs)
        self.cyl(trim, (x, y, z + height - 0.2), radius * 1.15, radius * 1.15, 0.4, segs=segs)
        for k in range(4):
            a = k * math.pi / 2 + math.pi / 4
            self.window(x + math.sin(a) * radius * 0.93, y - math.cos(a) * radius * 0.93, z + height * 0.62, radius * 0.6, height * 0.26, a, glass, trim)
        self.cone(roof_mat, (x, y, z + height + 0.2), radius * 1.2, roof, segs=segs)
        self.cyl("brass", (x, y, z + height + roof - 0.2), 0.12, 0.03, roof * 0.25, segs=6)

    def chimney(self, base, radius, height, mat="brick_soot"):
        x, y, z = base
        self.cyl(mat, base, radius, radius * 0.72, height, segs=14)
        for f in (0.35, 0.7, 0.97):
            r = radius * (1 - 0.28 * f)
            self.cyl("iron", (x, y, z + height * f), r * 1.12, r * 1.12, 0.45, segs=14)

    def lamp(self, x, y, z, height=3.6):
        self.cyl("iron", (x, y, z), 0.16, 0.08, height, segs=8)
        self.box("lamp_glow", (x, y, z + height + 0.25), (0.38, 0.38, 0.5))
        self.cone("iron", (x, y, z + height + 0.5), 0.36, 0.35, segs=8)

    def wheel(self, center, radius, axle="X", rim="iron", spokes=8, width=0.14):
        rot = (0.0, math.pi / 2, 0.0) if axle == "X" else (math.pi / 2, 0.0, 0.0)
        self.torus_ring(rim, center, radius, width / 2, segs=18, tube_segs=5, rot=rot)
        x, y, z = center
        for k in range(spokes // 2):
            a = math.pi * k / (spokes // 2)
            u, h = math.cos(a) * radius, math.sin(a) * radius
            p0, p1 = ((x, y - u, z - h), (x, y + u, z + h)) if axle == "X" else ((x - u, y, z - h), (x + u, y, z + h))
            self.beam("timber", p0, p1, width * 0.7, width * 0.7)
        self.cyl("brass", (x - width, y, z) if axle == "X" else (x, y + width, z), radius * 0.2, radius * 0.2, width * 2, segs=10,
                 rot=(0, math.pi / 2, 0) if axle == "X" else (math.pi / 2, 0, 0))

    def pipe(self, mat, points, radius):
        for a, b in zip(points[:-1], points[1:]):
            d = Vector(b) - Vector(a)
            rot = d.to_track_quat("Z", "Y").to_euler("XYZ")
            self.cyl(mat, a, radius, radius, d.length, segs=10, rot=tuple(rot))
        for p in points[1:-1]:
            self.dome("brass", (p[0], p[1], p[2] - radius * 0.2), radius * 1.3, radius * 1.3, segs=10, rings=3)
            self.dome("brass", (p[0], p[1], p[2] + radius * 0.2), radius * 1.3, -radius * 1.3, segs=10, rings=3)

    def hanging_lantern(self, center, scale=1.0, glow="lamp_glow", cage="brass", cap="copper"):
        x, y, z = center
        s = scale
        self.cyl(glow, (x, y, z - 0.18 * s), 0.13 * s, 0.18 * s, 0.36 * s, segs=6, smooth=False)
        self.cyl(cage, (x, y, z - 0.22 * s), 0.10 * s, 0.16 * s, 0.06 * s, segs=6, smooth=False)
        self.cone(cage, (x, y, z - 0.22 * s), 0.08 * s, -0.10 * s, segs=6, smooth=False)
        self.cyl(cage, (x, y, z + 0.17 * s), 0.21 * s, 0.23 * s, 0.05 * s, segs=6, smooth=False)
        self.cone(cap, (x, y, z + 0.22 * s), 0.26 * s, 0.20 * s, segs=6, smooth=False)
        self.cyl(cage, (x, y, z + 0.40 * s), 0.04 * s, 0.02 * s, 0.09 * s, segs=6)
        for k in range(6):
            a = k * math.pi / 3.0
            ca, sa = math.cos(a), math.sin(a)
            self.beam(cage, (x + ca * 0.145 * s, y + sa * 0.145 * s, z - 0.19 * s),
                      (x + ca * 0.195 * s, y + sa * 0.195 * s, z + 0.19 * s), 0.024 * s, 0.024 * s)

    def valve_wheel(self, center, radius, axis="Y", rim="brass", spokes=6):
        rot = (math.pi / 2, 0.0, 0.0) if axis == "Y" else (0.0, math.pi / 2, 0.0) if axis == "X" else (0.0, 0.0, 0.0)
        x, y, z = center
        tube = max(0.018, radius * 0.11)
        self.torus_ring(rim, center, radius, tube, segs=18, tube_segs=6, rot=rot)
        for k in range(spokes // 2):
            a = math.pi * k / (spokes // 2)
            u, v = math.cos(a) * radius, math.sin(a) * radius
            if axis == "Y":
                p0, p1 = (x - u, y, z - v), (x + u, y, z + v)
            elif axis == "X":
                p0, p1 = (x, y - u, z - v), (x, y + u, z + v)
            else:
                p0, p1 = (x - u, y - v, z), (x + u, y + v, z)
            self.beam(rim, p0, p1, tube * 1.1, tube * 1.1)
        hub_r = radius * 0.24
        hub_h = tube * 3.0
        off = (0, -hub_h / 2, 0) if axis == "Y" else (-hub_h / 2, 0, 0) if axis == "X" else (0, 0, -hub_h / 2)
        self.cyl("iron", (x + off[0], y + off[1], z + off[2]), hub_r, hub_r, hub_h, segs=8, rot=rot)

    def barrel(self, base, radius=0.34, height=0.86, staves="planks_dark", hoops="iron"):
        x, y, z = base
        prof = [(0.0, 0.0), (radius * 0.86, 0.0), (radius * 0.96, height * 0.22), (radius, height * 0.5),
                (radius * 0.96, height * 0.78), (radius * 0.86, height), (0.0, height)]
        self.lathe(staves, base, prof, segs=12, smooth=False)
        for frac, rf in ((0.14, 0.93), (0.50, 1.02), (0.86, 0.93)):
            self.cyl(hoops, (x, y, z + height * frac - 0.025), radius * rf, radius * rf, 0.05, segs=12)

    def crate(self, center, size, rot=(0.0, 0.0, 0.0), planks="planks", frame="timber"):
        w, d, h = size
        self.box(planks, center, (w * 0.94, d * 0.94, h * 0.94), rot=rot)
        cx, cy, cz = center
        yaw = rot[2]
        ca, sa = math.cos(yaw), math.sin(yaw)

        def to_world(lx, ly, lz):
            return (cx + lx * ca - ly * sa, cy + lx * sa + ly * ca, cz + lz)

        b = min(w, d, h) * 0.11
        for sx in (-1, 1):
            for sy in (-1, 1):
                self.box(frame, to_world(sx * (w / 2 - b / 2), sy * (d / 2 - b / 2), 0.0), (b, b, h), rot=rot)
        for sz in (-1, 1):
            for sy in (-1, 1):
                self.box(frame, to_world(0.0, sy * (d / 2 - b / 2), sz * (h / 2 - b / 2)), (w, b, b), rot=rot)
            for sx in (-1, 1):
                self.box(frame, to_world(sx * (w / 2 - b / 2), 0.0, sz * (h / 2 - b / 2)), (b, d, b), rot=rot)

    def foliage_tuft(self, center, radius, height, mat="foliage", segs=6):
        x, y, z = center
        self.dome(mat, (x, y, z), radius, height, segs=segs, rings=2)
        for k in range(3):
            a = k * 2.0 * math.pi / 3.0 + 0.4
            self.dome(mat, (x + math.cos(a) * radius * 0.42, y + math.sin(a) * radius * 0.42, z + height * 0.08),
                      radius * 0.56, height * 0.62, segs=5, rings=2)

    def finish(self, glb_rel=None):
        name = self.name
        if glb_rel is None:
            self.export(f"prop_{name}.glb")
        else:
            prev_out = hero.OUT_DIR
            hero.OUT_DIR = os.path.join(ROOT, "assets", "models", "env", "kit", os.path.dirname(glb_rel))
            try:
                self.export(os.path.basename(glb_rel))
            finally:
                hero.OUT_DIR = prev_out
        count = sum(len(o.data.polygons) for o in bpy.context.scene.objects if o.type == "MESH")
        print(f"{name}: {count} Dreiecke")
        bpy.context.preferences.filepaths.save_version = 0
        os.makedirs(BLEND_DIR, exist_ok=True)
        path = os.path.join(BLEND_DIR, f"{name}.blend")
        bpy.ops.wm.save_as_mainfile(filepath=path, compress=True, relative_remap=True)
        if os.environ.get("MM_PREVIEW"):
            _preview(name, os.environ["MM_PREVIEW"])


def _preview(name, out_dir):
    scene = bpy.context.scene
    pts = [o.matrix_world @ Vector(c) for o in scene.objects if o.type == "MESH" for c in o.bound_box]
    lo = Vector([min(p[i] for p in pts) for i in range(3)])
    hi = Vector([max(p[i] for p in pts) for i in range(3)])
    mid, size = (lo + hi) / 2, (hi - lo).length
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    cam.location = mid + Vector((0.62, -1.0, 0.34)).normalized() * size * 1.0
    cam.rotation_euler = (mid - cam.location).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens, cam.data.clip_end = 40, 1000
    scene.collection.objects.link(cam)
    scene.camera = cam
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy, sun.rotation_euler = 3.2, (0.85, 0.15, 0.7)
    scene.collection.objects.link(sun)
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.42, 0.48, 0.58, 1)
    scene.world = world
    scene.render.engine = "CYCLES"
    scene.cycles.samples, scene.cycles.use_denoising = 12, False
    scene.render.resolution_x, scene.render.resolution_y = 480, 480
    scene.view_settings.view_transform = "AgX"
    scene.render.filepath = os.path.join(out_dir, f"{name}.png")
    bpy.ops.render.render(write_still=True)
