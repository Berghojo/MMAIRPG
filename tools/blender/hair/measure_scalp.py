"""Measures how far the real scalp stands off the nominal skull of hair_kit.py and writes scalp.json next to it.

Reference heads: mm_charview --archetype 6|4 --naked --body-obj build/outfit_reference/face_{m,f}.obj
Run:  python -I measure_scalp.py"""
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from beard_styles import LAYOUT_EYE_Y, LAYOUT_EYE_Z, ROOT, Face
from hair_kit import SCALP_AZIMUTHS, SCALP_ELEVATIONS, SCALP_FILE, SCALP_LOWEST, SKULL_C, nominal_skull
from mathutils import Vector

EAR_AZIMUTH, EAR_TOP = (1.18, 1.86), -0.16
MOST = 0.012


def from_layout(face, p):
    y, z = p.y - LAYOUT_EYE_Y, p.z - LAYOUT_EYE_Z
    return Vector((p.x * face.sx, face.eye_y + y * (face.sy_up if y >= 0.0 else face.sy_low),
                   face.eye_z + z * (face.sz_front if z >= 0.0 else face.sz_back)))


def offset(face, az, el):
    if EAR_AZIMUTH[0] < az < EAR_AZIMUTH[1]:
        el = max(el, EAR_TOP)
    centre = Vector(SKULL_C)
    skull = nominal_skull(az, el)[0]
    start, through = from_layout(face, centre + (skull - centre) * 3.0), from_layout(face, centre)
    hit = face.tree.ray_cast(start, (through - start).normalized(), 1.0)[0]
    return min((face.into_layout(hit) - centre).length - (skull - centre).length, MOST) if hit else 0.0


def main():
    faces = [Face(os.path.join(ROOT, "build", "outfit_reference", name)) for name in ("face_m.obj", "face_f.obj")]
    table = []
    for row in range(SCALP_ELEVATIONS):
        el = SCALP_LOWEST + (math.pi / 2 - SCALP_LOWEST) * row / (SCALP_ELEVATIONS - 1)
        table.append([round(max(0.5 * (offset(f, az, el) + offset(f, -az, el)) for f in faces), 5)
                      for az in (math.pi * k / (SCALP_AZIMUTHS - 1) for k in range(SCALP_AZIMUTHS))])
    with open(SCALP_FILE, "w") as out:
        json.dump(table, out)
    print(f"{SCALP_FILE}: {min(map(min, table)) * 1000:.1f} .. {max(map(max, table)) * 1000:.1f} mm")


if __name__ == "__main__":
    main()
