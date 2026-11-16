#!/usr/bin/env python3
"""Converts MakeHuman hair proxies (CC0 system assets) into assets/human/hair.mhh + a raw texture array.

Every style is a mesh of alpha-textured hair cards. MakeHuman binds proxy vertices to the base mesh
(".mhclo": three base vertices, barycentric weights and an offset scaled per axis by the distance of two
reference vertices). We keep that binding, so game/content/humanhair.cpp re-fits the cards to every
morphed body. Vertices bound to MakeHuman's "helper-hair" cap (which our makehuman.mhb does not keep) are
re-bound to the closest skin triangle of the unmorphed base mesh. No MakeHuman code is used (AGPL); only
the documented file formats are read.

Usage (makehuman/data checkout, the hair folder of the extracted system assets, kept outside the repo):

    uv run -q --with numpy --with pillow python -I tools/import_makehuman_hair.py \
        <makehuman/data> <system-assets>/hair assets/human/makehuman.mhb assets/human/hair.mhh /tmp/hair.rgba [preview dir]
    build-check/mm_texbake --rgba /tmp/hair.rgba --dds assets/human/hair.dds

Deterministic: same inputs -> byte-identical outputs.

Texture array (raw "MMRA" u32 size, size, layers + RGBA8 rows; one 1024^2 layer per style, baked to BC7
sRGB with mips by mm_texbake). Channels, all written so that the sRGB decode returns the value below:
    r = strand luminance, normalised to a mean of 0.5 over the hair (the shader tints it with the hair colour)
    g, b = strand direction in UV space (u, v) * 0.5 + 0.5, pointing from root to tip (structure tensor of the
           strand texture; the sign comes from the card geometry: away from the crown)
    a = coverage (alpha), cut to the texels the cards actually use (no stray logos)

Binary layout of hair.mhh (little endian), read by game/content/humanhair.cpp:
    "MMHH" u32 version (1)
    u32 bodyVerts                  render vertices of the "body" mesh in makehuman.mhb (binding check)
    u32 texSize, u32 layers        hair texture array the layers refer to
    u32 nStyles, per style:
        str name, u32 layer
        u32[3][2] scale vertices (x, y, z axis: two body vertices each), f32[3] reference distances (m)
        u32 nVerts, per vertex: u32[3] body vertex, f32[3] weight, f32[3] offset (m), f32 u, f32 v,
                 f32 occlusion by the style's own cards (1 open .. 0.35)
        u32 nTris, u32[3] * nTris  (counter-clockwise seen from outside)
str = u8 length + bytes. Body vertices index the render vertices of the "body" mesh of makehuman.mhb
(HumanBody::body in the game).
"""
import json
import os
import re
import struct
import sys

import numpy as np
from PIL import Image

DM = 0.1  # MakeHuman units are decimetres
TEX = 1024
# styles in texture-layer order (the game maps its Hair enum onto these names)
STYLES = ["short02", "short04", "short01", "short03", "long01", "braid01", "ponytail01", "bob01"]


def read_obj(path):
    v, vt, faces, groups = [], [], [], {}
    g = None
    with open(path) as f:
        for line in f:
            if line.startswith("v "):
                v.append([float(x) for x in line.split()[1:4]])
            elif line.startswith("vt "):
                vt.append([float(x) for x in line.split()[1:3]])
            elif line.startswith("g "):
                g = line.split()[1]
            elif line.startswith("f "):
                c = []
                for tok in line.split()[1:]:
                    p = tok.split("/")
                    c.append((int(p[0]) - 1, int(p[1]) - 1 if len(p) > 1 and p[1] else -1))
                faces.append(c)
                groups.setdefault(g, []).append(c)
    return np.array(v, dtype=np.float64), np.array(vt, dtype=np.float64), faces, groups


LICENSE_CC0 = re.compile(r"^\s*#?\s*license\s*:?\s*CC0\s*$", re.IGNORECASE | re.MULTILINE)


