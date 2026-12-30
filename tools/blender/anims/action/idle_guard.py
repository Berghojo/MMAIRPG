"""Shield stance, weapon drawn: braced behind the shield, wide and low, a slower heave than the light stance.

Run: python -I tools/blender/anims/action/idle_guard.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_keyrig import Track, arm, bake, export, foot, head, pelvis, torso

SECONDS = 1.8

MAN = {
    "pelvis": Track([
        (0.00, pelvis(0.012, -0.068, 0.036, 0.03, -0.28, 0.015)),
        (0.24, pelvis(0.004, -0.059, 0.026, 0.01, -0.26, 0.004)),
        (0.50, pelvis(-0.012, -0.070, 0.002, 0.03, -0.31, -0.015)),
        (0.76, pelvis(-0.004, -0.061, 0.014, 0.01, -0.28, -0.004)),
    ]),
    "torso": Track([
        (0.06, torso(0.188, 0.05, -0.30, -0.015, -0.03)),
        (0.30, torso(0.158, 0.00, -0.27, 0.000, 0.03)),
        (0.56, torso(0.188, 0.05, -0.35, 0.015, -0.03)),
        (0.82, torso(0.158, 0.00, -0.31, 0.000, 0.03)),
    ]),
    "head": Track([(0.08, head(0.07, -0.01)), (0.32, head(0.03, 0.00)), (0.58, head(0.07, -0.02)), (0.84, head(0.03, -0.01))]),
    "arm_l": Track([(0.10, arm(0.85, 0.15, 1.50, 0.40)), (0.35, arm(0.78, 0.19, 1.42, 0.40)), (0.60, arm(0.88, 0.15, 1.54, 0.40)), (0.85, arm(0.80, 0.19, 1.44, 0.40))]),
    "arm_r": Track([(0.10, arm(0.10, 0.41, 0.95, 0.20)), (0.35, arm(0.04, 0.45, 0.86, 0.20)), (0.60, arm(0.12, 0.41, 0.98, 0.20)), (0.85, arm(0.05, 0.45, 0.88, 0.20))]),
    "foot_l": Track([(0.0, foot(0.225, 0.211))]),
    "foot_r": Track([(0.0, foot(0.245, -0.187, 0.0, 0.14)), (0.5, foot(0.245, -0.187, 0.0, 0.06))]),
}

"""Behind the shield, side on: the hip carries the weight, the knees stay springy."""
WOMAN_SECONDS = 2.0
WOMAN = {
    "pelvis": Track([
        (0.00, pelvis(0.026, -0.053, 0.060, 0.01, -0.38, 0.050)),
        (0.24, pelvis(0.020, -0.043, 0.052, -0.01, -0.35, 0.060)),
        (0.50, pelvis(-0.008, -0.055, 0.026, 0.01, -0.42, 0.005)),
        (0.76, pelvis(0.010, -0.045, 0.040, -0.01, -0.38, 0.035)),
    ]),
    "torso": Track([
        (0.06, torso(0.168, 0.04, -0.34, -0.035, -0.03)),
        (0.30, torso(0.138, -0.01, -0.30, -0.040, 0.03)),
        (0.56, torso(0.168, 0.04, -0.40, 0.000, -0.03)),
        (0.82, torso(0.138, -0.01, -0.35, -0.020, 0.03)),
    ]),
    "head": Track([(0.08, head(0.06, 0.00, 0.02)), (0.32, head(0.02, 0.01, 0.02)), (0.58, head(0.06, -0.02, 0.00)), (0.84, head(0.02, 0.00, 0.01))]),
    "arm_l": Track([(0.10, arm(0.82, 0.13, 1.54, 0.40)), (0.35, arm(0.74, 0.17, 1.44, 0.40)), (0.60, arm(0.86, 0.13, 1.60, 0.40)), (0.85, arm(0.76, 0.17, 1.47, 0.40))]),
    "arm_r": Track([(0.10, arm(0.08, 0.36, 1.02, 0.20)), (0.35, arm(0.01, 0.41, 0.90, 0.20)), (0.60, arm(0.10, 0.36, 1.06, 0.20)), (0.85, arm(0.02, 0.41, 0.93, 0.20))]),
    "foot_l": Track([(0.0, foot(0.135, 0.203))]),
    "foot_r": Track([(0.0, foot(0.170, -0.168, 0.0, 0.18)), (0.5, foot(0.170, -0.168, 0.0, 0.06))]),
}

if __name__ == "__main__":
    export(bake("action_idle_guard", SECONDS, MAN))
    export(bake("action_idle_guard_w", WOMAN_SECONDS, WOMAN))
