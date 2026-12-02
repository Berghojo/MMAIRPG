"""Binary glTF writer for world meshes: one primitive per material, textures as external PNG URIs (shared files)."""

import json
import os
import struct

import numpy as np

from .textures import MATERIALS

ARRAY_BUFFER, ELEMENT_ARRAY_BUFFER = 34962, 34963
FLOAT, UINT16, UINT32 = 5126, 5123, 5125


def write_glb(path, mesh, tex_dir, tex_files, positions_only=False):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    rel_tex = os.path.relpath(tex_dir, os.path.dirname(os.path.abspath(path))).replace("\\", "/")
    binbuf = bytearray()
    views, accessors, images, textures, materials, prims = [], [], [], [], [], []
    image_index = {}

    def blob(data, target):
        while len(binbuf) % 4:
            binbuf.append(0)
        views.append({"buffer": 0, "byteOffset": len(binbuf), "byteLength": len(data), "target": target})
        binbuf.extend(data)
        return len(views) - 1

    def accessor(arr, ctype, atype, target, minmax=False):
        a = {"bufferView": blob(arr.tobytes(), target), "componentType": ctype, "count": int(len(arr)), "type": atype}
        if minmax:
            a["min"] = [float(x) for x in arr.min(axis=0)]
            a["max"] = [float(x) for x in arr.max(axis=0)]
        accessors.append(a)
        return len(accessors) - 1

    def texture(file_name):
        if file_name not in image_index:
            images.append({"uri": f"{rel_tex}/{file_name}", "mimeType": "image/png"})
            textures.append({"source": len(images) - 1})
            image_index[file_name] = len(textures) - 1
        return image_index[file_name]

    for mat in sorted(mesh.parts):
        part = mesh.parts[mat]
        if not part.idx:
            continue
        spec, files = MATERIALS[mat], tex_files[mat]
        m = {
            "name": mat,
            "pbrMetallicRoughness": {
                "baseColorTexture": {"index": texture(files["bc"])},
                "metallicRoughnessTexture": {"index": texture(files["orm"])},
                "metallicFactor": float(spec["metallic"]),
                "roughnessFactor": 1.0,
            },
            "normalTexture": {"index": texture(files["nm"])},
            "occlusionTexture": {"index": texture(files["orm"])},
            "doubleSided": bool(spec["double_sided"]),
        }
        if spec.get("alpha_mode", "OPAQUE") != "OPAQUE":
            m["alphaMode"] = spec["alpha_mode"]
        if "em" in files and spec["emissive"] > 0:
            m["emissiveTexture"] = {"index": texture(files["em"])}
            m["emissiveFactor"] = [float(spec["emissive"])] * 3
        materials.append(m)
        pos = np.asarray(part.pos, np.float32).reshape(-1, 3)
        idx = np.asarray(part.idx, np.int64)
        if positions_only:
            pos, remap = np.unique(np.round(pos, 3), axis=0, return_inverse=True)
            idx = remap.reshape(-1)[idx]
            attributes = {"POSITION": accessor(np.ascontiguousarray(pos, np.float32), FLOAT, "VEC3", ARRAY_BUFFER, True)}
        else:
            attributes = {
                "POSITION": accessor(pos, FLOAT, "VEC3", ARRAY_BUFFER, True),
                "NORMAL": accessor(np.asarray(part.nrm, np.float32).reshape(-1, 3), FLOAT, "VEC3", ARRAY_BUFFER),
                "TEXCOORD_0": accessor(np.asarray(part.uv, np.float32).reshape(-1, 2), FLOAT, "VEC2", ARRAY_BUFFER),
            }
        small = len(pos) < 65536
        prims.append({
            "attributes": attributes,
            "indices": accessor(idx.astype(np.uint16 if small else np.uint32), UINT16 if small else UINT32, "SCALAR", ELEMENT_ARRAY_BUFFER),
            "material": len(materials) - 1,
        })
    while len(binbuf) % 4:
        binbuf.append(0)
    gltf = {
        "asset": {"version": "2.0", "generator": "mmairpg tools/mmworld"},
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"mesh": 0, "name": os.path.splitext(os.path.basename(path))[0]}],
        "meshes": [{"primitives": prims}],
        "materials": materials,
        "textures": textures,
        "images": images,
        "accessors": accessors,
        "bufferViews": views,
        "buffers": [{"byteLength": len(binbuf)}],
    }
    js = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
    js += b" " * (-len(js) % 4)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(binbuf)))
        f.write(struct.pack("<II", len(js), 0x4E4F534A))
        f.write(js)
        f.write(struct.pack("<II", len(binbuf), 0x004E4942))
        f.write(binbuf)
    return mesh.triangles()
