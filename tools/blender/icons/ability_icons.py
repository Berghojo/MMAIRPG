"""Painted pictures of the 25 class abilities (one scene per ability) in assets/abilities/icons.png.

    python -I tools/blender/icons/ability_icons.py [ability ...] [--jobs 3]

Without names all are painted. A named one is replaced in the finished sheet."""
import argparse
import os
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import icon_stage as stage
from icon_paint import Canvas, blurred, cloud, colour, smooth

SHEET = os.path.join(stage.ROOT, "assets", "abilities", "icons.png")
CELL = 192
ROWS = (("piston_strike", "iron_bastion", "steam_charge", "seismic_hammer", "fortress_protocol"),
        ("lantern_pulse", "aether_infusion", "restoration_beacon", "emergency_ward", "lifeline_protocol"),
        ("twin_arc", "shadowstep", "whirlwind", "phantom_guard", "eclipse_dance"),
        ("aether_pulse", "powder_mine", "scatter_shot", "grapple_hook", "air_strike"),
        ("ronin_great_arc", "ronin_steam_moon", "ronin_iron_stance", "ronin_cloud_path", "ronin_sky_seal"))

EMBER, FIRE, GOLD, SUN = colour("a02808"), colour("ff7414"), colour("ffb030"), colour("ffe09a")
RUST_DARK, COAL = colour("3a1408"), colour("120a08")
TEAL, JADE, MINT, DEEP_SEA = colour("18d8a0"), colour("0a8a68"), colour("b8ffe0"), colour("04201c")
VIOLET, ORCHID, LILAC, NIGHT = colour("9a34ff"), colour("d060ff"), colour("ecd0ff"), colour("12061e")
CRIMSON, BLOOD = colour("ff1c3c"), colour("4c0412")
AZURE, SKY, ICE, DEEP_BLUE = colour("2090ff"), colour("5cc4ff"), colour("d4f2ff"), colour("061428")
MIST, SLATE = colour("a8c0dc"), colour("1c2c44")
WARM_LIGHT, COOL_LIGHT = (1.0, 0.93, 0.82), (0.86, 0.94, 1.0)


def light_of(tone):
    return tuple(float(v) for v in tone / tone.max())


class Scene:
    def __init__(self, folder):
        self.folder = folder
        self.canvas = Canvas(stage.SIZE)
        stage.clear()

    def shot(self, key, rim, back=None, power=1.0):
        stage.lit(key, light_of(rim), light_of(back) if back is not None else None, power)
        picture, coverage = stage.picture(self.folder)
        stage.clear()
        return picture, coverage


def piston_strike(s):
    c = s.canvas
    c.wash(FIRE * 0.9, RUST_DARK * 0.6, (0.25, -0.2), 1.3)
    c.rays(GOLD, (0.3, -0.35), 1.6, 30, 1.6)
    c.slash(FIRE, 1.35, 0.55, 20, 130, (-0.55, -0.95), strength=1.5)
    stage.model("weapons/koenig_steam_hammer", (0, 90, -128), 1.5, (0.42, -0.3), palette="gold", glow=light_of(FIRE), strength=3, focus=(0.5, 0.5, 0.9))
    c.stand(*s.shot(WARM_LIGHT, FIRE, GOLD, 1.1), glow=FIRE, halo=0.8)
    c.orb(GOLD, (0.0, -0.78), 0.26, 2.2)
    c.sparks(GOLD, (0.0, -0.75), 46, 0.15, 1.25, 3, 0.02, middle=80, spread=220)


def iron_bastion(s):
    c = s.canvas
    c.wash(GOLD * 0.75, RUST_DARK * 0.5, (0.1, 0.1), 1.4)
    c.rays(SUN, (0, 0.05), 1.6, 24, 1.8)
    stage.model("weapons/koenig_tower_shield", (8, -68, 0), 1.0, (0.02, 0.0), palette="gold", glow=light_of(GOLD), strength=2.4)
    c.stand(*s.shot(WARM_LIGHT, GOLD, FIRE, 1.25), glow=GOLD, halo=1.0)
    c.slash(GOLD, 0.98, 0.3, 105, 150, (0.1, 0), strength=1.8)
    c.orb(SUN, (-0.42, 0.32), 0.13, 2.4)
    c.sparks(GOLD, (-0.42, 0.32), 30, 0.1, 0.75, 5, 0.018, middle=150, spread=230)


