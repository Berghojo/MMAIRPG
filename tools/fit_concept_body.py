#!/usr/bin/env python3
"""Fits the human silhouette corrective (assets/human/concept_fit.mhc) to the Schuetze concept masks.

    uv run -q --with numpy --with pillow --with scipy python -I tools/fit_concept_body.py build [iterations] [konzept|konsistent]

Per body the skeleton is set from the proportion targets, not fitted (GENDERS "skeleton": shoulder joints moved inwards in
metres, arm length scale; docs/concept/PIPELINE.md, "Proportionen": the sheet foreshortens the arms in front and back, and the IoU of
thin arms is too weak a signal). The shape only changes through smooth
cross-section profiles per segment (tools/body_segments.py: width outwards and
inwards, depth forwards and backwards along the torso, neck and limbs) and bounded muscle masses on top of them
(tools/body_masses.py), so the surface stays fold-free. The bust is kept
out of the torso cross-sections: they are evaluated on the chest wall (the body with the chest slider at 0), the tissue on
top rides along and has its own size, lift, firmness and inward parameters (body_segments.BustRegion; the region is where
MakeHuman's cup targets add tissue, the female archetype rendered with the chest slider at 0 and 255). Front and back
are fitted to the raw sheet masks ("konzept", default) or the consistent ones, the side to the consistent side
(docs/concept/masks/*_konsistent.png, tools/consistent_concept_masks.py). Per iteration and body: render the
turnaround masks with mm_charview (each view in its pose from docs/concept/targets.json, a private copy of the binary) and export
the posed skin with its skinning per vertex; every segment vertex on the rendered outline (normal across the view)
gets a constraint to move along the outline normal onto the concept outline, every one projecting outside the concept
to move inside. The views are weighted (VIEW_WEIGHTS: the front matters most, then the sides, then the back). A
least-squares solve for the profile parameters (constraints mapped through each vertex's linear skinning into bind
space, second differences along each profile as smoothness) gives the step; the parameters with the best weighted IoU
are kept. The torso side walls then move until the rendered front widths meet the proportion targets (tools/torso_widths.py,
percent of stature by height below the crown: a smooth waist-to-hip line instead of the sheet's pinched waist), the female
rear contour moves onto its target and the waist gains depth until its girth ratio to the hip is in the researched range
(tools/rear_contour.py), and the offsets are relaxed round the armpits. Writes "MMCF", u32 version 3, u32 vertex count, then per body (female, male) the float3 head translation
(zero), float shoulder inset (metres), float arm length scale and a float3 offset per HumanBody::body vertex (metres,
bind space).
"""
import json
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
import body_masses
import body_segments
import consistent_concept_masks as ccm
import bust_form
import rear_contour
import torso_widths
import trunk_contour

TABLE = os.path.join(ROOT, "assets", "human", "concept_fit.mhc")
SIZE = 768
VIEWS = ["front", "seite_l", "ruecken", "seite_r"]
GENDERS = [
    {"name": "w", "target": "schuetze_koerper_w", "archetype": 4,
     "skeleton": [0.0, 1.0], "torso_widths": torso_widths.FEMININE_WIDTHS,
     "bust_ranges": body_segments.BUST_RANGES, "mass_ranges": body_masses.FEMININE_RANGES, "feminine": True},
    {"name": "m", "target": "schuetze_koerper_m", "archetype": 0,
     "skeleton": [0.054, 0.975], "torso_widths": torso_widths.MASCULINE_WIDTHS,
     "bust_ranges": body_segments.PEC_RANGES, "mass_ranges": body_masses.MASCULINE_RANGES, "feminine": False},
]
TARGETS_FILE = os.path.join(ROOT, "docs", "concept", "targets.json")
POSE_ARGUMENTS = (("--armwinkel", 43.0), ("--beinwinkel", 2.9), ("--armvor", 0.0), ("--neigung", 0.0))
FITTED_VIEWS = [("front", 0, 2, 0), ("ruecken", 2, 2, 0), ("seite_r", 1, 0, 2)]
OUTLINE_PX = 1.5
OUTLINE_NORMAL = 0.35
OUTSIDE_PX = 0.5
MAX_STEP_PX = 12.0
SMOOTHNESS = 0.5
STILLNESS = 0.01
RELAX = 0.7
FRONT_BACK_REFERENCE = "konzept"
VIEW_WEIGHTS = {"front": 1.0, "seite_r": 0.7, "ruecken": 0.4}
WIDTH_PASSES = 12
WIDTH_RELAX = 0.8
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


def view_poses(target_name):
    targets = {target["name"]: target for target in json.load(open(TARGETS_FILE))["targets"]}
    poses = {}
    for view in targets[target_name]["views"]:
        tokens = view.get("args", "").split()
        given = dict(zip(tokens[::2], tokens[1::2]))
        poses[view["view"]] = [float(given.get(key, default)) for key, default in POSE_ARGUMENTS]
    return poses


def pose_text(pose):
    arm, leg, forward, lean = pose
    return f"{arm:g},{leg:g},{forward:g},0,{lean:g}"


