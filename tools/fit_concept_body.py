#!/usr/bin/env python3
"""Fits the human silhouette corrective (assets/human/concept_fit.mhc) to the Schuetze concept masks.

    uv run -q --with numpy --with pillow --with scipy python -I tools/fit_concept_body.py build [iterations] [konzept|konsistent]

Per body the skeleton is set from the proportion targets, not fitted (GENDERS "skeleton": shoulder joints moved inwards in
metres, arm length scale; docs/concept/PIPELINE.md, "Proportionen": the sheet foreshortens the arms in front and back, and the IoU of
thin arms is too weak a signal). The shape only changes through smooth
cross-section profiles per segment (tools/body_segments.py: width outwards and
inwards, depth forwards and backwards along the torso, neck and limbs), so the surface stays fold-free. The bust is kept
out of the torso cross-sections: they are evaluated on the chest wall (the body with the chest slider at 0), the tissue on
top rides along and has its own size, lift, firmness and inward parameters (body_segments.BustRegion; the region is where
MakeHuman's cup targets add tissue, the female archetype rendered with the chest slider at 0 and 255). Front and back
are fitted to the raw sheet masks ("konzept", default) or the consistent ones, the side to the consistent side
(docs/concept/masks/*_konsistent.png, tools/consistent_concept_masks.py). Per iteration and body: render the
turnaround masks with mm_charview (front, back and side pose of the sheet, a private copy of the binary) and export
the posed skin with its skinning per vertex; every segment vertex on the rendered outline (normal across the view)
gets a constraint to move along the outline normal onto the concept outline, every one projecting outside the concept
to move inside. The views are weighted (VIEW_WEIGHTS: the front matters most, then the sides, then the back). A
least-squares solve for the profile parameters (constraints mapped through each vertex's linear skinning into bind
space, second differences along each profile as smoothness) gives the step; the parameters with the best weighted IoU
are kept. Writes "MMCF", u32 version 3, u32 vertex count, then per body (female, male) the float3 head translation
(zero), float shoulder inset (metres), float arm length scale and a float3 offset per HumanBody::body vertex (metres,
bind space).
"""
import os
import shutil
import struct
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image
from scipy import ndimage, sparse

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import concept_compare as cc
import body_segments
import consistent_concept_masks as ccm

TABLE = os.path.join(ROOT, "assets", "human", "concept_fit.mhc")
SIZE = 768
VIEWS = ["front", "seite_l", "ruecken", "seite_r"]
GENDERS = [
    {"name": "w", "target": "schuetze_koerper_w", "archetype": 4,
     "poses": {"front": [84, 6, 0], "ruecken": [84, -2, 0], "seite": [6, 0, 0]}, "skeleton": [0.0, 1.0],
     "bust_ranges": body_segments.BUST_RANGES},
    {"name": "m", "target": "schuetze_koerper_m", "archetype": 0,
     "poses": {"front": [78, 6, 0], "ruecken": [72, 2, 0], "seite": [6, 0, 0]}, "skeleton": [0.054, 0.975],
     "bust_ranges": body_segments.PEC_RANGES},
]
FITTED_VIEWS = [("front", "front", 0, 2, 0), ("ruecken", "ruecken", 2, 2, 0), ("seite", "seite_r", 1, 0, 2)]
POSE_STEPS = {"front": [(-2, 0, 0), (2, 0, 0), (0, -1, 0), (0, 1, 0)], "ruecken": [(-2, 0, 0), (2, 0, 0), (0, -1, 0), (0, 1, 0)],
              "seite": [(-3, 0, 0), (3, 0, 0), (0, -1, 0), (0, 1, 0), (0, 0, -8), (0, 0, 8)]}