def check(cond, msg):
    """Input validation that survives python -O (unlike assert)."""
    if not cond:
        raise SystemExit(msg)


def require_cc0(path, text):
    """Stops unless the file's header (before its data) carries a 'license CC0' line."""
    head = text.split("\nverts", 1)[0][:4000]
    if not LICENSE_CC0.search(head):
        raise SystemExit(f"{path}: no 'license CC0' line in the header - not converted")


def inside(base, rel):
    """rel resolved against base; stops when it leaves base (absolute paths, '..', symlinks out)."""
    root = os.path.realpath(base)
    p = os.path.realpath(os.path.join(root, rel))
    if os.path.commonpath([root, p]) != root:
        raise SystemExit(f"{rel}: path leaves {base} - not read")
    return p


def read_mhclo(path):
    refs, header, reading = [], {}, False
    text = open(path).read()
    require_cc0(path, text)
    for line in text.splitlines():
        p = line.split()
        if not p or p[0].startswith("#"):
            continue
        if p[0] == "verts":
            reading = True
            continue
        if reading and p[0].lstrip("-").isdigit():
            if len(p) == 1:
                refs.append(([int(p[0])] * 3, [1.0, 0.0, 0.0], [0.0, 0.0, 0.0]))
            else:
                refs.append(([int(x) for x in p[:3]], [float(x) for x in p[3:6]], [float(x) for x in p[6:9]]))
            continue
        header[p[0]] = p[1:]
    check("delete_verts" not in header, "delete_verts is not supported")
    return refs, header


def read_mhb_body(path):
    """Base positions (m) and the render vertices of the body mesh: list of mhb vertex indices."""
    d = open(path, "rb").read()
    check(d[:4] == b"MMHB" and struct.unpack_from("<I", d, 4)[0] == 1, "makehuman.mhb: not an MMHB v1 file")
    o = 8
    n = struct.unpack_from("<I", d, o)[0]
    o += 4
    base = np.frombuffer(d, dtype="<f4", count=n * 3, offset=o).reshape(-1, 3)
    o += n * 12
    nm = struct.unpack_from("<I", d, o)[0]
    o += 4
    for _ in range(nm):
        ln = d[o]
        name = d[o + 1:o + 1 + ln].decode()
        o += 1 + ln
        nrv = struct.unpack_from("<I", d, o)[0]
        o += 4
        rv = np.frombuffer(d, dtype=[("v", "<u4"), ("u", "<f4"), ("t", "<f4")], count=nrv, offset=o)
        o += nrv * 12
        nt = struct.unpack_from("<I", d, o)[0]
        o += 4 + nt * 12
        if name == "body":
            return base, rv["v"].astype(np.int64)
    raise SystemExit("makehuman.mhb has no body mesh")


def closest_on_tris(p, a, b, c):
    """Closest points of p (n,3) on triangles (n,3 each), as barycentrics (Ericson 5.1.5, vectorised)."""
    ab, ac, ap = b - a, c - a, p - a
    d1, d2 = (ab * ap).sum(1), (ac * ap).sum(1)
    bp = p - b
    d3, d4 = (ab * bp).sum(1), (ac * bp).sum(1)
    cp = p - c
    d5, d6 = (ab * cp).sum(1), (ac * cp).sum(1)
    va, vb, vc = d3 * d6 - d5 * d4, d5 * d2 - d1 * d6, d1 * d4 - d3 * d2
    den = 1.0 / np.where(np.abs(va + vb + vc) < 1e-30, 1e-30, va + vb + vc)
    v, w = vb * den, vc * den
    bary = np.stack([1 - v - w, v, w], 1)
    # region tests in reverse priority so that the first matching region wins
    e_bc = (va <= 0) & ((d4 - d3) >= 0) & ((d5 - d6) >= 0)
    t = (d4 - d3) / np.maximum((d4 - d3) + (d5 - d6), 1e-30)
    bary[e_bc] = np.stack([0 * t, 1 - t, t], 1)[e_bc]
    e_ac = (vb <= 0) & (d2 >= 0) & (d6 <= 0)
    t = d2 / np.where(np.abs(d2 - d6) < 1e-30, 1e-30, d2 - d6)
    bary[e_ac] = np.stack([1 - t, 0 * t, t], 1)[e_ac]
    e_ab = (vc <= 0) & (d1 >= 0) & (d3 <= 0)
    t = d1 / np.where(np.abs(d1 - d3) < 1e-30, 1e-30, d1 - d3)
    bary[e_ab] = np.stack([1 - t, t, 0 * t], 1)[e_ab]
    c_c = (d6 >= 0) & (d5 <= d6)
    bary[c_c] = [0, 0, 1]
    c_b = (d3 >= 0) & (d4 <= d3)
    bary[c_b] = [0, 1, 0]
    c_a = (d1 <= 0) & (d2 <= 0)
    bary[c_a] = [1, 0, 0]
    return bary


