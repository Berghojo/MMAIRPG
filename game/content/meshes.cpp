#include "game/content/meshes.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/content/materials.hpp"

namespace game {
using namespace mm;

namespace {

/** Tube between two points with per-ring radius; uv.x around, uv.y along. */
void tube(MeshData& m, Vec3 a, Vec3 b, float ra, float rb, int segs, uint8_t layer, float uvAround, float uvAlong, float windA,
          float windB, int rings = 1) {
    const Vec3 axis = normalize(b - a);
    const Vec3 t = normalize(std::abs(axis.y) < 0.95f ? cross(axis, Vec3{0, 1, 0}) : cross(axis, Vec3{1, 0, 0}));
    const Vec3 bt = cross(axis, t);
    const auto base = uint32_t(m.vertices.size());
    for (int r = 0; r <= rings; ++r) {
        const float k = float(r) / float(rings);
        const Vec3 c = lerp3(a, b, k);
        const float rad = ra + (rb - ra) * k;
        for (int s = 0; s <= segs; ++s) {
            const float ang = float(s) / float(segs) * 2 * PI;
            const Vec3 n = t * std::cos(ang) + bt * std::sin(ang);
            m.vertex(c + n * rad, n, float(s) / float(segs) * uvAround, k * uvAlong, layer, 0, windA + (windB - windA) * k);
        }
    }
    for (int r = 0; r < rings; ++r)
        for (int s = 0; s < segs; ++s) {
            const uint32_t i0 = base + uint32_t(r * (segs + 1) + s), i1 = i0 + 1, i2 = i0 + uint32_t(segs + 1), i3 = i2 + 1;
            m.tri(i0, i1, i2);  // counter-clockwise seen from outside
            m.tri(i1, i3, i2);
        }
}

/** A double-sided-rendered foliage card from `root` along `dir`, `width` across `side`. */
void card(MeshData& m, Vec3 root, Vec3 dir, Vec3 side, float len, float width, uint8_t layer, Vec3 normalBias, float windRoot,
          float windTip) {
    const Vec3 n = normalize(cross(dir, side) * 0.4f + normalBias);
    const uint8_t f = MF_CUTOUT | MF_TRANSLUCENT;
    const Vec3 tip = root + dir * len;
    const uint32_t a = m.vertex(root - side * (width * 0.5f), n, 0, 0, layer, f, windRoot);
    const uint32_t b = m.vertex(root + side * (width * 0.5f), n, 1, 0, layer, f, windRoot);
    const uint32_t c = m.vertex(tip + side * (width * 0.5f), n, 1, 1, layer, f, windTip);
    const uint32_t d = m.vertex(tip - side * (width * 0.5f), n, 0, 1, layer, f, windTip);
    m.quad(a, b, c, d);
}

float vnoise3(float x, float y, float z, uint32_t seed) {
    const int ix = int(std::floor(x)), iy = int(std::floor(y)), iz = int(std::floor(z));
    float fx = x - float(ix), fy = y - float(iy), fz = z - float(iz);
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    fz = fz * fz * (3 - 2 * fz);
    auto h = [&](int a, int b, int c) { return float(hash3(seed, a, b, c) >> 8) / 16777216.0f; };
    auto lx = [&](int b, int c) { return h(ix, b, c) + (h(ix + 1, b, c) - h(ix, b, c)) * fx; };
    const float y0 = lx(iy, iz) + (lx(iy + 1, iz) - lx(iy, iz)) * fy;
    const float y1 = lx(iy, iz + 1) + (lx(iy + 1, iz + 1) - lx(iy, iz + 1)) * fy;
    return y0 + (y1 - y0) * fz;
}

}  // namespace

MeshData makeSpruce(int lod, uint32_t seed) {
    Rng rng(seed);
    MeshData m;
    const float H = 11.0f;
    tube(m, {0, -0.3f, 0}, {0, H, 0}, 0.24f, 0.02f, lod == 0 ? 10 : 6, V_BARK, 2, 6, 0, 0.35f, lod == 0 ? 4 : 1);
    const int whorls = lod == 0 ? 15 : 6;
    const int perWhorl = lod == 0 ? 7 : 5;
    for (int w = 0; w < whorls; ++w) {
        const float t = float(w) / float(whorls);
        const float y = 1.4f + t * (H - 1.9f);
        const float len = (1.0f - t) * 2.9f + 0.45f;
        const float droop = -0.35f - 0.25f * (1 - t);
        for (int b = 0; b < perWhorl; ++b) {
            const float ang = (float(b) + rng.range(-0.3, 0.3)) / float(perWhorl) * 2 * PI + float(w) * 0.9f;
            const Vec3 out{std::cos(ang), 0, std::sin(ang)};
            const Vec3 dir = normalize(out + Vec3{0, droop, 0});
            const Vec3 side = normalize(cross(Vec3{0, 1, 0}, out));
            const Vec3 root = Vec3{0, y, 0} + out * 0.05f;
            const float width = len * (lod == 0 ? 0.62f : 0.85f);
            const float wr = 0.15f + 0.6f * t, wt = 0.6f + 0.4f * t;
            card(m, root, dir, side, len, width, V_NEEDLES, out * 0.8f + Vec3{0, 0.6f, 0}, wr, wt);
            // second, tilted card gives the branch volume when seen edge-on
            const Vec3 side2 = normalize(side * 0.35f + Vec3{0, 1, 0});
            card(m, root, dir, side2, len * 0.9f, width * 0.55f, V_NEEDLES, out * 0.8f + Vec3{0, 0.4f, 0}, wr, wt);
        }
    }
    // crown tip
    for (int b = 0; b < 3; ++b) {
        const float ang = float(b) / 3.0f * 2 * PI;
        const Vec3 out{std::cos(ang), 0, std::sin(ang)};
        card(m, {0, H - 1.2f, 0}, normalize(Vec3{0, 1, 0} + out * 0.15f), normalize(cross(Vec3{0, 1, 0}, out)), 1.4f, 0.7f, V_NEEDLES,
             out + Vec3{0, 0.5f, 0}, 0.8f, 1.0f);
    }
    return m;
}

MeshData makeBirch(int lod, uint32_t seed) {
    Rng rng(seed);
    MeshData m;
    const float H = 9.0f;
    const float lean = rng.range(-0.25, 0.25);
    const Vec3 top{lean, H, lean * 0.5f};
    tube(m, {0, -0.3f, 0}, top, 0.17f, 0.04f, lod == 0 ? 9 : 5, V_BIRCH, 1, 5, 0, 0.3f, lod == 0 ? 4 : 1);
    const int branches = lod == 0 ? 9 : 6;
    for (int i = 0; i < branches; ++i) {
        const float t = 0.35f + 0.6f * float(i) / float(branches);
        const Vec3 start = lerp3(Vec3{0, 0, 0}, top, t);
        const float ang = float(i) * 2.4f + rng.range(-0.3, 0.3);
        const Vec3 out{std::cos(ang), 0.55f + 0.3f * t, std::sin(ang)};
        const float len = (1.2f - t * 0.7f) * 2.4f;
        const Vec3 end = start + normalize(out) * len;
        if (lod == 0) tube(m, start, end, 0.05f, 0.012f, 5, V_BIRCH, 1, 1, 0.3f, 0.7f);
        // leaf clusters along and at the end of the branch
        const int clusters = lod == 0 ? 4 : 2;
        for (int c = 0; c < clusters; ++c) {
            const Vec3 p = lerp3(start, end, 0.45f + 0.55f * float(c + 1) / float(clusters));
            const float s = (lod == 0 ? 1.3f : 2.0f) * rng.range(0.8, 1.15);
            for (int k = 0; k < 3; ++k) {
                const float a2 = float(k) / 3.0f * PI + ang;
                const Vec3 side{std::cos(a2), 0, std::sin(a2)};
                const Vec3 up = normalize(Vec3{0, 1, 0} + side * 0.2f * float(k - 1));
                card(m, p - up * (s * 0.5f), up, side, s, s, V_LEAVES, normalize(p - Vec3{0, p.y, 0}) + Vec3{0, 0.7f, 0}, 0.6f, 0.9f);
            }
        }
    }
    // crown
    for (int k = 0; k < (lod == 0 ? 5 : 3); ++k) {
        const float a2 = float(k) / 5.0f * PI;
        const Vec3 side{std::cos(a2), 0, std::sin(a2)};
        card(m, top - Vec3{0, 1.6f, 0}, {0, 1, 0}, side, 2.6f, 2.4f, V_LEAVES, side * 0.3f + Vec3{0, 1, 0}, 0.6f, 1.0f);
    }
    return m;
}

MeshData makeRock(int lod, uint32_t seed) {
    // icosphere
    const float t = (1.0f + std::sqrt(5.0f)) / 2.0f;
    std::vector<Vec3> v = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t},
                           {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    std::vector<uint32_t> f = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8,
                               3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
    for (Vec3& p : v) p = normalize(p);
    const int subdiv = lod == 0 ? 3 : 1;
    for (int s = 0; s < subdiv; ++s) {
        std::vector<uint32_t> nf;
        std::vector<std::pair<uint64_t, uint32_t>> cache;
        auto mid = [&](uint32_t a, uint32_t b) {
            const uint64_t key = (uint64_t(std::min(a, b)) << 32) | std::max(a, b);
            for (auto& c : cache)
                if (c.first == key) return c.second;
            v.push_back(normalize((v[a] + v[b]) * 0.5f));
            cache.push_back({key, uint32_t(v.size() - 1)});
            return uint32_t(v.size() - 1);
        };
        for (size_t i = 0; i < f.size(); i += 3) {
            const uint32_t a = f[i], b = f[i + 1], c = f[i + 2];
            const uint32_t ab = mid(a, b), bc = mid(b, c), ca = mid(c, a);
            nf.insert(nf.end(), {a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca});
        }
        f.swap(nf);
    }
    Rng rng(seed);
    const Vec3 scale{float(rng.range(1.2, 1.9)), float(rng.range(0.7, 1.1)), float(rng.range(0.9, 1.4))};
    MeshData m;
    for (const Vec3& p : v) {
        float n = 0, amp = 0.5f, freq = 1.3f;
        for (int o = 0; o < 4; ++o) {
            n += amp * (vnoise3(p.x * freq + 5, p.y * freq, p.z * freq, seed) - 0.5f);
            amp *= 0.5f;
            freq *= 2.1f;
        }
        Vec3 q = p * (1.0f + n * 0.9f);
        // flat facets: quantise a little for a fractured look
        q = q * scale;
        q.y = std::max(q.y, -0.25f);  // flat bottom sits in the ground
        m.vertex(q, p, 0, 0, 0, MF_TRIPLANAR, 0, 1);
    }
    m.indices = f;  // icosahedron faces are counter-clockwise from outside
    m.computeNormals();
    // ambient occlusion: darker underneath
    for (MeshVertex& mv : m.vertices) mv.ao = uint8_t(std::lround(std::clamp(0.55f + mv.py * 0.6f, 0.4f, 1.0f) * 255));
    return m;
}

MeshData makeLimb(float r0, float r1, float length, int segs) {
    MeshData m;
    const int rings = 6, capRings = 4;
    auto ring = [&](float y, float r, float ny) {
        for (int s = 0; s <= segs; ++s) {
            const float a = float(s) / float(segs) * 2 * PI;
            const Vec3 n = normalize(Vec3{std::cos(a), ny, std::sin(a)});
            m.vertex({std::cos(a) * r, y, std::sin(a) * r}, n, float(s) / float(segs), -y / length);
        }
    };
    // top cap, body, bottom cap
    for (int i = 0; i < capRings; ++i) {
        const float a = PI / 2 * (1.0f - float(i) / float(capRings));
        ring(std::sin(a) * r0 * 0.9f, std::cos(a) * r0, std::sin(a));
    }
    for (int i = 0; i <= rings; ++i) {
        const float k = float(i) / float(rings);
        // slight muscle bulge
        const float bulge = 1.0f + 0.12f * std::sin(k * PI) * (k < 0.6f ? 1.0f : 0.6f);
        ring(-k * length, (r0 + (r1 - r0) * k) * bulge, 0);
    }
    for (int i = 1; i <= capRings; ++i) {
        const float a = PI / 2 * float(i) / float(capRings);
        ring(-length - std::sin(a) * r1 * 0.9f, std::cos(a) * r1, -std::sin(a));
    }
    const int total = capRings + rings + 1 + capRings;
    for (int r = 0; r < total - 1; ++r)
        for (int s = 0; s < segs; ++s) {
            const uint32_t i0 = uint32_t(r * (segs + 1) + s), i1 = i0 + 1, i2 = i0 + uint32_t(segs + 1), i3 = i2 + 1;
            if (r > 0) m.tri(i0, i1, i2);              // first ring is the top pole
            if (r < total - 2) m.tri(i1, i3, i2);      // last ring is the bottom pole
        }
    return m;
}

MeshData makeBlob(Vec3 radii, float e, int segs) {
    MeshData m;
    const int rings = segs / 2;
    auto sp = [](float c, float p) { return (c < 0 ? -1.0f : 1.0f) * std::pow(std::abs(c), p); };
    for (int r = 0; r <= rings; ++r) {
        const float th = PI * float(r) / float(rings) - PI / 2;
        for (int s = 0; s <= segs; ++s) {
            const float ph = 2 * PI * float(s) / float(segs);
            const Vec3 p{radii.x * sp(std::cos(th), e) * sp(std::cos(ph), e), radii.y * sp(std::sin(th), e),
                         radii.z * sp(std::cos(th), e) * sp(std::sin(ph), e)};
            m.vertex(p, normalize(Vec3{p.x / (radii.x * radii.x), p.y / (radii.y * radii.y), p.z / (radii.z * radii.z)}),
                     float(s) / float(segs), float(r) / float(rings));
        }
    }
    for (int r = 0; r < rings; ++r)
        for (int s = 0; s < segs; ++s) {
            const uint32_t i0 = uint32_t(r * (segs + 1) + s), i1 = i0 + 1, i2 = i0 + uint32_t(segs + 1), i3 = i2 + 1;
            if (r > 0) m.tri(i0, i2, i1);          // the bottom ring collapses into the pole
            if (r < rings - 1) m.tri(i1, i2, i3);  // so does the top ring
        }
    m.computeNormals();
    return m;
}

MeshData makeBladeProfile(const std::vector<BladeStation>& st) {
    MeshData m;
    // section points: 0 spine +x, 1 bevel +x, 2 edge, 3 bevel -x, 4 spine -x
    auto section = [](const BladeStation& s, Vec3* p) {
        const float bev = s.spineY + (s.edgeY - s.spineY) * 0.6f;
        p[0] = {s.thick, s.spineY, s.z};
        p[1] = {s.thick * 0.85f, bev, s.z};
        p[2] = {0, s.edgeY, s.z};
        p[3] = {-s.thick * 0.85f, bev, s.z};
        p[4] = {-s.thick, s.spineY, s.z};
    };
    auto centre = [](const Vec3* p) { return (p[0] + p[1] + p[2] + p[3] + p[4]) * 0.2f; };
    // one flat-shaded triangle, wound counter-clockwise seen from the side `out` points to
    auto tri = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 out) {
        Vec3 n = cross(b - a, c - a);
        if (dot(n, n) < 1e-14f) return;
        if (dot(n, out) < 0) std::swap(b, c), n = n * -1.0f;
        const uint32_t i0 = m.vertex(a, n, 0, 0), i1 = m.vertex(b, n, 1, 0), i2 = m.vertex(c, n, 1, 1);
        m.tri(i0, i1, i2);
    };
    for (size_t i = 0; i + 1 < st.size(); ++i) {
        Vec3 a[5], b[5];
        section(st[i], a);
        section(st[i + 1], b);
        const Vec3 c = (centre(a) + centre(b)) * 0.5f;
        for (int f = 0; f < 5; ++f) {
            const int j = f, k = (f + 1) % 5;
            const Vec3 mid = (a[j] + a[k] + b[j] + b[k]) * 0.25f;
            Vec3 out = mid - c;
            out.z = 0;
            tri(a[j], a[k], b[k], out);
            tri(a[j], b[k], b[j], out);
        }
    }
    for (int end = 0; end < 2; ++end) {  // caps (the fan collapses at a point)
        Vec3 p[5];
        section(end ? st.back() : st.front(), p);
        const Vec3 c = centre(p), out{0, 0, end ? 1.0f : -1.0f};
        for (int f = 0; f < 5; ++f) tri(c, p[f], p[(f + 1) % 5], out);
    }
    return m;
}

