#!/usr/bin/env python3
"""Authors and validates hand-placed Aetherhaven district and nature hamlet layouts (assets/layouts/*.json)."""
import json
import math
import os


GROUND_STOREY = 4.4
STOREY = 3.5


def make_street_grid(lines_x, lines_z, widths_x, widths_z, sidewalks_x, sidewalks_z, trams_x, trams_z, inner):
    x0, z0, x1, z1 = inner
    streets = []
    for pos, w, sw, tr in zip(lines_x, widths_x, sidewalks_x, trams_x):
        kind = "Ring" if abs(pos - x0) < 12 or abs(pos - x1) < 12 else ("Avenue" if w >= 15 else "Street")
        streets.append({"x0": pos - w * 0.5, "z0": z0, "x1": pos + w * 0.5, "z1": z1,
                        "kind": kind, "alongX": False, "sidewalk": sw, "tram": tr})
    for pos, w, sw, tr in zip(lines_z, widths_z, sidewalks_z, trams_z):
        kind = "Ring" if abs(pos - z0) < 12 or abs(pos - z1) < 12 else ("Avenue" if w >= 15 else "Street")
        streets.append({"x0": x0, "z0": pos - w * 0.5, "x1": x1, "z1": pos + w * 0.5,
                        "kind": kind, "alongX": True, "sidewalk": sw, "tram": tr})
    return streets


def make_blocks(lines_x, lines_z, widths_x, widths_z):
    blocks = []
    for j in range(len(lines_z) - 1):
        bz0 = lines_z[j] + widths_z[j] * 0.5
        bz1 = lines_z[j + 1] - widths_z[j + 1] * 0.5
        for i in range(len(lines_x) - 1):
            bx0 = lines_x[i] + widths_x[i] * 0.5
            bx1 = lines_x[i + 1] - widths_x[i + 1] * 0.5
            blocks.append({"i": i, "j": j, "x0": bx0, "z0": bz0, "x1": bx1, "z1": bz1, "kind": "Perimeter"})
    return blocks


def subdivide_row_block(blk, count_x, count_z, gap=2.4, margin=0.0, kind="Tenement", roof="Mansard",
                        storeys=4, style=0, turrets=0, spire=False, chimneys=1):
    x0 = blk["x0"] + margin
    z0 = blk["z0"] + margin
    x1 = blk["x1"] - margin
    z1 = blk["z1"] - margin
    w = (x1 - x0 - gap * (count_x - 1)) / count_x
    d = (z1 - z0 - gap * (count_z - 1)) / count_z
    out = []
    for j in range(count_z):
        for i in range(count_x):
            rx0 = x0 + i * (w + gap)
            rz0 = z0 + j * (d + gap)
            rx1 = rx0 + w
            rz1 = rz0 + d
            st = storeys[(i + j * count_x) % len(storeys)] if isinstance(storeys, (list, tuple)) else storeys
            rf = roof[(i + j * count_x) % len(roof)] if isinstance(roof, (list, tuple)) else roof
            stl = (style + i * 3 + j) % 4
            sm = 0
            if j == 0:
                sm |= 1
            if i == count_x - 1:
                sm |= 2
            if j == count_z - 1:
                sm |= 4
            if i == 0:
                sm |= 8
            out.append({
                "x0": round(rx0, 2), "z0": round(rz0, 2), "x1": round(rx1, 2), "z1": round(rz1, 2),
                "kind": kind, "roof": rf, "storeys": st, "style": stl,
                "ridgeAlongX": w >= d, "chimneys": chimneys, "turrets": turrets,
                "spire": spire, "tower": 0.0, "clock": False, "street": sm,
                "height": round(GROUND_STOREY + max(0, st - 1) * STOREY, 2),
            })
    return out


def add_perimeter_lamps(streets, plaza, dungeon_rect, props, step=22.0):
    for s in streets:
        if s["sidewalk"] <= 0:
            continue
        along_x = s["alongX"]
        lo = s["x0"] if along_x else s["z0"]
        hi = s["x1"] if along_x else s["z1"]
        c = 0.5 * (s["z0"] + s["z1"]) if along_x else 0.5 * (s["x0"] + s["x1"])
        hw = 0.5 * ((s["z1"] - s["z0"]) if along_x else (s["x1"] - s["x0"]))
        for side in (-1, 1):
            across = side * (hw - s["sidewalk"] + 0.55)
            t = 12.0 if side < 0 else 22.0
            while t < (hi - lo) - 10.0:
                x = lo + t if along_x else c + across
                z = c + across if along_x else lo + t
                t += step
                if overlaps_rect(x, z, 1.0, plaza) or overlaps_rect(x, z, 1.0, dungeon_rect):
                    continue
                if any(overlaps_rect(x, z, 1.0, (st["x0"], st["z0"], st["x1"], st["z1"])) for st in streets if st is not s and st["alongX"] != along_x):
                    continue
                yaw = (0.0 if side < 0 else math.pi) if along_x else (math.pi * 0.5 if side < 0 else -math.pi * 0.5)
                props.append({"kind": "GasLamp", "x": round(x, 2), "yOffset": 0.08, "z": round(z, 2),
                              "yaw": round(yaw, 4), "scale": 1.0, "radius": 0.2})


