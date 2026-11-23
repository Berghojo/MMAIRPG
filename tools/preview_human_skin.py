#!/usr/bin/env python3
"""CPU preview of the skin material next to the Schuetze concept sheet (no game client needed).

    uv run -q --with numpy --with pillow --with scipy python -I tools/preview_human_skin.py build-check build/skin_source.dds assets/human/skin.dds build/skin-report/preview

Shades both bodies in the studio light with a port of shadeSkin, before (source texture, old tone and material) and
after (regraded texture, new tone and material), through the game's tonemap. Writes haut_<w|m>_<view>.png
(concept, before, after) and prints skin hue, chroma and lightness contrast per spatial band. Cast shadows, pore relief
and bloom are not modelled, so the numbers compare the material, they do not replace a GL render.
"""
import io
import json
import os
import struct
import sys
import tempfile
from dataclasses import dataclass

import numpy as np
from PIL import Image
from scipy import ndimage

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import concept_compare as compare  # noqa: E402
import fit_concept_body as fit  # noqa: E402
import preview_muscle_relief as muscle_preview  # noqa: E402
import regrade_human_skin as regrade  # noqa: E402

BODIES = (("w", "schuetze_koerper_w", 4, 0), ("m", "schuetze_koerper_m", 0, 1))
VIEWS = ("front", "ruecken")
HEIGHT_PX = 900
DDS_HEADER_BYTES = 148
BC5_BLOCK_BYTES = 16
MUSCLE_SIZE = 1024
UNDERWEAR_SIZE = 2048
UNDERWEAR_EDGE = 0.5
UNDERWEAR_COLOUR = np.array([0.012, 0.012, 0.013])
BACKGROUND_COLOUR = np.array([0.021, 0.023, 0.027])

SKIN_TONE_BEFORE = np.array([0.86, 0.67, 0.55])
SKIN_TONE_AFTER = np.array([0.863, 0.665, 0.595])

STUDIO_EXPOSURE = 0.25
STUDIO_KEY = (0.7, 0.5, 0.8)
STUDIO_SKY = 1.15
SUN_INTENSITY = 20.0
PLANET_RADIUS = 6360e3
ATMOSPHERE_RADIUS = 6460e3
RAYLEIGH_HEIGHT = 7994.0
MIE_HEIGHT = 1200.0
RAYLEIGH = np.array([5.8e-6, 13.5e-6, 33.1e-6])
MIE = 21e-6
SUN_SAMPLES = 32
SKIN_F0 = 0.028
SCATTER_WRAP = np.array([0.14, 0.05, 0.03])
BACK_LOBE_TINT = np.array([1.0, 0.6, 0.45])
TRANSLUCENCY = 0.25

ACES_IN = np.array([[0.59719, 0.35458, 0.04823], [0.07600, 0.90834, 0.01566], [0.02840, 0.13383, 0.83777]])
ACES_OUT = np.array([[1.60475, -0.53108, -0.07367], [-0.10208, 1.10813, -0.00605], [-0.00327, -0.07276, 1.07602]])
LUMA = np.array([0.2126, 0.7152, 0.0722])

FORM_BANDS = (("fein", 1.5), ("form", 6.0), ("masse", 18.0))


@dataclass(frozen=True)
class SkinMaterial:
    scatter_share: float
    back_scatter: float
    sharp_share: float
    sharp_roughness: float
    broad_roughness: float
    relief_shade_power: float
    relief_shade_tint: tuple


MATERIAL_BEFORE = SkinMaterial(0.4, 0.25, 0.3, 0.6, 1.35, 0.0, (1.0, 1.0, 1.0))
MATERIAL_AFTER = SkinMaterial(0.3, 0.12, 0.2, 0.75, 1.4, 6.0, (0.7, 0.6, 0.56))


def sun_radiance(direction):
    start_height = PLANET_RADIUS + 200.0
    b = start_height * direction[1]
    length = -b + np.sqrt(b * b - (start_height ** 2 - ATMOSPHERE_RADIUS ** 2))
    distance = length * (np.arange(SUN_SAMPLES) + 0.5) / SUN_SAMPLES
    points = np.array([0.0, start_height, 0.0]) + distance[:, None] * direction
    altitude = np.linalg.norm(points, axis=1) - PLANET_RADIUS
    rayleigh_depth = np.exp(-altitude / RAYLEIGH_HEIGHT).sum() * length / SUN_SAMPLES
    mie_depth = np.exp(-altitude / MIE_HEIGHT).sum() * length / SUN_SAMPLES
    return np.exp(-(RAYLEIGH * rayleigh_depth + MIE * 1.1 * mie_depth)) * SUN_INTENSITY


def tonemap(hdr):
    mapped = hdr @ ACES_IN.T
    curve = (mapped * (mapped + 0.0245786) - 0.000090537) / (mapped * (0.983729 * mapped + 0.4329510) + 0.238081)
    colour = np.clip(curve @ ACES_OUT.T, 0, 1)
    luma = (colour @ LUMA)[..., None]
    colour = luma + (colour - luma) * 1.08
    t = np.clip(((colour @ LUMA) - 0.2) / 0.6, 0, 1)
    t = (t * t * (3 - 2 * t))[..., None]
    colour = colour * (np.array([0.97, 0.99, 1.04]) * (1 - t) + np.array([1.03, 1.0, 0.96]) * t)
    return np.clip(colour, 0, 1)


