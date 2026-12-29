"""Measures how far every titan reaches at each height and lists every building it touches on its way as destructible.

Run: python -I tools/titan_outline.py [--write] [district ...]
Writes `colossus.outline` ([[metres from its middle, lowest height it occupies from there outwards], ...]) and adds the missing houses to `structures`.
Houses within reach of an attack from any stop of the route are listed too: whatever an attack crosses falls.
Run it again after a titan model, a route, the reach of an attack or a map has changed."""

import argparse
import json
import math
import os
import re
import struct
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DISTRICTS = ("innenstadt", "industriebezirk", "hafenviertel", "dietiefe", "wissenschaftsbezirk", "aussenbezirk", "atoxic")
RING = 4.0
SWING_OUT, SWING_DOWN = 3.0, 7.0
FOOT_HEIGHT = 0.0
ROUTE_STEP = 3.0
LEAST_HEIGHT = 5.0
CELL = 9.4
SCAFFOLD_BAY = 6.0
WRECK_TURN = 3.7
PROP_RECORD = struct.Struct("<HBB10fi3bx")
MONUMENT_HEIGHT = 12.0
NO_MONUMENTS = ("airship", "tree", "cypress", "conifer")


def positions(model):
    with open(os.path.join(ROOT, "assets", "models", model + ".glb"), "rb") as f:
        data = f.read()
    size = struct.unpack("<I", data[12:16])[0]
    doc, blob = json.loads(data[20:20 + size]), data[20 + size + 8:]
    for mesh in doc["meshes"]:
        for primitive in mesh["primitives"]:
            a = doc["accessors"][primitive["attributes"]["POSITION"]]
            view = doc["bufferViews"][a["bufferView"]]
            start, stride = view.get("byteOffset", 0) + a.get("byteOffset", 0), view.get("byteStride", 12)
            for k in range(0, a["count"], 3):
                yield struct.unpack_from("<3f", blob, start + k * stride)


def outline(titan):
    legs, joints, lowest = titan["legs"], {}, {}

    def mark(radius, height):
        ring = int(radius / RING)
        lowest[ring] = min(lowest.get(ring, 1e9), height)

    for piece in titan["figure"]:
        base = joints.get(piece.get("parent"), (0.0, legs["hip"], 0.0))
        at = [base[i] + piece.get("at", [0, 0, 0])[i] for i in range(3)]
        joints[piece["id"]], scale = at, piece.get("scale", 1.0)
        acts = piece.get("parent") is not None
        for x, y, z in positions(piece["model"]):
            radius, height = math.hypot(at[0] + x * scale, at[2] + z * scale), at[1] + y * scale
            mark(radius + (SWING_OUT if acts else 0.0), max(0.0, height - (SWING_DOWN if acts else 0.0)))
    if not legs.get("glides"):
        for x, z in legs["stance"]:
            for ring in range(int((math.hypot(x, z) + legs["foot"]) / RING) + 1):
                mark(ring * RING, FOOT_HEIGHT)
    rings, least = [], 1e9
    for ring in range(max(lowest), -1, -1):
        least = min(least, lowest.get(ring, 1e9))
        rings.append([round((ring + 1) * RING, 1), round(least, 1)])
    kept = []
    for reach, height in rings:
        if not kept or height < kept[-1][1] - 0.5:
            kept.append([reach, height])
    return kept[::-1]


def distance(point, polygon):
    inside, best = False, 1e9
    for (ax, az), (bx, bz) in zip(polygon, polygon[1:] + polygon[:1]):
        if (az > point[1]) != (bz > point[1]) and point[0] < (bx - ax) * (point[1] - az) / (bz - az) + ax:
            inside = not inside
        dx, dz = bx - ax, bz - az
        t = max(0.0, min(1.0, ((point[0] - ax) * dx + (point[1] - az) * dz) / max(1e-9, dx * dx + dz * dz)))
        best = min(best, math.hypot(point[0] - ax - t * dx, point[1] - az - t * dz))
    return 0.0 if inside else best


def monuments(district, scene):
    """Landmarks placed as single props, in the shape of `buildings`: they fall like houses."""
    with open(os.path.join(ROOT, "assets", "maps", district, "props.bin"), "rb") as f:
        records = zlib.decompress(f.read()[8:])
    boxes, found = {}, {}
    for r in PROP_RECORD.iter_unpack(records):
        piece = scene["propTable"][r[0]]
        name = os.path.splitext(os.path.basename(piece))[0]
        if "/kit/any/prop_" not in piece or r[13] >= 0 or name[5:].startswith(NO_MONUMENTS):
            continue
        if piece not in boxes:
            points = list(positions(piece[len("models/"):-len(".glb")]))
            boxes[piece] = [(min(p[i] for p in points), max(p[i] for p in points)) for i in range(3)]
        (x0, x1), (y0, y1), (z0, z1) = boxes[piece]
        (x, y, z), yaw, (sx, sy, sz) = r[3:6], r[6], r[7:10]
        if y1 * sy < MONUMENT_HEIGHT:
            continue
        c, s = math.cos(yaw), math.sin(yaw)
        corners = [(x + px * sx * c + pz * sz * s, z - px * sx * s + pz * sz * c) for px, pz in ((x0, z0), (x1, z0), (x1, z1), (x0, z1))]
        found.setdefault(name, []).append({"name": name, "outline": corners, "baseY": y, "roofY": y + y1 * sy})
    return [standing[0] for standing in found.values() if len(standing) == 1]


