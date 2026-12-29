"""The elf woman's own hairstyle: long, loose, softly waved hair from a middle parting, held by a fine silver circlet with one stone."""
import numpy as np

from carved import ELF_FACE, ELF_NAPE, ELF_SKULL, ELF_WOMAN_EAR, both_sides, elf_woman
from civil_hair_e import parted_crown
from civil_kit import hair_clay, wave_lock, wave_pair
from mm_clay import Clay, curve_points

FRONT = ((2, 121, -31), (30, 113, -31), (57, 82, -50), (69, 26, -73), (73, -46, -68), (77, -128, -46), (72, -214, -34))
SECOND = ((6, 126, -40), (44, 118, -46), (69, 84, -76), (76, 18, -96), (74, -58, -92), (76, -140, -72), (68, -222, -56))
BEHIND_EAR = ((40, 126, -120), (68, 92, -146), (74, 26, -158), (72, -52, -148), (72, -132, -122), (62, -214, -96))
LOOSE = ((12, 119, -29), (46, 98, -36), (65, 48, -60), (65, -18, -66), (62, -84, -52), (60, -146, -42))
BAND = ((0, 104), (16, 105), (30, 103), (44, 99), (56, 93), (66, 86))
"""Seen from in front: how the circlet lies on brow and hair, as (x, y) from the middle outwards."""
SINK = (-0.6, -0.6, -0.4, -0.2, 0.6, 2.6)
"""How far each of those points lies below the surface it rests on: at the sides the band vanishes into the hair."""


def hair():
    clay = hair_clay(long=True)
    ELF_SKULL.cap(clay, 4.5, ELF_FACE, ELF_NAPE)
    clay.ball((0, -40, -194), (56, 130, 20), "add", 8)
    parted_crown(clay, (72, 26, -128))
    for x, z, phase in ((6, -226, 0.0), (26, -222, 2.0), (46, -212, 4.0), (62, -192, 1.0)):
        wave_pair(clay, [(x * 0.6, 108, -188), (x, 60, z + 4), (x * 1.06, -20, z - 4), (x * 1.12, -100, z - 6), (x * 1.12, -170, z - 8), (x, -236, z - 4)], 19.0, 7.0, 2.1, phase,
                  (1.0, 0.0, 0.3), (0, 20, -130))
    for path, width, sway, waves, phase in ((SECOND, 19.0, 4.0, 1.8, 0.6), (FRONT, 16.0, 4.5, 2.0, 0.0), (BEHIND_EAR, 19.0, 4.5, 1.8, 1.4)):
        wave_pair(clay, path, width, sway, waves, phase)
    wave_pair(clay, LOOSE, 8.0, 5.0, 1.6, 0.8)
    for side in (1, -1):
        clay.rod((side * 70, 22, -122), tuple(np.array(ELF_WOMAN_EAR) * (side * 1.08, 1.03, 1.0)), 13, 7, "cut", 1.0)
    return clay


def front_of(clay, x, y):
    """z of the foremost surface of the clay before the point (x, y) of the face."""
    depths = np.arange(20.0, -140.0, -0.5)
    inside = clay.sample(np.stack([np.full_like(depths, x), np.full_like(depths, y), depths], 1)) < 0
    return float(depths[inside.argmax()]) if inside.any() else -140.0


def circlet_path():
    """The band on the hair where there is hair, on the brow elsewhere."""
    under = (hair(), elf_woman())
    path = [(x, y, max(front_of(c, x, y) for c in under) - sink) for (x, y), sink in zip(BAND, SINK)]
    return curve_points([(*p, 0.0) for p in path], 3)[:, :3].tolist()


def circlet():
    """Small leaves of silver threaded on a fine wire, the stone in a beaded setting, a drop below."""
    clay = Clay((-100, 40, -120), (100, 130, 20), 0.6)
    line = circlet_path()
    for side in both_sides(line):
        for k, (a, b) in enumerate(zip(side, side[1:])):
            a, b = np.array(a), np.array(b)
            clay.rod(a, b, 1.15, 1.15, "add", 0.3)
            clay.ball(tuple((a + b) / 2 + (0, 1.3 if k % 2 else -1.3, 0)), (2.9, 1.8, 1.5), "add", 0.3)
    x, y, z = line[0]
    for turn in np.arange(12) * np.pi / 6:
        clay.ball((x + 4.8 * np.sin(turn), y - 2 + 6.1 * np.cos(turn), z + 1.0), 1.6, "add", 0.3)
    clay.rod((x, y - 9, z + 0.8), (x, y - 13, z + 0.8), 0.7, 0.7, "add", 0.3)
    clay.ball((x, y - 15.5, z + 1.2), (1.7, 2.6, 1.7), "add", 0.3)
    return clay


def stone():
    clay = Clay((-10, 70, -60), (10, 115, 20), 0.5)
    x, y, z = circlet_path()[0]
    clay.ball((x, y - 2, z + 1.2), (3.6, 4.8, 2.6), "add", 0.2)
    return clay


PARTS = (hair, circlet, stone)