def add_tram_stops(streets, plaza, dungeon_rect, props):
    for s in streets:
        if not s["tram"] or s["sidewalk"] <= 0:
            continue
        along_x = s["alongX"]
        lo = s["x0"] if along_x else s["z0"]
        hi = s["x1"] if along_x else s["z1"]
        c = 0.5 * (s["z0"] + s["z1"]) if along_x else 0.5 * (s["x0"] + s["x1"])
        hw = 0.5 * ((s["z1"] - s["z0"]) if along_x else (s["x1"] - s["x0"]))
        span = hi - lo
        side = -1
        for frac in (0.18, 0.48, 0.78):
            t = span * frac
            across = side * (hw - s["sidewalk"] + 0.65)
            x = lo + t if along_x else c + across
            z = c + across if along_x else lo + t
            side = -side
            if overlaps_rect(x, z, 2.0, plaza) or overlaps_rect(x, z, 2.5, dungeon_rect):
                continue
            if any(overlaps_rect(x, z, 2.5, (st["x0"], st["z0"], st["x1"], st["z1"])) for st in streets if st is not s and st["alongX"] != along_x):
                continue
            if any(math.hypot(p["x"] - x, p["z"] - z) < 4.5 for p in props):
                continue
            yaw = (0.0 if across < 0 else math.pi) if along_x else (math.pi * 0.5 if across < 0 else -math.pi * 0.5)
            props.append({"kind": "TramStop", "x": round(x, 2), "yOffset": 0.08, "z": round(z, 2),
                          "yaw": round(yaw, 4), "scale": 1.0, "radius": 0.9})


def overlaps_rect(x, z, pad, r):
    if r is None:
        return False
    return (x > r[0] - pad) and (x < r[2] + pad) and (z > r[1] - pad) and (z < r[3] + pad)


def rects_overlap(a, b, eps=0.01):
    return (a[0] < b[2] - eps) and (a[2] > b[0] + eps) and (a[1] < b[3] - eps) and (a[3] > b[1] + eps)


def build_base_district(name, theme, plateau, hero_fn):
    half = 220.0
    wall = 2.2
    inner = (-half, -half, half, half)
    bounds = (-half - wall, -half - wall, half + wall, half + wall)
    lines_x = [-215.0, -142.0, -68.0, 68.0, 142.0, 215.0]
    lines_z = [-215.0, -142.0, -68.0, 16.0, 134.0, 215.0]
    wx = [10.0, 11.0, 16.0, 16.0, 11.0, 10.0]
    wz = [10.0, 11.0, 12.0, 16.0, 12.0, 10.0]
    swx = [2.5, 2.5, 3.0, 3.0, 2.5, 2.5]
    swz = [2.5, 2.5, 2.5, 3.0, 2.5, 2.5]
    trx = [False, False, True, True, False, False]
    trz = [False, False, False, True, False, False]
    streets = make_street_grid(lines_x, lines_z, wx, wz, swx, swz, trx, trz, inner)
    blocks = make_blocks(lines_x, lines_z, wx, wz)

    gates = [
        {"x": 0.0, "z": -half - wall * 0.5, "yaw": 0.0, "width": 14.0},
        {"x": half + wall * 0.5, "z": 16.0, "yaw": round(math.pi * 0.5, 6), "width": 14.0},
        {"x": 0.0, "z": half + wall * 0.5, "yaw": 0.0, "width": 14.0},
        {"x": -half - wall * 0.5, "z": 16.0, "yaw": round(math.pi * 0.5, 6), "width": 14.0},
    ]

    props = []
    buildings = []
    bridges = []
    airships = []
    dungeon_site = {"x": 178.0, "z": -178.0, "yaw": math.pi, "area": [164.0, -192.0, 192.0, -164.0]}

    ctx = {
        "inner": inner, "bounds": bounds, "linesX": lines_x, "linesZ": lines_z,
        "streets": streets, "blocks": blocks, "buildings": buildings, "props": props,
        "bridges": bridges, "airships": airships, "gates": gates, "dungeonSite": dungeon_site,
    }
    plaza_rect = hero_fn(ctx)
    add_perimeter_lamps(streets, plaza_rect, dungeon_site["area"], props)
    add_tram_stops(streets, plaza_rect, dungeon_site["area"], props)

    out_blocks = [{"x0": b["x0"], "z0": b["z0"], "x1": b["x1"], "z1": b["z1"], "kind": b["kind"]} for b in blocks]
    data = {
        "name": name,
        "theme": theme,
        "bounds": list(bounds),
        "inner": list(inner),
        "plateau": plateau,
        "linesX": lines_x,
        "linesZ": lines_z,
        "streets": streets,
        "blocks": out_blocks,
        "buildings": buildings,
        "props": props,
        "bridges": bridges,
        "airships": airships,
        "gates": gates,
        "plaza": list(plaza_rect),
        "spawn": ctx.get("spawn", [0.0, 42.0]),
        "spawnYaw": ctx.get("spawnYaw", 0.0),
        "dungeonSite": ctx["dungeonSite"],
    }
    validate_layout(data)
    return data


