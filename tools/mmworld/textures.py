"""Tileable surface textures for the hand-authored districts (albedo, normal, ORM, optional emissive).

Every material is painted once into assets/models/env/tex/<name>_{bc,nm,orm,em}.png and shared by all district
meshes through external glTF image URIs, so the engine uploads each texture once (cache key = file path).
UVs are metres / MATERIALS[name].tile, see mesh.py.
"""

import math
import os

import numpy as np
from PIL import Image

SIZE = 512


def _rng(name):
    seed = 2166136261
    for ch in name.encode("utf-8"):
        seed = ((seed ^ ch) * 16777619) & 0xFFFFFFFF
    return np.random.default_rng(seed)


def value_noise(rng, size, cells):
    grid = rng.random((cells, cells)).astype(np.float32)
    t = np.arange(size, dtype=np.float32) * cells / size
    i0 = np.floor(t).astype(int) % cells
    i1 = (i0 + 1) % cells
    f = t - np.floor(t)
    f = f * f * (3 - 2 * f)
    rows = grid[i0][:, i0] * (1 - f)[None, :] + grid[i0][:, i1] * f[None, :]
    rows1 = grid[i1][:, i0] * (1 - f)[None, :] + grid[i1][:, i1] * f[None, :]
    return rows * (1 - f)[:, None] + rows1 * f[:, None]


def fbm(rng, size, base=4, octaves=5):
    out = np.zeros((size, size), np.float32)
    amp, total = 1.0, 0.0
    for o in range(octaves):
        out += value_noise(rng, size, base << o) * amp
        total += amp
        amp *= 0.5
    return out / total


def _grid_uv(size):
    y, x = np.mgrid[0:size, 0:size].astype(np.float32) / float(size)
    return x, y


def _cells(u, v, cols, rows, stagger=0.5):
    ry = v * rows
    row = np.floor(ry)
    rx = u * cols + (row % 2) * stagger
    col = np.floor(rx)
    return rx - col, ry - row, col, row


def _hash2(a, b):
    h = np.sin(a * 12.9898 + b * 78.233) * 43758.5453
    return h - np.floor(h)


