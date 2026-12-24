"""Installs the CC0 photo-scans as <name>_{bc,nm,orm}.png sets.

Run: python -I tools/install_scanned_env_textures.py [name ...]   (default: all)
Missing Poly Haven maps are downloaded to PH_ROOT; ambientCG sets must be unpacked in ACG_ROOT.
"""
import glob
import json
import os
import sys
import urllib.request
import numpy as np
from PIL import Image

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEX_OUT = os.path.join(REPO, "assets", "models", "env", "tex")
ACG_ROOT = "/tmp/mm_cc0_dl/unpacked"
PH_ROOT = "/tmp/mm_cc0_ph_tex"
SIZE = 512


def find_acg(asset_id):
    d = os.path.join(ACG_ROOT, asset_id + "_2k")
    def pick(pat):
        m = glob.glob(os.path.join(d, pat))
        return m[0] if m else None
    return {
        "bc": pick("*_Color.*"),
        "nm": pick("*_NormalGL.*"),
        "rough": pick("*_Roughness.*"),
        "metal": pick("*_Metalness.*"),
        "ao": pick("*_AmbientOcclusion.*"),
        "source": f"ambientCG {asset_id}",
        "url": f"https://ambientcg.com/view?id={asset_id}",
        "license": "CC0-1.0",
    }


def download_ph(asset_id):
    target = os.path.join(PH_ROOT, asset_id)
    if os.path.exists(os.path.join(target, "Diffuse.jpg")):
        return
    os.makedirs(target, exist_ok=True)
    request = urllib.request.Request(f"https://api.polyhaven.com/files/{asset_id}", headers={"User-Agent": "texture-installer"})
    with urllib.request.urlopen(request) as reply:
        maps = json.load(reply)
    for name in ("Diffuse", "nor_gl", "Rough", "AO", "arm"):
        if name not in maps:
            continue
        image = urllib.request.Request(maps[name]["1k"]["jpg"]["url"], headers={"User-Agent": "texture-installer"})
        with urllib.request.urlopen(image) as reply, open(os.path.join(target, name + ".jpg"), "wb") as out:
            out.write(reply.read())


def find_ph(asset_id):
    d = os.path.join(PH_ROOT, asset_id)
    def pick(name):
        p = os.path.join(d, name + ".jpg")
        return p if os.path.exists(p) else None
    return {
        "bc": pick("Diffuse"),
        "nm": pick("nor_gl"),
        "rough": pick("Rough"),
        "ao": pick("AO"),
        "arm": pick("arm"),
        "metal": None,
        "source": f"Poly Haven {asset_id}",
        "url": f"https://polyhaven.com/a/{asset_id}",
        "license": "CC0-1.0",
    }


def load_rgb(path, size=SIZE):
    im = Image.open(path).convert("RGB").resize((size, size), Image.Resampling.LANCZOS)
    return np.asarray(im, dtype=np.float32) / 255.0


def load_l(path, size=SIZE):
    im = Image.open(path).convert("L").resize((size, size), Image.Resampling.LANCZOS)
    return np.asarray(im, dtype=np.float32) / 255.0


def save_rgb(path, arr):
    u8 = np.clip(np.round(arr * 255.0), 0, 255).astype(np.uint8)
    Image.fromarray(u8, mode="RGB").save(path, optimize=True)


def grade_color(rgb, target_mean, strength=0.65):
    cur = np.maximum(rgb.mean(axis=(0, 1)), 0.04)
    tgt = np.array(target_mean, dtype=np.float32)
    ratio = np.clip(tgt / cur, 0.25, 3.2)
    tinted = rgb * (1.0 - strength + strength * ratio[None, None, :])
    luma = 0.299 * rgb[:, :, 0] + 0.587 * rgb[:, :, 1] + 0.114 * rgb[:, :, 2]
    luma_mean = max(float(luma.mean()), 0.05)
    rel = np.clip(luma / luma_mean, 0.35, 1.85)
    recolored = tgt[None, None, :] * rel[:, :, None]
    out = tinted * 0.55 + recolored * 0.45
    return np.clip(out, 0.0, 1.0)


