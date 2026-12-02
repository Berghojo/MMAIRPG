"""Walkable buildings assembled from the kit: shell bays, floors with a dogleg stairwell, roof, furniture per use,
plus the data the townsfolk need (door and room nodes, indoor spots).

A building is placed by its front-left corner on the ground-floor level, the front facing yaw (local +Z).
Everything is a pure function of the spec; layouts in tools/districts/ write the specs by hand.
"""

import math

from . import kit
from .kit import BAY, GROUND, HALL, UPPER, WALL

USE_FURNITURE = {
    "home": (["table", "chair", "chair", "shelf", "stove", "rug", "bookcase"], ["bed", "bed", "table", "chair", "shelf", "rug"]),
    "shop": (["counter", "shelf", "shelf", "crate", "barrel", "shelf"], ["bed", "table", "chair", "shelf", "rug"]),
    "tavern": (["counter", "table", "table", "table", "barrel", "barrel", "hearth", "chair", "chair", "chair", "chair"],
               ["bed", "bed", "bed", "table", "chair", "rug"]),
    "workshop": (["workbench", "workbench", "anvil", "crate", "shelf", "barrel", "stove"], ["workbench", "crate_stack", "shelf", "bed", "table"]),
    "warehouse": (["crate_stack", "crate_stack", "sacks", "barrel", "barrel", "crate", "sacks", "crate_stack"], ["crate_stack", "sacks", "crate"]),
    "lab": (["lab_bench", "lab_bench", "machine", "bookcase", "desk", "shelf"], ["lab_bench", "desk", "bookcase", "desk", "rug"]),
    "office": (["desk", "desk", "bookcase", "chair", "chair", "shelf", "rug"], ["desk", "desk", "bookcase", "piano", "rug", "table"]),
    "factory": (["machine", "machine", "vat", "workbench", "crate_stack", "anvil", "machine"], []),
    "foundry": (["vat", "vat", "machine", "anvil", "anvil", "crate_stack"], []),
    "church": (["altar", "pew", "pew", "pew", "pew", "pew", "pew", "pew", "pew"], []),
    "market": (["counter", "counter", "crate", "sacks", "barrel", "counter", "crate_stack", "sacks"], []),
    "mill": (["sacks", "sacks", "machine", "crate", "loom"], ["sacks", "bed", "table"]),
    "hall": (["table", "table", "bench", "bench", "piano", "bookcase"], []),
}

SPOT_OF = {"counter": "Counter", "table": "Seat", "chair": "Seat", "bench": "Seat", "pew": "Seat", "workbench": "Craft", "anvil": "Craft",
           "lab_bench": "Craft", "machine": "Craft", "vat": "Craft", "loom": "Craft", "desk": "Craft", "shelf": "Browse", "bookcase": "Browse",
           "crate_stack": "Browse", "sacks": "Browse", "altar": "Chat", "piano": "Chat"}

FOOTPRINT = {"table": (1.0, 0.7), "chair": (0.35, 0.35), "bench": (1.0, 0.3), "bed": (0.6, 1.1), "counter": (1.5, 0.45), "shelf": (1.0, 0.3),
             "barrel": (0.45, 0.45), "crate": (0.5, 0.5), "crate_stack": (1.0, 1.0), "sacks": (0.8, 0.6), "workbench": (1.2, 0.5),
             "anvil": (0.5, 0.3), "stove": (0.55, 0.45), "hearth": (1.2, 0.6), "lab_bench": (1.3, 0.5), "machine": (1.2, 1.2),
             "pew": (1.7, 0.35), "altar": (1.3, 0.6), "desk": (0.9, 0.45), "bookcase": (1.0, 0.4), "lamp": (0.25, 0.25), "rug": (1.2, 0.8),
             "vat": (1.3, 1.3), "loom": (1.1, 0.5), "piano": (0.8, 0.4)}

WALL_SIDE = {"front": 0, "right": 1, "back": 2, "left": 3}


def rot(yaw, x, z):
    c, s = math.cos(yaw), math.sin(yaw)
    return x * c + z * s, -x * s + z * c


def fixed_hash(*vals):
    h = 2166136261
    for v in vals:
        for ch in str(v).encode():
            h = ((h ^ ch) * 16777619) & 0xFFFFFFFF
    return h


