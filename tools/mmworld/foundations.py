"""Stone bases below the houses and steps before their doors, built once the terrain has its final shape.

Streets, squares and neighbours keep cutting the ground while a district is laid out. Only write_district() knows how deep
every wall must reach and how far every threshold lies above what is walkable before it."""

import math

import numpy as np

from . import kit
from .buildings import WALL_SIDE
from .kit import BAY
from .surface import WalkSurface

SIDES = ("front", "right", "back", "left")
WALL_PROBES_ALONG = (0.02, 0.25, 0.5, 0.75, 0.98)
WALL_PROBES_OUT = (0.0, 0.5, 1.1)
FOOTING_DEPTH = 0.45
PLINTH_FROM, PLINTH_REACH, PLINTH_LEDGE = 0.45, 0.13, 0.10
THRESHOLD_DROP = 0.02

DOOR_HALF, LANDING_DEPTH, DOOR_LIP = 1.25, 1.8, 0.2
STEPLESS_DROP, TILTED_DROP = 0.27, 0.42
DOOR_HEADROOM = 0.65
RISER, TREAD, MOST_STEPS = 0.165, 0.31, 44
MEETS, BRIDGED = 0.21, 11
SIDE_FLIGHT = (0.45, 1.8)
SKIRT = 0.4
CHEEK_FROM, CHEEK_WIDTH, CHEEK_HEIGHT = 0.8, 0.22, 0.75
HEADROOM = 0.3
ON_PAVING_COST, BLOCKED_COST = 6, 1000


def mesh_triangles(mesh):
    tris = [np.asarray(p.pos, np.float64).reshape(-1, 3)[np.asarray(p.idx, np.int64).reshape(-1, 3)] for p in mesh.parts.values() if p.idx]
    return np.concatenate(tris) if tris else np.zeros((0, 3, 3))


class Ground:
    def __init__(self, d):
        self.terrain = d.terrain
        self.paving = WalkSurface(np.concatenate([mesh_triangles(m) for m in (d.structure, *d.extra_meshes)]))

    def level(self, x, z, ceiling):
        """(height, whether it is paved) of what one stands on at (x, z), looking down from the ceiling."""
        earth = min(float(self.terrain.height(x, z)), ceiling)
        paved = self.paving.level(x, z, ceiling)
        return (earth, False) if paved is None or paved < earth else (paved, True)


def _wall_bay(b, side, i):
    x0, z0, nx, nz = b._side_point(side, float(i))
    x1, z1, _, _ = b._side_point(side, float(i + 1))
    return (x0, z0), (x1, z1), (nx, nz)


def _inside_neighbour(d, b, own, x, z):
    for fp in d.footprints_near([(x - 0.1, z - 0.1), (x + 0.1, z - 0.1), (x + 0.1, z + 0.1), (x - 0.1, z + 0.1)]):
        if fp is own:
            continue
        signs = [(q[0] - p[0]) * (z - p[1]) - (q[1] - p[1]) * (x - p[0]) for p, q in zip(fp, fp[1:] + fp[:1])]
        if min(signs) > 0 or max(signs) < 0:
            return True
    return False


