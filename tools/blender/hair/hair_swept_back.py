import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from hair_kit import Model, finish_hair, scalp_cap, skull_lock

LODS = [
    {"cap_u": 28, "cap_v": 14, "locks": 22, "v_segs": 13},
    {"cap_u": 18, "cap_v": 9, "locks": 12, "v_segs": 8},
    {"cap_u": 10, "cap_v": 5, "locks": 0, "v_segs": 5},
]


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    hair = [scalp_cap(d["cap_u"], d["cap_v"], lift=0.011, hairline_el=0.46, nape_el=-0.56, ear_clear=True)]

    # Heroic swept-back wavy dark locks (Feldscher M / Surgeon in classes_lineup_ingame.png!)
    n = d["locks"]
    for i in range(n):
        frac = (i + 0.5) / n
        az0 = -1.25 + 2.50 * frac
        # Sweep up and back over the crown to the back of the head with gentle waves
        el0 = 0.44 - 0.14 * (abs(az0) / 1.25)
        az_mid = az0 * 1.18 + 0.14 * math.sin(i * 1.3)
        az_end = (math.pi - 0.45 * abs(az0)) * (1.0 if az0 >= 0 else -1.0)
        pts = [
            (az0, el0),
            (az_mid * 0.85, 0.92 + 0.14 * (1.0 - abs(az0) / 1.4)),
            (az_end * 0.95, 0.25 - 0.25 * (i % 2)),
            (az_end, -0.54 - 0.08 * (i % 3)),
        ]
        lift_amp = 0.022 if abs(az0) < 0.7 else 0.015
        hair.append(skull_lock(
            pts,
            lambda t, la=lift_amp: 0.010 + la * math.sin(math.pi * (t ** 0.78)),
            lambda t: 0.0185 * (0.48 + 0.75 * math.sin(math.pi * t * 0.9)) * (1.0 - 0.75 * (t ** 2.2)),
            lambda t: 0.0105 * (0.55 + 0.55 * math.sin(math.pi * t)) * (1.0 - 0.70 * (t ** 2.0)),
            v_segs=d["v_segs"],
            ridge=0.56,
        ))

    # Loose temple wave lock on each side
    for side in (-1.0, 1.0):
        pts = [(side * 0.65, 0.48), (side * 0.92, 0.26), (side * 1.15, -0.05), (side * 1.25, -0.32)]
        hair.append(skull_lock(
            pts,
            lambda t: 0.012 + 0.007 * math.sin(math.pi * t),
            lambda t: 0.014 * (0.5 + 0.65 * math.sin(math.pi * t)) * (1.0 - 0.75 * t * t),
            lambda t: 0.0075 * (0.6 + 0.4 * math.sin(math.pi * t)),
            v_segs=max(5, d["v_segs"] - 3),
            ridge=0.58,
        ))

    model.add("hair", "HAIR", hair)


if __name__ == "__main__":
    finish_hair("hair_swept_back", LODS, build)