def to_display(linear):
    return np.where(linear <= 0.0031308, linear * 12.92, 1.055 * np.maximum(linear, 1e-8) ** (1 / 2.4) - 0.055)


def bc5_layer(path, size, layer):
    data = open(path, "rb").read()
    mips = struct.unpack_from("<I", data, regrade.DDS_MIP_COUNT_OFFSET)[0]
    layer_bytes = sum(max(1, ((size >> mip) + 3) >> 2) ** 2 * BC5_BLOCK_BYTES for mip in range(mips))
    header = bytearray(data[:DDS_HEADER_BYTES])
    struct.pack_into("<I", header, regrade.DDS_MIP_COUNT_OFFSET, 1)
    struct.pack_into("<I", header, regrade.DDS_ARRAY_SIZE_OFFSET, 1)
    start = DDS_HEADER_BYTES + layer * layer_bytes
    with Image.open(io.BytesIO(bytes(header) + data[start:start + size * size])) as image:
        return np.asarray(image.convert("RGB"))


def sample_rgb(texture, uv):
    size = texture.shape[0]
    rows, cols = uv[:, 1] * size - 0.5, uv[:, 0] * size - 0.5
    return np.stack([ndimage.map_coordinates(texture[..., k].astype(np.float64), [rows, cols], order=1, mode="nearest")
                     for k in range(3)], -1)


@dataclass
class ViewGeometry:
    hit: np.ndarray
    normal: np.ndarray
    smooth_normal: np.ndarray
    uv: np.ndarray
    right: np.ndarray
    toward_viewer: np.ndarray


def view_geometry(mesh, yaw, muscle):
    vertices, uvs, faces, normals = mesh[:4]
    right, toward_viewer = muscle_preview.view_basis(yaw)
    frame = muscle_preview.full_frame(mesh, yaw)
    scale, width = muscle_preview.frame_size(frame, HEIGHT_PX)
    screen = np.stack([(vertices @ right - frame[0]) * scale, (frame[3] - vertices[:, 1]) * scale], 1)
    face_id, weights = muscle_preview.rasterise(screen, vertices @ toward_viewer, faces, (HEIGHT_PX, width))
    hit = face_id >= 0
    hit_faces = faces[face_id[hit]]
    w = weights[hit]
    normal = muscle_preview.interpolated(normals, hit_faces, w)
    normal /= np.linalg.norm(normal, axis=1, keepdims=True)
    uv = muscle_preview.interpolated(uvs, hit_faces, w)
    relief_normal = muscle_preview.perturbed(normal, uv, hit_faces, w, mesh, muscle, 1.0)
    return ViewGeometry(hit, relief_normal, normal, uv, right, toward_viewer)


def ggx(n_dot_h, n_dot_v, n_dot_l, alpha):
    a2 = alpha * alpha
    distribution = a2 / (np.pi * (n_dot_h * n_dot_h * (a2 - 1) + 1) ** 2)
    visibility = 0.5 / (n_dot_l * np.sqrt(n_dot_v ** 2 * (1 - a2) + a2) + n_dot_v * np.sqrt(n_dot_l ** 2 * (1 - a2) + a2) + 1e-5)
    return distribution * visibility


def shade(view, albedo, material):
    left = np.cross(view.toward_viewer, np.array([0.0, 1.0, 0.0]))
    key = view.toward_viewer * STUDIO_KEY[0] + left * STUDIO_KEY[1] + np.array([0.0, STUDIO_KEY[2], 0.0])
    key /= np.linalg.norm(key)
    sun = sun_radiance(key)
    facing = np.clip((view.normal * view.smooth_normal).sum(1), 0, 1)
    relief_shade = (1 - facing ** material.relief_shade_power)[:, None]
    surface = albedo * (1 + (np.array(material.relief_shade_tint) - 1) * relief_shade)
    n_dot_l = view.normal @ key
    n_dot_v = np.maximum(view.normal @ view.toward_viewer, 1e-4)
    wrapped = np.clip((n_dot_l[:, None] + SCATTER_WRAP) / (1 + SCATTER_WRAP), 0, 1)
    lambert = np.maximum(n_dot_l, 0)[:, None]
    direct = surface / np.pi * (lambert * (1 - material.scatter_share) + wrapped * material.scatter_share) * sun
    halfway = view.toward_viewer + key
    halfway /= np.linalg.norm(halfway)
    n_dot_h = np.maximum(view.normal @ halfway, 0)
    v_dot_h = max(float(view.toward_viewer @ halfway), 0.0)
    lit = np.maximum(n_dot_l, 1e-4)
    roughness = 0.5
    sharp = np.clip(roughness * material.sharp_roughness, 0.12, 1.0) ** 2
    broad = np.clip(roughness * material.broad_roughness, 0.3, 1.0) ** 2
    lobes = material.sharp_share * ggx(n_dot_h, n_dot_v, lit, sharp) + (1 - material.sharp_share) * ggx(n_dot_h, n_dot_v, lit, broad)
    fresnel = SKIN_F0 + (1 - SKIN_F0) * (1 - v_dot_h) ** 5
    direct = direct + (lobes * fresnel * lit * (n_dot_l > 0))[:, None] * sun
    behind = np.clip(-n_dot_l, 0, 1) * material.back_scatter * TRANSLUCENCY
    direct = direct + surface * BACK_LOBE_TINT * sun * behind[:, None] / np.pi
    ambient = surface * STUDIO_SKY
    return direct + ambient


