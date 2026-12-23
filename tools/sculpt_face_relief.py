#!/usr/bin/env python3
"""Lays the fine relief of the face (assets/human/face_relief.dds): pores, skin grain, lines and lip creases.

    python3 -I tools/sculpt_face_relief.py assets/human/skin.dds build/face_relief.rgba [preview directory]
    build-check/mm_texbake --rgba-normal build/face_relief.rgba --dds assets/human/face_relief.dds

Same upright canvas as tools/paint_face.py (column = v, row = u, FACE_ORIGIN, FACE_SPAN), 2048^2, one layer per body
(female, male). The relief is modelled as a height in millimetres and written as tangent normals of the body UVs.
Every mark is placed by hand or by an even, repeatable spread; there are no seeds.
"""
import math
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from paint_face import EYE_COLUMN, EYE_ROW, FEMALE, MALE, MOUTH_ROW, SILVER_SHARE, face_channel, read_layers, spread

SIZE = 2048
CANVAS_MILLIMETRES = 250.0
TEXEL = CANVAS_MILLIMETRES / SIZE
ROWS, COLUMNS = np.mgrid[0:SIZE, 0:SIZE] / SIZE


def blurred(image, texels):
    reach = max(1, math.ceil(3 * texels))
    kernel = np.exp(-0.5 * (np.arange(-reach, reach + 1) / texels) ** 2)
    kernel /= kernel.sum()
    for axis in (0, 1):
        padded = np.pad(image, [(reach, reach) if a == axis else (0, 0) for a in (0, 1)], mode="edge")
        image = sum(w * np.take(padded, np.arange(k, k + SIZE), axis=axis) for k, w in enumerate(kernel))
    return image


def spot(column, row, width, height):
    x = np.abs(COLUMNS - 0.5) - column
    return np.exp(-(x / width) ** 2 - ((ROWS - row) / height) ** 2)


def uneven(i, salt):
    """A fixed irregular offset, -0.5..0.5, that breaks up the lattice of an even spread."""
    return (math.sin(12.9898 * i + 78.233 * salt) * 43758.5453) % 1.0 - 0.5


def dimples(count, salt, millimetres, inside):
    """Evenly spread round dimples, 0..1 deep, missing where `inside` is low."""
    image = Image.new("L", (SIZE * 2, SIZE * 2), 0)
    draw = ImageDraw.Draw(image)
    radius = millimetres / TEXEL
    apart = 1.0 / math.sqrt(count)
    for i in range(1, count):
        x = (spread(i, salt, SILVER_SHARE) + 1.3 * apart * uneven(i, salt)) % 1.0
        y = (spread(i, salt * 1.7, 0.5698402910) + 1.3 * apart * uneven(i, salt + 3.0)) % 1.0
        here = inside[int(y * SIZE), int(x * SIZE)]
        if here <= spread(i, 0.19):
            continue
        r = radius * (0.7 + 0.6 * spread(i, 0.43))
        draw.ellipse([2 * SIZE * x - r, 2 * SIZE * y - r, 2 * SIZE * x + r, 2 * SIZE * y + r], fill=int(110 + 145 * spread(i, 0.9)))
    return blurred(np.asarray(image.resize((SIZE, SIZE), Image.Resampling.BOX), float) / 255.0, 0.35 * radius)


def lines(strokes, blur_millimetres):
    """Creases given as (points in canvas shares measured from the middle, millimetres wide, depth 0..1), on both halves."""
    image = Image.new("L", (SIZE * 2, SIZE * 2), 0)
    draw = ImageDraw.Draw(image)
    for points, width, depth in strokes:
        for side in (-1.0, 1.0):
            at = [(2 * SIZE * (0.5 + side * x), 2 * SIZE * y) for x, y in points]
            for k in range(len(at) - 1):
                fade = math.sin(math.pi * (k + 0.7) / (len(at) + 0.4)) ** 0.6
                draw.line([at[k], at[k + 1]], fill=int(255 * depth * fade), width=max(1, round(2 * width / TEXEL)))
    return blurred(np.asarray(image.resize((SIZE, SIZE), Image.Resampling.BOX), float) / 255.0, blur_millimetres / TEXEL)


def bowed(start, end, bow, count=17):
    (x0, y0), (x1, y1) = start, end
    return [(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t + bow * math.sin(math.pi * t)) for t in (k / (count - 1) for k in range(count))]


