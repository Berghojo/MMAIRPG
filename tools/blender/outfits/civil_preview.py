"""Flat-shaded preview of civilian garments worn together on the reference body, from the front, three quarters, the side
and the back (numpy rasterizer, no Blender).

Usage: python -I civil_preview.py <out.png> <m|f> <id>[,<id>...] [<id>,... more rows]
MM_PREVIEW_LOD picks the level, MM_PREVIEW_ZOOM=y,height frames a part of the figure."""
import math
import os
import struct
import sys

import numpy as np
from PIL import Image

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
CLOTHS = {"shirt": (178, 168, 148), "blouse": (205, 196, 176), "trousers": (74, 66, 60), "breeches": (96, 74, 56), "skirt": (80, 92, 66),
          "overalls": (80, 84, 94), "boots": (86, 52, 36), "shoes": (70, 44, 32), "wraps": (150, 130, 104), "waistcoat": (116, 44, 46),
          "vest": (100, 78, 52), "jacket": (60, 66, 90), "coat": (86, 46, 60), "robe": (64, 54, 70), "cloak": (84, 92, 72),
          "apron": (150, 128, 96), "belt": (96, 60, 34), "gloves": (90, 62, 40), "cravat": (222, 214, 194), "scarf": (140, 50, 44),
          "neckerchief": (132, 40, 40), "respirator": (96, 100, 100), "satchel": (120, 80, 44), "shoulder": (112, 108, 76),
          "basket": (156, 112, 58), "rope": (168, 138, 90), "lantern": (90, 80, 60), "evac": (100, 100, 70), "rescue": (150, 60, 46),
          "top": (46, 40, 44), "bowler": (60, 48, 40), "flat": (100, 92, 76), "peaked": (44, 50, 76), "brim": (112, 90, 62),
          "feather": (60, 74, 52), "headscarf": (140, 52, 48), "headband": (170, 140, 100), "hood": (82, 84, 62),
          "goggles": (80, 60, 40), "hardhat": (170, 130, 60), "helmet": (150, 52, 40)}
FIXED = {4: (130, 132, 138), 5: (196, 152, 70), 7: (90, 240, 235), 0xF2: (104, 66, 38)}
SIZE = (420, 900)


def read_mmm(path, lod):
    data = open(path, "rb").read()
    version, lods, parts = struct.unpack_from("<III", data, 4)
    at = 16
    out = []
    for _ in range(parts):
        slot = data[at]
        at += 30
        for level in range(lods):
            n = struct.unpack_from("<I", data, at)[0]
            at += 4
            points = np.frombuffer(data, "<f4", n * 3, at).reshape(-1, 3)
            at += n * 12
            m = struct.unpack_from("<I", data, at)[0]
            at += 4
            indices = np.frombuffer(data, "<u4", m, at).reshape(-1, 3)
            at += m * 4
            if version == 2:
                t = struct.unpack_from("<I", data, at)[0]
                at += 4 + t * 8
            if level == lod and m:
                out.append((slot, points.astype(float), indices.astype(int)))
    return out


def read_body(gender):
    v, f = [], []
    for line in open(os.path.join(ROOT, "build", "outfit_reference", f"body_{gender}.obj")):
        if line.startswith("v "):
            v.append([float(x) for x in line.split()[1:4]])
        elif line.startswith("f "):
            idx = [int(x.split("/")[0]) - 1 for x in line.split()[1:]]
            f += [(idx[0], idx[k], idx[k + 1]) for k in range(1, len(idx) - 1)]
    return np.array(v), np.array(f)


def colour_of(name, slot):
    base = CLOTHS.get(name.split("_")[0], (128, 128, 128))
    if slot in FIXED:
        return FIXED[slot]
    if slot == 0xF1:
        return tuple(int(c * 0.55 + 40) for c in base[::-1])
    return base


def draw(triangles, colours, yaw, centre_y, height):
    w, h = SIZE
    scale = h / height
    c, s = math.cos(yaw), math.sin(yaw)
    turn = np.array([[c, 0, -s], [0, 1, 0], [s, 0, c]])
    tri = triangles @ turn.T
    screen = np.empty_like(tri)
    screen[..., 0] = w / 2 + tri[..., 0] * scale
    screen[..., 1] = h / 2 - (tri[..., 1] - centre_y) * scale
    screen[..., 2] = tri[..., 2]
    normal = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    normal /= np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-12)
    light = np.array([0.35, 0.55, 0.75])
    light /= np.linalg.norm(light)
    image = np.full((h, w, 3), 52, np.uint8)
    depth = np.full((h, w), -1e9)
    for k in range(len(tri)):
        a, b, d = screen[k]
        lo = np.floor(np.minimum(np.minimum(a, b), d)).astype(int)
        hi = np.ceil(np.maximum(np.maximum(a, b), d)).astype(int)
        x0, y0, x1, y1 = max(lo[0], 0), max(lo[1], 0), min(hi[0], w - 1), min(hi[1], h - 1)
        if x0 > x1 or y0 > y1:
            continue
        area = (b[0] - a[0]) * (d[1] - a[1]) - (b[1] - a[1]) * (d[0] - a[0])
        if abs(area) < 1e-9:
            continue
        px, py = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        w0 = ((b[0] - px) * (d[1] - py) - (b[1] - py) * (d[0] - px)) / area
        w1 = ((d[0] - px) * (a[1] - py) - (d[1] - py) * (a[0] - px)) / area
        w2 = 1 - w0 - w1
        inside = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4)
        z = w0 * a[2] + w1 * b[2] + w2 * d[2]
        window = depth[y0:y1 + 1, x0:x1 + 1]
        front = inside & (z > window)
        if not front.any():
            continue
        window[front] = z[front]
        lambert = normal[k] @ light
        if normal[k][2] < 0:
            shade = 0.32
        else:
            shade = 0.42 + 0.6 * max(lambert, 0)
        image[y0:y1 + 1, x0:x1 + 1][front] = np.clip(np.array(colours[k]) * shade, 0, 255)
    return image


def outfit(gender, ids, lod):
    v, f = read_body(gender)
    triangles, colours = [v[f]], [np.tile((168, 128, 108), (len(f), 1))]
    for name in ids:
        for slot, points, indices in read_mmm(os.path.join(ROOT, "assets", "models", "outfits", f"civil_{name}_{gender}.mmm"), lod):
            triangles.append(points[indices])
            colours.append(np.tile(colour_of(name, slot), (len(indices), 1)))
    return np.concatenate(triangles), np.concatenate(colours)


def main():
    target, gender, *rows = sys.argv[1:]
    lod = int(os.environ.get("MM_PREVIEW_LOD", "0"))
    zoom = os.environ.get("MM_PREVIEW_ZOOM")
    centre_y, height = (float(x) for x in zoom.split(",")) if zoom else (0.94, 2.0)
    sheet = []
    for row in rows:
        triangles, colours = outfit(gender, [n for n in row.split(",") if n], lod)
        sheet.append(np.concatenate([draw(triangles, colours, yaw, centre_y, height) for yaw in (0.0, -0.75, -math.pi / 2, math.pi)], axis=1))
    Image.fromarray(np.concatenate(sheet, axis=0)).save(target)


if __name__ == "__main__":
    main()
