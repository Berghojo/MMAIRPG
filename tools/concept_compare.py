#!/usr/bin/env python3
"""Measures how close the in-game figures are to the concept art (docs/concept/PIPELINE.md, phase 0).

    python3 -I tools/concept_compare.py masks   docs/concept/targets.json
    python3 -I tools/concept_compare.py compare docs/concept/targets.json <render dir> <out dir>

`masks` cuts the concept figures out once (turnaround sheet: background model; busy backgrounds: the target's
traced polygon; `close`: n px closing plus hole fill for dark clothing on a dark background; `cut`: a traced
polygon (or a list of them) of background the cut-out kept, such as a rim-light glow, removed afterwards; `keep`: a traced polygon of
figure the cut-out lost (dark clothing, toes beyond the floor-shadow cut) against the background, added before the cut; `gaps`: seed points in background
seen through the figure (between the thighs, between coat and legs, under the arms) that the hole fill closed, each
flooded through the background colour of the box border and removed) and writes docs/concept/masks/<target>_<view>.png plus masks_review.png for a visual check.
`compare` reads the studio renders written by tools/concept_compare.sh (<target>_<view>.png and one empty studio
frame leer.png), cuts the figure out by their difference, and writes per view:
silhouette IoU after normalising both figures to the same height, the width profile over the height
(shoulder, waist, hip), colour (CIELAB mean, contrast, palette distance) and detail density
(mean luminance gradient inside the figure), plus a similarity per category in 0..1 (silhouette = IoU; profile = 1 -
summed width difference / concept width; proportions and lightness, contrast, chroma, detail = smaller / larger;
palette = 1 - delta E / PALETTE_SCALE). Where docs/concept/masks/<target>_<view>_konsistent.png exists
(tools/consistent_concept_masks.py: the sheet's views reconciled into silhouettes one body can match) the IoU against
it is reported too ("konsistent"). Output: metrics.json, summary.txt, sheet.png.
"""
import json
import os
import re
import sys
from collections import deque

import numpy as np
from PIL import Image, ImageDraw

NORMAL_HEIGHT = 512
NORMAL_WIDTH = 640
PALETTE_SIZE = 6
PROFILE_LEVELS = (0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9)
SHOULDER_BAND = (0.12, 0.3)
WAIST_BAND = (0.36, 0.52)
HIP_BAND = (0.46, 0.62)
LUMINANCE_STEP = 0.07
SATURATION_STEP = 0.05
ANKLE_HEIGHT = 0.07
GAP_COLOUR_TOLERANCE = 0.06
FOOT_REACH = 14
STUDIO_DIFFERENCE = 0.02
PALETTE_SCALE = 50.0
PROPORTIONS = ("shoulder", "waist_to_shoulder", "hip_to_shoulder", "aspect")
RATIO_CATEGORIES = ("lightness", "contrast", "chroma", "detail")


def load_rgb(path):
    return np.asarray(Image.open(path).convert("RGB"), dtype=np.float64) / 255.0


def box_blur(img, mask, radius):
    w = mask.astype(np.float64)
    num = img * w
    for _ in range(3):
        for axis in (0, 1):
            k = 2 * radius + 1
            pad = [(radius + 1, radius) if a == axis else (0, 0) for a in range(img.ndim)]
            cs = np.cumsum(np.pad(num, pad, mode="edge"), axis=axis)
            num = (np.take(cs, range(k, cs.shape[axis]), axis=axis) - np.take(cs, range(0, cs.shape[axis] - k), axis=axis)) / k
            cw = np.cumsum(np.pad(w, pad, mode="edge"), axis=axis)
            w = (np.take(cw, range(k, cw.shape[axis]), axis=axis) - np.take(cw, range(0, cw.shape[axis] - k), axis=axis)) / k
    return num / np.maximum(w, 1e-6)


