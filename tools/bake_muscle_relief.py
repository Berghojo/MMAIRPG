#!/usr/bin/env python3
"""Bakes the muscle relief of the human body (assets/human/skin_muscle.dds) from the Schuetze concept sheet.

    uv run -q --with numpy --with pillow --with scipy python -I tools/bake_muscle_relief.py build /tmp/muscle.rgba
    build/mm_texbake --rgba-normal /tmp/muscle.rgba --dds assets/human/skin_muscle.dds

Per body (female, male) and concept view (front, both sides, back) mm_charview renders the figure in the view's pose
from docs/concept/targets.json and exports the posed skin with its UVs. Every texel of the body's UV layout is placed
on the sheet the way the fitted silhouettes line up (tools/fit_concept_body.py: same normalised frame, the concept
shifted onto the game outline) and reads the sheet's shading there: log luminance, band-passed to the size of muscle
bellies and the grooves between them (larger patches are lighting, smaller ones paint strokes and misregistration). The
sheet is lit from the front and above, so brightness is mostly the slope towards the light: a muscle is bright on top
and dark underneath. Integrating it down the image (leaky, both ways, over SLOPE_REACH pixels) gives the height, plus
GROOVE_SHARE of the shading itself for the dark grooves. A texel counts in a view only where it is visible (depth buffer) and by how squarely it faces the camera;
cloth, hair, the head and the painted underwear (tools/bake_underwear.py) are left out, fading in over SKIN_EDGE_SOFTNESS pixels. The views are blended, the result is soft-clipped, faded flat towards UV
seams, turned into slopes (MUSCLE_TILT for a typical slope) and written as a tangent-space normal map: "MMRA" u32
width, height, layers (female, male), then RGBA8 rows per layer (rgb = normal * 0.5 + 0.5, +y = +v; a = height),
row 0 = v 0. The game blends it in by muscle and weight (appearance.cpp, muscleRelief).
"""
import json
import os
import shlex
import struct
import sys
import tempfile

import numpy as np
from PIL import Image
from scipy import ndimage, signal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import concept_compare as cc
import consistent_concept_masks as ccm
import fit_concept_body as fit
import bake_underwear as uw
from bake_human_skin import border_fade, dilate, raster

SIZE = 1024
VIEWS = [("front", 0, 2, 0), ("seite_l", 1, 0, 2), ("ruecken", 2, 2, 0), ("seite_r", 3, 0, 2)]
BODIES = [("schuetze_koerper_w", 4, ("feminine_briefs", "feminine_top")), ("schuetze_koerper_m", 0, ("masculine_briefs",))]
BAND = [(3.0, 8.0, 1.0), (8.0, 18.0, 0.8)]
CLOTH_DARKER = 0.5
VISIBLE_DEPTH = 0.012
FACING_POWER = 2.0
CONFIDENT_WEIGHT = 0.25
CLIP_SD = 2.5
MUSCLE_TILT = 7.0
UV_SMOOTHING = 2.5
SLOPE_REACH = 10.0
GROOVE_SHARE = 0.35
SEAM_FADE = 8
SKIN_EDGE_SOFTNESS = 4.0
GARMENT_FADE = 0.02
LEFT_OUT_PARTS = [3, 6, 7]
POSE_DEFAULTS = {"--armwinkel": 43.0, "--beinwinkel": 2.9, "--armvor": 0.0, "--ellbogen": 0.0, "--neigung": 0.0, "--schulter": 0.0}


def view_pose(view_spec):
    pose = dict(POSE_DEFAULTS)
    args = shlex.split(view_spec.get("args", ""))
    for flag, value in zip(args, args[1:]):
        if flag in pose:
            pose[flag] = float(value)
    return ",".join(f"{pose[k]:g}" for k in POSE_DEFAULTS)


def load_posed(build, archetype, pose, workdir):
    path = os.path.join(workdir, "posed.obj")
    fit.run_charview(build, archetype, "--turnaround", pose, "--body-obj", path)
    vertices, uvs, faces = [], [], []
    for line in open(path):
        if line.startswith("v "):
            vertices.append([float(x) for x in line.split()[1:4]])
        elif line.startswith("vt "):
            uvs.append([float(x) for x in line.split()[1:3]])
        elif line.startswith("f "):
            faces.append([int(t.split("/")[0]) - 1 for t in line.split()[1:4]])
    return np.array(vertices), np.array(uvs), np.array(faces), np.loadtxt(path + ".parts")


def concept_frame(target, view_spec):
    rgb = cc.concept_crop(os.path.join(ROOT, "docs", "concept"), view_spec)
    mask = np.asarray(Image.open(os.path.join(ROOT, "docs", "concept", "masks", f"{target}_{view_spec['view']}.png")).convert("L")) > 127
    return cc.normalise(rgb, mask)


