#!/usr/bin/env python3
"""Paints the minimal underwear onto the human skin: masks in the body UVs plus per-vertex marks.

    build/mm_charview --archetype 4 --body-obj <dir>/feminine.obj
    build/mm_charview --archetype 0 --body-obj <dir>/masculine.obj
    uv run -q --with numpy --with pillow python -I tools/bake_underwear.py <dir> build/mm_texbake

Writes into the last layer of assets/human/skin.dds (the other layers stay byte for byte):
    g  briefs: 1 feminine tanga, 0.5 masculine briefs (the masculine skin covers both)
    b  feminine bikini top
and assets/human/underwear.mhu ("MMUW", u32 count, one byte per body vertex: UnderwearMark bits of the
patterns running within MARK_REACH), so the skin simplification keeps full detail where an edge runs.
"""
import io
import os
import struct
import subprocess
import sys

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SKIN_DDS = os.path.join(ROOT, "assets", "human", "skin.dds")
MARKS = os.path.join(ROOT, "assets", "human", "underwear.mhu")
SIZE = 1024
EDGE = 0.0012
MARK_REACH = 0.02
GUTTER = 6
DDS_HEADER = 148
BC7_SRGB = 99
FEMININE_BRIEFS, FEMININE_TOP, MASCULINE_BRIEFS = 1, 2, 4


def load_obj(path):
    vertices, uvs, faces = [], [], []
    for line in open(path):
        if line.startswith("v "):
            vertices.append([float(x) for x in line.split()[1:4]])
        elif line.startswith("vt "):
            uvs.append([float(x) for x in line.split()[1:3]])
        elif line.startswith("f "):
            faces.append([int(t.split("/")[0]) - 1 for t in line.split()[1:4]])
    return np.array(vertices), np.array(uvs), np.array(faces)


def landmarks(p):
    midline = p[np.abs(p[:, 0]) < 1e-3]
    crotch = midline[:, 1].min()
    near = midline[midline[:, 1] < crotch + 0.01]
    centre_z = 0.5 * (near[:, 2].min() + near[:, 2].max())
    chest = (p[:, 0] > 0.03) & (p[:, 1] > crotch + 0.35) & (p[:, 1] < crotch + 0.6)
    tip = p[chest][np.argmax(p[chest][:, 2])]
    return crotch, centre_z, tip


def coverage(distance):
    return np.clip(0.5 - distance / EDGE, 0, 1)


def band(y, centre, half):
    return np.abs(y - centre) - half


def masculine_briefs(p, marks):
    crotch, centre_z, _ = marks
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    top = crotch + 0.115
    leg = np.where(z > centre_z, crotch - 0.012 + 0.7 * np.maximum(0, x - 0.03), crotch - 0.012 + 0.32 * np.maximum(0, x - 0.02))
    return np.where(x < 0.26, np.maximum(y - top, leg - y), 1.0)


def feminine_briefs(p, marks):
    crotch, centre_z, _ = marks
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    string = crotch + 0.1
    rise = y - (crotch - 0.012)
    width = np.where(z > centre_z, x - (0.01 + rise / 1.45), x - (0.006 + rise * 0.45))
    patch = np.maximum(width, np.maximum(y - string, -rise))
    return np.minimum(patch, np.where(x < 0.24, band(y, string, 0.0035), 1.0))


def segment_distance(px, py, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    t = np.clip(((px - a[0]) * dx + (py - a[1]) * dy) / (dx * dx + dy * dy), 0, 1)
    return np.hypot(px - a[0] - t * dx, py - a[1] - t * dy)


def triangle_distance(px, py, a, b, c):
    edge = np.minimum(np.minimum(segment_distance(px, py, a, b), segment_distance(px, py, b, c)), segment_distance(px, py, c, a))

    def side(p, q):
        return (q[0] - p[0]) * (py - p[1]) - (q[1] - p[1]) * (px - p[0])

    s1, s2, s3 = side(a, b), side(b, c), side(c, a)
    inside = ((s1 >= 0) & (s2 >= 0) & (s3 >= 0)) | ((s1 <= 0) & (s2 <= 0) & (s3 <= 0))
    return np.where(inside, -edge, edge)


def feminine_top(p, marks):
    _, _, tip = marks
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    tx, ty, tz = abs(tip[0]), tip[1], tip[2]
    under = ty - 0.06
    apex = (tx - 0.01, ty + 0.075)
    neck = (0.05, ty + 0.205)
    cups = np.where(z > tz - 0.12, triangle_distance(x, y, (tx - 0.065, under), (tx + 0.062, under), apex), 1.0)
    halter = np.where(z > tz - 0.2, segment_distance(x, y, apex, neck) - 0.0035, 1.0)
    neck_band = np.where((y > ty + 0.17) & ((z < tz - 0.2) | (x < 0.06)), band(y, neck[1], 0.004), 1.0)
    under_band = np.where((y < ty + 0.17) & (x < 0.17), band(y, under + 0.004, 0.004), 1.0)
    return np.minimum(np.minimum(cups, halter), np.minimum(neck_band, under_band))


def bake(vertices, uvs, faces, marks, pattern):
    value = np.zeros((SIZE, SIZE))
    hit = np.zeros((SIZE, SIZE), dtype=bool)
    u, v = uvs[:, 0] * SIZE, (1 - uvs[:, 1]) * SIZE
    for f in faces:
        xs, ys = u[f], v[f]
        x0, x1 = int(max(0, np.floor(xs.min()))), int(min(SIZE - 1, np.ceil(xs.max())))
        y0, y1 = int(max(0, np.floor(ys.min()))), int(min(SIZE - 1, np.ceil(ys.max())))
        if x1 < x0 or y1 < y0:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        d = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
        if abs(d) < 1e-12:
            continue
        w0 = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / d
        w1 = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / d
        w2 = 1 - w0 - w1
        inside = (w0 >= -0.02) & (w1 >= -0.02) & (w2 >= -0.02)
        if not inside.any():
            continue
        p = w0[inside][:, None] * vertices[f[0]] + w1[inside][:, None] * vertices[f[1]] + w2[inside][:, None] * vertices[f[2]]
        window = value[y0:y1 + 1, x0:x1 + 1]
        window[inside] = np.maximum(window[inside], coverage(pattern(p, marks)))
        hit[y0:y1 + 1, x0:x1 + 1] |= inside
    return value, hit


def grow_into_gutter(value, hit):
    for _ in range(GUTTER):
        total, count = np.zeros_like(value), np.zeros_like(value)
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            neighbour = np.roll(np.roll(hit, dy, 0), dx, 1)
            total += np.where(neighbour, np.roll(np.roll(value, dy, 0), dx, 1), 0)
            count += neighbour
        new = ~hit & (count > 0)
        value = np.where(new, total / np.maximum(count, 1), value)
        hit = hit | new
    return value


def to_srgb(c):
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)