MeshData makeBlade(float length, float width) {
    // diamond cross-section, fuller groove, tapering to a point
    MeshData m;
    const int steps = 10;
    const float thick = width * 0.12f;
    std::vector<uint32_t> prev;
    for (int i = 0; i <= steps; ++i) {
        const float k = float(i) / float(steps);
        const float z = k * length;
        const float w = width * 0.5f * (k < 0.85f ? 1.0f - k * 0.25f : (1.0f - k) / 0.15f * 0.79f);
        const float th = thick * (1.0f - k * 0.6f);
        std::vector<uint32_t> ring = {
            m.vertex({-w, 0, z}, {-1, 0, 0}, 0, k), m.vertex({0, th, z}, {0, 1, 0}, 0.5f, k),
            m.vertex({w, 0, z}, {1, 0, 0}, 1, k), m.vertex({0, -th, z}, {0, -1, 0}, 0.5f, k)};
        if (!prev.empty())
            for (int s = 0; s < 4; ++s) {
                const int n = (s + 1) % 4;
                m.quad(prev[size_t(s)], ring[size_t(s)], ring[size_t(n)], prev[size_t(n)]);
            }
        prev = ring;
    }
    m.computeNormals();
    return m;
}

MeshData makeCylinder(float radius, float height, int segs) {
    MeshData m;
    tube(m, {0, 0, 0}, {0, height, 0}, radius, radius, segs, 0, 1, 1, 0, 0);
    // caps
    for (int cap = 0; cap < 2; ++cap) {
        const float y = cap ? height : 0;
        const Vec3 n{0, cap ? 1.f : -1.f, 0};
        const uint32_t c = m.vertex({0, y, 0}, n, 0.5f, 0.5f);
        for (int s = 0; s < segs; ++s) {
            const float a0 = float(s) / float(segs) * 2 * PI, a1 = float(s + 1) / float(segs) * 2 * PI;
            const uint32_t i0 = m.vertex({std::cos(a0) * radius, y, std::sin(a0) * radius}, n, 0, 0);
            const uint32_t i1 = m.vertex({std::cos(a1) * radius, y, std::sin(a1) * radius}, n, 0, 0);
            if (cap) m.tri(c, i1, i0);
            else m.tri(c, i0, i1);
        }
    }
    return m;
}

