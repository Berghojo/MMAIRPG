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
        self.toned, self.brow_tone = np.zeros_like(self.hair), None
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
        """Drawn in the hair colour, or in `brow_tone` where the hair is too pale for brows."""
        cover = self.shape(outline, soft)
        if self.brow_tone:
            self.toned = np.maximum(self.toned, cover)
        else:
            self.hair = np.maximum(self.hair, cover)

    def clear_brows(self):
        self.hair[:] = 0
        self.toned[:] = 0

    def lay_toned_brows(self):
        if self.brow_tone:
            self.paint(self.toned * 0.9, self.brow_tone)

    def deepen(self, eye_height, chin, strong):
        """Light and shadow laid over the finished painting, so the face keeps its bones in flat light and from afar:
        eye sockets, cheek hollows, temples, sides of the nose, under nose, lip and jaw dark; brow, nose, cheekbones and chin light."""
        mouth = -0.42 * chin
        shade = np.array((0.70, 0.56, 0.52))
        dark = lambda cover, share: self.tint(cover * share * strong, shade)
        light = lambda cover, share: self.tint(cover, tuple(1 + share * v for v in (1.0, 0.86, 0.72)))
        dark(self.spot((31, eye_height + 7), (27, 15)), 0.62)
        dark(self.spot((13, eye_height + 1), (10, 17)), 0.60)
        dark(self.stroke([(66, 4), (56, -16), (44, -34), (36, -48)], [16, 17, 12, 4], 5.0), 0.62)
        dark(self.spot((72, eye_height + 24), (18, 34)), 0.55)
        dark(self.stroke([(9.5, 34), (9, 12), (13, -2)], [3, 5, 5], 2.2), 0.42)
        dark(self.spot((0, -13.5), (15, 6.5)), 0.70)
        dark(self.spot((0, mouth - 15), (17, 6)), 0.62)
        dark(self.stroke([(17, -8), (24, -20), (29, -32)], [1.5, 3.5, 1.5], 1.6), 0.36)
        dark(self.stroke([(0, -chin - 7), (26, -chin - 1), (50, -chin + 24), (66, -chin + 52)], [11, 11, 10, 7], 4.0), 0.60)
        light(self.spot((0, eye_height + 40), (34, 24)), 0.10)
        light(self.stroke([(0, 40), (0, 20), (0, 3)], [3.5, 4, 7], 1.6), 0.16)
        light(self.spot((44, eye_height - 24), (18, 10)), 0.13)
        light(self.spot((0, -chin + 11), (13, 9)), 0.10)

    def clear_edge(self, width=6.0):
        """The outer edge stays bare skin: the sides of the head are drawn with it."""
        bare = np.clip((self.x - (WIDTH - 1.5 - width)) / width, 0, 1)[..., None]
        self.colour += (1 - self.colour) * bare

    def uv(self, points):
        """Front projection; what lies behind the ears gets the blank corner of the canvas."""
        across = np.clip(np.abs(points[:, 0]) / WIDTH, 0, 1)
        up = np.clip((points[:, 1] - LOW) / (HIGH - LOW), 0, 1)
        behind = points[:, 2] < BACK
        return np.stack([np.where(behind, 0.995, across), np.where(behind, 0.995, up)], axis=1)
