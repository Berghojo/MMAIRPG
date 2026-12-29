"""Eight metres of thick roots that break out of the street: Mossgrave's root paths are laid from it."""
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from hueter import blossoms, tuft, vine
from titan_kit import build

TRUNKS = (
    (((-2.6, 5.0, -1.4), (-2.1, 2.6, 0.7), (-0.6, 0.2, 1.2), (0.9, -2.4, 0.9), (1.5, -5.0, -1.2)), (0.46, 0.56, 0.6, 0.5, 0.34)),
    (((2.7, 5.0, -1.2), (1.7, 2.8, 0.5), (0.7, 0.4, 0.5), (-0.9, -2.2, 1.2), (-1.7, -5.0, -1.0)), (0.4, 0.5, 0.52, 0.46, 0.3)),
    (((-0.2, 5.2, -1.3), (0.6, 3.0, 1.2), (2.3, 0.6, 0.8), (2.7, -2.0, 0.5), (3.4, -4.6, -1.2)), (0.3, 0.38, 0.4, 0.33, 0.2)),
    (((-3.5, 4.4, -1.0), (-3.3, 1.8, 0.4), (-2.4, -0.6, 0.8), (-2.9, -2.8, 0.3), (-3.3, -5.0, -1.1)), (0.26, 0.34, 0.36, 0.3, 0.18)),
    (((1.0, 5.2, -1.0), (-0.9, 3.2, 0.4), (-1.8, 0.8, 0.5), (-0.2, -1.8, 0.4), (0.3, -5.0, -1.0)), (0.3, 0.4, 0.38, 0.36, 0.22)),
    (((3.6, 3.8, -0.9), (3.4, 1.4, 0.3), (2.0, -1.0, 1.2), (0.4, -3.0, 0.4), (-0.4, -5.2, -1.1)), (0.2, 0.28, 0.3, 0.26, 0.16)),
)
RUNNERS = 11


def tangle(p):
    for points, radii in TRUNKS:
        vine(p, points, radii, 8)
    for k in range(RUNNERS):
        side, y = 1 if k % 2 else -1, 4.4 - k * 0.85
        reach = 3.6 + 0.8 * math.sin(k * 2.1)
        p.curve("bark", ((side * 1.2, y, 0.5), (side * 2.4, y - 0.6, 0.9 + 0.3 * math.sin(k)), (side * reach, y - 0.4 + 0.9 * math.cos(k * 1.7), 0.1), (side * (reach + 1.0), y - 1.3, -0.6)), (0.2, 0.17, 0.12, 0.04), 6)
    tuft(p, (-1.0, 0.8, 1.5), 1.1, 0.2, 0.4, 0.5)
    tuft(p, (1.5, -1.6, 1.0), 0.9, -0.2, 1.7, 0.5)
    tuft(p, (-2.6, -2.4, 0.6), 0.7, 0.1, 2.9, 0.5)
    blossoms(p, (0.2, -0.4, 1.8), 0.9, 3)
    blossoms(p, (-2.4, 2.4, 0.9), 0.7, 2)


if __name__ == "__main__":
    build({"root_tangle": tangle})
