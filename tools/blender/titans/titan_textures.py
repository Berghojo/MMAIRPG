"""Painted surfaces of the titans: worn plate, aged gold, brocade, leather, hair and old skin.

One tile covers 11 metres (TITAN_UV in titan_kit.py), so scratches, chips and woven figures are as large as they have to be on a
body of a hundred metres. Writes titan_<name>_{bc,nm,orm}.png to assets/models/env/tex:
python tools/blender/titans/titan_textures.py [name ...]
"""

import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))

from mmworld import textures  # noqa: E402

SIZE = 1024
OUT = os.path.join(ROOT, "assets", "models", "env", "tex")


def tone(colour):
    return np.array(colour, np.float32)[None, None, :] / 255.0


def mixed(a, b, share):
    share = share[..., None]
    return a * (1 - share) + b * share


def step(low, high, x):
    t = np.clip((x - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def drawn(paint):
    """What `paint(draw, dx, dy)` draws, repeated over the edges so that the tile has no seam."""
    canvas = Image.new("L", (SIZE, SIZE), 0)
    draw = ImageDraw.Draw(canvas)
    for dx in (-SIZE, 0, SIZE):
        for dy in (-SIZE, 0, SIZE):
            paint(draw, dx, dy)
    return canvas


def softened(canvas, radius):
    wide = Image.new("L", (SIZE * 3, SIZE * 3))
    for i in range(3):
        for j in range(3):
            wide.paste(canvas, (i * SIZE, j * SIZE))
    soft = wide.filter(ImageFilter.GaussianBlur(radius)).crop((SIZE, SIZE, 2 * SIZE, 2 * SIZE))
    return np.asarray(soft, np.float32) / 255.0


def scratches(rng, count, longest, width=1):
    lines = [(rng.random() * SIZE, rng.random() * SIZE, rng.random() * math.tau, longest * (0.25 + 0.75 * rng.random()), int(90 + 165 * rng.random())) for _ in range(count)]

    def paint(draw, dx, dy):
        for x, y, a, long, light in lines:
            bend = 0.18 * math.sin(x)
            points = [(x + dx + math.cos(a + bend * t) * long * t, y + dy + math.sin(a + bend * t) * long * t) for t in (0, 0.33, 0.66, 1)]
            draw.line(points, fill=light, width=width)

    return softened(drawn(paint), 0.6)


def noise(name, *cells):
    return [textures.fbm(textures._rng(f"titan/{name}/{c}"), SIZE, c, 5) for c in cells]


def plate(name, body, dark, worn, bare, metal, rough, chips=0.62, marks=1.0):
    """Forged plate: broad stains, hammer marks, chipped paint down to bare metal, deep and fine scratches."""
    rng = textures._rng(f"titan/{name}")
    stains, patches, grain, pits = noise(name, 3, 9, 34, 90)
    fine, deep = marks * scratches(rng, 420, 90), marks * scratches(rng, 46, 240, 3)
    t = textures.TexSet(SIZE)
    t.albedo = mixed(tone(dark), tone(body), step(0.34, 0.66, stains * 0.6 + patches * 0.4))
    t.albedo = t.albedo * (0.86 + 0.28 * grain)[..., None]
    chipped = step(chips, chips + 0.05, patches * 0.45 + pits * 0.35 + grain * 0.2 + 0.10 * (stains - 0.5))
    rim = step(chips - 0.045, chips, patches * 0.45 + pits * 0.35 + grain * 0.2 + 0.10 * (stains - 0.5)) - chipped
    t.albedo = mixed(t.albedo, tone(worn), np.clip(chipped * 0.85 + 0.25 * step(0.55, 0.75, stains), 0, 1))
    t.albedo = mixed(t.albedo, tone(bare), np.clip(0.75 * fine + 0.9 * deep, 0, 0.85))
    t.albedo = t.albedo * (1 - 0.45 * rim)[..., None]
    t.height = 0.55 * patches + 0.22 * grain - 0.42 * chipped - 0.5 * deep - 0.16 * fine - 0.3 * step(0.68, 0.78, pits)
    t.rough = np.clip(rough + 0.22 * (stains - 0.5) + 0.22 * chipped - 0.12 * deep, 0.2, 0.95)
    t.metal = np.clip(metal * (1 - 0.35 * chipped) + 0.1 * deep, 0, 0.5)
    t.ao = 1 - 0.35 * rim - 0.25 * deep
    t.normal_strength = 9.0
    return t


FLOWER = [[(0, -0.92), (0.10, -0.62), (0.05, -0.40), (0, -0.30), (-0.05, -0.40), (-0.10, -0.62)],
          [(0.06, -0.26), (0.30, -0.44), (0.50, -0.34), (0.52, -0.14), (0.38, -0.06), (0.34, -0.20), (0.24, -0.26), (0.10, -0.14)],
          [(0.05, -0.08), (0.26, 0.00), (0.40, 0.20), (0.34, 0.42), (0.18, 0.46), (0.24, 0.28), (0.18, 0.14), (0.04, 0.06)],
          [(0, 0.10), (0.09, 0.40), (0.05, 0.70), (0, 0.92), (-0.05, 0.70), (-0.09, 0.40)],
          [(-0.16, -0.02), (0.16, -0.02), (0.16, 0.04), (-0.16, 0.04)]]


def figures(size, count, turned):
    """A lattice of woven flowers, every other row shifted by half a step."""
    cell = SIZE / count

    def paint(draw, dx, dy):
        for row in range(count):
            for col in range(count):
                x, y = (col + 0.5 + 0.5 * (row % 2)) * cell + dx, (row + 0.5) * cell + dy
                for petal in FLOWER:
                    for side in (-1, 1):
                        draw.polygon([(x + side * px * size, y + py * size * turned) for px, py in petal], fill=255)

    return drawn(paint)


def brocade(name, body, shade, figure, count=4, gloss=0.62):
    """Heavy woven cloth: a figured ground, visible threads, worn and darker where dirt settles."""
    stains, patches, grain = noise(name, 3, 12, 60)
    y, x = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32)
    twill = 0.5 + 0.5 * np.sin((x + y) * math.tau / 8) * np.cos((x - y) * math.tau / 16)
    pattern = figures(SIZE / count * 0.42, count, 1.0) if count else Image.new("L", (SIZE, SIZE), 0)
    woven = softened(pattern, 1.1)
    edge = np.abs(woven - softened(pattern, 3.2))
    t = textures.TexSet(SIZE)
    t.albedo = mixed(tone(shade), tone(body), step(0.25, 0.7, stains * 0.65 + patches * 0.35)) * (0.86 + 0.18 * twill + 0.10 * (grain - 0.5))[..., None]
    t.albedo = mixed(t.albedo, tone(figure) * (0.9 + 0.2 * twill)[..., None], woven * (0.62 - 0.3 * step(0.5, 0.75, patches)))
    t.albedo = t.albedo * (1 - 0.35 * edge)[..., None]
    t.height = 0.34 * woven + 0.10 * twill + 0.18 * patches
    t.rough = np.clip(0.92 - (0.92 - gloss) * woven, 0, 1)
    t.metal = np.zeros((SIZE, SIZE), np.float32)
    t.ao = 1 - 0.4 * edge
    t.normal_strength = 7.0
    return t


def hide(name, body, dark, worn):
    """Leather: creases, pores, scuffed high spots."""
    rng = textures._rng(f"titan/{name}")
    stains, creases, pores = noise(name, 4, 14, 80)
    crack = 0.6 * (1 - step(0.0, 0.02, np.abs(creases - 0.5)))
    fine = scratches(rng, 160, 70)
    t = textures.TexSet(SIZE)
    t.albedo = mixed(tone(dark), tone(body), step(0.3, 0.7, stains)) * (0.85 + 0.3 * pores)[..., None]
    t.albedo = mixed(t.albedo, tone(worn), np.clip(0.5 * step(0.56, 0.8, creases) + 0.6 * fine, 0, 0.8))
    t.albedo = t.albedo * (1 - 0.5 * crack)[..., None]
    t.height = 0.6 * creases + 0.25 * pores - 0.4 * crack
    t.rough = 0.62 + 0.2 * (stains - 0.5) + 0.1 * crack
    t.metal = np.zeros((SIZE, SIZE), np.float32)
    t.ao = 1 - 0.45 * crack
    t.normal_strength = 7.0
    return t


def flesh(name, body, flush, spot):
    """Weathered skin: blotches, veins of red, age spots, fine wrinkles."""
    stains, blotch, wrinkle, pores = noise(name, 5, 16, 40, 120)
    line = 1 - step(0.0, 0.05, np.abs(wrinkle - 0.5))
    t = textures.TexSet(SIZE)
    t.albedo = mixed(tone(body), tone(flush), 0.4 * step(0.45, 0.75, blotch)) * (0.92 + 0.16 * pores)[..., None]
    t.albedo = mixed(t.albedo, tone(spot), 0.6 * step(0.68, 0.76, stains * 0.4 + pores * 0.6))
    t.albedo = t.albedo * (1 - 0.16 * line)[..., None]
    t.height = 0.3 * blotch + 0.22 * pores - 0.3 * line
    t.rough = 0.6 + 0.15 * (blotch - 0.5)
    t.metal = np.zeros((SIZE, SIZE), np.float32)
    t.ao = 1 - 0.2 * line
    t.normal_strength = 5.0
    return t


def hair(name, light, dark):
    """Fine strands running down the cloth's v axis."""
    rng = textures._rng(f"titan/{name}")
    lines = np.zeros((SIZE, SIZE), np.float32)
    y = np.arange(SIZE, dtype=np.float32)[:, None]
    for count, share in ((90, 0.45), (230, 0.35), (460, 0.20)):
        row = np.interp(np.arange(SIZE * 1.0), np.linspace(0, SIZE, count + 1), np.r_[(wave := rng.random(count)), wave[0]])
        sway = 7 * np.sin(y * math.tau / SIZE + count) + 3 * np.sin(y * 3 * math.tau / SIZE)
        lines += share * np.take(row, (np.arange(SIZE)[None, :] + sway).astype(int) % SIZE)
    t = textures.TexSet(SIZE)
    t.albedo = mixed(tone(dark), tone(light), step(0.2, 0.7, lines))
    t.height = lines
    t.rough = 0.62 + 0.2 * (1 - lines)
    t.metal = np.zeros((SIZE, SIZE), np.float32)
    t.ao = 0.6 + 0.4 * step(0.15, 0.5, lines)
    t.normal_strength = 9.0
    return t


def bark(name, light, dark, moss):
    """Deep fissures running along the root (the v axis), broken into plates, with moss in some of them."""
    rng = textures._rng(f"titan/{name}")
    y = np.arange(SIZE, dtype=np.float32)[:, None] / SIZE
    x = np.arange(SIZE, dtype=np.float32)[None, :]
    ridges = np.zeros((SIZE, SIZE), np.float32)
    for count, share, sway in ((7, 0.5, 34), (17, 0.32, 20), (43, 0.18, 9)):
        offset = sway * np.sin(y * math.tau + count) + 0.45 * sway * np.sin(y * 3 * math.tau + 2 * count) + 0.3 * sway * np.sin(y * 7 * math.tau)
        phase = (x + offset) / SIZE * count + 0.35 * np.sin(y * 2 * math.tau + x / SIZE * math.tau * 2)
        ridges += share * np.abs(np.sin(phase * math.pi)) ** 0.6
    knots, coarse, fine = noise(name, 6, 5, 18)
    lines = np.clip(ridges * (0.75 + 0.5 * knots), 0, 1)
    grown = step(0.60, 0.74, 0.65 * coarse + 0.35 * fine) * step(0.35, 0.6, lines)
    t = textures.TexSet(SIZE)
    t.albedo = mixed(mixed(tone(dark), tone(light), step(0.28, 0.85, lines)), tone(moss), 0.7 * grown)
    t.height = lines + 0.12 * grown
    t.rough = 0.92 - 0.12 * lines
    t.metal = np.zeros((SIZE, SIZE), np.float32)
    t.ao = 0.4 + 0.6 * step(0.12, 0.6, lines)
    t.normal_strength = 12.0
    return t


SURFACES = {
    "bark": lambda: bark("bark", (150, 116, 84), (44, 30, 24), (86, 108, 44)),
    "gold": lambda: plate("gold", (224, 168, 82), (152, 104, 48), (92, 62, 34), (236, 200, 128), 0.46, 0.40, 0.66),
    "bronze": lambda: plate("bronze", (180, 124, 66), (116, 78, 44), (62, 46, 34), (206, 158, 100), 0.42, 0.50, 0.64),
    "steel": lambda: plate("steel", (74, 72, 80), (46, 45, 53), (98, 68, 46), (176, 160, 140), 0.40, 0.44, 0.645),
    "iron": lambda: plate("iron", (78, 72, 72), (50, 47, 50), (98, 68, 48), (150, 142, 136), 0.38, 0.54, 0.60),
    "black": lambda: plate("black", (58, 54, 62), (38, 36, 43), (74, 56, 46), (108, 104, 108), 0.36, 0.42, 0.70, 0.45),
    "rusted": lambda: plate("rusted", (120, 88, 68), (76, 58, 48), (134, 76, 44), (170, 156, 144), 0.32, 0.64, 0.58),
    "silver": lambda: plate("silver", (166, 166, 178), (122, 120, 132), (108, 98, 92), (214, 214, 222), 0.46, 0.32, 0.72, 0.3),
    "red_plate": lambda: plate("red_plate", (150, 58, 48), (98, 38, 34), (74, 56, 48), (186, 160, 146), 0.34, 0.50),
    "verdigris": lambda: plate("verdigris", (150, 142, 116), (96, 92, 78), (78, 122, 106), (202, 186, 142), 0.34, 0.54, 0.58),
    "ivory_plate": lambda: plate("ivory_plate", (206, 192, 168), (162, 146, 122), (122, 98, 72), (234, 226, 210), 0.22, 0.40, 0.70, 0.5),
    "cloth_ivory": lambda: brocade("cloth_ivory", (206, 192, 164), (168, 152, 126), (224, 204, 158)),
    "cloth_royal": lambda: brocade("cloth_royal", (88, 44, 116), (56, 26, 80), (122, 70, 146)),
    "cloth_navy": lambda: brocade("cloth_navy", (62, 80, 134), (38, 50, 92), (86, 106, 160)),
    "felt_navy": lambda: brocade("felt_navy", (52, 68, 116), (34, 44, 82), (52, 68, 116), 0),
    "cloth_crimson": lambda: brocade("cloth_crimson", (132, 34, 44), (84, 20, 30), (164, 56, 58)),
    "cloth_dark": lambda: brocade("cloth_dark", (54, 48, 58), (36, 32, 40), (76, 66, 78)),
    "leather": lambda: hide("leather", (58, 50, 52), (38, 33, 36), (106, 86, 72)),
    "leather_brown": lambda: hide("leather_brown", (98, 66, 46), (64, 42, 30), (146, 108, 78)),
    "leather_plum": lambda: hide("leather_plum", (78, 56, 88), (50, 36, 60), (118, 92, 122)),
    "leather_red": lambda: hide("leather_red", (112, 42, 44), (74, 26, 30), (150, 84, 74)),
    "hair": lambda: hair("hair", (222, 214, 204), (132, 124, 120)),
    "skin": lambda: flesh("skin", (206, 158, 132), (190, 116, 96), (150, 104, 82)),
}


def main():
    for name in sys.argv[1:] or SURFACES:
        t = SURFACES[name]()
        path = os.path.join(OUT, f"titan_{name}")
        textures._save(np.clip(t.albedo, 0, 1), path + "_bc.png")
        textures._save(textures._normal_from_height(t.height, t.normal_strength), path + "_nm.png")
        textures._save(np.stack([np.broadcast_to(np.asarray(c, np.float32), (SIZE, SIZE))[::2, ::2] for c in (np.clip(t.ao, 0, 1), t.rough, t.metal)], axis=-1), path + "_orm.png")
        print(f"titan_{name}")


if __name__ == "__main__":
    main()
