"""Checks the written districts for things that make no sense: monuments on roads or inside houses, floating or sunken
props, furniture in water, bridges leading nowhere, airships flying through towers, ships on land.

Run: python -I tools/validate_districts.py [--root <checkout>] [--json <out>] [--limit <n>] [district ...]   (default: all)

Works on assets/maps/<id> and the glbs alone (no rebuild). Needs numpy, pillow and shapely. Exits with 1 on findings.
"""

import argparse
import json
import math
import os
import struct
import sys
import zlib
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from shapely import STRtree
from shapely.geometry import LineString, Point, Polygon, box

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mmworld.surface import WalkSurface, WallFeet  # noqa: E402

DISTRICTS = ("innenstadt", "industriebezirk", "hafenviertel", "dietiefe", "wissenschaftsbezirk", "aussenbezirk", "atoxic")
PROP_RECORD = struct.Struct("<HBB10fi3bx")
STREET_NODE = 0
STREET_EDGE = 1
MIN_STREET_WIDTH = 5.0
PASSABLE = {"triumphal_arch", "viaduct_arch_gate", "drydock_arch", "subterranean_relay_arch", "city_wall_gatehouse",
            "harbor_gantry_crane", "river_gate", "neon_gateway"}
FLYING = {"airship"}
UNDERGROUND = {"tunnel"}
AFLOAT = {"ship", "breakwater_bastion", "lighthouse_harbor", "drydock_arch", "harbor_gantry_crane", "city_wall_tower",
          "river_gate"}
OVERHEAD = {"lantern_arch", "overhead_garland", "wall_ivy"}
GROUND_DRESSING = ("gully_grate", "manhole_cover", "litter_", "crack_weeds")
BIG_HEIGHT = 12.0
GROUND_TOLERANCE = 0.6
WALL_SAMPLE, WALL_OUTSIDE = 1.0, 0.45
FOUNDATION_GAP = 0.15
DOOR_DROP = 0.45
DECK_REACH_UP = 0.1
DOOR_WAY = tuple(0.3 * k for k in range(24))
BASE_SLAB_HEIGHT = 3.0
STREET_CLEARANCE = 0.5
DECK_REACH = 5.0
HOUSE_OVERLAP_SHARE = 0.08
PASSAGE_MAX_ANGLE = math.radians(25.0)
SHORE_TOLERANCE = 0.1
CROSSING_STEP = 0.6
CROSSING_DECK = 4.0
KERB_SHARE = 0.22
MAX_GRADE = 0.30
SPAWN_TOLERANCE = 0.6
STATION_HALL = "bahnhof_"
SKYBRIDGE_HEIGHT = 6.0
TRAM_NODE = 4
HOUSE_MOVED = 1.0
PLATFORM_REACH = 26.0
TREES = ("tree_", "conifer", "cypress", "mushroom_giant")


def read_glb(path):
    with open(path, "rb") as f:
        raw = f.read()
    size = struct.unpack("<I", raw[12:16])[0]
    gltf = json.loads(raw[20:20 + size])
    return gltf, raw[28 + size:]


def glb_positions(gltf, blob, material=None):
    types = {5123: np.uint16, 5125: np.uint32}
    for mesh in gltf["meshes"]:
        for prim in mesh["primitives"]:
            name = gltf["materials"][prim["material"]]["name"] if "material" in prim else ""
            if material is not None and name != material:
                continue
            acc = gltf["accessors"][prim["attributes"]["POSITION"]]
            view = gltf["bufferViews"][acc["bufferView"]]
            stride = view.get("byteStride", 12) // 4
            start = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
            pos = np.frombuffer(blob, np.float32, (acc["count"] - 1) * stride + 3, start)
            pos = np.lib.stride_tricks.as_strided(pos, (acc["count"], 3), (stride * 4, 4))
            iacc = gltf["accessors"][prim["indices"]]
            iview = gltf["bufferViews"][iacc["bufferView"]]
            idx = np.frombuffer(blob, types[iacc["componentType"]], iacc["count"], iview.get("byteOffset", 0) + iacc.get("byteOffset", 0))
            yield pos[idx].reshape(-1, 3, 3)