namespace {
/** Quad with outward normal n, CCW seen from outside. */
void quad(MeshData& m, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 n) {
    const uint32_t i0 = m.vertex(a, n, 0, 0), i1 = m.vertex(b, n, 1, 0), i2 = m.vertex(c, n, 1, 1), i3 = m.vertex(d, n, 0, 1);
    m.tri(i0, i1, i2);
    m.tri(i0, i2, i3);
}
}  // namespace

MeshData makeBox() {
    MeshData m;
    const Vec3 axes[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const Vec3 centre{0, 0.5f, 0};
    for (int a = 0; a < 3; ++a)
        for (int sgn = -1; sgn <= 1; sgn += 2) {
            const Vec3 n = axes[a] * float(sgn);
            const Vec3 u = axes[(a + 1) % 3], v = cross(n, u);  // (u, v, n) right-handed -> CCW from outside
            const Vec3 c = centre + n * 0.5f;
            quad(m, c - u * 0.5f - v * 0.5f, c + u * 0.5f - v * 0.5f, c + u * 0.5f + v * 0.5f, c - u * 0.5f + v * 0.5f, n);
        }
    return m;
}

MeshData makeObelisk() {
    MeshData m;
    const float b = 0.5f, t = 0.36f, shaft = 0.82f;
    const Vec3 lo[4] = {{-b, 0, -b}, {b, 0, -b}, {b, 0, b}, {-b, 0, b}};
    const Vec3 hi[4] = {{-t, shaft, -t}, {t, shaft, -t}, {t, shaft, t}, {-t, shaft, t}};
    const Vec3 tip{0, 1, 0};
    for (int i = 0; i < 4; ++i) {
        const int j = (i + 1) % 4;
        // faces are wound CCW from outside: walk the footprint clockwise seen from above
        const Vec3 n = normalize(cross(hi[i] - lo[i], lo[j] - lo[i]));
        quad(m, lo[i], hi[i], hi[j], lo[j], n);
        const Vec3 nt = normalize(cross(tip - hi[i], hi[j] - hi[i]));
        const uint32_t a = m.vertex(hi[i], nt, 0, 0), bb = m.vertex(tip, nt, 0.5f, 1), c = m.vertex(hi[j], nt, 1, 0);
        m.tri(a, bb, c);
    }
    quad(m, lo[0], lo[1], lo[2], lo[3], {0, -1, 0});
    return m;
}

// ---------------------------------------------------------------- Undercity pump works

MeshData makeVault(int segs) {
    MeshData m;
    for (int i = 0; i <= segs; ++i) {
        const float a = PI * float(i) / float(segs);
        const Vec3 p{0.5f * std::cos(a), std::sin(a), 0};
        // inward normal of the ellipse x = 0.5 cos a, y = sin a
        const Vec3 n = normalize(Vec3{-std::cos(a) / 0.5f, -std::sin(a), 0});
        const float ao = 0.55f + 0.45f * std::sin(a);  // darker where the vault meets the walls
        m.vertex(p + Vec3{0, 0, -0.5f}, n, float(i) / float(segs), 0, 0, 0, 0, ao);
        m.vertex(p + Vec3{0, 0, 0.5f}, n, float(i) / float(segs), 1, 0, 0, 0, ao);
    }
    for (int i = 0; i < segs; ++i) {
        const uint32_t a = uint32_t(2 * i), b = a + 1, c = a + 2, d = a + 3;
        m.quad(a, b, d, c);  // CCW seen from below (inside)
    }
    return m;
}

namespace {
/** Closed prism from a 2D outline (CCW in x/y) extruded along z in [-0.5, 0.5]. */
void extrude(MeshData& m, const std::vector<Vec2>& ring) {
    const size_t n = ring.size();
    for (int side = 0; side < 2; ++side) {  // caps (fan around the centre)
        const float z = side ? 0.5f : -0.5f;
        const Vec3 nn{0, 0, side ? 1.f : -1.f};
        const uint32_t c = m.vertex({0, 0, z}, nn, 0.5f, 0.5f);
        const auto base = uint32_t(m.vertices.size());
        for (const Vec2& p : ring) m.vertex({p.x, p.y, z}, nn, p.x + 0.5f, p.y + 0.5f);
        for (size_t i = 0; i < n; ++i) {
            const uint32_t a = base + uint32_t(i), b = base + uint32_t((i + 1) % n);
            if (side) m.tri(c, a, b);
            else m.tri(c, b, a);
        }
    }
    for (size_t i = 0; i < n; ++i) {  // flat-shaded sides
        const Vec2 a = ring[i], b = ring[(i + 1) % n];
        const Vec2 e = b - a;
        const Vec3 nn = normalize(Vec3{e.y, -e.x, 0});
        const uint32_t i0 = m.vertex({a.x, a.y, -0.5f}, nn, 0, 0), i1 = m.vertex({b.x, b.y, -0.5f}, nn, 1, 0);
        const uint32_t i2 = m.vertex({b.x, b.y, 0.5f}, nn, 1, 1), i3 = m.vertex({a.x, a.y, 0.5f}, nn, 0, 1);
        m.quad(i0, i1, i2, i3);
    }
}
}  // namespace

MeshData makeGear(int teeth) {
    MeshData m;
    std::vector<Vec2> ring;
    for (int t = 0; t < teeth; ++t)
        for (int k = 0; k < 4; ++k) {  // root, flank up, tip, flank down
            const float a = (float(t) + float(k) * 0.25f) / float(teeth) * 2 * PI;
            const float r = k == 1 || k == 2 ? 0.5f : 0.43f;
            ring.push_back({std::cos(a) * r, std::sin(a) * r});
        }
    extrude(m, ring);
    // raised hub on both faces
    MeshData hub = makeCylinder(0.12f, 1.4f, 12);
    m.append(hub, Mat4::translate({0, 0, -0.7f}) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, PI / 2)));
    return m;
}

