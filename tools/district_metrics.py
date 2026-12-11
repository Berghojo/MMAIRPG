"""Measures the authored districts: empty urban ground, doors, door reachability, roof access, props and triangles.

Run: python -I tools/district_metrics.py [--root <checkout>] [--json <out>] [district ...]   (default: all)

Empty ground is measured on a 2 m grid inside the urban fabric (every cell within FABRIC_REACH of a street centre or
plaza), not counting roads, plazas and water. A cell is used when it lies in a building footprint, a park (trees), a
prop cluster or a reserved monument pad; the rest is empty. Props and triangles are read from the written assets.
"""

import argparse
import json
import os
import struct
import sys
import zlib
from concurrent.futures import ProcessPoolExecutor

import numpy as np

CELL = 2.0
FABRIC_REACH = 32.0
TREE_REACH = 4.0
PROP_REACH = 2.5
TREE_NAMES = ("prop_tree", "prop_conifer", "prop_cypress", "prop_mushroom_giant")
DISTRICTS = ("innenstadt", "industriebezirk", "hafenviertel", "dietiefe", "wissenschaftsbezirk", "aussenbezirk", "atoxic")
STREET_NODE, DOOR_NODE = 0, 3
MMP2_RECORD = 48
DOOR_NODE_SNAP = 0.8


def _grid(bounds):
    x0, z0, x1, z1 = bounds
    xs = np.arange(x0 + CELL / 2, x1, CELL)
    zs = np.arange(z0 + CELL / 2, z1, CELL)
    return xs, zs


def _cells(xs, zs, x, z):
    return (np.clip(((x - xs[0]) / CELL).round().astype(int), 0, len(xs) - 1),
            np.clip(((z - zs[0]) / CELL).round().astype(int), 0, len(zs) - 1))


def _stamp_disc(mask, xs, zs, x, z, r):
    i0, i1 = np.searchsorted(xs, x - r), np.searchsorted(xs, x + r)
    j0, j1 = np.searchsorted(zs, z - r), np.searchsorted(zs, z + r)
    if i0 >= i1 or j0 >= j1:
        return
    gx, gz = np.meshgrid(xs[i0:i1], zs[j0:j1])
    mask[j0:j1, i0:i1] |= (gx - x) ** 2 + (gz - z) ** 2 <= r * r


def _stamp_polygon(mask, xs, zs, poly, point_in_polygon):
    px = [p[0] for p in poly]
    pz = [p[1] for p in poly]
    i0, i1 = np.searchsorted(xs, min(px)), np.searchsorted(xs, max(px))
    j0, j1 = np.searchsorted(zs, min(pz)), np.searchsorted(zs, max(pz))
    if i0 >= i1 or j0 >= j1:
        return
    gx, gz = np.meshgrid(xs[i0:i1], zs[j0:j1])
    mask[j0:j1, i0:i1] |= point_in_polygon(gx, gz, poly)


def _street_distance(d, xs, zs, extra):
    from scipy.ndimage import distance_transform_edt
    seeds = np.zeros((len(zs), len(xs)), bool)
    road = np.zeros_like(seeds)
    for st in d.streets:
        for (x, z) in st.pts:
            _stamp_disc(road, xs, zs, float(x), float(z), st.width / 2)
        i, j = _cells(xs, zs, st.pts[:, 0], st.pts[:, 1])
        seeds[j, i] = True
    return road, distance_transform_edt(~(seeds | extra)) * CELL


def empty_share(d):
    from mmworld.terrain import point_in_polygon
    xs, zs = _grid(d.bounds)
    shape = (len(zs), len(xs))
    plaza = np.zeros(shape, bool)
    for poly, _, _ in d.plazas:
        _stamp_polygon(plaza, xs, zs, poly, point_in_polygon)
    road, dist = _street_distance(d, xs, zs, plaza)
    fabric = dist <= FABRIC_REACH
    gx, gz = np.meshgrid(xs, zs)
    water = np.zeros(shape, bool)
    for wet in d.wet:
        water |= np.asarray(wet(gx, gz), bool)
    built = np.zeros(shape, bool)
    for b in d.buildings:
        for part in b.footprints():
            _stamp_polygon(built, xs, zs, part, point_in_polygon)
    used = built.copy()
    for x0, z0, x1, z1 in d.keep_clear:
        _stamp_polygon(used, xs, zs, [(x0, z0), (x1, z0), (x1, z1), (x0, z1)], point_in_polygon)
    for inst in d.instances:
        glb, pos, owner = inst[0], inst[1], inst[5]
        if owner is not None:
            continue
        name = os.path.splitext(os.path.basename(glb))[0]
        reach = TREE_REACH if name.startswith(TREE_NAMES) else PROP_REACH
        if name.startswith("prop_") or "/transit/" in glb:
            _stamp_disc(used, xs, zs, pos[0], pos[2], reach)
    area = fabric & ~road & ~plaza & ~water
    empty = area & ~used
    return {"fabric_m2": int(area.sum() * CELL * CELL), "empty_m2": int(empty.sum() * CELL * CELL),
            "empty_share": round(float(empty.sum()) / max(1, int(area.sum())), 4),
            "built_share": round(float((area & built).sum()) / max(1, int(area.sum())), 4)}


