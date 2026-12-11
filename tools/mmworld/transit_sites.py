"""Stations and lift towers of a district, wired to the link table of game/content/maps.cpp.

The engine numbers a map's transit sites in scene order; LINKS below mirrors the C++ table so every site's
targetSite points at the matching site of the other map (tests/test_maps.cpp checks the round trip).
"""

import math

import numpy as np

from . import transit
from .kit import BAY

LINKS = [
    ("innenstadt", "industriebezirk"),
    ("innenstadt", "dietiefe"),
    ("innenstadt", "aussenbezirk"),
    ("innenstadt", "wissenschaftsbezirk"),
    ("industriebezirk", "hafenviertel"),
    ("hafenviertel", "wissenschaftsbezirk"),
    ("dietiefe", "hafenviertel"),
    ("dietiefe", "aussenbezirk"),
    ("industriebezirk", "atoxic"),
]
TUNNEL_CLEAR = 7.0
LEVEL = {"dietiefe": -1, "atoxic": -2}
NAMES = {"innenstadt": "Innenstadt", "industriebezirk": "Industriebezirk", "hafenviertel": "Hafenviertel", "dietiefe": "Die Tiefe",
         "wissenschaftsbezirk": "Wissenschaftsbezirk", "aussenbezirk": "Aussenbezirk", "atoxic": "Atoxic"}


def slots(map_id):
    out = []
    for i, (a, b) in enumerate(LINKS):
        for here, there in ((a, b), (b, a)):
            if here != map_id:
                continue
            index_there = sum((l[0] == there) + (l[1] == there) for l in LINKS[:i])
            out.append((there, index_there))
    return out


def is_train(a, b):
    return LEVEL.get(a, 0) == LEVEL.get(b, 0)


class TransitPlan:
    def __init__(self, d):
        self.d = d
        self.sites = {}

    def site(self, target, kind, pos, yaw):
        self.sites[target] = (kind, pos, yaw)

    def emit(self):
        for target, index in slots(self.d.id):
            kind, pos, yaw = self.sites[target]
            assert (kind == "station") == is_train(self.d.id, target), (self.d.id, target)
            self.d.poi(kind, pos, yaw, targetMap=target, targetSite=index)


def station(d, plan, target, x, z, yaw, y=None, building_style="civic", tunnel=(True, True), track_half=transit.TRACK_HALF_LENGTH):
    """Platform boarding point at (x, z); yaw faces from the track to the town."""
    fx, fz = math.sin(yaw), math.cos(yaw)
    ax, az = math.cos(yaw), -math.sin(yaw)
    y = d.terrain.natural_height(x, z) if y is None else y
    rail = y - transit.TRAIN_PLATFORM_HEIGHT
    tx, tz = x - fx * transit.TRAIN_SETBACK, z - fz * transit.TRAIN_SETBACK
    track = np.array([(tx - ax * track_half, tz - az * track_half), (tx + ax * track_half, tz + az * track_half)])
    d.terrain.grade_corridor(track, [rail - 0.7, rail - 0.7], 2.4, 4.0, 3.0, under=0.0)
    half = transit.PLATFORM_LENGTH / 2
    edge = -transit.TRAIN_SETBACK + transit.CAR_WIDTH / 2 + 0.12
    pad = [(x + ax * -half + fx * edge, z + az * -half + fz * edge), (x + ax * half + fx * edge, z + az * half + fz * edge),
           (x + ax * half + fx * (edge + transit.PLATFORM_DEPTH + 16), z + az * half + fz * (edge + transit.PLATFORM_DEPTH + 16)),
           (x + ax * -half + fx * (edge + transit.PLATFORM_DEPTH + 16), z + az * -half + fz * (edge + transit.PLATFORM_DEPTH + 16))]
    d.terrain.grade_polygon(pad, y, margin=0.3, shoulder=6.0)
    d.instance("models/env/transit/station_platform.glb", (x, y, z), yaw, "solid")
    d.keep_clear.append(_aabb(pad + [tuple(p) for p in track], 1.0))
    for sgn, wanted in ((-1, tunnel[0]), (1, tunnel[1])):
        if not wanted:
            continue
        px, pz = tx + ax * sgn * (track_half - 2), tz + az * sgn * (track_half - 2)
        ground = d.terrain.natural_height(px, pz)
        if ground > rail + 5:
            d.instance(d.kit_glb("any", "prop_tunnel"), (px, rail - 0.3, pz), yaw + (-math.pi / 2 if sgn > 0 else math.pi / 2), "solid")
            d.keep_clear.append((px - TUNNEL_CLEAR, pz - TUNNEL_CLEAR, px + TUNNEL_CLEAR, pz + TUNNEL_CLEAR))
            d.terrain.raise_to(_portal_cap(px, pz, ax, az, fx, fz, sgn), rail + 9.0)
    back = edge + transit.PLATFORM_DEPTH + 0.2
    front = back + 3 * BAY
    hall = d.building(f"bahnhof_{target}", x + fx * front - ax * 9, z + fz * front - az * 9, yaw, 6, 3, 1, y, building_style, "hall",
                      hall=True, doors=[("front", 1, 0), ("front", 4, 0), ("back", 1, 0), ("back", 4, 0)], roof="flat", chimneys=0)
    d.lamp(x + ax * 8 + fx * 3.5, z + az * 8 + fz * 3.5, yaw, y)
    d.lamp(x - ax * 8 + fx * 3.5, z - az * 8 + fz * 3.5, yaw, y)
    board = d.nav_node((x, y, z), "tram")
    for node in d.door_nodes.get(hall.name, []):
        d.nav_edge(board, node, 3.0)
    d.poi("tram", (x + fx * 2.0, y, z + fz * 2.0), yaw)
    plan.site(target, "station", (x, y, z), yaw)
    return hall, (x + fx * (front + 3.5), y, z + fz * (front + 3.5))


