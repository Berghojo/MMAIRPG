"""The ten heads of docs/concept/koepfe_{frauen,maenner}.png and the hairstyles that go with them, written for the engine.

    python -I tools/blender/heads/heads.py [name ...]      (Blender's Python module, see CLAUDE.md)

writes assets/models/heads/<name>.mmh and, without names or with `paint`, the painting of all faces head_paint.rgba
(bake: README.md next to this file)."""
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]

import numpy as np  # noqa: E402

import borrowed_heads as b  # noqa: E402
import carved as c  # noqa: E402
import carved_automatons as a  # noqa: E402
import carved_dwarves as d  # noqa: E402
import carved_faces as f  # noqa: E402
import carved_ratfolk as r  # noqa: E402
import carved_styles as s  # noqa: E402
import civil  # noqa: E402
import elf_circlet_hair  # noqa: E402
import imported_hair as i  # noqa: E402

OUTPUT = os.path.join(HERE, "..", "..", "..", "assets", "models", "heads")
SKIN, TRIM, METAL, EYES, GLOW, HAIR, FLESH, LIPS = 0, 5, 4, 6, 7, 8, 9, 10
FIXED, FACE, BEARD, EYE, TAIL, UPPER_LID, LOWER_LID, MOUTH = range(8)
BODY_SEAM = -38.0
SKIN_TRIANGLES = (32000, 2600, 420)
HAIR_TRIANGLES = (28000, 2400, 380)
PART_TRIANGLES = (5000, 360, 60)
SCALP_TRIANGLES = 2000
CLOSE_UP_CREASES = 0.45
IMPORTED = ("hair_tousled",)
CAST_STEPS = (1, 3, 6)
EDGE_REACH = 2.5
LID_SHADE = (71.0, 127.0)
LID_TONE, LID_TONE_WOMAN = (0.60, 0.46, 0.43), (0.40, 0.27, 0.28)
HUMAN_IRIS, WOMAN_IRIS, RAT_IRIS = 0.80, 1.04, 0.74

