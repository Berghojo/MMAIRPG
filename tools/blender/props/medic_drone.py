import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import box, frame, lathe, ring, sweep, tube
from mm_steam import rivet

LODS = [{"round": 20, "detail": True}, {"round": 12, "detail": False}, {"round": 6, "detail": False}]

BODY = [(0, -0.13), (0.06, -0.125), (0.13, -0.085), (0.165, -0.02), (0.165, 0.03), (0.13, 0.085), (0.06, 0.115), (0, 0.12)]
FLASK = [(0, -0.31), (0.03, -0.305), (0.048, -0.27), (0.048, -0.17), (0.03, -0.135), (0, -0.13)]
ARMS = [(0.21, 0.2), (-0.21, 0.2), (0.21, -0.2), (-0.21, -0.2)]
ROTOR_HEIGHT, ROTOR_RADIUS = 0.1, 0.105


def upright(x=0.0, y=0.0, z=0.0):
    return frame((x, y, z), (0, 1, 0))


def rotor_ring(x, z, corners, thickness, sides):
    points = [(x + ROTOR_RADIUS * math.cos(2 * math.pi * k / corners), ROTOR_HEIGHT, z + ROTOR_RADIUS * math.sin(2 * math.pi * k / corners)) for k in range(corners)]
    return sweep(thickness, points, sides, closed=True)


def build(model, lod):
    d = LODS[lod]
    n = d["round"]
    model.add("body", "TRIM", lathe(BODY, n, upright()))
    model.add("belt", "METAL", ring(0.178, 0.15, -0.012, 0.02, n, upright()))
    model.add("flask", "GLOW", lathe(FLASK, n, upright()))
    model.add("cross", "GLOW", [box((0, 0.03, 0.17), (0.022, 0.06, 0.022), 0.0, 1), box((0, 0.03, 0.17), (0.06, 0.022, 0.022), 0.0, 1)])
    model.add("arms", "METAL", [sweep(0.013, [(x * 0.55, 0.02, z * 0.55), (x * 0.85, 0.05, z * 0.85), (x, 0.09, z)], 6 if d["detail"] else 4) for x, z in ARMS])
    model.add("rotor_rings", "TRIM", [rotor_ring(x, z, n, 0.009, 6 if d["detail"] else 3) for x, z in ARMS])
    model.add("blades", "METAL", [box((x, ROTOR_HEIGHT, z), (ROTOR_RADIUS * 0.95, 0.003, 0.014), 0.0, 1) for x, z in ARMS])
    if not d["detail"]:
        return
    model.add("cage", "METAL", [ring(0.056, 0.046, y, y + 0.012, n, upright()) for y in (-0.19, -0.26)])
    model.add("needle", "METAL", tube(0.006, -0.39, -0.3, 8, 0.002, upright()))
    model.add("eyes", "GLOW", [lathe([(0, 0), (0.022, 0), (0.018, 0.018), (0, 0.024)], 10, frame((s * 0.095, 0.045, 0.125), (s * 0.55, 0.2, 1))) for s in (-1, 1)])
    model.add("rivets", "METAL", [rivet((0.178 * math.sin(a), 0.004, 0.178 * math.cos(a)), (math.sin(a), 0, math.cos(a)), 0.008) for a in (2 * math.pi * (k + 0.5) / 12 for k in range(12))])
    model.add("hubs", "TRIM", [tube(0.016, 0.075, 0.115, 8, 0.004, upright(x, 0, z)) for x, z in ARMS])


if __name__ == "__main__":
    author("medic_drone", len(LODS), build, views=((0.6, 0.35, 1.1), (-0.9, 0.5, -0.7)), target=(0, -0.05, 0.0), lens=50)
