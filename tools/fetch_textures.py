#!/usr/bin/env python3
"""Opt-in photo-scanned materials: download, verify, unpack, convert, bake.

Downloads the CC0 scans listed in assets/textures/manifest.json (pinned URL + sha256 per file), unpacks them,
decodes the maps and writes one raw "MMSC" layer per material, then runs mm_texbake --scans, which converts them
into scan_<set>_{albedo,normal,aux}.dds (+ scan_<set>_tiles.txt) next to the procedural bakes. The game prefers
the scan sets when present and falls back to the procedural ones otherwise. Nothing here is needed for CI.

Usage (Pillow + NumPy only for the convert step; run Python isolated, downloads are untrusted data):

    uv run -q --with pillow --with numpy python -I tools/fetch_textures.py all \\
        --dl <download dir outside the repo> --texbake build-check/mm_texbake \\
        --out build-check/assets/textures [--res 2k|4k] [--sets terrain,vegetation,city,character,undercity]

    python3 -I tools/fetch_textures.py fetch|unpack|convert|bake ...   single steps (same options)
    python3 -I tools/fetch_textures.py --selftest                       manifest/sha validation checks

Layout of --dl: zips/<file>.zip (verified), unpacked/<id>_<res>/ (fresh per run), mmsc/<set>_<layer>.mmsc.
MMSC v1 (see engine/render/scan_material.hpp): b"MMSC", u32 version 1, u32 size, u32 flags (bit 0 = DirectX
normal), f32 tile metres, then size^2 planes: albedo rgb (sRGB), roughness, normal rgb, ao, height.
Normals: OpenGL maps (+Y) are stored as-is; DirectX maps are flagged and flipped by mm_texbake (tested in C++).
Only CC0-1.0 assets are accepted; a manifest entry with another licence or a hash mismatch aborts.
"""
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import urllib.request
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MANIFEST = os.path.join(ROOT, "assets", "textures", "manifest.json")
ALLOWED_LICENCES = {"CC0-1.0"}
SETS = {
    "terrain": ["grass", "forest", "rock", "sand", "snow"],
    "vegetation": ["bark", "needles", "leaves", "birch"],
    "city": ["brick", "cobble", "plaster", "slate", "iron", "brass", "wood", "concrete"],
    "character": ["canvas", "twill", "leather", "brushed", "hammered", "plate", "rubber"],
    "undercity": ["brick", "floor", "iron", "rust", "brass", "grate", "concrete"],
}
DEFAULT_SETS = "terrain,vegetation,city,character,undercity"
MAPS = {  # role -> file name suffixes inside the zip, first match wins
    "color": ["_Color.jpg", "_Color.png"],
    "normal_gl": ["_NormalGL.jpg", "_NormalGL.png"],
    "normal_dx": ["_NormalDX.jpg", "_NormalDX.png"],
    "rough": ["_Roughness.jpg", "_Roughness.png"],
    "ao": ["_AmbientOcclusion.jpg", "_AmbientOcclusion.png"],
    "height": ["_Displacement.jpg", "_Displacement.png"],
    "opacity": ["_Opacity.jpg", "_Opacity.png"],
}
SIZES = {"2k": 2048, "4k": 4096}


class ManifestError(Exception):
    pass


def validate_manifest(m):
    """Structural + licence checks. Returns the asset list; raises ManifestError."""
    if not isinstance(m, dict) or m.get("version") != 1 or not isinstance(m.get("assets"), list):
        raise ManifestError("manifest: version 1 mit 'assets'-Liste erwartet")
    seen = set()
    for a in m["assets"]:
        for k in ("set", "layer", "id", "source", "licence", "tile_m", "files"):
            if k not in a:
                raise ManifestError(f"manifest: Eintrag ohne '{k}': {a.get('id', '?')}")
        if a["licence"] not in ALLOWED_LICENCES:
            raise ManifestError(f"manifest: {a['id']} hat Lizenz {a['licence']} (nur CC0-1.0 erlaubt)")
        if a["set"] not in SETS or a["layer"] not in SETS[a["set"]]:
            raise ManifestError(f"manifest: unbekannte Ebene {a['set']}/{a['layer']}")
        if (a["set"], a["layer"]) in seen:
            raise ManifestError(f"manifest: Ebene {a['set']}/{a['layer']} doppelt")
        seen.add((a["set"], a["layer"]))
        if a.get("holes", "dark") != "dark":
            raise ManifestError(f"manifest: {a['id']}: 'holes' kennt nur \"dark\"")
        for res, f in a["files"].items():
            if res not in SIZES or not str(f.get("url", "")).startswith("https://"):
                raise ManifestError(f"manifest: {a['id']} {res}: nur https-URLs fuer 2k/4k")
            sha = f.get("sha256")
            if sha is not None and (len(sha) != 64 or any(c not in "0123456789abcdef" for c in sha)):
                raise ManifestError(f"manifest: {a['id']} {res}: sha256 ungueltig")
    return m["assets"]


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def verify(path, expected):
    """True if the file matches the pinned hash. A missing pin is an error (no trust on first use)."""
    if expected is None:
        raise ManifestError(f"{os.path.basename(path)}: kein sha256 im Manifest (erst pinnen, siehe README)")
    return sha256_file(path) == expected


