#!/usr/bin/env python3
"""CPU preview of the muscle relief next to the Schuetze concept sheet (no game client needed).

    uv run -q --with numpy --with pillow --with scipy python -I tools/preview_muscle_relief.py build /tmp/muscle.rgba <out dir> [strength w] [strength m]

Per body mm_charview exports the skin in the concept's front and back pose (docs/concept/targets.json). A small
orthographic rasteriser shades it with the baked normal map the way DYNAMIC_FS does (`muscledNormal`): the map's xy,
scaled by the strength (the appearance's muscleRelief, default 1) as in `unpackTangent`, is an offset in the frame of the
smooth bind normal, rotated into the pose by the interpolated skinning axes. Light: Lambert from the viewer's upper left plus a little
ambient. Each sheet pairs the concept (cropped to the same frame: the figure's height on the sheet
matched to the skin's) with the relief: muskel_<w|m>.png (front, back), muskel_<w|m>_seite.png (both sides), and the
close-ups muskel_<w|m>_rumpf.png (torso, also without relief), muskel_<w|m>_beine.png (legs), muskel_<w|m>_arm.png.
"""
import json
import os
import sys
import tempfile

import numpy as np
from PIL import Image
from scipy import ndimage

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import bake_muscle_relief as bake
import bake_underwear as uw
import fit_concept_body as fit

HEIGHT_PX = 900
CLOSE_UP_PX = 1000
BODIES = [("w", "schuetze_koerper_w", 4), ("m", "schuetze_koerper_m", 0)]
POSE_FLAGS = ["--armwinkel", "--beinwinkel", "--armvor", "--ellbogen", "--neigung", "--schulter"]
POSE_DEFAULTS = [43.0, 2.9, 0.0, 0.0, 0.0, 0.0]
LIGHT = np.array([-0.3, 0.5, 0.81])
AMBIENT = 0.22
SKIN = np.array([0.80, 0.56, 0.44])
BACKGROUND = np.array([0.22, 0.22, 0.24])
FRAME_MARGIN = 0.02
TORSO_FRAME = (-0.32, 0.32, 0.82, 1.62)
LEGS_FRAME = (-0.3, 0.3, 0.02, 0.98)
ARM_FRAME = (0.12, 0.95, 1.05, 1.6)
ARM_PX = 600
YAWS = {"front": 0, "ruecken": 180, "seite_l": 90, "seite_r": 270}


def view_pose(view_spec):
    pose = list(POSE_DEFAULTS)
    args = view_spec.get("args", "").split()
    for flag, value in zip(args, args[1:]):
        if flag in POSE_FLAGS:
            pose[POSE_FLAGS.index(flag)] = float(value)
    return ",".join(f"{v:g}" for v in pose)


def smooth_normals(vertices, faces):
    weld, inverse = fit.welded(vertices)
    return fit.vertex_normals(vertices[weld], inverse[faces])[inverse]


def load_bind_normals(build, archetype, workdir):
    path = os.path.join(workdir, f"bind{archetype}.obj")
    fit.run_charview(build, archetype, "--body-obj", path)
    vertices, _, faces = uw.load_obj(path)
    return smooth_normals(vertices, faces)


def load_posed(build, archetype, pose, bind_normals, workdir):
    path = os.path.join(workdir, f"posed{archetype}.obj")
    fit.run_charview(build, archetype, "--turnaround", pose, "--body-obj", path)
    vertices, uvs, faces = uw.load_obj(path)
    skinning_axes = np.loadtxt(path + ".skin").reshape(-1, 3, 3)
    return vertices, uvs, faces, smooth_normals(vertices, faces), bind_normals, skinning_axes[:, 0], skinning_axes[:, 1]


def load_layers(path):
    raw = np.fromfile(path, dtype=np.uint8)
    width, height, layers = np.frombuffer(raw[4:16].tobytes(), dtype="<u4")
    return raw[16:].reshape(layers, height, width, 4)


def view_basis(yaw):
    angle = np.radians(yaw)
    right = np.array([np.cos(angle), 0.0, -np.sin(angle)])
    toward_viewer = np.array([np.sin(angle), 0.0, np.cos(angle)])
    return right, toward_viewer


