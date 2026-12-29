"""Mixes the metal colours of the titans from the town's own textures (fixed recipe).

python3 tools/blender/titans/paint_metal.py  ->  assets/models/env/tex/{patina,iron_scorched,iron_crimson,iron_worn}_bc.png
"""

import os

import numpy as np
from PIL import Image

TEX = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))), "assets", "models", "env", "tex")
SIZE = 512


def load(name):
    return np.asarray(Image.open(os.path.join(TEX, name + "_bc.png")).convert("RGB").resize((SIZE, SIZE), Image.LANCZOS), np.float32) / 255


def smooth(x, low, high):
    t = np.clip((x - low) / (high - low), 0, 1)
    return (t * t * (3 - 2 * t))[..., None]


def save(name, rgb):
    Image.fromarray((np.clip(rgb, 0, 1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(TEX, name + "_bc.png"), optimize=True)
    print(name, (rgb.mean(axis=(0, 1)) * 255).round())


iron, rust, copper = load("iron"), load("iron_rust"), load("copper")
flecks = np.roll(iron.mean(axis=2), 130, axis=1)
clouds = np.roll(copper.mean(axis=2), 90, axis=0)
clouds = (clouds - clouds.min()) / np.ptp(clouds)
wear = (flecks - flecks.min()) / np.ptp(flecks)

brown = rust * (0.72, 0.60, 0.52) * (0.62 + 0.9 * iron.mean(axis=2, keepdims=True))
verdigris = copper * (0.98, 0.82, 0.76)
save("patina", brown + (verdigris - brown) * smooth(clouds * 0.8 + wear * 0.5, 0.5, 0.86) * 0.85)
save("iron_scorched", iron * (1.10, 0.86, 0.74))
red = rust * (0.70, 0.26, 0.22)
save("iron_crimson", red + (iron * (1.1, 0.9, 0.8) - red) * smooth(wear, 0.62, 0.8) * 0.85)
worn = iron * (1.25, 1.02, 0.90)
save("iron_worn", worn + (rust * (0.86, 0.60, 0.46) - worn) * smooth(clouds * 0.65 + wear * 0.6, 0.45, 0.85) * 0.75)


def cast(name, colour, spots, spot_share):
    """Old cast metal: one calm colour with soft clouds and few darker spots, no polish."""
    grain = 0.86 + 0.22 * wear[..., None] + 0.12 * (clouds[..., None] - 0.5)
    base = np.array(colour) * grain
    save(name, base + (np.array(spots) * grain - base) * smooth(clouds * 0.7 + wear * 0.5, 0.62, 0.95) * spot_share)


cast("bronze_old", (0.60, 0.43, 0.26), (0.36, 0.27, 0.19), 0.7)
cast("bronze_rubbed", (0.72, 0.53, 0.31), (0.46, 0.33, 0.20), 0.5)
cast("iron_brown", (0.44, 0.38, 0.33), (0.46, 0.27, 0.17), 0.6)
cast("iron_dark", (0.33, 0.29, 0.27), (0.27, 0.20, 0.17), 0.6)
cast("plate_green", (0.47, 0.41, 0.34), (0.30, 0.41, 0.35), 0.75)
cast("plate_red", (0.47, 0.25, 0.21), (0.40, 0.34, 0.30), 0.7)