def steam_charge(s):
    c = s.canvas
    c.wash(FIRE * 0.7, RUST_DARK * 0.6, (0.4, 0.0), 1.4)
    c.smoke(colour("d8b894"), (-0.75, -0.05), 1.0, 0.85, 3.0, 0.8)
    for k, (y, width) in enumerate(((0.62, 0.05), (0.34, 0.09), (0.02, 0.07), (-0.3, 0.1), (-0.62, 0.05))):
        c.streak(GOLD if k % 2 else FIRE, (-1.2, y * 1.25), (0.35, y), width, 1.3)
    stage.model("weapons/tower_shield", (0, -56, -12), 1.02, (0.22, 0.0), palette="gold", glow=light_of(FIRE), strength=2.4)
    c.stand(*s.shot(WARM_LIGHT, FIRE, GOLD, 1.35), glow=FIRE, halo=0.9)
    c.slash(SUN, 0.98, 0.34, -62, 124, (-0.14, 0.0), tilt=-8, strength=2.2)
    c.sparks(GOLD, (0.7, 0.0), 26, 0.05, 0.7, 11, 0.018, middle=180, spread=200)


def seismic_hammer(s):
    c = s.canvas
    c.wash(FIRE * 0.6, COAL, (0, -0.2), 1.2)
    ground = smooth(-0.28, -0.42, c.y + 0.05 * (cloud(c.x * 5 + 9, c.y * 0 + 4) - 0.5))
    stone = colour("3a2a22") * (0.35 + 1.5 * cloud(c.x * 5 + 40, c.y * 14 + 40))[..., None]
    c.cover(stone, ground)
    for k, end in enumerate(((-1.1, -0.55), (-0.8, -1.0), (-0.2, -1.1), (0.35, -1.1), (0.9, -0.95), (1.1, -0.5))):
        c.bolt(FIRE, ((0, -0.42), end), 0.05, 20 + k, 2.4, 0.2)
    c.ring(GOLD, 0.62, 0.05, (0, -0.42), flat=0.3, strength=1.6)
    c.ring(FIRE, 0.95, 0.07, (0, -0.42), flat=0.3, strength=1.1)
    stage.model("weapons/steam_hammer", (0, 90, -76), 1.3, (0.0, -0.22), palette="gold", glow=light_of(FIRE), strength=3, focus=(0.5, 0.5, 0.88))
    c.stand(*s.shot(WARM_LIGHT, FIRE, GOLD, 1.15), glow=FIRE, halo=0.9)
    c.flame(FIRE, (0, -0.62), 0.85, 0.5, 0.9, 2.0)
    c.sparks(GOLD, (0, -0.45), 34, 0.3, 1.2, 8, 0.018, middle=90, spread=170)


def fortress_protocol(s):
    c = s.canvas
    c.wash(GOLD * 0.85, RUST_DARK * 0.5, (0, 0.15), 1.4)
    c.rays(SUN, (0, 0.2), 2.0, 22, 2.0)
    stage.model("props/brass_wall", (4, 0, 0), 0.92, (0, -0.02), palette="gold", glow=light_of(GOLD), strength=2.4)
    c.stand(*s.shot(WARM_LIGHT, GOLD, FIRE, 1.2), glow=GOLD, halo=1.0)
    stage.model("weapons/koenig_tower_shield", (0, -62, 10), 0.62, (-0.6, -0.3), palette="gold", glow=light_of(GOLD))
    stage.model("weapons/koenig_tower_shield", (0, -118, -10), 0.62, (0.6, -0.3), palette="gold", glow=light_of(GOLD))
    c.stand(*s.shot(WARM_LIGHT, GOLD, FIRE, 1.2), glow=GOLD, halo=0.5)
    c.ring(GOLD, 0.93, 0.045, (0, -0.72), flat=0.24, strength=2.2)
    c.slash(SUN, 0.95, 0.14, 0, 180, (0, -0.12), strength=1.5)


def lantern_pulse(s):
    c = s.canvas
    c.wash(TEAL * 0.8, DEEP_SEA, (0, 0.05), 1.3)
    c.rays(MINT, (0, 0.05), 1.4, 26, 1.7)
    for radius, strength in ((0.62, 1.8), (0.82, 1.2), (1.02, 0.7)):
        c.ring(TEAL, radius, 0.035, (0, 0.05), strength=strength)
    stage.model("weapons/koenig_lantern_staff", (0, 90, 78), 3.1, (0.02, 0.05), palette="gold", glow=light_of(TEAL), strength=2.6, focus=(0.5, 0.5, 0.86))
    c.stand(*s.shot(WARM_LIGHT, TEAL, TEAL, 1.1), glow=TEAL, halo=1.1)
    c.orb(TEAL, (0.02, 0.05), 0.2, 1.5)
    c.sparks(MINT, (0.0, 0.05), 24, 0.5, 1.1, 4, 0.02)


