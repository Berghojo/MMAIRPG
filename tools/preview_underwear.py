#!/usr/bin/env python3
"""CPU preview of the painted underwear next to the Schuetze concept sheet (no game client needed).

    uv run -q --with numpy --with pillow --with scipy python -I tools/preview_underwear.py build <out dir>

Decodes the top level of assets/human/skin_underwear*.dds, poses each body as in docs/concept/targets.json and shades it
with the blend of DYNAMIC_FS: anti-aliased coverage from the distance channel, piping, fabric and metal from the shade
channel, the relief normal. Writes unterwaesche_<w|m>.png (concept | preview, front and back), unterwaesche_<w|m>_seite.png
and the close-ups unterwaesche_<w|m>_nah<n>.png.
"""
import io
import json
import os
import struct
import sys
import tempfile

import numpy as np
from PIL import Image
from scipy import ndimage

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import bake_underwear as uw
import fit_concept_body as fit
import preview_muscle_relief as relief_preview

BODIES = [("w", "schuetze_koerper_w", uw.FEMININE_ARCHETYPE, 0), ("m", "schuetze_koerper_m", uw.MASCULINE_ARCHETYPE, 1)]
VIEWS = ("front", "ruecken")
SIDE_VIEWS = ("seite_l", "seite_r")
HEIGHT_PX = 900
CLOSE_PX = 900
CLOSE_FRAMES = {"w": [(-0.27, 0.27, 1.17, 1.62), (-0.27, 0.27, 0.76, 1.14)], "m": [(-0.27, 0.27, 0.78, 1.15)]}
LIGHT = np.array([-0.3, 0.5, 0.81])
AMBIENT = 0.24
SKIN = np.array([0.80, 0.56, 0.44])
FABRIC_TINT = np.array([1.0, 0.95, 0.9])
METAL_TINT = np.array([0.95, 0.72, 0.42])
BACKGROUND = np.array([0.22, 0.22, 0.24])
FRESNEL_DIELECTRIC = 0.04
LIGHT_INTENSITY = 2.6
PIPING_WIDTH = 0.0016
PIPING_ALBEDO = 0.13
PIPING_ROUGHNESS = 0.34
METAL_MASK = (0.52, 0.6)
METAL_ROUGHNESS = 0.3
FABRIC_ROUGH = (0.5, 0.36)
ROUGH_ALBEDO = (0.03, 0.1)
METAL_SKY = 0.4
MIN_FACE_DETERMINANT = 1e-20


def read_top_level(path):
    dds = open(path, "rb").read()
    height, width = struct.unpack("<II", dds[12:20])
    mips = struct.unpack("<I", dds[28:32])[0]
    layers = struct.unpack("<5I", dds[128:uw.DDS_HEADER])[3]
    chain = uw.mip_chain_bytes(width, height, mips)
    result = []
    for layer in range(layers):
        header = bytearray(dds[:uw.DDS_HEADER])
        struct.pack_into("<I", header, 28, 1)
        struct.pack_into("<I", header, 128 + 12, 1)
        start = uw.DDS_HEADER + layer * chain
        image = Image.open(io.BytesIO(bytes(header) + dds[start:start + uw.mip_chain_bytes(width, height, 1)]))
        result.append(np.asarray(image.convert("RGBA")).astype(float) / 255.0)
    return result


def bilinear(texture, uv):
    size = texture.shape[0]
    rows, cols = uv[:, 1] * size - 0.5, uv[:, 0] * size - 0.5
    return np.stack([ndimage.map_coordinates(texture[..., k], [rows, cols], order=1, mode="nearest") for k in range(texture.shape[2])], -1)


def load_posed(build, archetype, pose, workdir):
    path = os.path.join(workdir, f"posed{archetype}.obj")
    fit.run_charview(build, archetype, "--turnaround", pose, "--body-obj", path)
    vertices, uvs, faces = uw.load_obj(path)
    weld, inverse = fit.welded(vertices)
    return vertices, uvs, faces, fit.vertex_normals(vertices[weld], inverse[faces])[inverse]