def shading_height(rgb, mask):
    lum = np.log(np.maximum(cc.srgb_to_lab(rgb)[..., 0], 1.0))
    skin_level = np.median(lum[mask])
    skin = mask & (lum > skin_level + np.log(CLOTH_DARKER))
    skin = ndimage.binary_erosion(skin, iterations=2)
    weight = skin.astype(float)

    def smooth(sigma):
        return ndimage.gaussian_filter(lum * weight, sigma) / np.maximum(ndimage.gaussian_filter(weight, sigma), 1e-6)

    shading = sum(k * (smooth(fine) - smooth(coarse)) for fine, coarse, k in BAND)
    shading[~skin] = 0.0
    shading /= max(shading[skin].std(), 1e-6)
    keep = np.exp(-1.0 / SLOPE_REACH)
    from_above = signal.lfilter([1.0], [1.0, -keep], shading, axis=0)
    from_below = signal.lfilter([1.0], [1.0, -keep], shading[::-1], axis=0)[::-1]
    rise = 0.5 * (from_above - from_below)
    rise -= ndimage.gaussian_filter(rise * weight, BAND[-1][1]) / np.maximum(ndimage.gaussian_filter(weight, BAND[-1][1]), 1e-6)
    rise[~skin] = 0.0
    height = rise / max(rise[skin].std(), 1e-6) + GROOVE_SHARE * shading
    height[~skin] = 0.0
    inner = np.clip(2 * ndimage.gaussian_filter(skin.astype(float), SKIN_EDGE_SOFTNESS) - 1, 0, 1) * skin
    return height / max(height[skin].std(), 1e-6), inner


def depth_buffer(rows, cols, depth, faces, shape):
    buffer = np.full(shape, -np.inf)
    for a, b, c in faces:
        r, q, d = rows[[a, b, c]], cols[[a, b, c]], depth[[a, b, c]]
        r0, r1 = max(int(np.floor(r.min())), 0), min(int(np.ceil(r.max())), shape[0] - 1)
        c0, c1 = max(int(np.floor(q.min())), 0), min(int(np.ceil(q.max())), shape[1] - 1)
        if r1 < r0 or c1 < c0:
            continue
        ys, xs = np.mgrid[r0:r1 + 1, c0:c1 + 1]
        den = (r[1] - r[2]) * (q[0] - q[2]) + (q[2] - q[1]) * (r[0] - r[2])
        if abs(den) < 1e-9:
            continue
        w0 = ((r[1] - r[2]) * (xs - q[2]) + (q[2] - q[1]) * (ys - r[2])) / den
        w1 = ((r[2] - r[0]) * (xs - q[2]) + (q[0] - q[2]) * (ys - r[2])) / den
        w2 = 1 - w0 - w1
        inside = (w0 >= -0.01) & (w1 >= -0.01) & (w2 >= -0.01)
        z = w0 * d[0] + w1 * d[1] + w2 * d[2]
        sub = buffer[r0:r1 + 1, c0:c1 + 1]
        np.maximum(sub, np.where(inside, z, -np.inf), out=sub)
    return buffer


def vertex_normals(vertices, faces):
    return fit.vertex_normals(vertices, faces)


def under_garment(vertices, patterns):
    marks = uw.landmarks(vertices)
    distance = np.min([getattr(uw, name)(vertices, marks) for name in patterns], axis=0)
    return 1 - np.clip(distance / GARMENT_FADE, 0, 1)


