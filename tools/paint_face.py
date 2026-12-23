#!/usr/bin/env python3
"""Paints the face layer (assets/human/face_paint.dds): single brow hairs, lip creases, lid folds, flush and pores.

    python3 -I tools/paint_face.py assets/human/skin.dds build/face_paint.rgba [preview directory]
    build-check/mm_texbake --rgba build/face_paint.rgba --dds assets/human/face_paint.dds

The canvas is an upright face, 1024^2, cut from the body's UV layout (FACE_ORIGIN, FACE_SPAN; mirrored in
shaders_mesh.hpp): column = v, row = u, top = forehead. skin.dds gives the place of the brows (alpha of the two body
layers) and the lips (red of the last layer). One layer per body (female, male):
    rgb  colour multiplier x0.5 (sRGB)
    a    brow coverage, hair by hair
Every mark is placed by hand or by an even, repeatable spread; there are no seeds.
"""
import io
import math
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw

SIZE = 1024
OVERSAMPLE = 3
FACE_ORIGIN, FACE_SPAN = (0.72, 0.343), 0.28
GOLDEN_SHARE, SILVER_SHARE = 0.6180339887, 0.7548776662
FEMALE, MALE = 0, 1
BROW_HAIRS = {FEMALE: 170, MALE: 215}
BROW_THICKNESS = {FEMALE: 1.0, MALE: 1.35}
EYE_COLUMN, EYE_ROW = 0.128, 0.418
MOUTH_ROW = 0.686


def spread(i, salt=0.0, share=GOLDEN_SHARE):
    return (i * share + salt) % 1.0


def read_layers(path):
    data = open(path, "rb").read()
    header = bytearray(data[:148])
    count = struct.unpack("<I", header[140:144])[0]
    header[140:144] = struct.pack("<I", 1)
    step = (len(data) - 148) // count
    return [np.asarray(Image.open(io.BytesIO(bytes(header) + data[148 + k * step:148 + (k + 1) * step])).convert("RGBA"))
            for k in range(count)]


def face_channel(layer, channel):
    """One channel of a body layer on the upright face canvas, as 0..1."""
    height, width = layer.shape[:2]
    u0, v0 = int(FACE_ORIGIN[0] * width), int(FACE_ORIGIN[1] * height)
    u1, v1 = int((FACE_ORIGIN[0] + FACE_SPAN) * width), int((FACE_ORIGIN[1] + FACE_SPAN) * height)
    cut = layer[v0:v1, u0:u1, channel].T
    return np.asarray(Image.fromarray(cut.copy()).resize((SIZE, SIZE), Image.Resampling.BICUBIC), float) / 255.0


def blurred(image, radius):
    reach = math.ceil(3 * radius)
    kernel = np.exp(-0.5 * (np.arange(-reach, reach + 1) / radius) ** 2)
    kernel /= kernel.sum()
    for axis in (0, 1):
        padding = [(reach, reach) if a == axis else (0, 0) for a in (0, 1)]
        padded = np.pad(image, padding, mode="edge")
        image = sum(w * np.take(padded, np.arange(k, k + SIZE), axis=axis) for k, w in enumerate(kernel))
    return image


class Strokes:
    """Tapered strokes drawn large and averaged down."""

    def __init__(self):
        self.image = Image.new("L", (SIZE * OVERSAMPLE, SIZE * OVERSAMPLE), 0)
        self.draw = ImageDraw.Draw(self.image)

    def curve(self, points, width, strength=1.0):
        count = len(points) - 1
        for k in range(count):
            t = (k + 0.5) / count
            taper = (0.55 + 0.45 * math.sin(math.pi * min(1.0, t + 0.35))) * (1.0 - 0.6 * t)
            a, b = points[k], points[k + 1]
            self.draw.line([(a[0] * OVERSAMPLE, a[1] * OVERSAMPLE), (b[0] * OVERSAMPLE, b[1] * OVERSAMPLE)],
                           fill=int(255 * strength), width=max(1, round(width * taper * OVERSAMPLE)))

    def coverage(self):
        return np.asarray(self.image.resize((SIZE, SIZE), Image.Resampling.BOX), float) / 255.0