class Building:
    def __init__(self, name, x, z, yaw, bays_w, bays_d, floors, base_y, style, use, roof="gable", hall=False, doors=None,
                 shopfront=False, ground_at=None, chimneys=1, dormers=False, balconies=False, sign=None, awning=None, crown=None):
        self.name, self.x, self.z, self.yaw = name, x, z, yaw
        self.bw, self.bd, self.floors = bays_w, max(2, bays_d), floors
        self.base_y, self.style, self.use = base_y, style, use
        self.roof, self.hall = roof, hall
        self.doors = doors if doors is not None else [("front", bays_w // 2, 0)]
        self.shopfront, self.ground_at = shopfront, ground_at
        self.chimneys, self.dormers, self.balconies = chimneys, dormers, balconies
        self.sign, self.awning = sign, awning
        self.W, self.D = self.bw * BAY, self.bd * BAY
        if self.roof == "gable" and self.D not in kit.ROOF_DEPTHS:
            self.roof = "flat"
        self.crown = crown if crown is not None else self._auto_crown()

    def _auto_crown(self):
        if self.style == "rural":
            return None
        h = fixed_hash(self.name, "crown") % 100
        if self.use in ("factory", "foundry") and self.style in ("soot", "brick", "atoxic"):
            return "stack" if h < 48 else None
        if self.floors >= 7 and self.bw >= 3:
            if h < 16 and self.style != "atoxic":
                return "spire"
            if h < 34:
                return "dome"
            if h < 58:
                return "turret"
            return "cupola"
        if self.floors >= 6:
            if h < 18:
                return "dome" if self.style in ("civic", "baroque", "science", "atoxic") else "turret"
            if h < 42:
                return "turret"
            if h < 66:
                return "cupola"
        if self.floors >= 5:
            if h < 14:
                return "turret"
            if h < 38:
                return "cupola"
        return None

    def storey_base(self, k):
        if self.hall:
            return 0.0 if k == 0 else HALL + (k - 1) * UPPER
        return 0.0 if k == 0 else GROUND + (k - 1) * UPPER

    def storey_height(self, k):
        if k == 0:
            return HALL if self.hall else GROUND
        return UPPER

    def top(self):
        return self.storey_base(self.floors)

    def world(self, lx, ly, lz):
        wx, wz = rot(self.yaw, lx, lz)
        return (self.x + wx, self.base_y + ly, self.z + wz)

    def footprint(self, margin=0.0):
        return [self.world(-margin, 0, margin)[::2], self.world(self.W + margin, 0, margin)[::2],
                self.world(self.W + margin, 0, -self.D - margin)[::2], self.world(-margin, 0, -self.D - margin)[::2]]

    def door_world(self, side, bay, floor, outside=1.2):
        lx, lz, nx, nz = self._side_point(side, bay + 0.5)
        y = self.storey_base(floor)
        return self.world(lx + nx * outside, y, lz + nz * outside), self.world(lx - nx * 1.4, y, lz - nz * 1.4)

    def _side_point(self, side, t):
        s = WALL_SIDE[side]
        if s == 0:
            return t * BAY, 0.0, 0.0, 1.0
        if s == 1:
            return self.W, -t * BAY, 1.0, 0.0
        if s == 2:
            return self.W - t * BAY, -self.D, 0.0, -1.0
        return 0.0, -self.D + t * BAY, -1.0, 0.0

    def stairwell(self):
        return (0, self.bd - 2)

    def has_stairs(self):
        return self.floors > 1 and self.bw >= 2


class Placer:
    """Collects module instances for one district (see scene.py)."""

    def __init__(self, district):
        self.d = district

    def put(self, b, module, lx, ly, lz, local_yaw=0.0, layer="solid", scale=(1, 1, 1)):
        wx, wy, wz = b.world(lx, ly, lz)
        self.d.instance(module, (wx, wy, wz), b.yaw + local_yaw, layer, scale)


SIDE_YAW = (0.0, math.pi / 2, math.pi, -math.pi / 2)


def bay_origin(b, side, i, y):
    if side == 0:
        return i * BAY, y, 0.0
    if side == 1:
        return b.W, y, -i * BAY
    if side == 2:
        return b.W - i * BAY, y, -b.D
    return 0.0, y, -b.D + i * BAY


def bays_on(b, side):
    return b.bw if side in (0, 2) else b.bd


def build(district, b):
    p = Placer(district)
    style = b.style
    door_set = {(WALL_SIDE[s], i, f) for (s, i, f) in b.doors}
    for k in range(b.floors):
        h = b.storey_height(k)
        y = b.storey_base(k)
        for side in range(4):
            for i in range(bays_on(b, side)):
                ox, oy, oz = bay_origin(b, side, i, y)
                kind = _bay_kind(b, side, i, k, door_set)
                module = district.module(style, kind, h)
                p.put(b, module, ox, oy, oz, SIDE_YAW[side])
                if k > 0 and b.balconies and side == 0 and kind == "win" and fixed_hash(b.name, i, k) % 3 == 0:
                    p.put(b, district.kit_glb(style, "balcony"), ox, oy, oz, SIDE_YAW[side], "deco")
                if k == 0 and side == 0 and kind in ("door", "shop") and b.awning:
                    p.put(b, district.kit_glb("any", "awning_" + b.awning), ox, oy, oz, SIDE_YAW[side], "deco")
                if k == 0 and side == 0 and kind in ("door", "shop") and b.sign:
                    p.put(b, district.kit_glb("any", "sign_" + b.sign), ox, oy, oz, SIDE_YAW[side], "deco")
        for cx, cz in ((0, 0), (b.W, 0), (b.W, -b.D), (0, -b.D)):
            yaw = {(0, 0): 0.0, (b.W, 0): math.pi / 2, (b.W, -b.D): math.pi, (0, -b.D): -math.pi / 2}[(cx, cz)]
            p.put(b, district.kit_glb(style, f"quoin_{int(h * 10)}"), cx, y, cz, yaw, "deco")
        _floor(district, p, b, k)
    _roof(district, p, b)
    _furnish(district, p, b)
    _foundation(district, b)
    _nav(district, b)


def _bay_kind(b, side, i, k, door_set):
    if b.hall and k == 0:
        if (side, i, k) in door_set:
            return "hall_gate"
        return "hall_win" if (i % 2 == 0 or side in (0, 2)) else "blank"
    if (side, i, k) in door_set:
        if k == 0:
            return "shop" if b.shopfront and side == 0 else ("gate" if b.use in ("warehouse", "factory", "foundry", "market") else "door")
        return "door"
    if b.ground_at is not None:
        lx, lz, nx, nz = b._side_point(("front", "right", "back", "left")[side], i + 0.5)
        wx, wy, wz = b.world(lx + nx * 0.6, 0, lz + nz * 0.6)
        if b.ground_at(wx, wz) > b.base_y + b.storey_base(k) + 1.0:
            return "blank"
    if k == 0 and b.shopfront and side == 0:
        return "shop"
    if side in (1, 3) and fixed_hash(b.name, side, i, k) % 4 == 0:
        return "blank"
    return "win"


def _floor(district, p, b, k):
    y = b.storey_base(k)
    sx, sz = b.stairwell()
    stair = b.has_stairs()
    for i in range(b.bw):
        for j in range(b.bd):
            in_well = stair and i == sx and j in (sz, sz + 1)
            if k > 0 and in_well:
                if j == sz:
                    p.put(b, district.kit_glb(b.style, "floor_strip"), i * BAY, y, -j * BAY)
                continue
            p.put(b, district.kit_glb(b.style, "floor_g" if k == 0 else "floor"), i * BAY, y, -j * BAY)
    if stair and k < b.floors - 1:
        rise = b.storey_height(k)
        p.put(b, district.stair_glb(rise), sx * BAY, y, -sz * BAY, 0.0, "deco")
        p.put(b, district.stair_col_glb(rise), sx * BAY, y, -sz * BAY, 0.0, "collision")
    if stair and k > 0:
        p.put(b, district.kit_glb("any", "stairwell_rail"), sx * BAY, y, -sz * BAY, 0.0, "deco")
        p.put(b, district.kit_glb("any", "stairwell_guard"), sx * BAY, y, -sz * BAY, 0.0, "collision")


def _roof(district, p, b):
    y = b.top()
    if b.roof == "gable":
        for i in range(b.bw):
            p.put(b, district.kit_glb(b.style, f"roof_{int(b.D)}"), i * BAY, y, 0.0)
        p.put(b, district.kit_glb(b.style, f"gable_{int(b.D)}"), 0.0, y, 0.0)
        p.put(b, district.kit_glb(b.style, f"gable_{int(b.D)}"), b.W, y, -b.D, math.pi)
        for i in range(b.bw):
            p.put(b, district.kit_glb(b.style, "cornice"), i * BAY, y - 0.3, 0.0, 0.0, "deco")
            p.put(b, district.kit_glb(b.style, "cornice"), b.W - i * BAY, y - 0.3, -b.D, math.pi, "deco")
        if b.dormers:
            rise = b.D / 2 * kit.ROOF_PITCH
            for i in range(b.bw):
                if fixed_hash(b.name, "dormer", i) % 2 == 0:
                    p.put(b, district.kit_glb(b.style, "dormer"), i * BAY, y + 0.9 * kit.ROOF_PITCH, -0.9, 0.0, "deco")
        for c in range(b.chimneys):
            i = (fixed_hash(b.name, "chimney", c) % b.bw)
            p.put(b, district.kit_glb(b.style, "chimney"), i * BAY + 1.5, y + b.D / 2 * kit.ROOF_PITCH - 1.2, -b.D / 2 + 0.8, 0.0, "deco")
    else:
        for i in range(b.bw):
            for j in range(b.bd):
                p.put(b, district.kit_glb(b.style, "roof_flat"), i * BAY, y, -j * BAY)
        for side in range(4):
            for i in range(bays_on(b, side)):
                ox, oy, oz = bay_origin(b, side, i, y)
                p.put(b, district.kit_glb(b.style, "parapet"), ox, oy, oz, SIDE_YAW[side])
        for c in range(b.chimneys):
            i = fixed_hash(b.name, "stack", c) % b.bw
            j = fixed_hash(b.name, "stackz", c) % b.bd
            p.put(b, district.kit_glb(b.style, "chimney"), i * BAY + 1.5, y, -j * BAY - 1.5, 0.0, "deco")
    if b.crown:
        crown_y = y + (b.D / 2 * kit.ROOF_PITCH - 0.5 if b.roof == "gable" else 0.0)
        p.put(b, district.kit_glb(b.style, "crown_" + b.crown), b.W / 2, crown_y, -b.D / 2, 0.0, "deco")


def _free_slots(b, k):
    """Candidate furniture positions (local x, z, yaw facing into the room) on floor k, away from doors and stairs."""
    slots = []
    margin = WALL + 0.55
    sx, sz = b.stairwell()
    well = (sx * BAY - 0.3, -(sz + 2) * BAY - 0.3, (sx + 1) * BAY + 0.6, -sz * BAY + kit.STAIR_STRIP * 0 + 0.3) if b.has_stairs() else None
    doors = []
    for (side, i, f) in b.doors:
        if f == k:
            lx, lz, nx, nz = b._side_point(side, i + 0.5)
            doors.append((lx - nx * 1.0, lz - nz * 1.0))

    def free(x, z, r):
        if well and well[0] - r < x < well[2] + r and well[1] - r < z < well[3] + r:
            return False
        for dx, dz in doors:
            if math.hypot(x - dx, z - dz) < 1.9 + r:
                return False
        return True

    step = 1.9
    for side, (x0, z0, x1, z1, yaw) in enumerate(((margin, -margin, b.W - margin, -margin, math.pi),
                                                    (b.W - margin, -margin, b.W - margin, -b.D + margin, -math.pi / 2),
                                                    (b.W - margin, -b.D + margin, margin, -b.D + margin, 0.0),
                                                    (margin, -b.D + margin, margin, -margin, math.pi / 2))):
        length = math.hypot(x1 - x0, z1 - z0)
        n = max(1, int(length / step))
        for t in range(n):
            f = (t + 0.5) / n
            slots.append(("wall", x0 + (x1 - x0) * f, z0 + (z1 - z0) * f, yaw))
    cx0, cx1 = 2.6, b.W - 2.6
    cz0, cz1 = -2.6, -b.D + 2.6
    x = cx0
    while x <= cx1 + 1e-6:
        z = cz0
        while z >= cz1 - 1e-6:
            slots.append(("centre", x, z, 0.0))
            z -= 2.8
        x += 2.8
    return [s for s in slots if free(s[1], s[2], 0.6)]


def _room_light_color(style):
    if style == "science":
        return (0.42, 0.96, 0.88)
    return (1.0, 0.68, 0.36)


def _furnish(district, p, b):
    lower, upper = USE_FURNITURE.get(b.use, USE_FURNITURE["home"])
    lit_chance = int(kit.STYLES.get(b.style, kit.STYLES["brick"])["lit"] * 100)
    light_color = _room_light_color(b.style)
    light_radius = max(7.0, min(14.0, math.hypot(b.W, b.D) * 0.65))
    for k in range(b.floors):
        y = b.storey_base(k)
        h = b.storey_height(k)
        items = list(lower if k == 0 else upper)
        used = []
        wall_first = []
        if items:
            slots = _free_slots(b, k)
            wall_first = [s for s in slots if s[0] == "wall"]
            centre = [s for s in slots if s[0] == "centre"]
            order = sorted(range(len(items)), key=lambda q: 0 if items[q] in ("counter", "shelf", "bookcase", "hearth", "stove", "bed", "workbench",
                                                                             "lab_bench", "desk", "altar", "piano", "loom") else 1)
            rot_wall = fixed_hash(b.name, k) % max(1, len(wall_first))
            wall_first = wall_first[rot_wall:] + wall_first[:rot_wall]
            for q in order:
                item = items[q]
                pool = wall_first if item in ("counter", "shelf", "bookcase", "hearth", "stove", "bed", "workbench", "lab_bench", "desk", "piano",
                                              "loom", "altar") else (centre or wall_first)
                hx, hz = FOOTPRINT[item]
                r = max(hx, hz)
                pick = None
                for s in pool:
                    if all(math.hypot(s[1] - u[0], s[2] - u[1]) > r + u[2] + 0.35 for u in used):
                        pick = s
                        break
                if pick is None:
                    continue
                _, lx, lz, yaw = pick
                used.append((lx, lz, r))
                layer = "deco" if item in kit.DECO_FURNITURE else "solid"
                p.put(b, district.kit_glb("furniture", item), lx, y, lz, yaw, layer)
                if item == "table":
                    for dx in (-1.15, 1.15):
                        cx, cz = lx + dx * math.cos(yaw), lz - dx * math.sin(yaw)
                        p.put(b, district.kit_glb("furniture", "chair"), cx, y, cz, yaw + (math.pi / 2 if dx < 0 else -math.pi / 2))
                        district.spot(b, b.world(cx, y, cz), yaw, k, "Seat")
                spot = SPOT_OF.get(item)
                if spot and item != "table":
                    fx, fz = math.sin(yaw), math.cos(yaw)
                    dist = FOOTPRINT[item][1] + 0.55
                    district.spot(b, b.world(lx + fx * dist, y, lz + fz * dist), yaw + math.pi, k, spot)
            district.spot(b, b.world(b.W / 2, y, -b.D / 2), 0.0, k, "Chat")
        lamp = None
        if wall_first and b.use not in ("church", "factory", "foundry", "warehouse"):
            lamp = next((s for s in wall_first if all(math.hypot(s[1] - u[0], s[2] - u[1]) > 1.2 for u in used)), None)
            if lamp:
                p.put(b, district.kit_glb("furniture", "lamp"), lamp[1], y, lamp[2], lamp[3], "deco")
        if fixed_hash(b.name, "lit", k) % 100 < lit_chance:
            lx, lz = (lamp[1], lamp[2]) if lamp else (b.W * 0.5, -b.D * 0.5)
            ly = y + min(h - 0.5, 2.7)
            district.light(b.world(lx, ly, lz), light_radius, light_color, 2.2)


def _foundation(district, b):
    corners = [b.world(x, 0, z) for x, z in ((0, 0), (b.W, 0), (b.W, -b.D), (0, -b.D))]
    lowest = min(district.terrain.height(c[0], c[2]) for c in corners)
    for t in range(1, 4):
        for x, z in ((b.W * t / 4, 0), (b.W * t / 4, -b.D), (0, -b.D * t / 4), (b.W, -b.D * t / 4)):
            w = b.world(x, 0, z)
            lowest = min(lowest, district.terrain.height(w[0], w[2]))
    bottom = min(b.base_y - 0.3, lowest - 0.8)
    district.footing(b, bottom)
    district.terrain.grade_polygon(b.footprint(0.0), b.base_y - 0.05, margin=0.2, dig_only=True, under=0.3)


def _nav(district, b):
    inner = []
    for k in range(b.floors):
        y = b.storey_base(k)
        centre = district.nav_node(b.world(b.W / 2 + (0.8 if b.has_stairs() else 0.0), y, -b.D / 2), "indoor")
        inner.append(centre)
        for (side, i, f) in b.doors:
            if f != k:
                continue
            outside, inside = b.door_world(side, i, f)
            n_in = district.nav_node(inside, "indoor")
            district.nav_edge(n_in, centre, 1.4)
            n_out = district.nav_node(outside, "door")
            district.nav_edge(n_out, n_in, 1.4)
            district.door(b, outside, inside, n_out, f)
    if b.has_stairs():
        sx, sz = b.stairwell()
        for k in range(b.floors - 1):
            y0, y1 = b.storey_base(k), b.storey_base(k + 1)
            bottom = district.nav_node(b.world(sx * BAY + 0.85, y0, -sz * BAY - kit.STAIR_STRIP + 0.4), "indoor")
            land = district.nav_node(b.world(sx * BAY + 1.5, (y0 + y1) / 2, -sz * BAY - kit.STAIR_STRIP - kit.STAIR_RUN - 0.6), "stairs")
            top = district.nav_node(b.world(sx * BAY + 2.15, y1, -sz * BAY - kit.STAIR_STRIP + 0.5), "indoor")
            district.nav_edge(inner[k], bottom, 1.2)
            district.nav_edge(bottom, land, 1.1, "stairs")
            district.nav_edge(land, top, 1.1, "stairs")
            district.nav_edge(top, inner[k + 1], 1.2)