def rebind(points, base_v, body_tris):
    """Binds points to their closest body triangle: (refs, weights, offsets)."""
    a, b, c = base_v[body_tris[:, 0]], base_v[body_tris[:, 1]], base_v[body_tris[:, 2]]
    cen = (a + b + c) / 3
    out = []
    for p in points:
        cand = np.argsort(((cen - p) ** 2).sum(1), kind="stable")[:48]
        bary = closest_on_tris(np.repeat(p[None], len(cand), 0), a[cand], b[cand], c[cand])
        q = bary[:, :1] * a[cand] + bary[:, 1:2] * b[cand] + bary[:, 2:] * c[cand]
        d = ((q - p) ** 2).sum(1)
        k = int(np.argmin(d))
        t = body_tris[cand[k]]
        out.append(([int(x) for x in t], [float(x) for x in bary[k]], [float(x) for x in (p - q[k])]))
    return out


# ---------------------------------------------------------------- texture

def srgb_to_lin(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def lin_to_srgb(c):
    c = np.clip(c, 0, 1)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)


def gauss_blur(img, sigma):
    r = int(3 * sigma + 0.5)
    x = np.arange(-r, r + 1, dtype=np.float64)
    k = np.exp(-x * x / (2 * sigma * sigma))
    k /= k.sum()
    out = img
    for axis in (0, 1):
        pad = [(0, 0)] * out.ndim
        pad[axis] = (r, r)
        p = np.pad(out, pad, mode="edge")
        acc = np.zeros_like(out)
        for i, w in enumerate(k):
            sl = [slice(None)] * out.ndim
            sl[axis] = slice(i, i + out.shape[axis])
            acc += w * p[tuple(sl)]
        out = acc
    return out


def push_pull(val, w):
    """Fills texels with weight 0 from their surroundings (weighted pyramid), so mips never pull in black."""
    levels = [(val * w[..., None], w)]
    while levels[-1][1].shape[0] > 1:
        v, ww = levels[-1]
        n = v.shape[0] // 2
        v = v.reshape(n, 2, n, 2, -1).sum((1, 3))
        ww = ww.reshape(n, 2, n, 2).sum((1, 3))
        levels.append((v, ww))
    v, ww = levels[-1]
    filled = v / np.maximum(ww, 1e-12)[..., None]
    for v, ww in reversed(levels[:-1]):
        up = np.repeat(np.repeat(filled, 2, 0), 2, 1)
        own = v / np.maximum(ww, 1e-12)[..., None]
        a = np.clip(ww, 0, 1)[..., None]
        filled = own * a + up * (1 - a)
    return filled