def expression_lines(body):
    male = body == MALE
    strokes = []
    for row, depth in ((0.215, 0.5), (0.258, 0.7), (0.300, 0.5)):
        strokes.append((bowed((0.0, row), (0.170, row + 0.012), -0.012), 0.55, depth * (0.55 if male else 0.16)))
    strokes.append((bowed((0.020, 0.352), (0.026, 0.392), 0.0), 0.5, 0.55 if male else 0.15))
    for k, (drop, reach) in enumerate(((-0.020, 0.038), (-0.002, 0.046), (0.016, 0.040))):
        strokes.append((bowed((0.192, 0.420 + 0.35 * drop), (0.192 + reach, 0.420 + drop), 0.002 * (k - 1)), 0.35, 0.60 if male else 0.22))
    for k in range(3):
        strokes.append((bowed((0.088 + 0.006 * k, 0.450 + 0.009 * k), (0.168 + 0.004 * k, 0.446 + 0.011 * k), 0.012), 0.35, (0.50 if male else 0.28) * (1.0 - 0.2 * k)))
    strokes.append((bowed((0.064, 0.590), (0.108, 0.680), 0.006), 0.9, 0.55 if male else 0.22))
    strokes.append((bowed((0.0, 0.752), (0.055, 0.746), 0.004), 0.9, 0.45 if male else 0.30))
    return strokes


def lip_lines(lips):
    strokes = []
    for i in range(30):
        column = 0.072 * (i + 0.5) / 30
        for direction in (-1, 1):
            reach = (0.060 if direction < 0 else 0.050) * math.sqrt(max(0.0, 1.0 - (column / 0.076) ** 2)) * (0.6 + 0.4 * spread(i, 0.2 * direction))
            strokes.append((bowed((column, MOUTH_ROW + 0.003 * direction), (column * 1.10, MOUTH_ROW + direction * reach), 0.0, 6), 0.32, 0.45 + 0.55 * spread(i, 0.6)))
    return lines(strokes, 0.16) * lips


def model_height(lips, brows, body):
    """Height of the skin over the smooth face, in millimetres."""
    male = body == MALE
    skin = np.clip(1.0 - 1.4 * lips, 0, 1)
    eyes = np.clip(1.6 * spot(EYE_COLUMN, EYE_ROW + 0.006, 0.062, 0.030), 0, 1)
    bare = skin * (1.0 - eyes)
    oily = np.clip(1.1 * spot(0.0, 0.50, 0.060, 0.12) + 1.1 * spot(0.095, 0.545, 0.075, 0.060) + 0.55 * spot(0.0, 0.27, 0.22, 0.09)
                   + 0.6 * spot(0.0, 0.80, 0.09, 0.05), 0, 1)
    height = np.zeros((SIZE, SIZE))
    coarse = 1.0 if male else 0.62
    height -= 0.052 * coarse * dimples(30000, 0.21, 0.26, oily * bare)
    height -= 0.026 * coarse * dimples(90000, 0.37, 0.19, 0.75 * bare)
    grain = blurred(dimples(60000, 0.73, 0.34, np.full((SIZE, SIZE), 0.8)), 1.2)
    height += 0.030 * coarse * (grain - grain.mean()) * bare
    waves = blurred(dimples(5000, 0.57, 1.5, np.full((SIZE, SIZE), 0.7)), 7.0)
    height += (0.10 if male else 0.05) * (waves - waves.mean()) * bare
    if male:
        beard = np.clip(spot(0.0, 0.800, 0.17, 0.075) + spot(0.17, 0.740, 0.055, 0.11) + spot(0.0, 0.628, 0.085, 0.022), 0, 1)
        height += 0.030 * dimples(26000, 0.47, 0.17, beard * bare)
    height -= 0.16 * lines(expression_lines(body), 0.34) * skin
    height -= 0.10 * lip_lines(np.clip(1.5 * lips, 0, 1))
    height += 0.05 * np.clip(blurred(lips, 5.0) * (1.0 - blurred(lips, 5.0)) * 4.0, 0, 1)
    return height * (1.0 - 0.6 * np.clip(blurred(brows, 4.0), 0, 1))


def upscaled(channel):
    return np.asarray(Image.fromarray((channel * 255).astype(np.uint8)).resize((SIZE, SIZE), Image.Resampling.BICUBIC), float) / 255.0


def normals(height):
    along_row, along_column = np.gradient(height / TEXEL)
    normal = np.stack([-along_row, -along_column, np.ones_like(height)], -1)
    return normal / np.linalg.norm(normal, axis=-1, keepdims=True)


def main():
    source, out = sys.argv[1], sys.argv[2]
    layers = read_layers(source)
    lips = upscaled(np.clip(face_channel(layers[-1], 0) * 1.3, 0, 1))
    with open(out, "wb") as f:
        f.write(b"MMRA" + struct.pack("<III", SIZE, SIZE, 2))
        for body in (FEMALE, MALE):
            height = model_height(lips, upscaled(face_channel(layers[body], 3)), body)
            rgba = np.full((SIZE, SIZE, 4), 255, np.uint8)
            rgba[..., :3] = np.round((normals(height) * 0.5 + 0.5) * 255)
            f.write(rgba.tobytes())
            if len(sys.argv) > 3:
                slope = normals(height)
                shade = np.clip(0.6 + 0.8 * slope[..., 0] - 0.8 * slope[..., 1], 0, 1)
                Image.fromarray((shade * 255).astype(np.uint8)).save(os.path.join(sys.argv[3], f"face_relief_{body}.png"))


if __name__ == "__main__":
    main()
