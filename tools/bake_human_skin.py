#!/usr/bin/env python3
"""Bakes MakeHuman's photo-sourced skin textures (CC0) into tone-neutral detail maps for the human body.

    uv run -q --with numpy --with pillow python tools/bake_human_skin.py <makehuman/data> <makehuman system assets> <out.rgba>
    build-check/mm_texbake --rgba <out.rgba> --dds assets/human/skin.dds

<makehuman system assets> is the extracted makehuman-system-assets archive (skins/, eyebrows/).

Every layer is one body texture (female, male) at 1024^2 in the body's UV layout:
    rgb  skin colour divided by the average skin colour, x0.5 (sRGB): the palette's skin tone times
         this keeps pores, freckles, flushed lips and knuckles while every skin tone stays possible
    a    eyebrow coverage (the eyebrow proxy's texture projected onto the face), tinted with the hair colour
plus a last layer with the eyelash strands (alpha) in the UVs the importer gives the lash cards and the
lip mask (red, in the body's UVs) for lipstick.
Rows are flipped so that texture t = mesh v. Nipples and the groin are blended to the average skin
(the game never shows them in detail). The output is raw: "MMRA" u32 width, height, layers, then
RGBA8 rows per layer; mm_texbake builds the mips and compresses it.
"""
import os
import struct
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from import_makehuman import load_obj  # noqa: E402

SIZE = 1024
NSIZE = 2048  # relief (normal) layers: the photos are 2048^2, creases are only a few texels wide
LAYERS = [  # (skin texture, eyebrow proxy)
    ("young_caucasian_female/young_lightskinned_female_diffuse.png", "eyebrow002"),
    ("young_caucasian_male/young_lightskinned_male_diffuse.png", "eyebrow001"),
]
LASHES = "eyelashes01"  # layer 2: alpha = strands, red = lip mask


def to_linear(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def to_srgb(c):
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)


def raster(tris_uv, attrs, size, out_attr, out_mask):
    """Rasterises triangles given in UV (0..1, v up) into image space (row 0 = v 1), interpolating `attrs`."""
    for (a, b, c), (fa, fb, fc) in zip(tris_uv, attrs):
        p = np.array([a, b, c]) * size
        p[:, 1] = size - p[:, 1]
        x0, y0 = np.floor(p.min(0)).astype(int)
        x1, y1 = np.ceil(p.max(0)).astype(int)
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, size - 1), min(y1, size - 1)
        if x1 < x0 or y1 < y0:
            continue
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        d = (p[1, 1] - p[2, 1]) * (p[0, 0] - p[2, 0]) + (p[2, 0] - p[1, 0]) * (p[0, 1] - p[2, 1])
        if abs(d) < 1e-12:
            continue
        w0 = ((p[1, 1] - p[2, 1]) * (xs - p[2, 0]) + (p[2, 0] - p[1, 0]) * (ys - p[2, 1])) / d
        w1 = ((p[2, 1] - p[0, 1]) * (xs - p[2, 0]) + (p[0, 0] - p[2, 0]) * (ys - p[2, 1])) / d
        w2 = 1 - w0 - w1
        e = -0.02  # slight overlap: no cracks along shared edges
        inside = (w0 >= e) & (w1 >= e) & (w2 >= e)
        if not inside.any():
            continue
        val = w0[..., None] * fa + w1[..., None] * fb + w2[..., None] * fc
        sub = out_attr[y0:y1 + 1, x0:x1 + 1]
        sub[inside] = val[inside]
        out_mask[y0:y1 + 1, x0:x1 + 1] |= inside


def blur(img, mask, radius):
    """Normalised box blur (3 passes ~ gaussian) of `img` over the texels in `mask`."""
    w = mask.astype(np.float64)
    num = img * w[..., None]
    for _ in range(3):
        for axis in (0, 1):
            k = 2 * radius + 1
            cs = np.cumsum(np.pad(num, [(radius + 1, radius) if a == axis else (0, 0) for a in range(3)], mode="edge"), axis=axis)
            num = (np.take(cs, range(k, cs.shape[axis]), axis=axis) - np.take(cs, range(0, cs.shape[axis] - k), axis=axis)) / k
            cw = np.cumsum(np.pad(w, [(radius + 1, radius) if a == axis else (0, 0) for a in range(2)], mode="edge"), axis=axis)
            w = (np.take(cw, range(k, cw.shape[axis]), axis=axis) - np.take(cw, range(0, cw.shape[axis] - k), axis=axis)) / k
    return num / np.maximum(w, 1e-6)[..., None]