def aether_infusion(s):
    c = s.canvas
    c.wash(TEAL * 0.6, DEEP_SEA, (0, 0), 1.3)
    c.slash(TEAL, 0.98, 0.3, 200, 200, tilt=20, strength=1.7)
    c.slash(MINT, 0.9, 0.22, 20, 170, tilt=20, strength=1.6, seed=4)
    stage.model("props/heal_vial", (-90, 0, -28), 0.92, (0.02, -0.02), palette="gold", glow=light_of(TEAL), strength=0.32)
    c.stand(*s.shot(COOL_LIGHT, TEAL, MINT, 1.0), glow=TEAL, halo=1.3)
    d, _ = c.polar((-0.06, -0.2))
    c.add(0.9 * np.exp(-(d / 0.24) ** 2) * cloud(c.x * 5 + 7, c.y * 5 + 7), MINT)
    for at, size in (((-0.12, -0.05), 0.03), ((0.05, -0.28), 0.045), ((-0.14, -0.4), 0.035), ((0.06, 0.08), 0.025), ((-0.02, -0.52), 0.03)):
        c.ring(MINT, size, 0.012, at, strength=1.8, rough=0)
    c.sparks(MINT, (0.3, 0.6), 22, 0.05, 0.6, 9, 0.018, middle=70, spread=200)


def restoration_beacon(s):
    c = s.canvas
    c.wash(TEAL * 0.6, DEEP_SEA, (0, -0.2), 1.3)
    pillar = np.exp(-(c.x / 0.42) ** 2) * smooth(-0.9, 0.2, c.y + 0.7) * (0.5 + cloud(c.x * 9 + 3, c.y * 1.2 + 8))
    c.add(1.2 * pillar, TEAL)
    for radius, strength in ((0.62, 1.6), (0.95, 1.2)):
        c.ring(TEAL, radius, 0.05, (0, -0.66), flat=0.3, strength=strength)
    stage.model("props/healing_beacon", (10, 18, 0), 0.84, (0, 0.0), palette="gold", glow=light_of(TEAL), strength=1.0)
    c.stand(*s.shot(WARM_LIGHT, TEAL, TEAL, 1.1), glow=TEAL, halo=1.2)
    c.sparks(MINT, (0, -0.3), 30, 0.3, 1.2, 6, 0.02, middle=90, spread=150)


def emergency_ward(s):
    c = s.canvas
    c.wash(JADE, DEEP_SEA, (0, 0), 1.3)
    c.rays(MINT, (0, 0), 1.0, 24, 1.8)
    stage.model("weapons/koenig_lantern_staff", (0, 90, 90), 1.35, (0, -0.1), palette="gold", glow=light_of(TEAL), strength=2.6, focus=(0.5, 0.5, 0.6))
    c.stand(*s.shot(WARM_LIGHT, TEAL, TEAL, 1.0), glow=TEAL, halo=1.2)
    outline = [(0, 0.88), (0.34, 0.7), (0.72, 0.64), (0.7, 0.05), (0.48, -0.45), (0, -0.9), (-0.48, -0.45), (-0.7, 0.05), (-0.72, 0.64), (-0.34, 0.7)]
    away = c.shaped(None, outline)
    inside = smooth(0.01, -0.02, away)
    hexes = np.minimum(np.abs(np.sin(c.x * 11)), np.minimum(np.abs(np.sin(c.x * 5.5 + c.y * 9.5)), np.abs(np.sin(c.x * 5.5 - c.y * 9.5))))
    c.add(inside * (0.16 + 0.5 * np.exp(away / 0.12) + 0.32 * np.exp(-(hexes / 0.09) ** 2)), TEAL, 0.2)
    c.add(2.2 * np.exp(-(away / 0.028) ** 2), MINT * 0.7 + TEAL * 0.5)
    c.streak(MINT, (-0.62, 0.1), (-0.1, 0.68), 0.09, 0.8, 0.0)
    c.sparks(MINT, (0.6, 0.45), 20, 0.05, 0.5, 12, 0.018, middle=30, spread=200)


def heart_halves(material_dark, material_bright):
    steps, rings = 56, 22
    vertices, faces = [], []
    for j in range(rings + 1):
        v = np.pi * j / rings
        for i in range(steps):
            u = 2 * np.pi * i / steps
            x, y = 16 * np.sin(u) ** 3, 13 * np.cos(u) - 5 * np.cos(2 * u) - 2 * np.cos(3 * u) - np.cos(4 * u)
            vertices.append((x / 17 * np.sin(v), y / 17 * np.sin(v) + 0.04, 0.42 * np.cos(v)))
    for j in range(rings):
        for i in range(steps):
            a, b = j * steps + i, j * steps + (i + 1) % steps
            faces.append((a, a + steps, b + steps, b))
    heart = stage.mesh("heart", vertices, faces, material_dark, True)
    for turn, at, size in (((0, 0, 14), (-0.3, 0.78), 0.2), ((0, 0, -22), (0.34, 0.78), 0.24)):
        stage.turned([(0.5, -1), (0.5, 0.6), (0.72, 0.66), (0.72, 1.0), (0.44, 1.0), (0.44, 0.4)], material_bright, turn, size, at, -0.1)
    for x, y in ((-0.55, 0.42), (-0.68, 0.1), (-0.5, -0.24), (-0.24, -0.52), (0.55, 0.42), (0.68, 0.1), (0.5, -0.24), (0.24, -0.52)):
        stage.turned([(0.0, 1.0), (0.5, 0.8), (0.9, 0.3), (1.0, 0.0)], material_bright, (90, 0, 0), 0.055, (x, y), 0.36)
    return heart


