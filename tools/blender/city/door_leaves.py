"""Tuerfluegel: recessed-panel Victorian timber door leaves with wrought-iron strap hinges and brass lever handles."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402


def build_leaf(side):
    p = Piece(f"door_leaf_{side}")
    s = 1.0 if side == "l" else -1.0
    cx = 0.5 * s

    p.box("planks_dark", (cx, 0.0, 0.50), (0.996, 0.044, 0.98))
    p.box("timber", (0.07 * s, 0.0, 0.50), (0.14, 0.066, 0.98))
    p.box("timber", (0.93 * s, 0.0, 0.50), (0.14, 0.066, 0.98))
    p.box("timber", (cx, 0.0, 0.065), (0.76, 0.066, 0.11))
    p.box("timber", (cx, 0.0, 0.475), (0.76, 0.066, 0.09))
    p.box("timber", (cx, 0.0, 0.945), (0.76, 0.066, 0.09))

    for za, zb in ((0.14, 0.41), (0.54, 0.88)):
        zm = 0.5 * (za + zb)
        zh = zb - za
        p.box("timber", (cx, 0.0, zm), (0.64, 0.056, zh))
        p.box("planks_dark", (cx, 0.0, zm), (0.56, 0.060, zh - 0.05))

    for zh in (0.17, 0.81):
        p.box("iron", (0.29 * s, 0.0, zh), (0.58, 0.074, 0.032))
        p.box("iron", (0.58 * s, 0.0, zh), (0.05, 0.078, 0.048))
        p.cyl("iron", (0.015 * s, 0.0, zh - 0.03), 0.022, 0.022, 0.06, segs=6)

    hx = 0.88 * s
    p.box("brass", (hx, 0.0, 0.475), (0.055, 0.076, 0.125))
    for sy in (-1.0, 1.0):
        p.box("brass", (hx, sy * 0.058, 0.485), (0.024, 0.045, 0.022))
        p.box("brass", (hx - 0.055 * s, sy * 0.076, 0.485), (0.115, 0.018, 0.022))

    p.finish(420, glb_rel=f"any/door_leaf_{side}.glb")


build_leaf("l")
build_leaf("r")
