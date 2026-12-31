"""Where world events, raids and titan fights take place (assets/events, assets/districts): decoration leaves these spots free."""

import json
import math
import os

from . import ROOT

EVENT_SPOT_CLEARING = 4.5
STRUCTURE_CLEARING = 3.0
TITAN_FIELD_CLEARING = 22.0
TITAN_PART_CLEARING = 6.0
CELL = 24.0


def _load(folder, district):
    path = os.path.join(ROOT, "assets", folder, f"{district}.json")
    if not os.path.exists(path):
        return {}
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def _site_spots(site):
    x, z = site["at"]
    yield x, z, EVENT_SPOT_CLEARING
    for key in ("entries", "objectives", "path"):
        for dx, dz in site.get(key, ()):
            yield x + dx, z + dz, EVENT_SPOT_CLEARING


def stage_spots(district):
    """(x, z, radius) of every spot at which something happens. Event places with fixtures were chosen after the finished map
    (tools/place_events.py) and may not push away the very things they belong to."""
    for event in _load("events", district).get("events", ()):
        for site in event.get("sites", ()):
            if "fixtures" in site:
                continue
            yield from _site_spots(site)
    plan = _load("districts", district)
    for structure in plan.get("structures", ()):
        if "building" not in structure:
            yield (*structure["at"], structure["reach"] + STRUCTURE_CLEARING)
        if "yard" in structure:
            yield from _site_spots(structure["yard"])
    for node in plan.get("colossus", {}).get("route", {}).get("nodes", ()):
        yield (*node["field"], TITAN_FIELD_CLEARING)
        for part in node.get("parts", ()):
            yield (*part, TITAN_PART_CLEARING)


class Stages:
    def __init__(self, district):
        self.cells = {}
        for x, z, radius in stage_spots(district):
            for ix in range(math.floor((x - radius) / CELL), math.floor((x + radius) / CELL) + 1):
                for iz in range(math.floor((z - radius) / CELL), math.floor((z + radius) / CELL) + 1):
                    self.cells.setdefault((ix, iz), []).append((x, z, radius))

    def occupied(self, x, z):
        cell = (math.floor(x / CELL), math.floor(z / CELL))
        return any(math.hypot(x - sx, z - sz) < radius for sx, sz, radius in self.cells.get(cell, ()))