def validate_layout(data):
    bnds = data["inner"]
    buildings = data["buildings"]
    streets = data["streets"]
    plaza = data["plaza"]
    ds = data["dungeonSite"]["area"]
    for idx, b in enumerate(buildings):
        r = (b["x0"], b["z0"], b["x1"], b["z1"])
        assert r[0] >= bnds[0] and r[1] >= bnds[1] and r[2] <= bnds[2] and r[3] <= bnds[3], f"out of bounds {idx}: {r}"
        assert (r[2] - r[0]) >= 6.5 and (r[3] - r[1]) >= 6.5, f"building {idx} too small: {r}"
        for st in streets:
            sr = (st["x0"], st["z0"], st["x1"], st["z1"])
            assert not rects_overlap(r, sr), f"building {idx} overlaps street {sr}"
        if data["theme"] != 5:
            assert not rects_overlap(r, plaza), f"building {idx} overlaps plaza {plaza}"
        assert not rects_overlap(r, ds), f"building {idx} overlaps dungeonSite {ds}"
        for j in range(idx + 1, len(buildings)):
            r2 = (buildings[j]["x0"], buildings[j]["z0"], buildings[j]["x1"], buildings[j]["z1"])
            assert not rects_overlap(r, r2), f"building {idx} overlaps building {j}"


def layout_innenstadt(ctx):
    blocks = ctx["blocks"]
    buildings = ctx["buildings"]
    props = ctx["props"]
    bridges = ctx["bridges"]
    airships = ctx["airships"]
    plaza = None
    for b in blocks:
        i, j = b["i"], b["j"]
        if i == 2 and j == 3:
            b["kind"] = "Plaza"
            plaza = (b["x0"], b["z0"], b["x1"], b["z1"])
            cx = 0.5 * (b["x0"] + b["x1"])
            cz = 0.5 * (b["z0"] + b["z1"])
            props.append({"kind": "HeroStatue", "x": cx, "yOffset": 0.08, "z": cz - 14.0, "yaw": 0.0, "scale": 1.15, "radius": 3.4})
            props.append({"kind": "ClockCitadel", "x": cx - 44.0, "yOffset": 0.08, "z": cz + 26.0, "yaw": 0.0, "scale": 1.0, "radius": 6.2})
            for sx in (-1.0, 1.0):
                for sz in (-1.0, 1.0):
                    props.append({"kind": "Banner", "x": cx + sx * 24.0, "yOffset": 0.08, "z": cz + sz * 32.0,
                                  "yaw": 0.0 if sx < 0 else math.pi, "scale": 1.1, "radius": 0.3})
                    props.append({"kind": "MarketStall", "x": cx + sx * 28.0, "yOffset": 0.08, "z": cz + sz * 14.0,
                                  "yaw": math.pi if sz > 0 else 0.0, "scale": 1.0, "radius": 1.4})
                    props.append({"kind": "Bench", "x": cx + sx * 12.0, "yOffset": 0.08, "z": cz + sz * 26.0,
                                  "yaw": 0.0 if sz < 0 else math.pi, "scale": 1.0, "radius": 0.6})
                    props.append({"kind": "GasLamp", "x": cx + sx * 18.0, "yOffset": 0.08, "z": cz + sz * 22.0,
                                  "yaw": 0.0, "scale": 1.0, "radius": 0.2})
        elif i == 2 and j == 4:
            b["kind"] = "Yard"
            cx = 0.5 * (b["x0"] + b["x1"])
            cz = 0.5 * (b["z0"] + b["z1"])
            props.append({"kind": "GrandCathedral", "x": cx, "yOffset": 0.08, "z": cz + 6.0, "yaw": math.pi, "scale": 1.0, "radius": 15.0})
            for sx in (-36.0, 36.0):
                props.append({"kind": "Banner", "x": cx + sx, "yOffset": 0.08, "z": cz - 24.0, "yaw": 0.0, "scale": 1.2, "radius": 0.3})
                props.append({"kind": "GasLamp", "x": cx + sx * 0.75, "yOffset": 0.08, "z": cz - 24.0, "yaw": 0.0, "scale": 1.0, "radius": 0.2})
        elif i == 4 and j == 0:
            b["kind"] = "Yard"
            ctx["dungeonSite"] = {"x": 178.0, "z": -178.0, "yaw": math.pi, "area": [162.0, -194.0, 194.0, -162.0]}
        else:
            dist_c = abs(i - 2) + abs(j - 3)
            roofs = ["Mansard", "Mansard", "Dome", "Gable"] if dist_c <= 2 else ["Mansard", "Gable", "Flat", "Gable"]
            st_list = [6, 5, 7, 5] if dist_c <= 2 else [4, 5, 3, 4]
            cx_n = 3 if (b["x1"] - b["x0"]) > 80 else 2
            cz_n = 2 if (b["z1"] - b["z0"]) > 55 else 1
            tur = 1 if (dist_c == 2 and j >= 3) else 0
            buildings.extend(subdivide_row_block(b, cx_n, cz_n, gap=3.2, margin=1.5, kind="Tenement",
                                                 roof=roofs, storeys=st_list, style=(i + j) % 4, turrets=tur, spire=False))

    # Grand Stone Viaducts & Triumphal Arches framing main vistas
    props.append({"kind": "StoneViaduct", "x": -68.0, "yOffset": 0.0, "z": -24.0, "yaw": math.pi * 0.5, "scale": 1.0, "radius": 2.0})
    props.append({"kind": "StoneViaduct", "x": 68.0, "yOffset": 0.0, "z": -24.0, "yaw": math.pi * 0.5, "scale": 1.0, "radius": 2.0})
    props.append({"kind": "TriumphalArch", "x": 0.0, "yOffset": 0.0, "z": 16.0, "yaw": 0.0, "scale": 1.0, "radius": 0.0})
    props.append({"kind": "TriumphalArch", "x": 0.0, "yOffset": 0.0, "z": 134.0, "yaw": 0.0, "scale": 1.0, "radius": 0.0})

    for ax, ay, az, ayaw in [(-95.0, 96.0, 130.0, 0.5), (105.0, 108.0, 115.0, -0.4), (15.0, 122.0, -110.0, 1.2),
                             (-125.0, 90.0, -60.0, 2.3), (120.0, 115.0, -20.0, -2.1)]:
        airships.append({"pos": [ax, ay, az], "yaw": ayaw, "seed": abs(int(ax * 17 + az * 31)) + 7})
    ctx["spawn"] = [0.0, 16.0]
    ctx["spawnYaw"] = 0.0
    return plaza