def lifeline_protocol(s):
    c = s.canvas
    c.wash(TEAL * 0.7, DEEP_SEA, (0, 0), 1.4)
    c.rays(MINT, (0, 0.02), 1.8, 28, 2.0)
    for mirror in (-1, 1):
        for k in range(5):
            c.streak(TEAL * 0.8 + MINT * 0.3, (mirror * 0.25, -0.1 + 0.05 * k), (mirror * (0.98 - 0.05 * k), 0.78 - 0.27 * k), 0.085, 1.4)
    heart_halves(stage.surface("shell", (0.02, 0.42, 0.30), 0.22, 0.75, 0.25), stage.surface("brass", (1.0, 0.66, 0.24), 0.28))
    c.stand(*s.shot(WARM_LIGHT, TEAL, MINT, 1.0), glow=TEAL, halo=1.4)
    beat = [(-1.1, -0.02), (-0.45, -0.02), (-0.3, 0.12), (-0.18, -0.02), (-0.08, -0.02), (0.02, 0.5), (0.13, -0.46), (0.22, -0.02), (0.38, 0.1), (0.5, -0.02), (1.1, -0.02)]
    near = np.full(c.x.shape, np.inf)
    for p, q in zip(beat, beat[1:]):
        way = np.subtract(q, p)
        t = np.clip(((c.x - p[0]) * way[0] + (c.y - p[1]) * way[1]) / (way @ way), 0, 1)
        near = np.minimum(near, np.hypot(c.x - p[0] - t * way[0], c.y - p[1] - t * way[1]))
    c.add(2.4 * np.exp(-(near / 0.03) ** 2) + 0.5 * np.exp(-near / 0.07), MINT * 0.6 + TEAL * 0.5)


def twin_arc(s):
    c = s.canvas
    c.wash(VIOLET * 0.22, NIGHT, (0, 0), 1.3)
    c.slash(VIOLET, 1.2, 0.75, 10, 140, (-0.35, -0.5), strength=1.5)
    c.slash(ORCHID, 1.2, 0.75, 30, 140, (0.35, -0.5), strength=1.4, seed=5)
    stage.model("weapons/messing_cleaver", (0, 90, 52), 1.18, (-0.02, -0.04), palette="steel", glow=light_of(VIOLET))
    c.stand(*s.shot(COOL_LIGHT, ORCHID, VIOLET, 1.7), glow=VIOLET, halo=0.6)
    stage.model("weapons/messing_cleaver", (180, 90, 128), 1.18, (0.02, -0.04), palette="steel", glow=light_of(VIOLET))
    c.stand(*s.shot(COOL_LIGHT, ORCHID, VIOLET, 1.7), glow=VIOLET, halo=0.6)
    c.orb(LILAC, (0.0, 0.02), 0.07, 1.5)
    c.sparks(LILAC, (0.0, 0.02), 26, 0.06, 0.75, 7, 0.016)


def shadowstep(s):
    c = s.canvas
    c.wash(VIOLET * 0.8, NIGHT, (0.1, 0.1), 1.3, turn=3)
    c.smoke(colour("5a2494"), (-0.65, -0.1), 0.95, 0.9, 1.0)
    c.smoke(colour("40186e"), (0.7, -0.45), 0.8, 0.9, 5.0)
    stage.model("armour/hood", (6, 14, 0), 0.94, (0.03, 0.02), palette="night")
    c.stand(*s.shot(COOL_LIGHT, ORCHID, VIOLET, 1.6), glow=VIOLET, halo=1.2, shade=0.3)
    d, _ = c.polar((0.05, -0.08), 0, 1.35)
    c.cover(colour("05020a"), 0.97 * (1 - smooth(0.32, 0.56, d)))
    for side in (-1, 1):
        x, y = 0.06 + side * 0.2, 0.02
        c.streak(ORCHID, (x + side * 0.17, y + 0.09), (x - side * 0.09, y - 0.03), 0.055, 2.6, 0.9)
        c.streak(VIOLET, (x + side * 0.55, y + 0.24), (x + side * 0.05, y + 0.02), 0.035, 0.9)
    c.smoke(colour("6a2cb0"), (0.0, -0.95), 0.75, 0.85, 8.0, 0.7)


