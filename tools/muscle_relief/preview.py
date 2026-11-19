"""Shaded front/side/back preview of the muscle relief on the base mesh, evaluated per pixel.

    python3 -I tools/muscle_relief/preview.py assets/human/makehuman.mhb out.png m|w [cx,cy,half] [scale]
"""
import os
import sys

import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mhb, anatomy

def raster(P2, Z, attrs, tris, size):
    out = np.zeros((size, size, attrs.shape[1])); zb = np.full((size, size), -1e9); mask = np.zeros((size, size), bool)
    for tri in tris:
        xs, ys = P2[tri, 0], P2[tri, 1]
        x0, x1 = int(max(xs.min(), 0)), int(min(xs.max() + 1, size - 1)); y0, y1 = int(max(ys.min(), 0)), int(min(ys.max() + 1, size - 1))
        if x1 < x0 or y1 < y0: continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        d = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
        if abs(d) < 1e-9: continue
        w0 = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / d
        w1 = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / d
        w2 = 1 - w0 - w1
        m = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
        z = w0 * Z[tri[0]] + w1 * Z[tri[1]] + w2 * Z[tri[2]]
        sub = zb[y0:y1 + 1, x0:x1 + 1]; m &= z > sub; sub[m] = z[m]
        val = w0[..., None] * attrs[tri[0]] + w1[..., None] * attrs[tri[1]] + w2[..., None] * attrs[tri[2]]
        out[y0:y1 + 1, x0:x1 + 1][m] = val[m]; mask[y0:y1 + 1, x0:x1 + 1] |= m
    return out, mask

def vertex_normals(P, tris):
    n = np.zeros_like(P)
    fn = np.cross(P[tris[:, 1]] - P[tris[:, 0]], P[tris[:, 2]] - P[tris[:, 0]])
    for k in range(3): np.add.at(n, tris[:, k], fn)
    return n / (np.linalg.norm(n, axis=1, keepdims=True) + 1e-12)

def view(P, tris, attrs, name, size, box):
    (cx, cy, half) = box
    if name == 'front': X, Y, Z = P[:, 0], P[:, 1], P[:, 2]; L = np.array([0.45, 0.55, 0.7])
    elif name == 'back': X, Y, Z = -P[:, 0], P[:, 1], -P[:, 2]; L = np.array([-0.45, 0.55, -0.7])
    else: X, Y, Z = P[:, 2], P[:, 1], P[:, 0]; L = np.array([0.7, 0.55, 0.45])
    P2 = np.stack([(X - cx + half) / (2 * half) * size, size - (Y - cy + half) / (2 * half) * size], 1)
    return raster(P2, Z, attrs, tris, size), L / np.linalg.norm(L)

def main(mhb_path, out, male, box=(0.0, 0.1, 0.5), size=700, scale=1.0):
    base, meshes, _, joints = mhb.load(mhb_path)
    v, uv, tris = meshes['body']
    P = base[v].astype(np.float64)
    reg = anatomy.region_weights(mhb.load.groups, mhb.load.weights[v])
    names = list(reg)
    N = vertex_normals(P, tris)
    attrs = np.concatenate([P, N, np.stack([reg[k] for k in names], 1)], 1)
    anat = anatomy.Anatomy(joints)
    ims = []
    for name in ('front', 'side', 'back'):
        (buf, mask), L = view(P, tris, attrs, name, size, box)
        idx = np.nonzero(mask)
        a = buf[idx]
        p, n = a[:, :3], a[:, 3:6]; n /= np.linalg.norm(n, axis=1, keepdims=True)
        region = {k: a[:, 6 + i] for i, k in enumerate(names)}
        up = np.where(np.abs(n[:, 1:2]) < 0.9, np.array([[0, 1, 0]]), np.array([[1, 0, 0]]))
        T = np.cross(up, n); T /= np.linalg.norm(T, axis=1, keepdims=True); B = np.cross(n, T)
        h, dT, dB = anatomy.surface_slopes(anat, p, n, T, B, region, male)
        np2 = n - (dT * scale)[:, None] * T - (dB * scale)[:, None] * B
        np2 /= np.linalg.norm(np2, axis=1, keepdims=True)
        sh = np.clip(np2 @ L, 0, 1) * 0.75 + 0.2
        img = np.zeros((size, size, 3)); img[idx] = sh[:, None] * np.array([0.9, 0.78, 0.7])
        ims.append(Image.fromarray(np.uint8(np.clip(img, 0, 1) * 255)))
    o = Image.new('RGB', (size * 3, size)); [o.paste(im, (i * size, 0)) for i, im in enumerate(ims)]
    o.save(out)

if __name__ == '__main__':
    box = tuple(float(x) for x in sys.argv[4].split(',')) if len(sys.argv) > 4 else (0.0, 0.1, 0.5)
    main(sys.argv[1], sys.argv[2], sys.argv[3] == 'm', box, scale=float(sys.argv[5]) if len(sys.argv) > 5 else 1.0)