def mip_chain_bytes(width, height, mips):
    return sum(max(1, (width >> i) // 4) * max(1, (height >> i) // 4) * 16 for i in range(mips))


def read_layer(dds, layer, chain, top_bytes):
    header = bytearray(dds[:DDS_HEADER])
    struct.pack_into("<I", header, 28, 1)
    struct.pack_into("<I", header, 128 + 12, 1)
    start = DDS_HEADER + layer * chain
    image = Image.open(io.BytesIO(bytes(header) + dds[start:start + top_bytes]))
    return np.asarray(image.convert("RGBA")).copy()


def write_masks(briefs, top, texbake, workdir):
    dds = open(SKIN_DDS, "rb").read()
    height, width = struct.unpack("<II", dds[12:20])
    mips = struct.unpack("<I", dds[28:32])[0]
    fmt, _, _, layers, _ = struct.unpack("<5I", dds[128:DDS_HEADER])
    assert fmt == BC7_SRGB, fmt
    chain = mip_chain_bytes(width, height, mips)
    assert len(dds) == DDS_HEADER + chain * layers
    last = read_layer(dds, layers - 1, chain, mip_chain_bytes(width, height, 1))
    last[..., 1] = np.round(to_srgb(briefs[::-1]) * 255)
    last[..., 2] = np.round(to_srgb(top[::-1]) * 255)
    raw, baked = os.path.join(workdir, "underwear_layer.rgba"), os.path.join(workdir, "underwear_layer.dds")
    open(raw, "wb").write(b"MMRA" + struct.pack("<III", width, height, 1) + last.tobytes())
    subprocess.run([texbake, "--rgba", raw, "--dds", baked], check=True)
    layer = open(baked, "rb").read()
    assert len(layer) == DDS_HEADER + chain
    open(SKIN_DDS, "wb").write(dds[:DDS_HEADER + (layers - 1) * chain] + layer[DDS_HEADER:])


def main():
    workdir, texbake = sys.argv[1], sys.argv[2]
    fv, fuv, ff = load_obj(os.path.join(workdir, "feminine.obj"))
    mv, muv, mf = load_obj(os.path.join(workdir, "masculine.obj"))
    assert len(fv) == len(mv)
    fl, ml = landmarks(fv), landmarks(mv)
    tanga, fhit = bake(fv, fuv, ff, fl, feminine_briefs)
    top, _ = bake(fv, fuv, ff, fl, feminine_top)
    briefs, mhit = bake(mv, muv, mf, ml, masculine_briefs)
    hit = fhit | mhit
    briefs = grow_into_gutter(np.maximum(tanga, 0.5 * briefs), hit)
    top = grow_into_gutter(top, fhit)
    write_masks(briefs, top, texbake, workdir)
    marks = np.zeros(len(fv), dtype=np.uint8)
    marks |= np.where(feminine_briefs(fv, fl) < MARK_REACH, FEMININE_BRIEFS, 0).astype(np.uint8)
    marks |= np.where(feminine_top(fv, fl) < MARK_REACH, FEMININE_TOP, 0).astype(np.uint8)
    marks |= np.where(masculine_briefs(mv, ml) < MARK_REACH, MASCULINE_BRIEFS, 0).astype(np.uint8)
    open(MARKS, "wb").write(b"MMUW" + struct.pack("<I", len(marks)) + marks.tobytes())
    print(f"briefs {(briefs > 0.5).sum()} texels, top {(top > 0.5).sum()} texels, marked vertices {(marks > 0).sum()} of {len(marks)}")


if __name__ == "__main__":
    main()
