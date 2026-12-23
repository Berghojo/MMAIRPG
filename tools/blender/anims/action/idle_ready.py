"""Ready idle, weapon stowed: staggered feet, weight on the balls of the feet, a quick breath and a restless sway.

The feet never move; pelvis, chest and arms overlap by a few frames so the bounce travels up the body.
Run: python -I tools/blender/anims/action/idle_ready.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_keyrig import Track, arm, bake, export, foot, head, pelvis, torso

SECONDS = 2.4

TRACKS = {
    "pelvis": Track([
        (0.00, pelvis(0.022, -0.085, 0.012, 0.06, -0.20, 0.025)),
        (0.25, pelvis(0.006, -0.060, 0.004, 0.05, -0.18, 0.005)),
        (0.50, pelvis(-0.022, -0.090, -0.008, 0.06, -0.23, -0.025)),
        (0.75, pelvis(-0.004, -0.062, 0.002, 0.05, -0.20, -0.005)),
    ]),
    "torso": Track([
        (0.05, torso(0.08, 0.08, -0.08, -0.020, -0.02)),
        (0.30, torso(0.04, 0.02, -0.05, 0.000, 0.05)),
        (0.55, torso(0.08, 0.08, -0.13, 0.020, -0.02)),
        (0.80, torso(0.04, 0.02, -0.09, 0.000, 0.05)),
    ]),
    "head": Track([
        (0.08, head(0.03, -0.02, 0.010)), (0.33, head(-0.01, 0.02)),
        (0.58, head(0.03, 0.03, -0.010)), (0.83, head(-0.01, 0.00)),
    ]),
    "arm_l": Track([
        (0.10, arm(0.24, 0.26, 0.72, 0.15, 0.10)), (0.35, arm(0.17, 0.32, 0.60, 0.15, 0.05)),
        (0.60, arm(0.27, 0.27, 0.78, 0.15, 0.10)), (0.85, arm(0.18, 0.32, 0.62, 0.15, 0.05)),
    ]),
    "arm_r": Track([
        (0.10, arm(0.02, 0.28, 0.66, 0.15, 0.10)), (0.35, arm(-0.04, 0.34, 0.54, 0.15, 0.05)),
        (0.60, arm(0.05, 0.28, 0.70, 0.15, 0.10)), (0.85, arm(-0.03, 0.34, 0.56, 0.15, 0.05)),
    ]),
    "foot_l": Track([(0.0, foot(0.165, 0.170))]),
    "foot_r": Track([(0.0, foot(0.175, -0.170, 0.0, 0.22)), (0.5, foot(0.175, -0.170, 0.0, 0.10))]),
}

if __name__ == "__main__":
    export(bake("action_idle", SECONDS, TRACKS))