HEADS = {
    "human_f": dict(chin=b.HUMAN_WOMAN.chin(), look=b.HUMAN_WOMAN, skin=c.human_woman, paint=c.paint_human_woman, eye=b.HUMAN_WOMAN.ball(), lids=c.WOMAN_LIDS, mouth=b.HUMAN_WOMAN.mouth()),
    "human_m": dict(chin=b.HUMAN_MAN.chin(), look=b.HUMAN_MAN, skin=c.human_man, paint=c.paint_human_man, eye=b.HUMAN_MAN.ball(), lids=c.MAN_LIDS, mouth=b.HUMAN_MAN.mouth()),
    "elf_f": dict(chin=b.ELF_WOMAN.chin(), look=b.ELF_WOMAN, skin=c.elf_woman, paint=c.paint_elf_woman, eye=b.ELF_WOMAN.ball(), lids=c.ELF_WOMAN_LIDS, mouth=b.ELF_WOMAN.mouth()),
    "elf_m": dict(chin=b.ELF_MAN.chin(), look=b.ELF_MAN, skin=c.elf_man, paint=c.paint_elf_man, eye=b.ELF_MAN.ball(), lids=c.ELF_MAN_LIDS, mouth=b.ELF_MAN.mouth()),
    "dwarf_f": dict(chin=b.DWARF_WOMAN.chin(), look=b.DWARF_WOMAN, skin=d.dwarf_woman, paint=d.paint_dwarf_woman, eye=b.DWARF_WOMAN.ball(), lids=d.WOMAN_LIDS, mouth=b.DWARF_WOMAN.mouth()),
    "dwarf_m": dict(chin=b.DWARF_MAN.chin(), look=b.DWARF_MAN, skin=d.dwarf_man, paint=d.paint_dwarf_man, eye=b.DWARF_MAN.ball(), lids=d.MAN_LIDS, mouth=b.DWARF_MAN.mouth(), parts=[(HAIR, FACE, d.bushy_brows)]),
    "rat_f": dict(chin=36, skin=r.rat_woman, paint=r.paint_rat_woman, eye=r.EYE, lids=r.WOMAN_LIDS, mouth=(-19, 26), iris=RAT_IRIS, on_body=False,
                  parts=[(FLESH, FIXED, r.pink_parts), (FLESH, FIXED, r.nose_tip), (LIPS, FIXED, r.teeth), (LIPS, FIXED, r.whiskers)]),
    "rat_m": dict(chin=36, skin=r.rat_man, paint=r.paint_rat_man, eye=r.EYE, lids=r.MAN_LIDS, mouth=(-19, 26), iris=RAT_IRIS, on_body=False,
                  parts=[(FLESH, FIXED, r.pink_parts), (FLESH, FIXED, r.nose_tip), (LIPS, FIXED, r.teeth), (LIPS, FIXED, r.whiskers)]),
    "automaton_f": dict(chin=77, skin=a.mask_head, parts=[(METAL, FIXED, a.neck_works), (EYES, FIXED, a.eyes_almond)]),
    "automaton_m": dict(chin=77, skin=a.plated_head, parts=[(METAL, FIXED, a.neck_works), (EYES, FIXED, a.eyes_almond)]),
}
HAIRSTYLES = {
    "hair_high_tail": [(HAIR, TAIL, c.hair_ponytail_high)],
    "hair_combed_back": [(HAIR, FIXED, c.hair_combed_back)],
    "hair_half_up": [(HAIR, TAIL, elf_circlet_hair.hair), (METAL, FIXED, elf_circlet_hair.circlet), (GLOW, FIXED, elf_circlet_hair.stone)],
    "hair_long_swept": [(HAIR, TAIL, c.hair_long_swept)],
    "hair_parted_braids": [(HAIR, TAIL, d.hair_parted_braids), (TRIM, TAIL, d.rings_woman)],
    "hair_slicked_mane": [(HAIR, TAIL, d.hair_slicked_mane)],
    "hair_tuft_tail": [(HAIR, TAIL, r.hair_tuft_tail)],
    "hair_cropped": [(HAIR, FIXED, s.hair_cropped)],
    "hair_bob": [(HAIR, FIXED, s.hair_bob)],
    "hair_bun": [(HAIR, FIXED, s.hair_bun)],
    "hair_crest": [(HAIR, FIXED, s.hair_crest)],
    "hair_loose": [(HAIR, TAIL, elf_circlet_hair.hair)],
    "hair_tousled": [(HAIR, FIXED, i.tousled)],
    "hair_tousled_hat": [(HAIR, FIXED, i.tousled_under_hat)],
    "beard_goatee": [(HAIR, BEARD, s.beard_goatee)],
    "beard_moustache": [(HAIR, BEARD, s.beard_moustache)],
    "beard_trimmed": [(HAIR, BEARD, c.beard_trimmed)],
    "beard_braided": [(HAIR, BEARD, d.beard_braided), (TRIM, BEARD, d.rings_man)],
}
civil.register(HEADS, HAIRSTYLES)
PAINT_LAYERS = [name for name, head in HEADS.items() if "paint" in head]
FACES = f.heads(HEADS)
HEADS.update(FACES)
FACE_NAMES = list(FACES)
PAINT_SIZE, FACES_PER_LAYER, GUTTER = 1024, 4, 8
FACE_CELL = PAINT_SIZE // FACES_PER_LAYER


def whole(clay):
    """The cast surface of both halves; half blocks are cut in the middle and mirrored with a shared seam."""
    points, faces = clay.cast()
    if clay.low[0] < -20:
        return points, faces
    if clay.low[0] < 0:
        faces = faces[(points[faces][:, :, 0] > -clay.cell * 1.05).all(1) & (points[faces][:, :, 0] > 0).any(1)]
        points[:, 0] = np.maximum(points[:, 0], 0)
    used = np.unique(faces)
    index = np.full(len(points), -1)
    index[used] = np.arange(len(used))
    points, faces = points[used], index[faces]
    twin = np.where(points[:, 0] > 1e-6, np.cumsum(points[:, 0] > 1e-6) - 1 + len(points), np.arange(len(points)))
    other = points[points[:, 0] > 1e-6] * (-1, 1, 1)
    faces = np.concatenate([faces, twin[faces][:, ::-1]])
    distinct = (faces[:, 0] != faces[:, 1]) & (faces[:, 1] != faces[:, 2]) & (faces[:, 0] != faces[:, 2])
    points = np.concatenate([points, other])
    inside_the_seam = (np.abs(points[faces][:, :, 0]) < 1e-6).all(1)
    return points, faces[distinct & ~inside_the_seam]