def scores(gender, build, workdir):
    game = {}
    for view in VIEWS:
        panels, _ = render(build, gender["archetype"], pose_text(gender["poses"][view]), workdir)
        game[view] = panels[3][:, ::-1] if view == "seite_r" else panels[VIEWS.index(view)]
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
    faces = load_obj(path)[1]
    parts = np.loadtxt(path + ".parts")
    write_table(offsets)
    return body_segments.BodyShape(vertices, path + ".bones", path + ".weights", (wall, tissue, GENDERS[g]["bust_ranges"]),
                                   (faces, parts, GENDERS[g]["mass_ranges"], GENDERS[g]["feminine"]))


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
    for view, panel, view_axis, screen_index in FITTED_VIEWS:
        pose = pose_text(gender["poses"][view])
        masks, geometry = render(build, gender["archetype"], pose, workdir)
        vertices, faces, linear, _ = posed_skin(build, gender["archetype"], pose, workdir)
        weld, _ = welded(vertices)
        free = ~shape.core[weld]
        skin = (vertices[weld], vertex_normals(vertices, faces)[weld], linear[weld], np.zeros(len(weld), bool), free)
        is_side = view == "seite_r"
        target = ccm.consistent(gender["target"], view) if is_side else front_back_reference(gender, view)
        if is_side and ccm.facing_right(target) != ccm.facing_right(masks[panel]):
            target = target[:, ::-1]
        index, direction, amount = outline_constraints(masks[panel], target, geometry, skin, view_axis, screen_index)
        constraints.append((weld[index], direction, amount, VIEW_WEIGHTS[view]))
    return solve_step(shape, constraints, parameters)


def report(iteration, gender, raw, clean):
    print(f"{iteration} {gender['name']} Konzept    " + " ".join(f"{v} {raw[v]:.3f}" for v in VIEWS), flush=True)
    print(f"{iteration} {gender['name']} konsistent " + " ".join(f"{v} {clean[v]:.3f}" for v in VIEWS), flush=True)


def fitted_score(raw, clean):
    return (VIEW_WEIGHTS["front"] * raw["front"] + VIEW_WEIGHTS["ruecken"] * raw["ruecken"]
            + VIEW_WEIGHTS["seite_r"] * 0.5 * (clean["seite_l"] + clean["seite_r"]))


def private_build(build, workdir):
    shutil.copy2(os.path.join(build, "mm_charview"), workdir)
    return workdir


def report_parameters(gender, shape, parameters):
    strongest = np.argsort(-np.abs(parameters))[:8]
    print(f"{gender['name']} staerkste Profile " + " ".join(f"{shape.names[i]} {parameters[i]:+.2f}" for i in strongest), flush=True)
    bust = [i for i, name in enumerate(shape.names) if name.startswith("bust.")]
    print(f"{gender['name']} Brust " + " ".join(f"{shape.names[i]} {parameters[i]:+.2f}" for i in bust), flush=True)
    if shape.masses is not None:
        masses = range(shape.mass_first, shape.parameters)
        print(f"{gender['name']} Massen (cm) " + " ".join(f"{shape.names[i]} {parameters[i] * 10:+.1f}" for i in masses), flush=True)


def front_render(build, gender, workdir):
    return render(build, gender["archetype"], pose_text(gender["poses"]["front"]), workdir)


def side_masks(build, gender, workdir):
    left = render(build, gender["archetype"], pose_text(gender["poses"]["seite_l"]), workdir)[0][1]
    right = render(build, gender["archetype"], pose_text(gender["poses"]["seite_r"]), workdir)[0][3]
    return left, right


