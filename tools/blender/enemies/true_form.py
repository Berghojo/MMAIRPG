"""What the bosses borrow from the titans: garments that fell in the cloth solver and hands posed on the bones of the CC0 sculpt.

The titans' tools work Z up, front towards -Y; here everything is Y up, front towards +Z, in metres of a human.
"""
import math
import os
import sys

import bmesh
import bpy  # noqa: F401
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "titans"))
import sculpted_hand  # noqa: E402
import titan_kit  # noqa: E402
from sculpted_face import face_reach  # noqa: E402
from titan_gauntlet import iron_hand as jointed_hand  # noqa: E402
from titan_settle import HUMAN, hang  # noqa: E402

LEFT, RIGHT = "l", "r"
HEAD_HEIGHT = 0.222
FOLD_WIDTH, CALM = 0.16, 8
LAP = 0.008
FAR_HAND = 260


def fallen(shape, depth, closed=False, inside=None, **options):
    """`shape(u, v)` after it hung in the wind-still cloth solver; `depth` is how deep its folds get in metres."""

    def titan(u, v):
        q = shape(u, v)
        return (q[0] / HUMAN, -q[2] / HUMAN, q[1] / HUMAN)

    if inside is not None:
        options["centre"] = (inside[0] / HUMAN, -inside[2] / HUMAN, inside[1] / HUMAN)
    settled = hang(titan, depth / HUMAN, closed=closed, tube=FOLD_WIDTH / HUMAN, calm=CALM, **options)

    def hung(u, v):
        x, y, z = settled(u, v)
        return Vector((x * HUMAN, z * HUMAN, -y * HUMAN))

    return hung


def hand_frame(fig, length):
    """Turns the frame of the sculpted hand (fingers -Z, palm +X, thumb -Y) into the figure's left hand."""
    wrist, r = Vector(fig.joints["hand_l"]), fig.rot["hand_l"]
    down, inward = (r @ Vector((0, -1, 0))).normalized(), r @ Vector((-1, 0, 0))
    inward = (inward - down * inward.dot(down)).normalized()
    front = down.cross(inward)
    front = front if front.z > 0 else -front
    return Matrix.Translation(wrist) @ Matrix((inward, -front, -down)).transposed().to_4x4() @ Matrix.Scale(length, 4)


def wear(fig, bm, material, frame, side, max_lod=2, far=False):
    m = frame if side == LEFT else Matrix.Diagonal((-1, 1, 1, 1)) @ frame
    bm.transform(m)
    if m.determinant() < 0:
        bmesh.ops.reverse_faces(bm, faces=list(bm.faces))
    fig.add(bm, material, f"hand_{side}", max_lod=max_lod, far=far)


def iron_gauntlet(fig, length, curl, plate, trim, core, side, spread=0.03, thumb=0.35, stout=1.12):
    """The titans' jointed iron hand at human size. Its many small plates cannot be thinned out, so the farther levels show the plain sculpted hand."""
    finer, titan_kit.FINER = titan_kit.FINER, 1
    piece = titan_kit.Titan("hand")
    jointed_hand(piece, plate, trim, core, 1.0, curl, spread, thumb, stout)
    titan_kit.FINER = finer
    for material, bm in piece.parts.items():
        wear(fig, bm, material, hand_frame(fig, length), side, max_lod=0)
    wear(fig, cut_down(skin_of_hand(curl, spread, thumb, stout), FAR_HAND), plate, hand_frame(fig, length), side, far=True)


def skin_of_hand(curl, spread, thumb, wide):
    points, faces, *_ = sculpted_hand.posed(curl, spread, thumb, 0)
    bm = bmesh.new()
    made = [bm.verts.new((q[0] * wide, q[1] * wide, q[2])) for q in points]
    for a, b, c in faces:
        bm.faces.new((made[a], made[b], made[c]))
    return bm


def cut_down(bm, triangles):
    """The same shape with about that many triangles."""
    mesh = bpy.data.meshes.new("far hand")
    bm.to_mesh(mesh)
    obj = bpy.data.objects.new("far hand", mesh)
    bpy.context.scene.collection.objects.link(obj)
    fewer = obj.modifiers.new("cut", "DECIMATE")
    fewer.ratio = min(1.0, triangles / len(mesh.polygons))
    seen = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    bm.clear()
    bm.from_mesh(seen)
    bpy.data.objects.remove(obj, do_unlink=True)
    return bm


def bare_hand(fig, length, curl, material, side, spread=0.03, thumb=0.35, wide=1.0):
    """The sculpted hand itself; `wide` broadens it without making it longer."""
    wear(fig, skin_of_hand(curl, spread, thumb, wide), material, hand_frame(fig, length), side)


def grip_in_palm(fig, length):
    """Where a shaft lies in the closed left hand."""
    return hand_frame(fig, length) @ Vector((0.175, 0.0, -0.54))


def hung_between(columns, depth, inside, nu, nv):
    """The garment whose cut is given as columns of points, after it fell: surface(u, v) -> (point, normal) and a grid fine enough for its folds."""
    wide, high = len(columns) - 1, len(columns[0]) - 1

    def cut(u, v):
        x, y = min(max(u, 0.0), 1.0) * wide, min(max(v, 0.0), 1.0) * high
        i, j = min(int(x), wide - 1), min(int(y), high - 1)
        return columns[i][j].lerp(columns[i + 1][j], x - i).lerp(columns[i][j + 1].lerp(columns[i + 1][j + 1], x - i), y - j)

    shape = fallen(cut, depth, inside=inside, held=0.05, holds=0.03)

    def surface(u, v):
        e = 0.01
        p = shape(u, v)
        n = (shape(min(u + e, 1), v) - shape(max(u - e, 0), v)).cross(shape(u, min(v + e, 1)) - shape(u, max(v - e, 0)))
        n = n.normalized() if n.length > 1e-9 else (p - inside).normalized()
        away = Vector((p.x - inside.x, 0, p.z - inside.z))
        return p, n if n.dot(away) > 0 else -n

    return surface, max(nu, min(48, round(nu * 1.4))), max(nv, 20)


def part_of(surface, start, end, above):
    """The panel of a garment between two shares of its width; one that lies `above` its neighbours laps over them at the seams."""

    def panel(u, v):
        p, n = surface(start + (end - start) * u, v)
        return p + n * (LAP if above else 0.0), n

    return panel


def face_relief(a, v):
    """How far brow, nose and cheekbones of the CC0 head stand out of its egg, in metres; v runs from the brow line down to the chin."""
    share = 0.80 - 0.80 * v
    return HEAD_HEIGHT * (face_reach(a, share, 2, 1.5) - face_reach(a, share, 9, 1.0))