def layout_industriebezirk(ctx):
    blocks = ctx["blocks"]
    buildings = ctx["buildings"]
    props = ctx["props"]
    airships = ctx["airships"]
    plaza = None
    for b in blocks:
        i, j = b["i"], b["j"]
        if i == 2 and j == 2:
            b["kind"] = "Plaza"
            plaza = (b["x0"], b["z0"], b["x1"], b["z1"])
            cx = 0.5 * (b["x0"] + b["x1"])
            cz = 0.5 * (b["z0"] + b["z1"])
            props.append({"kind": "FoundryReactor", "x": cx, "yOffset": 0.08, "z": cz, "yaw": 0.0, "scale": 1.0, "radius": 12.0})
            for sx in (-34.0, 34.0):
                props.append({"kind": "PipeBridge", "x": cx + sx, "yOffset": 9.5, "z": cz, "yaw": math.pi * 0.5, "scale": 18.0, "radius": 0.0})
                props.append({"kind": "Crates", "x": cx + sx * 0.85, "yOffset": 0.08, "z": cz - 24.0, "yaw": 0.4, "scale": 1.2, "radius": 1.2})
                props.append({"kind": "MarketStall", "x": cx + sx * 0.55, "yOffset": 0.08, "z": cz - 24.0, "yaw": math.pi, "scale": 1.0, "radius": 1.4})
                props.append({"kind": "Bench", "x": cx + sx * 0.65, "yOffset": 0.08, "z": cz + 26.0, "yaw": 0.0, "scale": 1.0, "radius": 0.6})
        elif i == 4 and j == 0:
            b["kind"] = "Yard"
            ctx["dungeonSite"] = {"x": 178.0, "z": -178.0, "yaw": math.pi, "area": [162.0, -194.0, 194.0, -162.0]}
        elif (i in (1, 3) and j in (1, 2, 3)) or (i == 2 and j in (1, 3)):
            b["kind"] = "Factory"
            buildings.extend(subdivide_row_block(b, 2 if (b["x1"] - b["x0"]) > 80 else 1, 1, gap=6.0, margin=4.0,
                                                 kind="Factory", roof="Sawtooth", storeys=3, style=1, chimneys=2))
            cx = 0.5 * (b["x0"] + b["x1"])
            props.append({"kind": "Chimney", "x": cx - 8.0, "yOffset": 0.0, "z": b["z1"] - 3.0, "yaw": 0.0, "scale": 19.0, "radius": 1.8})
        else:
            cx_n = 3 if (b["x1"] - b["x0"]) > 80 else 2
            buildings.extend(subdivide_row_block(b, cx_n, 2 if (b["z1"] - b["z0"]) > 55 else 1, gap=2.8, margin=1.5,
                                                 kind="Tenement", roof=["Gable", "Flat", "Mansard"], storeys=[4, 5, 3], style=2, chimneys=2))
    props.append({"kind": "StoneViaduct", "x": 0.0, "yOffset": 0.0, "z": -68.0, "yaw": 0.0, "scale": 1.0, "radius": 2.0})
    props.append({"kind": "StoneViaduct", "x": 0.0, "yOffset": 0.0, "z": 134.0, "yaw": 0.0, "scale": 1.0, "radius": 2.0})
    for ax, ay, az, ayaw in [(-75.0, 92.0, 75.0, 0.2), (88.0, 110.0, -65.0, 1.9), (-25.0, 125.0, -135.0, -0.8), (110.0, 88.0, 120.0, 2.7)]:
        airships.append({"pos": [ax, ay, az], "yaw": ayaw, "seed": abs(int(ax * 13 + az * 29)) + 19})
    ctx["spawn"] = [0.0, -52.0]
    ctx["spawnYaw"] = 0.0
    return plaza