def uv_gradients(vertices, uvs, faces):
    edge_a, edge_b = vertices[faces[:, 1]] - vertices[faces[:, 0]], vertices[faces[:, 2]] - vertices[faces[:, 0]]
    uv_a, uv_b = uvs[faces[:, 1]] - uvs[faces[:, 0]], uvs[faces[:, 2]] - uvs[faces[:, 0]]
    aa, ab, bb = (edge_a * edge_a).sum(1), (edge_a * edge_b).sum(1), (edge_b * edge_b).sum(1)
    determinant = aa * bb - ab * ab
    determinant = np.where(np.abs(determinant) < MIN_FACE_DETERMINANT, MIN_FACE_DETERMINANT, determinant)
    gradients = []
    for axis in range(2):
        along_a = (bb * uv_a[:, axis] - ab * uv_b[:, axis]) / determinant
        along_b = (aa * uv_b[:, axis] - ab * uv_a[:, axis]) / determinant
        gradients.append(along_a[:, None] * edge_a + along_b[:, None] * edge_b)
    return gradients


def surface_gradients(mesh, face_ids, normal):
    vertices, uvs, faces, _ = mesh
    grad_u, grad_v = uv_gradients(vertices, uvs, faces)
    gu, gv = grad_u[face_ids], grad_v[face_ids]
    gu = gu - normal * (gu * normal).sum(1, keepdims=True)
    gv = gv - normal * (gv * normal).sum(1, keepdims=True)
    longest = np.maximum(np.maximum(np.linalg.norm(gu, axis=1), np.linalg.norm(gv, axis=1)), 1e-9)[:, None]
    return gu / longest, gv / longest


def ggx_specular(normal, light, view, roughness, f0):
    half = light + view
    half /= np.linalg.norm(half, axis=1, keepdims=True)
    noh = np.clip((normal * half).sum(1), 0, 1)
    nol = np.clip((normal * light).sum(1), 1e-4, 1)
    nov = np.clip((normal * view).sum(1), 1e-4, 1)
    voh = np.clip((view * half).sum(1), 0, 1)
    alpha = np.maximum(roughness * roughness, 0.002)
    denominator = noh * noh * (alpha * alpha - 1) + 1
    distribution = alpha * alpha / (np.pi * denominator * denominator)
    visibility = 0.5 / (nol * np.sqrt(nov * nov * (1 - alpha * alpha) + alpha * alpha) + nov * np.sqrt(nol * nol * (1 - alpha * alpha) + alpha * alpha))
    fresnel = f0 + (1 - f0) * ((1 - voh) ** 5)[:, None]
    return (distribution * visibility * nol)[:, None] * fresnel


def shade_pixels(mesh, material, relief, yaw, frame, height_px):
    vertices, uvs, faces, normals = mesh
    right, toward = relief_preview.view_basis(yaw)
    left, _, _, top = frame
    scale, width_px = relief_preview.frame_size(frame, height_px)
    screen = np.stack([(vertices @ right - left) * scale, (top - vertices[:, 1]) * scale], 1)
    face_id, weights = relief_preview.rasterise(screen, vertices @ toward, faces, (height_px, width_px))
    image = np.tile(BACKGROUND, (height_px, width_px, 1))
    hit = face_id >= 0
    hit_faces = faces[face_id[hit]]
    w = weights[hit][..., None]
    normal = (normals[hit_faces] * w).sum(1)
    normal /= np.linalg.norm(normal, axis=1, keepdims=True)
    uv = (uvs[hit_faces] * w).sum(1)
    texels = bilinear(material, uv)
    edge_field = np.full((height_px, width_px), 0.0)
    edge_field[hit] = texels[:, 0]
    derivative = np.abs(np.gradient(edge_field, axis=0)) + np.abs(np.gradient(edge_field, axis=1))
    edge_width = np.maximum(derivative[hit], 1e-3)
    coverage = uw.smoothstep(0.5 - edge_width, 0.5 + edge_width, texels[:, 0])
    shade = texels[:, 1]
    metal = uw.smoothstep(METAL_MASK[0], METAL_MASK[1], shade)
    fabric_albedo = shade / uw.FABRIC_SHADE_SCALE
    albedo_linear = fabric_albedo * (1 - metal) + np.clip((shade - uw.METAL_SHADE) / (1 - uw.METAL_SHADE), 0, 1) * metal
    roughness = FABRIC_ROUGH[0] + (FABRIC_ROUGH[1] - FABRIC_ROUGH[0]) * uw.smoothstep(ROUGH_ALBEDO[0], ROUGH_ALBEDO[1], fabric_albedo)
    roughness = roughness * (1 - metal) + METAL_ROUGHNESS * metal
    inset = (texels[:, 0] - 0.5) * 2 * uw.EDGE_RANGE
    inset_field = np.zeros((height_px, width_px))
    inset_field[hit] = inset
    inset_width = np.maximum((np.abs(np.gradient(inset_field, axis=0)) + np.abs(np.gradient(inset_field, axis=1)))[hit], 1e-5)
    resolved = 1 - uw.smoothstep(0.6, 1.4, inset_width / PIPING_WIDTH)
    piping = (1 - uw.smoothstep(PIPING_WIDTH - inset_width, PIPING_WIDTH + inset_width, inset)) * resolved
    piping *= 1 - metal
    albedo_linear += (PIPING_ALBEDO - albedo_linear) * piping
    roughness += (PIPING_ROUGHNESS - roughness) * piping
    tangent = bilinear(relief, uv)[:, :2] * 2 - 1
    gu, gv = surface_gradients(mesh, face_id[hit], normal)
    tz = np.sqrt(np.clip(1 - (tangent ** 2).sum(1), 0, 1))[:, None]
    tilted = tangent[:, :1] * gu + tangent[:, 1:] * gv + tz * normal
    tilted /= np.linalg.norm(tilted, axis=1, keepdims=True)
    fabric_normal = normal + (tilted - normal) * coverage[:, None]
    fabric_normal /= np.linalg.norm(fabric_normal, axis=1, keepdims=True)
    light = LIGHT[0] * right + LIGHT[1] * np.array([0.0, 1.0, 0.0]) + LIGHT[2] * toward
    light /= np.linalg.norm(light)
    lights = np.tile(light, (len(normal), 1))
    views = np.tile(toward, (len(normal), 1))
    lambert = np.clip(fabric_normal @ light, 0, 1)
    fabric = albedo_linear[:, None] * (FABRIC_TINT * (1 - metal)[:, None] + METAL_TINT * metal[:, None])
    surface = SKIN[None, :] * (1 - coverage)[:, None] + fabric * coverage[:, None]
    diffuse = surface * (1 - metal * coverage)[:, None] * (AMBIENT + (1 - AMBIENT) * lambert)[:, None]
    f0 = FRESNEL_DIELECTRIC * (1 - metal)[:, None] + fabric * metal[:, None]
    specular = ggx_specular(fabric_normal, lights, views, roughness, f0) * coverage[:, None] * LIGHT_INTENSITY
    reflected_sky = fabric * (metal * coverage)[:, None] * METAL_SKY
    image[hit] = diffuse + specular + reflected_sky
    return np.uint8(np.clip(image, 0, 1) ** (1 / 2.2) * 255)


