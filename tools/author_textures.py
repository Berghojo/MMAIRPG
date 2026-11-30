#!/usr/bin/env python3
"""Authors bespoke concept-art 2K PBR texture layers (.mmsc) for architectural stonework and ornate character fabrics/filigree."""
import argparse
import os
import struct
import numpy as np


def write_mmsc(path, size, tile_m, albedo_rgb, rough, normal_rgb, ao, height):
    with open(path + ".part", "wb") as f:
        f.write(b"MMSC" + struct.pack("<IIIf", 1, size, 0, float(tile_m)))
        for arr in (albedo_rgb, rough, normal_rgb, ao, height):
            f.write(np.ascontiguousarray(arr, dtype=np.uint8).tobytes())
    os.replace(path + ".part", path)


def fbm_periodic(size, octaves=5, base_freq=4, seed=42):
    rng = np.random.default_rng(seed)
    acc = np.zeros((size, size), dtype=np.float32)
    amp = 1.0
    norm = 0.0
    for k in range(octaves):
        freq = base_freq * (1 << k)
        grid = rng.uniform(-1.0, 1.0, (freq, freq)).astype(np.float32)
        up = np.repeat(np.repeat(grid, max(1, size // freq), axis=0), max(1, size // freq), axis=1)
        if up.shape[0] != size:
            y = np.linspace(0, freq, size, endpoint=False)
            x = np.linspace(0, freq, size, endpoint=False)
            iy = np.floor(y).astype(np.int32)
            ix = np.floor(x).astype(np.int32)
            fy = (y - iy)[:, None]
            fx = (x - ix)[None, :]
            wy = fy * fy * (3.0 - 2.0 * fy)
            wx = fx * fx * (3.0 - 2.0 * fx)
            iy1 = (iy + 1) % freq
            ix1 = (ix + 1) % freq
            c00 = grid[iy[:, None], ix[None, :]]
            c10 = grid[iy[:, None], ix1[None, :]]
            c01 = grid[iy1[:, None], ix[None, :]]
            c11 = grid[iy1[:, None], ix1[None, :]]
            up = (c00 * (1 - wx) + c10 * wx) * (1 - wy) + (c01 * (1 - wx) + c11 * wx) * wy
        else:
            from PIL import Image
            up = np.asarray(Image.fromarray(((grid * 0.5 + 0.5) * 255).astype(np.uint8)).resize((size, size), Image.BICUBIC), dtype=np.float32) / 127.5 - 1.0
        acc += up * amp
        norm += amp
        amp *= 0.52
    return acc / max(norm, 1e-5)


def normals_from_height(h, strength=6.0):
    dx = np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)
    dy = np.roll(h, -1, axis=0) - np.roll(h, 1, axis=0)
    nx = -dx * strength
    ny = dy * strength
    nz = np.ones_like(h)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz + 1e-8)
    n = np.stack([nx * inv * 0.5 + 0.5, ny * inv * 0.5 + 0.5, nz * inv * 0.5 + 0.5], axis=-1)
    return np.clip(n * 255.0, 0, 255).astype(np.uint8)


def author_gothic_stone(size=2048):
    rows, cols = 6, 4
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) / float(size)
    row_f = yy * rows
    row_i = np.floor(row_f).astype(np.int32)
    col_f = xx * cols + (row_i & 1) * 0.5
    col_i = np.floor(col_f).astype(np.int32) % cols
    ly = row_f - row_i
    lx = col_f - np.floor(col_f)

    rng = np.random.default_rng(101)
    tone_var = rng.uniform(-0.08, 0.08, (rows, cols)).astype(np.float32)
    block_tone = tone_var[row_i % rows, col_i]

    warp = fbm_periodic(size, octaves=4, base_freq=8, seed=11) * 0.014
    ex = np.minimum(lx, 1.0 - lx) * (rows / cols) + warp
    ey = np.minimum(ly, 1.0 - ly) + warp
    edge = np.minimum(ex, ey)
    joint = np.clip((edge - 0.025) / 0.045, 0.0, 1.0)
    bevel = np.sqrt(np.clip(joint, 0.0, 1.0))

    fine = fbm_periodic(size, octaves=6, base_freq=6, seed=19)
    chisel = np.sin((xx * 90.0 + yy * 18.0 + fine * 1.4) * np.pi) * 0.035
    weather = fbm_periodic(size, octaves=4, base_freq=3, seed=29)
    height = np.clip(0.14 + 0.72 * bevel + 0.10 * fine + chisel * joint, 0.0, 1.0)

    base = np.array([0.74, 0.69, 0.59], dtype=np.float32)[None, None, :]
    mortar = np.array([0.31, 0.28, 0.24], dtype=np.float32)[None, None, :]
    tint = base * (1.0 + block_tone[..., None] + 0.14 * fine[..., None] - 0.10 * np.clip(weather[..., None], 0.0, 1.0))
    albedo = np.clip(mortar * (1.0 - joint[..., None]) + tint * joint[..., None], 0.0, 1.0)
    albedo_u8 = np.clip((albedo ** (1.0 / 2.2)) * 255.0, 0, 255).astype(np.uint8)
    rough = np.clip((0.88 - 0.22 * bevel - 0.08 * fine) * 255.0, 0, 255).astype(np.uint8)
    ao = np.clip((0.36 + 0.64 * bevel - 0.08 * np.clip(-fine, 0.0, 1.0)) * 255.0, 0, 255).astype(np.uint8)
    normal = normals_from_height(height, strength=7.5)
    return albedo_u8, rough, normal, ao, (height * 255.0).astype(np.uint8)


