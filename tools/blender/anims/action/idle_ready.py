"""Ready idle, weapon stowed: staggered feet, weight on the balls of the feet, a quick breath and a restless sway.

The feet never move; pelvis, chest and arms overlap by a few frames so the bounce travels up the body.
Run: python -I tools/blender/anims/action/idle_ready.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_keyrig import Track, arm, bake, export, foot, head, pelvis, torso

SECONDS = 2.4

MAN = {
    "pelvis": Track([
        (0.00, pelvis(0.022, -0.002, 0.012, -0.04, -0.20, 0.025)),
        (0.25, pelvis(0.006, 0.013, 0.004, -0.05, -0.18, 0.005)),
        (0.50, pelvis(-0.022, -0.002, -0.008, -0.04, -0.23, -0.025)),
        (0.75, pelvis(-0.004, 0.013, 0.002, -0.05, -0.20, -0.005)),
    ]),
    "torso": Track([
        (0.05, torso(0.155, 0.01, -0.08, -0.020, -0.02)),
        (0.30, torso(0.115, -0.05, -0.05, 0.000, 0.05)),
        (0.55, torso(0.155, 0.01, -0.13, 0.020, -0.02)),
        (0.80, torso(0.115, -0.05, -0.09, 0.000, 0.05)),
    ]),
    "head": Track([
        (0.08, head(0.03, -0.02, 0.010)), (0.33, head(-0.01, 0.02)),
        (0.58, head(0.03, 0.03, -0.010)), (0.83, head(-0.01, 0.00)),
    ]),
    "arm_l": Track([
        (0.10, arm(0.24, 0.35, 0.72, 0.15, 0.07)), (0.35, arm(0.17, 0.41, 0.60, 0.15, 0.05)),
        (0.60, arm(0.27, 0.36, 0.78, 0.15, 0.10)), (0.85, arm(0.18, 0.41, 0.62, 0.15, 0.05)),
    ]),
    "arm_r": Track([
        (0.10, arm(0.02, 0.37, 0.66, 0.15, 0.10)), (0.35, arm(-0.04, 0.43, 0.54, 0.15, 0.05)),
        (0.60, arm(0.05, 0.37, 0.70, 0.15, 0.10)), (0.85, arm(-0.03, 0.43, 0.56, 0.15, 0.05)),
    ]),
    "foot_l": Track([(0.0, foot(0.165, 0.105))]),
    "foot_r": Track([(0.0, foot(0.175, -0.095, 0.0, 0.10)), (0.5, foot(0.175, -0.095, 0.0, 0.04))]),
}

"""Weight on the left hip, right knee loose; the hips change side slowly while the shoulders lean the other way."""
WOMAN_SECONDS = 3.6
WOMAN = {
    "pelvis": Track([
        (0.00, pelvis(0.046, 0.014, 0.018, -0.05, -0.16, 0.105)),
        (0.22, pelvis(0.040, 0.016, 0.016, -0.06, -0.13, 0.090)),
        (0.50, pelvis(0.012, 0.006, 0.008, -0.05, -0.20, 0.030)),
        (0.75, pelvis(0.034, 0.016, 0.014, -0.06, -0.18, 0.080)),
    ]),
    "torso": Track([
        (0.05, torso(0.095, -0.02, -0.05, -0.055, -0.02)),
        (0.27, torso(0.075, -0.07, -0.02, -0.045, 0.03)),
        (0.55, torso(0.105, -0.02, -0.11, -0.010, -0.02)),
        (0.80, torso(0.075, -0.07, -0.08, -0.040, 0.03)),
    ]),
    "head": Track([(0.08, head(0.02, 0.04, 0.045)), (0.33, head(-0.02, 0.07, 0.030)), (0.60, head(0.02, -0.03, 0.000)), (0.84, head(-0.01, 0.00, 0.030))]),
    "arm_l": Track([(0.10, arm(0.10, 0.33, 0.42, 0.20, 0.12)), (0.36, arm(0.05, 0.37, 0.34, 0.20, 0.06)), (0.62, arm(0.13, 0.30, 0.48, 0.20, 0.12)), (0.87, arm(0.06, 0.35, 0.36, 0.20, 0.06))]),
    "arm_r": Track([(0.10, arm(0.00, 0.27, 0.46, 0.20, 0.12)), (0.36, arm(-0.05, 0.31, 0.38, 0.20, 0.06)), (0.62, arm(0.03, 0.31, 0.50, 0.20, 0.12)), (0.87, arm(-0.04, 0.29, 0.40, 0.20, 0.06))]),
    "foot_l": Track([(0.0, foot(0.095, -0.045))]),
    "foot_r": Track([(0.0, foot(0.150, 0.030, 0.0, 0.10)), (0.5, foot(0.150, 0.030, 0.0, 0.02))]),
}

if __name__ == "__main__":
    export(bake("action_idle", SECONDS, MAN))
    export(bake("action_idle_w", WOMAN_SECONDS, WOMAN))