def lay_foundation(d, b, own):
    """Carries every outer wall down into the final ground; where the house stands proud of it, on a stepped-out plinth."""
    material = kit.STYLES[b.style]["ground"]
    door_bays = {(WALL_SIDE[side], bay) for side, bay, floor in b.doors if floor == 0}
    b.foot = [b.base_y] * 4
    for s, side in enumerate(SIDES):
        bays = b.bw if s in (0, 2) else b.bd
        feet = []
        for i in range(bays):
            (x0, z0), (x1, z1), (nx, nz) = _wall_bay(b, side, i)
            probes = [b.world(x0 + (x1 - x0) * t + nx * o, 0.0, z0 + (z1 - z0) * t + nz * o) for t in WALL_PROBES_ALONG for o in WALL_PROBES_OUT]
            feet.append(min(float(d.terrain.height(p[0], p[2])) for p in probes))
        b.foot[s] = min(feet) - FOOTING_DEPTH
        proud = b.base_y - min(feet) > PLINTH_FROM
        for i in range(bays):
            (x0, z0), (x1, z1), (nx, nz) = _wall_bay(b, side, i)
            facing = np.subtract(b.world(nx, 0.0, nz), b.world(0.0, 0.0, 0.0))
            bottom = min(feet[i] - FOOTING_DEPTH, b.base_y - FOOTING_DEPTH) - b.base_y
            is_door = (s, i) in door_bays
            top = -THRESHOLD_DROP if is_door or (b.arcade and s == 0) else 0.01
            d.structure.quad(material, b.world(x0, bottom, z0), b.world(x1, bottom, z1), b.world(x1, top, z1), b.world(x0, top, z0), facing=facing)
            middle = b.world((x0 + x1) / 2 + nx * 0.4, 0.0, (z0 + z1) / 2 + nz * 0.4)
            if not proud or _inside_neighbour(d, b, own, middle[0], middle[2]):
                continue
            tx, tz = (x1 - x0) / BAY, (z1 - z0) / BAY
            e0, e1 = PLINTH_REACH if i == 0 else 0.0, PLINTH_REACH if i == bays - 1 else 0.0
            ox0, oz0 = x0 - tx * e0 + nx * PLINTH_REACH, z0 - tz * e0 + nz * PLINTH_REACH
            ox1, oz1 = x1 + tx * e1 + nx * PLINTH_REACH, z1 + tz * e1 + nz * PLINTH_REACH
            rim = -THRESHOLD_DROP - PLINTH_LEDGE
            d.structure.quad(material, b.world(ox0, bottom, oz0), b.world(ox1, bottom, oz1), b.world(ox1, rim, oz1), b.world(ox0, rim, oz0), facing=facing)
            d.structure.quad(material, b.world(ox0, rim, oz0), b.world(ox1, rim, oz1), b.world(x1, -THRESHOLD_DROP, z1), b.world(x0, -THRESHOLD_DROP, z0),
                             facing=(facing[0], 1.0, facing[2]))


class Flight:
    """Steps from a landing's edge at `start` along `along`, `half` wide to either side, down to the ground they meet. A dip
    dug before the ground comes back up to a step is bridged level."""

    def __init__(self, ground, start, along, half, top):
        self.start, self.along, self.half, self.top = np.asarray(start), np.asarray(along), half, top
        self.across = np.array([-along[1], along[0]])
        self.tops, self.lows, self.steps, self.paved, self.lands = [], [], 0, 0, False
        treads = [[ground.level(*self.at((k + 0.5) * TREAD, w), top + HEADROOM) for w in (-half, 0.0, half)] for k in range(MOST_STEPS + BRIDGED)]
        for k in range(MOST_STEPS):
            level = top - k * RISER
            met = next((n for n in range(BRIDGED) if level - treads[k + n][1][0] <= MEETS), None)
            count = 1 if met is None else met
            for n in range(count):
                hits = treads[k + n]
                self.paved += hits[1][1]
                self.lows.append(min(h[0] for h in hits))
                self.tops.append(level - RISER if met is None else level)
            if met is not None:
                self.steps, self.lands = k, True
                break

    def at(self, s, w):
        return tuple(self.start + self.along * s + self.across * w)

    def outline(self):
        s1 = max(len(self.lows), 1) * TREAD
        return [self.at(0.02, -self.half), self.at(0.02, self.half), self.at(s1, self.half), self.at(s1, -self.half)]

    def foot(self):
        x, z = self.at((len(self.lows) + 1.5) * TREAD, 0.0)
        return x, self.top - self.steps * RISER, z


def _solid(d, material, outline, top, bottom, skip=()):
    m = d.structure
    m.poly(material, [(x, top, z) for x, z in outline], facing=(0, 1, 0))
    cx, cz = sum(p[0] for p in outline) / len(outline), sum(p[1] for p in outline) / len(outline)
    for i, (p, q) in enumerate(zip(outline, outline[1:] + outline[:1])):
        if i not in skip:
            m.quad(material, (p[0], bottom, p[1]), (q[0], bottom, q[1]), (q[0], top, q[1]), (p[0], top, p[1]),
                   facing=((p[0] + q[0]) / 2 - cx, 0, (p[1] + q[1]) / 2 - cz))