MeshData makeValveWheel() {
    MeshData m;
    const int segs = 16, tube = 6;
    const float R = 0.45f, r = 0.05f;
    for (int i = 0; i <= segs; ++i)
        for (int j = 0; j <= tube; ++j) {
            const float a = float(i) / float(segs) * 2 * PI, b = float(j) / float(tube) * 2 * PI;
            const Vec3 ctr{std::cos(a) * R, std::sin(a) * R, 0};
            const Vec3 n{std::cos(a) * std::cos(b), std::sin(a) * std::cos(b), std::sin(b)};
            m.vertex(ctr + n * r, n, float(i) / float(segs), float(j) / float(tube));
        }
    for (int i = 0; i < segs; ++i)
        for (int j = 0; j < tube; ++j) {
            const uint32_t a = uint32_t(i * (tube + 1) + j), b = a + uint32_t(tube + 1);
            m.quad(a, b, b + 1, a + 1);
        }
    MeshData spoke = makeBox();
    for (int k = 0; k < 2; ++k)
        m.append(spoke, Mat4::rotate(Quat::axisAngle({0, 0, 1}, float(k) * PI / 2)) * Mat4::translate({0, -0.45f, 0}) * Mat4::scale({0.05f, 0.9f, 0.05f}));
    MeshData hub = makeCylinder(0.09f, 0.16f, 10);
    m.append(hub, Mat4::translate({0, 0, -0.08f}) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, PI / 2)));
    return m;
}

}  // namespace game
