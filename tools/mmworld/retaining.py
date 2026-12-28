"""Walls that hold a slope: plinth, coping and piers on every wall, an iron railing where a street or square looks over a drop."""

import math

import numpy as np

THICKNESS = 0.6
PIER_SPACING, PIER_WIDTH, PIER_REACH, PIER_RISE = 6.0, 0.72, 0.11, 0.16
CAP_REACH, CAP_HEIGHT = 0.10, 0.14
COPING_REACH, COPING_HEIGHT = 0.09, 0.13
PLINTH_REACH, PLINTH_HEIGHT = 0.10, 0.55
BAND_DROP, BAND_HEIGHT, BAND_REACH = 0.62, 0.12, 0.05
TALL_WALL = 2.4
PARAPET = 1.0
RAILED_WALL = 0.34
RAIL_HEIGHT = 1.06
RAIL_THICKNESS, HANDRAIL_THICKNESS, PICKET_THICKNESS, PICKET_GAP = 0.035, 0.065, 0.022, 0.20
STONE_PARAPETS = ("hafenviertel", "aussenbezirk")
COPING = "ashlar_kerb"
DARK_COPING = "ashlar_kerb_dark"


class RetainingWall:
    """One continuous line of wall segments; piers keep their distance across segment ends."""

    def __init__(self, d, material="ashlar"):
        self.d, self.material = d, material
        self.coping = DARK_COPING if material.endswith("_dark") else COPING
        self.railed = d.id not in STONE_PARAPETS
        self.since_pier = PIER_SPACING

    def gap(self):
        self.since_pier = PIER_SPACING

    def _along(self, p0, p1, out, y0, y1, off, width, height, material):
        a, b = p0 + out * off, p1 + out * off
        self.d.deco.segment_box(material, (a[0], y0, a[1]), (b[0], y1, b[1]), width, height)

    def _pier(self, at, out, bottom, top):
        yaw = math.atan2(out[0], out[1])
        depth = THICKNESS + 2.0 * PIER_REACH
        middle = at + out * THICKNESS / 2
        height = top + PIER_RISE - bottom
        self.d.deco.obox(self.material, (middle[0], bottom + height / 2, middle[1]), (PIER_WIDTH, height, depth), yaw)
        self.d.deco.obox(self.coping, (middle[0], top + PIER_RISE + CAP_HEIGHT / 2, middle[1]),
                         (PIER_WIDTH + 2 * CAP_REACH, CAP_HEIGHT, depth + 2 * CAP_REACH), yaw)
        self.d.deco.obox(self.coping, (middle[0], top + PIER_RISE + CAP_HEIGHT * 1.4, middle[1]), (PIER_WIDTH * 0.7, CAP_HEIGHT * 0.8, depth * 0.7), yaw)

    def _wall(self, p0, p1, out, bottom, top, exposed, foot):
        self.d.wall_segment(p0, p1, bottom[0], bottom[1], top[0], top[1], out, material=self.material, thick=THICKNESS)
        self._along(p0, p1, out, top[0] + COPING_HEIGHT / 2, top[1] + COPING_HEIGHT / 2, THICKNESS / 2, THICKNESS + 2 * COPING_REACH, COPING_HEIGHT, self.coping)
        face = 0.0 if exposed < 0 else THICKNESS
        self._along(p0, p1, out, foot[0] + PLINTH_HEIGHT / 2, foot[1] + PLINTH_HEIGHT / 2, face, 2 * PLINTH_REACH, PLINTH_HEIGHT, self.material)
        if min(top[0] - foot[0], top[1] - foot[1]) > TALL_WALL:
            self._along(p0, p1, out, top[0] - BAND_DROP, top[1] - BAND_DROP, face, 2 * BAND_REACH, BAND_HEIGHT, self.coping)

    def _piers(self, p0, p1, out, bottom, top):
        length = float(np.linalg.norm(p1 - p0))
        reach = PIER_SPACING - self.since_pier
        while reach <= length:
            t = reach / max(length, 1e-6)
            self._pier(p0 + (p1 - p0) * t, out, bottom[0] * (1 - t) + bottom[1] * t, top[0] * (1 - t) + top[1] * t)
            self.since_pier = 0.0
            reach += PIER_SPACING
        self.since_pier = length - (reach - PIER_SPACING)

    def hold(self, p0, p1, out, level, ground):
        """The slope rises beside the street: the wall faces the street."""
        p0, p1, out = self._line(p0, p1, out)
        bottom = level[0] - 0.5, level[1] - 0.5
        top = max(level[0] + 0.7, ground[0] + 0.25), max(level[1] + 0.7, ground[1] + 0.25)
        self._wall(p0, p1, out, bottom, top, -1, level)
        self._piers(p0, p1, out, bottom, top)

    def drop(self, p0, p1, out, level, ground):
        """The ground falls away: the wall faces outwards and carries a railing or a parapet."""
        p0, p1, out = self._line(p0, p1, out)
        foot = min(ground[0], level[0]), min(ground[1], level[1])
        bottom = foot[0] - 0.9, foot[1] - 0.9
        rise = RAILED_WALL if self.railed else PARAPET - COPING_HEIGHT
        top = level[0] + rise, level[1] + rise
        self._wall(p0, p1, out, bottom, top, 1, foot)
        pier_top = (level[0] + PARAPET, level[1] + PARAPET) if self.railed else top
        self._piers(p0, p1, out, bottom, pier_top)
        if self.railed:
            self._railing(p0, p1, out, (top[0] + COPING_HEIGHT, top[1] + COPING_HEIGHT), level)

    def _railing(self, p0, p1, out, foot, level):
        iron, middle = "iron", THICKNESS / 2
        hand = level[0] + RAIL_HEIGHT, level[1] + RAIL_HEIGHT
        self._along(p0, p1, out, hand[0], hand[1], middle, HANDRAIL_THICKNESS, HANDRAIL_THICKNESS * 0.7, "brass")
        for lift in (foot[0] - level[0] + 0.07, RAIL_HEIGHT - 0.15):
            self._along(p0, p1, out, level[0] + lift, level[1] + lift, middle, RAIL_THICKNESS, RAIL_THICKNESS, iron)
        length = float(np.linalg.norm(p1 - p0))
        yaw = math.atan2(out[0], out[1])
        count = max(1, round(length / PICKET_GAP))
        for k in range(count):
            t = (k + 0.5) / count
            at = p0 + (p1 - p0) * t + out * middle
            low, high = foot[0] * (1 - t) + foot[1] * t, hand[0] * (1 - t) + hand[1] * t
            self.d.deco.obox(iron, (at[0], (low + high) / 2, at[1]), (PICKET_THICKNESS, high - low, PICKET_THICKNESS), yaw, "xXzZ")
        for side in (-1, 1):
            a, b = p0 + out * (middle + side * 0.05), p1 + out * (middle + side * 0.05)
            self.d.collide.quad(iron, (a[0], foot[0] - 0.05, a[1]), (b[0], foot[1] - 0.05, b[1]), (b[0], hand[1], b[1]), (a[0], hand[0], a[1]),
                                facing=(out[0] * side, 0, out[1] * side))

    @staticmethod
    def _line(p0, p1, out):
        p0, p1, out = (np.asarray(v, np.float64) for v in (p0, p1, out))
        return p0, p1, out / max(np.linalg.norm(out), 1e-9)