POSE_SEARCH_EVERY = 3
OUTLINE_PX = 1.5
OUTLINE_NORMAL = 0.35
OUTSIDE_PX = 0.5
MAX_STEP_PX = 12.0
SMOOTHNESS = 0.5
STILLNESS = 0.01
RELAX = 0.7
LEAN_SEARCH = np.arange(-2, 2.01, 0.25)
FRONT_BACK_REFERENCE = "konzept"
VIEW_WEIGHTS = {"front": 1.0, "seite": 0.5, "ruecken": 0.35}
FLAT_CHEST = "5,0"
FULL_CHEST = "5,255"


def front_back_reference(gender, view):
    return (ccm.concept if FRONT_BACK_REFERENCE == "konzept" else ccm.consistent)(gender["target"], view)


def write_table(offsets):
    with open(TABLE, "wb") as f:
        f.write(b"MMCF" + struct.pack("<II", 3, offsets.shape[1]))
        for gender, body in zip(GENDERS, offsets):
            f.write(np.zeros(3, "<f4").tobytes() + np.array(gender["skeleton"], "<f4").tobytes() + body.astype("<f4").tobytes())


def load_obj(path):
    vertices, faces = [], []
    for line in open(path):
        if line.startswith("v "):
            vertices.append([float(x) for x in line.split()[1:4]])
        elif line.startswith("f "):
            faces.append([int(token.split("/")[0]) - 1 for token in line.split()[1:4]])
    return np.array(vertices), np.array(faces, dtype=np.int64)


def run_charview(build, archetype, *args):
    subprocess.run([os.path.join(build, "mm_charview"), "--archetype", str(archetype), "--naked", *args],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def render(build, archetype, pose, workdir):
    png, obj = os.path.join(workdir, "masks.png"), os.path.join(workdir, "all.obj")
    run_charview(build, archetype, "--turnaround", pose, "--yaws", "0,90,180,270", "--mask", "--size", str(SIZE),
                 "--out", png, "--obj", obj)
    image = np.asarray(Image.open(png).convert("L")) > 127
    panels = [ccm.normalised(image[:, i * SIZE:(i + 1) * SIZE]) for i in range(4)]
    return panels, load_obj(obj)[0]


def posed_skin(build, archetype, pose, workdir):
    path = os.path.join(workdir, "skin.obj")
    run_charview(build, archetype, "--turnaround", pose, "--body-obj", path)
    vertices, faces = load_obj(path)
    linear = np.loadtxt(path + ".skin").reshape(-1, 3, 3).transpose(0, 2, 1)
    return vertices, faces, linear, np.loadtxt(path + ".parts")


def pose_text(pose, lean=0.0):
    arm, leg, forward = pose
    return f"{arm:g},{leg:g},{forward:g},0,{lean:g}"


def pose_score(gender, pose_name, pose, build, workdir):
    masks, _ = render(build, gender["archetype"], pose_text(pose), workdir)
    if pose_name == "seite":
        return ccm.iou(ccm.consistent(gender["target"], "seite_r"), masks[3][:, ::-1])
    panel = 0 if pose_name == "front" else 2
    return ccm.iou(front_back_reference(gender, pose_name), masks[panel])


def search_poses(gender, build, workdir):
    for pose_name, pose in gender["poses"].items():
        best = (pose_score(gender, pose_name, pose, build, workdir), pose)
        improved = True
        while improved:
            improved = False
            for step in POSE_STEPS[pose_name]:
                candidate = [a + b for a, b in zip(best[1], step)]
                score = pose_score(gender, pose_name, candidate, build, workdir)
                if score > best[0] + 1e-3:
                    best, improved = (score, candidate), True
        gender["poses"][pose_name] = best[1]


def scores(gender, build, workdir):
    poses = {name: pose_text(pose) for name, pose in gender["poses"].items()}
    side, _ = render(build, gender["archetype"], poses["seite"], workdir)
    game = {"front": render(build, gender["archetype"], poses["front"], workdir)[0][0], "seite_l": side[1],
            "ruecken": render(build, gender["archetype"], poses["ruecken"], workdir)[0][2], "seite_r": side[3][:, ::-1]}
    raw = {v: ccm.iou(ccm.concept(gender["target"], v), game[v]) for v in VIEWS}
    clean = {v: ccm.iou(ccm.consistent(gender["target"], v), game[v]) for v in VIEWS}
    return raw, clean


def screen_axis(mask, skin, top, axis, px_per_m):
    rows = ((top - skin[:, 1]) * px_per_m).astype(int).clip(0, cc.NORMAL_HEIGHT - 1)
    filled = mask.any(1)
    first = np.where(filled, mask.argmax(1), 0)
    last = np.where(filled, mask.shape[1] - 1 - mask[:, ::-1].argmax(1), 0)
    best = None
    for sign in (1.0, -1.0):
        coord = sign * skin[:, axis]
        high, low = np.full(cc.NORMAL_HEIGHT, -np.inf), np.full(cc.NORMAL_HEIGHT, np.inf)
        np.maximum.at(high, rows, coord)
        np.minimum.at(low, rows, coord)
        valid = filled & np.isfinite(high)
        origins = np.concatenate([last[valid] + 1 - px_per_m * high[valid], first[valid] - px_per_m * low[valid]])
        origin = np.median(origins)
        spread = np.median(np.abs(origins - origin))
        if best is None or spread < best[0]:
            best = (spread, sign, origin)
    return best[1], best[2]


def vertex_normals(vertices, faces):
    face_normals = np.cross(vertices[faces[:, 1]] - vertices[faces[:, 0]], vertices[faces[:, 2]] - vertices[faces[:, 0]])
    normals = np.zeros_like(vertices)
    for k in range(3):
        np.add.at(normals, faces[:, k], face_normals)
    return normals / np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-12)


