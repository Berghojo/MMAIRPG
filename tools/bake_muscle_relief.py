#!/usr/bin/env python3
"""Bakes the hand-laid muscle relief of the human body (assets/human/skin_muscle.dds).

    uv run -q --with numpy --with pillow --with scipy python -I tools/bake_muscle_relief.py build /tmp/muscle.rgba
    build/mm_texbake --rgba-normal /tmp/muscle.rgba --dds assets/human/skin_muscle.dds

Per body (female = archetype 4, male = archetype 0) mm_charview exports the bind-pose skin with its UVs.
The relief is the stroke asset assets/models/bodies/human_muscles.json (muscle bellies, grooves and ridges laid on the
bind-pose skin by tools/blender/bodies/muscles.py; MM_MUSCLE_STROKES overrides the path). Every texel of the UV layout
gets its bind-space position and normal; the height field (metres) is evaluated there in 3D, so both sides of a UV seam
agree. The female bust and the painted underwear (tools/bake_underwear.py) fade the relief out. Slopes are
metric: per texel a central difference of the 3D height along the axes of the orthonormal frame derived from the
smooth bind normal alone (`surface_frame`, the same math as engine/render/surface_frame.hpp), so the tilt has no UV
derivatives, is continuous across triangle edges and agrees on both sides of a UV seam. Output: "MMRA" u32 width, height,
layers (female, male), then RGBA8 rows per layer (rgb = normal * 0.5 + 0.5, +x = frame tangent, +y = frame bitangent;
a = height, HEIGHT_RANGE either side of 0.5), row 0 = v 0. The game blends it in by muscle and weight (appearance.cpp,
muscleRelief). MM_PREVIEW=<dir> also writes the height and normal maps as PNG.
"""
import os
import struct
import sys
import tempfile

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import bake_underwear as uw
import fit_concept_body as fit
from bake_human_skin import dilate, raster

sys.path.insert(0, os.path.join(ROOT, "tools", "blender"))
import mm_relief

SIZE = 1024
FEMININE, MASCULINE = "female", "male"
BODIES = [("w", 4, FEMININE, ("feminine_briefs", "feminine_top")), ("m", 0, MASCULINE, ("masculine_briefs",))]
STROKES = os.path.join(ROOT, "assets", "models", "bodies", "human_muscles.json")
GARMENT_FADE = 0.015
GARMENT_RELIEF = 0.3
BUST_REACH = (0.75, 1.15)
HEIGHT_RANGE = 0.012
GUTTER = 16
SURFACE_FRAME_POLE_GUARD = 1e-4
SLOPE_STEP = 0.002


class Body:
    def __init__(self, path):
        self.vertices, self.uvs, self.faces = uw.load_obj(path)
        weld, inverse = fit.welded(self.vertices)
        welded_faces = inverse[self.faces]
        self.arm = uw.upper_arm(path)
        self.normals = fit.vertex_normals(self.vertices[weld], welded_faces)[inverse]


def load_bind(build, archetype, workdir):
    path = os.path.join(workdir, f"bind{archetype}.obj")
    fit.run_charview(build, archetype, "--body-obj", path)
    return Body(path)


def bust_fade(vertices, gender):
    if gender != FEMININE:
        return np.ones(len(vertices))
    _, _, tip = uw.landmarks(vertices)
    fade = np.ones(len(vertices))
    for side in (1.0, -1.0):
        apex = tip * np.array([side, 1.0, 1.0])
        reach = abs(apex[0])
        distance = np.linalg.norm(vertices - apex, axis=1) / reach
        low, high = BUST_REACH
        t = np.clip((distance - low) / (high - low), 0, 1)
        fade = np.minimum(fade, t * t * (3 - 2 * t))
    return fade


def garment_fade(vertices, patterns, arm):
    marks = uw.landmarks(vertices)
    shapes = {**{name: getattr(uw, name) for name in patterns}, "feminine_top": lambda p, m: uw.feminine_top(p, m, arm)}
    distance = np.min([shapes[name](vertices, marks) for name in patterns], axis=0)
    covered = 1 - np.clip(distance / GARMENT_FADE, 0, 1)
    return 1 - (1 - GARMENT_RELIEF) * covered


def texel_attributes(body, gender, garments):
    fade = bust_fade(body.vertices, gender) * garment_fade(body.vertices, garments, body.arm)
    attributes = np.concatenate([body.vertices, body.normals, fade[:, None]], 1)
    texel = np.zeros((SIZE, SIZE, attributes.shape[1]))
    island = np.zeros((SIZE, SIZE), dtype=bool)
    raster(body.uvs[body.faces], attributes[body.faces], SIZE, texel, island)
    return texel, island