def _cheek(d, material, p, q, outward, top0, top1, bottom0, bottom1):
    d.wall_segment(p, q, bottom0, bottom1, top0, top1, outward, material=material, thick=CHEEK_WIDTH)


def _build_flight(d, material, f):
    before = f.top
    for k, (top, low) in enumerate(zip(f.tops, f.lows)):
        s0, s1 = k * TREAD, (k + 1) * TREAD
        outline = [f.at(s0, -f.half), f.at(s0, f.half), f.at(s1, f.half), f.at(s1, -f.half)]
        _solid(d, material, outline, top, min(low, top) - SKIRT, skip=(0,))
        if top < before:
            a, b = f.at(s0, -f.half), f.at(s0, f.half)
            d.structure.quad(material, (a[0], top, a[1]), (b[0], top, b[1]), (b[0], before, b[1]), (a[0], before, a[1]), facing=(f.along[0], 0, f.along[1]))
        before = top
    turn, end, drop = f.steps * TREAD, len(f.tops) * TREAD, f.steps * RISER
    for s0, s1, y0, y1 in ((-0.1, turn, f.top, f.top - drop), (turn, end + 0.1, f.top - drop, f.top - drop)):
        if s1 - s0 > 0.15:
            corners = (f.at(s0, -f.half), f.at(s0, f.half), f.at(s1, f.half), f.at(s1, -f.half))
            d.collide.quad("planks", *((x, y, z) for (x, z), y in zip(corners, (y0, y0, y1, y1))), facing=(0, 1, 0))
        if drop > CHEEK_FROM and s1 - s0 > 0.15:
            for w in (-1, 1):
                _cheek(d, material, f.at(max(s0, 0.0), w * f.half), f.at(min(s1, end), w * f.half), f.across * w, y0 + CHEEK_HEIGHT, y1 + CHEEK_HEIGHT,
                       min(f.lows) - SKIRT, min(f.lows) - SKIRT)


def _own_apron(d, middle):
    for poly in d.obstacles_at(middle):
        yield id(poly)


def _cost(d, flight, own_apron, crowded):
    if not flight.lands or not flight.lows:
        return BLOCKED_COST
    outline = flight.outline()
    blocked = d.overlaps(outline) or d.obstructed(outline, own_apron) or crowded(outline)
    return len(flight.lows) + ON_PAVING_COST * max(0, flight.paved - 2) + (BLOCKED_COST if blocked else 0)


