#include "engine/render/isosurface.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace mm {

namespace {
Vec3 gradient(const std::function<float(Vec3)>& sdf, Vec3 p, float h) {
    const Vec3 g{sdf(p + Vec3{h, 0, 0}) - sdf(p - Vec3{h, 0, 0}), sdf(p + Vec3{0, h, 0}) - sdf(p - Vec3{0, h, 0}),
                 sdf(p + Vec3{0, 0, h}) - sdf(p - Vec3{0, 0, h})};
    return g * (0.5f / h);
}
}  // namespace

IsoMesh polygonize(const std::function<float(Vec3)>& sdf, Vec3 lo, Vec3 hi, float cell) {
    IsoMesh out;
    const int nx = std::max(2, int(std::ceil((hi.x - lo.x) / cell)) + 1);
    const int ny = std::max(2, int(std::ceil((hi.y - lo.y) / cell)) + 1);
    const int nz = std::max(2, int(std::ceil((hi.z - lo.z) / cell)) + 1);
    auto at = [&](int x, int y, int z) { return (size_t(z) * size_t(ny) + size_t(y)) * size_t(nx) + size_t(x); };
    auto pt = [&](int x, int y, int z) { return lo + Vec3{float(x), float(y), float(z)} * cell; };

    // Sample the field. Blocks of 4^3 samples whose centre is far from the surface take that
    // value (only the sign matters away from the surface), which skips most of the empty volume.
    // The 1.6 margin tolerates SDFs that are not exactly 1-Lipschitz (smooth unions, ellipsoids).
    std::vector<float> f(size_t(nx) * size_t(ny) * size_t(nz));
    constexpr int B = 4;
    const float skip = 1.6f * float(B) * cell * 0.8660254f;
    for (int bz = 0; bz < nz; bz += B)
        for (int by = 0; by < ny; by += B)
            for (int bx = 0; bx < nx; bx += B) {
                const int ex = std::min(bx + B, nx), ey = std::min(by + B, ny), ez = std::min(bz + B, nz);
                const float d = sdf(pt(bx, by, bz) + Vec3{float(B - 1), float(B - 1), float(B - 1)} * (0.5f * cell));
                const bool far = std::abs(d) > skip;
                for (int z = bz; z < ez; ++z)
                    for (int y = by; y < ey; ++y)
                        for (int x = bx; x < ex; ++x) f[at(x, y, z)] = far ? d : sdf(pt(x, y, z));
            }

    // one vertex per surface cell (cell index = index of its min corner)
    std::vector<int32_t> cellVert(f.size(), -1);
    static constexpr int corner[8][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}, {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1}};
    static constexpr int edges[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (int z = 0; z + 1 < nz; ++z)
        for (int y = 0; y + 1 < ny; ++y)
            for (int x = 0; x + 1 < nx; ++x) {
                std::array<float, 8> v;
                int inside = 0;
                for (int c = 0; c < 8; ++c) {
                    v[size_t(c)] = f[at(x + corner[c][0], y + corner[c][1], z + corner[c][2])];
                    inside += v[size_t(c)] < 0;
                }
                if (inside == 0 || inside == 8) continue;
                Vec3 sum{};
                int n = 0;
                for (const auto& e : edges) {
                    const float a = v[size_t(e[0])], b = v[size_t(e[1])];
                    if ((a < 0) == (b < 0)) continue;
                    const float t = a / (a - b);
                    const Vec3 pa{float(corner[e[0]][0]), float(corner[e[0]][1]), float(corner[e[0]][2])};
                    const Vec3 pb{float(corner[e[1]][0]), float(corner[e[1]][1]), float(corner[e[1]][2])};
                    sum += pa + (pb - pa) * t;
                    ++n;
                }
                cellVert[at(x, y, z)] = int32_t(out.positions.size());
                out.positions.push_back(pt(x, y, z) + sum * (cell / float(n)));
            }

    // project onto the surface (stay inside the cell neighbourhood) and take gradient normals
    const float h = cell * 0.25f;
    out.normals.resize(out.positions.size());
    for (size_t i = 0; i < out.positions.size(); ++i) {
        Vec3 p = out.positions[i];
        const Vec3 start = p;
        for (int it = 0; it < 3; ++it) {
            const Vec3 g = gradient(sdf, p, h);
            const float g2 = dot(g, g);
            if (g2 < 1e-12f) break;
            p -= g * (sdf(p) / g2);
        }
        if (length(p - start) < cell) out.positions[i] = p;
        out.normals[i] = normalize(gradient(sdf, out.positions[i], h));
    }

    // one quad per grid edge with a sign change, around the four cells sharing it
    const int dims[3] = {nx, ny, nz};
    for (int axis = 0; axis < 3; ++axis) {
        const int u = (axis + 1) % 3, w = (axis + 2) % 3;
        for (int z = 0; z < nz; ++z)
            for (int y = 0; y < ny; ++y)
                for (int x = 0; x < nx; ++x) {
                    int p[3] = {x, y, z};
                    if (p[axis] + 1 >= dims[axis] || p[u] < 1 || p[w] < 1 || p[u] >= dims[u] - 1 || p[w] >= dims[w] - 1) continue;
                    int q[3] = {x, y, z};
                    q[axis] += 1;
                    const bool a = f[at(p[0], p[1], p[2])] < 0, b = f[at(q[0], q[1], q[2])] < 0;
                    if (a == b) continue;
                    int32_t vq[4];
                    static constexpr int du[4] = {-1, 0, 0, -1}, dw[4] = {-1, -1, 0, 0};
                    bool ok = true;
                    for (int k = 0; k < 4; ++k) {
                        int c[3] = {x, y, z};
                        c[u] += du[k];
                        c[w] += dw[k];
                        vq[k] = cellVert[at(c[0], c[1], c[2])];
                        ok = ok && vq[k] >= 0;
                    }
                    if (!ok) continue;
                    // inside at the lower end -> the surface faces +axis
                    const uint32_t i0 = uint32_t(vq[0]), i1 = uint32_t(vq[1]), i2 = uint32_t(vq[2]), i3 = uint32_t(vq[3]);
                    // split along the shorter diagonal
                    const bool diag02 = length(out.positions[i0] - out.positions[i2]) <= length(out.positions[i1] - out.positions[i3]);
                    if (a) {
                        if (diag02) out.indices.insert(out.indices.end(), {i0, i1, i2, i0, i2, i3});
                        else out.indices.insert(out.indices.end(), {i0, i1, i3, i1, i2, i3});
                    } else {
                        if (diag02) out.indices.insert(out.indices.end(), {i0, i2, i1, i0, i3, i2});
                        else out.indices.insert(out.indices.end(), {i0, i3, i1, i1, i3, i2});
                    }
                }
    }
    return out;
}

}  // namespace mm