def thinned(points, faces, triangles):
    import bpy
    if len(faces) <= triangles:
        return points, faces
    mesh = bpy.data.meshes.new("cast")
    mesh.from_pydata(points.tolist(), [], faces.tolist())
    thing = bpy.data.objects.new("cast", mesh)
    bpy.context.scene.collection.objects.link(thing)
    modifier = thing.modifiers.new("thin", "DECIMATE")
    modifier.ratio = triangles / len(faces)
    result = thing.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    result.calc_loop_triangles()
    out = np.zeros(len(result.vertices) * 3)
    result.vertices.foreach_get("co", out)
    corners = np.zeros(len(result.loop_triangles) * 3, int)
    result.loop_triangles.foreach_get("vertices", corners)
    bpy.data.objects.remove(thing)
    return out.reshape(-1, 3), corners.reshape(-1, 3)


def without_crumbs(points, faces, least=16):
    """Leaves out pieces of only a few triangles, which thin tips break into on the clay's grid."""
    parent = np.arange(len(points))
    while True:
        lowest = parent[faces].min(axis=1)
        before = parent.copy()
        for corner in range(3):
            np.minimum.at(parent, faces[:, corner], lowest)
        parent = parent[parent]
        if (parent == before).all():
            break
    piece = parent[faces[:, 0]]
    faces = faces[np.bincount(piece, minlength=len(points))[piece] >= least]
    used = np.unique(faces)
    index = np.full(len(points), -1)
    index[used] = np.arange(len(used))
    return points[used], index[faces]


def on_block(clay, points):
    """Points as the block sees them: half blocks only know the left side."""
    return points if clay.low[0] < -20 else points * np.where(points[:, :1] < 0, (-1, 1, 1), (1, 1, 1))


def surface(clay, points):
    seen = on_block(clay, points)
    normals = clay.gradient(seen, 0.9)
    normals /= np.maximum(np.linalg.norm(normals, axis=1), 1e-6)[:, None]
    if clay.low[0] >= -20:
        normals[:, 0] *= np.where(points[:, 0] < 0, -1, 1)
    return normals, clay.edges(seen, EDGE_REACH)


WIDER = 1.10
VOLUME, SMOOTH_VOLUME = 0.7, 0.25
FULLEST = 20.0


class Proportion:
    """The heads are carved narrow with a short lower face; this brings them to the measurements of the sheets."""

    def __init__(self, name):
        self.skull = None
        if name.startswith("hair"):
            self.skull = civil.skull_of(name) or (d.SKULL if name in ("hair_parted_braids", "hair_slicked_mane") else c.ELF_SKULL if name in ("hair_half_up", "hair_loose", "hair_long_swept") else c.HUMAN_SKULL)
            self.rows = ((0, 0), (1, 0))
            self.volume = 0.0 if name in IMPORTED else SMOOTH_VOLUME if name in ("hair_combed_back", "hair_long_swept", "hair_slicked_mane") or name.removesuffix("_hat") in civil.SMOOTH else VOLUME
            return
        name = {"beard_braided": "dwarf_m"}.get(name, name)
        name = "human_m" if name.startswith("beard") else name
        self.head = f.measured(HEADS[name])
        self.rows = ((0, 0), (1, 0))

    def __call__(self, points):
        if self.skull is not None:
            points = self.fuller(points)
        heights, drop = zip(*self.rows)
        front = np.clip(1 + (points[:, 2] + 22) / 106, 0, 1)
        return np.stack([points[:, 0] * WIDER, points[:, 1] + np.interp(points[:, 1], heights, drop) * front, points[:, 2]], axis=1)

    def fuller(self, points):
        """Locks stand off the skull further than carved, the hairline stays where it is."""
        way = points - c.HEAD_MIDDLE
        length = np.maximum(np.linalg.norm(way, axis=1), 1e-6)
        on_skull = np.array([np.linalg.norm(self.skull.onto(p, 0.0) - c.HEAD_MIDDLE) for p in points])
        above = np.clip(length - on_skull - 4.0, 0, FULLEST)
        lying = np.clip((points[:, 1] + 20) / 40, 0, 1)
        return points + way / length[:, None] * (above * self.volume * lying)[:, None]


