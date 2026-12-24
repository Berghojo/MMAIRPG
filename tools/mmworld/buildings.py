"""Walkable hand-authored buildings assembled from the architectural kit.

Every building's form, style, roof, crown, doorways, balconies, awnings, signs, and room layout are driven directly
by its authored specification (zero procedural randomization). Every piece is tagged with its owning building and
storey so the engine can lift off roofs and upper storeys when the player walks inside.
"""

import math

from . import kit
from .kit import BAY, GROUND, HALL, UPPER, WALL

STOREY_ROOF = 127

USE_FURNITURE = {
    "home": (["table", "chair", "chair", "shelf", "stove", "rug", "bookcase"], ["bed", "bed", "table", "chair", "shelf", "rug"]),
    "shop": (["counter", "shelf", "shelf", "crate", "barrel", "shelf"], ["bed", "table", "chair", "shelf", "rug"]),
    "tavern": (["counter", "table", "table", "table", "barrel", "barrel", "hearth", "chair", "chair", "chair", "chair"],
               ["bed", "bed", "bed", "table", "chair", "rug"]),
    "workshop": (["workbench", "workbench", "anvil", "crate", "shelf", "barrel", "stove"], ["workbench", "crate_stack", "shelf", "bed", "table"]),
    "warehouse": (["crate_stack", "crate_stack", "sacks", "barrel", "barrel", "crate", "sacks"], ["crate_stack", "sacks", "crate"]),
    "lab": (["lab_bench", "lab_bench", "machine", "bookcase", "desk", "shelf"], ["lab_bench", "desk", "bookcase", "desk", "rug"]),
    "office": (["desk", "desk", "bookcase", "chair", "chair", "shelf", "rug"], ["desk", "desk", "bookcase", "piano", "rug", "table"]),
    "factory": (["machine", "machine", "vat", "workbench", "crate_stack", "anvil"], []),
    "foundry": (["vat", "vat", "machine", "anvil", "anvil", "crate_stack"], []),
    "church": (["altar", "pew", "pew", "pew", "pew", "pew", "pew"], []),
    "market": (["counter", "counter", "crate", "sacks", "barrel", "counter", "crate_stack"], []),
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


ROOF_KINDS = ("gable", "gable_front", "mansard", "flat")
CROWN_RADIUS = {"spire": 2.8, "dome": 3.9, "turret": 2.1, "cupola": 1.6, "stack": 1.45}
CROWN_CLEARANCE = 0.8
ROOF_EXIT_INSET = 0.7
ROOF_EXIT_STEP = 1.2
FLAT_ROOF_SURFACE = 0.05
DOOR_WALL_GAP = 1.6
APRON_FACADE_GAP = 0.3


class Building:
    def __init__(self, name, x, z, yaw, bays_w, bays_d, floors, base_y, style, use, roof="gable", hall=False, doors=None,
                 shopfront=False, ground_at=None, chimneys=1, dormers=False, balconies=False, sign=None, awning=None, crown=None,
                 arcade=False, lit=True, street=None, roof_props=0, roof_access=True):
        self.name, self.x, self.z, self.yaw = name, x, z, yaw
        self.bw, self.bd, self.floors = bays_w, max(2, bays_d), floors
        self.base_y, self.style, self.use = base_y, style, use
        self.roof, self.hall = roof, hall
        self.doors = doors if doors is not None else [("front", bays_w // 2, 0)]
        self.shopfront, self.ground_at = shopfront, ground_at
        self.chimneys, self.dormers, self.balconies = chimneys, dormers, balconies
        self.sign, self.awning = sign, awning
        self.arcade, self.lit = arcade, lit
        self.street, self.roof_props = street, roof_props
        self.W, self.D = self.bw * BAY, self.bd * BAY
        if self.roof == "gable_front" and self.W not in kit.ROOF_DEPTHS:
            self.roof = "gable"
        if self.roof in ("gable", "mansard") and self.D not in kit.ROOF_DEPTHS:
            self.roof = "flat"
        self.crown = crown
        self.roof_access = bool(roof_access) and self.roof == "flat" and not hall and self.bw >= 2
        self.crown_pos = self._place_crown()
        self.parapet_skip = {side: set() for side in range(4)}

    def _place_crown(self):
        if not self.crown:
            return None
        centre = (self.W / 2, -self.D / 2)
        if not self.roof_access:
            return centre
        r = CROWN_RADIUS.get(self.crown, 2.5)
        for cx, cz in (centre, (self.W - r - 0.6, -r - 0.6), (self.W / 2, -r - 0.6), (self.W - r - 0.6, -self.D / 2)):
            inside = r <= cx <= self.W - r and -self.D + r <= cz <= -r
            if inside and not self._crosses_well(cx - r, cz - r, cx + r, cz + r):
                return (cx, cz)
        self.roof_access = False
        return centre

    def _crosses_well(self, x0, z0, x1, z1):
        sx, sz = self.stairwell()
        well = self.well_rect(CROWN_CLEARANCE)
        exit_bay = ((sx + 1) * BAY - CROWN_CLEARANCE, -(sz + 1) * BAY - CROWN_CLEARANCE, (sx + 2) * BAY + CROWN_CLEARANCE, -sz * BAY + CROWN_CLEARANCE)
        return any(x0 < wx1 and x1 > wx0 and z0 < wz1 and z1 > wz0 for wx0, wz0, wx1, wz1 in (well, exit_bay))

    def well_rect(self, margin=0.0):
        sx, sz = self.stairwell()
        return (sx * BAY - margin, -(sz + 2) * BAY - margin, (sx + 1) * BAY + margin, -sz * BAY + margin)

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

    def roof_peak(self):
        if self.roof == "gable":
            return self.top() + self.D / 2 * kit.ROOF_PITCH
        if self.roof == "gable_front":
            return self.top() + self.W / 2 * kit.ROOF_PITCH
        if self.roof == "mansard":
            return self.top() + kit.MANSARD_BREAK + kit.MANSARD_TOP
        return self.top()

    def world(self, lx, ly, lz):
        wx, wz = rot(self.yaw, lx, lz)
        return (self.x + wx, self.base_y + ly, self.z + wz)

    def footprint(self, margin=0.0):
        return [self.world(-margin, 0, margin)[::2], self.world(self.W + margin, 0, margin)[::2],
                self.world(self.W + margin, 0, -self.D - margin)[::2], self.world(-margin, 0, -self.D - margin)[::2]]

    def footprints(self):
        return [self.footprint()]

    def door_world(self, side, bay, floor, outside=1.4):
        lx, lz, nx, nz = self._side_point(side, bay + 0.5)
        y = self.storey_base(floor)
        return self.world(lx + nx * outside, y, lz + nz * outside), self.world(lx - nx * 1.5, y, lz - nz * 1.5)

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
        return (self.floors > 1 or self.roof_access) and self.bw >= 2

    def stair_flights(self):
        if not self.has_stairs():
            return 0
        return self.floors - 1 + (1 if self.roof_access else 0)

    def flight_top(self, k):
        return self.storey_base(k + 1) if k + 1 < self.floors else self.top()

    def roof_access_path(self):
        if not self.roof_access:
            return []
        sx, sz = self.stairwell()
        ox, oz = sx * BAY, -sz * BAY
        lane_a, lane_b = 0.81, 2.19
        near, far = -kit.STAIR_STRIP + 0.5, -kit.STAIR_STRIP - kit.STAIR_RUN - 0.5
        path = []
        for k in range(self.stair_flights()):
            y0, y1 = self.storey_base(k), self.flight_top(k)
            mid = (y0 + y1) / 2
            path += [(ox + lane_a, y0, oz + near), (ox + lane_a, mid, oz + far), (ox + lane_b, mid, oz + far), (ox + lane_b, y1, oz + near)]
        roof_y = self.top() + FLAT_ROOF_SURFACE
        path.append((ox + BAY + ROOF_EXIT_STEP, roof_y, oz + near))
        path.append((ox + BAY + ROOF_EXIT_STEP + ROOF_EXIT_INSET, roof_y, oz - BAY / 2))
        return [self.world(*q) for q in path]


class Placer:
    def __init__(self, district):
        self.d = district

    def put(self, b, module, lx, ly, lz, local_yaw=0.0, layer="solid", scale=(1, 1, 1), storey=0):
        wx, wy, wz = b.world(lx, ly, lz)
        self.d.instance(module, (wx, wy, wz), b.yaw + local_yaw, layer, scale, storey=storey)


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


RUN_KINDS = ("win", "blank")


def build(district, b):
    p = Placer(district)
    door_set = {(WALL_SIDE[s], i, f) for (s, i, f) in b.doors}
    for k in range(b.floors):
        h = b.storey_height(k)
        y = b.storey_base(k)
        for side in range(4):
            _wall_side(district, p, b, side, k, h, y, door_set)
        _floor(district, p, b, k)
    if town_front_storey(b) is not None:
        _town_front(district, p, b)
    _quoins(district, p, b)
    _roof(district, p, b)
    _furnish(district, p, b)
    _foundation(district, b)
    _entrance_aprons(district, b)
    _nav(district, b)


def town_front_storey(b):
    """Storey of the street level when the house wears a hand-modelled town front, else None."""
    lo, hi = kit.TOWN_FRONT_BAYS
    fronts = [(bay, floor) for side, bay, floor in b.doors if side == "front"]
    if b.style not in kit.TOWN_FRONT_STYLES or b.hall or not lo <= b.bw <= hi or len(fronts) != 1 or fronts[0][0] != b.bw // 2:
        return None
    return fronts[0][1]


def town_storeys(b, street, ground_piece, grand=True):
    """[(piece, storey)] from the street up: arcade, double-height main floor, plain storeys, attic under the cornice."""
    height = int(round(b.storey_height(street) * 10))
    pieces = [(f"{ground_piece}_{height}", street)]
    k = street + 1
    if grand and b.floors - k >= 2:
        pieces.append(("front_nobile", k))
        k += 2
    while k < b.floors - 1:
        pieces.append(("front_mid", k))
        k += 1
    if k < b.floors:
        pieces.append(("front_attic", k))
    return pieces


def town_front_pieces(b):
    return town_storeys(b, town_front_storey(b), "front_ground")


def _town_front(district, p, b):
    for piece, storey in town_front_pieces(b):
        p.put(b, district.kit_glb(b.style, f"{piece}_{b.bw}"), 0.0, b.storey_base(storey), 0.0, storey=storey)
    if b.sign:
        street = town_front_storey(b)
        p.put(b, district.kit_glb("any", "sign_" + b.sign), b.bw // 2 * BAY, b.storey_base(street), 0.0, 0.0, "deco", storey=street)


def _wall_side(district, p, b, side, k, h, y, door_set):
    street = town_front_storey(b) if side == 0 else None
    if street is not None:
        if k < street:
            p.put(b, district.module_run(b.style, "blank", h, b.bw), 0.0, y, 0.0, storey=k)
        return
    if side != 0 and town_front_storey(b) is not None and all(name == "front" for name, _, _ in b.doors):
        return
    kinds = [_bay_kind(b, side, i, k, door_set) for i in range(bays_on(b, side))]
    i = 0
    while i < len(kinds):
        run = 1
        if kinds[i] in RUN_KINDS:
            while i + run < len(kinds) and kinds[i + run] == kinds[i]:
                run += 1
        ox, oy, oz = bay_origin(b, side, i, y)
        module = district.module(b.style, kinds[i], h) if run == 1 else district.module_run(b.style, kinds[i], h, run)
        p.put(b, module, ox, oy, oz, SIDE_YAW[side], storey=k)
        for j in range(i, i + run):
            _bay_dressing(district, p, b, side, j, k, y, kinds[j])
        i += run


def _bay_dressing(district, p, b, side, i, k, y, kind):
    ox, oy, oz = bay_origin(b, side, i, y)
    if k > 0 and b.balconies and side == 0 and kind == "win" and i % 2 == (k % 2):
        p.put(b, district.kit_glb(b.style, "balcony"), ox, oy, oz, SIDE_YAW[side], "deco", storey=k)
    if k == 0 and side == 0 and kind in ("door", "shop") and b.awning:
        p.put(b, district.kit_glb("any", "awning_" + b.awning), ox, oy, oz, SIDE_YAW[side], "deco", storey=k)
    if k == 0 and side == 0 and kind in ("door", "shop") and b.sign:
        p.put(b, district.kit_glb("any", "sign_" + b.sign), ox, oy, oz, SIDE_YAW[side], "deco", storey=k)


def _quoins(district, p, b):
    corners = ((0.0, 0.0, 0.0), (b.W, 0.0, math.pi / 2), (b.W, -b.D, math.pi), (0.0, -b.D, -math.pi / 2))
    stacks = [(0, b.storey_height(0))]
    if b.floors > 1:
        stacks.append((1, b.top() - b.storey_base(1)))
    for storey, height in stacks:
        module = district.kit_glb(b.style, f"quoin_{int(round(height * 10))}")
        for cx, cz, yaw in corners:
            p.put(b, module, cx, b.storey_base(storey), cz, yaw, "deco", storey=storey)


def _bay_kind(b, side, i, k, door_set):
    if b.hall and k == 0:
        if (side, i, k) in door_set:
            return "hall_gate"
        return "hall_win" if (i % 2 == 0 or side in (0, 2)) else "blank"
    if (side, i, k) in door_set:
        if k == 0 and b.use in ("warehouse", "factory", "foundry", "market"):
            return "gate"
        return "door"
    if b.arcade and k == 0 and side == 0:
        return "arcade"
    if b.ground_at is not None:
        lx, lz, nx, nz = b._side_point(("front", "right", "back", "left")[side], i + 0.5)
        wx, wy, wz = b.world(lx + nx * 0.6, 0, lz + nz * 0.6)
        if b.ground_at(wx, wz) > b.base_y + b.storey_base(k) + 1.2:
            return "blank"
    if k == 0 and b.shopfront and side == 0:
        return "shop"
    if side in (1, 3) and i % 3 == 1 and k == 0:
        return "blank"
    return "win"


def _floor(district, p, b, k):
    y = b.storey_base(k)
    sx, sz = b.stairwell()
    stair = b.has_stairs()
    if k == 0:
        plate = f"floor_g_{b.bw}x{b.bd}"
    else:
        plate = f"floor_{'w' if stair else 'p'}_{b.bw}x{b.bd}"
    p.put(b, district.kit_glb(b.style, plate), 0.0, y, 0.0, storey=k)
    if stair and k < b.stair_flights():
        rise = b.flight_top(k) - y
        p.put(b, district.stair_glb(rise), sx * BAY, y, -sz * BAY, 0.0, "deco", storey=k)
        p.put(b, district.stair_col_glb(rise), sx * BAY, y, -sz * BAY, 0.0, "collision", storey=k)
    if stair and k > 0:
        _well_guard(district, p, b, y, k)


def _well_guard(district, p, b, y, storey):
    sx, sz = b.stairwell()
    p.put(b, district.kit_glb("any", "stairwell_rail"), sx * BAY, y, -sz * BAY, 0.0, "deco", storey=storey)
    p.put(b, district.kit_glb("any", "stairwell_guard"), sx * BAY, y, -sz * BAY, 0.0, "collision", storey=storey)


def _roof(district, p, b):
    y = b.top()
    style = b.style
    if b.roof in ("gable", "mansard"):
        depth = int(b.D)
        run, end = ("roofrun", "gable") if b.roof == "gable" else ("mansardrun", "mansardend")
        p.put(b, district.kit_glb(style, f"{run}_{depth}_{b.bw}"), 0.0, y, 0.0, storey=STOREY_ROOF)
        p.put(b, district.kit_glb(style, f"{end}_{depth}"), 0.0, y, 0.0, storey=STOREY_ROOF)
        p.put(b, district.kit_glb(style, f"{end}_{depth}"), b.W, y, -b.D, math.pi, storey=STOREY_ROOF)
        if town_front_storey(b) is None:
            p.put(b, district.kit_glb(style, f"cornicerun_{b.bw}"), 0.0, y - 0.3, 0.0, 0.0, "deco", storey=STOREY_ROOF)
        elif b.roof == "mansard":
            p.put(b, district.kit_glb(style, f"crest_{b.bw}"), 0.0, y, 0.0, 0.0, "deco", storey=STOREY_ROOF)
        p.put(b, district.kit_glb(style, f"cornicerun_{b.bw}"), b.W, y - 0.3, -b.D, math.pi, "deco", storey=STOREY_ROOF)
        if b.dormers and b.roof == "gable":
            for i in range(b.bw):
                if i % 2 == 0 or b.bw <= 2:
                    p.put(b, district.kit_glb(style, "dormer"), i * BAY, y + 0.9 * kit.ROOF_PITCH, -0.9, 0.0, "deco", storey=STOREY_ROOF)
        ridge = b.roof_peak() - y
        for c in range(b.chimneys):
            i = min(b.bw - 1, c * max(1, b.bw // max(1, b.chimneys)))
            p.put(b, district.kit_glb(style, "chimney"), i * BAY + 1.5, y + ridge - 1.2, -b.D / 2 + 0.8, 0.0, "deco", storey=STOREY_ROOF)
    elif b.roof == "gable_front":
        width = int(b.W)
        p.put(b, district.kit_glb(style, f"roofrun_{width}_{b.bd}"), b.W, y, 0.0, math.pi / 2, storey=STOREY_ROOF)
        p.put(b, district.kit_glb(style, f"gable_{width}"), b.W, y, 0.0, math.pi / 2, storey=STOREY_ROOF)
        p.put(b, district.kit_glb(style, f"gable_{width}"), 0.0, y, -b.D, -math.pi / 2, storey=STOREY_ROOF)
        p.put(b, district.kit_glb(style, f"cornicerun_{b.bd}"), b.W, y - 0.3, 0.0, math.pi / 2, "deco", storey=STOREY_ROOF)
        p.put(b, district.kit_glb(style, f"cornicerun_{b.bd}"), 0.0, y - 0.3, -b.D, -math.pi / 2, "deco", storey=STOREY_ROOF)
        for c in range(b.chimneys):
            p.put(b, district.kit_glb(style, "chimney"), b.W / 2, b.roof_peak() - 1.2, -b.D * (0.3 + 0.4 * c), 0.0, "deco", storey=STOREY_ROOF)
    else:
        plate = f"roofplate_{'w' if b.roof_access else 'p'}_{b.bw}x{b.bd}"
        p.put(b, district.kit_glb(style, plate), 0.0, y, 0.0, storey=STOREY_ROOF)
        if b.roof_access:
            _well_guard(district, p, b, y, STOREY_ROOF)
        district.flat_roofs.append(district.owner)
        for i, j in _chimney_bays(b):
            p.put(b, district.kit_glb(style, "chimney"), i * BAY + 1.5, y, -j * BAY - 1.5, 0.0, "deco", storey=STOREY_ROOF)
        _roof_props(district, p, b, y)
    if b.crown:
        crown_y = b.roof_peak() - (0.5 if b.roof in ("gable", "gable_front") else (0.3 if b.roof == "mansard" else 0.0))
        cx, cz = b.crown_pos
        p.put(b, district.kit_glb(style, "crown_" + b.crown), cx, crown_y, cz, 0.0, "deco", storey=STOREY_ROOF)


def _chimney_bays(b):
    return [(b.bw - 1 - c, b.bd - 1) for c in range(min(b.chimneys, b.bw - 1))]


def _reserved_roof_bays(b):
    reserved = set(_chimney_bays(b))
    if b.roof_access:
        sx, sz = b.stairwell()
        reserved |= {(sx, sz), (sx, sz + 1), (sx + 1, sz), (sx + 1, sz + 1)}
    if b.crown_pos is not None:
        r = CROWN_RADIUS.get(b.crown, 2.5) + 1.0
        cx, cz = b.crown_pos
        for i in range(b.bw):
            for j in range(b.bd):
                if abs((i + 0.5) * BAY - cx) < r + BAY / 2 and abs(-(j + 0.5) * BAY - cz) < r + BAY / 2:
                    reserved.add((i, j))
    return reserved


def _roof_props(district, p, b, y):
    if b.roof_props <= 0:
        return
    reserved = _reserved_roof_bays(b)
    free = [(i, j) for j in range(b.bd) for i in range(b.bw) if (i, j) not in reserved]
    h = fixed_hash(b.name, "roof")
    for n in range(min(b.roof_props, len(free))):
        i, j = free[(h + n * 7) % len(free)]
        free.remove((i, j))
        kind = kit.ROOF_PROPS[(h // 11 + n * 3) % len(kit.ROOF_PROPS)]
        layer = "solid" if kind in kit.SOLID_ROOF_PROPS else "deco"
        quarter = ((h >> (5 + n)) & 3) * math.pi / 2
        cx, cz = (i + 0.5) * BAY, -(j + 0.5) * BAY
        ox, oz = rot(quarter, -BAY / 2, BAY / 2)
        p.put(b, district.kit_glb("any", f"roofprop_{kind}"), cx + ox, y + FLAT_ROOF_SURFACE, cz + oz, quarter, layer, storey=STOREY_ROOF)


def _free_slots(b, k):
    slots = []
    margin = WALL + 0.60
    sx, sz = b.stairwell()
    well = (sx * BAY - 0.5, -(sz + 2) * BAY - 0.5, (sx + 1) * BAY + 0.8, -sz * BAY + 0.6) if b.has_stairs() else None
    doors = []
    for (side, i, f) in b.doors:
        if f == k:
            lx, lz, nx, nz = b._side_point(side, i + 0.5)
            doors.append((lx - nx * 1.1, lz - nz * 1.1))
    if b.arcade and k == 0:
        for i in range(b.bw):
            lx, lz, nx, nz = b._side_point("front", i + 0.5)
            doors.append((lx - nx * 1.1, lz - nz * 1.1))

    def free(x, z, r):
        if well and well[0] - r < x < well[2] + r and well[1] - r < z < well[3] + r:
            return False
        for dx, dz in doors:
            if math.hypot(x - dx, z - dz) < 2.25 + r:
                return False
        return True

    step = 2.0
    for (x0, z0, x1, z1, yaw) in ((margin, -margin, b.W - margin, -margin, math.pi),
                                  (b.W - margin, -margin, b.W - margin, -b.D + margin, -math.pi / 2),
                                  (b.W - margin, -b.D + margin, margin, -b.D + margin, 0.0),
                                  (margin, -b.D + margin, margin, -margin, math.pi / 2)):
        length = math.hypot(x1 - x0, z1 - z0)
        n = max(1, int(length / step))
        for t in range(n):
            f = (t + 0.5) / n
            slots.append(("wall", x0 + (x1 - x0) * f, z0 + (z1 - z0) * f, yaw))
    cx0, cx1 = 2.8, b.W - 2.8
    cz0, cz1 = -2.8, -b.D + 2.8
    x = cx0
    while x <= cx1 + 1e-6:
        z = cz0
        while z >= cz1 - 1e-6:
            slots.append(("centre", x, z, 0.0))
            z -= 2.9
        x += 2.9
    return [s for s in slots if free(s[1], s[2], 0.65)]


def _room_light_color(style):
    if style in ("science", "atoxic"):
        return (0.42, 0.96, 0.88)
    return (1.0, 0.68, 0.36)


def _furnish(district, p, b):
    lower, upper = USE_FURNITURE.get(b.use, USE_FURNITURE["home"])
    light_color = _room_light_color(b.style)
    light_radius = max(8.0, min(16.0, math.hypot(b.W, b.D) * 0.72))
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
            for q in order:
                item = items[q]
                pool = wall_first if item in ("counter", "shelf", "bookcase", "hearth", "stove", "bed", "workbench", "lab_bench", "desk", "piano",
                                              "loom", "altar") else (centre or wall_first)
                hx, hz = FOOTPRINT[item]
                r = max(hx, hz)
                pick = None
                for s in pool:
                    if all(math.hypot(s[1] - u[0], s[2] - u[1]) > r + u[2] + 0.45 for u in used):
                        pick = s
                        break
                if pick is None:
                    continue
                _, lx, lz, yaw = pick
                used.append((lx, lz, r))
                layer = "deco" if item in kit.DECO_FURNITURE else "solid"
                p.put(b, district.kit_glb("furniture", item), lx, y, lz, yaw, layer, storey=k)
                if item == "table":
                    for dx in (-1.15, 1.15):
                        cx, cz = lx + dx * math.cos(yaw), lz - dx * math.sin(yaw)
                        p.put(b, district.kit_glb("furniture", "chair"), cx, y, cz, yaw + (math.pi / 2 if dx < 0 else -math.pi / 2), "deco", storey=k)
                        district.spot(b, b.world(cx, y, cz), yaw, k, "Seat")
                spot = SPOT_OF.get(item)
                if spot and item != "table":
                    fx, fz = math.sin(yaw), math.cos(yaw)
                    dist = FOOTPRINT[item][1] + 0.60
                    district.spot(b, b.world(lx + fx * dist, y, lz + fz * dist), yaw + math.pi, k, spot)
            district.spot(b, b.world(b.W / 2, y, -b.D / 2), 0.0, k, "Chat")
        lamp = None
        if wall_first and b.use not in ("church", "factory", "foundry", "warehouse"):
            lamp = next((s for s in wall_first if all(math.hypot(s[1] - u[0], s[2] - u[1]) > 1.2 for u in used)), None)
            if lamp:
                p.put(b, district.kit_glb("furniture", "lamp"), lamp[1], y, lamp[2], lamp[3], "deco", storey=k)
        if b.lit and (k == 0 or (k == 1 and b.use in ("shop", "tavern", "hall", "church", "market", "office"))):
            lx, lz = (lamp[1], lamp[2]) if lamp else (b.W * 0.5, -b.D * 0.5)
            ly = y + min(h - 0.5, 2.8)
            district.light(b.world(lx, ly, lz), light_radius, light_color, 2.4)


def _foundation(district, b):
    corners = [b.world(x, 0, z) for x, z in ((0, 0), (b.W, 0), (b.W, -b.D), (0, -b.D))]
    lowest = min(district.terrain.height(c[0], c[2]) for c in corners)
    for t in range(1, 4):
        for x, z in ((b.W * t / 4, 0), (b.W * t / 4, -b.D), (0, -b.D * t / 4), (b.W, -b.D * t / 4)):
            w = b.world(x, 0, z)
            lowest = min(lowest, district.terrain.height(w[0], w[2]))
    bottom = min(b.base_y - 0.4, lowest - 1.2)
    district.footing(b, bottom)
    district.terrain.grade_polygon(b.footprint(0.0), b.base_y - 0.15, margin=0.4, dig_only=True, under=0.65, hole=True)


def _entrance_aprons(district, b):
    for (side, bay, floor) in b.doors:
        y_door = b.base_y + b.storey_base(floor)
        lx, lz, nx, nz = b._side_point(side, bay + 0.5)
        tx, tz = -nz, nx
        hw = 1.25
        out_len = 1.8
        p_out = b.world(lx + nx * out_len, 0.0, lz + nz * out_len)
        g_out = district.terrain.height(p_out[0], p_out[2])
        if abs(y_door - g_out) > 2.2:
            g_out = y_door - 0.02
        y_outer = min(y_door, max(g_out, y_door - 0.85))
        c0 = b.world(lx - tx * hw - nx * 0.2, y_door - b.base_y, lz - tz * hw - nz * 0.2)
        c1 = b.world(lx + tx * hw - nx * 0.2, y_door - b.base_y, lz + tz * hw - nz * 0.2)
        c2 = b.world(lx + tx * hw + nx * out_len, y_outer - b.base_y, lz + tz * hw + nz * out_len)
        c3 = b.world(lx - tx * hw + nx * out_len, y_outer - b.base_y, lz - tz * hw + nz * out_len)
        district.add_wall_opening((p_out[0], p_out[2]), (c0[0] + c1[0] - p_out[0], c0[2] + c1[2] - p_out[2]), DOOR_WALL_GAP, extend=0.0)
        district.structure.quad("flagstone", c0, c1, c2, c3, facing=(0, 1, 0))
        district.collide.quad("flagstone", c0, c1, c2, c3, facing=(0, 1, 0))
        k0 = b.world(lx - tx * hw + nx * APRON_FACADE_GAP, 0.0, lz - tz * hw + nz * APRON_FACADE_GAP)
        k1 = b.world(lx + tx * hw + nx * APRON_FACADE_GAP, 0.0, lz + tz * hw + nz * APRON_FACADE_GAP)
        district.add_obstacle([(k0[0], k0[2]), (k1[0], k1[2]), (c2[0], c2[2]), (c3[0], c3[2])])
        poly = [(c0[0], c0[2]), (c1[0], c1[2]), (c2[0], c2[2]), (c3[0], c3[2])]
        district.terrain.grade_polygon(poly, min(y_door, y_outer) - 0.15, margin=0.2, dig_only=True, under=0.35)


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
            district.nav_edge(n_in, centre, 1.6)
            n_out = district.nav_node(outside, "door")
            district.nav_edge(n_out, n_in, 1.6)
            district.door(b, outside, inside, n_out, f)
            district.door_links.append((n_out, b.street))
    if b.has_stairs():
        sx, sz = b.stairwell()
        for k in range(b.floors - 1):
            y0, y1 = b.storey_base(k), b.storey_base(k + 1)
            bottom = district.nav_node(b.world(sx * BAY + 0.85, y0, -sz * BAY - kit.STAIR_STRIP + 0.4), "indoor")
            land = district.nav_node(b.world(sx * BAY + 1.5, (y0 + y1) / 2, -sz * BAY - kit.STAIR_STRIP - kit.STAIR_RUN - 0.6), "stairs")
            top = district.nav_node(b.world(sx * BAY + 2.15, y1, -sz * BAY - kit.STAIR_STRIP + 0.5), "indoor")
            district.nav_edge(inner[k], bottom, 1.2)
            district.nav_edge(bottom, land, 1.2, "stairs")
            district.nav_edge(land, top, 1.2, "stairs")
            district.nav_edge(top, inner[k + 1], 1.2)
