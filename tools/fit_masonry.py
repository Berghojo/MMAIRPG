"""Refits the stone and brick textures of existing .glb pieces to their faces (tools/mmworld/masonry.py). Running it again changes nothing.

Run: python -I tools/fit_masonry.py [--jobs n] [file.glb ...]   (default: every building piece under assets/models/env/kit)
"""

import glob
import json
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mmworld.masonry import BONDS, fit_mesh, split_corners  # noqa: E402

KIT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "models", "env", "kit")
TYPES = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDTHS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
ARRAY_BUFFER, ELEMENT_ARRAY_BUFFER, UINT32, FLOAT = 34962, 34963, 5125, 5126
GLB_MAGIC, JSON_CHUNK, BIN_CHUNK = 0x46546C67, 0x4E4F534A, 0x004E4942


def read_glb(path):
    with open(path, "rb") as f:
        data = f.read()
    size = struct.unpack_from("<I", data, 12)[0]
    start = 20 + size + 8
    return json.loads(data[20:20 + size]), data[start:start + struct.unpack_from("<I", data, 20 + size)[0]]


def values(gltf, binary, index):
    a = gltf["accessors"][index]
    view = gltf["bufferViews"][a["bufferView"]]
    kind, width = np.dtype(TYPES[a["componentType"]]), WIDTHS[a["type"]]
    start = view.get("byteOffset", 0) + a.get("byteOffset", 0)
    stride = view.get("byteStride", 0) or kind.itemsize * width
    if stride == kind.itemsize * width:
        return np.frombuffer(binary, kind, a["count"] * width, start).reshape(a["count"], width)
    rows = np.lib.stride_tricks.as_strided(np.frombuffer(binary, np.uint8, offset=start), (a["count"], kind.itemsize * width), (stride, 1))
    return np.ascontiguousarray(rows).view(kind).reshape(a["count"], width)


def material_of(gltf, primitive):
    name = gltf["materials"][primitive["material"]].get("name", "") if "material" in primitive else ""
    return name.split(".")[0]


def refit(path):
    gltf, binary = read_glb(path)
    primitives = [p for m in gltf.get("meshes", ()) for p in m["primitives"]]
    chosen = [p for p in primitives if material_of(gltf, p) in BONDS and "TEXCOORD_0" in p["attributes"] and p.get("mode", 4) == 4 and "indices" in p]
    if not chosen or "skins" in gltf or any("bufferView" not in a for a in gltf["accessors"]) or any("bufferView" in i for i in gltf.get("images", ())):
        return False
    arrays = [values(gltf, binary, k) for k in range(len(gltf["accessors"]))]
    accessors, targets = [dict(a) for a in gltf["accessors"]], [gltf["bufferViews"][a["bufferView"]].get("target") for a in gltf["accessors"]]

    def add(array, like, target):
        accessors.append({k: v for k, v in like.items() if k in ("componentType", "type", "normalized")})
        arrays.append(array), targets.append(target)
        return len(arrays) - 1

    for p in chosen:
        triangles = arrays[p["indices"]].astype(np.int64).reshape(-1, 3)
        uv = fit_mesh(material_of(gltf, p), arrays[p["attributes"]["POSITION"]], triangles)
        source, coords, index = split_corners(uv, triangles)
        attributes = {}
        for name, k in p["attributes"].items():
            if name == "TANGENT":
                continue
            array = coords.astype(np.float32) if name == "TEXCOORD_0" else arrays[k][source]
            attributes[name] = add(array, accessors[k] if name != "TEXCOORD_0" else {"componentType": FLOAT, "type": "VEC2"}, ARRAY_BUFFER)
        p["attributes"] = attributes
        p["indices"] = add(index.astype(np.uint32).reshape(-1, 1), {"componentType": UINT32, "type": "SCALAR"}, ELEMENT_ARRAY_BUFFER)
    used = sorted({k for p in primitives for k in [*p["attributes"].values(), *([p["indices"]] if "indices" in p else [])]})
    renamed, out, views, kept = {}, bytearray(), [], []
    for k in used:
        array = np.ascontiguousarray(arrays[k])
        out.extend(b"\0" * (-len(out) % 4))
        view = {"buffer": 0, "byteOffset": len(out), "byteLength": array.nbytes}
        if targets[k]:
            view["target"] = targets[k]
        accessor = {key: v for key, v in accessors[k].items() if key not in ("bufferView", "byteOffset", "min", "max")}
        accessor.update(bufferView=len(views), count=len(array))
        renamed[k] = len(kept)
        kept.append(accessor), views.append(view)
        out.extend(array.tobytes())
    for p in primitives:
        p["attributes"] = {name: renamed[k] for name, k in p["attributes"].items()}
        position = next(k for k, v in renamed.items() if v == p["attributes"]["POSITION"])
        kept[renamed[position]].update(min=arrays[position].min(axis=0).tolist(), max=arrays[position].max(axis=0).tolist())
        if "indices" in p:
            p["indices"] = renamed[p["indices"]]
    out.extend(b"\0" * (-len(out) % 4))
    gltf.update(accessors=kept, bufferViews=views, buffers=[{"byteLength": len(out)}])
    text = json.dumps(gltf, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    fresh = path + ".neu"
    with open(fresh, "wb") as f:
        f.write(struct.pack("<III", GLB_MAGIC, 2, 28 + len(text) + len(out)))
        f.write(struct.pack("<II", len(text), JSON_CHUNK) + text)
        f.write(struct.pack("<II", len(out), BIN_CHUNK) + bytes(out))
    os.replace(fresh, path)
    return True


def main():
    args = sys.argv[1:]
    jobs = int(args.pop(args.index("--jobs") + 1)) if "--jobs" in args else 6
    paths = [a for a in args if a != "--jobs"] or sorted(glob.glob(os.path.join(KIT, "**", "*.glb"), recursive=True))
    if len(paths) < 8:
        done = [refit(p) for p in paths]
    else:
        from concurrent.futures import ProcessPoolExecutor
        with ProcessPoolExecutor(max_workers=jobs) as pool:
            done = list(pool.map(refit, paths, chunksize=8))
    print(f"Mauerwerk eingepasst: {sum(done)} von {len(paths)} Dateien")


if __name__ == "__main__":
    main()