class TorsoShaper:
    def __init__(self, g, offsets, tissue, build, workdir):
        self.g, self.offsets, self.build, self.workdir = g, offsets, build, workdir
        self.gender = GENDERS[g]
        write_table(offsets)
        vertices, path = bind_body(build, self.gender["archetype"], workdir)
        faces = load_obj(path)[1]
        parts = np.loadtxt(path + ".parts")
        joints = {name: position for name, (_, position) in body_segments.load_rig(path + ".bones").items()}
        feminine = self.gender["feminine"]
        breast_tissue = tissue if feminine else np.zeros(len(vertices))
        geometry = front_render(build, self.gender, workdir)[1]
        self.crown, self.stature = geometry[:, 1].max(), np.ptp(geometry[:, 1])
        self.flanks = torso_widths.FlankField(vertices, faces, parts, np.zeros(len(vertices)))
        self.armpits = body_masses.ArmpitRelaxer(vertices, faces, parts, breast_tissue)
        self.form = None
        if feminine:
            flat = bind_body(build, self.gender["archetype"], workdir, "--slider", FLAT_CHEST)[0]
            self.form = rear_contour.FeminineForm(vertices, flat, faces, parts, breast_tissue, joints, self.crown, self.stature)
        self.unfitted = vertices - offsets[g]
        self.relaxed_fit = self.armpits.relaxed(offsets[g])
        self.widths = self.gender["torso_widths"]
        self.wall_limit = torso_widths.wall_limits(feminine, len(self.widths))
        self.width_change = np.zeros(len(self.widths))
        if self.form:
            self.measure_chest_wall()

    def measure_chest_wall(self):
        self.offsets[self.g] = self.armpits.unfolded(self.unfitted, self.relaxed_fit + self.form.offsets())
        write_table(self.offsets)
        self.form.bust.start_from_wall(self.side_contours()[0])

    def side_contours(self):
        rows = []
        for view in ("seite_l", "seite_r"):
            points, faces, _, parts = posed_skin(self.build, self.gender["archetype"], pose_text(self.gender["poses"][view]), self.workdir)
            rows.append(trunk_contour.contours(points, faces, parts, self.crown, self.stature, self.form.contour_levels()))
        front, rear = np.mean(rows, 0)
        return self.form.split_contours(front, rear)

    def step(self):
        masks, _ = front_render(self.build, self.gender, self.workdir)
        error = torso_widths.correction_step(torso_widths.width_error(masks[0], self.widths), self.width_change, self.wall_limit)
        step = WIDTH_RELAX * error / 100 * self.stature / 2
        self.width_change = np.clip(self.width_change - step, -self.wall_limit, self.wall_limit)
        shaped = self.flanks.offsets(self.width_change, self.widths, self.crown, self.stature)
        if self.form:
            self.form.update(masks[0], side_masks(self.build, self.gender, self.workdir), *self.side_contours())
            shaped = shaped + self.form.offsets()
        self.offsets[self.g] = self.armpits.unfolded(self.unfitted, self.relaxed_fit + shaped)
        write_table(self.offsets)

    def report(self):
        front = front_render(self.build, self.gender, self.workdir)[0][0]
        error = torso_widths.width_error(front, self.widths)
        print(f"{self.gender['name']} Rumpfbreite Abweichung " + " ".join(f"{value:+.1f}" for value in error), flush=True)
        if self.form:
            chest, rear = self.side_contours()
            wanted = np.array([bust_form.FEMININE_BUST_CONTOUR[level] for level in self.form.bust_levels])
            print(f"{self.gender['name']} Brustkontur Abweichung " + " ".join(f"{value:+.1f}" for value in chest - wanted), flush=True)
            print(f"{self.gender['name']} Gesaesskontur Abweichung " + " ".join(f"{value:+.1f}" for value in rear_contour.rear_error(rear)), flush=True)
            sides = side_masks(self.build, self.gender, self.workdir)
            print(f"{self.gender['name']} Taille/Huefte {torso_widths.waist_to_hip(front, sides):.3f}, "
                  f"Tiefe Taille {100 * self.form.depth_scale:+.1f} %, Brustkuppel {100 * self.form.bust.dome_height:.1f} cm", flush=True)


def shape_torso_widths(g, offsets, tissue, build, workdir):
    shaper = TorsoShaper(g, offsets, tissue, build, workdir)
    for _ in range(WIDTH_PASSES):
        shaper.step()
    shaper.report()


def main():
    global FRONT_BACK_REFERENCE
    iterations = int(sys.argv[2]) if len(sys.argv) > 2 else 6
    FRONT_BACK_REFERENCE = sys.argv[3] if len(sys.argv) > 3 else FRONT_BACK_REFERENCE
    for gender in GENDERS:
        gender["poses"] = view_poses(gender["target"])
    with tempfile.TemporaryDirectory() as workdir:
        build = private_build(sys.argv[1] if len(sys.argv) > 1 else "build", workdir)
        if os.path.exists(TABLE):
            os.remove(TABLE)
        offsets = np.zeros((len(GENDERS), body_vertex_count(build, workdir), 3))
        write_table(offsets)
        tissue = bust_tissue(build, workdir)
        shapes = [bind_shape(build, g, offsets, tissue, workdir) for g in range(len(GENDERS))]
        parameters = [shape.clamped(np.zeros(shape.parameters)) for shape in shapes]
        for g, shape in enumerate(shapes):
            offsets[g] = shape.offsets(parameters[g])
        write_table(offsets)
        best = [(-np.inf, p.copy()) for p in parameters]
        for iteration in range(iterations + 1):
            for g, gender in enumerate(GENDERS):
                raw, clean = scores(gender, build, workdir)
                report(iteration, gender, raw, clean)
                if fitted_score(raw, clean) > best[g][0]:
                    best[g] = (fitted_score(raw, clean), parameters[g].copy())
                if iteration < iterations:
                    step = fit_step(gender, shapes[g], parameters[g], build, workdir)
                    parameters[g] = shapes[g].clamped(parameters[g] + RELAX * step)
                    offsets[g] = shapes[g].offsets(parameters[g])
            write_table(offsets)
        for g, gender in enumerate(GENDERS):
            parameters[g] = best[g][1]
            offsets[g] = shapes[g].offsets(parameters[g])
            report_parameters(gender, shapes[g], parameters[g])
        for g in range(len(GENDERS)):
            shape_torso_widths(g, offsets, tissue, build, workdir)
        write_table(offsets)


if __name__ == "__main__":
    main()