def dilate(mask, steps):
    m = mask.copy()
    for _ in range(steps):
        m = m | np.roll(m, 1, 0) | np.roll(m, -1, 0) | np.roll(m, 1, 1) | np.roll(m, -1, 1)
    return m


def erode(mask, steps):
    return ~dilate(~mask, steps)


def flood(seed_mask, passable):
    h, w = passable.shape
    seen = seed_mask & passable
    queue = deque(zip(*np.nonzero(seen)))
    while queue:
        y, x = queue.popleft()
        for ny, nx in ((y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)):
            if 0 <= ny < h and 0 <= nx < w and passable[ny, nx] and not seen[ny, nx]:
                seen[ny, nx] = True
                queue.append((ny, nx))
    return seen


def fill_holes(mask):
    border = np.zeros_like(mask)
    border[0, :] = border[-1, :] = border[:, 0] = border[:, -1] = True
    outside = flood(border, ~mask)
    return ~outside


def largest_component(mask):
    remaining = mask.copy()
    best = np.zeros_like(mask)
    while remaining.any():
        y, x = np.argwhere(remaining)[0]
        seed = np.zeros_like(mask)
        seed[y, x] = True
        part = flood(seed, remaining)
        remaining &= ~part
        if part.sum() > best.sum():
            best = part
    return best


def clean(mask, close=2):
    mask = erode(dilate(mask, close), close)
    mask = dilate(erode(mask, 1), 1)
    return fill_holes(largest_component(mask))


def plain_background_mask(rgb):
    lum = rgb.mean(2)
    sat = rgb.max(2) - rgb.min(2)
    figure = np.zeros(lum.shape, dtype=bool)
    for _ in range(4):
        background = box_blur(lum, ~dilate(figure, 6), 40)
        figure = (np.abs(lum - background) > LUMINANCE_STEP) | (sat > SATURATION_STEP)
    return clean(without_floor_shadow(clean(figure, 3)), 1)


def closed_without_holes(mask, steps):
    padded = np.pad(mask, steps + 1)
    closed = erode(dilate(padded, steps), steps)[steps + 1:-steps - 1, steps + 1:-steps - 1] | mask
    border = np.zeros(mask.shape, dtype=bool)
    border[0, :] = border[-1, :] = border[:, 0] = border[:, -1] = True
    return ~flood(border, ~closed)


def without_floor_shadow(mask):
    rows = np.nonzero(mask.any(1))[0]
    top, bottom = rows.min(), rows.max()
    ankle = int(bottom - ANKLE_HEIGHT * (bottom - top))
    support = dilate(mask[ankle - 4:ankle + 4].any(0)[None], FOOT_REACH)[0]
    out = mask.copy()
    out[ankle:, ~support] = False
    return out


def polygons(traced):
    if traced and isinstance(traced[0][0], list):
        return traced
    return [traced] if traced else []


def polygon_mask(shape, polygon):
    im = Image.new("L", (shape[1], shape[0]), 0)
    ImageDraw.Draw(im).polygon([tuple(p) for p in polygon], fill=255)
    return np.asarray(im) > 127


def background_colour(rgb):
    return np.median(np.concatenate([rgb[0], rgb[-1], rgb[:, 0], rgb[:, -1]]), 0)


def without_gaps(rgb, mask, seeds):
    background_like = np.linalg.norm(rgb - background_colour(rgb), axis=-1) < GAP_COLOUR_TOLERANCE
    seed_mask = np.zeros_like(mask)
    for x, y in seeds:
        seed_mask[y, x] = True
    gaps = flood(seed_mask, mask & background_like)
    return mask & ~gaps


def difference_mask(with_figure, plate):
    return clean(np.abs(with_figure - plate).max(2) > STUDIO_DIFFERENCE, 2)