def stations(route):
    nodes = {n["id"]: n["at"] for n in route["nodes"]}
    points = [tuple(at) for at in nodes.values()]
    for edge in route["edges"]:
        if edge.get("via") == "portal":
            continue
        line = [nodes[edge["from"]], *edge.get("way", []), nodes[edge["to"]]]
        for a, b in zip(line, line[1:]):
            steps = max(1, int(math.dist(a, b) / ROUTE_STEP))
            points += [(a[0] + (b[0] - a[0]) * k / steps, a[1] + (b[1] - a[1]) * k / steps) for k in range(steps)]
    return points


def touches(rings, away, height):
    return any(away < reach and height > above for reach, above in rings)


def touched(titan, rings, buildings):
    points, widest = stations(titan["route"]), max(reach for reach, _ in rings)
    stops, far = [n["at"] for n in titan["route"]["nodes"]], max(a.get("reach", 0.0) for a in titan["attacks"])
    for b in buildings:
        polygon = [tuple(p) for p in b["outline"]]
        x, z = polygon[0]
        size = max(math.dist(polygon[0], p) for p in polygon)
        near = [p for p in points if math.hypot(p[0] - x, p[1] - z) < widest + size]
        shot = any(distance(p, polygon) < far for p in stops if math.hypot(p[0] - x, p[1] - z) < far + size)
        height = b["roofY"] - b["baseY"]
        if height >= LEAST_HEIGHT and (shot or any(touches(rings, distance(p, polygon), height) for p in near)):
            yield b


def spread(half, count):
    return [-half + 2 * half * (k + 0.5) / count for k in range(count)]


def r2(value):
    return round(value, 2)


def house_entry(name, building):
    (ax, az), (bx, bz), (cx, cz) = building["outline"][:3]
    half = math.dist((ax, az), (bx, bz)) / 2, math.dist((bx, bz), (cx, cz)) / 2
    at = [sum(p[i] for p in building["outline"]) / len(building["outline"]) for i in (0, 1)]
    yaw = math.remainder(math.atan2(-(bz - az), bx - ax) + math.pi, 2 * math.pi)
    counts = [max(1, math.ceil(2 * h / CELL)) for h in half]
    cell = 0.889 * min(half[0] / counts[0], half[1] / counts[1])
    spots = [(x, z) for x in spread(half[0], counts[0]) for z in spread(half[1], counts[1])]
    ruin = [{"at": [r2(x), r2(z)], "half": [r2(cell * share)] * 2, "height": height} for x, z in spots for share, height in ((1.0, 0.45), (0.5, 0.85))]
    ruin += [{"at": [r2(0.95 * sx * half[0]), r2(0.95 * sz * half[1])], "half": [0.5, 0.5], "height": 3.5} for sx in (-1, 1) for sz in (-1, 1)]
    rubble = [{"model": f"structures/house_rubble_{'roof' if k % 2 else 'wall'}", "at": [r2(x), r2(z)], "yaw": round(math.remainder(-3.1 + WRECK_TURN * k, 2 * math.pi), 1), "scale": r2(cell / 2.4)}
              for k, (x, z) in enumerate(spots)]
    bays = [max(1, math.ceil(2 * h / SCAFFOLD_BAY)) for h in half]
    scaffold = [{"model": "structures/house_scaffold", "at": [r2(x), r2(side * (half[1] + 1.88))], "yaw": 0, "scale": 1.25} for side in (1, -1) for x in spread(half[0], bays[0])]
    return {"id": name, "name": "Wahrzeichen" if building["name"].startswith("prop_") else "Wohnhaus", "building": building["name"], "at": [r2(v) for v in at], "half": [r2(h) for h in half], "yaw": r2(yaw), "base": r2(building["baseY"]),
            "roof": r2(building["roofY"] + 3.5), "integrity": 100, "reach": r2(max(half)), "ruin": ruin, "rubble": rubble, "scaffold": scaffold, "kind": "nebenhaus"}


def list_end(text, key):
    """Where the last entry of the top-level list `key` ends."""
    start = re.search(rf'^  "{key}": (?=\[)', text, re.M).end()
    _, end = json.JSONDecoder().raw_decode(text, start)
    return len(text[:end - 1].rstrip())


def update(district, write):
    path = os.path.join(ROOT, "assets", "districts", district + ".json")
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    plan = json.loads(text)
    with open(os.path.join(ROOT, "assets", "maps", district, "scene.json"), encoding="utf-8") as f:
        scene = json.load(f)
    buildings = scene["buildings"] + monuments(district, scene)
    titan, known = plan["colossus"], {s["building"] for s in plan["structures"] if "building" in s}
    rings = outline(titan)
    hit = list(touched(titan, rings, buildings))
    fresh = [b for b in hit if b["name"] not in known]
    print(f"{district}: Umriss {rings}, beruehrt {len(hit)} Haeuser, davon neu {len(fresh)}, {len(plan['structures']) + len(fresh)} Bauwerke")
    if not write:
        return
    line = f'"outline": {json.dumps(rings)}'
    if '"outline": [[' in text:
        text = re.sub(r'"outline": \[\[.*?\]\]', line, text, count=1)
    else:
        text = re.sub(r'("girth": [\d.]+)', lambda m: f"{m[1]},\n    {line}", text, count=1)
    if fresh:
        number = sum(s["id"].startswith("gasse_") for s in plan["structures"])
        added = "".join(f",\n    {json.dumps(house_entry(f'gasse_{number + k:03}', b), ensure_ascii=False)}" for k, b in enumerate(fresh))
        end = list_end(text, "structures")
        text = text[:end] + added + text[end:]
    json.loads(text)
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(text)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("districts", nargs="*")
    parser.add_argument("--write", action="store_true")
    options = parser.parse_args()
    for district in options.districts or DISTRICTS:
        update(district, options.write)


if __name__ == "__main__":
    main()