def process_material(name, src, target_rgb=None, grade_strength=0.65, rough_bias=0.0, rough_scale=1.0, metal_override=None, ao_floor=0.35, nm_strength=1.0):
    bc = load_rgb(src["bc"])
    if target_rgb is not None:
        bc = grade_color(bc, target_rgb, grade_strength)

    if src["nm"]:
        nm = load_rgb(src["nm"])
        if nm_strength != 1.0:
            nx = (nm[:, :, 0] - 0.5) * nm_strength
            ny = (nm[:, :, 1] - 0.5) * nm_strength
            nz = np.sqrt(np.maximum(1.0 - np.clip(nx * nx + ny * ny, 0.0, 0.99), 0.01))
            nm = np.stack([nx * 0.5 + 0.5, ny * 0.5 + 0.5, nz * 0.5 + 0.5], axis=-1)
    else:
        nm = np.full((SIZE, SIZE, 3), [0.5, 0.5, 1.0], dtype=np.float32)

    if src.get("arm"):
        arm = load_rgb(src["arm"])
        ao = arm[:, :, 0]
        rough = arm[:, :, 1]
        metal = arm[:, :, 2]
    else:
        ao = load_l(src["ao"]) if src.get("ao") else np.ones((SIZE, SIZE), dtype=np.float32)
        rough = load_l(src["rough"]) if src.get("rough") else np.full((SIZE, SIZE), 0.78, dtype=np.float32)
        metal = load_l(src["metal"]) if src.get("metal") else np.zeros((SIZE, SIZE), dtype=np.float32)

    ao = np.clip(ao_floor + (1.0 - ao_floor) * ao, 0.0, 1.0)
    rough = np.clip(rough * rough_scale + rough_bias, 0.08, 0.98)
    if metal_override is not None:
        metal = np.full((SIZE, SIZE), float(metal_override), dtype=np.float32)
    orm = np.stack([ao, rough, metal], axis=-1)

    save_rgb(os.path.join(TEX_OUT, f"{name}_bc.png"), bc)
    save_rgb(os.path.join(TEX_OUT, f"{name}_nm.png"), nm)
    save_rgb(os.path.join(TEX_OUT, f"{name}_orm.png"), orm)


SPECS = [
    ("ashlar",          find_ph("sandstone_blocks_08"),   (0.68, 0.62, 0.52), 0.60,  0.00, 1.00, 0.00, 0.45, 1.0),
    ("ashlar_dark",     find_ph("seaworn_stone_tiles"),   (0.38, 0.36, 0.33), 0.60,  0.04, 1.00, 0.00, 0.40, 1.0),
    ("ballast",         find_ph("bicolour_gravel"),       (0.32, 0.30, 0.27), 0.50,  0.05, 1.00, 0.00, 0.35, 1.0),
    ("bark",            find_acg("Bark014"),              (0.28, 0.20, 0.14), 0.35,  0.00, 1.00, 0.00, 0.35, 1.1),
    ("bark_birch",      find_ph("bark_platanus"),         (0.68, 0.65, 0.60), 0.55,  0.00, 1.00, 0.00, 0.45, 1.0),
    ("bark_soot",       find_acg("Bark014"),              (0.17, 0.16, 0.15), 0.75,  0.04, 1.00, 0.00, 0.35, 1.1),
    ("brass",           find_acg("Metal058C"),            (0.62, 0.47, 0.20), 0.50, -0.05, 0.90, 0.85, 0.60, 0.8),
    ("brick_red",       find_acg("Bricks097"),            (0.46, 0.23, 0.18), 0.45,  0.00, 1.00, 0.00, 0.35, 1.0),
    ("brick_soot",      find_acg("Bricks105"),            (0.21, 0.15, 0.13), 0.70,  0.04, 1.00, 0.00, 0.35, 1.0),
    ("cobble",          find_ph("cobblestone_02"),        (0.30, 0.28, 0.26), 0.45, -0.04, 1.00, 0.00, 0.35, 1.1),
    ("cobble_dark",     find_acg("PavingStones142"),      (0.16, 0.16, 0.16), 0.65, -0.08, 0.95, 0.00, 0.35, 1.1),
    ("copper",          find_ph("green_metal_rust"),      (0.30, 0.48, 0.41), 0.45,  0.00, 0.90, 0.35, 0.50, 0.9),
    ("dirt",            find_acg("Ground054"),            (0.39, 0.32, 0.23), 0.40,  0.04, 1.00, 0.00, 0.40, 1.0),
    ("fabric_blue",     find_acg("Fabric077"),            (0.21, 0.26, 0.38), 0.85,  0.08, 1.00, 0.00, 0.65, 0.9),
    ("fabric_green",    find_acg("Fabric077"),            (0.35, 0.45, 0.31), 0.85,  0.08, 1.00, 0.00, 0.65, 0.9),
    ("fabric_red",      find_acg("Fabric030"),            (0.49, 0.16, 0.11), 0.85,  0.08, 1.00, 0.00, 0.65, 0.9),
    ("field",           find_acg("Ground037"),            (0.53, 0.46, 0.23), 0.70,  0.05, 1.00, 0.00, 0.40, 1.0),
    ("flagstone",       find_acg("Tiles130"),             (0.51, 0.48, 0.42), 0.50, -0.10, 0.90, 0.00, 0.45, 1.0),
    ("foliage_autumn",  find_ph("dry_decay_leaves"),      (0.60, 0.33, 0.13), 0.60,  0.00, 0.95, 0.00, 0.35, 1.1),
    ("foliage_blossom", find_ph("forest_leaves_02"),      (0.24, 0.35, 0.18), 0.55,  0.00, 0.95, 0.00, 0.35, 1.1),
    ("foliage_lush",    find_ph("forest_leaves_02"),      (0.18, 0.33, 0.14), 0.55,  0.00, 0.95, 0.00, 0.35, 1.1),
    ("foliage_pine",    find_ph("forest_leaves_02"),      (0.11, 0.24, 0.16), 0.70,  0.00, 0.95, 0.00, 0.35, 1.1),
    ("foliage_soot",    find_ph("forest_leaves_02"),      (0.22, 0.24, 0.17), 0.70,  0.05, 0.95, 0.00, 0.35, 1.0),
    ("fungus_cap",      find_ph("forest_leaves_02"),      (0.11, 0.32, 0.30), 0.85, -0.15, 0.85, 0.00, 0.50, 0.8),
    ("fungus_glow",     find_acg("Rock051"),              (0.23, 0.76, 0.67), 0.90, -0.25, 0.75, 0.00, 0.65, 0.6),
    ("grass",           find_acg("Ground037"),            (0.36, 0.44, 0.19), 0.40,  0.05, 1.00, 0.00, 0.40, 1.0),
    ("iron",            find_acg("MetalPlates013"),       (0.24, 0.22, 0.21), 0.55,  0.00, 0.90, 0.72, 0.55, 1.0),
    ("iron_rust",       find_acg("Metal048C"),            (0.33, 0.20, 0.14), 0.40,  0.00, 1.00, 0.42, 0.45, 1.0),
    ("planks",          find_ph("brown_planks_03"),       (0.38, 0.26, 0.16), 0.40,  0.00, 1.00, 0.00, 0.45, 1.0),
    ("planks_dark",     find_acg("Planks039"),            (0.20, 0.14, 0.10), 0.55,  0.00, 1.00, 0.00, 0.45, 1.0),
    ("plaster_cream",   find_acg("Plaster007"),           (0.77, 0.71, 0.59), 0.55,  0.04, 1.00, 0.00, 0.60, 0.8),
    ("plaster_grey",    find_acg("Concrete040"),          (0.51, 0.49, 0.47), 0.45,  0.04, 1.00, 0.00, 0.55, 0.9),
    ("plaster_ochre",   find_acg("Plaster007"),           (0.67, 0.50, 0.30), 0.70,  0.04, 1.00, 0.00, 0.60, 0.8),
    ("rail",            find_acg("Metal038"),             (0.33, 0.32, 0.30), 0.45, -0.10, 0.80, 0.95, 0.65, 0.7),
    ("rock",            find_acg("Rock051"),              (0.39, 0.37, 0.33), 0.40,  0.04, 1.00, 0.00, 0.35, 1.1),
    ("rock_dark",       find_acg("Rock051"),              (0.20, 0.21, 0.21), 0.70,  0.02, 1.00, 0.00, 0.35, 1.1),
    ("roof_tile",       find_ph("clay_roof_tiles"),       (0.36, 0.16, 0.11), 0.45,  0.00, 1.00, 0.00, 0.40, 1.1),
    ("slate",           find_ph("castle_wall_slates"),    (0.14, 0.16, 0.19), 0.60, -0.08, 0.95, 0.00, 0.40, 1.1),
    ("timber",          find_acg("Planks039"),            (0.23, 0.15, 0.10), 0.55,  0.00, 1.00, 0.00, 0.45, 1.0),
    ("wallpaper_green", find_acg("Fabric030"),            (0.27, 0.35, 0.26), 0.85,  0.06, 1.00, 0.00, 0.70, 0.7),
    ("wallpaper_red",   find_acg("Fabric030"),            (0.44, 0.20, 0.17), 0.85,  0.06, 1.00, 0.00, 0.70, 0.7),
]