def whirlwind(s):
    c = s.canvas
    c.wash(VIOLET * 0.22, NIGHT, (0, 0), 1.2, turn=5)
    for k in range(3):
        c.slash(VIOLET if k % 2 else ORCHID, 1.02, 0.5, 120 * k + 10, 105, tilt=-15, flat=0.88, strength=1.5, seed=3.0 * k)
        c.slash(LILAC, 0.6, 0.3, 120 * k + 60, 85, tilt=-15, flat=0.88, strength=0.7, seed=9.0 * k)
    for k in range(3):
        angle = 120 * k + 82
        at = (0.5 * np.cos(np.radians(angle)), 0.46 * np.sin(np.radians(angle)))
        stage.model("weapons/messing_cleaver", (180, 90, angle - 28), 0.62, at, 0.1 * k, palette="steel")
    c.stand(*s.shot(COOL_LIGHT, ORCHID, VIOLET, 1.8), glow=VIOLET, halo=0.7)
    c.orb(LILAC, (0, 0), 0.10, 1.0)
    c.sparks(LILAC, (0, 0), 28, 0.3, 1.2, 13, 0.016)


def phantom_guard(s):
    c = s.canvas
    c.wash(VIOLET * 0.22, NIGHT, (-0.1, 0.1), 1.3)
    c.rays(LILAC, (-0.08, 0.2), 1.6, 18, 0.7)
    stage.model("weapons/messing_cleaver", (180, 90, 112), 1.2, (0.1, 0.0), palette="steel")
    ghost, veil = s.shot(COOL_LIGHT, VIOLET, VIOLET, 1.0)
    for shift, share in ((120, 0.25), (62, 0.45)):
        c.add(share * 2.4 * np.roll(veil[..., 0], shift, 1) * (0.4 + (np.roll(ghost, shift, 1).mean(2))), VIOLET)
    stage.model("weapons/messing_cleaver", (180, 90, 112), 1.24, (0.08, -0.02), palette="steel")
    c.stand(*s.shot(COOL_LIGHT, ORCHID, VIOLET, 1.8), glow=ORCHID, halo=0.8)
    c.streak(SUN, (1.15, 0.72), (-0.08, 0.24), 0.05, 1.3)
    c.orb(LILAC, (-0.08, 0.24), 0.10, 1.7)
    c.sparks(LILAC, (-0.08, 0.24), 44, 0.08, 1.0, 17, 0.018, middle=170, spread=250)
    c.slash(ORCHID, 0.98, 0.26, 120, 150, strength=1.5)


def eclipse_dance(s):
    c = s.canvas
    c.wash(CRIMSON * 0.7, BLOOD * 0.6, (0, 0.05), 1.3, turn=3)
    c.rays(CRIMSON, (0, 0.05), 2.6, 34, 2.0, 0.5)
    d, a = c.polar((0, 0.05))
    corona = np.exp(-np.clip(d - 0.5, 0, None) / 0.14) * (0.6 + 1.1 * cloud(np.cos(a) * 3 + 9, np.sin(a) * 3 + d * 2 + 9))
    c.add(2.0 * corona, CRIMSON * 0.8 + FIRE * 0.25)
    c.disc(colour("070108"), (0, 0.05), 0.5, 0.015)
    c.ring(SUN * 0.6 + CRIMSON * 0.6, 0.5, 0.022, (0, 0.05), strength=2.2, rough=0.2)
    c.orb(SUN, (0.34, 0.42), 0.09, 2.4)
    stage.model("weapons/messing_cleaver", (0, 90, 47), 1.12, (-0.04, -0.06), palette="night")
    c.stand(*s.shot(COOL_LIGHT, CRIMSON, VIOLET, 1.4), glow=CRIMSON, halo=0.5)
    stage.model("weapons/messing_cleaver", (180, 90, 133), 1.12, (0.04, -0.06), palette="night")
    c.stand(*s.shot(COOL_LIGHT, CRIMSON, VIOLET, 1.4), glow=CRIMSON, halo=0.5)
    c.slash(CRIMSON, 1.0, 0.24, 200, 140, (0, 0.05), strength=1.9)


def aether_pulse(s):
    c = s.canvas
    c.wash(AZURE * 0.8, DEEP_BLUE, (0.35, 0.3), 1.3)
    c.rays(ICE, (0.42, 0.36), 2.0, 28, 1.9)
    stage.model("weapons/rifle", (0, 90, 40), 1.75, (0.36, 0.3), palette="steel", glow=light_of(SKY), strength=2.6, focus=(0.5, 0.5, 0.98))
    c.stand(*s.shot(WARM_LIGHT, AZURE, SKY, 1.3), glow=AZURE, halo=0.8)
    c.orb(SKY, (0.44, 0.38), 0.27, 2.6)
    c.ring(ICE, 0.34, 0.03, (0.44, 0.38), tilt=40, flat=0.4, strength=2.0)
    c.ring(SKY, 0.5, 0.03, (0.44, 0.38), tilt=-35, flat=0.45, strength=1.6)
    for k, end in enumerate(((1.1, 0.9), (0.2, 1.1), (1.1, -0.15), (-0.35, 0.75), (0.75, -0.45))):
        c.bolt(SKY, ((0.44, 0.38), end), 0.028, 30 + k, 2.0)