def render(view, tone, detail, underwear, material):
    albedo = compare_linear(tone)[None] * compare_linear(sample_rgb(detail, view.uv) / 255.0) * 2.0
    colour = shade(view, albedo, material)
    covered = sample_rgb(underwear, view.uv)[:, 0] / 255.0 > UNDERWEAR_EDGE
    colour[covered] = UNDERWEAR_COLOUR
    image = np.tile(BACKGROUND_COLOUR, view.hit.shape + (1,))
    image[view.hit] = colour * STUDIO_EXPOSURE
    display = to_display(tonemap(image))
    return display, view.hit & ~unflatten(covered, view.hit)


def compare_linear(srgb):
    return np.where(srgb <= 0.04045, srgb / 12.92, ((srgb + 0.055) / 1.055) ** 2.4)


def unflatten(values, hit):
    image = np.zeros(hit.shape, dtype=values.dtype)
    image[hit] = values
    return image


def skin_statistics(display, mask):
    lab = compare.srgb_to_lab(display)
    core = ndimage.binary_erosion(mask, iterations=3)
    lightness = np.where(core, lab[..., 0], 0.0)
    previous = lab[..., 0]
    bands = {}
    for name, sigma in FORM_BANDS:
        smooth = ndimage.gaussian_filter(lightness, sigma) / np.maximum(ndimage.gaussian_filter(core.astype(np.float64), sigma), 1e-3)
        bands[name] = float((previous - smooth)[core].std())
        previous = smooth
    a, b = np.median(lab[core, 1]), np.median(lab[core, 2])
    return {"L": float(lab[core, 0].mean()), "sd": float(lab[core, 0].std()), "hue": float(np.degrees(np.arctan2(b, a))),
            "chroma": float(np.hypot(a, b)), "p99": float(np.percentile(lab[core, 0], 99)), **bands}


def format_statistics(stats):
    return " ".join(f"{key} {value:.2f}" for key, value in stats.items())


def preview_body(build, source, regraded, out_dir, name, target, archetype, layer, workdir):
    views = {v["view"]: v for v in target["views"]}
    bind_normals = muscle_preview.load_bind_normals(build, archetype, workdir)
    muscle = bc5_layer(os.path.join(ROOT, "assets", "human", "skin_muscle.dds"), MUSCLE_SIZE, layer)
    underwear = bc5_layer(os.path.join(ROOT, "assets", "human", "skin_underwear.dds"), UNDERWEAR_SIZE, layer)
    detail_before = regrade.decode_top_mip(*source, layer)[::-1]
    detail_after = regrade.decode_top_mip(*regraded, layer)[::-1]
    totals = {"vorher": [], "nachher": []}
    for view_name in VIEWS:
        mesh = muscle_preview.load_posed(build, archetype, muscle_preview.view_pose(views[view_name]), bind_normals, workdir)
        yaw = muscle_preview.YAWS[view_name]
        geometry = view_geometry(mesh, yaw, muscle[..., :2])
        before, skin = render(geometry, SKIN_TONE_BEFORE, detail_before, underwear, MATERIAL_BEFORE)
        after, _ = render(geometry, SKIN_TONE_AFTER, detail_after, underwear, MATERIAL_AFTER)
        totals["vorher"].append(skin_statistics(before, skin))
        totals["nachher"].append(skin_statistics(after, skin))
        concept = muscle_preview.concept_panel(target["name"], views[view_name], mesh, yaw, muscle_preview.full_frame(mesh, yaw), HEIGHT_PX)
        panels = [concept, np.uint8(before * 255), np.uint8(after * 255)]
        Image.fromarray(muscle_preview.side_by_side(panels)).save(os.path.join(out_dir, f"haut_{name}_{view_name}.png"))
    for label, stats in totals.items():
        mean = {key: float(np.mean([s[key] for s in stats])) for key in stats[0]}
        print(f"{name} {label}: {format_statistics(mean)}", flush=True)


def main():
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    build, source_path, regraded_path, out_dir = sys.argv[1:5]
    os.makedirs(out_dir, exist_ok=True)
    targets = {t["name"]: t for t in json.load(open(os.path.join(ROOT, "docs", "concept", "targets.json")))["targets"]}
    source, regraded = regrade.read_dds(source_path), regrade.read_dds(regraded_path)
    with tempfile.TemporaryDirectory() as workdir:
        build = fit.private_build(build, workdir)
        for name, target, archetype, layer in BODIES:
            preview_body(build, source, regraded, out_dir, name, targets[target], archetype, layer, workdir)


if __name__ == "__main__":
    main()
