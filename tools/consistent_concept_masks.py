#!/usr/bin/env python3
"""Derives view-consistent concept masks for the body targets: one silhouette per axis that a single body can match.

    uv run -q --with numpy --with pillow --with scipy python -I tools/consistent_concept_masks.py

AI concept sheets contradict themselves between views (the Schuetze backs are ~15% slimmer than the fronts, one side
view is tilted by a degree), while pose (arm angle, stance) may differ per view. Front and back keep their pose and
meet halfway in width (per row the torso and each leg get the geometric mean of both views' widths); the gap between
the legs is left to the stance of each view (a pose). Both sides become the median of the right side and the left side
rotated onto it (the left one keeps the sheet's tilt: a pose, matched by the turnaround lean).
Median shape = zero level of the mean signed distance. Writes docs/concept/masks/<target>_<view>_konsistent.png
(normalised frame of tools/concept_compare.py), read by concept_compare.py and fit_concept_body.py.
"""
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import concept_compare as cc

MASKS = os.path.join(ROOT, "docs", "concept", "masks")
TARGETS = ["schuetze_koerper_m", "schuetze_koerper_w"]
ALIGN_REACH = 24
TILT_SEARCH = np.arange(-3, 3.01, 0.25)
MAX_TORSO_WIDTH = 0.22
SMOOTH_ROWS = 3.0


def normalised(mask):
    return cc.normalise(np.zeros(mask.shape + (3,)), mask)[1]


def concept(target, view):
    return normalised(np.asarray(Image.open(os.path.join(MASKS, f"{target}_{view}.png")).convert("L")) > 127)


def consistent_path(target, view):
    return os.path.join(MASKS, f"{target}_{view}_konsistent.png")


def consistent(target, view):
    return np.asarray(Image.open(consistent_path(target, view)).convert("L")) > 127


def iou(a, b):
    return (a & b).sum() / max((a | b).sum(), 1)


def signed_distance(mask):
    return ndimage.distance_transform_edt(~mask) - ndimage.distance_transform_edt(mask)


def median_shape(a, b):
    return normalised((signed_distance(a) + signed_distance(b)) * 0.5 < 0)


def aligned(mask, reference):
    best = max(range(-ALIGN_REACH, ALIGN_REACH + 1), key=lambda s: iou(np.roll(mask, s, 1), reference))
    return np.roll(mask, best, 1)


def tilted(mask, degrees):
    return normalised(ndimage.rotate(mask.astype(float), degrees, reshape=False, order=1) > 0.5)


def tilt_onto(mask, reference):
    return max(TILT_SEARCH, key=lambda d: iou(aligned(tilted(mask, d), reference), reference))


def facing_right(mask):
    rows = np.nonzero(mask.any(1))[0]
    bottom, height = rows.max(), rows.max() - rows.min()
    feet = mask[bottom - int(0.03 * height):bottom + 1]
    shins = mask[bottom - int(0.15 * height):bottom - int(0.1 * height)]
    return np.nonzero(feet)[1].mean() > np.nonzero(shins)[1].mean()


def facing(mask, right):
    return mask if facing_right(mask) == right else mask[:, ::-1]


def runs(row):
    padded = np.concatenate([[False], row, [False]])
    edges = np.nonzero(padded[1:] != padded[:-1])[0]
    return list(zip(edges[::2], edges[1::2]))


def body_runs(row, centre, max_torso):
    row_runs = runs(row)
    middle = [(a, b) for a, b in row_runs if a <= centre < b]
    if middle:
        return [middle[0]] if middle[0][1] - middle[0][0] <= max_torso else []
    left = [(a, b) for a, b in row_runs if b <= centre]
    right = [(a, b) for a, b in row_runs if a > centre]
    return [left[-1], right[0]] if left and right else []


def width_factors(mask, other):
    centre, max_torso = mask.shape[1] / 2, MAX_TORSO_WIDTH * cc.NORMAL_HEIGHT
    log_factor = np.full((mask.shape[0], 2), np.nan)
    for r in range(mask.shape[0]):
        own, theirs = body_runs(mask[r], centre, max_torso), body_runs(other[r], centre, max_torso)
        if own and len(own) == len(theirs):
            for k, ((a, b), (c, d)) in enumerate(zip(own, theirs)):
                log_factor[r, k] = 0.5 * np.log((d - c) / (b - a))
            if len(own) == 1:
                log_factor[r, 1] = log_factor[r, 0]
    index = np.arange(mask.shape[0])
    for k in range(2):
        valid = np.isfinite(log_factor[:, k])
        log_factor[:, k] = np.interp(index, index[valid], log_factor[valid, k]) if valid.any() else 0.0
    return np.exp(ndimage.gaussian_filter1d(log_factor, SMOOTH_ROWS, axis=0, mode="nearest"))


def with_widths(mask, factors):
    centre, max_torso = mask.shape[1] / 2, MAX_TORSO_WIDTH * cc.NORMAL_HEIGHT
    out = mask.copy()
    columns = np.arange(mask.shape[1])
    for r in range(mask.shape[0]):
        for k, (a, b) in enumerate(body_runs(mask[r], centre, max_torso)):
            middle, half = (a + b) * 0.5, (b - a) * 0.5 * factors[r, k]
            out[r, a:b] = False
            out[r] |= (columns + 0.5 > middle - half) & (columns + 0.5 < middle + half)
    return out


def consistent_front_back(target):
    front, back = concept(target, "front"), concept(target, "ruecken")
    back_as_front = aligned(back[:, ::-1], front)
    front_out = normalised(with_widths(front, width_factors(front, back_as_front)))
    back_out = normalised(with_widths(back_as_front, width_factors(back_as_front, front))[:, ::-1])
    return front_out, back_out


def consistent_sides(target):
    right = facing(concept(target, "seite_r"), True)
    left = facing(concept(target, "seite_l"), True)
    tilt = tilt_onto(left, right)
    side = median_shape(aligned(tilted(left, tilt), right), right)
    left_side = aligned(tilted(side, -tilt), left)
    return facing(left_side, facing_right(concept(target, "seite_l"))), facing(side, facing_right(concept(target, "seite_r")))


def main():
    for target in TARGETS:
        front, back = consistent_front_back(target)
        left, right = consistent_sides(target)
        views = {"front": front, "ruecken": back, "seite_l": left, "seite_r": right}
        for view, mask in views.items():
            Image.fromarray(np.uint8(mask) * 255).save(consistent_path(target, view))
            print(f"{target} {view}: IoU zum Konzept {iou(mask, concept(target, view)):.3f}")


if __name__ == "__main__":
    main()
