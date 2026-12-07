"""Generates rich equirectangular concept-art skyboxes for Aetherhaven and Atoxic.

These maps drive BOTH the sky backdrop and the engine's IBL cubemap (irradiance + prefiltered specular),
so warm sunset radiance and lower-hemisphere golden bounce directly make brass airships, gilded spires,
copper domes, and water reflections match docs/concept/city_aetherhaven.png and city_atoxic_underground.png.
"""

import math
import os

import numpy as np
from PIL import Image

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "maps")


def _smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def _fbm_sphere(dx, dy, dz, freq=3.0, octaves=5, seed=1):
    out = np.zeros_like(dx, dtype=np.float64)
    amp, norm = 1.0, 0.0
    for o in range(octaves):
        f = freq * (2.0 ** o)
        px = dx * f + seed * 13.7 + o * 5.3
        py = dy * f + seed * 29.1 + o * 11.7
        pz = dz * f + seed * 47.3 + o * 7.9
        n = (
            np.sin(px * 1.13 + np.cos(py * 1.37 + pz * 0.91))
            * np.cos(pz * 1.29 - np.sin(px * 0.83 + py * 1.19))
            + np.sin(py * 1.71 + pz * 1.07) * 0.5
        ) * 0.5 + 0.5
        out += n * amp
        norm += amp
        amp *= 0.5
    return out / norm


def paint_aetherhaven(w=2048, h=1024):
    u = (np.arange(w, dtype=np.float64) + 0.5) / w
    v = (np.arange(h, dtype=np.float64) + 0.5) / h
    az = (u * 2.0 - 1.0) * math.pi
    el = (v - 0.5) * math.pi
    AZ, EL = np.meshgrid(az, el)
    ce = np.cos(EL)
    DX, DY, DZ = ce * np.cos(AZ), np.sin(EL), ce * np.sin(AZ)

    # Golden-hour sun aligned with Aetherhaven's sun direction
    sun = np.array([0.46, 0.28, 0.84], dtype=np.float64)
    sun /= np.linalg.norm(sun)
    mu = np.clip(DX * sun[0] + DY * sun[1] + DZ * sun[2], -1.0, 1.0)

    # Sky vertical gradient: radiant golden-apricot horizon -> rose-gold -> twilight cobalt zenith
    up = np.clip(DY, 0.0, 1.0)
    horizon_col = np.array([1.00, 0.72, 0.40])
    mid_col = np.array([0.84, 0.56, 0.46])
    zenith_col = np.array([0.24, 0.34, 0.56])
    t1 = _smoothstep(0.0, 0.24, up)[..., None]
    t2 = _smoothstep(0.18, 0.78, up)[..., None]
    sky = horizon_col * (1.0 - t1) + mid_col * t1
    sky = sky * (1.0 - t2) + zenith_col * t2

    # Warm solar scattering halo & crisp golden sun disk
    sun_glow = (np.power(np.clip(mu, 0.0, 1.0), 6.0) * 0.55 + np.power(np.clip(mu, 0.0, 1.0), 48.0) * 0.95)[..., None]
    sun_disk = _smoothstep(0.9986, 0.9996, mu)[..., None]
    sky = sky + sun_glow * np.array([1.00, 0.76, 0.42]) + sun_disk * np.array([1.40, 1.22, 0.92])

    # Volumetric golden-hour backlit cumulus cloud decks
    cloud_n = _fbm_sphere(DX * 1.15, DY * 3.2, DZ * 1.15, freq=2.6, octaves=6, seed=17)
    cloud_detail = _fbm_sphere(DX * 2.4, DY * 5.0, DZ * 2.4, freq=4.5, octaves=4, seed=41)
    band = _smoothstep(0.02, 0.14, up) * (1.0 - _smoothstep(0.42, 0.88, up))
    density = _smoothstep(0.46, 0.76, cloud_n * 0.78 + cloud_detail * 0.22) * band
    lit = np.clip(0.35 + 0.65 * np.power(np.clip(mu * 0.5 + 0.5, 0.0, 1.0), 2.2) + (1.0 - cloud_n) * 0.25, 0.0, 1.0)
    cloud_shadow = np.array([0.36, 0.31, 0.42])
    cloud_gold = np.array([1.00, 0.82, 0.54])
    cloud_rim = np.power(np.clip(mu, 0.0, 1.0), 8.0) * (1.0 - density * 0.5)
    cloud_col = cloud_shadow * (1.0 - lit[..., None]) + cloud_gold * lit[..., None] + cloud_rim[..., None] * np.array([0.85, 0.58, 0.25])
    sky = sky * (1.0 - density[..., None] * 0.84) + cloud_col * (density[..., None] * 0.84)

    # Distant misty alpine mountain range framing the horizon (0..8 deg elevation)
    ridge1 = (
        0.042
        + 0.036 * np.abs(np.sin(AZ * 3.0 + 0.4))
        + 0.024 * np.abs(np.sin(AZ * 7.0 - 1.1))
        + 0.015 * np.abs(np.cos(AZ * 13.0 + 0.7))
        + 0.008 * np.sin(AZ * 29.0)
    )
    ridge2 = (
        0.024
        + 0.022 * np.abs(np.cos(AZ * 4.0 + 1.8))
        + 0.014 * np.abs(np.sin(AZ * 11.0 + 0.5))
        + 0.007 * np.cos(AZ * 23.0)
    )
    far_mtn = (1.0 - _smoothstep(ridge1 - 0.004, ridge1 + 0.003, DY)) * _smoothstep(-0.02, 0.005, DY)
    near_mtn = (1.0 - _smoothstep(ridge2 - 0.003, ridge2 + 0.002, DY)) * _smoothstep(-0.02, 0.005, DY)
    snow = _smoothstep(ridge1 - 0.022, ridge1 - 0.002, DY) * (0.45 + 0.55 * np.clip(mu, 0.0, 1.0))
    far_col = np.array([0.46, 0.44, 0.56]) * (1.0 - snow[..., None] * 0.45) + np.array([0.96, 0.82, 0.66]) * (snow[..., None] * 0.45)
    near_col = np.array([0.36, 0.34, 0.42]) + np.array([0.32, 0.22, 0.14]) * np.clip(mu, 0.0, 1.0)[..., None]
    sky = sky * (1.0 - far_mtn[..., None] * 0.78) + far_col * (far_mtn[..., None] * 0.78)
    sky = sky * (1.0 - near_mtn[..., None] * 0.86) + near_col * (near_mtn[..., None] * 0.86)

    # Warm golden-amber lower hemisphere bounce so metallic brass & copper gleam instead of turning dark
    below = _smoothstep(0.02, -0.22, DY)[..., None]
    ground_bounce = np.array([0.52, 0.39, 0.27]) + np.array([0.16, 0.11, 0.06]) * np.clip(mu * 0.5 + 0.5, 0.0, 1.0)[..., None]
    col = sky * (1.0 - below) + ground_bounce * below

    img = np.clip(np.power(np.clip(col, 0.0, 1.0), 1.0 / 1.05) * 255.0, 0, 255).astype(np.uint8)
    os.makedirs(OUT_DIR, exist_ok=True)
    out_path = os.path.join(OUT_DIR, "sky_aetherhaven.png")
    Image.fromarray(img, "RGB").save(out_path, optimize=True)
    print(f"Wrote {out_path} ({w}x{h})")