def normalise(rgb, mask):
    ys, xs = np.nonzero(mask)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    scale = NORMAL_HEIGHT / (y1 - y0)
    width = max(1, int(round((x1 - x0) * scale)))
    crop_rgb = Image.fromarray(np.uint8(np.clip(rgb[y0:y1, x0:x1], 0, 1) * 255)).resize((width, NORMAL_HEIGHT), Image.Resampling.LANCZOS)
    crop_mask = Image.fromarray(np.uint8(mask[y0:y1, x0:x1]) * 255).resize((width, NORMAL_HEIGHT), Image.Resampling.BILINEAR)
    out_rgb = np.zeros((NORMAL_HEIGHT, NORMAL_WIDTH, 3))
    out_mask = np.zeros((NORMAL_HEIGHT, NORMAL_WIDTH), dtype=bool)
    centre = (xs.mean() - x0) * scale
    left = int(round(NORMAL_WIDTH / 2 - centre))
    src0, dst0 = max(0, -left), max(0, left)
    n = min(width - src0, NORMAL_WIDTH - dst0)
    out_rgb[:, dst0:dst0 + n] = np.asarray(crop_rgb, dtype=np.float64)[:, src0:src0 + n] / 255.0
    out_mask[:, dst0:dst0 + n] = np.asarray(crop_mask)[:, src0:src0 + n] > 127
    return out_rgb, out_mask


def srgb_to_lab(rgb):
    lin = np.where(rgb <= 0.04045, rgb / 12.92, ((rgb + 0.055) / 1.055) ** 2.4)
    m = np.array([[0.4124, 0.3576, 0.1805], [0.2126, 0.7152, 0.0722], [0.0193, 0.1192, 0.9505]])
    xyz = lin @ m.T / np.array([0.9505, 1.0, 1.089])
    f = np.where(xyz > 0.008856, np.cbrt(xyz), 7.787 * xyz + 16 / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], -1)


def palette(lab):
    order = np.argsort(lab[:, 0])
    centres = lab[order[((np.arange(PALETTE_SIZE) + 0.5) / PALETTE_SIZE * len(order)).astype(int)]].copy()
    for _ in range(20):
        nearest = np.argmin(((lab[:, None, :] - centres[None]) ** 2).sum(2), 1)
        for k in range(PALETTE_SIZE):
            if (nearest == k).any():
                centres[k] = lab[nearest == k].mean(0)
    share = np.bincount(nearest, minlength=PALETTE_SIZE) / len(lab)
    return centres, share


def palette_distance(a, b):
    (ca, sa), (cb, sb) = a, b
    d = np.linalg.norm(ca[:, None] - cb[None], axis=2)
    return float(0.5 * ((d.min(1) * sa).sum() + (d.min(0) * sb).sum()))


def width_profile(mask):
    rows = np.zeros(NORMAL_HEIGHT)
    for y in range(NORMAL_HEIGHT):
        xs = np.nonzero(mask[y])[0]
        rows[y] = (xs.max() - xs.min() + 1) / NORMAL_HEIGHT if len(xs) else 0.0
    kernel = np.ones(9) / 9
    return np.convolve(np.pad(rows, 4, mode="edge"), kernel, mode="valid")


def band(profile, lo, hi, pick):
    return float(pick(profile[int(lo * NORMAL_HEIGHT):int(hi * NORMAL_HEIGHT)]))


def measure(rgb, mask):
    lab = srgb_to_lab(rgb)
    inside = lab[mask]
    lum = lab[..., 0]
    gy, gx = np.gradient(lum)
    core = erode(mask, 3)
    profile = width_profile(mask)
    shoulder = band(profile, *SHOULDER_BAND, np.max)
    return {
        "profile": profile,
        "palette": palette(inside),
        "lightness": float(inside[:, 0].mean()),
        "contrast": float(inside[:, 0].std()),
        "chroma": float(np.hypot(inside[:, 1], inside[:, 2]).mean()),
        "warmth": float(inside[:, 2].mean()),
        "detail": float(np.hypot(gx, gy)[core].mean()),
        "shoulder": shoulder,
        "waist_to_shoulder": band(profile, *WAIST_BAND, np.min) / max(shoulder, 1e-6),
        "hip_to_shoulder": band(profile, *HIP_BAND, np.max) / max(shoulder, 1e-6),
        "aspect": float(mask.any(0).sum() / NORMAL_HEIGHT),
    }


