"""Turns the client's body glb (assets/models/bodies/human_{m,f}.glb) into a garment reference body: the skin
primitives (not eyes, scalp or the underwear overlay) welded, subdivided linearly so fitted shells get enough
vertices without leaving the faceted surface the client draws, written as OBJ with .bones (name, glb joint index,
bind position) and .weights (four joint/weight pairs per vertex), the format mm_sculpt.Body reads.

Run:  python -I tools/blender/outfits/glb_reference.py [out_dir]   (default build/outfit_reference_glb)"""
import json
import os
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
SKIPPED = ("eyes", "scalp")
LEVELS = 2


def read_glb(path):
    data = open(path, "rb").read()
    length = struct.unpack("<I", data[12:16])[0]
    doc = json.loads(data[20:20 + length])
    blob = data[28 + length:]

    def accessor(index):
        acc = doc["accessors"][index]
        view = doc["bufferViews"][acc["bufferView"]]
        dtype = {5126: np.float32, 5121: np.uint8, 5123: np.uint16, 5125: np.uint32}[acc["componentType"]]
        width = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[acc["type"]]
        start = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
        return np.frombuffer(blob, dtype, acc["count"] * width, start).reshape(acc["count"], width)
    return doc, accessor


def body_mesh(path):
    """Welded skin positions, triangles, dense joint weights (vertices x joints), joint names and bind positions."""
    doc, accessor = read_glb(path)
    skin = doc["skins"][0]
    names = [doc["nodes"][i]["name"] for i in skin["joints"]]
    bind = np.linalg.inv(accessor(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1))[:, :3, 3]
    positions, weights, faces = [], [], []
    count = 0
    for node in doc["nodes"]:
        if "mesh" not in node or node.get("name") in SKIPPED:
            continue
        for prim in doc["meshes"][node["mesh"]]["primitives"]:
            if doc["materials"][prim["material"]].get("name") != "skin":
                continue
            a = prim["attributes"]
            p = accessor(a["POSITION"]).astype(float)
            dense = np.zeros((len(p), len(names)))
            joints = accessor(a["JOINTS_0"]).astype(int)
            w = accessor(a["WEIGHTS_0"]).astype(float)
            for k in range(4):
                np.add.at(dense, (np.arange(len(p)), joints[:, k]), w[:, k])
            positions.append(p)
            weights.append(dense)
            faces.append(accessor(prim["indices"]).astype(int).reshape(-1, 3) + count)
            count += len(p)
    p, w, f = np.concatenate(positions), np.concatenate(weights), np.concatenate(faces)
    keys = np.round(p / 1e-5).astype(np.int64)
    _, first, inverse = np.unique(keys, axis=0, return_index=True, return_inverse=True)
    inverse = inverse.reshape(-1)
    merged = np.zeros((len(first), w.shape[1]))
    np.add.at(merged, inverse, w)
    merged /= np.maximum(merged.sum(axis=1, keepdims=True), 1e-9)
    f = inverse[f]
    f = f[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 2] != f[:, 0])]
    return p[first], f, merged, names, bind


def subdivide(p, f, w):
    """One linear 1:4 split: the surface stays exactly where it was, weights interpolate along the edges."""
    edges = np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), axis=1)
    unique, inverse = np.unique(edges, axis=0, return_inverse=True)
    inverse = inverse.reshape(-1)
    mid = len(p) + inverse
    m01, m12, m20 = mid[:len(f)], mid[len(f):2 * len(f)], mid[2 * len(f):]
    p2 = np.concatenate([p, (p[unique[:, 0]] + p[unique[:, 1]]) / 2])
    w2 = np.concatenate([w, (w[unique[:, 0]] + w[unique[:, 1]]) / 2])
    a, b, c = f[:, 0], f[:, 1], f[:, 2]
    f2 = np.concatenate([np.stack([a, m01, m20], 1), np.stack([m01, b, m12], 1), np.stack([m20, m12, c], 1),
                         np.stack([m01, m12, m20], 1)])
    return p2, f2, w2


def write_reference(glb, stem):
    p, f, w, names, bind = body_mesh(glb)
    for _ in range(LEVELS):
        p, f, w = subdivide(p, f, w)
    with open(stem + ".obj", "w") as out:
        out.write("".join(f"v {x:.6f} {y:.6f} {z:.6f}\n" for x, y, z in p))
        out.write("g SKIN\n")
        out.write("".join(f"f {a + 1} {b + 1} {c + 1}\n" for a, b, c in f))
    with open(stem + ".obj.bones", "w") as out:
        for i, (name, at) in enumerate(zip(names, bind)):
            out.write(f"{name} {i} {at[0]:.6f} {at[1]:.6f} {at[2]:.6f}\n")
    order = np.argsort(-w, axis=1)[:, :4]
    top = np.take_along_axis(w, order, axis=1)
    top /= np.maximum(top.sum(axis=1, keepdims=True), 1e-9)
    with open(stem + ".obj.weights", "w") as out:
        for joints, weights in zip(order, top):
            out.write(" ".join(f"{j} {x:.5f}" for j, x in zip(joints, weights)) + "\n")
    print(f"{stem}: {len(p)} vertices, {len(f)} triangles")


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    out_dir = args[0] if args else os.path.join(ROOT, "build", "outfit_reference_glb")
    os.makedirs(out_dir, exist_ok=True)
    for gender in ("m", "f"):
        write_reference(os.path.join(ROOT, "assets", "models", "bodies", f"human_{gender}.glb"), os.path.join(out_dir, f"body_{gender}"))


if __name__ == "__main__":
    main()
