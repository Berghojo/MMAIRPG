#pragma once
// Internal helpers of the modelled equipment (armour_light.cpp, armour_gear.cpp): frames on a surface, buckles, and
// a probe that finds the current outer surface of the sculpted layers, so straps, soles, caps and flaps conform to
// whatever garment is already there (they are modelled, not meshed: the SDF never sees them).
#include <algorithm>
#include <cmath>
#include <vector>

#include "game/content/sculpt.hpp"

namespace game::sculpt::kit {

using mm::Mat4;
using mm::PI;
using mm::Vec2;
using mm::Vec3;
namespace hs = mm::hs;

inline void emit(Sculptor& S, int bone, int slot, hs::Soup s) {
    if (!s.idx.empty()) S.modelled.push_back({bone, slot, std::move(s)});
}
/** The same, given in bone-local coordinates (`local` relative to the bone's bind matrix). */
inline void emitLocal(Sculptor& S, int bone, int slot, const hs::Soup& local) {
    hs::Soup s;
    s.append(local, S.B[size_t(bone)]);
    emit(S, bone, slot, std::move(s));
}

/** Frame with +Z along the surface normal `n` and +Y as close to `up` as possible (extrusions lie on a surface). */
inline Mat4 frameZ(Vec3 at, Vec3 n, Vec3 up) {
    const Vec3 z = normalize(n);
    Vec3 y = up - z * dot(up, z);
    if (length(y) < 1e-4f) y = std::abs(z.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    y = normalize(y - z * dot(y, z));
    const Vec3 x = cross(y, z);
    Mat4 m;
    m(0, 0) = x.x, m(1, 0) = x.y, m(2, 0) = x.z;
    m(0, 1) = y.x, m(1, 1) = y.y, m(2, 1) = y.z;
    m(0, 2) = z.x, m(1, 2) = z.y, m(2, 2) = z.z;
    m(0, 3) = at.x, m(1, 3) = at.y, m(2, 3) = at.z;
    return m;
}

/** Flat brass buckle (frame, tongue bar) lying on a surface at `p` (normal n), the strap running along `along`. */
inline hs::Soup buckle(Vec3 p, Vec3 n, Vec3 along, float w, float h) {
    hs::Soup s;
    const Mat4 at = frameZ(p + n * 0.003f, n, along);
    s.append(hs::extrude(hs::roundRect(w, h, 0.004f), {hs::roundRect(w - 0.012f, h - 0.012f, 0.002f)}, {0.0028f}, 0.0012f), at);
    s.append(hs::box({0, 0, 0.002f}, {w * 0.5f - 0.004f, 0.0018f, 0.0018f}, 0.0006f), at);  // tongue bar
    return s;
}

/** A surface hit: point on the outer surface and its outward normal. */
struct Hit {
    Vec3 p, n;
};

/**
 * The union of all layers so far as a field: rays march onto its surface (3 mm steps, then bisection to ~0.05 mm).
 * Constructing it finishes the layers (bounds); layers added later are not seen.
 */
class Probe {
public:
    explicit Probe(Sculptor& S) : S_(S) {
        for (Layer& L : S_.layers) L.finish();
    }
    float field(Vec3 q) const {
        float d = 1e9f;
        for (const Layer& L : S_.layers) {
            if (q.x < L.lo.x || q.x > L.hi.x || q.y < L.lo.y || q.y > L.hi.y || q.z < L.lo.z || q.z > L.hi.z) continue;
            d = std::min(d, L.eval(q, 0));
        }
        return d;
    }
    Vec3 normal(Vec3 p, Vec3 fallback) const {
        const float e = 0.0015f;
        const Vec3 g{field(p + Vec3{e, 0, 0}) - field(p - Vec3{e, 0, 0}), field(p + Vec3{0, e, 0}) - field(p - Vec3{0, e, 0}),
                     field(p + Vec3{0, 0, e}) - field(p - Vec3{0, 0, e})};
        // outside the layer boxes the field is a constant 1e9: no gradient
        if (!(dot(g, g) > 1e-12f) || dot(g, g) > 1e6f) return normalize(fallback);
        return normalize(g);
    }
    /** First crossing from outside into material marching from `from` along `dir` (at most `len`); false (and `from`)
     * if none. */
    bool hit(Vec3 from, Vec3 dir, float len, Hit& out) const {
        dir = normalize(dir);
        float prev = 0;
        bool left = field(from) >= 0;  // a ray starting inside something else (the other leg) first has to leave it
        for (float d = 0.003f; d <= len; d += 0.003f) {
            if (field(from + dir * d) >= 0) {
                prev = d, left = true;
                continue;
            }
            if (!left) continue;
            float a = prev, b = d;
            for (int i = 0; i < 7; ++i) {
                const float m = 0.5f * (a + b);
                (field(from + dir * m) < 0 ? b : a) = m;
            }
            out.p = from + dir * a;
            out.n = normal(out.p, dir * -1.0f);
            return true;
        }
        out = {from, dir * -1.0f};
        return false;
    }
    /** Closed ring of `n` hits around an axis through `c`: rays from `rmax` out towards the axis, angle 0 = `front`,
     * +90 degrees = axis x front. */
    std::vector<Hit> ring(Vec3 c, Vec3 axis, Vec3 front, int n, float rmax = 0.2f, float a0 = -PI, float a1 = PI) const {
        axis = normalize(axis);
        const Vec3 f = normalize(front - axis * dot(front, axis)), x = cross(axis, f);
        const bool closed = a1 - a0 >= 2 * PI - 1e-3f;
        std::vector<Hit> out;
        for (int k = 0; k < (closed ? n : n + 1); ++k) {
            const float a = a0 + (a1 - a0) * float(k) / float(n);
            const Vec3 d = f * std::cos(a) + x * std::sin(a);
            Hit h;
            hit(c + d * rmax, d * -1.0f, rmax, h);
            out.push_back(h);
        }
        return out;
    }

private:
    Sculptor& S_;
};

/** Points of a ring pushed out along their normals. */
inline std::vector<Vec3> lifted(const std::vector<Hit>& ring, float out) {
    std::vector<Vec3> p;
    for (const Hit& h : ring) p.push_back(h.p + h.n * out);
    return p;
}

/**
 * A grid of probe hits over (u, v) in [0, 1]^2 (rays from `origin(u, v)` along `dir(u, v)`), bilinearly
 * interpolated: a parametric surface for hs::plate / hs::trimmedPlate that lies on the current layers.
 */
struct ProbeGrid {
    int nu = 0, nv = 0;
    std::vector<Hit> h;  // (nu + 1) * (nv + 1)
    template <class O, class D>
    ProbeGrid(const Probe& pr, int nu_, int nv_, O origin, D dir, float len) : nu(nu_), nv(nv_) {
        for (int j = 0; j <= nv; ++j)
            for (int i = 0; i <= nu; ++i) {
                const float u = float(i) / float(nu), v = float(j) / float(nv);
                Hit x;
                pr.hit(origin(u, v), dir(u, v), len, x);
                h.push_back(x);
            }
    }
    /** Laplacian smoothing of the hits (points and normals; border points along the border only): irons the creases
     * and corners of the sculpted layers out of a plate that should read as one pressed shell. */
    void smooth(int iterations, float w = 0.5f) {
        for (int it = 0; it < iterations; ++it) {
            std::vector<Hit> o = h;
            for (int j = 0; j <= nv; ++j)
                for (int i = 0; i <= nu; ++i) {
                    Vec3 p{}, n{};
                    int c = 0;
                    const bool bu = i == 0 || i == nu, bv = j == 0 || j == nv;
                    if (bu && bv) continue;  // corners stay
                    auto add = [&](int ii, int jj) {
                        p = p + h[size_t(jj * (nu + 1) + ii)].p, n = n + h[size_t(jj * (nu + 1) + ii)].n, ++c;
                    };
                    if (!bv) add(i, j - 1), add(i, j + 1);
                    if (!bu) add(i - 1, j), add(i + 1, j);
                    Hit& x = o[size_t(j * (nu + 1) + i)];
                    x.p = x.p * (1 - w) + p * (w / float(c));
                    x.n = normalize(x.n * (1 - w) + n * (w / float(c)));
                }
            h = std::move(o);
        }
    }
    /** Pushes every hit out along its normal until it is at least `margin` clear of the layers (after smoothing). */
    void clearOf(const Probe& pr, float margin) {
        for (Hit& x : h)
            for (int k = 0; k < 24 && pr.field(x.p) < margin; ++k) x.p = x.p + x.n * 0.001f;
    }
    /** Surface point pushed out by `out` (plus `bulge(u, v)`), normal interpolated. */
    void at(float u, float v, float out, Vec3& p, Vec3& n) const {
        const float fu = std::clamp(u, 0.0f, 1.0f) * float(nu), fv = std::clamp(v, 0.0f, 1.0f) * float(nv);
        const int i = std::min(int(fu), nu - 1), j = std::min(int(fv), nv - 1);
        const float a = fu - float(i), b = fv - float(j);
        auto H = [&](int ii, int jj) -> const Hit& { return h[size_t(jj * (nu + 1) + ii)]; };
        const Vec3 p0 = H(i, j).p * (1 - a) + H(i + 1, j).p * a, p1 = H(i, j + 1).p * (1 - a) + H(i + 1, j + 1).p * a;
        const Vec3 n0 = H(i, j).n * (1 - a) + H(i + 1, j).n * a, n1 = H(i, j + 1).n * (1 - a) + H(i + 1, j + 1).n * a;
        n = normalize(n0 * (1 - b) + n1 * b);
        p = p0 * (1 - b) + p1 * b + n * out;
    }
};

}  // namespace game::sculpt::kit