class KitShapes:
    """Bounds of every kit mesh: whole box, and the box of what stands within BASE_SLAB_HEIGHT of its foot."""

    def __init__(self, assets):
        self.assets, self.cache = assets, {}

    def get(self, glb):
        if glb not in self.cache:
            gltf, blob = read_glb(os.path.join(self.assets, glb))
            pts = np.concatenate([t.reshape(-1, 3) for t in glb_positions(gltf, blob)])
            low = pts[pts[:, 1] < BASE_SLAB_HEIGHT]
            low = low if len(low) else pts
            self.cache[glb] = (pts.min(0), pts.max(0), low.min(0), low.max(0))
        return self.cache[glb]


class Ground:
    def __init__(self, map_dir, terrain):
        from PIL import Image
        self.layers = []
        for layer in terrain["layers"]:
            img = np.asarray(Image.open(os.path.join(map_dir, layer["png"])))
            heights = layer["minY"] + (img[..., 0].astype(np.float64) * 256 + img[..., 1]) * layer["step"]
            self.layers.append((layer, heights))

    def height(self, x, z):
        for layer, h in reversed(self.layers):
            fx, fz = (x - layer["x0"]) / layer["cell"], (z - layer["z0"]) / layer["cell"]
            if 0 <= fx < layer["cols"] - 1 and 0 <= fz < layer["rows"] - 1:
                i, j = int(fx), int(fz)
                u, v = fx - i, fz - j
                return float((h[j, i] * (1 - u) + h[j, i + 1] * u) * (1 - v) + (h[j + 1, i] * (1 - u) + h[j + 1, i + 1] * u) * v)
        return 0.0


def placed_box(lo, hi, prop, grow=0.0):
    c, s = math.cos(prop["yaw"]), math.sin(prop["yaw"])
    sx, _, sz = prop["scale"]
    x, _, z = prop["pos"]
    corners = [(lo[0] * sx - grow, lo[2] * sz - grow), (hi[0] * sx + grow, lo[2] * sz - grow),
               (hi[0] * sx + grow, hi[2] * sz + grow), (lo[0] * sx - grow, hi[2] * sz + grow)]
    return Polygon([(x + px * c + pz * s, z - px * s + pz * c) for px, pz in corners])


def read_props(map_dir, table):
    with open(os.path.join(map_dir, "props.bin"), "rb") as f:
        raw = f.read()
    if raw[:4] != b"MMP3":
        raise SystemExit(f"{map_dir}: unbekanntes Format {raw[:4]!r}")
    out = []
    for r in PROP_RECORD.iter_unpack(zlib.decompress(raw[8:])):
        glb, building = table[r[0]], r[13]
        stem = os.path.splitext(os.path.basename(glb))[0]
        if building < 0 and stem.startswith("prop_"):
            out.append({"kind": stem[5:], "glb": glb, "pos": r[3:6], "yaw": r[6], "scale": r[7:10]})
    return out


def water_surfaces(assets, name):
    folder = os.path.join(assets, "models", "env", "districts", name)
    polys, heights = [], []
    for f in sorted(os.listdir(folder)):
        if not f.startswith("s_"):
            continue
        for tris in glb_positions(*read_glb(os.path.join(folder, f)), material="water"):
            for t in tris:
                p = Polygon([(v[0], v[2]) for v in t])
                if p.area > 0.01:
                    polys.append(p)
                    heights.append(float(t[:, 1].mean()))
    return polys, heights


def structure_triangles(assets, name):
    folder = os.path.join(assets, "models", "env", "districts", name)
    files = [f for f in sorted(os.listdir(folder)) if f.startswith(("s_", "x"))]
    return np.concatenate([tris for f in files for tris in glb_positions(*read_glb(os.path.join(folder, f)))]).astype(np.float64)