def _normal_from_height(h, strength):
    gx = np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)
    gy = np.roll(h, -1, axis=0) - np.roll(h, 1, axis=0)
    n = np.stack([-gx * strength, gy * strength, np.ones_like(h)], axis=-1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return n * 0.5 + 0.5


def _block_pattern(u, v, cols, rows, joint, stagger=0.5, bevel=0.012):
    fx, fy, col, row = _cells(u, v, cols, rows, stagger)
    d = np.minimum(np.minimum(fx, 1 - fx) / cols, np.minimum(fy, 1 - fy) / rows)
    mortar = d < joint
    body = np.clip((d - joint) / bevel, 0, 1)
    return mortar, body, _hash2(col, row)


class TexSet:
    def __init__(self, size=SIZE):
        self.size = size
        self.albedo = np.ones((size, size, 3), np.float32) * 0.5
        self.alpha = None
        self.height = np.zeros((size, size), np.float32)
        self.ao = np.ones((size, size), np.float32)
        self.rough = np.full((size, size), 0.8, np.float32)
        self.metal = np.zeros((size, size), np.float32)
        self.emissive = None
        self.normal_strength = 4.0


def _rgb(c):
    return np.array(c, np.float32)[None, None, :] / 255.0


def paint_masonry(name, stone, mortar_rgb, cols, rows, joint=0.006, variation=0.16, rough=0.82, stagger=0.5, wet=0.0):
    rng = _rng(name)
    t = TexSet()
    u, v = _grid_uv(t.size)
    mortar, body, tone = _block_pattern(u, v, cols, rows, joint, stagger)
    grain = fbm(rng, t.size, 8, 5)
    blotch = fbm(rng, t.size, 3, 3)
    streak = fbm(rng, t.size, 12, 3)
    weather = 1.0 - 0.14 * np.clip(streak * 1.4 - 0.3, 0.0, 1.0)
    shade = (1 - variation + 2 * variation * tone) * weather
    col = _rgb(stone) * (shade * (0.84 + 0.28 * grain) * (0.88 + 0.24 * blotch))[..., None]
    t.albedo = np.where(mortar[..., None], _rgb(mortar_rgb) * (0.72 + 0.3 * grain)[..., None], col)
    t.height = np.where(mortar, -0.72, 0.30 * body + 0.20 * grain)
    t.ao = np.where(mortar, 0.42, 0.80 + 0.20 * body)
    base_rough = np.where(mortar, 0.94, rough - 0.10 * grain)
    if wet > 0.0:
        puddle = np.clip((blotch - 0.48) * 3.6, 0.0, 1.0) * wet
        t.albedo *= (1.0 - 0.22 * puddle)[..., None]
        base_rough = base_rough * (1.0 - 0.65 * puddle) + 0.14 * puddle
    t.rough = base_rough
    t.normal_strength = 5.4
    return t


def paint_cobble(name, stone, joint_rgb, size_cells=14):
    rng = _rng(name)
    t = TexSet()
    u, v = _grid_uv(t.size)
    fx, fy, col, row = _cells(u, v, size_cells, size_cells, 0.5)
    cx, cy = fx - 0.5, fy - 0.5
    r = np.sqrt((cx * 1.05) ** 2 + (cy * 1.2) ** 2)
    dome = np.clip(1 - r / 0.5, 0, 1)
    tone = _hash2(col, row)
    grain = fbm(rng, t.size, 16, 4)
    puddle = np.clip((fbm(rng, t.size, 3, 3) - 0.50) * 3.8, 0.0, 1.0)
    joint = dome < 0.12
    base = np.where(joint[..., None], _rgb(joint_rgb) * (0.75 + 0.3 * grain)[..., None],
                    _rgb(stone) * ((0.74 + 0.38 * tone) * (0.84 + 0.26 * grain))[..., None])
    t.albedo = base * (1.0 - 0.24 * puddle)[..., None]
    t.height = np.sqrt(dome) * 0.92 + grain * 0.1
    t.ao = 0.48 + 0.52 * np.sqrt(dome)
    t.rough = np.where(joint, 0.92, (0.54 + 0.22 * grain) * (1.0 - 0.68 * puddle) + 0.12 * puddle)
    t.normal_strength = 6.2
    return t


def paint_planks(name, wood, cols=6, rows=1.5, gap_rgb=(30, 20, 14)):
    rng = _rng(name)
    t = TexSet()
    u, v = _grid_uv(t.size)
    fx, fy, col, row = _cells(v, u, cols, rows, 0.37)
    gap = (np.minimum(fx, 1 - fx) < 0.03) | (np.minimum(fy, 1 - fy) < 0.006)
    tone = _hash2(col, row)
    rings = np.sin((u * 3 + fbm(rng, t.size, 4, 3) * 2.2) * 40.0 + tone * 30) * 0.5 + 0.5
    t.albedo = np.where(gap[..., None], _rgb(gap_rgb), _rgb(wood) * ((0.8 + 0.3 * tone) * (0.86 + 0.18 * rings))[..., None])
    t.height = np.where(gap, -0.5, rings * 0.1)
    t.ao = np.where(gap, 0.5, 0.95)
    t.rough = np.where(gap, 0.95, 0.7 + 0.1 * rings)
    return t


def paint_plaster(name, colour, stain=0.18):
    rng = _rng(name)
    t = TexSet()
    grain = fbm(rng, t.size, 16, 5)
    blotch = fbm(rng, t.size, 2, 4)
    t.albedo = _rgb(colour) * ((1 - stain) + stain * 1.6 * blotch)[..., None] * (0.94 + 0.12 * grain)[..., None]
    t.height = grain * 0.5
    t.ao = 0.9 + 0.1 * blotch
    t.rough = 0.88 + 0.08 * grain
    t.normal_strength = 2.0
    return t


def paint_roof_tiles(name, colour, cols=10, rows=14, slate=False):
    rng = _rng(name)
    t = TexSet()
    u, v = _grid_uv(t.size)
    fx, fy, col, row = _cells(u, v, cols, rows, 0.5)
    tone = _hash2(col, row)
    overlap = fy
    edge = np.minimum(fx, 1 - fx) < 0.04
    grain = fbm(rng, t.size, 12, 4)
    shade = (0.75 + 0.3 * tone) * (0.55 + 0.45 * overlap) * (0.9 + 0.15 * grain)
    t.albedo = _rgb(colour) * shade[..., None]
    t.albedo = np.where(edge[..., None], t.albedo * 0.55, t.albedo)
    t.height = overlap * 0.8 - edge * 0.4
    t.ao = 0.55 + 0.45 * overlap
    t.rough = (0.55 if slate else 0.75) + 0.2 * grain
    return t


def paint_metal(name, colour, rough, metal, rivets=0, patina=None, scratch=0.15):
    rng = _rng(name)
    t = TexSet()
    u, v = _grid_uv(t.size)
    grain = fbm(rng, t.size, 24, 4)
    blotch = fbm(rng, t.size, 3, 4)
    t.albedo = _rgb(colour) * (0.85 + 0.25 * blotch)[..., None] * (1 - scratch + scratch * 2 * grain)[..., None]
    t.rough = np.full((t.size, t.size), rough, np.float32) + 0.15 * (blotch - 0.5)
    t.metal = np.full((t.size, t.size), metal, np.float32)
    t.height = grain * 0.15
    if patina is not None:
        mask = np.clip((blotch - 0.45) * 4, 0, 1)
        t.albedo = t.albedo * (1 - mask[..., None]) + _rgb(patina) * mask[..., None]
        t.metal *= 1 - mask
        t.rough = t.rough * (1 - mask) + 0.85 * mask
    if rivets:
        fx, fy, _, _ = _cells(u, v, rivets, rivets, 0.0)
        seam = (np.minimum(fy, 1 - fy) < 0.02)
        rr = np.sqrt((fx - 0.5) ** 2 * 0 + (np.minimum(fx, 1 - fx) - 0.06) ** 2 + (fy - 0.5) ** 2)
        dots = np.clip(1 - rr / 0.035, 0, 1)
        t.height += dots * 1.2 - seam * 0.6
        t.ao *= 1 - seam * 0.4
    t.normal_strength = 3.0
    return t


def paint_ground(name, colour_a, colour_b, pebbles=0.0, rough=0.95):
    rng = _rng(name)
    t = TexSet()
    big = fbm(rng, t.size, 4, 5)
    fine = fbm(rng, t.size, 32, 3)
    mix = np.clip((big - 0.35) * 2.5, 0, 1)
    t.albedo = (_rgb(colour_a) * (1 - mix[..., None]) + _rgb(colour_b) * mix[..., None]) * (0.82 + 0.3 * fine)[..., None]
    t.height = big * 0.6 + fine * 0.4
    if pebbles > 0:
        u, v = _grid_uv(t.size)
        fx, fy, col, row = _cells(u, v, 40, 40, 0.5)
        r = np.sqrt((fx - 0.5) ** 2 + (fy - 0.5) ** 2)
        keep = _hash2(col, row) < pebbles
        stone = np.clip(1 - r / 0.32, 0, 1) * keep
        t.albedo = t.albedo * (1 - stone[..., None] * 0.4) + stone[..., None] * 0.4 * _rgb((150, 145, 135))
        t.height += stone * 0.8
    t.ao = 0.75 + 0.25 * fine
    t.rough = np.full((t.size, t.size), rough, np.float32)
    t.normal_strength = 3.0
    return t


def paint_grass(name):
    rng = _rng(name)
    t = paint_ground(name, (88, 112, 50), (124, 128, 62))
    blades = fbm(rng, t.size, 64, 2)
    t.albedo *= (0.8 + 0.4 * blades)[..., None]
    return t


def paint_rock(name, colour, strata=True):
    rng = _rng(name)
    t = TexSet()
    u, v = _grid_uv(t.size)
    big = fbm(rng, t.size, 3, 6)
    fine = fbm(rng, t.size, 24, 3)
    bands = np.sin((v + big * 0.35) * math.pi * 9) * 0.5 + 0.5 if strata else big
    crack = np.abs(fbm(rng, t.size, 6, 3) - 0.5) < 0.006
    t.albedo = _rgb(colour) * ((0.72 + 0.32 * bands) * (0.85 + 0.25 * fine))[..., None]
    t.albedo = np.where(crack[..., None], t.albedo * 0.7, t.albedo)
    t.height = big * 1.2 + bands * 0.3 - crack * 0.8
    t.ao = 0.7 + 0.3 * big
    t.rough = 0.88 + 0.08 * fine
    t.normal_strength = 5.0
    return t


def paint_window(name, frame_rgb, glass_rgb, glow_rgb, panes=(2, 3), glow=1.0, pane_alpha=None):
    rng = _rng(name)
    t = TexSet()
    u, v = _grid_uv(t.size)
    fx, fy, _, _ = _cells(u, v, panes[0], panes[1], 0.0)
    bar = (np.minimum(fx, 1 - fx) < 0.05) | (np.minimum(fy, 1 - fy) < 0.05)
    grad = 0.65 + 0.35 * (1 - v)
    noise = fbm(rng, t.size, 6, 3)
    if pane_alpha is not None:
        t.albedo = np.where(bar[..., None], _rgb(frame_rgb), np.clip(_rgb(glass_rgb) * (0.94 + 0.12 * noise)[..., None], 0.0, 1.0))
        t.alpha = np.where(bar, 1.0, np.clip(pane_alpha + 0.08 * (noise - 0.5), 0.04, 0.95)).astype(np.float32)
        t.height = np.where(bar, 0.6, -0.2)
        t.rough = np.where(bar, 0.6, 0.08 + 0.06 * noise)
        t.metal = np.where(bar, 0.0, 0.0)
        t.emissive = None
        return t
    t.albedo = np.where(bar[..., None], _rgb(frame_rgb), _rgb(glass_rgb) * (0.8 + 0.3 * noise)[..., None])
    t.height = np.where(bar, 0.6, -0.2)
    t.rough = np.where(bar, 0.6, 0.08)
    t.metal = np.where(bar, 0.0, 0.0)
    t.emissive = np.where(bar[..., None], 0.0, _rgb(glow_rgb) * (grad * (0.7 + 0.5 * noise) * glow)[..., None])
    return t


def paint_fabric(name, colour, trim=None, stripes=0):
    rng = _rng(name)
    t = TexSet()
    u, v = _grid_uv(t.size)
    weave = (np.sin(u * t.size * 1.1) * np.sin(v * t.size * 1.1)) * 0.5 + 0.5
    fold = fbm(rng, t.size, 3, 3)
    t.albedo = _rgb(colour) * ((0.8 + 0.2 * weave) * (0.75 + 0.45 * fold))[..., None]
    if stripes:
        s = (np.floor(u * stripes) % 2) == 0
        t.albedo = np.where(s[..., None], t.albedo, t.albedo * 0.6 + _rgb(trim or (220, 200, 150)) * 0.4)
    if trim is not None:
        band = (v < 0.06) | (v > 0.94)
        t.albedo = np.where(band[..., None], _rgb(trim), t.albedo)
    t.height = weave * 0.2 + fold * 0.6
    t.rough = 0.92
    t.normal_strength = 2.0
    return t


def paint_water(name):
    rng = _rng(name)
    t = TexSet()
    ripple = fbm(rng, t.size, 8, 4)
    t.albedo = _rgb((46, 82, 88)) * (0.8 + 0.4 * ripple)[..., None]
    t.height = ripple
    t.rough = np.full((t.size, t.size), 0.06, np.float32)
    t.normal_strength = 2.5
    return t


def paint_wallpaper(name, base, figure):
    rng = _rng(name)
    t = paint_plaster(name, base, 0.08)
    u, v = _grid_uv(t.size)
    fx, fy, _, _ = _cells(u, v, 6, 8, 0.5)
    motif = np.clip(1 - np.sqrt((fx - 0.5) ** 2 * 4 + (fy - 0.5) ** 2) / 0.32, 0, 1) > 0.5
    stripe = np.minimum(fx, 1 - fx) < 0.03
    m = motif | stripe
    t.albedo = np.where(m[..., None], t.albedo * 0.5 + _rgb(figure) * 0.5, t.albedo)
    lower = v > 0.72
    t.albedo = np.where(lower[..., None], t.albedo * 0.7, t.albedo)
    return t


def paint_ballast(name):
    t = paint_ground(name, (92, 84, 74), (70, 66, 62), pebbles=0.85, rough=0.95)
    t.normal_strength = 6.0
    return t


def paint_bark(name, base, crevice, horizontal=False):
    rng = _rng(name)
    t = TexSet()
    u, v = _grid_uv(t.size)
    ridge = fbm(rng, t.size, 6, 4)
    grain = fbm(rng, t.size, 18, 4)
    if horizontal:
        band = np.sin((v * 26.0 + ridge * 2.5) * np.pi) * 0.5 + 0.5
        knot = np.clip((grain - 0.62) * 5.0, 0.0, 1.0)
        mix = np.clip(band * 0.35 + knot * 0.75, 0.0, 1.0)
        t.albedo = _rgb(base) * (1.0 - mix * 0.65)[..., None] + _rgb(crevice) * (mix * 0.65)[..., None]
        t.height = 0.65 - 0.35 * knot + 0.20 * ridge
        t.ao = 0.72 + 0.28 * (1.0 - knot)
    else:
        furrow = np.sin((u * 18.0 + ridge * 3.8) * np.pi) * 0.5 + 0.5
        cracks = np.clip((0.46 - furrow) * 2.6, 0.0, 1.0)
        t.albedo = _rgb(base) * (0.82 + 0.34 * grain)[..., None] * (1.0 - cracks * 0.55)[..., None] + _rgb(crevice) * (cracks * 0.55)[..., None]
        t.height = (1.0 - cracks) * 0.7 + grain * 0.3
        t.ao = 0.50 + 0.50 * (1.0 - cracks)
    t.rough = np.full((t.size, t.size), 0.90, np.float32) - 0.08 * grain
    t.normal_strength = 6.0
    return t


def paint_foliage(name, light_rgb, dark_rgb, blossom=None):
    rng = _rng(name)
    t = TexSet()
    u, v = _grid_uv(t.size)
    clump = fbm(rng, t.size, 10, 4)
    leaf = fbm(rng, t.size, 28, 3)
    dapple = np.clip(clump * 0.65 + leaf * 0.55 - 0.12, 0.0, 1.0)
    col = _rgb(dark_rgb) * (1.0 - dapple)[..., None] + _rgb(light_rgb) * dapple[..., None]
    if blossom is not None:
        dots = fbm(rng, t.size, 24, 3)
        bloom = np.clip((dots - 0.67) * 8.0, 0.0, 1.0)
        col = col * (1.0 - bloom)[..., None] + _rgb(blossom) * bloom[..., None]
    t.albedo = col
    t.height = clump * 0.55 + leaf * 0.45
    t.ao = 0.48 + 0.52 * dapple
    t.rough = np.full((t.size, t.size), 0.78, np.float32) - 0.14 * leaf
    t.normal_strength = 5.2
    return t


def paint_fungus(name, cap_rgb, deep_rgb, glow_rgb, glow_strength=0.6):
    rng = _rng(name)
    t = TexSet()
    vein = fbm(rng, t.size, 8, 4)
    spots = fbm(rng, t.size, 20, 3)
    rim = np.clip((vein * 0.6 + spots * 0.6 - 0.42) * 3.0, 0.0, 1.0)
    t.albedo = _rgb(deep_rgb) * (1.0 - rim)[..., None] + _rgb(cap_rgb) * rim[..., None]
    t.height = vein * 0.6 + spots * 0.4
    t.ao = 0.55 + 0.45 * vein
    t.rough = np.full((t.size, t.size), 0.42, np.float32) + 0.25 * (1.0 - rim)
    t.normal_strength = 4.2
    t.emissive = _rgb(glow_rgb) * (rim * glow_strength)[..., None]
    return t


MATERIALS = {}


def _register(name, painter, tile, metallic=0.0, emissive=0.0, double_sided=False, alpha_mode="OPAQUE"):
    MATERIALS[name] = {"painter": painter, "tile": tile, "metallic": metallic, "emissive": emissive, "double_sided": double_sided,
                       "alpha_mode": alpha_mode}


_register("cobble", lambda: paint_cobble("cobble", (128, 120, 108), (58, 54, 50)), 2.0)
_register("cobble_dark", lambda: paint_cobble("cobble_dark", (68, 66, 66), (26, 24, 24)), 2.0)
_register("flagstone", lambda: paint_masonry("flagstone", (162, 150, 132), (76, 70, 62), 3, 3, 0.008, 0.12, 0.62, 0.5, 0.75), 3.0)
_register("ashlar", lambda: paint_masonry("ashlar", (188, 173, 148), (112, 102, 88), 2, 5, 0.006, 0.11, 0.78), 3.0)
_register("ashlar_dark", lambda: paint_masonry("ashlar_dark", (96, 90, 84), (48, 44, 40), 2, 5, 0.006, 0.12, 0.82), 3.0)
_register("brick_red", lambda: paint_masonry("brick_red", (124, 52, 36), (126, 116, 102), 4, 12, 0.006, 0.24, 0.84), 1.6)
_register("brick_soot", lambda: paint_masonry("brick_soot", (64, 44, 36), (38, 34, 32), 4, 12, 0.006, 0.26, 0.88), 1.6)
_register("plaster_cream", lambda: paint_plaster("plaster_cream", (204, 188, 158), 0.22), 3.0)
_register("plaster_ochre", lambda: paint_plaster("plaster_ochre", (182, 136, 82), 0.24), 3.0)
_register("plaster_grey", lambda: paint_plaster("plaster_grey", (134, 130, 124), 0.32), 3.0)
_register("timber", lambda: paint_planks("timber", (72, 46, 30), 3, 1.0), 2.0)
_register("planks", lambda: paint_planks("planks", (116, 80, 50)), 2.0)
_register("planks_dark", lambda: paint_planks("planks_dark", (60, 42, 30)), 2.0)
_register("slate", lambda: paint_roof_tiles("slate", (52, 58, 68), 9, 16, True), 2.0)
_register("roof_tile", lambda: paint_roof_tiles("roof_tile", (138, 62, 42)), 2.0)
_register("copper", lambda: paint_metal("copper", (94, 150, 132), 0.42, 0.48, rivets=2, patina=(68, 118, 102)), 2.0, 0.48)
_register("brass", lambda: paint_metal("brass", (214, 168, 86), 0.26, 0.86, rivets=2, patina=(122, 88, 42), scratch=0.12), 1.2, 0.86)
_register("iron", lambda: paint_metal("iron", (56, 54, 58), 0.42, 0.88, rivets=4, patina=(76, 62, 48), scratch=0.18), 1.5, 0.88)
_register("iron_rust", lambda: paint_metal("iron_rust", (64, 50, 42), 0.64, 0.65, rivets=3, patina=(112, 56, 30)), 1.5, 0.65)
_register("rail", lambda: paint_metal("rail", (86, 82, 78), 0.36, 1.0), 1.0, 1.0)
_register("glass_lit", lambda: paint_window("glass_lit", (52, 40, 30), (232, 224, 206), (0, 0, 0), (2, 3), 0.0, 0.14), 1.0, 0.0, 0.0, True, "BLEND")
_register("glass_dark", lambda: paint_window("glass_dark", (40, 34, 30), (185, 200, 212), (0, 0, 0), (2, 3), 0.0, 0.22), 1.0, 0.0, 0.0, True, "BLEND")
_register("glass_teal", lambda: paint_window("glass_teal", (30, 40, 40), (190, 232, 224), (0, 0, 0), (3, 4), 0.0, 0.16), 1.0, 0.0, 0.0, True, "BLEND")
_register("rock", lambda: paint_rock("rock", (118, 110, 98)), 6.0)
_register("rock_dark", lambda: paint_rock("rock_dark", (60, 62, 64)), 6.0)
_register("grass", lambda: paint_grass("grass"), 4.0)
_register("dirt", lambda: paint_ground("dirt", (96, 76, 54), (120, 98, 70), 0.3), 4.0)
_register("field", lambda: paint_ground("field", (120, 104, 54), (150, 132, 66)), 5.0)
_register("ballast", lambda: paint_ballast("ballast"), 2.0)
_register("water", lambda: paint_water("water"), 6.0)
_register("waterfall", lambda: paint_water("waterfall"), 4.0, 0.0, 1.35, True)
_register("lava", lambda: paint_window("lava", (56, 16, 6), (255, 116, 24), (255, 108, 18), (1, 1), 1.8), 3.0, 0.0, 2.2, True)
_register("bark", lambda: paint_bark("bark", (76, 54, 38), (36, 24, 16)), 1.5)
_register("bark_birch", lambda: paint_bark("bark_birch", (196, 188, 174), (56, 50, 44), horizontal=True), 1.5)
_register("bark_soot", lambda: paint_bark("bark_soot", (50, 46, 44), (24, 22, 22)), 1.5)
_register("foliage_lush", lambda: paint_foliage("foliage_lush", (64, 106, 48), (32, 60, 26)), 1.8)
_register("foliage_pine", lambda: paint_foliage("foliage_pine", (38, 74, 52), (18, 42, 30)), 1.8)
_register("foliage_autumn", lambda: paint_foliage("foliage_autumn", (184, 118, 42), (124, 54, 24)), 1.8)
_register("foliage_soot", lambda: paint_foliage("foliage_soot", (72, 78, 54), (40, 44, 34)), 1.8)
_register("foliage_blossom", lambda: paint_foliage("foliage_blossom", (58, 94, 44), (32, 56, 26), blossom=(218, 168, 124)), 1.6)
_register("fungus_cap", lambda: paint_fungus("fungus_cap", (36, 106, 98), (18, 52, 54), (48, 198, 170), 0.45), 1.6, 0.0, 0.95)
_register("fungus_glow", lambda: paint_fungus("fungus_glow", (78, 226, 198), (34, 152, 138), (82, 245, 210), 0.75), 1.4, 0.0, 1.75)
_register("fabric_red", lambda: paint_fabric("fabric_red", (142, 24, 24), (222, 182, 86)), 2.0, 0.0, 0.0, True)
_register("fabric_green", lambda: paint_fabric("fabric_green", (40, 86, 56), (220, 200, 150), 8), 2.0, 0.0, 0.0, True)
_register("fabric_blue", lambda: paint_fabric("fabric_blue", (40, 60, 110), (200, 180, 120)), 2.0, 0.0, 0.0, True)
_register("wallpaper_green", lambda: paint_wallpaper("wallpaper_green", (70, 96, 72), (180, 160, 100)), 2.0)
_register("wallpaper_red", lambda: paint_wallpaper("wallpaper_red", (120, 50, 44), (200, 160, 90)), 2.0)
_register("lamp_glow", lambda: paint_window("lamp_glow", (64, 48, 26), (255, 208, 128), (255, 186, 98), (1, 1), 1.8), 1.0, 0.0, 2.8)
_register("amber_window", lambda: paint_window("amber_window", (48, 36, 22), (248, 186, 94), (255, 172, 74), (2, 3), 1.4), 1.6, 0.0, 1.8)
_register("sapphire_glow", lambda: paint_window("sapphire_glow", (18, 30, 56), (92, 168, 255), (72, 148, 255), (1, 2), 1.6), 2.0, 0.0, 1.85)
_register("neon_red", lambda: paint_window("neon_red", (40, 10, 10), (220, 40, 50), (255, 42, 58), (1, 1), 1.8), 1.0, 0.0, 2.8)
_register("molten", lambda: paint_window("molten", (60, 20, 8), (255, 120, 30), (255, 110, 20), (1, 1), 1.8), 2.0, 0.0, 2.6)
_register("reactor", lambda: paint_window("reactor", (16, 46, 48), (68, 228, 202), (56, 214, 188), (1, 4), 1.5), 2.0, 0.0, 1.65)


def _save(arr, path):
    Image.fromarray(np.clip(arr * 255.0 + 0.5, 0, 255).astype(np.uint8)).save(path, optimize=True)


def _bc_needs_write(path, wants_alpha):
    if not os.path.exists(path):
        return True
    with Image.open(path) as img:
        return (img.mode == "RGBA") != wants_alpha


def write_material_textures(out_dir, names=None, force=False):
    os.makedirs(out_dir, exist_ok=True)
    written = {}
    for name, spec in MATERIALS.items():
        if names is not None and name not in names:
            continue
        files = {k: os.path.join(out_dir, f"{name}_{k}.png") for k in ("bc", "nm", "orm", "em")}
        t = spec["painter"]()
        wants_alpha = t.alpha is not None
        if force or not all(os.path.exists(files[k]) for k in ("nm", "orm")) or _bc_needs_write(files["bc"], wants_alpha):
            rgb = np.broadcast_to(np.clip(t.albedo, 0, 1), (t.size, t.size, 3))
            if wants_alpha:
                alpha = np.broadcast_to(np.clip(t.alpha, 0, 1), (t.size, t.size))[..., None]
                _save(np.concatenate([rgb, alpha], axis=-1), files["bc"])
            else:
                _save(rgb, files["bc"])
            _save(_normal_from_height(np.broadcast_to(t.height, (t.size, t.size)).astype(np.float32), t.normal_strength), files["nm"])
            full = (t.size, t.size)
            orm = [np.broadcast_to(np.clip(c, lo, 1), full) for c, lo in ((t.ao, 0), (t.rough, 0.04), (t.metal, 0))]
            _save(np.stack(orm, axis=-1), files["orm"])
            if t.emissive is not None:
                _save(np.broadcast_to(np.clip(t.emissive, 0, 1), (t.size, t.size, 3)), files["em"])
            elif os.path.exists(files["em"]):
                os.remove(files["em"])
        written[name] = {k: os.path.basename(v) for k, v in files.items() if k != "em" or t.emissive is not None}
    return written