def rasterise(screen, depth, faces, shape):
    face_id = np.full(shape, -1)
    weights = np.zeros(shape + (3,))
    zbuffer = np.full(shape, -np.inf)
    for f, (a, b, c) in enumerate(faces):
        p = screen[[a, b, c]]
        d = depth[[a, b, c]]
        x0, y0 = np.maximum(np.floor(p.min(0)).astype(int), 0)
        x1, y1 = np.minimum(np.ceil(p.max(0)).astype(int), [shape[1] - 1, shape[0] - 1])
        if x1 < x0 or y1 < y0:
            continue
        area = (p[1, 1] - p[2, 1]) * (p[0, 0] - p[2, 0]) + (p[2, 0] - p[1, 0]) * (p[0, 1] - p[2, 1])
        if abs(area) < 1e-12:
            continue
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        w0 = ((p[1, 1] - p[2, 1]) * (xs - p[2, 0]) + (p[2, 0] - p[1, 0]) * (ys - p[2, 1])) / area
        w1 = ((p[2, 1] - p[0, 1]) * (xs - p[2, 0]) + (p[0, 0] - p[2, 0]) * (ys - p[2, 1])) / area
        w2 = 1 - w0 - w1
        z = w0 * d[0] + w1 * d[1] + w2 * d[2]
        window = zbuffer[y0:y1 + 1, x0:x1 + 1]
        nearer = (w0 >= 0) & (w1 >= 0) & (w2 >= 0) & (z > window)
        window[nearer] = z[nearer]
        face_id[y0:y1 + 1, x0:x1 + 1][nearer] = f
        weights[y0:y1 + 1, x0:x1 + 1][nearer] = np.stack([w0, w1, w2], -1)[nearer]
    return face_id, weights


def sample(layer, uv):
    size = layer.shape[0]
    rows, cols = uv[:, 1] * size - 0.5, uv[:, 0] * size - 0.5
    return np.stack([ndimage.map_coordinates(layer[..., k].astype(float) / 255.0, [rows, cols], order=1, mode="nearest")
                     for k in range(2)], -1)


def full_frame(mesh, yaw):
    across = mesh[0] @ view_basis(yaw)[0]
    return (across.min() - FRAME_MARGIN, across.max() + FRAME_MARGIN, mesh[0][:, 1].min() - FRAME_MARGIN, mesh[0][:, 1].max() + FRAME_MARGIN)


def frame_size(frame, height_px):
    left, right, bottom, top = frame
    scale = height_px / (top - bottom)
    return scale, int(round((right - left) * scale))


def shade(mesh, layer, strength, yaw, frame, height_px):
    vertices, uvs, faces, normals = mesh[:4]
    right, toward_viewer = view_basis(yaw)
    left, _, _, top = frame
    scale, width_px = frame_size(frame, height_px)
    screen = np.stack([(vertices @ right - left) * scale, (top - vertices[:, 1]) * scale], 1)
    face_id, weights = rasterise(screen, vertices @ toward_viewer, faces, (height_px, width_px))
    image = np.tile(BACKGROUND, (height_px, width_px, 1))
    hit = face_id >= 0
    hit_faces = faces[face_id[hit]]
    w = weights[hit]
    normal = (normals[hit_faces] * w[..., None]).sum(1)
    normal /= np.linalg.norm(normal, axis=1, keepdims=True)
    if layer is not None:
        normal = perturbed(normal, (uvs[hit_faces] * w[..., None]).sum(1), hit_faces, w, mesh, layer, strength)
    light = LIGHT[0] * right + LIGHT[1] * np.array([0.0, 1.0, 0.0]) + LIGHT[2] * toward_viewer
    light /= np.linalg.norm(light)
    lambert = np.clip(normal @ light, 0, 1)
    image[hit] = SKIN * (AMBIENT + (1 - AMBIENT) * lambert)[:, None]
    return np.uint8(np.clip(image, 0, 1) ** (1 / 2.2) * 255)


def interpolated(attribute, hit_faces, weights):
    return (attribute[hit_faces] * weights[..., None]).sum(1)


def rotated_by_axes(axis_x, axis_y, vectors):
    ax = axis_x / np.linalg.norm(axis_x, axis=1, keepdims=True)
    ay = axis_y - ax * (ax * axis_y).sum(1, keepdims=True)
    ay /= np.linalg.norm(ay, axis=1, keepdims=True)
    az = np.cross(ax, ay)
    return ax * vectors[:, :1] + ay * vectors[:, 1:2] + az * vectors[:, 2:]


