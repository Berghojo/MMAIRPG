"""Points the destructible houses of assets/districts/<id>.json at the buildings that stand there after a map rebuild and moves
event targets (their yards, assets/events/<id>.json) out of houses that now cover them.

Run: python -I tools/relink_district_houses.py [--write] [district ...]
A change of the street plan renames or moves lots; every house entry that no longer matches its building takes over the nearest free one."""

import argparse
import json
import math
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DISTRICTS = ("innenstadt", "industriebezirk", "hafenviertel", "dietiefe", "wissenschaftsbezirk", "aussenbezirk", "atoxic")
MOVED = 1.0
FARTHEST = 160.0
ROOF_RESERVE = 3.5
LEAST_FLOORS = 3
COVERED = 0.0
WALL_GAP = 1.5
SEARCH_STEP = 0.5
SEARCH_REACH = 24.0
SEARCH_DIRECTIONS = 24
HOUSE_CELL = 32.0
POINT = re.compile(r'"at": \[([-\d.]+), ([-\d.]+)\]')
HALF = re.compile(r'"half": \[([-\d.]+), ([-\d.]+)\]')


def centre(building):
    outline = building["outline"]
    return [sum(p[i] for p in outline) / len(outline) for i in (0, 1)]


def measured(building):
    a, b, c, _ = building["outline"]
    width, depth = math.dist(a, b) / 2, math.dist(b, c) / 2
    yaw = math.atan2(-(b[1] - a[1]), b[0] - a[0]) + math.pi
    return round(width, 2), round(depth, 2), round(math.remainder(yaw, 2 * math.pi), 2)


def matches(house, building):
    return building is not None and math.dist(centre(building), house["at"]) <= MOVED


def successors(plan, buildings):
    houses = [s for s in plan["structures"] if "building" in s and not s["building"].startswith("prop_")]
    by_name = {b["name"]: b for b in buildings}
    lost = [h for h in houses if not matches(h, by_name.get(h["building"]))]
    taken = {h["building"] for h in houses if h not in lost}
    pairs = sorted(((math.dist(centre(b), h["at"]), h["id"], b["name"]) for h in lost for b in buildings
                    if b["use"] != "hall" and b["floors"] >= LEAST_FLOORS and b["name"] not in taken
                    and math.dist(centre(b), h["at"]) < FARTHEST))
    found = {}
    for _, house, building in pairs:
        if house not in found and building not in taken:
            found[house] = by_name[building]
            taken.add(building)
    return {h["id"]: found.get(h["id"]) for h in lost}


def fitted(value, old, new):
    beyond = abs(value) - old
    return math.copysign(new + beyond if beyond > 0 else abs(value) * new / old, value)


def rewritten(block, house, building):
    width, depth, yaw = measured(building)
    old_width, old_depth = house["half"]
    head, pieces = block[:block.index('"ruin"')], block[block.index('"ruin"'):]
    pieces, *yard = re.split(r'(?="yard")', pieces, maxsplit=1)
    x, z = centre(building)
    head = re.sub(r'"building": "[^"]*"', f'"building": "{building["name"]}"', head)
    head = POINT.sub(f'"at": [{x:.2f}, {z:.2f}]', head, count=1)
    head = HALF.sub(f'"half": [{width}, {depth}]', head, count=1)
    for key, value in (("yaw", yaw), ("base", round(building["baseY"], 2)), ("roof", round(building["roofY"] + ROOF_RESERVE, 2)),
                       ("reach", max(width, depth))):
        head = re.sub(rf'"{key}": [-\d.]+', f'"{key}": {value}', head, count=1)
    pieces = POINT.sub(lambda m: f'"at": [{round(fitted(float(m[1]), old_width, width), 2)}, {round(fitted(float(m[2]), old_depth, depth), 2)}]', pieces)
    pieces = HALF.sub(lambda m: f'"half": [{round(float(m[1]) * width / old_width, 2)}, {round(float(m[2]) * depth / old_depth, 2)}]', pieces)
    if yard:
        dx, dz = x - house["at"][0], z - house["at"][1]
        yard = [POINT.sub(lambda m: f'"at": [{float(m[1]) + dx:.1f}, {float(m[2]) + dz:.1f}]', yard[0], count=1)]
    return head + pieces + "".join(yard)