def brow_band(mask, side):
    """Centre row and half height of the old brow per column, from the bridge of the nose outwards."""
    middle = SIZE // 2
    columns = range(middle, SIZE) if side > 0 else range(middle - 1, -1, -1)
    band = []
    for x in columns:
        rows = np.nonzero(mask[:, x] > 0.25)[0]
        if len(rows):
            band.append((x, 0.5 * (rows[0] + rows[-1]), 0.5 * (rows[-1] - rows[0]) + 1.0))
    band = np.array(band)
    for column in (1, 2):
        padded = np.pad(band[:, column], 6, mode="edge")
        band[:, column] = np.convolve(padded, np.ones(13) / 13, mode="valid")
    return band


def paint_brows(mask, body):
    strokes = Strokes()
    for side in (1, -1):
        band = brow_band(mask, side)
        for i in range(BROW_HAIRS[body]):
            along = 0.985 * spread(i) ** 1.15
            across = 2.0 * spread(i, 0.31, SILVER_SHARE) - 1.0
            x, centre, half = band[int(along * (len(band) - 1))]
            half *= BROW_THICKNESS[body]
            root = np.array([x, centre + across * half * 0.85 + 2.0])
            rising = (1.0 - along) ** 2.2
            lean = -1.15 * rising + 0.30 * along - 0.62 * across * (1.0 - 0.5 * along)
            heading = math.atan2(lean, 0.45 + 0.8 * along) + 0.22 * (spread(i, 0.77) - 0.5)
            length = (17.0 + 9.0 * spread(i, 0.13)) * (1.0 - 0.35 * along) * BROW_THICKNESS[body] ** 0.5
            points = []
            for k in range(7):
                t = k / 6
                turned = heading + 0.35 * t * (1.0 if heading < 0 else -0.6)
                points.append(root + length * t * np.array([side * math.cos(turned), math.sin(turned)]))
            strokes.curve(points, 1.35, 0.45 + 0.55 * spread(i, 0.5))
    return np.clip(np.maximum(strokes.coverage(), 0.16 * blurred(mask, 3.0)), 0, 1)


ROWS, COLUMNS = np.mgrid[0:SIZE, 0:SIZE] / SIZE


def spot(column, row, width, height):
    """Soft spot on both halves of the face (column measured from the middle)."""
    x = np.abs(COLUMNS - 0.5) - column
    return np.exp(-(x / width) ** 2 - ((ROWS - row) / height) ** 2)


def tint(colour, amount, strength):
    return colour * (1.0 + (np.array(strength) - 1.0) * amount[..., None])


def dots(count, salt, radius, inside):
    """Evenly spread soft dots, thinned out where `inside` (0..1) is low."""
    image = Image.new("L", (SIZE * 2, SIZE * 2), 0)
    draw = ImageDraw.Draw(image)
    for i in range(1, count):
        x, y = spread(i, salt, SILVER_SHARE), spread(i, salt * 1.7, 0.5698402910)
        if inside[int(y * SIZE), int(x * SIZE)] <= spread(i, 0.19):
            continue
        r = 2 * radius * (0.7 + 0.6 * spread(i, 0.43))
        draw.ellipse([2 * SIZE * x - r, 2 * SIZE * y - r, 2 * SIZE * x + r, 2 * SIZE * y + r], fill=int(150 + 105 * spread(i, 0.9)))
    return np.asarray(image.resize((SIZE, SIZE), Image.Resampling.BOX), float) / 255.0


def lid_folds():
    strokes = Strokes()
    for side in (1, -1):
        for lift, strength in ((0.034, 1.0), (0.030, 0.5)):
            points = []
            for k in range(25):
                t = k / 24
                column = EYE_COLUMN - 0.043 + 0.096 * t
                row = EYE_ROW - lift * math.sin(math.pi * (0.10 + 0.84 * t)) ** 0.7
                points.append((SIZE * (0.5 + side * column), SIZE * row))
            strokes.curve(points, 3.2, strength)
    return blurred(strokes.coverage(), 1.3)