def powder_mine(s):
    c = s.canvas
    c.wash(FIRE * 0.7, DEEP_BLUE * 1.3, (0, -0.35), 1.2)
    c.rays(GOLD, (0, -0.4), 1.8, 26, 1.8)
    c.smoke(colour("6a4632"), (0, -0.55), 0.95, 0.8, 4.0, 0.8)
    c.flame(FIRE, (0, -0.8), 1.0, 1.2, 1.5, 6.0)
    stage.model("props/pressure_grenade", (-68, 0, -18), 0.76, (0, 0.06), palette="steel", glow=light_of(SKY))
    c.stand(*s.shot(COOL_LIGHT, FIRE, AZURE, 1.4), glow=FIRE, halo=0.8)
    c.orb(CRIMSON, (-0.08, 0.02), 0.09, 2.4)
    c.sparks(GOLD, (0, -0.35), 40, 0.45, 1.3, 21, 0.02, middle=90, spread=230)


def scatter_shot(s):
    c = s.canvas
    c.wash(FIRE * 0.7, DEEP_BLUE * 1.2, (0.3, 0.1), 1.4)
    c.rays(GOLD, (0.0, -0.05), 2.4, 30, 2.2)
    d, a = c.polar((0.1, 0.02))
    cone = np.exp(-(np.angle(np.exp(1j * (a - np.radians(33)))) / 0.5) ** 2) * np.exp(-d / 0.75) * (0.4 + 1.4 * cloud(a * 9 + 20, d * 2 + 20))
    c.add(4.2 * cone, FIRE + 0.4 * GOLD)
    for k in range(9):
        angle = np.radians(33 + (k - 4) * 10)
        begin, end = 0.28 + 0.1 * (k * 5 % 4), 0.6 + 0.16 * (k * 7 % 3)
        way = np.array([np.cos(angle), np.sin(angle)])
        c.streak(SUN, way * begin + (0.1, 0.02), way * end + (0.1, 0.02), 0.035, 2.2)
    stage.model("weapons/rifle", (0, 90, 33), 2.6, (0.08, 0.02), palette="gold", glow=light_of(FIRE), strength=2.0, focus=(0.5, 0.5, 0.98))
    c.stand(*s.shot(WARM_LIGHT, FIRE, AZURE, 1.8), glow=FIRE, halo=0.5)
    c.orb(SUN, (0.12, 0.04), 0.13, 2.2)
    c.smoke(colour("b0a498"), (-0.5, 0.6), 0.5, 0.5, 2.0)


def grapple_hook(s):
    c = s.canvas
    c.wash(AZURE * 0.6, DEEP_BLUE, (0.4, 0.4), 1.4)
    for k, shift in enumerate((-0.55, -0.28, 0.3, 0.58)):
        c.streak(SKY, (-1.1 + shift * 0.5, -1.0 - shift * 0.5), (0.5 + shift * 0.5, 0.55 - shift * 0.5), 0.045, 1.0)
    stage.model("props/harpoon_anchor", (0, 90, 45), 2.0, (0.52, 0.52), palette="gold", glow=light_of(SKY), focus=(0.5, 0.5, 0.96))
    c.stand(*s.shot(COOL_LIGHT, AZURE, SKY, 1.5), glow=AZURE, halo=0.9)
    c.slash(ICE, 0.72, 0.4, -20, 130, (0.18, 0.18), strength=1.8)
    c.sparks(SUN, (0.62, 0.62), 30, 0.03, 0.5, 23, 0.018)


def bomb(at, size, away, body, brass):
    lean = (0, 0, -38)
    stage.turned([(0.0, -1.0), (0.12, -0.97), (0.3, -0.8), (0.42, -0.5), (0.44, -0.15), (0.36, 0.25), (0.2, 0.55), (0.16, 0.7), (0.0, 0.7)], body, lean, size, at, away)
    way = np.array([np.sin(np.radians(38)), np.cos(np.radians(38))])
    stage.turned([(0.0, -0.09), (0.47, -0.09), (0.47, 0.09), (0.0, 0.09)], brass, lean, size * 0.5, tuple(np.array(at) - way * size * 0.05), away)
    stage.turned([(0.40, -0.22), (0.40, 0.22), (0.36, 0.22), (0.36, -0.22), (0.40, -0.22)], brass, lean, size * 0.42, tuple(np.array(at) + way * size * 0.95), away)


