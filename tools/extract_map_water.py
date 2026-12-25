"""Collects the water surfaces of every authored district into assets/maps/<map>/water.json, so the simulation knows
where the canals, rivers and the sea are without loading render meshes. Run again after tools/author_districts.py.

    python3 tools/extract_map_water.py [map ...]
"""
import glob
import json
import os
import struct
import sys

import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
COMPONENTS = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDTHS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def read_glb(path):
    data = open(path, "rb").read()
    length = struct.unpack("<I", data[12:16])[0]
    return json.loads(data[20:20 + length]), data[28 + length:]


def accessor(document, binary, index):
    a = document["accessors"][index]
    view = document["bufferViews"][a["bufferView"]]
    if "extensions" in view:
        raise SystemExit("compressed buffer views are not supported")
    kind, width = COMPONENTS[a["componentType"]], WIDTHS[a["type"]]
    stride = view.get("byteStride", kind().itemsize * width)
    start = view.get("byteOffset", 0) + a.get("byteOffset", 0)
    rows = [np.frombuffer(binary, kind, width, start + i * stride) for i in range(a["count"])]
    values = np.array(rows, dtype=np.float64)
    return values / np.iinfo(kind).max if a.get("normalized") else values


def node_matrix(node):
    if "matrix" in node:
        return np.array(node["matrix"]).reshape(4, 4).T
    if "rotation" in node and np.abs(np.array(node["rotation"][:3])).max() > 1e-6:
        raise SystemExit("rotated chunk nodes are not supported")
    m = np.diag(list(node.get("scale", (1, 1, 1))) + [1.0])
    m[:3, 3] = node.get("translation", (0, 0, 0))
    return m


def water_triangles(path):
    document, binary = read_glb(path)
    out = []
    for node in document["nodes"]:
        if "mesh" not in node:
            continue
        m = node_matrix(node)
        for primitive in document["meshes"][node["mesh"]]["primitives"]:
            if document["materials"][primitive["material"]]["name"] != "water":
                continue
            points = accessor(document, binary, primitive["attributes"]["POSITION"]) @ m[:3, :3].T + m[:3, 3]
            order = accessor(document, binary, primitive["indices"]).astype(int).ravel()
            out += [[round(float(v), 2) for k in order[i:i + 3] for v in points[k]] for i in range(0, len(order), 3)]
    return out


def extract(name):
    triangles = []
    for path in sorted(glob.glob(os.path.join(ROOT, "assets", "models", "env", "districts", name, "s_*.glb"))):
        triangles += water_triangles(path)
    target = os.path.join(ROOT, "assets", "maps", name, "water.json")
    with open(target, "w") as f:
        f.write('{"triangles": [\n' + ",\n".join(json.dumps(t) for t in triangles) + "\n]}\n")
    print(name, len(triangles), "triangles")


if __name__ == "__main__":
    for map_name in sys.argv[1:] or sorted(d for d in os.listdir(os.path.join(ROOT, "assets", "maps")) if os.path.isdir(os.path.join(ROOT, "assets", "maps", d))):
        extract(map_name)
