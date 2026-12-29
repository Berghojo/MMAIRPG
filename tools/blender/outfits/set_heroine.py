"""The open cut of the women's class armour, shared by all sets: an armoured top that ends below the bust, a belt low on the
hips over short trousers, bare midriff, upper arms and thighs, long gloves and leggings that end above the knee.
Skin shows directly beside the armour, there is no undershirt; the lining behind the chest plate and the shorts keep it closed."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from set_kit import DENSITY, Limb, Trunk, both, merge, reduced
from mm_garment import across, fitted, keep_above, keep_below, panel

TOP_HEM = 1.238
TOP_HEM_BAND = 0.026
TOP_NECKLINE = 1.356
STRAP_INNER, STRAP_OUTER = 0.082, 0.108
STRAP_CENTRE = (1.370, 0.095)
STRAP_ENDS = (-0.05, 3.30)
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


def shoulder_ring(ref, x):
    """The body's outline in the plane x, seen from a point inside the shoulder: angle 0 faces forward, pi/2 up, pi back."""
    f = ref.faces[np.isin(ref.base[ref.faces], ("spine", "chest", "neck", "shoulder", "upperarm")).any(axis=1)]
    a, b = (np.concatenate([f[:, k] for k in order]) for order in ((0, 1, 2), (1, 2, 0)))
    pa, pb = ref.p[a], ref.p[b]
    crossing = (pa[:, 0] - x) * (pb[:, 0] - x) < 0
    pa, pb = pa[crossing], pb[crossing]
    p = pa + (pb - pa) * ((x - pa[:, 0]) / (pb[:, 0] - pa[:, 0]))[:, None]
    up, ahead = p[:, 1] - STRAP_CENTRE[0], p[:, 2] - STRAP_CENTRE[1]
    around, reach = np.arctan2(up, ahead), np.hypot(up, ahead)
    around = np.where(around < -math.pi / 2, around + 2 * math.pi, around)
    order = np.argsort(around)
    return around[order], reach[order]


def shoulder_straps(ref):
    """Two narrow straps from the plate over the shoulders to the back."""
    angles = np.linspace(*STRAP_ENDS, 23)
    columns = []
    for x in np.linspace(STRAP_INNER, STRAP_OUTER, 4):
        around, reach = shoulder_ring(ref, x)
        r = np.interp(angles, around, reach) + 0.008
        columns.append(np.stack([np.full(len(angles), x), STRAP_CENTRE[0] + r * np.sin(angles), STRAP_CENTRE[1] + r * np.cos(angles)], axis=1))
    centre = np.array([(STRAP_INNER + STRAP_OUTER) / 2, *STRAP_CENTRE])
    return both(panel(np.stack(columns, axis=1), 0.005, lambda p: (p - centre) * np.array([0.0, 1.0, 1.0])))


def armoured_top(g, fit, trim="TRIM"):
    top, straps = lining(g.ref), shoulder_straps(g.ref)
    under_bust = Trunk(g.ref, 1.25, ("spine", "chest"))
    for lod in (0, 1, 2):
        g.soft(lod, "lining", "LEATHER", reduced(top, DENSITY * fit.coat), TOP_REGION)
        g.soft(lod, "top_straps", "LEATHER", straps, TOP_REGION)
        g.soft(lod, "top_band", trim, under_bust.band(lambda a: TOP_HEM + TOP_HEM_BAND / 2 - 0.004, TOP_HEM_BAND, 0.009, 0.006), ("spine", "chest"))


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
    for lod in (0, 1, 2):
        g.soft(lod, "legs", "LEATHER", merge(reduced(shorts, DENSITY * 620), reduced(legging, DENSITY * 420)), ("pelvis", "spine", "thigh", "shin"))
        if lod < 2:
            g.soft(lod, "legging_hem", "TRIM", both(thigh.band(legging_top + 0.015, 0.020, 0.011, 0.006)), ("thigh",))


def cuisse_stations(ease, legging_top=PLATED_LEGGING_TOP):
    """A thigh plate that stands on the legging instead of the bare thigh."""
    return [(legging_top + 0.04, ease, -0.9, 1.7), (0.72, ease + 0.004, -1.0, 1.8), (0.90, ease, -0.9, 1.6)]
