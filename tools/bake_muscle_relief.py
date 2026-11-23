#!/usr/bin/env python3
"""Bakes the procedural muscle relief of the human body (assets/human/skin_muscle.dds).

    uv run -q --with numpy --with pillow --with scipy python -I tools/bake_muscle_relief.py build /tmp/muscle.rgba
    build/mm_texbake --rgba-normal /tmp/muscle.rgba --dds assets/human/skin_muscle.dds

Per body (female = archetype 4, male = archetype 0) mm_charview exports the bind-pose skin with its UVs, rig joints and
body part shares. tools/muscle_anatomy.py places the muscles (bellies and the grooves between them) relative to the
rig and the measured cross-sections, so they follow the body when its shape changes. Every texel of the UV layout gets
its bind-space position, normal and part shares; the height field (metres) is evaluated there in 3D, so both sides of a
UV seam agree. The female bust and the painted underwear (tools/bake_underwear.py) fade the relief out. Slopes are
metric: per texel the UV derivatives of height and position give the 3D surface gradient, stored in the orthonormal
frame derived from the smooth bind normal alone (`surface_frame`, the same math as engine/render/surface_frame.hpp),
so the tilt has no UV derivatives and is continuous across triangle edges. Texels at a UV seam take a central
difference of the 3D height in that frame, so both sides of the seam agree. Output: "MMRA" u32 width, height,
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
SURFACE_FRAME_POLE_GUARD = 1e-4
SEAM_SLOPE_STEP = 0.002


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
    return (forward + backward) / np.maximum(count, 1.0)[..., None], count


def surface_frame(normals):
    x, y, z = normals[..., 0], normals[..., 1], normals[..., 2]
    a = 1.0 / np.maximum(1.0 - y, SURFACE_FRAME_POLE_GUARD)
    b = -x * z * a
    tangent = np.stack([b, z, 1.0 - z * z * a], -1)
    bitangent = np.stack([1.0 - x * x * a, x, b], -1)
    return tangent, bitangent


def metric_slopes(height, positions, normals, island):
    stacked = np.concatenate([height[..., None], positions], -1)
    per_u, neighbours_u = difference(stacked, positions, island, 1)
    per_v, neighbours_v = difference(stacked, positions, island, 0)
    per_u, per_v = per_u * SIZE, -per_v * SIZE
    height_u, height_v = per_u[..., 0], per_v[..., 0]
    position_u, position_v = per_u[..., 1:], per_v[..., 1:]
    guu = (position_u * position_u).sum(-1)
    guv = (position_u * position_v).sum(-1)
    gvv = (position_v * position_v).sum(-1)
    determinant = guu * gvv - guv * guv
    defined = (neighbours_u > 0) & (neighbours_v > 0) & (determinant > MIN_AREA_STRETCH * np.maximum(guu, gvv) ** 2)
    two_sided = (neighbours_u == 2) & (neighbours_v == 2)
    area = np.where(defined, determinant, 1.0)
    along_u = (gvv * height_u - guv * height_v) / area
    along_v = (guu * height_v - guv * height_u) / area
    gradient = along_u[..., None] * position_u + along_v[..., None] * position_v
    unit_normals = normals / np.maximum(np.linalg.norm(normals, axis=-1, keepdims=True), 1e-12)
    tangent, bitangent = surface_frame(unit_normals)
    slope_t = -(gradient * tangent).sum(-1)
    slope_b = -(gradient * bitangent).sum(-1)
    surface_slope = np.linalg.norm(gradient, axis=-1)
    slopes = np.stack([slope_t, slope_b, surface_slope], -1)
    return np.where(defined[..., None], slopes, 0.0), defined, two_sided


def slope_along(points, direction, parts, fade, regions, gender):
    ahead = anatomy.relief(points + SEAM_SLOPE_STEP * direction, parts, regions, anatomy.ANATOMY, gender)
    behind = anatomy.relief(points - SEAM_SLOPE_STEP * direction, parts, regions, anatomy.ANATOMY, gender)
    return -(ahead - behind) * fade / (2 * SEAM_SLOPE_STEP)


def refine_seam_slopes(slopes, defined, two_sided, texel, island, regions, gender):
    seam = island & ~two_sided
    points, normals, parts, fade = texel[seam][:, 0:3], texel[seam][:, 3:6], texel[seam][:, 6:14], texel[seam][:, 14]
    normals = normals / np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-12)
    tangent, bitangent = surface_frame(normals)
    slope_t = slope_along(points, tangent, parts, fade, regions, gender)
    slope_b = slope_along(points, bitangent, parts, fade, regions, gender)
    slopes[seam] = np.stack([slope_t, slope_b, np.hypot(slope_t, slope_b)], -1)
    return slopes, defined | seam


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


def bake_body(build, name, archetype, gender, garments, workdir):
    body = load_bind(build, archetype, workdir)
    texel, island, regions = texel_attributes(body, gender, garments)
    height = texel_height(texel, island, regions, gender)
    slopes, defined, two_sided = metric_slopes(height, texel[..., 0:3], texel[..., 3:6], island)
    slopes, defined = refine_seam_slopes(slopes, defined, two_sided, texel, island, regions, gender)
    tilt_report(name, slopes[..., 2], defined)
    return encode(height, slopes[..., 0], slopes[..., 1], defined)[::-1]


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