def lift(d, plan, target, x, z, yaw, y=None):
    y = d.terrain.natural_height(x, z) if y is None else y
    fx, fz = math.sin(yaw), math.cos(yaw)
    pad = [(x - 4, z - 4), (x + 4, z - 4), (x + 4, z + 4), (x - 4, z + 4)]
    apron = [(x + fx * 4 + dx, z + fz * 4 + dz) for dx, dz in ((-4, -4), (4, -4), (4, 4), (-4, 4))]
    d.terrain.grade_polygon(pad, y, margin=0.5, shoulder=6.0, under=0.18)
    d.terrain.grade_polygon(apron, y, margin=0.5, shoulder=6.0, under=0.18)
    d.structure.poly("flagstone", [(px, y + 0.02, pz) for px, pz in apron], facing=(0, 1, 0))
    for i in range(4):
        p0, p1 = apron[i], apron[(i + 1) % 4]
        dx, dz = p1[0] - p0[0], p1[1] - p0[1]
        d.structure.quad("ashlar_dark", (p0[0], y - 1.1, p0[1]), (p1[0], y - 1.1, p1[1]),
                         (p1[0], y + 0.02, p1[1]), (p0[0], y + 0.02, p0[1]), facing=(dz, 0, -dx))
    d.instance("models/env/transit/lift_shaft.glb", (x, y, z), yaw, "solid")
    d.keep_clear.append(_aabb(pad + apron, 1.0))
    d.lamp(x + fx * 4 + math.cos(yaw) * 3.2, z + fz * 4 - math.sin(yaw) * 3.2, yaw, y)
    node = d.nav_node((x + fx * 4.5, y, z + fz * 4.5), "plaza")
    plan.site(target, "lift", (x, y, z), yaw)
    return node, (x + fx * 8, y, z + fz * 8)


def _aabb(pts, margin):
    xs = [p[0] for p in pts]
    zs = [p[1] for p in pts]
    return (min(xs) - margin, min(zs) - margin, max(xs) + margin, max(zs) + margin)


def _portal_cap(px, pz, ax, az, fx, fz, sgn):
    pts = []
    for along, side in ((0, -9), (0, 9), (40, 9), (40, -9)):
        pts.append((px + ax * sgn * along + fx * side, pz + az * sgn * along + fz * side))
    return pts
