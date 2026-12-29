"""The 24 faces of docs/concept/gesichter_{mensch_elf_zwerg,ratte_automat}.png: each is one of the base heads of heads.py
reshaped by a table of measurements (millimetres and factors, left half, x outward, y up, z forward from the nose tip) and
painted on top of that head's painting. The reshaping moves finished points, so clay, painting, lips and lids stay together."""
import math

import numpy as np

import carved_dwarves as d
import carved_ratfolk as r

NEUTRAL = dict(jaw=1.0, chin_width=1.0, cheek=1.0, length=0.0, chin_out=0.0, brow=0.0, cheekbone=0.0, hollow=0.0,
               nose_width=1.0, nose_length=0.0, nose_out=0.0, bridge=0.0, tip_up=0.0, eye_apart=0.0, eye_tilt=0.0, eye_open=1.0,
               lips=0.0, lip_height=1.0, mouth_width=1.0, ear_size=1.0, ear_tip=(0.0, 0.0, 0.0),
               muzzle=0.0, muzzle_width=1.0, muzzle_depth=1.0, ruff=1.0)
EYE_CORE, EYE_EDGE, EYE_SPAN = 15.0, 28.0, 32.0
EAR_MIDDLES = {"human": np.array([74.0, 24.0, -135.0]), "dwarf": np.array([80.0, 24.0, -137.0])}
BROW_GROWTH = 6.0
RAT_EAR_ROOT = np.array([58.0, 66.0, -138.0])
RUFF_MIDDLE = np.array([0.0, 0.0, -100.0])