def ratio(a, b):
    return float(min(abs(a), abs(b)) / max(abs(a), abs(b), 1e-6))


def similarity(c, g, iou, palette_delta_e):
    rows = (c["profile"] > 0) | (g["profile"] > 0)
    profile = 1 - np.abs(c["profile"] - g["profile"])[rows].sum() / max(c["profile"][rows].sum(), 1e-6)
    out = {"silhouette": iou, "profile": float(max(0.0, profile)),
           "proportions": float(np.mean([ratio(c[k], g[k]) for k in PROPORTIONS])),
           "palette": float(max(0.0, 1 - palette_delta_e / PALETTE_SCALE))}
    for k in RATIO_CATEGORIES:
        out[k] = ratio(c[k], g[k])
    return out


def compare_view(concept_rgb, concept_mask, game_rgb, game_mask):
    c_rgb, c_mask = normalise(concept_rgb, concept_mask)
    g_rgb, g_mask = normalise(game_rgb, game_mask)
    c, g = measure(c_rgb, c_mask), measure(g_rgb, g_mask)
    iou = float((c_mask & g_mask).sum() / max((c_mask | g_mask).sum(), 1))
    metrics = {"silhouette_iou": iou, "profile_error": float(np.abs(c["profile"] - g["profile"]).mean()),
               "palette_delta_e": palette_distance(c["palette"], g["palette"])}
    metrics["similarity"] = similarity(c, g, iou, metrics["palette_delta_e"])
    for key in ("shoulder", "waist_to_shoulder", "hip_to_shoulder", "aspect", "lightness", "contrast", "chroma", "warmth", "detail"):
        metrics[key] = {"konzept": c[key], "spiel": g[key]}
    metrics["profile"] = {"konzept": [float(c["profile"][int(t * NORMAL_HEIGHT)]) for t in PROFILE_LEVELS],
                          "spiel": [float(g["profile"][int(t * NORMAL_HEIGHT)]) for t in PROFILE_LEVELS]}
    return metrics, (c_rgb, c_mask, g_rgb, g_mask, c, g)


def to_image(rgb):
    return Image.fromarray(np.uint8(np.clip(rgb, 0, 1) * 255))


def overlay(c_mask, g_mask):
    out = np.zeros(c_mask.shape + (3,))
    out[c_mask & ~g_mask] = (0.85, 0.25, 0.2)
    out[g_mask & ~c_mask] = (0.2, 0.7, 0.85)
    out[c_mask & g_mask] = (0.85, 0.85, 0.8)
    return to_image(out)