def paint_atoxic(w=2048, h=1024):
    u = (np.arange(w, dtype=np.float64) + 0.5) / w
    v = (np.arange(h, dtype=np.float64) + 0.5) / h
    az = (u * 2.0 - 1.0) * math.pi
    el = (v - 0.5) * math.pi
    AZ, EL = np.meshgrid(az, el)
    ce = np.cos(EL)
    DX, DY, DZ = ce * np.cos(AZ), np.sin(EL), ce * np.sin(AZ)

    rock = _fbm_sphere(DX, DY * 1.4, DZ, freq=3.5, octaves=5, seed=73)
    up = np.clip(DY, 0.0, 1.0)
    # Deep abyssal slate cavern dome with soft glowing turquoise skylight shafts overhead
    base = np.array([0.04, 0.11, 0.14]) * (1.0 - up[..., None]) + np.array([0.07, 0.24, 0.26]) * up[..., None]
    shafts = _smoothstep(0.42, 0.92, up) * _smoothstep(0.45, 0.85, rock)
    col = base * (0.65 + 0.55 * rock[..., None]) + shafts[..., None] * np.array([0.16, 0.62, 0.58])

    # Subtle directional quarter glow in lower hemisphere (west molten orange, east turquoise, north sapphire, south amber)
    below = _smoothstep(0.08, -0.30, DY)
    w_melt = np.clip(-DX, 0.0, 1.0)
    e_reac = np.clip(DX, 0.0, 1.0)
    n_kav = np.clip(-DZ, 0.0, 1.0)
    s_tief = np.clip(DZ, 0.0, 1.0)
    q_glow = (
        w_melt[..., None] * np.array([0.36, 0.15, 0.06])
        + e_reac[..., None] * np.array([0.08, 0.30, 0.28])
        + n_kav[..., None] * np.array([0.08, 0.18, 0.34])
        + s_tief[..., None] * np.array([0.28, 0.16, 0.10])
    )
    col = col * (1.0 - below[..., None] * 0.65) + q_glow * (below[..., None] * 0.85)

    img = np.clip(col * 255.0, 0, 255).astype(np.uint8)
    os.makedirs(OUT_DIR, exist_ok=True)
    out_path = os.path.join(OUT_DIR, "sky_atoxic.png")
    Image.fromarray(img, "RGB").save(out_path, optimize=True)
    print(f"Wrote {out_path} ({w}x{h})")


if __name__ == "__main__":
    paint_aetherhaven()
    paint_atoxic()