def layout_hafenviertel(ctx):
    blocks = ctx["blocks"]
    buildings = ctx["buildings"]
    props = ctx["props"]
    airships = ctx["airships"]
    plaza = None
    for b in blocks:
        i, j = b["i"], b["j"]
        if i == 2 and j == 4:
            b["kind"] = "Plaza"
            plaza = (b["x0"], b["z0"], b["x1"], b["z1"])
            cx = 0.5 * (b["x0"] + b["x1"])
            cz = 0.5 * (b["z0"] + b["z1"])
            props.append({"kind": "ClockCitadel", "x": cx - 32.0, "yOffset": 0.08, "z": cz, "yaw": 0.0, "scale": 1.0, "radius": 6.2})
            props.append({"kind": "HarborCrane", "x": cx + 22.0, "yOffset": 0.08, "z": cz + 12.0, "yaw": math.pi * 0.25, "scale": 1.0, "radius": 2.4})
            props.append({"kind": "DrydockGantry", "x": cx + 4.0, "yOffset": 0.08, "z": cz + 8.0, "yaw": 0.0, "scale": 0.9, "radius": 2.0})
            for sx in (-16.0, 16.0):
                props.append({"kind": "MarketStall", "x": cx + sx, "yOffset": 0.08, "z": cz - 14.0, "yaw": 0.0, "scale": 1.0, "radius": 1.4})
                props.append({"kind": "Bench", "x": cx + sx * 0.7, "yOffset": 0.08, "z": cz - 24.0, "yaw": math.pi, "scale": 1.0, "radius": 0.6})
        elif i == 4 and j == 0:
            b["kind"] = "Yard"
            ctx["dungeonSite"] = {"x": 178.0, "z": -178.0, "yaw": math.pi, "area": [162.0, -194.0, 194.0, -162.0]}
        elif j == 4:
            b["kind"] = "Factory"
            buildings.extend(subdivide_row_block(b, 2 if (b["x1"] - b["x0"]) > 80 else 1, 1, gap=5.0, margin=3.5,
                                                 kind="Factory", roof="Gable", storeys=2, style=0, chimneys=1))
        else:
            cx_n = 3 if (b["x1"] - b["x0"]) > 80 else 2
            buildings.extend(subdivide_row_block(b, cx_n, 2 if (b["z1"] - b["z0"]) > 55 else 1, gap=2.8, margin=1.5,
                                                 kind="Tenement", roof=["Gable", "Mansard", "Flat"], storeys=[3, 4, 5], style=3, chimneys=1))

    z_edge = 220.0
    for k in range(4):
        px = -150.0 + k * 100.0
        props.append({"kind": "PierDeck", "x": px, "yOffset": 0.0, "z": z_edge, "yaw": 0.0, "scale": 1.0, "radius": 0.0})
        props.append({"kind": "HarborCrane", "x": px + 18.0, "yOffset": 0.0, "z": z_edge - 4.0, "yaw": math.pi * 0.5, "scale": 1.0, "radius": 2.2})
        props.append({"kind": "HarborShip", "x": px + (12.0 if k % 2 == 0 else -14.0), "yOffset": -4.2, "z": z_edge + (32.0 if k % 2 == 0 else 58.0),
                      "yaw": 0.15 if k % 2 == 0 else math.pi - 0.12, "scale": 1.0, "radius": 0.0})
    for ax, ay, az, ayaw in [(-85.0, 95.0, 80.0, 0.4), (95.0, 115.0, 140.0, -0.5), (10.0, 105.0, -90.0, 1.4), (-110.0, 100.0, -40.0, -2.0)]:
        airships.append({"pos": [ax, ay, az], "yaw": ayaw, "seed": abs(int(ax * 23 + az * 11)) + 31})
    ctx["spawn"] = [0.0, 140.0]
    ctx["spawnYaw"] = 0.0
    return plaza


