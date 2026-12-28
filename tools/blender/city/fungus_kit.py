"""Mushrooms with a wavy rim, lit gills and curved stalks."""

import math

import foliage_kit as fk
from mathutils import Vector

CAP_ROWS = 6
SPOTS = ((0.35, 0.0, 0.16), (0.52, 2.1, 0.12), (0.62, 3.9, 0.14), (0.74, 1.2, 0.09), (0.70, 5.2, 0.11), (0.48, 5.0, 0.08), (0.82, 2.9, 0.08))


def mushroom(piece, foot, top, radius, height, stalk, segs=24, lean=(0.0, 0.0), phase=0.0, spots=5):
    """A stalk from `foot` that bends up to `top` and carries a cap."""
    foot, top = Vector(foot), Vector(top)
    way = top - foot
    knee = foot + way * 0.45 + Vector((-way.y, way.x, 0.0)) * 0.12 - Vector((way.x, way.y, 0.0)) * 0.22
    fk.limb(piece, "bark_soot", [foot, foot + (knee - foot) * 0.35, knee, foot + way * 0.78, top + Vector((0, 0, height * 0.25))],
            [stalk * 1.55, stalk * 1.08, stalk * 0.92, stalk * 0.80, stalk * 1.05], segs=9)
    skirt = foot + way * 0.80
    piece.lathe("fungus_cap", tuple(skirt), [(stalk * 0.80, stalk * 0.45), (stalk * 1.45, 0.0), (stalk * 1.75, -stalk * 0.35), (stalk * 0.80, stalk * 0.25)], segs=12)

    def place(share, angle, lift):
        wave = 1.0 + 0.055 * math.sin(5 * angle + phase) * share ** 3 + 0.03 * math.sin(3 * angle - phase) * share ** 2
        x, y = math.cos(angle) * radius * share * wave, math.sin(angle) * radius * share * wave
        return top + Vector((x, y, lift + 0.05 * radius * math.sin(4 * angle + phase * 2) * share ** 4 + lean[0] * x + lean[1] * y))

    bm = piece._bm("fungus_cap")
    rows = [(math.sin(math.pi / 2 * k / CAP_ROWS) ** 0.92, height * math.cos(math.pi / 2 * k / CAP_ROWS)) for k in range(1, CAP_ROWS + 1)]
    rows += [(1.01, -0.05 * radius), (0.93, -0.09 * radius), (0.55, 0.02 * radius), (stalk / radius, 0.10 * height)]
    peak = bm.verts.new(place(0.0, 0.0, height))
    rings = [[bm.verts.new(place(share, math.tau * k / segs, lift)) for k in range(segs)] for share, lift in rows]
    for k in range(segs):
        bm.faces.new((peak, rings[0][k], rings[0][(k + 1) % segs])).smooth = True
    for upper, lower in zip(rings[:-1], rings[1:]):
        for k in range(segs):
            n = (k + 1) % segs
            bm.faces.new((upper[k], lower[k], lower[n], upper[n])).smooth = True

    pale, lit = piece._bm("fungus_cap"), piece._bm("fungus_glow")
    for k in range(segs):
        glow = pale if k % 4 else lit
        angle = math.tau * (k + 0.5) / segs
        gill = [place(0.92, angle, -0.085 * radius), place(0.55, angle, -0.10 * radius), place(1.3 * stalk / radius, angle, -0.02 * radius),
                place(1.3 * stalk / radius, angle, 0.09 * height), place(0.55, angle, 0.03 * radius)]
        glow.faces.new([glow.verts.new(q) for q in gill])
    for share, angle, size in SPOTS[:spots]:
        lift = height * math.sqrt(max(0.0, 1.0 - share ** 2.15))
        at = place(share, angle + phase, lift)
        flat = 0.45
        piece.dome("fungus_glow", (at.x, at.y, at.z - size * radius * 0.25), size * radius, size * radius * flat, segs=7, rings=2)
