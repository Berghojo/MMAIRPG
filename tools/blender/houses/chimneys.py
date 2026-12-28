"""The chimney stack of every house style (chimney.glb): weathered base, panelled shaft, corbelled head, two pots.

    masonry    stone string course and weathered cap, clay pots (brick, baroque, civic, palace, residence, minster)
    timber     tie band, iron cap, one pot under a rain hat (harbor, rural)
    soot       iron angles and straps, tall iron pots
    slum       rusty straps, a patch plate and a hatted stovepipe
    aether     brass hoops and gauge, domed cowls (science, atoxic)

Outer footprint 1.20 x 0.96 m, pot rims at 3.36..3.44 m (the engine's smoke starts there).

Run: python -I tools/blender/houses/chimneys.py   (MM_PREVIEW=<dir> adds renders)
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from house_kit import FRONT, Mesh, box, face, frustum, kit, turned, write_pieces  # noqa: E402

BASE_X, BASE_Z, BASE_TOP, SHOULDER = 0.52, 0.40, 0.52, 0.68
SHAFT_X, SHAFT_Z = 0.44, 0.32
CAP_X, CAP_Z, CAP_FOOT, CAP_LIP = 0.60, 0.48, 2.55, 2.70
CAP_TOP = 2.88
POT_X = 0.24
RIM_FOOT, TOP = 3.36, 3.44
POT_SIDES = 8
IRON_SIDES = 6

KINDS = {"brick": "masonry", "baroque": "masonry", "civic": "masonry", "palace": "masonry", "residence": "masonry", "minster": "masonry",
         "harbor": "timber", "rural": "timber", "soot": "soot", "slum": "slum", "science": "aether", "atoxic": "aether"}


def ring(m, mat, half_x, half_z, y0, y1, faces="xXyYzZ"):
    box(m, mat, -half_x, half_x, y0, y1, -half_z, half_z, faces)


def stack(m, brick):
    ring(m, brick, BASE_X, BASE_Z, 0.0, BASE_TOP, "xXzZ")
    frustum(m, brick, (-BASE_X, BASE_X, BASE_TOP, -BASE_Z, BASE_Z), (-SHAFT_X, SHAFT_X, SHOULDER, -SHAFT_Z, SHAFT_Z), cap=False)
    ring(m, brick, SHAFT_X, SHAFT_Z, SHOULDER, 2.30, "xXzZ")
    ring(m, "iron", BASE_X + 0.025, BASE_Z + 0.025, 0.46, 0.55, "xXYzZ")


def panels(m, brick):
    """Proud corner strips front and back, so each face carries a sunk flue panel."""
    for z0, z1, faces in ((SHAFT_Z, SHAFT_Z + 0.045, "xXyZ"), (-SHAFT_Z - 0.045, -SHAFT_Z, "xXyz")):
        for x0 in (-SHAFT_X, SHAFT_X - 0.15):
            box(m, brick, x0, x0 + 0.15, SHOULDER, 2.14, z0, z1, faces)
        box(m, brick, -SHAFT_X + 0.15, SHAFT_X - 0.15, 1.96, 2.14, z0, z1, "y" + faces[-1])


def head(m, brick, cap):
    ring(m, brick, SHAFT_X + 0.045, SHAFT_Z + 0.045, 2.14, 2.30, "xXyzZ")
    ring(m, brick, SHAFT_X + 0.08, SHAFT_Z + 0.08, 2.30, 2.43, "xXyzZ")
    ring(m, brick, SHAFT_X + 0.12, SHAFT_Z + 0.12, 2.43, CAP_FOOT, "xXyzZ")
    ring(m, cap, CAP_X, CAP_Z, CAP_FOOT, CAP_LIP)
    frustum(m, cap, (-CAP_X + 0.05, CAP_X - 0.05, CAP_LIP, -CAP_Z + 0.05, CAP_Z - 0.05), (-0.46, 0.46, CAP_TOP, -0.24, 0.24))


def rim(m, x, radius, sides=POT_SIDES):
    turned(m, "brass", x, 0.0, [(radius - 0.025, RIM_FOOT), (radius, RIM_FOOT + 0.02), (radius, TOP)], sides)


def clay_pot(m, mat, x):
    turned(m, mat, x, 0.0, [(0.155, CAP_TOP - 0.02), (0.155, 2.97), (0.115, 3.01), (0.092, RIM_FOOT)], POT_SIDES, cap=False)
    rim(m, x, 0.135)


def hatted_pipe(m, x, mat, hat):
    """Pipe under a conical rain hat standing on two stays."""
    turned(m, mat, x, 0.0, [(0.12, CAP_TOP - 0.02), (0.09, 2.98), (0.09, 3.22), (0.11, 3.22), (0.11, 3.26)], POT_SIDES)
    for dx in (-0.09, 0.07):
        box(m, mat, x + dx, x + dx + 0.02, 3.26, 3.34, -0.01, 0.01, "xXzZ")
    turned(m, hat, x, 0.0, [(0.19, 3.32), (0.19, RIM_FOOT - 0.01), (0.0, TOP)], POT_SIDES, cap=False)
    turned(m, hat, x, 0.0, [(0.0, 3.315), (0.19, 3.32)], POT_SIDES, cap=False)


def masonry(m, brick, trim):
    stack(m, brick)
    panels(m, brick)
    ring(m, trim, SHAFT_X + 0.08, SHAFT_Z + 0.08, 1.50, 1.62)
    head(m, brick, trim)
    for x in (-POT_X, POT_X):
        clay_pot(m, "brick_red", x)


def timber(m, brick, trim):
    stack(m, brick)
    panels(m, brick)
    ring(m, trim, SHAFT_X + 0.07, SHAFT_Z + 0.07, 1.48, 1.64)
    for x in (-0.27, 0.27):
        box(m, "iron", x - 0.035, x + 0.035, 1.50, 1.62, SHAFT_Z + 0.07, SHAFT_Z + 0.095, "xXyYZ")
    head(m, brick, "iron")
    clay_pot(m, "brick_red", -POT_X)
    hatted_pipe(m, POT_X, "brick_red", "iron")


def soot(m, brick, trim):
    stack(m, brick)
    for sx in (-1, 1):
        for sz in (-1, 1):
            x, z = sx * SHAFT_X, sz * SHAFT_Z
            box(m, "iron", x - 0.035, x + 0.035, SHOULDER, 2.14, z - 0.035, z + 0.035, "xXzZ")
    for y in (0.98, 1.55, 2.02):
        ring(m, "iron", SHAFT_X + 0.055, SHAFT_Z + 0.055, y, y + 0.08)
    head(m, brick, "iron")
    for x in (-POT_X, POT_X):
        turned(m, "iron", x, 0.0, [(0.16, CAP_TOP - 0.02), (0.11, 3.02), (0.095, 3.14), (0.12, 3.16), (0.12, 3.20), (0.095, 3.22),
                                   (0.095, RIM_FOOT)], IRON_SIDES, cap=False)
        rim(m, x, 0.13, sides=IRON_SIDES)


def slum(m, brick, trim):
    stack(m, brick)
    for y, tilt in ((1.02, 0.03), (1.74, -0.02)):
        ring(m, trim, SHAFT_X + 0.035, SHAFT_Z + 0.035, y + tilt, y + 0.09 + tilt)
    face(m, trim, ((-0.30, 1.18, SHAFT_Z + 0.02), (0.14, 1.22, SHAFT_Z + 0.02), (0.11, 1.62, SHAFT_Z + 0.02), (-0.33, 1.58, SHAFT_Z + 0.02)), FRONT)
    for x, y in ((-0.27, 1.22), (0.09, 1.25), (0.07, 1.57), (-0.29, 1.53)):
        box(m, "iron", x, x + 0.035, y, y + 0.035, SHAFT_Z + 0.02, SHAFT_Z + 0.045, "xXyYZ")
    head(m, brick, trim)
    clay_pot(m, "brick_red", -POT_X)
    hatted_pipe(m, POT_X, "iron", trim)


def aether(m, brick, trim):
    stack(m, brick)
    panels(m, brick)
    for y in (1.02, 1.56, 2.02):
        ring(m, trim, SHAFT_X + 0.06, SHAFT_Z + 0.06, y, y + 0.07)
    z = SHAFT_Z + 0.06
    for radius, z0, z1, mat in ((0.15, SHAFT_Z, z + 0.01, trim), (0.11, z, z + 0.025, "iron")):
        dial = [(radius * dx, 1.32 + radius * dy) for dx, dy in ((0.38, 0.92), (-0.38, 0.92), (-0.92, 0.38), (-0.92, -0.38),
                                                                (-0.38, -0.92), (0.38, -0.92), (0.92, -0.38), (0.92, 0.38))]
        face(m, mat, [(x, y, z1) for x, y in dial], FRONT)
        for (ax, ay), (bx, by) in zip(dial, dial[1:] + dial[:1]):
            face(m, mat, ((ax, ay, z0), (bx, by, z0), (bx, by, z1), (ax, ay, z1)), (ax + bx, ay + by - 2.64, 0))
    head(m, brick, "iron")
    ring(m, trim, CAP_X - 0.02, CAP_Z - 0.02, CAP_LIP, CAP_LIP + 0.04, "xXYzZ")
    for x in (-POT_X, POT_X):
        turned(m, "iron", x, 0.0, [(0.14, CAP_TOP - 0.02), (0.095, 3.0), (0.095, 3.20)], IRON_SIDES, cap=False)
        turned(m, trim, x, 0.0, [(0.13, 3.20), (0.13, 3.24), (0.10, 3.31), (0.045, 3.35)], IRON_SIDES)
        rim(m, x, 0.06, sides=IRON_SIDES)


BUILDERS = {"masonry": masonry, "timber": timber, "soot": soot, "slum": slum, "aether": aether}


def chimney(style):
    spec = kit.STYLES[style]
    m = Mesh()
    brick = spec["wall"] if spec["wall"].startswith("brick") else "brick_red"
    BUILDERS[KINDS[style]](m, brick, spec["trim"])
    return m


def main():
    write_pieces({(style, "chimney"): chimney(style) for style in (sys.argv[1:] or KINDS)})


if __name__ == "__main__":
    main()