def _glb_triangles(path):
    with open(path, "rb") as f:
        data = f.read()
    length = struct.unpack_from("<I", data, 12)[0]
    doc = json.loads(data[20:20 + length])
    total = 0
    for mesh in doc.get("meshes", []):
        for prim in mesh["primitives"]:
            if "indices" in prim:
                total += doc["accessors"][prim["indices"]]["count"] // 3
    return total


def asset_counts(root, name):
    map_dir = os.path.join(root, "assets", "maps", name)
    with open(os.path.join(map_dir, "props.bin"), "rb") as f:
        raw = f.read()
    props = len(zlib.decompress(raw[8:])) // MMP2_RECORD
    mesh_dir = os.path.join(root, "assets", "models", "env", "districts", name)
    tris = 0
    for f in sorted(os.listdir(mesh_dir)):
        if f.endswith(".glb") and f[0] in "sdcx" and f[1] in "_0123456789":
            tris += _glb_triangles(os.path.join(mesh_dir, f))
    return {"props": props, "triangles": tris}


def scene_counts(root, name):
    with open(os.path.join(root, "assets", "maps", name, "scene.json"), encoding="utf-8") as f:
        scene = json.load(f)
    nodes = scene["nav"]["nodes"]
    adj = [[] for _ in nodes]
    for a, b, *_ in scene["nav"]["edges"]:
        adj[a].append(b)
        adj[b].append(a)
    reach = [False] * len(nodes)
    queue = [i for i, n in enumerate(nodes) if n[3] == STREET_NODE]
    for i in queue:
        reach[i] = True
    while queue:
        i = queue.pop()
        for j in adj[i]:
            if not reach[j]:
                reach[j] = True
                queue.append(j)
    from scipy.spatial import cKDTree
    tree = cKDTree(np.array([(n[0], n[1], n[2]) for n in nodes]))
    buildings = scene["buildings"]
    doors = reachable = with_door = roof = 0
    for b in buildings:
        doors += len(b["doors"])
        with_door += 1 if b["doors"] else 0
        roof += 1 if b.get("roofAccess") else 0
        ok = False
        for door in b["doors"]:
            dist, best = tree.query(door[:3])
            ok = ok or (dist < DOOR_NODE_SNAP and reach[int(best)])
        reachable += 1 if ok else 0
    n = max(1, len(buildings))
    return {"buildings": len(buildings), "doors": doors, "with_door": with_door, "door_reachable": reachable,
            "door_reachable_share": round(reachable / n, 4), "roof_access": roof, "roof_access_share": round(roof / n, 4)}


def measure(args):
    root, name, build = args
    sys.path.insert(0, os.path.join(root, "tools"))
    out = {"district": name}
    out.update(scene_counts(root, name))
    out.update(asset_counts(root, name))
    if build:
        import importlib
        mod = importlib.import_module(f"districts.{name}")
        d = mod.build()
        for b in d.buildings:
            if not hasattr(b, "footprints"):
                b.footprints = (lambda bb: (lambda: [bb.footprint()]))(b)
        out.update(empty_share(d))
    return out


def main():
    ap = argparse.ArgumentParser(description="Misst Leerflaechen, Tueren, Dachzugaenge, Props und Dreiecke der Bezirke.")
    ap.add_argument("--root", default=os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    ap.add_argument("--json", default=None)
    ap.add_argument("--no-build", action="store_true", help="nur geschriebene Assets auswerten (ohne Leerflaechen)")
    ap.add_argument("districts", nargs="*")
    a = ap.parse_args()
    wanted = a.districts or list(DISTRICTS)
    jobs = [(os.path.abspath(a.root), n, not a.no_build) for n in wanted]
    with ProcessPoolExecutor(max_workers=min(len(jobs), os.cpu_count() or 2)) as ex:
        rows = list(ex.map(measure, jobs))
    for r in rows:
        print(json.dumps(r), flush=True)
    if a.json:
        with open(a.json, "w", encoding="utf-8") as f:
            json.dump(rows, f, indent=1)


if __name__ == "__main__":
    main()