def outline_constraints(game_mask, target_mask, geometry, skin, view_axis, screen_axis_index):
    vertices, normals, linear, head, free = skin
    px_per_m = cc.NORMAL_HEIGHT / np.ptp(geometry[:, 1])
    top = geometry[:, 1].max()
    sign, origin = screen_axis(game_mask, vertices[~head], top, screen_axis_index, px_per_m)
    target = ccm.aligned(target_mask, game_mask)
    game_distance = ccm.signed_distance(game_mask)
    target_distance = ndimage.gaussian_filter(ccm.signed_distance(target), 0.7)
    grad_row, grad_col = np.gradient(target_distance)
    column = origin + px_per_m * sign * vertices[:, screen_axis_index] - 0.5
    row = (top - vertices[:, 1]) * px_per_m - 0.5
    at = np.stack([row, column])
    inside_frame = (row >= 0) & (row <= game_mask.shape[0] - 1) & (column >= 0) & (column <= game_mask.shape[1] - 1)
    on_outline = inside_frame & (np.abs(ndimage.map_coordinates(game_distance, at, order=1)) < OUTLINE_PX) \
        & (np.abs(normals[:, view_axis]) < OUTLINE_NORMAL) & ~free
    distance = ndimage.map_coordinates(target_distance, at, order=1)
    gradient = np.stack([ndimage.map_coordinates(grad_col, at, order=1), ndimage.map_coordinates(grad_row, at, order=1)], 1)
    length = np.maximum(np.linalg.norm(gradient, axis=1), 1e-6)
    move_px = -np.clip(distance, -MAX_STEP_PX, MAX_STEP_PX)
    direction = np.zeros_like(vertices)
    direction[:, screen_axis_index] = sign * gradient[:, 0] / length
    direction[:, 1] = -gradient[:, 1] / length
    bind_direction = np.einsum("nij,ni->nj", linear, direction)
    outside = inside_frame & ~free & ~on_outline & (distance > OUTSIDE_PX)
    move_px[outside] = -np.minimum(distance[outside] + OUTSIDE_PX, MAX_STEP_PX)
    index = np.nonzero(on_outline | outside)[0]
    return index, bind_direction[index], move_px[index] / px_per_m