def zip_name(url):
    name = url.rsplit("=", 1)[-1] if "?file=" in url else url.rsplit("/", 1)[-1]
    if not name.endswith(".zip") or "/" in name or "\\" in name or name.startswith("."):
        raise ManifestError(f"unerwarteter Dateiname in {url}")
    return name


def selected(assets, sets, res):
    out = [a for a in assets if a["set"] in sets and res in a["files"]]
    if not out:
        raise ManifestError(f"keine Assets fuer {sorted(sets)} in {res}")
    return out


def cmd_fetch(assets, dl, res, pin):
    os.makedirs(os.path.join(dl, "zips"), exist_ok=True)
    pinned = {}
    for a in assets:
        f = a["files"][res]
        dst = os.path.join(dl, "zips", zip_name(f["url"]))
        if os.path.exists(dst) and f.get("sha256") and verify(dst, f["sha256"]):
            print(f"  ok      {a['id']} ({res}, vorhanden)")
            continue
        print(f"  laden   {a['id']} <- {f['url']}")
        req = urllib.request.Request(f["url"], headers={"User-Agent": "mm-fetch-textures/1"})
        with urllib.request.urlopen(req, timeout=120) as r, open(dst + ".part", "wb") as out:
            shutil.copyfileobj(r, out, 1 << 20)
        got = sha256_file(dst + ".part")
        if f.get("sha256") is None and pin:
            pinned[(a["id"], res)] = got
        elif f.get("sha256") != got:
            os.remove(dst + ".part")
            raise ManifestError(f"{a['id']} {res}: sha256 {got} passt nicht zum Manifest ({f.get('sha256')})")
        os.replace(dst + ".part", dst)
    if pinned:  # --pin: record hashes of entries that had none (review the diff before committing)
        m = json.load(open(MANIFEST))
        for a in m["assets"]:
            for r, f in a["files"].items():
                if (a["id"], r) in pinned:
                    f["sha256"] = pinned[(a["id"], r)]
        with open(MANIFEST, "w") as out:
            json.dump(m, out, indent=1)
            out.write("\n")
        print(f"  {len(pinned)} Hashes ins Manifest geschrieben")


def cmd_unpack(assets, dl, res):
    for a in assets:
        f = a["files"][res]
        src = os.path.join(dl, "zips", zip_name(f["url"]))
        if not verify(src, f["sha256"]):
            raise ManifestError(f"{src}: sha256 passt nicht (erneut laden)")
        dst = os.path.join(dl, "unpacked", f"{a['id']}_{res}")
        shutil.rmtree(dst, ignore_errors=True)
        os.makedirs(dst)
        with zipfile.ZipFile(src) as z:
            for name in z.namelist():
                base = os.path.basename(name)
                # only the flat image maps we use; never nested paths, never anything executable
                if base != name or not any(base.endswith(s) for ss in MAPS.values() for s in ss):
                    continue
                z.extract(name, dst)
        print(f"  entpackt {a['id']} -> {dst}")


def find_map(folder, role):
    for suffix in MAPS[role]:
        for n in sorted(os.listdir(folder)):
            if n.endswith(suffix):
                return os.path.join(folder, n)
    return None