def dilate(img, mask, steps):
    """Grows the islands outwards (mip filtering must not pull in the background)."""
    img, mask = img.copy(), mask.copy()
    for _ in range(steps):
        acc = np.zeros_like(img)
        cnt = np.zeros(mask.shape)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            m = np.roll(mask, (dy, dx), (0, 1))
            acc += np.roll(img, (dy, dx), (0, 1)) * m[..., None]
            cnt += m
        grow = (~mask) & (cnt > 0)
        img[grow] = acc[grow] / cnt[grow][:, None]
        mask = mask | grow
    return img, mask


def load_mhclo(path):
    refs, weights = [], []
    reading = False
    for line in open(path):
        if line.startswith("verts"):
            reading = True
            continue
        if not reading or not line.strip() or line.startswith("#"):
            continue
        p = line.split()
        if not p[0].lstrip("-").isdigit():
            break
        if len(p) == 1:
            refs.append([int(p[0])] * 3)
            weights.append([1.0, 0.0, 0.0])
        else:
            refs.append([int(x) for x in p[0:3]])
            weights.append([float(x) for x in p[3:6]])
    return np.array(refs), np.array(weights)


def neutral_mask(pos, island, B):
    """Regions blended to the average skin: nipples (around the breast apex) and the groin."""
    neutral = np.zeros(island.shape)
    for side in (1, -1):
        sel = B[(B[:, 0] * side > 0.4) & (B[:, 0] * side < 1.4) & (B[:, 1] > 3.2) & (B[:, 1] < 4.4)]
        apex = sel[np.argmax(sel[:, 2])]
        d = np.linalg.norm(pos - apex, axis=2)
        neutral = np.maximum(neutral, np.clip((0.55 - d) / 0.2, 0, 1))
    g = (pos - np.array([0.0, 0.05, 0.6])) / np.array([0.85, 0.75, 1.3])
    neutral = np.maximum(neutral, np.clip((1.0 - np.linalg.norm(g, axis=2)) / 0.25, 0, 1))
    return neutral * island


def upsample(img, f):
    return np.repeat(np.repeat(img, f, axis=0), f, axis=1)


def border_fade(mask, width):
    """0 on the island border rising to 1 `width` texels inside (repeated 4-neighbour erosion)."""
    fade = np.zeros(mask.shape)
    m = mask.copy()
    for i in range(width):
        fade[m] = (i + 1) / width
        m = m & np.roll(m, 1, 0) & np.roll(m, -1, 0) & np.roll(m, 1, 1) & np.roll(m, -1, 1)
    fade[m] = 1.0
    t = fade
    return t * t * (3 - 2 * t)