def sheet(target, meshes, material, relief, view_names, frame_of, height_px):
    views = {v["view"]: v for v in target["views"]}
    panels = []
    for view in view_names:
        mesh, yaw = meshes[view], relief_preview.YAWS[view]
        frame = frame_of(mesh, yaw)
        panels.append(relief_preview.concept_panel(target["name"], views[view], mesh, yaw, frame, height_px))
        panels.append(shade_pixels(mesh, material, relief, yaw, frame, height_px))
    return relief_preview.side_by_side(panels)


def preview_body(build, out_dir, name, target, archetype, layer, material, relief, workdir):
    views = {v["view"]: v for v in target["views"]}
    meshes = {view: load_posed(build, archetype, relief_preview.view_pose(views[view]), workdir)
              for view in VIEWS + SIDE_VIEWS}
    Image.fromarray(sheet(target, meshes, material[layer], relief[layer], VIEWS, relief_preview.full_frame, HEIGHT_PX)).save(
        os.path.join(out_dir, f"unterwaesche_{name}.png"))
    Image.fromarray(sheet(target, meshes, material[layer], relief[layer], SIDE_VIEWS, relief_preview.full_frame, HEIGHT_PX)).save(
        os.path.join(out_dir, f"unterwaesche_{name}_seite.png"))
    for index, frame in enumerate(CLOSE_FRAMES[name]):
        Image.fromarray(sheet(target, meshes, material[layer], relief[layer], VIEWS, lambda mesh, yaw: frame, CLOSE_PX)).save(
            os.path.join(out_dir, f"unterwaesche_{name}_nah{index}.png"))


def main():
    build, out_dir = sys.argv[1], sys.argv[2]
    targets = {t["name"]: t for t in json.load(open(os.path.join(ROOT, "docs", "concept", "targets.json")))["targets"]}
    material, relief = read_top_level(uw.MATERIAL_DDS), read_top_level(uw.NORMAL_DDS)
    os.makedirs(out_dir, exist_ok=True)
    with tempfile.TemporaryDirectory() as workdir:
        build = fit.private_build(build, workdir)
        for name, target, archetype, layer in BODIES:
            preview_body(build, out_dir, name, targets[target], archetype, layer, material, relief, workdir)
            print(f"Vorschau {name} geschrieben", flush=True)


if __name__ == "__main__":
    main()