def profile_plot(c_profile, g_profile):
    im = Image.new("RGB", (NORMAL_WIDTH // 2, NORMAL_HEIGHT), (24, 24, 28))
    dr = ImageDraw.Draw(im)
    scale = NORMAL_WIDTH / 2 / 0.8
    for t in PROFILE_LEVELS:
        dr.line([(0, t * NORMAL_HEIGHT), (NORMAL_WIDTH // 2, t * NORMAL_HEIGHT)], fill=(50, 50, 56))
    for profile, colour in ((c_profile, (220, 70, 55)), (g_profile, (55, 180, 220))):
        dr.line([(float(profile[y]) * scale, y) for y in range(NORMAL_HEIGHT)], fill=colour, width=2)
    return im


def palette_strip(pal, width):
    centres, share = pal
    im = Image.new("RGB", (width, 24))
    dr = ImageDraw.Draw(im)
    x = 0.0
    for k in np.argsort(-share):
        rgb = lab_to_srgb(centres[k])
        dr.rectangle([x, 0, x + share[k] * width, 24], fill=tuple(int(v * 255) for v in rgb))
        x += share[k] * width
    return im


def lab_to_srgb(lab):
    fy = (lab[0] + 16) / 116
    f = np.array([fy + lab[1] / 500, fy, fy - lab[2] / 200])
    xyz = np.where(f > 0.2069, f ** 3, (f - 16 / 116) / 7.787) * np.array([0.9505, 1.0, 1.089])
    m = np.array([[3.2406, -1.5372, -0.4986], [-0.9689, 1.8758, 0.0415], [0.0557, -0.2040, 1.0570]])
    lin = np.clip(m @ xyz, 0, 1)
    return np.where(lin <= 0.0031308, lin * 12.92, 1.055 * lin ** (1 / 2.4) - 0.055)


def view_panel(title, metrics, parts):
    c_rgb, c_mask, g_rgb, g_mask, c, g = parts
    tiles = [to_image(c_rgb * c_mask[..., None]), to_image(g_rgb * g_mask[..., None]), overlay(c_mask, g_mask),
             profile_plot(c["profile"], g["profile"])]
    width = sum(t.width for t in tiles)
    panel = Image.new("RGB", (width, NORMAL_HEIGHT + 84), (16, 16, 18))
    x = 0
    for t in tiles:
        panel.paste(t, (x, 0))
        x += t.width
    panel.paste(palette_strip(c["palette"], NORMAL_WIDTH), (0, NORMAL_HEIGHT + 4))
    panel.paste(palette_strip(g["palette"], NORMAL_WIDTH), (NORMAL_WIDTH, NORMAL_HEIGHT + 4))
    dr = ImageDraw.Draw(panel)
    m = metrics
    dr.text((6, NORMAL_HEIGHT + 34), f"{title}   IoU {m['silhouette_iou']:.2f}   Profil {m['profile_error']:.3f}   "
            f"Palette dE {m['palette_delta_e']:.1f}", fill=(235, 235, 230))
    dr.text((6, NORMAL_HEIGHT + 54), "   ".join(f"{k} {m[k]['konzept']:.2f}/{m[k]['spiel']:.2f}" for k in
            ("shoulder", "waist_to_shoulder", "hip_to_shoulder", "lightness", "contrast", "chroma", "detail")) + "   (Konzept/Spiel)",
            fill=(190, 190, 185))
    return panel


def concept_mask_path(root, target, view):
    return os.path.join(root, "masks", f"{target['name']}_{view['view']}.png")


def consistent_mask_path(root, target, view):
    return os.path.join(root, "masks", f"{target['name']}_{view['view']}_konsistent.png")


def consistent_iou(root, target, view, game_mask):
    path = consistent_mask_path(root, target, view)
    if not os.path.exists(path):
        return None
    reference = np.asarray(Image.open(path).convert("L")) > 127
    normalised_game = normalise(np.zeros(game_mask.shape + (3,)), game_mask)[1]
    return float((reference & normalised_game).sum() / max((reference | normalised_game).sum(), 1))


def concept_crop(root, view):
    rgb = load_rgb(os.path.join(root, view["concept"]))
    x0, y0, x1, y1 = view["box"]
    return rgb[y0:y1, x0:x1]


def make_masks(targets_path):
    root = os.path.dirname(os.path.abspath(targets_path))
    spec = json.load(open(targets_path))
    os.makedirs(os.path.join(root, "masks"), exist_ok=True)
    review = []
    for target in spec["targets"]:
        for view in target["views"]:
            crop = concept_crop(root, view)
            x0, y0 = view["box"][:2]
            if "polygon" in view:
                mask = polygon_mask(crop.shape, [(x - x0, y - y0) for x, y in view["polygon"]])
            else:
                mask = plain_background_mask(crop)
            if "close" in view:
                mask = closed_without_holes(mask, view["close"])
            for polygon in polygons(view.get("keep", [])):
                mask |= polygon_mask(crop.shape, [(x - x0, y - y0) for x, y in polygon])
            for polygon in polygons(view.get("cut", [])):
                mask &= ~polygon_mask(crop.shape, [(x - x0, y - y0) for x, y in polygon])
            if "gaps" in view:
                mask = without_gaps(crop, mask, [(x - x0, y - y0) for x, y in view["gaps"]])
            Image.fromarray(np.uint8(mask) * 255).save(concept_mask_path(root, target, view))
            shown = crop * (0.35 + 0.65 * mask[..., None])
            shown[mask & ~erode(mask, 1)] = (1.0, 0.3, 0.2)
            review.append(to_image(shown))
            print(f"{target['name']} {view['view']}: Maske {mask.sum()} px")
    height = max(r.height for r in review)
    sheet = Image.new("RGB", (sum(r.width for r in review), height))
    x = 0
    for r in review:
        sheet.paste(r, (x, 0))
        x += r.width
    sheet.save(os.path.join(root, "masks", "masks_review.png"))


def compare(targets_path, render_dir, out_dir, only=""):
    root = os.path.dirname(os.path.abspath(targets_path))
    spec = json.load(open(targets_path))
    os.makedirs(out_dir, exist_ok=True)
    plate_path = os.path.join(render_dir, "leer.png")
    if not os.path.exists(plate_path):
        print("fehlt: " + plate_path)
        return
    plate = load_rgb(plate_path)
    results, panels, lines = {}, [], []
    for target in spec["targets"]:
        if not re.search(only, target["name"]):
            continue
        for view in target["views"]:
            key = f"{target['name']}_{view['view']}"
            shot = os.path.join(render_dir, key + ".png")
            if not os.path.exists(shot):
                print("fehlt: " + shot)
                continue
            concept_rgb = concept_crop(root, view)
            concept_mask = np.asarray(Image.open(concept_mask_path(root, target, view))) > 127
            game_rgb = load_rgb(shot)
            game_mask = difference_mask(game_rgb, plate)
            if view.get("mirror"):
                game_rgb, game_mask = game_rgb[:, ::-1], game_mask[:, ::-1]
            metrics, parts = compare_view(concept_rgb, concept_mask, game_rgb, game_mask)
            consistent = consistent_iou(root, target, view, game_mask)
            if consistent is not None:
                metrics["silhouette_iou_konsistent"] = consistent
            results[key] = metrics
            panels.append(view_panel(key, metrics, parts))
            consistent_text = f" (konsistent {consistent:.3f})" if consistent is not None else ""
            lines.append(f"{key:24s} IoU {metrics['silhouette_iou']:.3f}{consistent_text}  Profil {metrics['profile_error']:.4f}  "
                         f"Palette dE {metrics['palette_delta_e']:5.1f}  Helligkeit {metrics['lightness']['konzept']:5.1f}/"
                         f"{metrics['lightness']['spiel']:5.1f}  Kontrast {metrics['contrast']['konzept']:5.1f}/{metrics['contrast']['spiel']:5.1f}  "
                         f"Detail {metrics['detail']['konzept']:4.2f}/{metrics['detail']['spiel']:4.2f}")
            lines.append(f"{'':24s} Aehnlichkeit " + "  ".join(f"{k} {v * 100:3.0f}%" for k, v in metrics["similarity"].items()))
    json.dump(results, open(os.path.join(out_dir, "metrics.json"), "w"), indent=1)
    open(os.path.join(out_dir, "summary.txt"), "w").write("\n".join(lines) + "\n")
    print("\n".join(lines))
    if panels:
        sheet = Image.new("RGB", (max(p.width for p in panels), sum(p.height for p in panels)))
        y = 0
        for p in panels:
            sheet.paste(p, (0, y))
            y += p.height
        sheet.save(os.path.join(out_dir, "sheet.png"))


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == "masks":
        make_masks(sys.argv[2])
    elif len(sys.argv) >= 5 and sys.argv[1] == "compare":
        compare(sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5] if len(sys.argv) > 5 else "")
    else:
        print(__doc__)
        sys.exit(2)


if __name__ == "__main__":
    main()