def step(low, high, x):
    t = np.clip((x - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def bump(*offsets):
    return np.exp(-sum(o * o for o in offsets))


class Shape:
    def __init__(self, head, table, base):
        self.m = dict(NEUTRAL, **table)
        self.ratfolk, self.elf = base.startswith("rat"), base.startswith("elf")
        self.ear_middle = EAR_MIDDLES["dwarf" if base.startswith("dwarf") else "human"]
        self.chin = head["chin"]
        self.nose_tip = head["look"].features[3] if "look" in head else 0.0
        self.mouth_y, self.mouth_half = head["mouth"]
        (self.eye_x, self.eye_y, self.eye_z), _ = head["eye"]

    def __call__(self, points):
        """Where the points of the base head lie on this face."""
        side = np.where(points[:, 0] < 0, -1.0, 1.0)
        p = points.astype(float).copy()
        p[:, 0] *= side
        self.turn_eyes(p)
        if self.ratfolk:
            self.shape_muzzle(p)
            self.size_rat_ears(p)
        else:
            self.shape_face(p)
            self.shape_nose(p)
            self.shape_lips(p)
            self.shape_ears(p)
        p[:, 0] *= side
        return p

    def rigid(self, points):
        """Eyeballs and lids keep their round shape: they only move and tilt with the eye."""
        side = np.where(points[:, 0] < 0, -1.0, 1.0)
        p = points.astype(float).copy()
        p[:, 0] *= side
        centre = np.array((self.eye_x, self.eye_y, self.eye_z))
        x, y = p[:, 0] - centre[0], p[:, 1] - centre[1]
        cos, sin = math.cos(self.tilt()), math.sin(self.tilt())
        moved = self(centre[None])[0] - centre
        p[:, 0] = centre[0] + cos * x - sin * y + moved[0]
        p[:, 1] = centre[1] + sin * x + cos * y + moved[1]
        p[:, 0] *= side
        return p

    def tilt(self):
        return math.atan2(self.m["eye_tilt"], EYE_SPAN)

    def turn_eyes(self, p):
        x, y = p[:, 0] - self.eye_x, p[:, 1] - self.eye_y
        weight = (1 - step(EYE_CORE, EYE_EDGE, np.hypot(x, y * 1.2))) * step(-100, -75, p[:, 2])
        angle = self.tilt() * weight
        tall = y * (1 + (self.m["eye_open"] - 1) * weight)
        p[:, 0] = self.eye_x + np.cos(angle) * x - np.sin(angle) * tall + self.m["eye_apart"] * weight
        p[:, 1] = self.eye_y + np.sin(angle) * x + np.cos(angle) * tall

    def shape_face(self, p):
        m, chin = self.m, self.chin
        x, y, z = p[:, 0].copy(), p[:, 1].copy(), p[:, 2].copy()
        front = step(-125, -75, z)
        low = (m["jaw"] + m["cheek"]) / 2
        widths = ((-chin - 30, 1.0), (-chin + 8, m["chin_width"]), (-52, m["jaw"]), (-28, low), (12, m["cheek"]), (40, 1 + (m["cheek"] - 1) * 0.3), (62, 1.0))
        heights, factors = zip(*widths)
        p[:, 0] *= 1 + (np.interp(y, heights, factors) - 1) * front
        lengthened = np.interp(y, (-chin - 34, -chin - 4, -chin + 6, self.mouth_y, -14, -6), (0, 0.8, 1, 0.55, 0.2, 0))
        p[:, 1] -= m["length"] * lengthened * step(-115, -65, z)
        surface = step(-62, -34, z)
        p[:, 2] += m["chin_out"] * bump(x / 22, (y + chin - 10) / 15) * surface
        p[:, 2] += m["brow"] * bump((y - 57) / 10) * (1 - step(46, 68, x)) * surface
        cheekbone = m["cheekbone"] * bump((x - 48) / 15, (y - 13) / 13) * front
        p[:, 2] += cheekbone
        p[:, 0] += cheekbone * 0.9
        p[:, 2] -= m["hollow"] * bump((x - 41) / 14, (y + 22) / 17) * front

    def shape_nose(self, p):
        m = self.m
        x, y, z = p[:, 0].copy(), p[:, 1].copy(), p[:, 2].copy()
        on_nose = step(-30, -18, z)
        wide = (1 - step(11, 25, x)) * step(-24, -14, y) * (1 - 0.6 * step(10, 46, y)) * (1 - step(46, 58, y))
        p[:, 0] *= 1 + (m["nose_width"] - 1) * wide * on_nose
        tip = bump(x / 13, (y - self.nose_tip) / 11) * step(-28, -14, z)
        p[:, 1] += (m["tip_up"] - m["nose_length"]) * tip
        p[:, 2] += m["nose_out"] * bump(x / 12, (y - self.nose_tip) / 16) * step(-32, -16, z)
        p[:, 2] += m["bridge"] * bump(x / 9, (y - 25) / 11) * step(-38, -22, z)

    def shape_lips(self, p):
        m = self.m
        x, y, z = p[:, 0].copy(), p[:, 1].copy(), p[:, 2].copy()
        front = step(-60, -40, z)
        around = (1 - step(self.mouth_half, self.mouth_half + 16, x)) * bump((y - self.mouth_y) / 11) * front
        p[:, 0] *= 1 + (m["mouth_width"] - 1) * around
        p[:, 1] += (y - self.mouth_y) * (m["lip_height"] - 1) * around
        p[:, 2] += m["lips"] * bump(x / 22, (y - self.mouth_y) / 8) * front

    def shape_ears(self, p):
        x, z = p[:, 0].copy(), p[:, 2].copy()
        behind = 1 - step(-108, -96, z)
        if self.elf:
            along = np.clip((x - 68) / 88, 0, 1) ** 1.2 * behind
            p += np.outer(along, self.m["ear_tip"])
            return
        middle = self.ear_middle
        near = 1 - step(32, 46, np.hypot(p[:, 1] - middle[1], p[:, 2] - middle[2]))
        weight = step(middle[0] - 6, middle[0] + 2, x) * behind * near
        p += (p - middle) * ((self.m["ear_size"] - 1) * weight)[:, None]

    def shape_muzzle(self, p):
        m = self.m
        x, y, z = p[:, 0].copy(), p[:, 1].copy(), p[:, 2].copy()
        snout = step(-74, -30, z) * (1 - step(30, 52, y))
        p[:, 2] += m["muzzle"] * step(-76, -4, z) * (1 - step(34, 60, y))
        p[:, 0] *= 1 + (m["muzzle_width"] - 1) * snout
        p[:, 1] *= 1 + (m["muzzle_depth"] - 1) * snout
        cheek = bump((z + 100) / 36, y / 34)
        p[:, 0] *= 1 + (m["ruff"] - 1) * 0.6 * cheek

    def size_rat_ears(self, p):
        way = r.EAR_MIDDLE - RAT_EAR_ROOT
        way = way / np.linalg.norm(way)
        along = (p - RAT_EAR_ROOT) @ way
        weight = step(-6, 16, along) * (1 - step(56, 70, np.linalg.norm(p - r.EAR_MIDDLE, axis=1))) * step(40, 52, p[:, 0])
        p += (p - RAT_EAR_ROOT) * ((self.m["ear_size"] - 1) * weight)[:, None]


def ruffed(tufts, scale):
    grown = lambda point: tuple(RUFF_MIDDLE + (np.array(point) - RUFF_MIDDLE) * (1 + (scale - 1) * 0.7))
    return [([grown(point) for point in points], wide * scale, high * scale) for points, wide, high in tufts]


def rat_skin(female, ruff, crown):
    brow = ([((12, 46, -50), (32, 54, -62)), ((32, 54, -62), (50, 48, -84))] if female else
            [((10, 40, -42), (30, 50, -56)), ((30, 50, -56), (52, 52, -82))])
    lids = r.WOMAN_LIDS if female else r.MAN_LIDS
    return lambda: r.muzzle(brow, lids, ruffed(r.CHEEK_FUR, ruff) + (r.CROWN_FUR if crown else []))


BROWS = {
    "human_f": [(13, 59.0), (14.5, 63.4), (29, 65.8), (43, 66.4), (57, 60.6), (43, 62.8), (29, 61.4)],
    "human_m": [(11, 49.0), (12, 56.6), (30, 61.0), (45, 64.0), (60, 56.0), (44, 57.6), (28, 53.4)],
    "elf_f": [(13, 60.0), (14.5, 64.4), (29, 66.8), (43, 67.6), (58, 61.8), (43, 63.8), (29, 62.4)],
    "elf_m": [(11, 52.0), (12, 59.0), (30, 65.0), (45, 69.0), (60, 62.0), (44, 62.6), (28, 57.4)],
    "dwarf_f": [(12, 55.4), (13.5, 60.6), (29, 63.2), (43, 63.6), (59, 57.2), (43, 59.6), (29, 58.2)],
    "dwarf_m": [(8, 45.0), (8, 57.0), (28, 64.0), (44, 66.5), (66, 52.0), (56, 48.5), (42, 53.0), (26, 49.5)],
}


def brows(p, base, thick=1.0, arch=0.0, inner=0.0, lift=0.0):
    """The base head's brow repainted: `thick` scales it around its middle line, `arch` raises it above the eye, `inner`
    raises or (negative) pulls down the end by the nose."""
    outline = BROWS[base]
    middle = np.interp([x for x, _ in outline], *zip(*sorted(((11, 53.5), (30, 58.5), (45, 61.5), (62, 55.5)))))
    middle += np.mean([y for _, y in outline]) - middle.mean()
    shaped = []
    for (x, y), centre in zip(outline, middle):
        y = centre + (y - centre) * thick + lift
        y += arch * math.exp(-((x - 42) / 16) ** 2) + inner * max(0.0, 1 - (x - 10) / 22)
        shaped.append((x, y))
    p.clear_brows()
    p.brow(shaped, 0.35 if base == "dwarf_m" else 0.7)


def freckles(p, strength=1.0):
    p.freckles((27, 12), (26, 17), 80, 1.0, (1 - 0.34 * strength, 1 - 0.50 * strength, 1 - 0.58 * strength))


def age_lines(p, strength=1.0):
    dark = (1 - 0.30 * strength, 1 - 0.42 * strength, 1 - 0.44 * strength)
    for height, reach in ((73, 26), (83, 31)):
        p.tint(p.stroke([(0, height), (reach * 0.6, height + 2.0), (reach, height - 1)], [1.2, 1.4, 0.3], 0.5), dark)
    p.tint(p.stroke([(13, -5), (23, -17), (31, -35)], [0.6, 2.0, 0.6], 0.8), dark)
    p.tint(p.stroke([(22, 33), (36, 29), (48, 33)], [0.4, 1.3, 0.3], 0.5), dark)
    for rise in (3, -3):
        p.tint(p.stroke([(55, 42), (63, 42 + rise * 1.8)], [1.0, 0.2], 0.4), dark)


def hollows(p, strength=1.0):
    p.tint(p.spot((42, -20), (17, 24)), (1 - 0.18 * strength, 1 - 0.25 * strength, 1 - 0.27 * strength))
    p.tint(p.spot((47, 14), (15, 11)), (1.08, 1.06, 1.05))


def lip_tone(p, colour):
    p.tint(p.spot((0, -34), (27, 10)), colour)


def marking(p, points, widths, colour, soft=1.0):
    p.paint(p.stroke(points, widths, soft), colour)


def patch(p, outline, colour, soft=2.0):
    p.paint(p.shape(outline, soft), colour)


def back_fur(p, factor):
    """The outer edge of the canvas, which the back of a rat's head and neck is drawn with."""
    patch(p, [(76.5, -110), (84, -110), (84, 140), (76.5, 140)], factor, 1.0)


WHITE_FUR = (2.0, 1.96, 1.90)


def blaze(p):
    patch(p, [(0, 92), (7, 70), (11, 36), (20, 8), (30, -8), (24, -26), (0, -30)], WHITE_FUR, 1.4)


def russet(p):
    p.colour *= np.array((1.38, 0.80, 0.50), np.float32)
    blaze(p)
    patch(p, [(0, -30), (30, -12), (58, -26), (44, -50), (0, -52)], WHITE_FUR, 3.0)
    back_fur(p, (1.38, 0.80, 0.50))


def dark_mask(p):
    patch(p, [(0, 92), (24, 68), (54, 66), (74, 42), (64, 16), (30, 10), (9, -4), (0, -4)], (0.26, 0.25, 0.28), 1.8)
    patch(p, [(9, -8), (28, 4), (60, 10), (74, -10), (54, -36), (18, -32)], WHITE_FUR, 2.4)
    marking(p, [(10, 48), (28, 62), (54, 54)], [0.6, 6.0, 0.6], WHITE_FUR)
    back_fur(p, (0.42, 0.40, 0.44))


def brow_streak(p):
    p.tint(p.spot((0, 44), (34, 56)), (0.62, 0.62, 0.66))
    marking(p, [(6, 30), (22, 57), (50, 55), (70, 36)], [1.0, 10.0, 9.0, 1.0], WHITE_FUR)
    patch(p, [(0, -20), (24, -16), (30, -34), (0, -46)], WHITE_FUR, 3.0)
    back_fur(p, (0.80, 0.80, 0.84))


def cheek_stripe(p):
    p.colour *= np.array((0.62, 0.62, 0.68), np.float32)
    patch(p, [(8, -6), (30, 8), (52, 14), (76, 26), (76, 2), (48, -22), (14, -26)], WHITE_FUR, 1.6)
    marking(p, [(8, 36), (26, 58), (52, 52)], [1.0, 6.0, 0.6], WHITE_FUR)
    back_fur(p, (0.62, 0.62, 0.68))


def pale_ruff(p):
    p.colour *= np.array((1.14, 1.06, 0.92), np.float32)
    patch(p, [(16, -8), (44, 14), (76, 8), (76, -40), (40, -52), (0, -44), (0, -22)], (1.95, 1.84, 1.66), 5.0)
    p.tint(p.spot((0, 56), (32, 46)), (0.62, 0.58, 0.54))
    back_fur(p, (1.14, 1.06, 0.92))


def round_cheeks(p):
    p.colour *= np.array((1.34, 1.34, 1.40), np.float32)
    patch(p, [(0, -6), (20, 4), (50, 4), (66, -20), (40, -46), (0, -42)], WHITE_FUR, 5.0)
    p.tint(p.spot((35, 38), (20, 14)), (0.60, 0.58, 0.58))
    p.tint(p.spot((0, 40), (13, 46)), (0.68, 0.66, 0.66))
    back_fur(p, (1.34, 1.34, 1.40))


FACES = {
    "human_m_a": ("human_m", dict(jaw=1.02, chin_width=1.10, length=2.5, chin_out=1.0, brow=4.5, hollow=3.0, nose_width=0.92, nose_length=2.0, bridge=2.5,
                                  eye_open=0.86, mouth_width=1.12, lips=-0.6),
                  lambda p: (brows(p, "human_m", thick=1.35, inner=-2.0), hollows(p, 0.4))),
    "human_m_b": ("human_m", dict(jaw=1.03, chin_width=1.03, cheek=1.03, length=-6.0, cheekbone=0.0, brow=1.5, nose_width=1.52,
                                  nose_length=-1.5, nose_out=-2.0, bridge=-1.5, eye_apart=2.0, lips=3.4, lip_height=1.34, mouth_width=1.16),
                  lambda p: (brows(p, "human_m", thick=1.1, arch=1.0), lip_tone(p, (0.90, 0.82, 0.84)))),
    "human_m_c": ("human_m", dict(jaw=0.89, chin_width=0.82, cheek=0.93, length=10.0, chin_out=1.0, brow=3.0, cheekbone=1.5, hollow=3.5,
                                  nose_width=0.90, nose_length=5.0, nose_out=3.5, bridge=4.0, eye_apart=-1.2, eye_open=0.86,
                                  lips=-1.0, lip_height=0.78, ear_size=1.10),
                  lambda p: (brows(p, "human_m", thick=0.8, lift=-1.0), age_lines(p), hollows(p, 0.8))),
    "human_f_a": ("human_f", dict(jaw=0.99, chin_width=0.96, cheekbone=1.0, nose_width=0.98),
                  lambda p: (brows(p, "human_f", thick=1.1), freckles(p))),
    "human_f_b": ("human_f", dict(jaw=1.09, chin_width=1.16, cheek=1.09, length=-2.0, cheekbone=4.0, hollow=2.0, nose_width=1.42,
                                  eye_tilt=2.4, eye_open=0.90, lips=2.8, lip_height=1.32, mouth_width=1.13),
                  lambda p: (brows(p, "human_f", thick=1.4, arch=-1.0, inner=-1.5), lip_tone(p, (0.90, 0.80, 0.82)))),
    "human_f_c": ("human_f", dict(jaw=0.89, chin_width=0.80, cheek=0.95, length=6.5, nose_width=0.80, nose_length=1.0, tip_up=3.0,
                                  bridge=-1.0, eye_apart=1.2, eye_open=1.12, lips=-0.4, mouth_width=0.90),
                  lambda p: (brows(p, "human_f", thick=0.65, arch=1.8, lift=1.5), freckles(p, 0.4), lip_tone(p, (1.06, 1.02, 1.02)))),
    "elf_m_a": ("elf_m", dict(jaw=0.93, chin_width=0.86, cheek=0.99, length=6.0, chin_out=1.5, cheekbone=3.5, hollow=3.5, nose_width=0.85,
                              nose_length=2.5, nose_out=1.5, eye_tilt=2.4, eye_open=0.93, ear_tip=(-4.0, 14.0, -4.0)),
                lambda p: (brows(p, "elf_m", thick=0.85, arch=1.0), hollows(p, 0.7))),
    "elf_m_b": ("elf_m", dict(jaw=1.08, chin_width=1.16, cheek=1.03, chin_out=2.0, brow=4.0, cheekbone=1.5, nose_width=1.12, nose_length=1.0,
                              nose_out=1.0, bridge=3.8, tip_up=-2.0, eye_apart=-1.5, eye_tilt=1.2, eye_open=0.85, ear_tip=(-16.0, -24.0, -6.0)),
                lambda p: (brows(p, "elf_m", thick=1.55, inner=-3.0), hollows(p, 0.4))),
    "elf_m_c": ("elf_m", dict(jaw=0.99, chin_width=0.98, cheek=1.02, length=-5.0, nose_width=0.96, nose_length=-2.5, tip_up=2.6, eye_apart=1.6,
                              eye_open=1.12, lips=1.0, lip_height=1.10, mouth_width=0.95, ear_tip=(-32.0, 4.0, -26.0)),
                lambda p: (brows(p, "elf_m", thick=1.0, arch=-2.0, lift=-1.0), freckles(p, 0.8))),
    "elf_f_a": ("elf_f", dict(jaw=0.92, chin_width=0.86, length=1.0, cheekbone=1.8, nose_width=0.84, ear_tip=(0.0, 8.0, 0.0)),
                lambda p: brows(p, "elf_f", thick=0.75, arch=2.4)),
    "elf_f_b": ("elf_f", dict(jaw=1.01, chin_width=1.0, cheek=1.01, length=3.5, cheekbone=3.8, hollow=2.8, nose_width=1.04, nose_length=1.5,
                              bridge=1.6, eye_tilt=3.8, eye_open=0.90, lips=2.4, lip_height=1.24, mouth_width=1.06, ear_tip=(-20.0, -4.0, -26.0)),
                lambda p: (brows(p, "elf_f", thick=1.35, inner=-2.6), hollows(p, 0.6), lip_tone(p, (0.90, 0.78, 0.80)))),
    "elf_f_c": ("elf_f", dict(jaw=0.95, chin_width=0.80, cheek=1.07, length=-5.0, cheekbone=1.0, nose_width=0.94, nose_length=-2.0, tip_up=2.2,
                              eye_apart=1.6, eye_open=1.16, mouth_width=0.88, lips=1.0, ear_tip=(-28.0, -20.0, -4.0)),
                lambda p: (brows(p, "elf_f", thick=1.0, arch=-1.0), freckles(p))),
    "dwarf_m_a": ("dwarf_m", dict(jaw=0.93, chin_width=0.88, cheek=1.10, brow=1.0, nose_width=1.34, nose_length=3.0, nose_out=4.0,
                                  tip_up=1.0, eye_apart=1.8, eye_open=1.06, mouth_width=0.86, ear_size=1.14),
                  lambda p: (brows(p, "dwarf_m", thick=1.0, arch=3.0), freckles(p, 0.8))),
    "dwarf_m_b": ("dwarf_m", dict(jaw=1.09, chin_width=1.18, cheek=1.02, length=-4.0, chin_out=2.0, brow=3.0, nose_width=1.26, nose_length=-3.5,
                                  nose_out=-4.0, lips=2.6, lip_height=1.22, mouth_width=1.08, eye_open=0.92, ear_size=0.90),
                  lambda p: (brows(p, "dwarf_m", thick=0.75, lift=-1.5, inner=-1.5), lip_tone(p, (0.90, 0.82, 0.84)))),
    "dwarf_m_c": ("dwarf_m", dict(jaw=0.95, chin_width=0.94, cheek=1.04, length=5.0, brow=4.0, hollow=2.5, cheekbone=2.0, nose_width=1.14,
                                  nose_length=3.0, nose_out=4.5, bridge=1.5, eye_apart=-1.0, eye_open=0.82, lips=-0.8, lip_height=0.85,
                                  ear_size=1.14),
                  lambda p: (brows(p, "dwarf_m", thick=1.15, inner=1.0), age_lines(p, 1.1))),
    "dwarf_f_a": ("dwarf_f", dict(jaw=1.04, chin_width=1.0, cheek=1.11, length=-4.0, nose_width=1.20, nose_length=-1.5, tip_up=3.0, mouth_width=0.94,
                                  eye_open=1.05),
                  lambda p: (brows(p, "dwarf_f", thick=0.9, arch=1.5), freckles(p))),
    "dwarf_f_b": ("dwarf_f", dict(jaw=1.07, chin_width=1.14, length=2.5, chin_out=2.0, brow=2.8, cheekbone=3.2, hollow=2.0, nose_width=1.08,
                                  nose_length=1.5, nose_out=2.2, bridge=3.4, tip_up=-2.2, eye_tilt=1.4, eye_open=0.88, lips=0.5,
                                  mouth_width=1.08),
                  lambda p: (brows(p, "dwarf_f", thick=1.3, inner=-2.5), age_lines(p, 0.5), hollows(p, 0.4))),
    "dwarf_f_c": ("dwarf_f", dict(jaw=0.95, chin_width=0.86, cheek=1.09, length=-5.0, nose_width=0.86, nose_length=-3.0, nose_out=-2.5,
                                  eye_apart=1.6, eye_open=1.14, lips=1.6, lip_height=1.14, mouth_width=0.88, ear_size=0.92),
                  lambda p: (brows(p, "dwarf_f", thick=0.65, arch=2.0, lift=1.0), freckles(p, 0.3), lip_tone(p, (1.02, 0.90, 0.92)))),
    "rat_m_a": ("rat_m", dict(muzzle=15.0, muzzle_width=0.80, muzzle_depth=0.90, ear_size=1.10, ruff=0.80, eye_tilt=1.5), brow_streak),
    "rat_m_b": ("rat_m", dict(muzzle=-9.0, muzzle_width=1.20, muzzle_depth=1.16, ear_size=0.78, ruff=1.34, eye_open=0.90), pale_ruff),
    "rat_m_c": ("rat_m", dict(muzzle=5.0, muzzle_width=0.98, ear_size=0.96, ruff=1.04), russet),
    "rat_f_a": ("rat_f", dict(muzzle=7.0, muzzle_width=0.90, ear_size=1.18, ruff=0.94, eye_tilt=2.0), cheek_stripe),
    "rat_f_b": ("rat_f", dict(muzzle=-7.0, muzzle_width=1.12, muzzle_depth=1.10, ear_size=1.06, ruff=1.38, eye_open=1.12), round_cheeks),
    "rat_f_c": ("rat_f", dict(muzzle=2.0, muzzle_width=0.92, ear_size=0.90, ruff=0.88, eye_open=0.92, eye_tilt=1.0), dark_mask),
}
RAT_CROWN = ("rat_m_b", "rat_m_c")
BUSHY_SCALE = {"dwarf_m_a": 1.0, "dwarf_m_c": 1.2}


def painting(base_paint, extra):
    def paint():
        canvas = base_paint()
        extra(canvas)
        return canvas

    return paint


def opened(lids, centre_y, open_):
    return tuple([(x, centre_y + (y - centre_y) * open_) for x, y in lid] for lid in lids)


def bushy(scale):
    def thickened():
        clay = d.bushy_brows()
        clay.d = clay.d - (scale - 1.0) * BROW_GROWTH
        return clay

    return thickened


def heads(bases):
    """The entries for heads.HEADS: the base head with its own shape, lids and painting."""
    out = {}
    for name, (base, table, extra) in FACES.items():
        head = dict(bases[base])
        shape = Shape(head, table, base)
        head.update(base=base, shape=shape, paint=painting(head["paint"], extra), inked=head["lids"],
                    lids=opened(head["lids"], head["eye"][0][1], shape.m["eye_open"]))
        if shape.ratfolk:
            head["skin"] = rat_skin(base == "rat_f", shape.m["ruff"], name in RAT_CROWN)
        if base == "dwarf_m":
            head["parts"] = [(slot, purpose, bushy(BUSHY_SCALE[name])) for slot, purpose, _ in head["parts"] if name in BUSHY_SCALE]
        out[name] = head
    return out


def measured(head):
    """The head's eye, mouth and chin where the finished face has them."""
    if "shape" not in head:
        return head
    shape = head["shape"]
    (x, y, z), radius = head["eye"]
    mouth_y, half = head["mouth"]
    eye = shape(np.array([(x, y, z)]))[0]
    moved = eye - (x, y, z)
    middle = shape(np.array([(0.0, mouth_y, -18.0), (half, mouth_y, -28.0), (0.0, -head["chin"], -22.0)]))
    lids = tuple([(a + moved[0], b + moved[1]) for a, b in lid] for lid in head["lids"])
    return dict(head, eye=((float(eye[0]), float(eye[1]), z), radius), lids=lids,
                mouth=(float(middle[0, 1]), float(middle[1, 0])), chin=float(-middle[2, 1]))