def raster_tris(uv_tris, vals, size):
    """Accumulates a per-triangle vector over the texels each UV triangle covers (texel centres)."""
    acc = np.zeros((size, size, vals.shape[1]))
    cov = np.zeros((size, size))
    for t, val in zip(uv_tris, vals):
        P = t * size  # pixel coordinates, y = row from the top (v flipped)
        P = np.stack([P[:, 0], size - P[:, 1]], 1)
        x0, y0 = np.floor(P.min(0)).astype(int)
        x1, y1 = np.ceil(P.max(0)).astype(int)
        x0, y0, x1, y1 = max(x0 - 1, 0), max(y0 - 1, 0), min(x1 + 1, size), min(y1 + 1, size)
        if x1 <= x0 or y1 <= y0:
            continue
        ys, xs = np.mgrid[y0:y1, x0:x1] + 0.5
        a, b, c = P
        den = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
        if abs(den) < 1e-12:
            continue
        l0 = ((b[1] - c[1]) * (xs - c[0]) + (c[0] - b[0]) * (ys - c[1])) / den
        l1 = ((c[1] - a[1]) * (xs - c[0]) + (a[0] - c[0]) * (ys - c[1])) / den
        l2 = 1 - l0 - l1
        e = 0.75 / size * size / max(abs(den) ** 0.5, 1.0)  # a little conservative: thin cards stay covered
        m = (l0 >= -e) & (l1 >= -e) & (l2 >= -e)
        acc[y0:y1, x0:x1][m] += val
        cov[y0:y1, x0:x1][m] += 1
    return acc, cov