def layout_dietiefe(ctx):
    blocks = ctx["blocks"]
    buildings = ctx["buildings"]
    props = ctx["props"]
    bridges = ctx["bridges"]
    airships = ctx["airships"]
    plaza = None
    for b in blocks:
        i, j = b["i"], b["j"]
        if i == 2 and j == 2:
            b["kind"] = "Plaza"
            plaza = (b["x0"], b["z0"], b["x1"], b["z1"])
            cx = 0.5 * (b["x0"] + b["x1"])
            cz = 0.5 * (b["z0"] + b["z1"])
            props.append({"kind": "Monument", "x": cx, "yOffset": 0.08, "z": cz, "yaw": 0.0, "scale": 1.2, "radius": 3.4})
            for sx in (-20.0, 20.0):
                for sz in (-20.0, 20.0):
                    props.append({"kind": "MarketStall", "x": cx + sx, "yOffset": 0.08, "z": cz + sz * 0.6, "yaw": math.pi if sz > 0 else 0.0, "scale": 1.0, "radius": 1.4})
                    props.append({"kind": "Banner", "x": cx + sx * 1.4, "yOffset": 0.08, "z": cz + sz * 1.2, "yaw": 0.0, "scale": 1.0, "radius": 0.3})
                    props.append({"kind": "Bench", "x": cx + sx * 0.5, "yOffset": 0.08, "z": cz + sz * 1.2, "yaw": 0.0, "scale": 1.0, "radius": 0.6})
        elif i == 4 and j == 0:
            b["kind"] = "Yard"
            ctx["dungeonSite"] = {"x": 178.0, "z": -178.0, "yaw": math.pi, "area": [162.0, -194.0, 194.0, -162.0]}
        else:
            cx_n = 3 if (b["x1"] - b["x0"]) > 80 else 2
            cz_n = 2 if (b["z1"] - b["z0"]) > 55 else 1
            buildings.extend(subdivide_row_block(b, cx_n, cz_n, gap=2.5, margin=1.2, kind="Tenement",
                                                 roof=["Flat", "Gable", "Mansard"], storeys=[6, 7, 8, 6], style=1, chimneys=2))
    props.append({"kind": "StoneViaduct", "x": -68.0, "yOffset": 0.0, "z": -104.0, "yaw": math.pi * 0.5, "scale": 1.0, "radius": 2.0})
    props.append({"kind": "StoneViaduct", "x": 68.0, "yOffset": 0.0, "z": 74.0, "yaw": math.pi * 0.5, "scale": 1.0, "radius": 2.0})
    for z in (-108.0, -32.0, 72.0):
        bridges.append({"a": [-147.5, GROUND_STOREY + 4 * STOREY + 4.5, z], "b": [-136.5, GROUND_STOREY + 4 * STOREY + 4.5, z]})
        bridges.append({"a": [136.5, GROUND_STOREY + 4 * STOREY + 4.5, z], "b": [147.5, GROUND_STOREY + 4 * STOREY + 4.5, z]})
    for ax, ay, az, ayaw in [(-55.0, 105.0, 65.0, 0.7), (70.0, 118.0, -70.0, -1.3)]:
        airships.append({"pos": [ax, ay, az], "yaw": ayaw, "seed": abs(int(ax * 7 + az * 19)) + 41})
    ctx["spawn"] = [0.0, -52.0]
    ctx["spawnYaw"] = 0.0
    return plaza


