#!/usr/bin/env python3
"""Evens out the photo-sourced colour of assets/human/skin.dds without the original photos.

    git show d5b6c1d:assets/human/skin.dds > build/skin_source.dds
    uv run -q --with numpy --with pillow --with scipy python -I tools/regrade_human_skin.py build-check build/skin_source.dds assets/human/skin.dds [preview dir]

Per body layer the colour is split into log luminance and log chromaticity, and each into fine, middle and large
bands per UV island. Large colour patches are removed, a little flush stays at the knees, hands, feet and in the face,
and the fine band (pores, creases) stays. Texels without fine detail (the blended nipple and groin discs, the stretched
sternum patch of the male photo) get the fine band of clean skin. Mouth and eye-socket islands, the alpha channel
(eyebrows) and the whole last layer (lashes, lip mask, fallback underwear masks; spliced byte for byte) are preserved.
"""
import io
import os
import struct
import subprocess
import sys
import tempfile
from dataclasses import dataclass

import numpy as np
from PIL import Image
from scipy import ndimage

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bake_human_skin as skin_bake  # noqa: E402
import bake_underwear as underwear_bake  # noqa: E402

DDS_HEADER_BYTES = 148
DDS_MIP_COUNT_OFFSET = 28
DDS_ARRAY_SIZE_OFFSET = 140
BC7_BLOCK_BYTES = 16
SIZE = 1024
MIPS = 11
LAYER_COUNT = 3
GUTTER_TEXELS = 8

BODIES = (("w", 4), ("m", 0))
LUMA_WEIGHTS = np.array([0.2126, 0.7152, 0.0722])
DETAIL_ENCODING_SCALE = 2.0
MINIMUM_DETAIL = 1e-3

FINE_SIGMA = 3.0
MIDDLE_SIGMA = 14.0
LARGE_SIGMA = 48.0
BLOTCH_SIGMA = 24.0
ENERGY_SIGMA = 6.0

TORSO_AND_LIMBS_MIN_TEXELS = 200000
HEAD_MIN_TEXELS = 100000
INNER_ISLAND_MAX_TEXELS = 17000
INNER_ISLAND_MIN_HEIGHT = 0.86
BORDER_TEXELS = 10

NECK_START = 0.84
NECK_END = 0.89
KNEE_HEIGHT = 0.285
KNEE_HALF_HEIGHT = 0.05
HAND_REACH = 0.72
HAND_REACH_END = 0.8
FOOT_HEIGHT = 0.05
FOOT_HEIGHT_END = 0.08

FLAT_ENERGY_LIMIT = 0.72
FLAT_MIN_RADIUS = 7
FLAT_FEATHER_SIGMA = 3.0
DONOR_ENERGY_RANGE = (0.75, 1.5)
DONOR_FEATURE_MARGIN = 4
DONOR_OFFSETS = ((0, 96), (0, -96), (72, 64), (-72, -64), (120, 0), (-120, 0), (48, 140), (-48, -140))
LIP_MASK_THRESHOLD = 0.08
LIP_MASK_GROWTH = 3
LIP_FEATHER_SIGMA = 1.5
ALREADY_EVEN_BLOTCH = 0.012


@dataclass(frozen=True)
class BandGains:
    large: float
    middle: float
    fine: float


BODY_CHROMA = BandGains(large=0.10, middle=0.40, fine=1.0)
FLUSH_CHROMA = BandGains(large=0.28, middle=0.60, fine=1.0)
FACE_CHROMA = BandGains(large=0.35, middle=0.85, fine=1.0)
BODY_LUMA = BandGains(large=0.40, middle=1.0, fine=1.12)
FACE_LUMA = BandGains(large=0.60, middle=1.0, fine=1.0)