def welded(vertices):
    keys = np.round(vertices * 1e5).astype(np.int64)
    _, weld, inverse = np.unique(keys, axis=0, return_index=True, return_inverse=True)
    return weld, inverse.reshape(-1)


def body_vertex_count(build, workdir):
    path = os.path.join(workdir, "bind.obj")
    run_charview(build, GENDERS[0]["archetype"], "--body-obj", path)
    return len(np.loadtxt(path + ".parts"))


def bind_body(build, archetype, workdir, *args):
    path = os.path.join(workdir, "bind.obj")
    run_charview(build, archetype, *args, "--body-obj", path)
    return load_obj(path)[0], path


def bust_tissue(build, workdir):
    archetype = GENDERS[0]["archetype"]
    flat, _ = bind_body(build, archetype, workdir, "--slider", FLAT_CHEST)
    full, _ = bind_body(build, archetype, workdir, "--slider", FULL_CHEST)
    return np.linalg.norm(full - flat, axis=1)


def bind_shape(build, g, offsets, tissue, workdir):
    clean = offsets.copy()
    clean[g] = 0
    write_table(clean)
    archetype = GENDERS[g]["archetype"]
    wall, _ = bind_body(build, archetype, workdir, "--slider", FLAT_CHEST)
    vertices, path = bind_body(build, archetype, workdir)
    write_table(offsets)
    return body_segments.BodyShape(vertices, path + ".bones", path + ".weights", (wall, tissue, GENDERS[g]["bust_ranges"]))


def solve_step(shape, constraints, parameters):
    rows, rhs = [], []
    for vertex, direction, amount, weight in constraints:
        block = sum(sparse.diags(direction[:, k]) @ shape.jacobian[vertex * 3 + k] for k in range(3))
        rows.append(block * np.sqrt(weight))
        rhs.append(amount * np.sqrt(weight))
    a, b = sparse.vstack(rows).toarray(), np.concatenate(rhs)
    d = shape.smoothness()
    system = a.T @ a + SMOOTHNESS * d.T @ d + STILLNESS * np.eye(shape.parameters)
    right = a.T @ b - SMOOTHNESS * d.T @ (d @ parameters) - STILLNESS * parameters
    return np.linalg.solve(system, right)


def fit_step(gender, shape, parameters, build, workdir):
    constraints = []
    for pose_name, view, panel, view_axis, screen_index in FITTED_VIEWS:
        pose = pose_text(gender["poses"][pose_name])
        masks, geometry = render(build, gender["archetype"], pose, workdir)
        vertices, faces, linear, _ = posed_skin(build, gender["archetype"], pose, workdir)
        weld, _ = welded(vertices)
        free = ~shape.core[weld]
        skin = (vertices[weld], vertex_normals(vertices, faces)[weld], linear[weld], np.zeros(len(weld), bool), free)
        target = ccm.consistent(gender["target"], view) if pose_name == "seite" else front_back_reference(gender, view)
        if ccm.facing_right(target) != ccm.facing_right(masks[panel]) and pose_name == "seite":
            target = target[:, ::-1]
        index, direction, amount = outline_constraints(masks[panel], target, geometry, skin, view_axis, screen_index)
        constraints.append((weld[index], direction, amount, VIEW_WEIGHTS[pose_name]))
    return solve_step(shape, constraints, parameters)


def best_side_leans(gender, build, workdir):
    best = {}
    for lean in LEAN_SEARCH:
        masks, _ = render(build, gender["archetype"], pose_text(gender["poses"]["seite"], lean), workdir)
        for view, mask in (("seite_l", masks[1]), ("seite_r", masks[3][:, ::-1])):
            for name, reference in (("Konzept", ccm.concept), ("konsistent", ccm.consistent)):
                score = ccm.iou(reference(gender["target"], view), mask)
                if score > best.get((view, name), (0, 0))[0]:
                    best[(view, name)] = (score, lean)
    return best


