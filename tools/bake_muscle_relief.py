#!/usr/bin/env python3
"""Bakes the procedural muscle relief of the human body (assets/human/skin_muscle.dds).

    uv run -q --with numpy --with pillow --with scipy python -I tools/bake_muscle_relief.py build /tmp/muscle.rgba
    build/mm_texbake --rgba-normal /tmp/muscle.rgba --dds assets/human/skin_muscle.dds

Per body (female = archetype 4, male = archetype 0) mm_charview exports the bind-pose skin with its UVs, rig joints and
body part shares. tools/muscle_anatomy.py places the muscles (bellies and the grooves between them) relative to the
rig and the measured cross-sections, so they follow the body when its shape changes. Every texel of the UV layout gets
its bind-space position, normal and part shares; the height field (metres) is evaluated there in 3D, so both sides of a
UV seam agree. The female bust and the painted underwear (tools/bake_underwear.py) fade the relief out. Slopes are
metric: per texel the UV derivatives of height and position give the surface gradient, scaled the way DYNAMIC_FS's
derivative-based tangent frame reads it (`perturb`), so a millimetre of height tilts the same everywhere regardless of UV
stretch. Output: "MMRA" u32 width, height, layers (female, male), then RGBA8 rows per layer (rgb = normal * 0.5 + 0.5,
+x = +u, +y = +v; a = height, HEIGHT_RANGE either side of 0.5), row 0 = v 0. The game blends it in by muscle and weight
(appearance.cpp, muscleRelief). MM_PREVIEW=<dir> also writes the height and normal maps as PNG.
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
import body_segments
import fit_concept_body as fit
import muscle_anatomy as anatomy
from bake_human_skin import dilate, raster

SIZE = 1024
BODIES = [("w", 4, anatomy.FEMININE, ("feminine_briefs", "feminine_top")), ("m", 0, anatomy.MASCULINE, ("masculine_briefs",))]
GARMENT_FADE = 0.015
GARMENT_RELIEF = 0.3
BUST_REACH = (0.75, 1.15)
HEIGHT_RANGE = 0.012
GUTTER = 16
SAME_SURFACE_REACH = 0.012
MIN_AREA_STRETCH = 0.01


class Body:
    def __init__(self, path):
        self.vertices, self.uvs, self.faces = uw.load_obj(path)
        self.parts = np.loadtxt(path + ".parts")
        self.joints = {name: position for name, (_, position) in body_segments.load_rig(path + ".bones").items()}
        weld, inverse = fit.welded(self.vertices)
        welded_faces = inverse[self.faces]
        self.normals = fit.vertex_normals(self.vertices[weld], welded_faces)[inverse]


def load_bind(build, archetype, workdir):
    path = os.path.join(workdir, f"bind{archetype}.obj")
    fit.run_charview(build, archetype, "--body-obj", path)
    return Body(path)


def bust_fade(vertices, gender):
    if gender != anatomy.FEMININE:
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


def garment_fade(vertices, patterns):
    marks = uw.landmarks(vertices)
    distance = np.min([getattr(uw, name)(vertices, marks) for name in patterns], axis=0)
    covered = 1 - np.clip(distance / GARMENT_FADE, 0, 1)
    return 1 - (1 - GARMENT_RELIEF) * covered


def texel_attributes(body, gender, garments):
    regions = anatomy.build_regions(body.vertices, body.parts, body.joints)
    fade = bust_fade(body.vertices, gender) * garment_fade(body.vertices, garments)
    attributes = np.concatenate([body.vertices, body.normals, body.parts, fade[:, None]], 1)
    texel = np.zeros((SIZE, SIZE, attributes.shape[1]))
    island = np.zeros((SIZE, SIZE), dtype=bool)
    raster(body.uvs[body.faces], attributes[body.faces], SIZE, texel, island)
    return texel, island, regions


def texel_height(texel, island, regions, gender):
    points, parts, fade = texel[island][:, 0:3], texel[island][:, 6:14], texel[island][:, 14]
    height = np.zeros(island.shape)
    height[island] = anatomy.relief(points, parts, regions, anatomy.ANATOMY, gender) * fade
    return height


def neighbour_valid(positions, island, axis, step):
    neighbour = np.roll(positions, -step, axis)
    close = np.linalg.norm(neighbour - positions, axis=-1) < SAME_SURFACE_REACH
    return island & np.roll(island, -step, axis) & close


def difference(field, positions, island, axis):
    has_ahead = neighbour_valid(positions, island, axis, 1)
    has_behind = neighbour_valid(positions, island, axis, -1)
    forward = np.where(has_ahead[..., None], np.roll(field, -1, axis) - field, 0.0)
    backward = np.where(has_behind[..., None], field - np.roll(field, 1, axis), 0.0)
    count = has_ahead.astype(float) + has_behind.astype(float)
    return (forward + backward) / np.maximum(count, 1.0)[..., None], count > 0


def metric_slopes(height, positions, island):
    stacked = np.concatenate([height[..., None], positions], -1)
    per_u, defined_u = difference(stacked, positions, island, 1)
    per_v, defined_v = difference(stacked, positions, island, 0)
    per_u, per_v = per_u * SIZE, -per_v * SIZE
    height_u, height_v = per_u[..., 0], per_v[..., 0]
    position_u, position_v = per_u[..., 1:], per_v[..., 1:]
    guu = (position_u * position_u).sum(-1)
    guv = (position_u * position_v).sum(-1)
    gvv = (position_v * position_v).sum(-1)
    determinant = guu * gvv - guv * guv
    defined = defined_u & defined_v & (determinant > MIN_AREA_STRETCH * np.maximum(guu, gvv) ** 2)
    area = np.where(defined, determinant, 1.0)
    gradient_scale = np.sqrt(np.maximum(gvv, guu) / area)
    surface_slope = np.sqrt(np.maximum(gvv * height_u ** 2 - 2 * guv * height_u * height_v + guu * height_v ** 2, 0.0) / area)
    slope_u, slope_v = -height_u * gradient_scale, -height_v * gradient_scale
    return np.where(defined, slope_u, 0.0), np.where(defined, slope_v, 0.0), np.where(defined, surface_slope, 0.0), defined


def encode(height, slope_u, slope_v, defined):
    normal = np.stack([slope_u, slope_v, np.ones_like(slope_u)], -1)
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


def bake_body(build, name, archetype, gender, garments, workdir):
    body = load_bind(build, archetype, workdir)
    texel, island, regions = texel_attributes(body, gender, garments)
    height = texel_height(texel, island, regions, gender)
    slope_u, slope_v, surface_slope, defined = metric_slopes(height, texel[..., 0:3], island)
    tilt_report(name, surface_slope, defined)
    return encode(height, slope_u, slope_v, defined)[::-1]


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
    with tempfile.TemporaryDirectory() as workdir:
        build = fit.private_build(build, workdir)
        layers = [bake_body(build, name, archetype, gender, garments, workdir) for name, archetype, gender, garments in BODIES]
    write_layers(out, layers)
    if os.environ.get("MM_PREVIEW"):
        write_previews(os.environ["MM_PREVIEW"], layers)
    print(f"geschrieben: {out}")


if __name__ == "__main__":
    main()
