"""The open cut of the women's class armour, shared by all sets: an armoured top that ends below the bust, a belt low on the
hips over short trousers, bare midriff, upper arms and thighs, long gloves and leggings that end above the knee.
Skin shows directly beside the armour: there is no undershirt and there are no thin shoulder straps, they look like underwear; the lining behind the chest plate and the shorts keep it closed."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from set_kit import DENSITY, Limb, Trunk, both, buckle, embroidery, fields, hexagon, merge, mirrored_cells, reduced, refined, rim
from mm_garment import across, fitted, keep_above, keep_below, panel

TOP_HEM = 1.238
TOP_HEM_BAND = 0.026
TOP_NECKLINE = 1.326
CHEST_BRIDGE = 0.020
CLOSE_FIT = 0.45
GLOVE_TOP = 0.14
SHORTS_HEM = 0.796
SHORTS_ABOVE_BELT = 0.018
LEGGING_TOP = 0.70
PLATED_LEGGING_TOP = 0.52
SKIRT_OPENING = 0.42
TOP_REGION = ("spine", "chest", "neck", "shoulder")


def wears_open_cut(g):
    return g.gender == "f"


class CloseTrunk(Trunk):
    """Chest plates of the open cut lie close to the body and follow it, instead of standing off and spanning the chest."""

    def __init__(self, ref):
        super().__init__(ref, 1.25, ("pelvis", "spine", "chest"), CHEST_BRIDGE)

    def point(self, y, angle, ease):
        return super().point(y, angle, ease * CLOSE_FIT)


def chest_trunk(g):
    return CloseTrunk(g.ref) if wears_open_cut(g) else Trunk(g.ref, 1.25, ("pelvis", "spine", "chest"), 0.06)


def lining(ref):
    """The closed layer under the chest plate, hidden behind it: skin shows above and below."""
    band = [keep_above(TOP_HEM), keep_below(TOP_NECKLINE)]
    return fitted(ref, {"spine": band, "chest": band}, lambda p, base: 0.006, snap=0.035)


def armoured_top(g, fit, trim="TRIM"):
    top = lining(g.ref)
    under_bust = Trunk(g.ref, 1.25, ("spine", "chest"))
    for lod in (0, 1, 2):
        g.soft(lod, "lining", "LEATHER", reduced(top, DENSITY * fit.coat), TOP_REGION)
        g.soft(lod, "top_band", trim, under_bust.band(lambda a: TOP_HEM + TOP_HEM_BAND / 2 - 0.004, TOP_HEM_BAND, 0.009, 0.006), ("spine", "chest"))
    back_armour(g)
    waist_armour(g, fit)


BACK_FIELDS = mirrored_cells([[(0.05, 0.20), (0.20, 0.20), (0.20, 0.82), (0.05, 0.82)], [(0.24, 0.20), (0.46, 0.14), (0.46, 0.82), (0.24, 0.82)]])


def back_armour(g):
    """The back of the top is a plate as well; its upper edge falls to a point between the shoulder blades."""
    trunk, region = Trunk(g.ref, 1.25, ("spine", "chest")), ("spine", "chest")
    shares = np.linspace(-1.0, 1.0, 29)
    grid = np.array([[trunk.point(y - high * 0.010 * max(1.0 - abs(s) / 0.40, 0.0), np.pi + s * 1.95, 0.012) for s in shares]
                     for (y, high) in refined([(TOP_NECKLINE + 0.004, 1.0), (1.285, 0.45), (TOP_HEM + 0.010, 0.0)], 4)])
    for lod in (0, 1):
        g.soft(lod, "back_plate", "METAL", panel(grid, 0.006, trunk.outward), region)
        g.soft(lod, "back_fields", "METAL", fields(grid, BACK_FIELDS, trunk.outward, 0.005, 0.008), region)
        g.soft(lod, "back_rim", "TRIM", rim(grid, 0.008, trunk.outward, ("top",), 0.003, 0.006), region)


FLANK_FIELDS = [[(0.14, 0.10), (0.86, 0.10), (0.84, 0.40), (0.16, 0.40)], [(0.18, 0.50), (0.82, 0.50), (0.84, 0.88), (0.16, 0.88)]]
"""One half of the filigree on the bare waist (across, down); its lines run from the flank plates to the middle."""
WAIST_FILIGREE = ([(0.02, 0.10), (0.20, 0.26), (0.38, 0.30), (0.50, 0.22)], [(0.04, 0.55), (0.20, 0.44), (0.36, 0.46), (0.50, 0.62)], [(0.02, 0.92), (0.16, 0.74), (0.30, 0.72), (0.34, 0.82), (0.27, 0.87)])


def waist_armour(g, fit):
    """The open corset: a plate drawn in at each flank and fine metal lines across the bare waist to a stone in the middle."""
    trunk = Trunk(g.ref, 1.10, ("pelvis", "spine", "chest"))
    region = ("pelvis", "spine", "chest")
    top, low = TOP_HEM + 0.004, fit.waist + 0.036
    middle = (top + low) / 2
    flank = np.array([[trunk.point(y, a, 0.012) for a in np.linspace(a0, a1, 13)] for y, a0, a1 in refined([(top, 0.78, 2.45), (middle, 1.18, 2.05), (low, 0.86, 2.30)], 5)])
    belly = np.array([[trunk.point(y, a, 0.004) for a in np.linspace(-half, half, 25)] for y, half in refined([(top, 0.84), (middle, 1.22), (low, 0.92)], 5)])
    lines = [line if side else [(1.0 - u, v) for u, v in line] for line in WAIST_FILIGREE for side in (0, 1)]
    for lod in (0, 1, 2):
        g.soft(lod, "flank", "METAL", both(panel(flank, 0.007, trunk.outward)), region)
        if lod == 2:
            continue
        g.soft(lod, "flank_fields", "METAL", both(fields(flank, FLANK_FIELDS, trunk.outward, 0.005, 0.008)), region)
        g.soft(lod, "flank_rim", "TRIM", both(rim(flank, 0.007, trunk.outward, ("first", "last"), 0.003, 0.006)), region)
        g.soft(lod, "filigree", "TRIM", embroidery(belly, lines, 0.0085, trunk.outward, 0.006), region)
        if lod == 0:
            g.soft(lod, "filigree_mount", "TRIM", hexagon(trunk.frame(middle + 0.018, 0.0, 0.007), 0.013, 0.022, 0.006), region)
            g.soft(lod, "filigree_stone", "GLOW", hexagon(trunk.frame(middle + 0.018, 0.0, 0.012), 0.007, 0.013, 0.005), region)


def hip_armour(g, fit):
    """Plates over the shorts: a pointed one in front and one that sweeps over each hip."""
    trunk = Trunk(g.ref, 1.0)
    front = np.array([[trunk.point(y, a, 0.018) for a in np.linspace(-half, half, 13)] for y, half in refined([(fit.waist - 0.02, 0.70), (0.93, 0.50), (0.865, 0.16)], 4)])
    side = np.array([[trunk.point(y - 0.030 * s, a, 0.018) for s, a in zip(np.linspace(0.0, 1.0, 13), np.linspace(a0, a1, 13))] for y, a0, a1 in refined([(fit.waist - 0.02, 0.82, 2.50), (0.93, 0.80, 2.45), (0.870, 1.10, 2.20)], 4)])
    for lod in (0, 1):
        g.soft(lod, "hip_front", "METAL", panel(front, 0.008, trunk.outward), ("pelvis", "spine"))
        g.soft(lod, "hip_side", "METAL", both(panel(side, 0.008, trunk.outward)), ("pelvis", "spine", "thigh"))
        g.soft(lod, "hip_fields", "METAL", merge(fields(front, mirrored_cells([[(0.12, 0.12), (0.46, 0.12), (0.46, 0.86), (0.20, 0.80)]]), trunk.outward, 0.005, 0.008),
                                                 both(fields(side, [[(0.10, 0.14), (0.46, 0.14), (0.46, 0.84), (0.14, 0.84)], [(0.54, 0.14), (0.90, 0.14), (0.86, 0.84), (0.54, 0.84)]], trunk.outward, 0.005, 0.008))), ("pelvis", "spine", "thigh"))
        g.soft(lod, "hip_rim", "TRIM", merge(rim(front, 0.008, trunk.outward, ("first", "last", "bottom"), 0.003, 0.006), both(rim(side, 0.008, trunk.outward, ("first", "last", "bottom"), 0.003, 0.006))), ("pelvis", "spine", "thigh"))


def thigh_armour(g, legging_top):
    """A pointed cuff on the upper edge of each legging and two buckled straps that hold it to the belt."""
    thigh = Limb(g.ref, "thigh_l", "shin_l")
    cuff = np.array(thigh.plate_grid([(legging_top - 0.01, 0.015, -1.5, 2.1), (legging_top + 0.05, 0.016, -1.4, 2.0), (legging_top + 0.13, 0.013, -1.0, 1.6)], 0.006))
    share = 1.0 - np.abs(np.linspace(-1.0, 1.0, cuff.shape[1]))
    rise = np.linspace(1.0, 0.0, len(cuff)) ** 1.5
    cuff -= thigh.axis * (rise[:, None] * share[None, :] * 0.045)[:, :, None]
    for lod in (0, 1):
        straps = [thigh.plate([(0.14, 0.016, a - 0.10, a + 0.10), (0.30, 0.008, a - 0.10, a + 0.10), (legging_top + 0.01, 0.010, a - 0.10, a + 0.10)], 0.004) for a in (0.30, 1.75)]
        g.soft(lod, "garter", "LEATHER", both(merge(*straps)), ("pelvis", "thigh"))
        if legging_top == LEGGING_TOP:
            g.soft(lod, "thigh_cuff", "METAL", both(panel(cuff, 0.007, thigh.outward)), ("thigh",))
            g.soft(lod, "thigh_cuff_fields", "METAL", both(fields(cuff, mirrored_cells([[(0.10, 0.22), (0.46, 0.22), (0.46, 0.80), (0.14, 0.80)]]), thigh.outward, 0.005, 0.008)), ("thigh",))
            g.soft(lod, "thigh_cuff_rim", "TRIM", both(rim(cuff, 0.008, thigh.outward, lift=0.003, thick=0.006)), ("thigh",))
        if lod == 0:
            g.soft(lod, "garter_buckle", "TRIM", both(merge(*[buckle(thigh.frame(legging_top - 0.14, a, 0.013), 0.013, 0.015) for a in (0.30, 1.75)])), ("thigh",))


def long_gloves(g, slot="LEATHER"):
    glove = fitted(g.ref, {"forearm": [across(g.ref, "forearm_l", "hand_l", GLOVE_TOP, False)], "hand": []}, lambda p, base: 0.007, smooth=6, snap=0.03)
    fore = Limb(g.ref, "forearm_l", "hand_l")
    for lod in (0, 1, 2):
        g.soft(lod, "glove", slot, reduced(glove, DENSITY * 760), ("forearm", "hand"))
        if lod < 2:
            g.soft(lod, "glove_hem", "TRIM", both(fore.band(GLOVE_TOP + 0.02, 0.014, 0.009, 0.005)), ("forearm",))


def arm_rings(g, lod):
    upper = Limb(g.ref, "upperarm_l", "forearm_l")
    g.soft(lod, "arm_ring", "TRIM", both(merge(upper.band(0.50, 0.012, 0.008), upper.band(0.60, 0.012, 0.008))), ("upperarm",))
    g.soft(lod, "arm_wrap", "LEATHER", both(upper.band(0.55, 0.030, 0.005)), ("upperarm",))


def shorts_and_leggings(g, fit, legging_top=LEGGING_TOP):
    ref = g.ref
    waist = keep_below(fit.waist + SHORTS_ABOVE_BELT)
    shorts = fitted(ref, {"spine": [waist], "pelvis": [waist, keep_above(SHORTS_HEM)], "thigh": [waist, keep_above(SHORTS_HEM)]}, lambda p, base: 0.010, snap=0.035)
    legging = fitted(ref, {"thigh": [across(ref, "thigh_l", "shin_l", legging_top, False)], "shin": [across(ref, "shin_l", "foot_l", 0.72)]}, lambda p, base: 0.009, snap=0.035)
    thigh = Limb(ref, "thigh_l", "shin_l")
    hip_armour(g, fit)
    thigh_armour(g, legging_top)
    for lod in (0, 1, 2):
        g.soft(lod, "legs", "LEATHER", merge(reduced(shorts, DENSITY * 620), reduced(legging, DENSITY * 420)), ("pelvis", "spine", "thigh", "shin"))
        if lod < 2:
            g.soft(lod, "legging_hem", "TRIM", both(thigh.band(legging_top + 0.015, 0.020, 0.011, 0.006)), ("thigh",))


def cuisse_stations(ease, legging_top=PLATED_LEGGING_TOP):
    """A thigh plate that stands on the legging instead of the bare thigh."""
    return [(legging_top + 0.04, ease, -0.9, 1.7), (0.72, ease + 0.004, -1.0, 1.8), (0.90, ease, -0.9, 1.6)]