def bake_layer(png, uv, tris_uv_idx, pos3, tris_pos_idx, crown):
    """One texture layer (TEX^2 RGBA8) of a style. uv: (n,2); pos3: hair vertex positions (dm)."""
    im = np.asarray(Image.open(png).convert("RGBA"), dtype=np.float64) / 255.0
    s = im.shape[0]
    check(im.shape[0] == im.shape[1] and s % TEX == 0, f"{png}: texture not square or not a multiple of {TEX}")
    k = s // TEX
    a = im[..., 3]
    lin = srgb_to_lin(im[..., :3])
    # coverage-weighted downsample to TEX
    aw = a.reshape(TEX, k, TEX, k).sum((1, 3))
    rgb = (lin * a[..., None]).reshape(TEX, k, TEX, k, 3).sum((1, 3)) / np.maximum(aw, 1e-12)[..., None]
    alpha = aw / (k * k)
    lum = rgb @ np.array([0.2126, 0.7152, 0.0722])

    # per-triangle tip direction in UV space: the 3D direction away from the crown, mapped through the
    # triangle's UV parameterisation (least squares)
    tuv = uv[tris_uv_idx]
    tp = pos3[tris_pos_idx]
    e1, e2 = tp[:, 1] - tp[:, 0], tp[:, 2] - tp[:, 0]
    t1, t2 = tuv[:, 1] - tuv[:, 0], tuv[:, 2] - tuv[:, 0]
    cen = tp.mean(1)
    away = cen - crown
    away /= np.maximum(np.linalg.norm(away, axis=1, keepdims=True), 1e-9)
    away[:, 1] -= 0.6  # hair falls: favour downwards
    vals = []
    for i in range(len(tp)):
        T = np.array([[t1[i, 0], t2[i, 0]], [t1[i, 1], t2[i, 1]]])
        if abs(np.linalg.det(T)) < 1e-14:
            vals.append([0.0, 0.0, 0.0])
            continue
        M = np.stack([e1[i], e2[i]], 1) @ np.linalg.inv(T)  # dP/d(u,v), 3x2
        duv, *_ = np.linalg.lstsq(M, away[i], rcond=None)
        n = np.linalg.norm(duv)
        vals.append([duv[0] / max(n, 1e-12), duv[1] / max(n, 1e-12), 1.0] if n > 1e-12 else [0.0, 0.0, 0.0])
    acc, cov = raster_tris(tuv, np.array(vals), TEX)
    used = cov > 0
    # strand orientation: structure tensor of luminance and coverage (gradients across the strands)
    img = lum / max(lum[alpha > 0.5].mean(), 1e-6) + 2.0 * alpha
    gy, gx = np.gradient(img)  # rows (down), columns (right)
    gu, gv = gx, -gy           # UV axes: u right, v up
    J = np.stack([gu * gu, gu * gv, gv * gv], -1)
    J = gauss_blur(J, 8.0)
    theta = 0.5 * np.arctan2(2 * J[..., 1], J[..., 0] - J[..., 2])  # dominant gradient angle
    lam = np.sqrt((J[..., 0] - J[..., 2]) ** 2 + 4 * J[..., 1] ** 2)
    coherence = lam / np.maximum(J[..., 0] + J[..., 2], 1e-12)
    flow = np.stack([-np.sin(theta), np.cos(theta)], -1)  # perpendicular to the gradient
    geo = acc[..., :2] / np.maximum(np.linalg.norm(acc[..., :2], axis=-1, keepdims=True), 1e-12)
    flip = (flow * geo).sum(-1) < 0
    flow[flip] *= -1
    c = np.clip((coherence - 0.25) / 0.4, 0, 1)[..., None]
    flow = flow * c + geo * (1 - c)
    flow /= np.maximum(np.linalg.norm(flow, axis=-1, keepdims=True), 1e-12)

    # coverage only where cards are mapped (drops logos and paint outside the islands)
    used_d = used.copy()
    for _ in range(3):
        used_d = used_d | np.roll(used_d, 1, 0) | np.roll(used_d, -1, 0) | np.roll(used_d, 1, 1) | np.roll(used_d, -1, 1)
    alpha = alpha * used_d
    # luminance normalised to a mean of 0.5 (linear) over the hair; soft knee against painted highlights
    w = alpha * (alpha > 0.3)
    mean = (lum * w).sum() / max(w.sum(), 1e-9)
    ln = lum / max(mean, 1e-6) * 0.5
    ln = np.where(ln > 0.8, 0.8 + (ln - 0.8) / (1 + (ln - 0.8) * 2.5), ln)
    # fill everything outside the strands from the strands (mip-safe), flow also from the geometry
    fw = np.clip(alpha * 4, 0, 1)
    ln = push_pull(ln[..., None], fw)[..., 0]
    fl = push_pull(flow, np.maximum(fw, used * 0.05))
    fl /= np.maximum(np.linalg.norm(fl, axis=-1, keepdims=True), 1e-12)
    out = np.zeros((TEX, TEX, 4))
    out[..., 0] = lin_to_srgb(ln)
    out[..., 1] = lin_to_srgb(fl[..., 0] * 0.5 + 0.5)
    out[..., 2] = lin_to_srgb(fl[..., 1] * 0.5 + 0.5)
    out[..., 3] = alpha
    return np.round(np.clip(out, 0, 1) * 255).astype(np.uint8), fl, ln, alpha


def self_occlusion(p, tris, crown):
    """Per-vertex occlusion by the style's own cards (rest pose, dm): area of the cards in front of a
    vertex (outwards from the head axis, within 3 cm, cosine-weighted) -> 1 (open) .. 0.35 (deep inside)."""
    q = np.repeat(crown[None], len(p), 0)
    q[:, 1] = np.clip(p[:, 1], crown[1] - 5.0, crown[1])
    n = p - q
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    t = p[np.array(tris)]
    cen = t.mean(1)
    area = 0.5 * np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1)
    occ = np.zeros(len(p))
    for i in range(0, len(p), 128):
        d = cen[None] - p[i:i + 128, None]
        dist = np.linalg.norm(d, axis=2)
        along = (d * n[i:i + 128, None]).sum(2)
        w = area[None] * np.clip(1 - dist / 0.3, 0, 1) * np.clip(along / np.maximum(dist, 1e-9), 0, 1) * (along > 0.02)
        occ[i:i + 128] = w.sum(1)
    ref = max(np.percentile(occ, 95), 1e-9)
    return 1 - 0.65 * np.clip(occ / ref, 0, 1)