def holes_as_dark_drain(planes, solid):
    import numpy as np

    albedo, rough, normal, ao, height = planes
    flat_normal = np.array([128, 128, 255], np.float32)
    return [
        (albedo * (0.04 + 0.96 * solid[..., None])).astype(np.uint8),
        np.maximum(rough, ((1.0 - solid) * 255.0).astype(np.uint8)),
        (normal * solid[..., None] + flat_normal * (1.0 - solid[..., None])).astype(np.uint8),
        (ao * (0.15 + 0.85 * solid)).astype(np.uint8),
        (height * solid).astype(np.uint8),
    ]


def cmd_convert(assets, dl, res):
    from PIL import Image  # only this step needs Pillow / NumPy
    import numpy as np

    Image.MAX_IMAGE_PIXELS = 8192 * 8192
    size = SIZES[res]
    os.makedirs(os.path.join(dl, "mmsc"), exist_ok=True)

    def load(path, mode, fill=None):
        if path is None:
            return np.full((size, size) if mode == "L" else (size, size, 3), fill, np.uint8)
        im = Image.open(path)
        if im.mode in ("I;16", "I;16B", "I"):  # 16-bit displacement
            a = np.asarray(im, dtype=np.float32)
            im = Image.fromarray(np.clip(a / max(a.max(), 1.0) * 255.0, 0, 255).astype(np.uint8), "L")
        im = im.convert(mode)
        w, h = im.size
        if w != h and max(w, h) % min(w, h) == 0:  # e.g. 2:1 bricks/planks: repeat to a square, keeps the aspect
            sq = Image.new(mode, (max(w, h), max(w, h)))
            for k in range(max(w, h) // min(w, h)):
                sq.paste(im, (0, k * h) if w > h else (k * w, 0))
            im = sq
        if im.size != (size, size):
            im = im.resize((size, size), Image.LANCZOS)
        return np.asarray(im, dtype=np.uint8)

    for a in assets:
        folder = os.path.join(dl, "unpacked", f"{a['id']}_{res}")
        color, rough, height = find_map(folder, "color"), find_map(folder, "rough"), find_map(folder, "height")
        ngl, ndx = find_map(folder, "normal_gl"), find_map(folder, "normal_dx")
        if not color or not (ngl or ndx):
            raise ManifestError(f"{a['id']}: Farbe oder Normalen fehlen im Archiv")
        dx = ngl is None
        planes = [
            load(color, "RGB"),
            load(rough, "L", 200),
            load(ngl or ndx, "RGB"),
            load(find_map(folder, "ao"), "L", 255),
            load(height, "L", 128),
        ]
        opacity = find_map(folder, "opacity")
        if a.get("holes") == "dark" and opacity:
            planes = holes_as_dark_drain(planes, load(opacity, "L").astype(np.float32) / 255.0)
        out = os.path.join(dl, "mmsc", f"{a['set']}_{a['layer']}.mmsc")
        with open(out + ".part", "wb") as f:
            f.write(b"MMSC" + struct.pack("<IIIf", 1, size, 1 if dx else 0, float(a["tile_m"])))
            for p in planes:
                f.write(np.ascontiguousarray(p).tobytes())
        os.replace(out + ".part", out)
        print(f"  MMSC    {out} ({size} px, Normalen {'DirectX' if dx else 'OpenGL'}, {a['tile_m']} m)")


def cmd_bake(dl, texbake, out, res, sets):
    for s in sorted(sets):
        r = subprocess.run([texbake, "--scans", os.path.join(dl, "mmsc"), "--out", out, "--size", str(SIZES[res]), "--set", s])
        if r.returncode != 0:
            raise ManifestError(f"mm_texbake --scans fehlgeschlagen ({s})")


def selftest():
    """Validation rules (German names like the C++ tests). Uses only the standard library."""
    import tempfile

    ok = 0
    good = {"version": 1, "assets": [{"set": "terrain", "layer": "rock", "id": "X", "source": "ambientCG", "licence": "CC0-1.0",
                                      "tile_m": 2.0, "files": {"2k": {"url": "https://example.invalid/get?file=X_2K-JPG.zip",
                                                                      "sha256": "0" * 64}}}]}

    def expect_fail(name, m):
        nonlocal ok
        try:
            validate_manifest(m)
        except ManifestError:
            ok += 1
            print(f"  ok    {name}")
            return
        raise SystemExit(f"  FAIL  {name}")

    validate_manifest(good)
    ok += 1
    print("  ok    Manifest: gueltiger Eintrag wird akzeptiert")
    bad = json.loads(json.dumps(good))
    bad["assets"][0]["licence"] = "CC-BY-4.0"
    expect_fail("Manifest: Nicht-CC0-Lizenz wird abgelehnt", bad)
    bad = json.loads(json.dumps(good))
    bad["assets"][0]["files"]["2k"]["url"] = "http://example.invalid/x.zip"
    expect_fail("Manifest: unverschluesselte URL wird abgelehnt", bad)
    bad = json.loads(json.dumps(good))
    bad["assets"][0]["files"]["2k"]["sha256"] = "xyz"
    expect_fail("Manifest: kaputter Hash wird abgelehnt", bad)
    bad = json.loads(json.dumps(good))
    bad["assets"].append(dict(bad["assets"][0]))
    expect_fail("Manifest: doppelte Ebene wird abgelehnt", bad)
    bad = json.loads(json.dumps(good))
    bad["assets"][0]["holes"] = "transparent"
    expect_fail("Manifest: unbekannte Lochbehandlung wird abgelehnt", bad)
    bad = json.loads(json.dumps(good))
    bad["assets"][0]["set"], bad["assets"][0]["layer"] = "character", "pores"
    expect_fail("Manifest: Porenebene bleibt prozedural (kein Scan)", bad)
    with tempfile.TemporaryDirectory() as d:
        p = os.path.join(d, "a.zip")
        with open(p, "wb") as f:
            f.write(b"payload")
        good_sha = hashlib.sha256(b"payload").hexdigest()
        assert verify(p, good_sha) and not verify(p, "0" * 64)
        try:
            verify(p, None)
            raise SystemExit("  FAIL  Download: fehlender Hash wird abgelehnt")
        except ManifestError:
            pass
        ok += 1
        print("  ok    Download: falscher oder fehlender sha256 wird abgelehnt")
    try:
        zip_name("https://example.invalid/get?file=../../evil.zip")
        raise SystemExit("  FAIL  Download: Pfad im Dateinamen wird abgelehnt")
    except ManifestError:
        ok += 1
        print("  ok    Download: Pfad im Dateinamen wird abgelehnt")
    validate_manifest(json.load(open(MANIFEST)))
    ok += 1
    print("  ok    Manifest: assets/textures/manifest.json ist gueltig")
    print(f"{ok}/{ok} Pruefungen bestanden")


def main(argv):
    if "--selftest" in argv:
        selftest()
        return 0
    if not argv or argv[0] not in ("all", "fetch", "unpack", "convert", "bake") or "-h" in argv or "--help" in argv:
        print(__doc__)
        return 2
    cmd, opts = argv[0], {}
    i = 1
    while i < len(argv):
        k = argv[i]
        if k == "--pin":
            opts["pin"] = True
            i += 1
            continue
        if i + 1 >= len(argv):
            print(__doc__)
            return 2
        opts[k.lstrip("-")] = argv[i + 1]
        i += 2
    res = opts.get("res", "2k")
    sets = set(opts.get("sets", DEFAULT_SETS).split(","))
    dl = opts.get("dl")
    if res not in SIZES or not dl or not sets <= set(SETS):
        print(__doc__)
        return 2
    dl = os.path.abspath(dl)
    if dl == ROOT or dl.startswith(ROOT + os.sep):
        raise ManifestError("--dl muss ausserhalb des Repositorys liegen (Downloads sind nicht vertrauenswuerdig)")
    assets = selected(validate_manifest(json.load(open(MANIFEST))), sets, res)
    if cmd in ("all", "fetch"):
        cmd_fetch(assets, dl, res, opts.get("pin", False))
        assets = selected(validate_manifest(json.load(open(MANIFEST))), sets, res)
    if cmd in ("all", "unpack"):
        cmd_unpack(assets, dl, res)
    if cmd in ("all", "convert"):
        cmd_convert(assets, dl, res)
    if cmd in ("all", "bake"):
        if "texbake" not in opts or "out" not in opts:
            raise ManifestError("bake braucht --texbake <mm_texbake> und --out <asset-verzeichnis>")
        cmd_bake(dl, opts["texbake"], os.path.abspath(opts["out"]), res, {a["set"] for a in assets})
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except ManifestError as e:
        print(f"Fehler: {e}", file=sys.stderr)
        sys.exit(1)