def unit_normals(normals):
    return normals / np.maximum(np.linalg.norm(normals, axis=-1, keepdims=True), 1e-12)


def texel_height(texel, island, strokes):
    points, normals, fade = texel[island][:, 0:3], unit_normals(texel[island][:, 3:6]), texel[island][:, 6]
    height = np.zeros(island.shape)
    height[island] = mm_relief.relief_height(strokes, points, normals) * fade
    return height


def surface_frame(normals):
    x, y, z = normals[..., 0], normals[..., 1], normals[..., 2]
    a = 1.0 / np.maximum(1.0 - y, SURFACE_FRAME_POLE_GUARD)
    b = -x * z * a
    tangent = np.stack([b, z, 1.0 - z * z * a], -1)
    bitangent = np.stack([1.0 - x * x * a, x, b], -1)
    return tangent, bitangent


def slope_along(points, normals, direction, fade, strokes):
    ahead = mm_relief.relief_height(strokes, points + SLOPE_STEP * direction, normals)
    behind = mm_relief.relief_height(strokes, points - SLOPE_STEP * direction, normals)
    return -(ahead - behind) * fade / (2 * SLOPE_STEP)


def surface_slopes(texel, island, strokes):
    points, normals, fade = texel[island][:, 0:3], unit_normals(texel[island][:, 3:6]), texel[island][:, 6]
    tangent, bitangent = surface_frame(normals)
    slope_t = slope_along(points, normals, tangent, fade, strokes)
    slope_b = slope_along(points, normals, bitangent, fade, strokes)
    slopes = np.zeros(island.shape + (3,))
    slopes[island] = np.stack([slope_t, slope_b, np.hypot(slope_t, slope_b)], -1)
    return slopes


def encode(height, slope_t, slope_b, defined):
    normal = np.stack([slope_t, slope_b, np.ones_like(slope_t)], -1)
    normal /= np.linalg.norm(normal, axis=-1, keepdims=True)
    rgba = np.zeros(defined.shape + (4,))
    rgba[..., :3] = normal * 0.5 + 0.5
    rgba[..., 3] = np.clip(height / (2 * HEIGHT_RANGE) + 0.5, 0, 1)
    rgba[~defined] = (0.5, 0.5, 1.0, 0.5)
    grown, reached = dilate(rgba, defined, GUTTER)
    grown[~reached] = (0.5, 0.5, 1.0, 0.5)
    return np.round(grown * 255).astype(np.uint8)


def tilt_report(name, surface_slope, defined):
    tilt = np.degrees(np.arctan(surface_slope[defined]))
    relief = tilt[tilt > 0.5]
    print(f"{name}: Neigung Mittel {tilt.mean():.1f} Grad, im Relief Mittel {relief.mean():.1f} p90 {np.percentile(relief, 90):.1f} "
          f"p99 {np.percentile(tilt, 99):.1f} max {tilt.max():.1f} Grad", flush=True)


def bake_body(build, name, archetype, gender, garments, strokes, workdir):
    body = load_bind(build, archetype, workdir)
    texel, island = texel_attributes(body, gender, garments)
    height = texel_height(texel, island, strokes[gender])
    slopes = surface_slopes(texel, island, strokes[gender])
    tilt_report(name, slopes[..., 2], island)
    return encode(height, slopes[..., 0], slopes[..., 1], island)[::-1]


def write_layers(out, layers):
    with open(out, "wb") as f:
        f.write(b"MMRA" + struct.pack("<III", SIZE, SIZE, len(layers)))
        for layer in layers:
            f.write(layer.tobytes())


def write_previews(directory, layers):
    for i, layer in enumerate(layers):
        Image.fromarray(layer[::-1, :, 3]).save(os.path.join(directory, f"muskel_hoehe{i}.png"))
        Image.fromarray(layer[::-1, :, :3]).save(os.path.join(directory, f"muskel_normal{i}.png"))


def main():
    build, out = sys.argv[1], sys.argv[2]
    strokes = mm_relief.read_strokes(os.environ.get("MM_MUSCLE_STROKES", STROKES))
    with tempfile.TemporaryDirectory() as workdir:
        build = fit.private_build(build, workdir)
        layers = [bake_body(build, name, archetype, gender, garments, strokes, workdir)
                  for name, archetype, gender, garments in BODIES]
    write_layers(out, layers)
    if os.environ.get("MM_PREVIEW"):
        write_previews(os.environ["MM_PREVIEW"], layers)
    print(f"geschrieben: {out}")


if __name__ == "__main__":
    main()