def report(iteration, gender, raw, clean):
    print(f"{iteration} {gender['name']} Konzept    " + " ".join(f"{v} {raw[v]:.3f}" for v in VIEWS), flush=True)
    print(f"{iteration} {gender['name']} konsistent " + " ".join(f"{v} {clean[v]:.3f}" for v in VIEWS), flush=True)


def fitted_score(raw, clean):
    reference = raw if FRONT_BACK_REFERENCE == "konzept" else clean
    return (VIEW_WEIGHTS["front"] * reference["front"] + VIEW_WEIGHTS["ruecken"] * reference["ruecken"]
            + VIEW_WEIGHTS["seite"] * 0.5 * (clean["seite_l"] + clean["seite_r"]))


def private_build(build, workdir):
    shutil.copy2(os.path.join(build, "mm_charview"), workdir)
    return workdir


def report_parameters(gender, shape, parameters):
    strongest = np.argsort(-np.abs(parameters))[:8]
    print(f"{gender['name']} staerkste Profile " + " ".join(f"{shape.names[i]} {parameters[i]:+.2f}" for i in strongest), flush=True)
    bust = [i for i, name in enumerate(shape.names) if name.startswith("bust.")]
    print(f"{gender['name']} Brust " + " ".join(f"{shape.names[i]} {parameters[i]:+.2f}" for i in bust), flush=True)


def main():
    global FRONT_BACK_REFERENCE
    iterations = int(sys.argv[2]) if len(sys.argv) > 2 else 6
    FRONT_BACK_REFERENCE = sys.argv[3] if len(sys.argv) > 3 else FRONT_BACK_REFERENCE
    with tempfile.TemporaryDirectory() as workdir:
        build = private_build(sys.argv[1] if len(sys.argv) > 1 else "build", workdir)
        if os.path.exists(TABLE):
            os.remove(TABLE)
        offsets = np.zeros((len(GENDERS), body_vertex_count(build, workdir), 3))
        write_table(offsets)
        tissue = bust_tissue(build, workdir)
        shapes = [bind_shape(build, g, offsets, tissue, workdir) for g in range(len(GENDERS))]
        parameters = [np.zeros(shape.parameters) for shape in shapes]
        best = [(-np.inf, p.copy(), dict(gender["poses"])) for p, gender in zip(parameters, GENDERS)]
        for iteration in range(iterations + 1):
            for g, gender in enumerate(GENDERS):
                if iteration % POSE_SEARCH_EVERY == 0:
                    search_poses(gender, build, workdir)
                    print(f"{iteration} {gender['name']} Posen " + " ".join(f"{k} {pose_text(v)}" for k, v in gender["poses"].items()), flush=True)
                raw, clean = scores(gender, build, workdir)
                report(iteration, gender, raw, clean)
                if fitted_score(raw, clean) > best[g][0]:
                    best[g] = (fitted_score(raw, clean), parameters[g].copy(), dict(gender["poses"]))
                if iteration < iterations:
                    step = fit_step(gender, shapes[g], parameters[g], build, workdir)
                    parameters[g] = shapes[g].clamped(parameters[g] + RELAX * step)
                    offsets[g] = shapes[g].offsets(parameters[g])
            write_table(offsets)
        for g, gender in enumerate(GENDERS):
            parameters[g], gender["poses"] = best[g][1], best[g][2]
            offsets[g] = shapes[g].offsets(parameters[g])
            print(f"beste {gender['name']} Posen " + " ".join(f"{k} {pose_text(v)}" for k, v in gender["poses"].items()), flush=True)
            report_parameters(gender, shapes[g], parameters[g])
        write_table(offsets)
        for gender in GENDERS:
            for (view, name), (score, lean) in sorted(best_side_leans(gender, build, workdir).items()):
                print(f"{gender['name']} {view} {name} {score:.3f} mit Neigung {lean:g}")


if __name__ == "__main__":
    main()