class District:
    def __init__(self, root, name):
        self.name, self.assets = name, os.path.join(root, "assets")
        map_dir = os.path.join(self.assets, "maps", name)
        with open(os.path.join(map_dir, "scene.json"), encoding="utf-8") as f:
            self.scene = json.load(f)
            self.stations = [p["pos"] for p in self.scene["pois"] if p["kind"] == "station"]
        self.ground = Ground(map_dir, self.scene["terrain"])
        self.shapes = KitShapes(self.assets)
        self.props = read_props(map_dir, self.scene["propTable"])
        self.nodes = self.scene["nav"]["nodes"]
        self.streets = [(e[0], e[1], e[2]) for e in self.scene["nav"]["edges"] if e[3] == STREET_EDGE and e[2] >= MIN_STREET_WIDTH]
        self.street_lines = [LineString([(self.nodes[a][0], self.nodes[a][2]), (self.nodes[b][0], self.nodes[b][2])]) for a, b, _ in self.streets]
        self.street_tree = STRtree(self.street_lines)
        self.decks = [(a, b, w) for a, b, w, _ in self.scene["nav"]["edges"] if max(self.nodes[a][3], self.nodes[b][3]) <= 2]
        self.deck_lines = [LineString([(self.nodes[a][0], self.nodes[a][2]), (self.nodes[b][0], self.nodes[b][2])]) for a, b, _ in self.decks]
        self.deck_tree = STRtree(self.deck_lines)
        self.houses = [Polygon(b["outline"]) for b in self.scene["buildings"]]
        self.house_tree = STRtree(self.houses)
        self.water, self.water_y = water_surfaces(self.assets, name)
        self.water_tree = STRtree(self.water)
        shell = structure_triangles(self.assets, name)
        self.paving, self.wall_feet = WalkSurface(shell), WallFeet(shell)
        self.findings = defaultdict(list)
        for p in self.props:
            lo, hi, low_lo, low_hi = self.shapes.get(p["glb"])
            p["base"], p["full"] = placed_box(low_lo, low_hi, p), placed_box(lo, hi, p)
            p["foot"], p["top"] = p["pos"][1] + lo[1] * p["scale"][1], p["pos"][1] + hi[1] * p["scale"][1]
            p["big"] = hi[1] * p["scale"][1] > BIG_HEIGHT and p["kind"] not in FLYING

    def report(self, check, prop, detail=""):
        x, y, z = prop["pos"]
        self.findings[check].append(f"{prop['kind']} bei ({x:.0f}, {y:.1f}, {z:.0f}) {detail}".rstrip())

    def lies_flat(self, p):
        """Grates, covers and litter belong on the paving, right up to the walls."""
        return p["kind"].startswith(GROUND_DRESSING)

    def is_tree(self, p):
        return p["kind"].startswith(TREES)

    def standing(self):
        return (p for p in self.props if p["kind"] not in FLYING | OVERHEAD | UNDERGROUND and not self.on_platform(p))

    def on_platform(self, p):
        """Station lamps stand on the platform of the transit kit, which is neither terrain nor street."""
        return p["kind"] == "lamp_post" and any(math.dist(p["pos"], stop) < PLATFORM_REACH and abs(p["pos"][1] - stop[1]) < 0.1
                                                for stop in self.stations)

    def check_monuments_on_streets(self):
        for p in self.standing():
            if not p["big"]:
                continue
            hits = []
            for k in self.street_tree.query(p["base"].buffer(8.0)):
                a, b, width = self.streets[k]
                if abs(self.nodes[a][1] - p["pos"][1]) > 6.0 or self.street_lines[k].length < 0.5:
                    continue
                inside = self.street_lines[k].buffer(width / 2 - STREET_CLEARANCE).intersection(p["base"]).area
                if inside > 2.0:
                    hits.append((inside, k))
            if not hits:
                continue
            if p["kind"] not in PASSABLE:
                self.report("Bauwerk auf der Strasse", p, f"{sum(h[0] for h in hits):.0f} m2")
                continue
            a, b, _ = self.streets[max(hits)[1]]
            along = math.atan2(self.nodes[b][0] - self.nodes[a][0], self.nodes[b][2] - self.nodes[a][2])
            off = abs((along - p["yaw"] + math.pi / 2) % math.pi - math.pi / 2)
            if off > PASSAGE_MAX_ANGLE and p["kind"] != "harbor_gantry_crane":
                self.report("Tor steht quer zur Strasse", p, f"{math.degrees(off):.0f} Grad")

    def check_props_in_houses(self):
        for p in self.standing():
            if self.lies_flat(p):
                continue
            area = max((self.houses[k].intersection(p["base"]).area for k in self.house_tree.query(p["base"])
                        if self.scene["buildings"][k]["roofY"] > p["foot"] + 1.0), default=0.0)
            if area > 0.15 * p["base"].area and area > 0.05:
                self.report("Objekt steckt im Haus", p, f"{area:.1f} m2")

    def check_overlapping_monuments(self):
        big = [p for p in self.standing() if p["big"] or p["kind"] in ("fountain", "market_gazebo", "orrery", "statue", "crane", "ship")]
        big = [p for p in big if not self.is_tree(p)]
        tree = STRtree([p["base"] for p in big])
        for i, p in enumerate(big):
            for k in tree.query(p["base"]):
                if k <= i:
                    continue
                other = big[k]
                if p["base"].intersection(other["base"]).area > 1.0 and p["foot"] < other["top"] and other["foot"] < p["top"]:
                    self.report("Bauwerke stecken ineinander", p, f"mit {other['kind']}")

    def check_ground_contact(self):
        for p in self.standing():
            if p["kind"] in AFLOAT or self.over_water(p) is not None:
                continue
            x, y, z = p["pos"]
            gap = p["foot"] - max(self.surface(x, z, y), self.walkable(x, z, y + DECK_REACH_UP))
            if gap > GROUND_TOLERANCE * 0.5:
                self.report("Objekt schwebt", p, f"{gap:.1f} m")
            elif y - self.lowest_edge(p) < -GROUND_TOLERANCE:
                self.report("Objekt versinkt im Boden", p, f"{surface_text(y - self.surface(x, z, y))}")

    def lowest_edge(self, p):
        """Ground at the downhill edge of a piece: an upright one on a slope stands there and is let into the ground uphill."""
        x, y, z = p["pos"]
        edge = [self.surface(px, pz, y) for px, pz in p["base"].exterior.coords]
        return min(self.surface(x, z, y), *edge)

    def surface(self, x, z, y):
        """Highest walkable surface next to height y: the terrain or a street or house floor around the point."""
        best = self.ground.height(x, z)
        spot = Point(x, z)
        for k in self.deck_tree.query(spot.buffer(DECK_REACH)):
            a, b, width = self.decks[k]
            if self.deck_lines[k].distance(spot) <= max(width / 2 + 1.0, DECK_REACH):
                t = self.deck_lines[k].project(spot, normalized=True)
                level = self.nodes[a][1] * (1 - t) + self.nodes[b][1] * t
                if abs(level - y) < abs(best - y):
                    best = level
        return best

    def over_water(self, p):
        x, _, z = p["pos"]
        for k in self.water_tree.query(Point(x, z).buffer(SHORE_TOLERANCE)):
            if self.water[k].distance(Point(x, z)) < SHORE_TOLERANCE:
                return self.water_y[k]
        return None

    def check_water(self):
        for p in self.standing():
            level = self.over_water(p)
            if p["kind"] == "ship":
                if level is None:
                    self.report("Schiff an Land", p)
                continue
            if level is None or p["kind"] in AFLOAT or p["kind"] in PASSABLE:
                continue
            if p["pos"][1] < level + 0.3:
                self.report("Objekt im Wasser", p)

    def check_ships(self):
        ships = [p for p in self.props if p["kind"] == "ship"]
        for p in ships:
            covered = sum(self.water[k].intersection(p["base"]).area for k in self.water_tree.query(p["base"]))
            if covered < 0.95 * p["base"].area:
                self.report("Schiff ragt ueber das Ufer", p, f"{100 * (1 - covered / p['base'].area):.0f} %")

    def check_airships(self):
        tops = [(p["full"], p["top"], p["kind"]) for p in self.props if p["big"]]
        tops += [(h, b["roofY"] + 6.0, b["name"]) for h, b in zip(self.houses, self.scene["buildings"])]
        tree = STRtree([t[0] for t in tops])
        for p in self.props:
            if p["kind"] not in FLYING:
                continue
            for k in tree.query(p["full"]):
                if tops[k][1] > p["foot"] and tops[k][0].intersects(p["full"]):
                    self.report("Luftschiff steckt im Bauwerk", p, f"{tops[k][2]} ragt {tops[k][1] - p['foot']:.0f} m hinein")
                    break
            if p["foot"] < self.ground.height(p["pos"][0], p["pos"][2]) + 10.0:
                self.report("Luftschiff im Berg", p)

    def walkable(self, x, z, ceiling):
        paved = self.paving.level(x, z, ceiling)
        ground = self.ground.height(x, z)
        return ground if paved is None else max(paved, min(ground, ceiling))

    def report_house(self, check, b, x, y, z, detail):
        self.findings[check].append(f"{b['name']} bei ({x:.0f}, {y:.1f}, {z:.0f}) {detail}")

    def check_district_houses(self):
        """Every destructible house of the district plan must still be the building that stands there."""
        path = os.path.join(self.assets, "districts", f"{self.name}.json")
        if not os.path.exists(path):
            return
        with open(path, encoding="utf-8") as f:
            structures = json.load(f)["structures"]
        standing = {b["name"]: b["outline"] for b in self.scene["buildings"]}
        for house in (s for s in structures if "building" in s and not s["building"].startswith("prop_")):
            outline = standing.get(house["building"])
            x, z = (sum(p[i] for p in outline) / len(outline) for i in (0, 1)) if outline else (math.inf, math.inf)
            if math.hypot(x - house["at"][0], z - house["at"][1]) > HOUSE_MOVED:
                self.findings["Zerstoerbares Haus steht woanders"].append(f"{house['id']} ({house['building']}), relink_district_houses.py hilft")

    def check_foundations(self):
        """Every outer wall must reach the ground below it, all the way round."""
        for b in self.scene["buildings"]:
            base, outline = b["baseY"], b["outline"]
            cx, cz = sum(p[0] for p in outline) / 4, sum(p[1] for p in outline) / 4
            worst = None
            for (x0, z0), (x1, z1) in zip(outline, outline[1:] + outline[:1]):
                length = math.hypot(x1 - x0, z1 - z0)
                nx, nz = (z1 - z0) / length, -(x1 - x0) / length
                if nx * ((x0 + x1) / 2 - cx) + nz * ((z0 + z1) / 2 - cz) < 0:
                    nx, nz = -nx, -nz
                count = max(2, int(length / WALL_SAMPLE))
                for k in range(count):
                    t = (k + 0.5) / count
                    x, z = x0 + (x1 - x0) * t, z0 + (z1 - z0) * t
                    out_x, out_z = x + nx * WALL_OUTSIDE, z + nz * WALL_OUTSIDE
                    earth = self.ground.height(out_x, out_z)
                    if base - earth < FOUNDATION_GAP:
                        continue
                    foot = self.wall_feet.lowest(x, z)
                    foot = base if foot is None else min(foot, base)
                    if foot - earth < FOUNDATION_GAP:
                        continue
                    ground = self.walkable(out_x, out_z, base + 0.3)
                    gap = foot - ground
                    if gap > FOUNDATION_GAP and (worst is None or gap > worst[0]):
                        worst = (gap, x, ground, z)
            if worst:
                self.report_house("Haus schwebt", b, *worst[1:], f"{worst[0]:.1f} m")

    def check_doorsteps(self):
        """Whoever leaves a house must find a step, not a drop, all the way from the threshold to the street."""
        for b in self.scene["buildings"]:
            for door in b["doors"]:
                x, y, z = door[:3]
                dx, dz = x - door[3], z - door[5]
                length = math.hypot(dx, dz)
                dx, dz = dx / length, dz / length
                ways = [[(x + dx * s, z + dz * s) for s in DOOR_WAY]]
                ways += [[(x - dx * 0.4 + side * dz * s, z - dz * 0.4 - side * dx * s) for s in (0.0, *DOOR_WAY)] for side in (-1, 1)]
                drops = [self.steepest_drop(way, y) for way in ways]
                if min(drops) > DOOR_DROP:
                    self.report_house("Haustuer ohne Boden", b, x, y, z, f"{min(drops):.1f} m")

    def steepest_drop(self, way, level):
        worst = 0.0
        for x, z in way:
            below = self.walkable(x, z, level + DOOR_DROP)
            worst = max(worst, level - below)
            level = below
        return worst

    def check_houses(self):
        for i, h in enumerate(self.houses):
            b = self.scene["buildings"][i]
            for k in self.house_tree.query(h):
                if k > i and h.intersection(self.houses[k]).area > HOUSE_OVERLAP_SHARE * min(h.area, self.houses[k].area):
                    x, z = h.centroid.x, h.centroid.y
                    self.findings["Haeuser ueberlappen"].append(f"{b['name']} und {self.scene['buildings'][k]['name']} bei ({x:.0f}, {z:.0f})")
            for k in () if b["name"].startswith(STATION_HALL) else self.street_tree.query(h):
                a, _, width = self.streets[k]
                if abs(self.nodes[a][1] - b["baseY"]) < 4.0 and self.street_lines[k].buffer(width / 2 - STREET_CLEARANCE).intersection(h).area > 2.0:
                    self.findings["Haus auf der Strasse"].append(f"{b['name']} bei ({h.centroid.x:.0f}, {h.centroid.y:.0f})")
                    break
            if any(self.water[k].intersection(h).area > 2.0 for k in self.water_tree.query(h)):
                self.findings["Haus im Wasser"].append(f"{b['name']} bei ({h.centroid.x:.0f}, {h.centroid.y:.0f})")

    def check_streets_in_water(self):
        for k, line in enumerate(self.street_lines):
            a, b, _ = self.streets[k]
            middle = line.interpolate(0.5, normalized=True)
            level = (self.nodes[a][1] + self.nodes[b][1]) / 2
            for w in self.water_tree.query(middle):
                if self.water[w].contains(middle) and level < self.water_y[w] + 0.3:
                    self.findings["Strasse im Wasser"].append(f"({middle.x:.0f}, {level:.1f}, {middle.y:.0f})")
                    break

    def check_spawn(self):
        x, y, z = self.scene["playerSpawn"]
        level = self.surface(x, z, y)
        if abs(level - y) > SPAWN_TOLERANCE:
            self.findings["Startpunkt nicht auf dem Boden"].append(f"({x:.0f}, {y:.1f}, {z:.0f}), Boden bei {level:.1f}")

    def check_steep_streets(self):
        for k, (a, b, _) in enumerate(self.streets):
            run = self.street_lines[k].length
            rise = abs(self.nodes[a][1] - self.nodes[b][1])
            if run > 2.0 and rise / run > MAX_GRADE:
                self.findings["Strasse zu steil"].append(f"({self.nodes[a][0]:.0f}, {self.nodes[a][2]:.0f}) {100 * rise / run:.0f} %")

    def check_crossings(self):
        """Streets that cross on the map meet at one height; only a real bridge may pass above another street."""
        for i, line in enumerate(self.street_lines):
            a, b, _ = self.streets[i]
            for k in self.street_tree.query(line):
                c, e, _ = self.streets[k]
                if k <= i or {a, b} & {c, e}:
                    continue
                p = line.intersection(self.street_lines[k])
                if p.geom_type != "Point" or p.is_empty:
                    continue
                t, u = line.project(p, normalized=True), self.street_lines[k].project(p, normalized=True)
                step = abs(self.nodes[a][1] * (1 - t) + self.nodes[b][1] * t - self.nodes[c][1] * (1 - u) - self.nodes[e][1] * u)
                if CROSSING_STEP < step < CROSSING_DECK:
                    self.findings["Strassen kreuzen mit Stufe"].append(f"({p.x:.0f}, {p.y:.0f}) {step:.1f} m")

    def check_street_furniture(self):
        for p in self.standing():
            if p["big"] and not self.is_tree(p) or p["kind"] in PASSABLE or self.lies_flat(p):
                continue
            spot = Point(p["pos"][0], p["pos"][2])
            for k in self.street_tree.query(spot.buffer(4.0)):
                a, _, width = self.streets[k]
                if self.street_lines[k].distance(spot) < width * KERB_SHARE and abs(self.nodes[a][1] - p["pos"][1]) < 3.0:
                    self.report("Objekt mitten auf der Strasse", p)
                    break

    def bridge_ends(self):
        """Ends of the spans over water in the walking graph: chains of nodes whose edges cross the water above its level."""
        for a, b, *_ in self.scene["nav"]["edges"]:
            na, nb = self.nodes[a], self.nodes[b]
            if max(na[3], nb[3]) > 2:
                continue
            line = LineString([(na[0], na[2]), (nb[0], nb[2])])
            if line.length > 4.0 and any(self.water[w].intersects(line) for w in self.water_tree.query(line)):
                yield a, b

    def check_street_network(self):
        outdoor = {i for i, n in enumerate(self.nodes) if n[3] in (0, 1, 2)}
        parent = {i: i for i in outdoor}

        def root(i):
            while parent[i] != i:
                parent[i] = parent[parent[i]]
                i = parent[i]
            return i

        on_platform = set()
        for a, b, *_ in self.scene["nav"]["edges"]:
            if a in outdoor and b in outdoor:
                parent[root(a)] = root(b)
            for here, there in ((a, b), (b, a)):
                if self.nodes[there][3] == TRAM_NODE:
                    on_platform.add(here)
        groups = defaultdict(list)
        for i in outdoor:
            groups[root(i)].append(i)
        ordered = sorted(groups.values(), key=len, reverse=True)
        for g in ordered[1:]:
            n = self.nodes[g[0]]
            if on_platform.issuperset(g):
                continue
            if len(g) == 2 and all(self.nodes[i][1] - self.ground.height(self.nodes[i][0], self.nodes[i][2]) > SKYBRIDGE_HEIGHT for i in g):
                continue
            self.findings["Strassen ohne Anschluss"].append(f"{len(g)} Knoten bei ({n[0]:.0f}, {n[2]:.0f})")
        reached = {i for i in ordered[0]}
        dead = {i for a, b in self.bridge_ends() for i in (a, b)} - reached
        for i in sorted(dead):
            self.findings["Bruecke ohne Anschluss"].append(f"({self.nodes[i][0]:.0f}, {self.nodes[i][2]:.0f})")

    def check_overhead(self):
        for p in self.props:
            if p["kind"] not in OVERHEAD:
                continue
            area = max((self.houses[k].intersection(p["base"]).area for k in self.house_tree.query(p["base"])), default=0.0)
            if area > 0.4 * p["base"].area:
                self.report("Bogen verschwindet im Haus", p)

    def run(self):
        for name in dir(self):
            if name.startswith("check_"):
                getattr(self, name)()
        kinds = defaultdict(int)
        for p in self.props:
            if p["big"] and not self.is_tree(p):
                kinds[p["kind"]] += 1
        return dict(self.findings), dict(kinds)