def lip_creases(lips):
    strokes = Strokes()
    for i in range(46):
        column = 0.066 * (2.0 * (i + 0.5) / 46 - 1.0)
        for direction in (-1, 1):
            reach = 0.030 * math.sqrt(max(0.0, 1.0 - (column / 0.074) ** 2)) * (0.55 + 0.45 * spread(i, 0.2 * direction))
            points = [(SIZE * (0.5 + column * (1.0 + 0.10 * t)), SIZE * (MOUTH_ROW + direction * reach * t)) for t in (0.05, 0.35, 0.7, 1.0)]
            strokes.curve(points, 1.6, 0.45 + 0.55 * spread(i, 0.6))
    return blurred(strokes.coverage(), 0.7) * lips


def paint_colour(lips, body):
    skin = np.clip(1.0 - 1.4 * lips, 0, 1)
    colour = np.ones((SIZE, SIZE, 3))
    warm = 0.8 if body == FEMALE else 1.0
    colour = tint(colour, spot(0.175, 0.565, 0.075, 0.070) * skin, (1.05, 1.0 - 0.09 * warm, 1.0 - 0.10 * warm))
    colour = tint(colour, spot(0.0, 0.555, 0.040, 0.035), (1.05, 0.90, 0.88))
    colour = tint(colour, spot(0.0, 0.800, 0.060, 0.035), (1.03, 0.95, 0.94))
    colour = tint(colour, spot(0.0, 0.240, 0.200, 0.080), (1.01, 1.0, 0.95))
    colour = tint(colour, spot(EYE_COLUMN - 0.010, 0.462, 0.055, 0.018), (0.93, 0.89, 0.92))
    colour = tint(colour, spot(EYE_COLUMN, 0.392, 0.062, 0.020), (0.95, 0.90, 0.90))
    colour = tint(colour, spot(0.050, 0.590, 0.010, 0.012), (0.90, 0.82, 0.80))
    colour = tint(colour, lid_folds(), (0.66, 0.56, 0.54))
    oily = np.clip(1.2 * spot(0.0, 0.50, 0.060, 0.12) + spot(0.100, 0.545, 0.075, 0.060) + 0.35 * spot(0.0, 0.26, 0.22, 0.09) + 0.4 * spot(0.0, 0.80, 0.09, 0.05), 0, 1)
    pore_strength = 0.72 if body == MALE else 0.84
    colour = tint(colour, blurred(dots(26000, 0.21, 0.95, oily * skin), 0.5), (pore_strength + 0.04, pore_strength, pore_strength))
    mottled = blurred(dots(2600, 0.57, 6.5, np.full((SIZE, SIZE), 0.6)), 4.0) - 0.22
    colour *= 1.0 + mottled[..., None] * np.array([0.05, -0.05, -0.06]) * skin[..., None]
    if body == FEMALE:
        colour = tint(colour, blurred(dots(420, 0.83, 1.7, 0.55 * spot(0.09, 0.54, 0.10, 0.05)), 0.8) * skin, (0.88, 0.78, 0.70))
    colour = tint(colour, lip_creases(np.clip(1.5 * lips, 0, 1)), (0.80, 0.70, 0.70))
    border = np.clip(np.minimum.reduce([ROWS, 1 - ROWS, COLUMNS, 1 - COLUMNS]) / 0.05, 0, 1)
    return 1.0 + (colour - 1.0) * border[..., None]


def to_srgb(c):
    return np.where(c <= 0.0031308, 12.92 * c, 1.055 * np.maximum(c, 1e-9) ** (1 / 2.4) - 0.055)


def main():
    source, out = sys.argv[1], sys.argv[2]
    layers = read_layers(source)
    lips = np.clip(face_channel(layers[-1], 0) * 1.3, 0, 1)
    with open(out, "wb") as f:
        f.write(b"MMRA" + struct.pack("<III", SIZE, SIZE, 2))
        for body in (FEMALE, MALE):
            mask = face_channel(layers[body], 3)
            rgba = np.zeros((SIZE, SIZE, 4), np.uint8)
            rgba[..., :3] = np.round(to_srgb(np.clip(paint_colour(lips, body) * 0.5, 0, 1)) * 255)
            rgba[..., 3] = np.round(paint_brows(mask, body) * 255)
            f.write(rgba.tobytes())
            if len(sys.argv) > 3:
                name = os.path.join(sys.argv[3], f"face_paint_{body}")
                Image.fromarray(rgba[..., :3]).save(name + ".png")
                Image.fromarray(rgba[..., 3]).save(name + "_brows.png")


if __name__ == "__main__":
    main()
