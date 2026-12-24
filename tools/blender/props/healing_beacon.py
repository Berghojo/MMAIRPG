import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import box, frame, lathe, ring, rotate, sweep
from mm_steam import rivet

LODS = [{"round": 24, "detail": True}, {"round": 14, "detail": False}, {"round": 8, "detail": False}]

FOOT = [(0, 0.0), (0.27, 0.0), (0.285, 0.02), (0.27, 0.05), (0.23, 0.065), (0.215, 0.11), (0.235, 0.13), (0.235, 0.15), (0, 0.15)]
GLASS = [(0, 0.15), (0.165, 0.15), (0.185, 0.24), (0.185, 0.42), (0.16, 0.5), (0, 0.5)]
ROOF = [(0, 0.5), (0.235, 0.5), (0.25, 0.525), (0.22, 0.56), (0.15, 0.605), (0.13, 0.65), (0.085, 0.68), (0.05, 0.72), (0.03, 0.735), (0, 0.735)]
POSTS = 6


def around(radius, angle, height):
    return (radius * math.sin(angle), height, radius * math.cos(angle))


def build(model, lod):
    d = LODS[lod]
    n = d["round"]
    upward = frame((0, 0, 0), (0, 1, 0))
    model.add("foot", "TRIM", lathe(FOOT, n, upward))
    model.add("glass", "GLOW", lathe(GLASS, n, upward))
    model.add("roof", "TRIM", lathe(ROOF, n, upward))
    posts, crosses = [], []
    for k in range(POSTS):
        a = 2 * math.pi * (k + 0.5) / POSTS
        posts.append(sweep(0.014 if lod < 2 else 0.018, [around(0.22, a, 0.13), around(0.232, a, 0.25), around(0.232, a, 0.41), around(0.215, a, 0.51)], 8 if d["detail"] else 4))
        turn = rotate(360.0 * k / POSTS, "Y")
        crosses += [box((0, 0.33, 0.19), (0.018, 0.062, 0.008), 0.0, 1, turn), box((0, 0.33, 0.19), (0.056, 0.02, 0.008), 0.0, 1, turn)]
    model.add("posts", "METAL", posts)
    if lod < 2:
        model.add("crosses", "TRIM", crosses)
        loop = [(0.06 * math.sin(2 * math.pi * k / 14), 0.79 - 0.06 * math.cos(2 * math.pi * k / 14), 0) for k in range(14)]
        model.add("handle", "METAL", sweep(0.012, loop, 8 if d["detail"] else 5, closed=True))
    if d["detail"]:
        model.add("bands", "METAL", [ring(0.2, 0.18, y, y + 0.014, n, upward) for y in (0.215, 0.43)])
        model.add("rivets", "METAL", [rivet(around(0.235, 2 * math.pi * k / 12, 0.14), around(1, 2 * math.pi * k / 12, 0), 0.008) for k in range(12)])
        model.add("feet", "METAL", [box((0, 0.02, 0.29), (0.04, 0.02, 0.03), 0.008, 2, rotate(60.0 * k, "Y")) for k in range(6)])


if __name__ == "__main__":
    author("healing_beacon", len(LODS), build, views=((0.9, 0.7, 1.2), (-1.2, 0.5, -0.6)), target=(0, 0.38, 0.0), lens=45)