def bake_body(build, target, archetype, garments, spec, workdir):
    views = {v["view"]: v for v in spec["views"]}
    covered_by_garment = under_garment(load_posed(build, archetype, view_pose(views["front"]), workdir)[0], garments)
    accumulated = np.zeros((SIZE, SIZE))
    total = np.zeros((SIZE, SIZE))
    island = np.zeros((SIZE, SIZE), dtype=bool)
    left_out = np.zeros((SIZE, SIZE))
    for view, panel, view_axis, screen_index in VIEWS:
        pose = view_pose(views[view])
        masks, geometry = fit.render(build, archetype, pose, workdir)
        game_mask = masks[panel]
        vertices, uvs, faces, parts = load_posed(build, archetype, pose, workdir)
        normals = vertex_normals(vertices, faces)
        px_per_m = cc.NORMAL_HEIGHT / np.ptp(geometry[:, 1])
        top = geometry[:, 1].max()
        sign, origin = fit.screen_axis(game_mask, vertices, top, screen_index, px_per_m)
        camera = np.zeros(3)
        camera[view_axis] = sign if view_axis == 2 else -sign
        rows = (top - vertices[:, 1]) * px_per_m - 0.5
        cols = origin + px_per_m * sign * vertices[:, screen_index] - 0.5
        depth = vertices @ camera
        buffer = depth_buffer(rows, cols, depth, faces, game_mask.shape)
        concept_rgb, concept_mask = concept_frame(target, views[view])
        if view.startswith("seite") and ccm.facing_right(concept_mask) != ccm.facing_right(game_mask):
            concept_rgb, concept_mask = concept_rgb[:, ::-1], concept_mask[:, ::-1]
        shift = max(range(-ccm.ALIGN_REACH, ccm.ALIGN_REACH + 1), key=lambda s: ccm.iou(np.roll(concept_mask, s, 1), game_mask))
        height, skin = shading_height(np.roll(concept_rgb, shift, 1), np.roll(concept_mask, shift, 1))
        facing = np.clip(normals @ camera, 0, 1) ** FACING_POWER
        corner = np.stack([rows, cols, depth, facing, parts[:, LEFT_OUT_PARTS].sum(1) + covered_by_garment], 1)
        texel = np.zeros((SIZE, SIZE, 5))
        covered = np.zeros((SIZE, SIZE), dtype=bool)
        raster(uvs[faces], corner[faces], SIZE, texel, covered)
        island |= covered
        r, c = texel[..., 0], texel[..., 1]
        at = np.stack([r, c])
        seen = covered & (texel[..., 2] >= ndimage.map_coordinates(buffer, at, order=0, cval=-np.inf) - VISIBLE_DEPTH)
        on_skin = ndimage.map_coordinates(skin, at, order=1)
        weight = np.where(seen, texel[..., 3] * on_skin, 0.0)
        accumulated += weight * ndimage.map_coordinates(height, at, order=1)
        total += weight
        left_out = np.maximum(left_out, np.where(covered, texel[..., 4], 0.0))
        print(f"{target} {view}: {(weight > 0.05).sum()} Texel gesehen", flush=True)
    height = accumulated / np.maximum(total, 1e-6)
    height *= np.clip(total / CONFIDENT_WEIGHT, 0, 1) * (1 - np.clip(left_out, 0, 1))
    height[~island] = 0.0
    sd = max(height[island].std(), 1e-6)
    height = CLIP_SD * sd * np.tanh(height / (CLIP_SD * sd))
    grown_height, grown = dilate(height[..., None], island, 16)
    height = ndimage.gaussian_filter(grown_height[..., 0], UV_SMOOTHING) * grown
    fade, _ = dilate(border_fade(island, SEAM_FADE)[..., None], island, 16)
    height *= fade[..., 0] * grown
    du = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * 0.5
    drow = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * 0.5
    slope = np.hypot(du, drow)[island]
    k = np.tan(np.radians(MUSCLE_TILT)) / max(np.percentile(slope, 90), 1e-9)
    normal = np.stack([-du * k, drow * k, np.ones_like(du)], -1)
    normal /= np.linalg.norm(normal, axis=-1, keepdims=True)
    tilt = np.degrees(np.arccos(np.clip(normal[..., 2][island], -1, 1)))
    print(f"{target}: Neigung Mittel {tilt.mean():.1f} Grad, p99 {np.percentile(tilt, 99):.1f} Grad", flush=True)
    rgba = np.zeros((SIZE, SIZE, 4), dtype=np.uint8)
    rgba[..., :3] = np.round(np.clip(normal * 0.5 + 0.5, 0, 1) * 255)
    rgba[..., 3] = np.round(np.clip(height / (2 * CLIP_SD * sd) + 0.5, 0, 1) * 255)
    return rgba[::-1]


def main():
    build, out = sys.argv[1], sys.argv[2]
    spec = {t["name"]: t for t in json.load(open(os.path.join(ROOT, "docs", "concept", "targets.json")))["targets"]}
    with tempfile.TemporaryDirectory() as workdir:
        build = fit.private_build(build, workdir)
        layers = [bake_body(build, target, archetype, garments, spec[target], workdir) for target, archetype, garments in BODIES]
    with open(out, "wb") as f:
        f.write(b"MMRA" + struct.pack("<III", SIZE, SIZE, len(layers)))
        for layer in layers:
            f.write(layer.tobytes())
    if os.environ.get("MM_PREVIEW"):
        for i, layer in enumerate(layers):
            Image.fromarray(layer[::-1, :, 3]).save(os.path.join(os.environ["MM_PREVIEW"], f"muskel_hoehe{i}.png"))
            Image.fromarray(layer[::-1, :, :3]).save(os.path.join(os.environ["MM_PREVIEW"], f"muskel_normal{i}.png"))
    print(f"geschrieben: {out}")


if __name__ == "__main__":
    main()
