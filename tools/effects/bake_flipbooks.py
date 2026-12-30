"""Bakes the flipbooks of the combat effects.

    python tools/effects/bake_flipbooks.py <workdir> [take ...] [--grid 128]
    python tools/effects/bake_flipbooks.py <workdir> --pack <raw.rgba>
    build/mm_texbake --rgba <raw.rgba> --dds assets/effects/flipbooks.dds

Each take is written as <workdir>/<take>.npy (frames, height, width, 4) plus a contact sheet to look at. The texture array
holds one layer per frame in the order of TAKES; `EFFECT_TAKES` (shaders_effects.hpp) mirrors that order."""
import argparse
import pathlib
import struct
import time

import numpy as np
import torch
from PIL import Image

from takes import FRAMES, TAKES

SIZE = 256


def framed(pictures):
    """Fades every picture out before its border and stores the glow with a square root, so dark embers keep their steps."""
    axis = (np.arange(SIZE) + 0.5) / SIZE * 2 - 1
    edge = np.maximum(np.abs(axis)[None], np.abs(axis)[:, None])
    window = np.clip((1 - edge) / 0.08, 0, 1)
    stack = np.stack([picture.numpy() for picture in pictures]).transpose(0, 2, 3, 1)
    return stack, window


def baked(name, grid):
    stack, window = framed(TAKES[name](grid, SIZE))
    if name in ("bolt", "wisps"):
        window = np.ones_like(window)
    glow = stack[..., 2]
    top = np.percentile(glow.max(axis=(1, 2)), 90)
    stack[..., 2] = np.sqrt(np.clip(glow / max(top, 1e-4), 0, 1)) * window
    stack[..., 3] *= window
    return (np.clip(stack, 0, 1) * 255 + 0.5).astype(np.uint8)


def contact_sheet(frames):
    picks = frames[:: max(len(frames) // 12, 1)][:12].astype(np.float32) / 255
    glow, cover = picks[..., 2:3] ** 2, picks[..., 3:4]
    smoke = (0.12 + 0.55 * picks[..., 1:2] + 0.3 * picks[..., 0:1]) * np.array([0.62, 0.58, 0.55])
    fire = np.clip(glow * np.array([2.6, 1.1, 0.35]) * 1.6, 0, 1)
    lit = np.clip(0.2 * (1 - cover) + smoke * cover + fire, 0, 1)
    rows = [np.concatenate(list(lit[k:k + 6]), 1) for k in (0, 6)]
    return Image.fromarray((np.concatenate(rows) * 255).astype(np.uint8))


def pack(workdir, out):
    """Colours are stored gamma coded because the texture is read as sRGB; the cover stays as it is."""
    stack = np.concatenate([np.load(workdir / f"{name}.npy") for name in TAKES]).astype(np.float32) / 255
    linear = stack[..., :3] ** np.array([1.0, 1.0, 2.0], np.float32)
    stack[..., :3] = np.where(linear <= 0.0031308, linear * 12.92, 1.055 * np.maximum(linear, 1e-6) ** (1 / 2.4) - 0.055)
    with open(out, "wb") as raw:
        raw.write(b"MMRA" + struct.pack("<III", SIZE, SIZE, len(stack)) + (np.clip(stack, 0, 1) * 255 + 0.5).astype(np.uint8).tobytes())


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("workdir", type=pathlib.Path)
    parser.add_argument("takes", nargs="*", default=[])
    parser.add_argument("--grid", type=int, default=128)
    parser.add_argument("--threads", type=int, default=2)
    parser.add_argument("--pack", type=pathlib.Path, help="writes all finished takes as raw layers for mm_texbake --rgba")
    options = parser.parse_args()
    if options.pack:
        return pack(options.workdir, options.pack)
    torch.set_num_threads(options.threads)
    torch.set_grad_enabled(False)
    options.workdir.mkdir(parents=True, exist_ok=True)
    for name in options.takes or TAKES:
        begun = time.time()
        frames = baked(name, options.grid)
        np.save(options.workdir / f"{name}.npy", frames)
        contact_sheet(frames).save(options.workdir / f"{name}.png")
        print(f"{name}: {len(frames)} Bilder, {time.time() - begun:.0f} s", flush=True)


if __name__ == "__main__":
    main()
