"""Hand-painted surfaces for streets, walls and roofs: stones with a light upper edge, a dark lower edge and visible strokes.

Used by the recipes in textures.py. Every layout tiles, colours are sRGB triples, lengths are shares of the tile.
"""

import numpy as np

LIT_EDGE = 0.24
SHADED_EDGE = 0.30


def smooth(lo, hi, x):
    t = np.clip((x - lo) / (hi - lo), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def strokes(rng, size, across, along):
    """Tileable streaks: `across` cells over the height, `along` cells over the width."""
    grid = rng.random((across, along)).astype(np.float32)

    def axis(cells):
        t = np.arange(size, dtype=np.float32) * cells / size
        i = np.floor(t).astype(int) % cells
        f = t - np.floor(t)
        return i, (i + 1) % cells, f * f * (3 - 2 * f)

    y0, y1, fy = axis(across)
    x0, x1, fx = axis(along)
    top = grid[y0][:, x0] * (1 - fx) + grid[y0][:, x1] * fx
    low = grid[y1][:, x0] * (1 - fx) + grid[y1][:, x1] * fx
    return top * (1 - fy)[:, None] + low * fy[:, None]


def wobble(rng, size, cells, reach):
    return (strokes(rng, size, cells, cells) - 0.5) * 2.0 * reach


class Stones:
    """Rows of stones with uneven widths: distance to the joint, position inside the stone and one random value per stone."""

    def __init__(self, rng, size, rows, cols, gap, corner, uneven=0.28, waver=0.004, even_rows=False, arches=0, arch_rise=0.0, bond=False):
        y, x = np.mgrid[0:size, 0:size].astype(np.float32) / size
        x = (x + wobble(rng, size, 13, waver)) % 1.0
        y = (y + wobble(rng, size, 11, waver)) % 1.0
        if arches:
            within = (x * arches) % 1.0
            y = (y + arch_rise * (1.0 - (2.0 * within - 1.0) ** 2)) % 1.0
        heights = 1.0 + rng.uniform(-uneven, uneven, rows) * (0.0 if even_rows or bond else 0.5)
        edges_y = np.concatenate([[0.0], np.cumsum(heights / heights.sum())])
        row = np.clip(np.searchsorted(edges_y, y, side="right") - 1, 0, rows - 1)
        self.fx, self.fy = np.zeros_like(x), np.zeros_like(x)
        self.key, self.second = np.zeros_like(x), np.zeros_like(x)
        half_w, half_h = np.zeros_like(x), np.zeros_like(x)
        shift = 0.0
        for r in range(rows):
            widths = 1.0 + rng.uniform(-uneven, uneven, cols) * (0.0 if bond else 1.0)
            edges = np.concatenate([[0.0], np.cumsum(widths / widths.sum())])
            shift += (0.5 + rng.uniform(-0.12, 0.12) * (0.0 if bond else 1.0)) / cols
            here = row == r
            xr = (x[here] + shift) % 1.0
            col = np.clip(np.searchsorted(edges, xr, side="right") - 1, 0, cols - 1)
            left, right = edges[col], edges[col + 1]
            self.fx[here] = (xr - left) / (right - left)
            self.fy[here] = (y[here] - edges_y[r]) / (edges_y[r + 1] - edges_y[r])
            self.key[here] = rng.random(cols)[col]
            self.second[here] = rng.random(cols)[col]
            half_w[here] = (right - left) * 0.5
            half_h[here] = (edges_y[r + 1] - edges_y[r]) * 0.5
        px, py = (self.fx - 0.5) * 2 * half_w, (self.fy - 0.5) * 2 * half_h
        round_off = np.minimum(corner, np.minimum(half_w, half_h) * 0.95)
        qx, qy = np.abs(px) - (half_w - gap - round_off), np.abs(py) - (half_h - gap - round_off)
        outside = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - round_off
        self.depth = -outside
        self.towards_light = np.clip((-px / half_w * 0.45 - py / half_h * 0.9), -1, 1)


def pick(palette, key):
    colours = np.array(palette, np.float32) / 255.0
    return colours[np.minimum((key * len(colours)).astype(int), len(colours) - 1)]


def paint_stones(t, rng, palette, joint, rows, cols, gap, corner, rough=0.86, bevel=0.012, uneven=0.28, waver=0.004, tone=0.16, brush=0.10,
                 even_rows=False, arches=0, arch_rise=0.0, bond=False):
    """Fills a TexSet with painted stones; `arches` bends the rows into that many arcs per tile, `bond` lays a strict half bond (masonry.py)."""
    s = Stones(rng, t.size, rows, cols, gap, corner, uneven, waver, even_rows, arches, arch_rise, bond)
    face = smooth(0.0, bevel * 0.35, s.depth)
    edge = 1.0 - smooth(bevel * 0.25, bevel * 1.5, s.depth)
    lit = np.clip(s.towards_light, 0, 1) * edge
    shaded = np.clip(-s.towards_light, 0, 1) * edge
    stroke = strokes(rng, t.size, 40, 9) * 0.6 + strokes(rng, t.size, 72, 14) * 0.4 - 0.5
    wash = strokes(rng, t.size, 5, 5) - 0.5
    value = 1.0 + (s.second - 0.5) * 2 * tone + stroke * 2 * brush + wash * 0.10 + (0.5 - s.fy) * 0.10
    value = value * (1.0 + LIT_EDGE * lit - SHADED_EDGE * shaded)
    warm = np.stack([1.0 + 0.05 * lit, np.ones_like(lit), 1.0 - 0.07 * lit + 0.05 * shaded], axis=-1)
    stone = pick(palette, s.key) * value[..., None] * warm
    seam = np.array(joint, np.float32) / 255.0 * (1.0 + 0.25 * wash)[..., None]
    t.albedo = seam * (1 - face)[..., None] + stone * face[..., None]
    t.height = smooth(0.0, bevel * 1.6, s.depth) * 0.9 + (s.second - 0.5) * 0.18 * face + stroke * 0.05
    t.ao = 0.55 + 0.45 * smooth(-gap, bevel, s.depth)
    t.rough = rough + 0.08 * (1 - face) - 0.05 * lit
    t.normal_strength = 2.2
    return t


def paint_shingles(t, rng, palette, rows, cols, rounded, rough=0.82):
    """Overlapping roof tiles, their free edge at the lower end of each row and shadowing the next."""
    y, x = np.mgrid[0:t.size, 0:t.size].astype(np.float32) / t.size
    x = (x + wobble(rng, t.size, 9, 0.003)) % 1.0
    y = (y + wobble(rng, t.size, 9, 0.004)) % 1.0
    row = np.floor(y * rows).astype(int) % rows
    fy = y * rows - np.floor(y * rows)
    along = x * cols + (row % 2) * 0.5
    col = np.floor(along).astype(int) % cols
    fx = along - np.floor(along)
    keys, seconds = rng.random((rows, cols)), rng.random((rows, cols))
    drop = 1.0 - rounded * (2 * np.abs(fx - 0.5)) ** 2.4 * 0.42 - 0.05 * seconds[row, col]
    beyond = fy > drop
    above = (row + 1) % rows
    key = np.where(beyond, keys[above, col], keys[row, col])
    second = np.where(beyond, seconds[above, col], seconds[row, col])
    lip = smooth(drop - 0.20, drop - 0.03, fy) * ~beyond
    shadow = np.where(beyond, 0.52, 0.70 + 0.30 * smooth(0.0, 0.30, fy))
    seam = 1.0 - smooth(0.02, 0.07, np.minimum(fx, 1 - fx))
    streak = strokes(rng, t.size, 12, 90) - 0.5
    wash = strokes(rng, t.size, 4, 4) - 0.5
    value = (0.92 + 0.26 * (second - 0.5) + 0.16 * streak + 0.14 * wash) * shadow * (1 + 0.26 * lip) * (1 - 0.34 * seam * ~beyond)
    t.albedo = pick(palette, key) * value[..., None]
    t.height = np.where(beyond, 0.0, 0.35 + 0.65 * fy) * (1 - 0.35 * seam)
    t.ao = np.clip(shadow + 0.15, 0, 1)
    t.rough = rough + 0.05 * second
    t.normal_strength = 2.4
    return t


def paint_boards(t, rng, palette, gap, boards, tone=0.12, rough=0.84):
    """Boards along the width of the tile, with long grain strokes and a light upper edge."""
    y, x = np.mgrid[0:t.size, 0:t.size].astype(np.float32) / t.size
    y = (y + wobble(rng, t.size, 5, 0.003)) % 1.0
    board = np.floor(y * boards).astype(int) % boards
    fy = y * boards - np.floor(y * boards)
    keys, joints = rng.random(boards), rng.random(boards)
    to_joint = np.abs(((x - joints[board] + 0.5) % 1.0) - 0.5) * boards * 0.5
    to_gap = np.minimum(fy, 1 - fy)
    face = smooth(0.012, 0.05, np.minimum(to_gap, to_joint))
    grain = strokes(rng, t.size, boards * 11, 5) * 0.6 + strokes(rng, t.size, boards * 23, 9) * 0.4 - 0.5
    lit, shaded = 1 - smooth(0.04, 0.16, fy), 1 - smooth(0.04, 0.20, 1 - fy)
    value = 1.0 + (keys[board] - 0.5) * 2 * tone + grain * 0.34 + 0.20 * lit - 0.24 * shaded
    seam = np.array(gap, np.float32) / 255.0
    t.albedo = seam * (1 - face)[..., None] + pick(palette, keys[board]) * (value * 1.0)[..., None] * face[..., None]
    t.height = face * 0.8 + grain * 0.14
    t.ao = 0.55 + 0.45 * face
    t.rough = rough + grain * 0.1
    t.normal_strength = 2.2
    return t


def paint_wash(t, rng, colour, shade, contrast=0.10, rough=0.90):
    """Plaster or earth: broad washes of two tones with soft diagonal strokes."""
    broad = strokes(rng, t.size, 4, 3) * 0.6 + strokes(rng, t.size, 9, 7) * 0.4
    fine = strokes(rng, t.size, 46, 11) * 0.5 + strokes(rng, t.size, 17, 34) * 0.5 - 0.5
    mix = smooth(0.38, 0.74, broad)[..., None]
    light, dark = np.array(colour, np.float32) / 255.0, np.array(shade, np.float32) / 255.0
    t.albedo = (light * (1 - mix) + dark * mix) * (1.0 + fine * 2 * contrast)[..., None]
    t.height = broad * 0.3 + fine * 0.22
    t.ao = 0.94 + 0.06 * (1 - mix[..., 0])
    t.rough = rough + fine * 0.05
    t.normal_strength = 1.6
    return t


def paint_tufts(t, rng, palette, tufts=900, length=0.075):
    """Grass: overlapping short blades painted from dark to light."""
    wash = strokes(rng, t.size, 4, 4)
    base = np.array(palette[0], np.float32) / 255.0
    canvas = np.broadcast_to(base, (t.size, t.size, 3)).copy() * (0.88 + 0.24 * wash)[..., None]
    height = np.zeros((t.size, t.size), np.float32)
    colours = np.array(palette, np.float32) / 255.0
    steps = np.linspace(0, 1, 26)
    for i in range(tufts * 5):
        level = i / (tufts * 5)
        root = rng.random(2)
        lean = rng.uniform(-0.6, 0.6)
        reach = length * rng.uniform(0.5, 1.0)
        shade = colours[min(int(level * len(colours) + rng.uniform(-0.6, 0.6)), len(colours) - 1)] if level > 0.1 else colours[0]
        for k in steps:
            cx = int((root[0] + lean * reach * k * k) % 1.0 * t.size)
            cy = int((root[1] - reach * k) % 1.0 * t.size)
            wide = 3 if k < 0.35 else 2 if k < 0.75 else 1
            ys = np.arange(cy, cy + wide) % t.size
            xs = np.arange(cx, cx + wide) % t.size
            canvas[np.ix_(ys, xs)] = shade * (0.78 + 0.34 * k) * (0.9 + 0.2 * wash[cy, cx])
            height[np.ix_(ys, xs)] = 0.3 + 0.7 * k
    t.albedo = canvas
    t.height = height
    t.ao = 0.72 + 0.28 * height
    t.rough = np.full((t.size, t.size), 0.92, np.float32)
    t.normal_strength = 1.4
    return t


def paint_strata(t, rng, palette, rough=0.88):
    """Rock: tilted slabs with a lit upper face and a dark undercut."""
    y, x = np.mgrid[0:t.size, 0:t.size].astype(np.float32) / t.size
    bend = strokes(rng, t.size, 5, 4) * 0.30 + strokes(rng, t.size, 12, 8) * 0.10
    level = (y * 6 + x * 2 + bend * 6)
    slab = np.floor(level)
    f = level - slab
    crack = strokes(rng, t.size, 6, 9)
    key = (np.sin((slab % 6) * 12.9898 + np.floor(crack * 5) * 4.7) * 43758.5453) % 1.0
    grain = strokes(rng, t.size, 60, 12) - 0.5
    value = 0.86 + 0.30 * (1 - smooth(0.05, 0.40, f)) - 0.34 * smooth(0.72, 1.0, f) + 0.20 * grain
    t.albedo = pick(palette, key) * value[..., None]
    t.height = 1 - f * 0.8 + grain * 0.1
    t.ao = 1.0 - 0.45 * smooth(0.75, 1.0, f)
    t.rough = rough + 0.06 * grain
    t.normal_strength = 2.4
    return t
