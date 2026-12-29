"""Combat run (about 6.6 m/s): compact forward lean, folded recovery leg, driving knees, short sharp arm pump.

Run: python -I tools/blender/anims/action/run.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_keyrig import arm, bake, export, foot, gait, head, pelvis, torso, tracked

NOMINAL_SECONDS = 32 / 30
TOE_OFF = 0.22

MAN_PELVIS = [
    (0.00, pelvis(0.012, -0.095, 0.0, 0.1, -0.16, 0.0)),
    (0.10, pelvis(0.026, -0.142, 0.0, 0.13, -0.05, 0.07)),
    (0.22, pelvis(0.016, -0.07, 0.0, 0.1, 0.11, 0.03)),
    (0.36, pelvis(0.0, -0.022, 0.0, 0.08, 0.17, 0.0)),
]
MAN_TORSO = [
    (0.00, torso(0.1, 0.1, 0.31, 0.0)),
    (0.10, torso(0.13, 0.14, 0.16, -0.05)),
    (0.22, torso(0.1, 0.1, -0.13, -0.02)),
    (0.36, torso(0.08, 0.08, -0.31, 0.0)),
]
MAN_LEFT_ARM = [
    (0.02, arm(-0.6, 0.38, 1.3)),
    (0.26, arm(0.2, 0.3, 1.5, 0.1)),
    (0.52, arm(1.02, 0.12, 1.78, 0.25)),
    (0.76, arm(0.24, 0.31, 1.45, 0.1)),
]
WOMAN_PELVIS = [
    (0.00, pelvis(0.012, -0.08, 0.0, 0.12, -0.22, 0.01)),
    (0.10, pelvis(0.03, -0.118, 0.0, 0.15, -0.08, 0.11)),
    (0.22, pelvis(0.02, -0.06, 0.0, 0.12, 0.14, 0.06)),
    (0.36, pelvis(0.0, -0.026, 0.0, 0.1, 0.22, 0.0)),
]
WOMAN_TORSO = [
    (0.00, torso(0.09, 0.09, 0.2, 0.0)),
    (0.10, torso(0.12, 0.11, 0.1, -0.06)),
    (0.22, torso(0.09, 0.09, -0.08, -0.03)),
    (0.36, torso(0.07, 0.08, -0.2, 0.0)),
]
WOMAN_LEFT_ARM = [
    (0.02, arm(-0.66, 0.3, 1.55)),
    (0.26, arm(0.14, 0.27, 1.72, 0.1)),
    (0.52, arm(0.92, 0.1, 1.95, 0.28)),
    (0.76, arm(0.18, 0.28, 1.7, 0.1)),
]
HEAD = [(0.00, head(0.04, 0.03)), (0.10, head(0.08, 0.02)), (0.25, head(0.03, -0.02))]
LEFT_FOOT = [
    (0.00, foot(0.085, 0.345, 0.010, -0.10)),
    (0.08, foot(0.080, 0.045, 0.000, 0.02)),
    (0.15, foot(0.080, -0.215, 0.000, 0.30)),
    (TOE_OFF, foot(0.080, -0.480, 0.010, 0.95)),
    (0.33, foot(0.085, -0.600, 0.200, 1.35)),
    (0.46, foot(0.090, -0.390, 0.330, 1.35)),
    (0.58, foot(0.090, 0.010, 0.330, 0.80)),
    (0.72, foot(0.090, 0.360, 0.320, 0.30)),
    (0.87, foot(0.088, 0.445, 0.145, -0.12)),
]

if __name__ == "__main__":
    export(bake("action_run", NOMINAL_SECONDS, gait(MAN_PELVIS, MAN_TORSO, HEAD, MAN_LEFT_ARM, tracked(LEFT_FOOT, 0.105), (0.0, TOE_OFF))))
    export(bake("action_run_w", NOMINAL_SECONDS, gait(WOMAN_PELVIS, WOMAN_TORSO, HEAD, WOMAN_LEFT_ARM, tracked(LEFT_FOOT, 0.062), (0.0, TOE_OFF))))