def perturbed(normal, uv, hit_faces, weights, mesh, layer, strength):
    bind_normals, axis_x, axis_y = mesh[4:]
    bind_normal = interpolated(bind_normals, hit_faces, weights)
    bind_normal /= np.linalg.norm(bind_normal, axis=1, keepdims=True)
    tangent, bitangent = bake.surface_frame(bind_normal)
    relief = (sample(layer, uv) * 2 - 1) * strength
    relief_z = np.sqrt(np.clip(1 - (relief ** 2).sum(1), 0, 1))[:, None]
    bind_offset = relief[:, :1] * tangent + relief[:, 1:] * bitangent
    world_offset = rotated_by_axes(interpolated(axis_x, hit_faces, weights), interpolated(axis_y, hit_faces, weights), bind_offset)
    result = relief_z * normal + world_offset
    return result / np.linalg.norm(result, axis=1, keepdims=True)


def concept_panel(target_name, view_spec, mesh, yaw, frame, height_px):
    image = np.asarray(Image.open(os.path.join(ROOT, "docs", "concept", view_spec["concept"])).convert("RGB").crop(view_spec["box"]))
    mask = np.asarray(Image.open(os.path.join(ROOT, "docs", "concept", "masks", f"{target_name}_{view_spec['view']}.png")).convert("L")) > 127
    rows, cols = np.nonzero(mask)
    vertices = mesh[0]
    px_per_m = (rows.max() - rows.min()) / np.ptp(vertices[:, 1])
    centre_col = cols.mean() - (vertices @ view_basis(yaw)[0]).mean() * px_per_m
    left, right, bottom, top = frame
    box = (centre_col + left * px_per_m, rows.min() + (vertices[:, 1].max() - top) * px_per_m,
           centre_col + right * px_per_m, rows.min() + (vertices[:, 1].max() - bottom) * px_per_m)
    _, width_px = frame_size(frame, height_px)
    crop = Image.fromarray(image).crop(tuple(int(round(v)) for v in box))
    return np.asarray(crop.resize((width_px, height_px), Image.Resampling.LANCZOS))


def side_by_side(panels):
    height = max(p.shape[0] for p in panels)
    padded = [np.pad(p, ((0, height - p.shape[0]), (4, 4), (0, 0)), constant_values=40) for p in panels]
    return np.concatenate(padded, 1)


def comparison(target, meshes, layer, strength, view_names, frame_of, height_px, with_flat=False):
    views = {v["view"]: v for v in target["views"]}
    panels = []
    for view in view_names:
        mesh, yaw = meshes[view], YAWS[view]
        frame = frame_of(mesh, yaw)
        panels.append(concept_panel(target["name"], views[view], mesh, yaw, frame, height_px))
        if with_flat:
            panels.append(shade(mesh, None, strength, yaw, frame, height_px))
        panels.append(shade(mesh, layer, strength, yaw, frame, height_px))
    return side_by_side(panels)


def preview_body(build, layers, out_dir, name, target, archetype, gender_layer, strength, workdir):
    views = {v["view"]: v for v in target["views"]}
    bind_normals = load_bind_normals(build, archetype, workdir)
    meshes = {view: load_posed(build, archetype, view_pose(views[view]), bind_normals, workdir) for view in YAWS}
    layer = layers[gender_layer]
    sheets = {"": (("front", "ruecken"), full_frame, HEIGHT_PX, False),
              "_seite": (("seite_l", "seite_r"), full_frame, HEIGHT_PX, False),
              "_rumpf": (("front", "ruecken"), lambda mesh, yaw: TORSO_FRAME, CLOSE_UP_PX, True),
              "_beine": (("front", "ruecken"), lambda mesh, yaw: LEGS_FRAME, CLOSE_UP_PX, False),
              "_arm": (("front", "ruecken"), lambda mesh, yaw: ARM_FRAME, ARM_PX, False)}
    for suffix, (view_names, frame_of, height_px, with_flat) in sheets.items():
        sheet = comparison(target, meshes, layer, strength, view_names, frame_of, height_px, with_flat)
        Image.fromarray(sheet).save(os.path.join(out_dir, f"muskel_{name}{suffix}.png"))


def main():
    build, relief, out_dir = sys.argv[1], sys.argv[2], sys.argv[3]
    strengths = [float(s) for s in sys.argv[4:6]] + [1.0] * (2 - len(sys.argv[4:6]))
    targets = {t["name"]: t for t in json.load(open(os.path.join(ROOT, "docs", "concept", "targets.json")))["targets"]}
    layers = load_layers(relief)
    os.makedirs(out_dir, exist_ok=True)
    with tempfile.TemporaryDirectory() as workdir:
        build = fit.private_build(build, workdir)
        for gender_layer, (name, target, archetype) in enumerate(BODIES):
            preview_body(build, layers, out_dir, name, targets[target], archetype, gender_layer, strengths[gender_layer], workdir)
            print(f"Vorschau {name} geschrieben", flush=True)


if __name__ == "__main__":
    main()