def air_strike(s):
    c = s.canvas
    c.wash(FIRE * 0.8, DEEP_BLUE * 1.5, (-0.2, -0.75), 1.5)
    c.rays(GOLD, (-0.3, -0.9), 1.8, 26, 2.2)
    c.smoke(colour("4a5a78"), (0.6, 0.85), 0.8, 0.8, 7.0, 0.7)
    bombs = (((-0.08, 0.0), 0.56, 0.4), ((0.6, 0.12), 0.34, -0.2), ((-0.52, 0.52), 0.3, -0.4))
    way = np.array([np.sin(np.radians(38)), np.cos(np.radians(38))])
    for at, size, _ in bombs:
        c.streak(GOLD, np.array(at) + way * size * 3.2, np.array(at) + way * size * 0.7, size * 0.3, 1.7)
        c.streak(FIRE, np.array(at) + way * size * 4.0, np.array(at) + way * size * 0.6, size * 0.5, 0.9, 0.0)
    body, brass = stage.surface("iron", (0.10, 0.13, 0.20), 0.3), stage.surface("brass", (1.0, 0.62, 0.22), 0.3)
    for at, size, away in bombs:
        bomb(at, size, away, body, brass)
    c.stand(*s.shot(COOL_LIGHT, FIRE, AZURE, 1.6), glow=FIRE, halo=0.6)
    c.flame(FIRE, (-0.25, -1.1), 1.1, 0.6, 1.5, 3.0)
    c.orb(GOLD, (-0.35, -1.0), 0.3, 1.8)
    c.sparks(GOLD, (-0.3, -0.9), 26, 0.2, 0.9, 27, 0.018, middle=80, spread=170)


def ronin_great_arc(s):
    c = s.canvas
    c.wash(AZURE * 0.45, DEEP_BLUE, (0.1, 0.1), 1.3)
    c.slash(SKY, 1.0, 0.62, -40, 205, (-0.02, -0.04), strength=2.6)
    c.slash(ICE, 1.0, 0.24, -30, 180, (-0.02, -0.04), strength=1.6, seed=3)
    stage.model("weapons/great_katana", (0, 90, 45), 1.28, (-0.04, -0.04), palette="moon")
    c.stand(*s.shot(COOL_LIGHT, SKY, AZURE, 1.4), glow=AZURE, halo=0.7)
    c.orb(ICE, (0.8, 0.72), 0.08, 2.2)
    c.sparks(ICE, (0.1, 0.1), 26, 0.55, 1.15, 31, 0.016, middle=60, spread=220)


def ronin_steam_moon(s):
    c = s.canvas
    c.wash(AZURE * 0.7, DEEP_BLUE, (0, 0.1), 1.3)
    c.flame(AZURE, (0, -0.95), 1.2, 1.9, 1.7, 1.0)
    c.flame(SKY, (0, -0.8), 0.85, 1.7, 1.0, 12.0)
    face = stage.surface("face", (0.02, 0.05, 0.13), 0.35, 0.6)
    stage.turned([(0.0, -1.0), (0.32, -0.92), (0.52, -0.6), (0.66, -0.1), (0.7, 0.4), (0.5, 0.9), (0.0, 1.0)], face, (0, 0, 0), 0.52, (0, -0.32), -0.55)
    stage.model("armour/helm_crescent", (4, 0, 0), 0.9, (0, 0.2), palette="moon", glow=light_of(SKY))
    c.stand(*s.shot(COOL_LIGHT, SKY, AZURE, 1.4), glow=SKY, halo=1.2, shade=0.3)
    for side in (-1, 1):
        c.streak(SKY, (side * 0.36, -0.13), (side * 0.09, -0.25), 0.065, 2.8, 0.9)
        c.streak(AZURE, (side * 0.8, 0.12), (side * 0.3, -0.14), 0.04, 1.0)
        c.streak(SKY, (side * 0.2, -0.78), (side * 0.16, -0.5), 0.045, 2.0, 0.6)
    for x in (-0.1, -0.03, 0.04, 0.11):
        c.streak(SKY, (x, -0.55), (x, -0.66), 0.03, 1.2)
    c.streak(SKY, (-0.26, -0.55), (0.0, -0.6), 0.03, 1.3)
    c.streak(SKY, (0.26, -0.55), (0.0, -0.6), 0.03, 1.3)


def ronin_iron_stance(s):
    c = s.canvas
    c.wash(SLATE * 2.2 + AZURE * 0.25, DEEP_BLUE, (0, 0), 1.3)
    for radius, strength in ((0.42, 1.2), (0.66, 1.0), (0.92, 0.8)):
        c.ring(MIST, radius, 0.03, (0, -0.05), strength=strength)
    c.rays(ICE, (0, 0.12), 1.4, 26, 1.8)
    stage.model("weapons/rubin_great_katana", (0, 90, 90), 1.12, (0, -0.02), palette="moon")
    c.stand(*s.shot(COOL_LIGHT, SKY, FIRE, 1.4), glow=SKY, halo=0.8)
    c.streak(FIRE, (1.15, 0.5), (0.02, 0.2), 0.055, 1.6)
    c.orb(SUN, (0.02, 0.2), 0.13, 2.6)
    c.sparks(GOLD, (0.02, 0.2), 46, 0.06, 0.95, 37, 0.018, middle=180, spread=210)