class Houses:
    def __init__(self, buildings):
        self.cells = {}
        for b in buildings:
            outline = b["outline"]
            xs, zs = [p[0] for p in outline], [p[1] for p in outline]
            for ix in range(int((min(xs) - WALL_GAP) // HOUSE_CELL), int((max(xs) + WALL_GAP) // HOUSE_CELL) + 1):
                for iz in range(int((min(zs) - WALL_GAP) // HOUSE_CELL), int((max(zs) + WALL_GAP) // HOUSE_CELL) + 1):
                    self.cells.setdefault((ix, iz), []).append(outline)

    def gap(self, x, z):
        """Metres to the nearest wall, negative inside a house."""
        return min((distance_to(outline, x, z) for outline in self.cells.get((int(x // HOUSE_CELL), int(z // HOUSE_CELL)), ())), default=math.inf)

    def free_spot(self, x, z):
        for ring in range(1, int(SEARCH_REACH / SEARCH_STEP) + 1):
            for k in range(SEARCH_DIRECTIONS):
                turn = 2 * math.pi * k / SEARCH_DIRECTIONS
                px, pz = x + math.sin(turn) * ring * SEARCH_STEP, z + math.cos(turn) * ring * SEARCH_STEP
                if self.gap(px, pz) >= WALL_GAP:
                    return px, pz
        return None


def distance_to(outline, x, z):
    inside, nearest = False, math.inf
    for (x0, z0), (x1, z1) in zip(outline, outline[1:] + outline[:1]):
        if (z0 > z) != (z1 > z) and x < (x1 - x0) * (z - z0) / (z1 - z0) + x0:
            inside = not inside
        along = ((x - x0) * (x1 - x0) + (z - z0) * (z1 - z0)) / ((x1 - x0) ** 2 + (z1 - z0) ** 2)
        along = max(0.0, min(1.0, along))
        nearest = min(nearest, math.dist((x, z), (x0 + along * (x1 - x0), z0 + along * (z1 - z0))))
    return -nearest if inside else nearest


def uncover(text, sites, houses):
    """Moves every target of these sites that lies in a house to the nearest open ground."""
    moved = 0
    for site in {json.dumps(s): s for s in sites}.values():
        cleared = json.loads(json.dumps(site))
        for key in ("entries", "objectives"):
            for spot in cleared.get(key, ()):
                x, z = site["at"][0] + spot[0], site["at"][1] + spot[1]
                free = houses.free_spot(x, z) if houses.gap(x, z) < COVERED else None
                if free:
                    spot[:] = [round(free[0] - site["at"][0], 1), round(free[1] - site["at"][1], 1)]
                    moved += 1
        if cleared != site:
            assert json.dumps(site) in text, site
            text = text.replace(json.dumps(site), json.dumps(cleared))
    return text, moved


def clear_events(district, houses, write):
    path = os.path.join(ROOT, "assets", "events", f"{district}.json")
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    text, moved = uncover(text, [s for e in json.loads(text)["events"] for s in e.get("sites", ())], houses)
    print(f"{district}: {moved} Ereignisziele aus Haeusern geholt")
    if write and moved:
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(text)


def relink(district, write):
    path = os.path.join(ROOT, "assets", "districts", f"{district}.json")
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    plan = json.loads(text)
    with open(os.path.join(ROOT, "assets", "maps", district, "scene.json"), encoding="utf-8") as f:
        buildings = json.load(f)["buildings"]
    houses = {s["id"]: s for s in plan["structures"]}
    moved = successors(plan, buildings)
    for house, building in moved.items():
        if building is None:
            print(f"  {house}: kein Gebaeude in der Naehe")
            continue
        start = text.index(f'"id": "{house}"')
        following = re.search(r'\n    \{\n      "id": |\n  \]', text[start:])
        end = start + following.start()
        text = text[:start] + rewritten(text[start:end], houses[house], building) + text[end:]
        print(f"  {house}: {houses[house]['building']} -> {building['name']}, {math.dist(centre(building), houses[house]['at']):.1f} m")
    houses = Houses(buildings)
    text, cleared = uncover(text, [s["yard"] for s in json.loads(text)["structures"] if "yard" in s], houses)
    print(f"{district}: {len(moved)} Haeuser neu zugeordnet, {cleared} Hofziele aus Haeusern geholt")
    clear_events(district, houses, write)
    if write and (moved or cleared):
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(text)


def main():
    parser = argparse.ArgumentParser(description="Ordnet zerstoerbare Haeuser nach einem Kartenbau neu zu.")
    parser.add_argument("--write", action="store_true")
    parser.add_argument("districts", nargs="*")
    options = parser.parse_args()
    for district in options.districts or DISTRICTS:
        relink(district, options.write)


if __name__ == "__main__":
    main()