def bake_relief(lin, island, suppress, size):
    """Tangent-space normal + height of one photo layer (image space: row 0 = v 1).

    Skin relief shows in a photo as small luminance changes: creases, wrinkles and pore clusters are
    darker than the skin around them. The log luminance is band-passed (fine: ~1-2 texels, mid: up to
    ~10, coarse: ~10-30; colour patches larger than that are not relief), soft-clipped so freckles and
    moles don't become craters, and faded out where `suppress` is set (brows, lips, blended regions).
    Normals are faded to flat at the island borders so both sides of a UV seam meet at the same normal.
    """
    lum = np.log(np.maximum(lin @ np.array([0.2126, 0.7152, 0.0722]), 1e-4))[..., None]
    b1 = blur(lum, island, 1)
    b4 = blur(lum, island, 4)
    b12 = blur(lum, island, 12)
    b32 = blur(lum, island, 32)
    h = (0.45 * (lum - b1) + 1.0 * (b1 - b4) + 0.8 * (b4 - b12) + 0.4 * (b12 - b32))[..., 0]
    h *= 1.0 - np.clip(suppress, 0, 1)
    h[~island] = 0.0
    sd = h[island].std()
    clip = 2.5 * sd
    h = clip * np.tanh(h / clip)
    h, grown = dilate(h[..., None], island, 16)
    h = h[..., 0]
    h[~grown] = 0.0
    # slopes per texel; the scale is chosen so the typical (1 sd) crease tilts the normal by ~18 degrees
    k = np.tan(np.radians(18.0)) / max(sd, 1e-6) * (size / 2048.0)
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * k
    drow = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * k
    fade = border_fade(island, 6)
    fade, _ = dilate(fade[..., None], island, 16)
    fade = fade[..., 0] * grown
    nx, ny = -dx * fade, drow * fade  # +y = +v = up in the image (rows grow downwards)
    nz = np.ones_like(nx)
    n = np.stack([nx, ny, nz], axis=-1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return n, h / (4.0 * sd)


def main():
    data, sysdir, out = sys.argv[1], sys.argv[2], sys.argv[3]
    out_normal = sys.argv[4] if len(sys.argv) > 4 else None
    v, vt, faces = load_obj(os.path.join(data, "3dobjs", "base.obj"))
    tris_uv, tris_pos = [], []
    vert_uv = {}
    for fc in faces["body"]:
        for k in range(1, len(fc) - 1):
            c = (fc[0], fc[k], fc[k + 1])
            tris_uv.append([vt[t] for _, t in c])
            tris_pos.append([v[i] for i, _ in c])
        for vi, ti in fc:
            vert_uv.setdefault(vi, vt[ti])
    pos = np.zeros((SIZE, SIZE, 3))
    island = np.zeros((SIZE, SIZE), dtype=bool)
    raster(tris_uv, tris_pos, SIZE, pos, island)
    print(f"body: {len(tris_uv)} triangles, {island.mean() * 100:.1f}% of the texture covered")

    body_ids = np.array(sorted(vert_uv))
    B = v[body_ids]
    neutral = neutral_mask(pos, island, B)

    # lips (for lipstick): the reddish skin around the mouth
    mouth = (pos - np.array([0.0, 6.6, 1.45])) / np.array([0.34, 0.2, 0.45])
    near_mouth = np.clip((1.0 - np.linalg.norm(mouth, axis=2)) / 0.3, 0, 1) * island
    lip_red = []

    layers = []
    brows = []
    for skin_path, brow_name in LAYERS:
        im = Image.open(os.path.join(sysdir, "skins", skin_path)).convert("RGB").resize((SIZE, SIZE), Image.Resampling.BOX)
        lin = to_linear(np.asarray(im, dtype=np.float64) / 255.0)
        mean = np.median(lin[island & (neutral == 0)], axis=0)
        detail = lin / mean
        # flatten the baked large-scale shading a little (the renderer adds its own occlusion)
        low = blur(detail, island, 20)
        lum = low.mean(axis=2, keepdims=True)
        detail = detail / np.clip(lum, 0.3, 3.0) ** 0.5
        local = blur(detail, island & (neutral == 0), 24)
        detail = detail * (1 - neutral[..., None]) + local * neutral[..., None]
        detail[~island] = 1.0
        lip_red.append(detail[..., 0] / np.maximum(detail[..., 1], 1e-3))
        detail, grown = dilate(detail, island, 8)
        detail[~grown] = 1.0

        # eyebrows: the proxy's vertices sit on body triangles; project its texture into the body UVs
        bdir = os.path.join(sysdir, "eyebrows", brow_name)
        bv, bvt, bfaces = load_obj(os.path.join(bdir, brow_name + ".obj"))
        refs, wts = load_mhclo(os.path.join(bdir, brow_name + ".mhclo"))
        assert len(refs) == len(bv), (len(refs), len(bv))
        buv = np.array([sum(w * vert_uv.get(r, np.zeros(2)) for r, w in zip(rr, ww)) for rr, ww in zip(refs, wts)])
        btex = np.asarray(Image.open(os.path.join(bdir, brow_name + ".png")).convert("RGBA"), dtype=np.float64) / 255.0
        btris, battr = [], []
        for fcs in bfaces.values():
            for fc in fcs:
                for k in range(1, len(fc) - 1):
                    c = (fc[0], fc[k], fc[k + 1])
                    btris.append([buv[i] for i, _ in c])
                    battr.append([bvt[t] for _, t in c])
        brow_uv = np.zeros((SIZE, SIZE, 2))
        brow_mask = np.zeros((SIZE, SIZE), dtype=bool)
        raster(btris, battr, SIZE, brow_uv, brow_mask)
        th, tw = btex.shape[:2]
        tx = np.clip((brow_uv[..., 0] * tw).astype(int), 0, tw - 1)
        ty = np.clip(((1 - brow_uv[..., 1]) * th).astype(int), 0, th - 1)
        # a body texel covers ~4x4 texels of the brow texture: average them
        alpha = blur(btex[..., 3:4], np.ones(btex.shape[:2], dtype=bool), 1)[..., 0]
        brow = np.where(brow_mask, alpha[ty, tx], 0.0)
        # averaged strands are faint: the densest tenth of the brow becomes fully covered
        brow = np.clip(brow / np.percentile(brow[brow > 0.02], 90), 0, 1) ** 0.8
        print(f"{skin_path}: mean skin {mean.round(3)}, detail range {detail.min():.2f}..{detail.max():.2f}, "
              f"brows {brow_mask.sum()} texels")

        brows.append(brow)
        rgba = np.zeros((SIZE, SIZE, 4), dtype=np.uint8)
        rgba[..., :3] = np.round(to_srgb(detail * 0.5) * 255)
        rgba[..., 3] = np.round(np.clip(brow, 0, 1) * 255)
        layers.append(rgba[::-1])  # row 0 = v 0
        if os.environ.get("MM_PREVIEW"):
            Image.fromarray(rgba).save(f"{os.environ['MM_PREVIEW']}/layer{len(layers) - 1}.png")

    # eyelash strands for the lash cards (UVs from the eyelashes proxy, see import_makehuman.py)
    lash = Image.open(os.path.join(sysdir, "eyelashes", LASHES, LASHES + ".png")).convert("RGBA").resize((SIZE, SIZE), Image.Resampling.BICUBIC)
    rgba = np.zeros((SIZE, SIZE, 4), dtype=np.uint8)
    rgba[..., 3] = np.asarray(lash)[..., 3]
    red = np.mean(lip_red, axis=0)
    lips = blur((np.clip((red - 1.08) / 0.25, 0, 1) * near_mouth)[..., None], island, 1)[..., 0]
    rgba[..., 0] = np.round(to_srgb(np.clip(lips * 1.3, 0, 1)) * 255)
    print(f"lip mask: {(lips > 0.5).sum()} texels")
    if os.environ.get("MM_PREVIEW"):
        Image.fromarray(rgba[..., 0]).save(f"{os.environ['MM_PREVIEW']}/lips.png")
    layers.append(rgba[::-1])

    with open(out, "wb") as f:
        f.write(b"MMRA" + struct.pack("<III", SIZE, SIZE, len(layers)))
        for rgba in layers:
            f.write(rgba.tobytes())
    print(f"wrote {out}")
    if out_normal:
        write_relief(out_normal, sysdir, tris_uv, tris_pos, B, brows, lips)


def write_relief(out, sysdir, tris_uv, tris_pos, B, brows, lips):
    """Second output: per body layer rgb = tangent-space normal * 0.5 + 0.5 (+y = +v), a = height."""
    f = NSIZE // SIZE
    pos = np.zeros((NSIZE, NSIZE, 3))
    island = np.zeros((NSIZE, NSIZE), dtype=bool)
    raster(tris_uv, tris_pos, NSIZE, pos, island)
    neutral = neutral_mask(pos, island, B)
    # around the eyes the photo shows lashes and the dark eye opening, not skin relief
    eyes = np.zeros((NSIZE, NSIZE))
    for side in (1, -1):
        e = (pos - np.array([0.31 * side, 7.28, 1.3])) / np.array([0.24, 0.14, 0.3])
        eyes = np.maximum(eyes, np.clip((1.0 - np.linalg.norm(e, axis=2)) / 0.4, 0, 1))
    lips_n = blur(upsample(lips, f)[..., None], island, 2)[..., 0]
    layers = []
    for (skin_path, _), brow in zip(LAYERS, brows):
        im = Image.open(os.path.join(sysdir, "skins", skin_path)).convert("RGB")
        if im.size != (NSIZE, NSIZE):
            im = im.resize((NSIZE, NSIZE), Image.Resampling.BOX)
        lin = to_linear(np.asarray(im, dtype=np.float64) / 255.0)
        brow_n = blur(upsample(brow, f)[..., None], island, 3)[..., 0]
        suppress = np.maximum.reduce([neutral, np.clip(brow_n * 1.5, 0, 1) * 0.8, lips_n * 0.75, eyes * 0.85])
        n, h = bake_relief(lin, island, suppress, NSIZE)
        tilt = np.degrees(np.arccos(np.clip(n[..., 2][island], -1, 1)))
        print(f"{skin_path}: relief tilt mean {tilt.mean():.1f} deg, p99 {np.percentile(tilt, 99):.1f} deg")
        rgba = np.zeros((NSIZE, NSIZE, 4), dtype=np.uint8)
        rgba[..., :3] = np.round(np.clip(n * 0.5 + 0.5, 0, 1) * 255)
        rgba[..., 3] = np.round(np.clip(h * 0.5 + 0.5, 0, 1) * 255)
        if os.environ.get("MM_PREVIEW"):
            Image.fromarray(rgba[..., :3]).save(f"{os.environ['MM_PREVIEW']}/normal{len(layers)}.png")
            Image.fromarray(rgba[..., 3]).save(f"{os.environ['MM_PREVIEW']}/height{len(layers)}.png")
        layers.append(rgba[::-1])  # row 0 = v 0
    with open(out, "wb") as fo:
        fo.write(b"MMRA" + struct.pack("<III", NSIZE, NSIZE, len(layers)))
        for rgba in layers:
            fo.write(rgba.tobytes())
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