def ronin_cloud_path(s):
    c = s.canvas
    c.wash(SKY * 0.5, DEEP_BLUE, (0.3, 0.0), 1.4)
    c.smoke(colour("7ea4d0"), (-0.6, -0.4), 0.95, 0.9, 2.0, 0.7)
    c.smoke(colour("c4dcf4"), (0.05, -0.75), 0.8, 0.85, 6.0, 0.6)
    c.smoke(colour("5a80b0"), (-0.8, 0.45), 0.7, 0.8, 9.0, 0.7)
    for y, width in ((0.5, 0.04), (0.28, 0.07), (-0.22, 0.06), (-0.46, 0.04)):
        c.streak(ICE, (-1.2, y - 0.35), (0.7, y + 0.1), width, 1.3)
    stage.model("weapons/great_katana", (0, 90, 14), 1.35, (0.0, 0.03), palette="moon")
    c.stand(*s.shot(COOL_LIGHT, SKY, ICE, 1.4), glow=SKY, halo=0.9)
    c.slash(ICE, 1.0, 0.3, -30, 85, (-0.12, 0.06), strength=2.4)
    c.smoke(colour("dcecfa"), (-0.75, -0.75), 0.65, 0.85, 14.0, 0.7)


def ronin_sky_seal(s):
    c = s.canvas
    c.wash(AZURE * 0.6, DEEP_BLUE, (0, 0.2), 1.3)
    c.disc(MIST * 0.9, (0, 0.2), 0.66)
    d, _ = c.polar((0, 0.2))
    c.cover(SKY * 0.35, 0.75 * (1 - smooth(0.64, 0.67, d)) * smooth(0.35, 0.65, cloud(c.x * 3 + 6, c.y * 3 + 6)))
    c.ring(ICE, 0.67, 0.03, (0, 0.2), strength=2.0, rough=0.2)
    for k, (angle, shift, reach) in enumerate(((24, 0.18, 1.1), (155, 0.3, 1.0), (52, -0.12, 0.95), (128, -0.05, 1.1), (4, 0.02, 0.9))):
        way = np.array([np.cos(np.radians(angle)), np.sin(np.radians(angle))]) * reach
        middle = np.array([0, 0.12 + shift])
        for side in (-1, 1):
            c.streak(SKY if k % 2 else ICE, middle + side * way, middle, 0.035, 1.9)
    stage.model("weapons/great_katana", (0, 90, -90), 1.1, (0, 0.02), palette="moon", away=0.3)
    c.stand(*s.shot(COOL_LIGHT, SKY, AZURE, 1.4), glow=AZURE, halo=0.9)
    c.ring(ICE, 0.7, 0.045, (0, -0.86), flat=0.2, strength=2.0)
    c.orb(ICE, (0, -0.88), 0.13, 2.4)
    c.sparks(ICE, (0, -0.85), 26, 0.12, 0.8, 41, 0.018, middle=90, spread=170)


def paint(names, folder):
    for name in names:
        scene = Scene(folder)
        globals()[name](scene)
        picture = (scene.canvas.finished() * 255 + 0.5).astype(np.uint8)
        Image.fromarray(picture).save(os.path.join(folder, name + ".png"))


def paint_in_shares(names, folder, jobs):
    """Blender's module takes part in only one process each, so every share runs this script again."""
    shares = [names[k::jobs] for k in range(jobs) if names[k::jobs]]
    running = []
    for number, share in enumerate(shares):
        own = os.path.join(folder, str(number))
        os.makedirs(own)
        running.append((own, share, subprocess.Popen([sys.executable, "-I", os.path.abspath(__file__), *share, "--into", own], stdout=subprocess.DEVNULL)))
    pictures = {}
    for own, share, process in running:
        if process.wait():
            raise SystemExit(f"{share}: Bilder misslungen")
        pictures.update({name: Image.open(os.path.join(own, name + ".png")).copy() for name in share})
    return pictures


def main():
    parser = argparse.ArgumentParser(description="Malt die Bilder der Klassenfaehigkeiten.")
    parser.add_argument("names", nargs="*")
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("--out", default=SHEET)
    parser.add_argument("--cell", type=int, default=CELL)
    parser.add_argument("--into", help="Bilder einzeln in diesen Ordner (nur fuer die eigenen Unterprozesse)")
    options = parser.parse_args()
    places = {name: (column, row) for row, names in enumerate(ROWS) for column, name in enumerate(names)}
    wanted = options.names or list(places)
    if options.into:
        return paint(wanted, options.into)
    size = (options.cell * len(ROWS[0]), options.cell * len(ROWS))
    kept = Image.open(options.out).convert("RGB") if options.names and os.path.exists(options.out) else None
    sheet = kept if kept and kept.size == size else Image.new("RGB", size)
    with tempfile.TemporaryDirectory() as folder:
        for name, picture in paint_in_shares(wanted, folder, options.jobs).items():
            sheet.paste(picture.resize((options.cell, options.cell), Image.LANCZOS), tuple(options.cell * k for k in places[name]))
    sheet.save(options.out, optimize=True)


if __name__ == "__main__":
    main()