def smoothstep(low, high, value):
    t = np.clip((value - low) / (high - low), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def read_dds(path):
    data = open(path, "rb").read()
    layer_bytes = sum(max(1, ((SIZE >> mip) + 3) >> 2) ** 2 * BC7_BLOCK_BYTES for mip in range(MIPS))
    if len(data) != DDS_HEADER_BYTES + LAYER_COUNT * layer_bytes:
        sys.exit(f"Fehler: {path} hat nicht das Format von skin.dds")
    return data, layer_bytes


def decode_top_mip(data, layer_bytes, layer):
    header = bytearray(data[:DDS_HEADER_BYTES])
    struct.pack_into("<I", header, DDS_MIP_COUNT_OFFSET, 1)
    struct.pack_into("<I", header, DDS_ARRAY_SIZE_OFFSET, 1)
    start = DDS_HEADER_BYTES + layer * layer_bytes
    with Image.open(io.BytesIO(bytes(header) + data[start:start + SIZE * SIZE])) as image:
        return np.asarray(image.convert("RGBA"))[::-1].copy()


def island_blur(field, labels, boxes, sigma):
    blurred = field.copy()
    margin = int(3 * sigma) + 1
    for index, box in enumerate(boxes, start=1):
        rows = slice(max(box[0].start - margin, 0), min(box[0].stop + margin, SIZE))
        cols = slice(max(box[1].start - margin, 0), min(box[1].stop + margin, SIZE))
        inside = labels[rows, cols] == index
        weight = np.maximum(ndimage.gaussian_filter(inside.astype(np.float32), sigma), 1e-3)
        crop = field[rows, cols]
        if crop.ndim == 3:
            smooth = ndimage.gaussian_filter(crop * inside[..., None], (sigma, sigma, 0)) / weight[..., None]
        else:
            smooth = ndimage.gaussian_filter(crop * inside, sigma) / weight
        blurred[rows, cols][inside] = smooth[inside]
    return blurred


@dataclass
class BodyRegions:
    island: np.ndarray
    labels: np.ndarray
    boxes: list
    torso: np.ndarray
    preserved: np.ndarray
    face: np.ndarray
    flush: np.ndarray
    knees: np.ndarray


def body_regions(position, island, lip_mask):
    labels, count = ndimage.label(island)
    boxes = ndimage.find_objects(labels)
    texels = ndimage.sum_labels(island, labels, range(1, count + 1))
    height = position[island, 1].max()
    reach = np.abs(position[island, 0]).max()
    relative_height = position[..., 1] / height
    untouched = np.zeros(island.shape, dtype=bool)
    torso = np.zeros(island.shape, dtype=bool)
    for index, area in enumerate(texels, start=1):
        member = labels == index
        if area >= TORSO_AND_LIMBS_MIN_TEXELS:
            torso |= member
        elif area <= INNER_ISLAND_MAX_TEXELS and relative_height[member].min() > INNER_ISLAND_MIN_HEIGHT:
            untouched |= member
    lips = ndimage.binary_dilation(lip_mask > LIP_MASK_THRESHOLD, iterations=LIP_MASK_GROWTH) & island
    face = smoothstep(NECK_START, NECK_END, relative_height) * island
    knees = np.exp(-0.5 * ((relative_height - KNEE_HEIGHT) / KNEE_HALF_HEIGHT) ** 2) * island
    hands = smoothstep(HAND_REACH, HAND_REACH_END, np.abs(position[..., 0]) / reach) * island
    feet = (1.0 - smoothstep(FOOT_HEIGHT, FOOT_HEIGHT_END, relative_height)) * island
    flush = np.maximum.reduce([knees, hands, feet])
    preserved = np.maximum(untouched.astype(np.float64), ndimage.gaussian_filter(lips.astype(np.float64), LIP_FEATHER_SIGMA))
    return BodyRegions(island, labels, boxes, torso, preserved, face, flush, knees)


def blend_gains(regions):
    def gain(attribute):
        chroma = getattr(BODY_CHROMA, attribute) + (getattr(FLUSH_CHROMA, attribute) - getattr(BODY_CHROMA, attribute)) * regions.flush
        chroma = chroma + (getattr(FACE_CHROMA, attribute) - chroma) * regions.face
        luma = getattr(BODY_LUMA, attribute) + (getattr(FACE_LUMA, attribute) - getattr(BODY_LUMA, attribute)) * regions.face
        return chroma, luma
    return {name: gain(name) for name in ("large", "middle", "fine")}


def flat_detail_mask(fine_luma, regions):
    energy = np.sqrt(island_blur(fine_luma ** 2, regions.labels, regions.boxes, ENERGY_SIGMA))
    core = ndimage.binary_erosion(regions.torso, iterations=BORDER_TEXELS)
    relative_energy = energy / np.median(energy[core])
    solid = ndimage.binary_opening((relative_energy < FLAT_ENERGY_LIMIT) & core, iterations=FLAT_MIN_RADIUS)
    flat = ndimage.gaussian_filter(solid.astype(np.float32), FLAT_FEATHER_SIGMA) * core
    typical = (relative_energy > DONOR_ENERGY_RANGE[0]) & (relative_energy < DONOR_ENERGY_RANGE[1]) & core
    donors = ndimage.binary_erosion(typical, iterations=DONOR_FEATURE_MARGIN)
    return flat, donors


def grafted_fine_band(fine, flat, donors):
    donor = np.zeros_like(fine)
    filled = np.zeros(donors.shape, dtype=bool)
    for rows, cols in DONOR_OFFSETS:
        source = np.roll(donors, (rows, cols), (0, 1)) & ~filled
        donor[source] = np.roll(fine, (rows, cols), (0, 1))[source]
        filled |= source
    weight = (flat * filled)[..., None]
    return fine * (1.0 - weight) + donor * weight


def regrade_layer(rgba, regions):
    srgb = rgba[..., :3].astype(np.float64) / 255.0
    detail = np.maximum(skin_bake.to_linear(srgb) * DETAIL_ENCODING_SCALE, MINIMUM_DETAIL)
    log_detail = np.log(detail)
    luma = np.log(np.maximum(detail @ LUMA_WEIGHTS, MINIMUM_DETAIL))
    chroma = log_detail - luma[..., None]

    def bands(field):
        fine_cut = island_blur(field, regions.labels, regions.boxes, FINE_SIGMA)
        middle_cut = island_blur(field, regions.labels, regions.boxes, MIDDLE_SIGMA)
        large_cut = island_blur(field, regions.labels, regions.boxes, LARGE_SIGMA)
        return field - fine_cut, fine_cut - middle_cut, middle_cut - large_cut, large_cut

    luma_fine, luma_small, luma_middle, luma_large = bands(luma)
    chroma_fine, chroma_small, chroma_middle, chroma_large = bands(chroma)
    flat, donors = flat_detail_mask(luma_fine, regions)
    luma_fine = grafted_fine_band(luma_fine[..., None], flat, donors)[..., 0]
    chroma_fine = grafted_fine_band(chroma_fine, flat, donors)

    gains = blend_gains(regions)
    body_level = np.median(luma_large[regions.torso])
    body_tint = np.median(chroma_large[regions.torso], axis=0)
    keep_shape = 1.0 - flat
    new_luma = (luma_fine * gains["fine"][1] + luma_small + luma_middle * gains["middle"][1] * keep_shape
                + body_level + (luma_large - body_level) * gains["large"][1] * keep_shape)
    chroma_keep_large = (gains["large"][0] * keep_shape)[..., None]
    chroma_keep_middle = (gains["middle"][0] * keep_shape)[..., None]
    new_chroma = (chroma_fine + chroma_small * chroma_keep_middle + chroma_middle * chroma_keep_middle
                  + body_tint + (chroma_large - body_tint) * chroma_keep_large)
    regraded = np.exp(new_luma[..., None] + new_chroma)
    preserved = regions.preserved[..., None]
    regraded = detail * preserved + regraded * (1.0 - preserved)

    grown, reached = skin_bake.dilate(regraded * regions.island[..., None], regions.island, GUTTER_TEXELS)
    grown[~reached] = 1.0
    out = rgba.copy()
    out[..., :3] = np.round(skin_bake.to_srgb(grown / DETAIL_ENCODING_SCALE) * 255.0)
    return out, flat


def blotchiness(rgba, regions):
    linear = np.maximum(skin_bake.to_linear(rgba[..., :3].astype(np.float64) / 255.0), MINIMUM_DETAIL)
    redness = np.log(linear[..., 0] / linear[..., 1])
    smooth = island_blur(redness, regions.labels, regions.boxes, BLOTCH_SIGMA)
    core = ndimage.binary_erosion(regions.torso, iterations=BORDER_TEXELS)
    knee_core = core & (regions.knees > 0.6)
    return float(smooth[core].std()), float(np.median(smooth[knee_core]) - np.median(smooth[core]))


def write_raw(path, layers):
    with open(path, "wb") as raw:
        raw.write(b"MMRA" + struct.pack("<III", SIZE, SIZE, len(layers)))
        for layer in layers:
            raw.write(layer[::-1].tobytes())


def splice_last_layer(baked_path, source_data, layer_bytes):
    baked = bytearray(open(baked_path, "rb").read())
    start = DDS_HEADER_BYTES + (LAYER_COUNT - 1) * layer_bytes
    baked[start:start + layer_bytes] = source_data[start:start + layer_bytes]
    with open(baked_path, "wb") as out:
        out.write(baked)


def save_previews(directory, name, before, after, flat):
    os.makedirs(directory, exist_ok=True)
    Image.fromarray(np.concatenate([before[..., :3], after[..., :3]], 1)).save(os.path.join(directory, f"haut_{name}_vorher_nachher.png"))
    Image.fromarray(np.uint8(np.clip(flat, 0, 1) * 255)).save(os.path.join(directory, f"haut_{name}_flach.png"))


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    build, source_path, out_path = sys.argv[1:4]
    preview_dir = sys.argv[4] if len(sys.argv) > 4 else None
    data, layer_bytes = read_dds(source_path)
    last_layer = decode_top_mip(data, layer_bytes, LAYER_COUNT - 1)
    lip_mask = last_layer[..., 0].astype(np.float64) / 255.0
    layers = [last_layer]
    with tempfile.TemporaryDirectory() as workdir:
        regraded = []
        for layer, (name, archetype) in enumerate(BODIES):
            vertices, uvs, faces = underwear_bake.export_body(build, archetype, os.path.join(workdir, f"{name}.obj"))
            position, island = underwear_bake.texel_positions(vertices, uvs, faces, SIZE)
            regions = body_regions(position, island, lip_mask)
            before = decode_top_mip(data, layer_bytes, layer)
            blotch_before, knee_before = blotchiness(before, regions)
            if blotch_before < ALREADY_EVEN_BLOTCH:
                sys.exit(f"Fehler: {source_path} ist schon ausgeglichen, Quelle siehe Kopf dieses Skripts")
            after, flat = regrade_layer(before, regions)
            blotch_after, knee_after = blotchiness(after, regions)
            print(f"{name}: Farbflecken {blotch_before:.4f} -> {blotch_after:.4f}, Knie-Roetung {knee_before:+.4f} -> {knee_after:+.4f}, "
                  f"ersetzte Feindetails {(flat > 0.5).mean() * 100:.2f}% der Textur")
            regraded.append(after)
            if preview_dir:
                save_previews(preview_dir, name, before, after, flat)
        layers = regraded + layers
        raw_path = os.path.join(workdir, "skin.rgba")
        baked_path = os.path.join(workdir, "skin.dds")
        write_raw(raw_path, layers)
        subprocess.run([os.path.join(build, "mm_texbake"), "--rgba", raw_path, "--dds", baked_path], check=True)
        splice_last_layer(baked_path, data, layer_bytes)
        with open(baked_path, "rb") as baked, open(out_path, "wb") as out:
            out.write(baked.read())


if __name__ == "__main__":
    main()