def main():
    if len(sys.argv) < 6:
        print(__doc__)
        sys.exit(2)
    data, hairdir, mhb, out, rgba_out = sys.argv[1:6]
    preview = sys.argv[6] if len(sys.argv) > 6 else None
    base_v, _, _, groups = read_obj(os.path.join(data, "3dobjs", "base.obj"))
    # the vertices makehuman.mhb keeps (same rule as tools/import_makehuman.py) -> its index space
    used = set()
    for g in ["body", "helper-l-eye", "helper-r-eye", "helper-l-eyelashes-1", "helper-l-eyelashes-2",
              "helper-r-eyelashes-1", "helper-r-eyelashes-2"]:
        for fc in groups[g]:
            used.update(c[0] for c in fc)
    for vs in json.load(open(os.path.join(data, "rigs", "default.mhskel")))["joints"].values():
        used.update(vs)
    keep = sorted(used)
    remap = {o: i for i, o in enumerate(keep)}
    mhb_base, body_rv = read_mhb_body(mhb)
    check(len(mhb_base) == len(keep), "makehuman.mhb was not made from this base mesh")
    check(np.abs(mhb_base - (base_v[keep] * DM).astype(np.float32)).max() == 0, "makehuman.mhb: base positions differ from the base mesh")
    first_rv = {}
    for i, kv in enumerate(body_rv):
        first_rv.setdefault(int(kv), i)
    body_verts = set(c[0] for fc in groups["body"] for c in fc)
    body_tris = []
    for fc in groups["body"]:
        for k in range(1, len(fc) - 1):
            body_tris.append((fc[0][0], fc[k][0], fc[k + 1][0]))
    body_tris = np.array(body_tris)

    def rv(orig):
        return first_rv[remap[orig]]

    # crown: top of the skull, a little behind the middle (base mesh, dm)
    head = np.array(sorted(body_verts))
    hv = base_v[head]
    top = hv[hv[:, 1] > hv[:, 1].max() - 0.15]
    crown = np.array([0.0, hv[:, 1].max() - 0.6, top[:, 2].mean() - 0.2])

    styles, layers = [], []
    for li, name in enumerate(STYLES):
        d = os.path.join(hairdir, name)
        hv3, hvt, faces, _ = read_obj(os.path.join(d, name + ".obj"))
        refs, hdr = read_mhclo(os.path.join(d, name + ".mhclo"))
        check(len(refs) == len(hv3), name)
        mat = open(os.path.join(d, name + ".mhmat")).read()
        require_cc0(name + ".mhmat", mat)
        tex = inside(d, [ln.split()[1] for ln in mat.splitlines() if ln.startswith("diffuseTexture")][0])
        scale = {ax: (int(hdr[ax + "_scale"][0]), int(hdr[ax + "_scale"][1]), float(hdr[ax + "_scale"][2])) for ax in "xyz"}
        for ax in "xyz":
            check(scale[ax][0] in body_verts and scale[ax][1] in body_verts, f"{name}: scale reference vertex not on the body")
        # proxy rest positions on the unmorphed base mesh (per-axis scale of the offsets)
        sc = np.array([abs(base_v[scale[ax][0], i] - base_v[scale[ax][1], i]) / scale[ax][2] for i, ax in enumerate("xyz")])
        rest = np.array([sum(w * base_v[r] for r, w in zip(rs, ws)) + np.array(off) * sc for rs, ws, off in refs])
        bind = list(refs)
        loose = [i for i, (rs, ws, off) in enumerate(refs) if any(r not in body_verts for r in rs)]
        if loose:
            for i, b in zip(loose, rebind(rest[loose], base_v, body_tris)):
                bind[i] = (b[0], b[1], list(np.array(b[2]) / sc))
        # render vertices: split at UV seams, triangulated quads
        key_index, verts, tris, tri_pos, tri_uv = {}, [], [], [], []
        for fc in faces:
            ids = []
            for vi, ti in fc:
                k = (vi, ti)
                if k not in key_index:
                    key_index[k] = len(verts)
                    verts.append((vi, hvt[ti] if ti >= 0 else (0.0, 0.0)))
                ids.append(key_index[k])
            for k in range(1, len(ids) - 1):
                tris.append((ids[0], ids[k], ids[k + 1]))
                tri_pos.append((fc[0][0], fc[k][0], fc[k + 1][0]))
                tri_uv.append((fc[0][1], fc[k][1], fc[k + 1][1]))
        # MakeHuman faces wind clockwise seen from outside? make them face away from the head centre
        tp = rest[np.array(tri_pos)]
        fn = np.cross(tp[:, 1] - tp[:, 0], tp[:, 2] - tp[:, 0])
        outward = ((fn * (tp.mean(1) - crown)).sum(1) > 0).mean()
        flip_wind = outward < 0.5
        if flip_wind:
            tris = [(a, c, b) for a, b, c in tris]
        ao = self_occlusion(rest[[vi for vi, _ in verts]], tris, crown)
        lay, fl, lnm, alpha = bake_layer(tex, hvt, np.array(tri_uv), rest, np.array(tri_pos), crown)
        layers.append(lay)
        styles.append((name, li, scale, verts, bind, tris, ao))
        print(f"{name}: {len(verts)} vertices, {len(tris)} triangles, {len(loose)} re-bound, winding {'flipped' if flip_wind else 'kept'}, "
              f"uv {hvt.min(0)} .. {hvt.max(0)}")
        if preview:
            os.makedirs(preview, exist_ok=True)
            Image.fromarray(lay[..., :3][..., [0, 0, 0]]).save(os.path.join(preview, f"{name}_lum.png"))
            fc = np.zeros((TEX, TEX, 3), dtype=np.uint8)
            fc[..., 0] = np.round((fl[..., 0] * 0.5 + 0.5) * 255)
            fc[..., 1] = np.round((fl[..., 1] * 0.5 + 0.5) * 255)
            fc[..., 2] = np.round(alpha * 255)
            Image.fromarray(fc).save(os.path.join(preview, f"{name}_flow.png"))

    # ---- write hair.mhh
    def s(b, text):
        e = text.encode()
        b += struct.pack("<B", len(e)) + e

    b = bytearray(b"MMHH") + struct.pack("<I", 1)
    b += struct.pack("<III", len(body_rv), TEX, len(layers))
    b += struct.pack("<I", len(styles))
    for name, li, scale, verts, bind, tris, ao in styles:
        s(b, name)
        b += struct.pack("<I", li)
        for ax in "xyz":
            b += struct.pack("<II", rv(scale[ax][0]), rv(scale[ax][1]))
        b += struct.pack("<3f", *[scale[ax][2] * DM for ax in "xyz"])
        b += struct.pack("<I", len(verts))
        for (vi, uv), occ in zip(verts, ao):
            rs, ws, off = bind[vi]
            b += struct.pack("<3I3f3f3f", *[rv(r) for r in rs], *ws, *[o * DM for o in off], float(uv[0]), float(uv[1]), float(occ))
        b += struct.pack("<I", len(tris))
        b += np.array(tris, dtype="<u4").tobytes()
    with open(out, "wb") as f:
        f.write(b)
    print(f"wrote {out}: {len(b) / 1e6:.2f} MB")
    with open(rgba_out, "wb") as f:
        f.write(b"MMRA" + struct.pack("<III", TEX, TEX, len(layers)))
        for lay in layers:
            f.write(lay[::-1].tobytes())  # row 0 = v 0 (texture t = mesh v)
    print(f"wrote {rgba_out}: {len(layers)} layers of {TEX}^2")


if __name__ == "__main__":
    main()