def layout_wissenschaftsbezirk(ctx):
    blocks = ctx["blocks"]
    buildings = ctx["buildings"]
    props = ctx["props"]
    airships = ctx["airships"]
    plaza = None
    for b in blocks:
        i, j = b["i"], b["j"]
        if i == 2 and j == 2:
            b["kind"] = "Plaza"
            plaza = (b["x0"], b["z0"], b["x1"], b["z1"])
            cx = 0.5 * (b["x0"] + b["x1"])
            cz = 0.5 * (b["z0"] + b["z1"])
            props.append({"kind": "AetherOrrery", "x": cx, "yOffset": 0.08, "z": cz, "yaw": 0.0, "scale": 1.25, "radius": 4.2})
            for sx in (-28.0, 28.0):
                for sz in (-22.0, 22.0):
                    props.append({"kind": "Banner", "x": cx + sx, "yOffset": 0.08, "z": cz + sz, "yaw": 0.0, "scale": 1.1, "radius": 0.3})
                    props.append({"kind": "Bench", "x": cx + sx * 0.6, "yOffset": 0.08, "z": cz + sz * 0.7, "yaw": 0.0, "scale": 1.0, "radius": 0.6})
                    props.append({"kind": "MarketStall", "x": cx + sx * 1.3, "yOffset": 0.08, "z": cz, "yaw": math.pi * 0.5 if sx < 0 else -math.pi * 0.5, "scale": 1.0, "radius": 1.4})
        elif i == 2 and j == 4:
            b["kind"] = "Yard"
            cx = 0.5 * (b["x0"] + b["x1"])
            cz = 0.5 * (b["z0"] + b["z1"])
            props.append({"kind": "ObservatoryDome", "x": cx, "yOffset": 0.08, "z": cz + 4.0, "yaw": 0.0, "scale": 1.15, "radius": 12.0})
            props.append({"kind": "ClockCitadel", "x": cx + 40.0, "yOffset": 0.08, "z": cz - 10.0, "yaw": 0.0, "scale": 0.9, "radius": 5.5})
        elif i == 4 and j == 0:
            b["kind"] = "Yard"
            ctx["dungeonSite"] = {"x": 178.0, "z": -178.0, "yaw": math.pi, "area": [162.0, -194.0, 194.0, -162.0]}
        else:
            cx_n = 3 if (b["x1"] - b["x0"]) > 80 else 2
            cz_n = 2 if (b["z1"] - b["z0"]) > 55 else 1
            buildings.extend(subdivide_row_block(b, cx_n, cz_n, gap=3.2, margin=1.5, kind="Tenement",
                                                 roof=["Mansard", "Dome", "Mansard", "Gable"], storeys=[5, 6, 4, 5], style=0, turrets=0, chimneys=1))
    props.append({"kind": "TriumphalArch", "x": 0.0, "yOffset": 0.0, "z": 16.0, "yaw": 0.0, "scale": 1.0, "radius": 0.0})
    props.append({"kind": "StoneViaduct", "x": -68.0, "yOffset": 0.0, "z": 74.0, "yaw": math.pi * 0.5, "scale": 1.0, "radius": 2.0})
    props.append({"kind": "StoneViaduct", "x": 68.0, "yOffset": 0.0, "z": 74.0, "yaw": math.pi * 0.5, "scale": 1.0, "radius": 2.0})
    for ax, ay, az, ayaw in [(-90.0, 100.0, 120.0, 0.3), (85.0, 114.0, 80.0, -0.6), (0.0, 130.0, -110.0, 1.5), (-110.0, 95.0, -70.0, 2.5)]:
        airships.append({"pos": [ax, ay, az], "yaw": ayaw, "seed": abs(int(ax * 19 + az * 13)) + 53})
    ctx["spawn"] = [0.0, -52.0]
    ctx["spawnYaw"] = 0.0
    return plaza


