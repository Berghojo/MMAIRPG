"""Hand painting on the front view of a head: x outward (left half, mirrored), y up, millimetres from the nose tip."""
import math

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

WIDTH, LOW, HIGH = 80.0, -105.0, 135.0
BACK = -112.0
SCALE = 1024 / (HIGH - LOW)


class FrontPaint:
    """`colour` multiplies the skin, `hair` is how much of a pixel is brow (hair colour)."""

    def __init__(self):
        self.size = (int(WIDTH * SCALE), int((HIGH - LOW) * SCALE))
        self.colour = np.ones((self.size[1], self.size[0], 3), np.float32)
        self.hair = np.zeros((self.size[1], self.size[0]), np.float32)
        rows, columns = np.mgrid[0:self.size[1], 0:self.size[0]]
        self.x, self.y = (columns + 0.5) / SCALE, HIGH - (rows + 0.5) / SCALE

    def shape(self, outline, soft=0.25):
        """Filled outline that may cross the middle of the face; `soft` is the blur of its edge in mm."""
        picture = Image.new("L", (self.size[0] * 2, self.size[1]), 0)
        draw = ImageDraw.Draw(picture)
        for side in (1, -1):
            draw.polygon([((side * x + WIDTH) * SCALE, (HIGH - y) * SCALE) for x, y in outline], fill=255)
        picture = picture.filter(ImageFilter.GaussianBlur(soft * SCALE))
        return np.asarray(picture, np.float32)[:, self.size[0]:] / 255

    def stroke(self, points, widths, soft=0.2):
        """A brush stroke along the points with the given full widths in mm."""
        from mm_clay import curve_points
        rows = curve_points([(*p, w) for p, w in zip(points, widths)], 8)
        d = np.gradient(rows[:, :2], axis=0)
        n = np.stack([-d[:, 1], d[:, 0]], 1) / np.maximum(np.linalg.norm(d, axis=1), 1e-6)[:, None]
        half = np.maximum(rows[:, 2:3], 0) / 2
        return self.shape(np.vstack([rows[:, :2] + n * half, (rows[:, :2] - n * half)[::-1]]).tolist(), soft)

    def spot(self, centre, radii):
        r = np.hypot((self.x - centre[0]) / radii[0], (self.y - centre[1]) / radii[1])
        return np.clip(1 - r, 0, 1) ** 2 * (3 - 2 * np.clip(1 - r, 0, 1))

    def freckles(self, at, radii, count, size, factor):
        """Evenly spread dots over an ellipse, denser in its middle."""
        cover = np.zeros(self.hair.shape, np.float32)
        for i in range(1, count):
            angle, reach = i * 2.39996323, (i / count) ** 0.65
            x, y = at[0] + radii[0] * reach * math.cos(angle), at[1] + radii[1] * reach * math.sin(angle)
            r = size * (0.7 + 0.6 * ((i * 0.6180339887) % 1.0))
            cover = np.maximum(cover, np.clip((r - np.hypot(self.x - x, self.y - y)) / (0.4 * r), 0, 1))
        self.tint(cover, factor)

    def tint(self, cover, factor):
        self.colour *= 1 + cover[..., None] * (np.array(factor, np.float32) - 1)

    def paint(self, cover, factor):
        """Covers what is below instead of darkening it."""
        self.colour += cover[..., None] * (np.array(factor, np.float32) - self.colour)

    def brow(self, outline, soft=0.25):
        self.hair = np.maximum(self.hair, self.shape(outline, soft))

    def uv(self, points):
        """Front projection; what lies behind the ears gets the blank corner of the canvas."""
        across = np.clip(np.abs(points[:, 0]) / WIDTH, 0, 1)
        up = np.clip((points[:, 1] - LOW) / (HIGH - LOW), 0, 1)
        behind = points[:, 2] < BACK
        return np.stack([np.where(behind, 0.995, across), np.where(behind, 0.995, up)], axis=1)