def surface_text(gap):
    return f"{-gap:.1f} m"


def validate(job):
    root, name = job
    return name, District(root, name).run()


def main():
    ap = argparse.ArgumentParser(description="Prueft die geschriebenen Bezirke auf unsinnige Platzierungen.")
    ap.add_argument("--root", default=os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    ap.add_argument("--json", default=None)
    ap.add_argument("--limit", type=int, default=4, help="gezeigte Beispiele je Befund")
    ap.add_argument("--jobs", type=int, default=3)
    ap.add_argument("districts", nargs="*")
    args = ap.parse_args()
    results, total = {}, 0
    with ProcessPoolExecutor(max_workers=args.jobs) as pool:
        for name, (findings, kinds) in pool.map(validate, [(args.root, n) for n in args.districts or DISTRICTS]):
            results[name] = {"findings": findings, "landmarks": kinds}
            count = sum(len(v) for v in findings.values())
            total += count
            print(f"{name}: {count} Befunde; Wahrzeichen: {', '.join(f'{k} x{v}' for k, v in sorted(kinds.items()))}")
            for check, rows in sorted(findings.items()):
                print(f"  {check}: {len(rows)}")
                for row in rows[:args.limit]:
                    print(f"    {row}")
    if args.json:
        with open(args.json, "w", encoding="utf-8") as f:
            json.dump(results, f, indent=1)
    sys.exit(1 if total else 0)


if __name__ == "__main__":
    main()
