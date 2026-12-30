"""Draws the ice flowers of the camera glass: python tools/effects/frost.py <out.rgba> [preview.png]

Bent stems grow in from the edge and carry barbs at sixty degrees, which carry finer ones, like frost on a window.
Red = how late a spot freezes (0 at once, 1 never), green = thickness, blue and alpha = slope for the light bending through."""
import math
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

SIZE, FINER, ASPECT = 1024, 2, 16 / 9
WIDE, TALL = SIZE * FINER, SIZE * FINER
SIXTY = math.radians(58)


class Pane:
    """Places are in screen heights from the upper left corner, x running to ASPECT."""

    def __init__(self):
        self.strokes = []

    def line(self, a, b, late, width, strength):
        self.strokes.append((late, a, b, width, strength))

    def fern(self, dice, foot, heading, reach, late, depth=0):
        steps = max(int(reach / 0.0065), 3)
        bend = (dice.random() - 0.5) * (1.1 if depth == 0 else 0.35) / steps
        at, side = foot, 1
        for k in range(steps):
            share = k / steps
            heading += bend + (dice.random() - 0.5) * 0.035
            onward = (at[0] + math.cos(heading) * reach / steps, at[1] + math.sin(heading) * reach / steps)
            now = late + reach * share * 2.0
            self.line(at, onward, now, (3.4 if depth == 0 else 1.9 if depth == 1 else 1.0) * (1 - 0.7 * share), 1.0 if depth == 0 else 0.75 if depth == 1 else 0.5)
            at = onward
            if depth < 2 and k > 0:
                leaf = math.sin(math.pi * min(share * 0.85 + 0.12, 1)) * (0.75 + 0.5 * dice.random())
                for turn in (side, -side):
                    self.fern(dice, at, heading + turn * SIXTY, reach * (0.24 if depth == 0 else 0.20) * leaf + 0.004, now + 0.02, depth + 1)

    def drawn(self):
        late = Image.new("L", (WIDE, TALL), 255)
        thick = Image.new("L", (WIDE, TALL), 0)
        on_late, on_thick = ImageDraw.Draw(late), ImageDraw.Draw(thick)
        across, down = WIDE / ASPECT, TALL
        for when, a, b, width, strength in sorted(self.strokes, key=lambda stroke: -stroke[0]):
            places = [(a[0] * across, a[1] * down), (b[0] * across, b[1] * down)]
            on_late.line(places, fill=int(min(when, 0.95) * 255), width=max(int(round(width * 1.6)) + 2, 3))
            on_thick.line(places, fill=int(strength * 255), width=max(int(round(width)), 1))
        return late, thick


def edge_foot(dice, k, count):
    way = (k + dice.random()) / count * 2 * (ASPECT + 1)
    if way < ASPECT:
        return (way, -0.01), math.pi / 2
    if way < ASPECT + 1:
        return (ASPECT + 0.01, way - ASPECT), math.pi
    if way < 2 * ASPECT + 1:
        return (way - ASPECT - 1, 1.01), -math.pi / 2
    return (-0.01, way - 2 * ASPECT - 1), 0.0


def main():
    dice, pane = np.random.default_rng(12), Pane()
    count = 46
    for k in range(count):
        foot, inwards = edge_foot(dice, k, count)
        pane.fern(dice, foot, inwards + (dice.random() - 0.5) * 1.5, 0.10 + 0.22 * dice.random() ** 1.5, 0.12 * dice.random())
    late, thick = pane.drawn()
    soft = thick.filter(ImageFilter.GaussianBlur(2.2 * FINER))
    late = np.asarray(late.resize((SIZE, SIZE), Image.Resampling.BOX), np.float32) / 255
    fine = np.asarray(thick.resize((SIZE, SIZE), Image.Resampling.BOX), np.float32) / 255
    broad = np.asarray(soft.resize((SIZE, SIZE), Image.Resampling.BOX), np.float32) / 255
    slope_y, slope_x = np.gradient(broad)
    gamma = lambda c: np.where(c <= 0.0031308, c * 12.92, 1.055 * np.maximum(c, 1e-6) ** (1 / 2.4) - 0.055)
    picture = np.stack((gamma(late), gamma(np.clip(fine * 0.8 + broad * 0.35, 0, 1)), gamma(np.clip(0.5 - slope_x * 5, 0, 1)), np.clip(0.5 - slope_y * 5, 0, 1)), -1)
    pixels = (np.clip(picture, 0, 1) * 255 + 0.5).astype(np.uint8)
    with open(sys.argv[1], "wb") as raw:
        raw.write(b"MMRA" + struct.pack("<III", SIZE, SIZE, 1) + pixels.tobytes())
    if len(sys.argv) > 2:
        Image.fromarray((np.clip(fine * 0.8 + broad * 0.35, 0, 1) * 255).astype(np.uint8)).resize((1536, 864)).save(sys.argv[2])


if __name__ == "__main__":
    main()