SHEET_PROPORTIONS = None


def reshaped(warp, points, normals):
    """The points moved by `warp` and their normals turned with them."""
    step = 0.25
    jacobian = np.stack([(warp(points + step * axis) - warp(points - step * axis)) / (2 * step) for axis in np.eye(3)], axis=2)
    turned = np.linalg.solve(np.transpose(jacobian, (0, 2, 1)), normals[..., None])[..., 0]
    return warp(points), turned / np.maximum(np.linalg.norm(turned, axis=1), 1e-6)[:, None]


def packed(points, normals, uv, edge, faces, jaw=0.0, warp=None):
    if warp:
        points, normals = reshaped(warp, points, normals)
    if SHEET_PROPORTIONS:
        points = SHEET_PROPORTIONS(points)
        normals = normals / (WIDER, 1, 1)
        normals = normals / np.maximum(np.linalg.norm(normals, axis=1), 1e-6)[:, None]
    count = len(points)
    vertices = np.zeros(count, dtype=[("p", "<i2", 3), ("n", "i1", 3), ("e", "i1"), ("uv", "<f4", 2), ("jaw", "u1")])
    vertices["p"] = np.clip(np.round(points * 100), -32767, 32767)
    vertices["n"] = np.round(np.clip(normals, -1, 1) * 127)
    vertices["e"] = np.round(np.clip(edge, -1, 1) * 127)
    vertices["uv"] = uv
    vertices["jaw"] = np.round(np.clip(jaw, 0, 1) * 255)
    return struct.pack("<I", count) + vertices.tobytes() + struct.pack("<I", faces.size) + faces.astype("<u4").tobytes()