def author_quilted(size=2048):
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) / float(size)
    u = xx * 8.0 + yy * 8.0
    v = xx * 8.0 - yy * 8.0
    du = np.abs(u - np.round(u))
    dv = np.abs(v - np.round(v))
    d = np.minimum(du, dv)
    puff = np.clip(1.0 - np.exp(-d * 10.0), 0.0, 1.0)
    stitch = np.exp(-((d - 0.015) / 0.012) ** 2) * (0.5 + 0.5 * np.cos(u * np.pi * 6.0) * np.cos(v * np.pi * 6.0))
    grain = fbm_periodic(size, octaves=5, base_freq=8, seed=71) * 0.06
    height = np.clip(0.22 + 0.62 * puff + 0.12 * stitch + grain, 0.0, 1.0)
    lum = np.clip(0.46 + 0.14 * puff + 0.06 * stitch + 0.35 * grain, 0.15, 0.92)
    albedo = np.stack([lum, lum * 0.99, lum * 0.97], axis=-1)
    albedo_u8 = np.clip(albedo * 255.0, 0, 255).astype(np.uint8)
    rough = np.clip((0.76 - 0.12 * puff) * 255.0, 0, 255).astype(np.uint8)
    ao = np.clip((0.42 + 0.58 * puff) * 255.0, 0, 255).astype(np.uint8)
    return albedo_u8, rough, normals_from_height(height, strength=6.5), ao, (height * 255.0).astype(np.uint8)


def author_brocade(size=2048):
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) / float(size)
    ax = xx * 6.0 * np.pi * 2.0
    ay = yy * 6.0 * np.pi * 2.0
    medallion = np.cos(ax) * np.cos(ay) + 0.45 * np.cos(ax * 2.0) * np.cos(ay * 2.0)
    scroll = np.sin(ax * 2.0 + np.sin(ay)) * np.cos(ay * 2.0 - np.sin(ax))
    pattern = np.clip((medallion * 0.55 + scroll * 0.45 + 0.25) * 0.8, 0.0, 1.0)
    weave = 0.05 * (np.sin(xx * size * 0.35) * np.cos(yy * size * 0.35))
    height = np.clip(0.32 + 0.48 * pattern + weave, 0.0, 1.0)
    lum = np.clip(0.42 + 0.24 * pattern + weave * 0.5, 0.18, 0.92)
    albedo = np.stack([lum * 1.02, lum * 0.98, lum * 0.90], axis=-1)
    albedo_u8 = np.clip(albedo * 255.0, 0, 255).astype(np.uint8)
    rough = np.clip((0.72 - 0.28 * pattern) * 255.0, 0, 255).astype(np.uint8)
    ao = np.clip((0.55 + 0.45 * pattern) * 255.0, 0, 255).astype(np.uint8)
    return albedo_u8, rough, normals_from_height(height, strength=5.0), ao, (height * 255.0).astype(np.uint8)


def author_filigree(size=2048):
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) / float(size)
    ax = xx * 4.0 * np.pi * 2.0
    ay = yy * 4.0 * np.pi * 2.0
    ring = np.exp(-((np.hypot(np.sin(ax * 0.5), np.sin(ay * 0.5)) - 0.55) / 0.14) ** 2)
    flourish = np.clip(0.5 + 0.5 * np.cos(ax * 2.0 + 1.5 * np.sin(ay)) * np.cos(ay * 2.0 - 1.5 * np.sin(ax)), 0.0, 1.0)
    relief = np.maximum(ring, flourish * 0.72)
    micro = fbm_periodic(size, octaves=4, base_freq=16, seed=88) * 0.05
    height = np.clip(0.25 + 0.62 * relief + micro, 0.0, 1.0)
    lum = np.clip(0.40 + 0.28 * relief + micro, 0.18, 0.95)
    albedo = np.stack([lum * 1.04, lum * 0.98, lum * 0.88], axis=-1)
    albedo_u8 = np.clip(albedo * 255.0, 0, 255).astype(np.uint8)
    rough = np.clip((0.54 - 0.26 * relief) * 255.0, 0, 255).astype(np.uint8)
    ao = np.clip((0.44 + 0.56 * relief) * 255.0, 0, 255).astype(np.uint8)
    return albedo_u8, rough, normals_from_height(height, strength=7.0), ao, (height * 255.0).astype(np.uint8)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--mmsc-dir", required=True)
    ap.add_argument("--size", type=int, default=2048)
    args = ap.parse_args()
    os.makedirs(args.mmsc_dir, exist_ok=True)
    layers = [
        ("city_concrete.mmsc", 2.4, author_gothic_stone),
        ("character_quilted.mmsc", 0.28, author_quilted),
        ("character_brocade.mmsc", 0.32, author_brocade),
        ("character_filigree.mmsc", 0.30, author_filigree),
    ]
    for filename, tile_m, fn in layers:
        out_path = os.path.join(args.mmsc_dir, filename)
        a, r, n, ao, h = fn(args.size)
        write_mmsc(out_path, args.size, tile_m, a, r, n, ao, h)
        print(f"Authored {out_path} ({args.size} px, tile {tile_m} m)")


if __name__ == "__main__":
    main()