def build_aussenbezirk():
    half = 48.0
    data = {
        "name": "aussenbezirk",
        "theme": 5,
        "bounds": [-half, -half, half, half],
        "inner": [-40.0, -40.0, 40.0, 40.0],
        "plateau": {"mode": 0.0, "tierStep": 0.0, "tierSpan": 80.0, "crossAmp": 0.0, "dirX": 0.0, "dirZ": 1.0, "focusX": 0.0, "focusZ": 0.0},
        "linesX": [-32.0, 0.0, 32.0],
        "linesZ": [-32.0, 0.0, 32.0],
        "streets": [
            {"x0": -34.0, "z0": -5.0, "x1": 34.0, "z1": 5.0, "kind": "Street", "alongX": True, "sidewalk": 1.5, "tram": False},
            {"x0": -5.0, "z0": -34.0, "x1": 5.0, "z1": 34.0, "kind": "Street", "alongX": False, "sidewalk": 1.5, "tram": False},
        ],
        "blocks": [
            {"x0": -32.0, "z0": -32.0, "x1": -7.0, "z1": -7.0, "kind": "Perimeter"},
            {"x0": 7.0, "z0": -32.0, "x1": 32.0, "z1": -7.0, "kind": "Factory"},
            {"x0": -32.0, "z0": 7.0, "x1": -7.0, "z1": 32.0, "kind": "Perimeter"},
            {"x0": 7.0, "z0": 7.0, "x1": 32.0, "z1": 32.0, "kind": "Plaza"},
        ],
        "buildings": [
            {"x0": -28.0, "z0": -26.0, "x1": -12.0, "z1": -12.0, "kind": "Tenement", "roof": "Gable", "storeys": 2,
             "style": 0, "ridgeAlongX": True, "chimneys": 1, "turrets": 0, "spire": False, "tower": 0.0, "clock": False, "street": 6, "height": round(GROUND_STOREY + STOREY, 2)},
            {"x0": 11.0, "z0": -28.0, "x1": 30.0, "z1": -12.0, "kind": "Factory", "roof": "Gable", "storeys": 1,
             "style": 1, "ridgeAlongX": True, "chimneys": 0, "turrets": 0, "spire": False, "tower": 0.0, "clock": False, "street": 12, "height": 8.0},
            {"x0": -28.0, "z0": 11.0, "x1": -14.0, "z1": 24.0, "kind": "Tenement", "roof": "Gable", "storeys": 2,
             "style": 2, "ridgeAlongX": True, "chimneys": 1, "turrets": 0, "spire": False, "tower": 0.0, "clock": False, "street": 3, "height": round(GROUND_STOREY + STOREY, 2)},
        ],
        "props": [
            {"kind": "Windmill", "x": -52.0, "yOffset": -0.4, "z": -38.0, "yaw": 0.4, "scale": 1.0, "radius": 3.6},
            {"kind": "Windmill", "x": 54.0, "yOffset": -0.4, "z": -30.0, "yaw": 1.1, "scale": 1.0, "radius": 3.6},
            {"kind": "Windmill", "x": -46.0, "yOffset": -0.4, "z": 48.0, "yaw": 1.8, "scale": 1.0, "radius": 3.6},
            {"kind": "MarketStall", "x": 14.0, "yOffset": 0.08, "z": 12.0, "yaw": math.pi, "scale": 1.0, "radius": 1.4},
            {"kind": "Bench", "x": 18.0, "yOffset": 0.08, "z": 20.0, "yaw": 0.0, "scale": 1.0, "radius": 0.6},
            {"kind": "WaterTank", "x": -6.0, "yOffset": 0.0, "z": -16.0, "yaw": 0.4, "scale": 1.0, "radius": 1.8},
            {"kind": "GasLamp", "x": -8.0, "yOffset": 0.08, "z": -4.0, "yaw": 0.0, "scale": 1.0, "radius": 0.2},
            {"kind": "GasLamp", "x": 8.0, "yOffset": 0.08, "z": 4.0, "yaw": math.pi, "scale": 1.0, "radius": 0.2},
            {"kind": "Crates", "x": 12.0, "yOffset": 0.0, "z": -9.0, "yaw": 0.3, "scale": 1.0, "radius": 0.9},
        ],
        "bridges": [],
        "airships": [],
        "gates": [],
        "plaza": [7.0, 7.0, 32.0, 32.0],
        "spawn": [0.0, 0.0],
        "spawnYaw": 0.0,
        "dungeonSite": {"x": 200.0, "z": 200.0, "yaw": 0.0, "area": [190.0, 190.0, 210.0, 210.0]},
    }
    return data


def main():
    out_dir = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "layouts")
    os.makedirs(out_dir, exist_ok=True)
    districts = [
        ("innenstadt", 0, {"mode": 1.0, "tierStep": 4.2, "tierSpan": 88.0, "crossAmp": 1.4, "dirX": 0.0, "dirZ": 1.0, "focusX": 0.0, "focusZ": 75.0}, layout_innenstadt),
        ("industriebezirk", 1, {"mode": 0.0, "tierStep": 3.6, "tierSpan": 96.0, "crossAmp": 1.4, "dirX": 0.7071, "dirZ": -0.7071, "focusX": -150.0, "focusZ": 150.0}, layout_industriebezirk),
        ("hafenviertel", 2, {"mode": 0.0, "tierStep": 4.2, "tierSpan": 74.0, "crossAmp": 0.9, "dirX": 0.0, "dirZ": -1.0, "focusX": 0.0, "focusZ": 220.0}, layout_hafenviertel),
        ("dietiefe", 3, {"mode": 2.0, "tierStep": 4.2, "tierSpan": 88.0, "crossAmp": 1.4, "dirX": 0.0, "dirZ": 1.0, "focusX": 0.0, "focusZ": 0.0}, layout_dietiefe),
        ("wissenschaftsbezirk", 4, {"mode": 1.0, "tierStep": 4.2, "tierSpan": 88.0, "crossAmp": 1.4, "dirX": 0.0, "dirZ": 1.0, "focusX": 0.0, "focusZ": 75.0}, layout_wissenschaftsbezirk),
    ]
    for name, theme, plateau, fn in districts:
        d = build_base_district(name, theme, plateau, fn)
        p = os.path.join(out_dir, f"{name}.json")
        with open(p, "w", encoding="utf-8") as f:
            json.dump(d, f, separators=(",", ":"))
        print(f"Wrote {p}: {len(d['buildings'])} buildings, {len(d['props'])} props, {len(d['airships'])} airships")

    d_nat = build_aussenbezirk()
    p_nat = os.path.join(out_dir, "aussenbezirk.json")
    with open(p_nat, "w", encoding="utf-8") as f:
        json.dump(d_nat, f, separators=(",", ":"))
    print(f"Wrote {p_nat}: {len(d_nat['buildings'])} buildings, {len(d_nat['props'])} props")


if __name__ == "__main__":
    main()