def ramp(low, high, x):
    t = np.clip((x - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def lip_line(head, x):
    corner_y, corner_x = head["mouth"]
    middle = head["mouth"][0] + 0.6
    return np.interp(np.abs(x), (0, 10, corner_x), (middle, middle, corner_y))


def seam_chin(head):
    """Where the line of the neck seam starts below the face (HeadPlacement::chin)."""
    if "look" not in head:
        return head["chin"]
    return head["chin"] + b.SEAM_BELOW_CHIN + (b.SHORTER_CHIN if head["look"].gentle else 0.0)


def above_jaw_line(head, points):
    """Height over the line from chin to ear, as HeadPlacement::aboveJawLine."""
    return points[:, 1] + seam_chin(head) - (seam_chin(head) - 20) / 106 * (-points[:, 2] - 22)


def jaw_share(head, points):
    """How much of the jaw's turn each point follows: all of the chin and the lower lip, none above the lip line."""
    if "mouth" not in head:
        return np.zeros(len(points))
    below = lip_line(head, points[:, 0]) - points[:, 1]
    beside = ramp(0.95, 1.9, np.abs(points[:, 0]) / head["mouth"][1])
    lips_apart = 0.02 if head.get("on_body", True) else 9
    blend = lips_apart + 24 * beside
    front = ramp(-104, -62, points[:, 2])
    throat = ramp(-16, 4, above_jaw_line(head, points))
    return ramp(-blend, blend, below) * front * throat


def cut_open(head, points, faces, mouth):
    """Trims the neck straight along the seam and parts the lips: both lips get their own edge along the lip line."""
    import bmesh
    import bpy
    mesh = bpy.data.meshes.new("head")
    mesh.from_pydata(points.tolist(), [], faces.tolist())
    edit = bmesh.new()
    edit.from_mesh(mesh)
    everything = lambda: [*edit.verts, *edit.edges, *edit.faces]
    slope = (seam_chin(head) - 20) / 106
    if head.get("on_body", True):
        bmesh.ops.bisect_plane(edit, geom=everything(), plane_co=(0, BODY_SEAM - seam_chin(head) - 22 * slope, 0), plane_no=(0, -1, -slope), clear_outer=True)
    if mouth:
        half = head["mouth"][1]
        near = lambda v: abs(v.co.x) < half + 6 and v.co.z > -44 and abs(v.co.y - head["mouth"][0]) < 14
        for v in edit.verts:
            v.co.y -= lip_line(head, v.co.x)
        around = [f for f in edit.faces if any(abs(v.co.x) < half + 1 and v.co.z > -40 for v in f.verts)]
        around += list({e for f in around for e in f.edges}) + list({v for f in around for v in f.verts})
        cut = bmesh.ops.bisect_plane(edit, geom=around, dist=0.15, plane_co=(0, 0, 0), plane_no=(0, 1, 0))
        line = [e for e in cut["geom_cut"] if isinstance(e, bmesh.types.BMEdge) and all(abs(v.co.x) < half - 0.5 for v in e.verts)]
        for v in edit.verts:
            v.co.y += lip_line(head, v.co.x)
        assert line and near(line[0].verts[0]), "no lip line found"
        bmesh.ops.split_edges(edit, edges=line)
    bmesh.ops.triangulate(edit, faces=edit.faces)
    edit.verts.index_update()
    middle_y = {}
    for f in edit.faces:
        for v in f.verts:
            middle_y.setdefault(v.index, []).append(f.calc_center_median().y)
    p = np.array([v.co for v in edit.verts])
    f = np.array([[v.index for v in face.verts] for face in edit.faces])
    lower = np.array([np.mean(middle_y.get(k, [0])) < p[k, 1] for k in range(len(p))])
    on_line = (np.abs(p[:, 1] - lip_line(head, p[:, 0])) < 0.3) & (np.abs(p[:, 0]) < head["mouth"][1]) & (p[:, 2] > -44) if mouth else np.zeros(len(p), bool)
    jaw_points = p.copy()
    jaw_points[on_line, 1] += np.where(lower[on_line], -1, 1)
    used = np.unique(f)
    index = np.full(len(p), -1)
    index[used] = np.arange(len(used))
    edit.free()
    return p[used], index[f], jaw_points[used]


def eye_warp(head):
    return head["shape"].rigid if "shape" in head else None


def skin_warp(head):
    return head.get("shape") if head else None


def lid_parts(head, blank, ink, shade):
    """Eyelids: patches of a sphere just above the eyeball that rest inside the brow and the cheek and turn over the eye."""
    (x, y, z), radius = head["eye"]
    upper, lower = head["lids"]
    angle = lambda v: math.asin(max(-0.97, min(0.97, v / radius)))
    inner, outer = angle(upper[0][0] - x) - 0.22, angle(upper[-1][0] - x) + 0.22
    top, bottom = angle(max(p[1] for p in upper) - y), angle(min(p[1] for p in lower) - y)
    out = []
    for purpose, start, end, size in ((UPPER_LID, top + 0.05, top + 0.05 + 1.15 * (top - bottom), 1.075), (LOWER_LID, bottom - 0.05, bottom - 0.05 - 0.75 * (top - bottom), 1.055)):
        part = struct.pack("<II", SKIN, purpose)
        for across, up in ((32, 16), (8, 4), (2, 1)):
            rim = start + (0.17 if purpose == UPPER_LID else 0.07) * (end - start)
            pieces = [(np.linspace(start, rim, 2), ink if purpose == UPPER_LID else blank), (np.linspace(rim, end, up + 1), shade if purpose == UPPER_LID else blank)]
            points, ways, uvs, faces = [], [], [], []
            for heights, uv in pieces:
                a, b = np.meshgrid(np.linspace(inner, outer, across + 1), heights)
                way = np.stack([np.sin(a), np.sin(b) * np.cos(a), np.cos(b) * np.cos(a)], -1).reshape(-1, 3)
                first = sum(map(len, points))
                at = lambda i, k: first + i * (across + 1) + k
                quads = [(at(i, k), at(i, k + 1), at(i + 1, k + 1), at(i + 1, k)) for i in range(len(heights) - 1) for k in range(across)]
                faces += [t for q in quads for t in ((q[0], q[1], q[2]), (q[0], q[2], q[3]))]
                points.append(way * radius * size + (x, y, z)), ways.append(way), uvs.append(np.tile(uv, (len(way), 1)))
            points, way, uv, faces = np.concatenate(points), np.concatenate(ways), np.concatenate(uvs), np.array(faces)
            if purpose == LOWER_LID:
                faces = faces[:, ::-1]
            flip = np.array((-1, 1, 1))
            part += packed(np.concatenate([points, points * flip]), np.concatenate([way, way * flip]), np.tile(uv, (2, 1)), np.zeros(2 * len(points)),
                           np.concatenate([faces, faces[:, ::-1] + len(points)]), warp=eye_warp(head))
        out.append(part)
    return out


def mouth_part(head):
    """The dark behind the lips."""
    y, half = head["mouth"]
    part = struct.pack("<II", SKIN, MOUTH)
    for rings, spokes in ((10, 32), (4, 10), (2, 6)):
        tilt = np.linspace(0, math.pi / 2, rings + 1)[1:]
        turn = np.arange(spokes) * 2 * math.pi / spokes
        way = np.concatenate([[(0, 0, 1)], np.stack([np.sin(tilt)[:, None] * np.cos(turn), np.sin(tilt)[:, None] * np.sin(turn), np.cos(tilt)[:, None] * np.ones(spokes)], -1).reshape(-1, 3)])
        at = lambda ring, k: 1 + ring * spokes + k % spokes
        faces = [(0, at(0, k), at(0, k + 1)) for k in range(spokes)]
        for ring in range(rings - 1):
            for k in range(spokes):
                faces += [(at(ring, k), at(ring + 1, k), at(ring + 1, k + 1)), (at(ring, k), at(ring + 1, k + 1), at(ring, k + 1))]
        points = way * (half * 0.86, 10, 12) + (0, y - 4, -41)
        part += packed(points, way, np.full((len(points), 2), (2.995, 0.5)), np.zeros(len(points)), np.array(faces), warp=skin_warp(head))
    return part


def cast_within(clay, lod, budget, blurs):
    """The cast thinned to the budget; where its holes stop the thinning, a softer clay closes them."""
    for blur in blurs:
        source = clay.copy() if blur else clay
        if blur:
            source.soften(blur)
        points, faces = thinned(*whole(source if lod == 0 else source.coarse(CAST_STEPS[lod])), budget)
        if len(faces) <= budget * 1.1:
            break
    return points, faces


def close_up(clay, budget):
    """An imported hairstyle as its maker modelled it, on a thin scalp cap."""
    cap, cap_faces = thinned(*whole(clay.scalp), SCALP_TRIANGLES)
    locks, lock_faces = thinned(*clay.locks_close_up, budget - len(cap_faces))
    return (np.concatenate([cap, locks]), np.concatenate([cap_faces, lock_faces + len(cap)]),
            np.concatenate([surface(clay.scalp, cap)[0], i.smooth_normals(locks, lock_faces)]))


def modelled_part(slot, purpose, clay, budgets, uv_of=None, head=None, blurs=(0,)):
    out = struct.pack("<II", slot, purpose)
    report = []
    for lod, budget in enumerate(budgets):
        if lod == 0 and hasattr(clay, "locks_close_up"):
            p, f, normals = close_up(clay, budget)
            out += packed(p, normals, np.zeros((len(p), 2)), CLOSE_UP_CREASES * surface(clay, p)[1], f)
            report.append(len(f))
            continue
        p, f = cast_within(clay, lod, budget, blurs)
        p, f = without_crumbs(p, f) if slot == HAIR else (p, f)
        for_jaw = p
        if slot == SKIN and purpose == FACE and "mouth" in head:
            p, f, for_jaw = cut_open(head, p, f, head.get("on_body", True) and lod < 2)
        normals, edge = surface(clay, p)
        uv = uv_of(p) if uv_of else np.zeros((len(p), 2))
        out += packed(p, normals, uv, edge, f, jaw_share(head, for_jaw) if head else 0.0, skin_warp(head))
        report.append(len(f))
    return out, report


def eye_part(eye, iris, warp=None):
    centre, radius = np.array(eye[0], float), eye[1]
    out = struct.pack("<II", EYES, EYE)
    for rings, spokes in ((18, 48), (5, 14), (2, 8)):
        tilt = np.linspace(0, math.radians(82), rings + 1)[1:]
        turn = np.arange(spokes) * 2 * math.pi / spokes
        way = np.concatenate([[(0, 0, 1)], np.stack([np.sin(tilt)[:, None] * np.cos(turn), np.sin(tilt)[:, None] * np.sin(turn),
                                                     np.cos(tilt)[:, None] * np.ones(spokes)], -1).reshape(-1, 3)])
        at = lambda ring, k: 1 + ring * spokes + k % spokes
        faces = [(0, at(0, k), at(0, k + 1)) for k in range(spokes)]
        for ring in range(rings - 1):
            for k in range(spokes):
                faces += [(at(ring, k), at(ring + 1, k), at(ring + 1, k + 1)), (at(ring, k), at(ring + 1, k + 1), at(ring, k + 1))]
        faces = np.array(faces)
        points = np.concatenate([way * radius + centre, way * radius + centre * (-1, 1, 1)])
        out += packed(points, np.concatenate([way, way]), np.concatenate([way, way])[:, :2] * iris, np.zeros(len(points)),
                      np.concatenate([faces, faces + len(way)]), warp=warp)
    return out


def face_measures(head):
    """Eye opening as angles seen from the eyeball, jaw, mouth and brow: what the living face moves around."""
    if "lids" not in head:
        return [0.0] * 17 + [seam_chin(head)]
    (x, y, z), radius = head["eye"]
    upper, lower = head["lids"]
    angle = lambda v: math.asin(max(-0.97, min(0.97, v / radius)))
    inner, outer = angle(upper[0][0] - x), angle(upper[-1][0] - x)
    top, bottom = angle(max(p[1] for p in upper) - y), angle(min(p[1] for p in lower) - y)
    mouth_y, mouth_half = head["mouth"]
    if SHEET_PROPORTIONS:
        x, mouth_half = x * WIDER, mouth_half * WIDER
        mouth_y = SHEET_PROPORTIONS(np.array([(0.0, mouth_y, -22.0)]))[0, 1]
    return [1.0, x, y, z, radius, (inner + outer) / 2, (outer - inner) / 2, top, bottom, 4.0, -112.0, mouth_y, -14.0, mouth_half, 34.0, y + 17.0, -20.0, seam_chin(head)]


def write(name, measures, parts):
    os.makedirs(OUTPUT, exist_ok=True)
    with open(os.path.join(OUTPUT, name + ".mmh"), "wb") as file:
        file.write(b"MMHD" + struct.pack("<II18f", 2, len(parts), *measures) + b"".join(parts))


def use_proportions(name):
    global SHEET_PROPORTIONS
    SHEET_PROPORTIONS = None if name.startswith(("rat", "automaton", "auto_", "mane_r_", "hair_tuft", "paint")) else Proportion(name)


def paint_place(name):
    """Paint layer of a head and where its canvas starts and ends across that layer."""
    if name in FACES:
        layer, column = divmod(FACE_NAMES.index(name), FACES_PER_LAYER)
        left = (column * FACE_CELL + GUTTER) / PAINT_SIZE
        return len(PAINT_LAYERS) + layer, left, (FACE_CELL - 2 * GUTTER) / PAINT_SIZE
    return PAINT_LAYERS.index(name), 0.0, 1.0


def iris_of(head):
    """Higher is smaller: a woman's larger eyeball carries an iris of ordinary size, with white around it."""
    return head.get("iris", WOMAN_IRIS if "look" in head and head["look"].gentle else HUMAN_IRIS)


def export_head(name):
    head = HEADS[name]
    painted = "paint" in head
    layer, left, width = paint_place(name) if painted else (0, 0.0, 1.0)
    from front_paint import BACK, HIGH, LOW, FrontPaint
    canvas = FrontPaint() if painted else None

    def on_canvas(points):
        uv = head["look"].canvas_place(canvas, points) if "look" in head else canvas.uv(points)
        if "shape" in head and head["shape"].ratfolk:
            uv[:, 1] = np.where(points[:, 2] < BACK, np.clip((points[:, 1] - LOW) / (HIGH - LOW), 0, 1), uv[:, 1])
        return np.stack([2 + 2 * layer + left + width * uv[:, 0], 1 - uv[:, 1]], axis=1)

    skin, report = modelled_part(SKIN, FACE, head["skin"](), head.get("budgets", SKIN_TRIANGLES), on_canvas if painted else None, head, civil.blurs(name))
    parts = [skin]
    if "lids" in head:
        parts.append(eye_part(head["eye"], iris_of(head), eye_warp(head)))
        parts += lid_parts(head, *on_canvas(np.array([(0.0, 0.0, -150.0), (*head.get("inked", head["lids"])[0][2], 0.0), (*LID_SHADE, 0.0)])))
        if head.get("on_body", True):
            parts.append(mouth_part(head))
    for slot, purpose, clay, *budgets in head.get("parts", []):
        parts.append(modelled_part(slot, purpose, clay(), *(budgets or [PART_TRIANGLES]), None, head, civil.blurs(name))[0])
    write(name, face_measures(f.measured(head)), parts)
    print(name, report)


def export_hair(name):
    built = [modelled_part(slot, purpose, clay(), HAIR_TRIANGLES if slot == HAIR else PART_TRIANGLES,
                           None, HEADS["dwarf_m" if name == "beard_braided" else "human_m"] if purpose == BEARD else None, civil.blurs(name)) for slot, purpose, clay in HAIRSTYLES[name]]
    measures = [0.0] * 18
    if name.startswith("beard"):
        measures = [0.0] + face_measures(SHEET_PROPORTIONS.head)[1:]
    write(name, measures, [part for part, _ in built])
    print(name, [report for _, report in built])


def painted_canvas(name, size):
    """rgb: skin multiplier x 0.5 (sRGB coded), a: brows."""
    from PIL import Image
    canvas = HEADS[name]["paint"]()
    canvas.lay_toned_brows()
    if not name.startswith("rat"):
        man = "_m" in name
        canvas.deepen(HEADS[name]["eye"][0][1], -HEADS[name]["look"].painted[0], 0.8 if man else 0.45)
        canvas.enliven(HEADS[name]["lids"], HEADS[name]["eye"][0][1], not man)
        canvas.clear_edge()
    canvas.tint(canvas.shape([(66, 122), (76, 122), (76, 131), (66, 131)], 0.3), LID_TONE_WOMAN if name in ("human_f", "elf_f", "dwarf_f") or name[:-2] in ("human_f", "elf_f", "dwarf_f") else LID_TONE)
    colour = np.clip(canvas.colour * 0.5, 0, 1) ** (1 / 2.2)
    layer = np.dstack([colour, np.clip(canvas.hair, 0, 1)])
    return np.dstack([np.asarray(Image.fromarray(layer[..., k].astype(np.float32)).resize(size, Image.BICUBIC)) for k in range(4)])


def face_layer(names):
    """The faces of one layer side by side, each with its edge repeated into a gutter against bleeding."""
    cells = [np.pad(painted_canvas(name, (FACE_CELL - 2 * GUTTER, PAINT_SIZE)), ((0, 0), (GUTTER, GUTTER), (0, 0)), mode="edge") for name in names]
    cells += [np.full((PAINT_SIZE, FACE_CELL, 4), 0.0)] * (FACES_PER_LAYER - len(cells))
    return np.hstack(cells)


def export_paint():
    """One layer per base head, then the further faces FACES_PER_LAYER to a layer."""
    size = (PAINT_SIZE, PAINT_SIZE)
    layers = [painted_canvas(name, size) for name in PAINT_LAYERS]
    layers += [face_layer(FACE_NAMES[i:i + FACES_PER_LAYER]) for i in range(0, len(FACE_NAMES), FACES_PER_LAYER)]
    data = (np.clip(np.stack(layers), 0, 1) * 255 + 0.5).astype(np.uint8)
    with open(os.path.join(OUTPUT, "head_paint.rgba"), "wb") as file:
        file.write(b"MMRA" + struct.pack("<III", size[0], size[1], len(layers)) + data.tobytes())


def main(names):
    import bpy
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for name in names or [*HEADS, *HAIRSTYLES, "paint"]:
        use_proportions(name)
        if name == "paint":
            export_paint()
        elif name in HEADS:
            export_head(name)
        else:
            export_hair(name)


if __name__ == "__main__":
    main(sys.argv[1:])