def lay_doorstep(d, b, door, ground, crowded):
    """Threshold of one door: a slab where the ground is level with it, else a landing with steps down to the ground."""
    side, bay, floor, node = door
    y = b.base_y + b.storey_base(floor)
    lx, lz, nx, nz = b._side_point(side, bay + 0.5)
    origin = b.world(0.0, 0.0, 0.0)
    centre = b.world(lx, 0.0, lz)
    out = np.subtract(b.world(nx, 0.0, nz), origin)[[0, 2]]
    centre, across = np.array([centre[0], centre[2]]), np.array([-out[1], out[0]])

    def at(s, w):
        return tuple(centre + out * s + across * w)

    hits = [ground.level(*at(s, w), y + DOOR_HEADROOM) for s in (0.4, 1.0, 1.6, 2.1) for w in (-0.9, 0.0, 0.9)]
    lowest = min(h[0] for h in hits)
    drop = y - lowest
    ahead = y - min(h[0] for h in hits[1::3])
    material = kit.STYLES[b.style]["ground"]
    if ahead < STEPLESS_DROP and drop < TILTED_DROP:
        end = y - max(ahead, 0.0) - 0.06
        slab = [(*at(-DOOR_LIP, -DOOR_HALF), y), (*at(-DOOR_LIP, DOOR_HALF), y), (*at(LANDING_DEPTH, DOOR_HALF), end), (*at(LANDING_DEPTH, -DOOR_HALF), end)]
        quad = [(x, h, z) for x, z, h in slab]
        d.structure.quad("flagstone", *quad, facing=(0, 1, 0))
        d.collide.quad("flagstone", *quad, facing=(0, 1, 0))
        for k, outward in ((1, across), (2, out), (3, -across)):
            p, q = quad[k], quad[(k + 1) % 4]
            foot = lowest - SKIRT
            d.structure.quad(material, (p[0], foot, p[2]), (q[0], foot, q[2]), q, p, facing=(outward[0], 0, outward[1]))
        return "eben"
    lane = (SIDE_FLIGHT[0] + SIDE_FLIGHT[1]) / 2
    half = (SIDE_FLIGHT[1] - SIDE_FLIGHT[0]) / 2
    flights = [Flight(ground, at(LANDING_DEPTH, 0.0), out, DOOR_HALF, y)]
    flights += [Flight(ground, at(lane, w * DOOR_HALF), across * w, half, y) for w in (-1, 1)]
    aprons = set(_own_apron(d, at(1.0, 0.0)))
    costs = [_cost(d, f, aprons, crowded) for f in flights]
    pick = int(np.argmin(costs))
    flight = flights[pick]
    landing = [at(0.0, -DOOR_HALF), at(0.0, DOOR_HALF), at(LANDING_DEPTH, DOOR_HALF), at(LANDING_DEPTH, -DOOR_HALF)]
    _solid(d, material, landing, y, lowest - SKIRT, skip=(0,))
    lip = [at(-DOOR_LIP, -DOOR_HALF), at(-DOOR_LIP, DOOR_HALF), at(0.0, DOOR_HALF), at(0.0, -DOOR_HALF)]
    d.structure.quad(material, *((x, y, z) for x, z in lip), facing=(0, 1, 0))
    if costs[pick] >= BLOCKED_COST and not (flight.lands and flight.lows):
        return "ohne Treppe"
    _build_flight(d, material, flight)
    if flight.steps * RISER > CHEEK_FROM:
        edges = (((LANDING_DEPTH, -DOOR_HALF), (LANDING_DEPTH, DOOR_HALF), out), ((0.1, -DOOR_HALF), (LANDING_DEPTH, -DOOR_HALF), -across),
                 ((0.1, DOOR_HALF), (LANDING_DEPTH, DOOR_HALF), across))
        for k, (p, q, outward) in enumerate(edges):
            if k != pick:
                _cheek(d, material, at(*p), at(*q), outward, y + CHEEK_HEIGHT, y + CHEEK_HEIGHT, lowest - SKIRT, lowest - SKIRT)
    d.lead_door_to(node, flight.foot())
    return ("Treppe" if flight.steps else "Steg") + ("" if costs[pick] < BLOCKED_COST else " eng")


def finish_foundations(d):
    ground = Ground(d)
    loose = {}
    for inst in d.instances:
        if inst[5] is None:
            x, _, z = inst[1]
            loose.setdefault((math.floor(x / 8.0), math.floor(z / 8.0)), []).append((x, z))

    def crowded(outline):
        a = np.asarray(outline)
        c = a.mean(axis=0)
        u, v = a[1] - a[0], a[2] - a[1]
        lu, lv = np.linalg.norm(u), np.linalg.norm(v)
        reach = int((lu + lv) / 16.0) + 1
        ci, cj = math.floor(c[0] / 8.0), math.floor(c[1] / 8.0)
        for i in range(ci - reach, ci + reach + 1):
            for j in range(cj - reach, cj + reach + 1):
                for p in loose.get((i, j), ()):
                    q = np.subtract(p, c)
                    if abs(q @ u) / lu < lu / 2 + 0.3 and abs(q @ v) / lv < lv / 2 + 0.3:
                        return True
        return False

    tally = {}
    for b, own in zip(d.buildings, d.building_footprints):
        lay_foundation(d, b, own)
        for door in b.door_nodes:
            kind = lay_doorstep(d, b, door, ground, crowded)
            tally[kind] = tally.get(kind, 0) + 1
            if kind == "ohne Treppe":
                print(f"  {b.name}: kein Platz fuer eine Treppe vor der Tuer")
    print(f"  {d.id}: Hauseingaenge {', '.join(f'{k} {v}' for k, v in sorted(tally.items()))}")
    return ground