wanted = set(sys.argv[1:]) or {row[0] for row in SPECS}
for row in (row for row in SPECS if row[0] in wanted):
    if row[1]["source"].startswith("Poly Haven"):
        asset_id = row[1]["source"].split()[-1]
        download_ph(asset_id)
        row = (row[0], find_ph(asset_id), *row[2:])
    name, src = row[0], row[1]
    assert src["bc"] and os.path.exists(src["bc"]), f"missing bc for {name}: {src}"
    process_material(*row)
    print(f"ok {name:18s} <- {src['source']}")

lic_lines = [
    "# Environment PBR Textures (CC0-1.0 Photo-Scans)",
    "",
    "All architectural, masonry, metal, wood, fabric, ground, and botanical textures in this directory",
    "are derived from CC0-1.0 (Public Domain) real-world photo-scans from ambientCG and Poly Haven.",
    "Translucent window glass (`glass_*`), water surface (`water_*`), and emissive light maps",
    "(`lamp_glow_*`, `molten_*`, `neon_red_*`, `reactor_*`, `fungus_*_em`) are authored material maps.",
    "",
    "| Texture Set | Photo-Scan Source | License | URL |",
    "| :--- | :--- | :--- | :--- |",
]
for row in SPECS:
    name, src = row[0], row[1]
    lic_lines.append(f"| `{name}_{{bc,nm,orm}}.png` | {src['source']} | {src['license']} | {src['url']} |")
lic_lines.append("")

with open(os.path.join(TEX_OUT, "LICENSES.md"), "w", encoding="utf-8") as f:
    f.write("\n".join(lic_lines))
print(f"Wrote {len(wanted)} scanned PBR texture sets + LICENSES.md")
