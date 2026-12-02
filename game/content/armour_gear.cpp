// Modelled equipment detail over the sculpted garments (docs/concept/classes_*.png): boot soles, cuffs, buckled
// straps, toe caps, shin plates and plated insteps. Built with the hard-surface kit on surfaces found by probing the
// layers (armour_kit.hpp), bound fully to one bone each and handed to buildCharacter through Sculptor::modelled.
#include <algorithm>
#include <cmath>

#include "game/content/armour_kit.hpp"

namespace game::sculpt {

using namespace kit;

namespace {

constexpr float BOOT_SHAFT_OVER = 0.008f;

/** Bone-local point / direction of the bind pose -> world (bind pose). */
Vec3 W(const Sculptor& S, int bone, Vec3 l) { return S.B[size_t(bone)].transformPoint(l); }
Vec3 Wd(const Sculptor& S, int bone, Vec3 d) { return normalize(S.B[size_t(bone)].transformDir(d)); }

/** A buckled strap round a ring of hits; points where `push(angle index)` > 0 stand further out (over a plate). */
void ringStrap(const std::vector<Hit>& ring, float width, float out, Vec3 axis, Vec3 outward, const std::vector<float>& push, hs::Soup& strap,
               hs::Soup& trim) {
    std::vector<Vec3> path;
    for (size_t i = 0; i < ring.size(); ++i) path.push_back(ring[i].p + ring[i].n * (out + (push.empty() ? 0.0f : push[i])));
    strap.append(hs::sweep(hs::roundRect(0.0035f, width, 0.001f), path, true, axis));
    size_t b = 0;
    for (size_t i = 0; i < ring.size(); ++i)
        if (dot(ring[i].n, outward) > dot(ring[b].n, outward)) b = i;
    if (length(ring[b].n) > 0.5f) {
        const Vec3 along = normalize(path[(b + 1) % path.size()] - path[(b + path.size() - 1) % path.size()]);
        trim.append(buckle(path[b], ring[b].n, along, width + 0.008f, width + 0.004f));
    }
}

/** Flat slab (foot-local) between heights y0 > y1 under a star-shaped outline in (x, z) around `mid`: caps fanned
 * from the middle, so the straight flanks of a last never give slivers. Outward facing. */
hs::Soup slab(const std::vector<Vec2>& outline, Vec2 mid, float y0, float y1) {
    hs::Soup s;
    auto tri = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 want) {
        if (dot(cross(b - a, c - a), want) < 0) std::swap(b, c);
        s.tri(s.add(a), s.add(b), s.add(c));
    };
    const size_t n = outline.size();
    const Vec3 t{mid.x, y0, mid.y}, b{mid.x, y1, mid.y};
    for (size_t k = 0; k < n; ++k) {
        const Vec2 q0 = outline[k], q1 = outline[(k + 1) % n];
        const Vec3 a0{q0.x, y0, q0.y}, a1{q1.x, y0, q1.y}, b0{q0.x, y1, q0.y}, b1{q1.x, y1, q1.y};
        tri(t, a0, a1, {0, 1, 0});
        tri(b, b1, b0, {0, -1, 0});
        const Vec3 out{(q0.x + q1.x) * 0.5f - mid.x, 0, (q0.y + q1.y) * 0.5f - mid.y};
        s.quadFacing(a0, b0, b1, a1, out);
    }
    return s;
}

}  // namespace

void bootDetail(Sculptor& S, const bool covered[2], int slot, int strapSlot, int trimSlot, int plateSlot, const BootDetail& d) {
    const HumanoidRig& r = S.r;
    const Probe pr(S);
    for (int s = 0; s < 2; ++s) {
        if (!covered[s]) continue;
        const int sh = r.shin[size_t(s)], ft = r.foot[size_t(s)];
        const Vec3 outward{S.P(sh, {0, 0, 0}).x >= 0 ? 1.0f : -1.0f, 0, 0};
        hs::Soup sole, leather, strap, trim, plate, footTrim, footPlate;

        {
            const Mat4 inv = S.B[size_t(ft)].inverse();
            const Vec3 c = W(S, ft, {0, -0.064f, 0.045f});
            std::vector<Vec2> outline;
            constexpr int N = 36;
            for (int k = 0; k < N; ++k) {
                const float a = 2 * PI * float(k) / float(N);
                const Vec3 dl{std::sin(a), 0, std::cos(a)};
                const Vec3 dw = Wd(S, ft, dl);
                const float rr = std::hypot(0.17f * dl.z, 0.1f * dl.x);
                float best = -1;
                for (float dy : {0.006f, 0.0f, -0.008f, -0.016f}) {
                    Hit h;
                    const Vec3 from = c + dw * rr + Wd(S, ft, {0, 1, 0}) * dy;
                    if (!pr.hit(from, dw * -1.0f, rr, h)) continue;
                    const Vec3 l = inv.transformPoint(h.p);
                    best = std::max(best, dl.x * l.x + dl.z * (l.z - 0.045f));
                }
                if (best < 0) {
                    outline.push_back({1e9f, 0});
                    continue;
                }
                const float m = 0.002f + 0.002f * std::abs(dl.x);
                outline.push_back({dl.x * (best + m), 0.045f + dl.z * (best + m)});
            }
            const std::vector<Vec2> raw = outline;
            auto valid = [&](int k) { return raw[size_t((k % N + N) % N)].x < 1e8f; };
            for (int k = 0; k < N; ++k) {
                if (valid(k)) continue;
                int a = k - 1, b = k + 1;
                while (!valid(a) && a > k - N) --a;
                while (!valid(b) && b < k + N) ++b;
                if (!valid(a)) continue;
                const float t = float(k - a) / float(b - a);
                outline[size_t(k)] = raw[size_t((a % N + N) % N)] * (1 - t) + raw[size_t(b % N)] * t;
            }
            if (outline[0].x > 1e8f) continue;
            const float floorLocalY = -S.B[size_t(ft)](1, 3);
            const float soleBottom = std::max(-0.086f, floorLocalY);
            const float soleTop = std::max(soleBottom + 0.016f, -0.064f);
            hs::Soup local = slab(outline, {0, 0.045f}, soleTop, soleBottom);
            std::vector<Vec2> welt = outline;
            for (Vec2& q : welt) {
                const Vec2 e = q - Vec2{0, 0.045f};
                q = q + e * (0.0025f / std::max(1e-4f, std::sqrt(e.x * e.x + e.y * e.y)));
            }
            local.append(slab(welt, {0, 0.045f}, soleTop + 0.0045f, soleTop - 0.0005f));
            sole.append(local, S.B[size_t(ft)]);
        }

        if (d.toeCap && !emitArmourAsset(S, "boot_toecap", ft, s, {plateSlot, trimSlot, trimSlot}, 1.0f)) {
            const Vec3 c = W(S, ft, {0, -0.046f, 0.095f}), fw = Wd(S, ft, {0, 0, 1}), up = Wd(S, ft, {0, 1, 0}), side = Wd(S, ft, {1, 0, 0});
            auto dir = [&](float u, float v) {
                const float th = 0.08f + 1.32f * v, ph = PI * u;
                return fw * std::cos(th) + (side * std::cos(ph) + up * std::sin(ph)) * std::sin(th);
            };
            ProbeGrid g(pr, 16, 8, [&](float u, float v) { return c + dir(u, v) * 0.11f; }, [&](float u, float v) { return dir(u, v) * -1.0f; }, 0.11f);
            g.smooth(6);
            g.clearOf(pr, 0.0015f);
            auto f = [&](float u, float v, Vec3& p, Vec3& n) { g.at(u, v, 0.0015f, p, n); };
            footPlate.append(hs::plate(f, 16, 8, 0.0035f, 0.0028f, 4));
            for (int k = 1; k < 6; ++k) {
                Vec3 p, n;
                f(float(k) / 6.0f, 0.82f, p, n);
                footTrim.append(hs::rivet(p + n * 0.0035f, n, 0.0032f));
            }
        }

        if (d.sabaton && !emitArmourAsset(S, "sabaton_heavy", ft, s, {plateSlot, trimSlot, trimSlot}, 1.0f)) {
            const Vec3 up = Wd(S, ft, {0, 1, 0});
            for (int i = 0; i < 3; ++i) {
                const float z0 = -0.005f + 0.036f * float(i), z1 = z0 + 0.046f, out = 0.002f + 0.0035f * float(i);
                ProbeGrid g(pr, 8, 2, [&](float u, float v) {
                        const float a = (u - 0.5f) * 2.6f;
                        return W(S, ft, {0, -0.045f, z0 + (z1 - z0) * v}) + (up * std::cos(a) + Wd(S, ft, {1, 0, 0}) * std::sin(a)) * 0.11f;
                    },
                    [&](float u, float) {
                        const float a = (u - 0.5f) * 2.6f;
                        return (up * std::cos(a) + Wd(S, ft, {1, 0, 0}) * std::sin(a)) * -1.0f;
                    },
                    0.11f);
                g.smooth(3);
                g.clearOf(pr, 0.001f);
                auto f = [&](float u, float v, Vec3& p, Vec3& n) { g.at(u, v, out + 0.003f * std::sin(PI * v), p, n); };
                footPlate.append(hs::plate(f, 8, 2, 0.0035f, 0.0022f, 4));
                for (float u : {0.12f, 0.88f}) {
                    Vec3 p, n;
                    f(u, 0.5f, p, n);
                    footTrim.append(hs::rivet(p + n * 0.0035f, n, 0.0035f));
                }
            }
        }

        // ---- shin plate on the boot shaft: keeled, rolled rims, strapped on
        const Vec3 axis = Wd(S, sh, {0, -1, 0}), front = Wd(S, sh, {0, 0, 1});
        LoftStyle shaftStyle;
        shaftStyle.drop = shaftStyle.rise = 0.3f, shaftStyle.smooth = 4;
        const Loft& shaft = S.limbLoft(bit(R_SHIN), s, sh, -0.02f, -0.33f, BOOT_SHAFT_OVER, shaftStyle);
        const MaterialRoles shaftRoles{plateSlot, trimSlot, strapSlot};
        const bool shinModelled = d.shinPlate && !S.mechLeg[s] && emitWrappedArmourAsset(S, "shin_plate", sh, s, shaftRoles, shaft);
        const bool strapsModelled = d.straps > 0 && !S.mechLeg[s] && emitWrappedArmourAsset(S, "boot_straps", sh, s, shaftRoles, shaft);
        constexpr int RING = 22;
        constexpr float SHIN_HALF = 1.05f;  // angular half width of the shin plate (radians)
        std::vector<float> push(RING, 0.0f);
        if (d.shinPlate) {
            const float y0 = d.top - 0.012f, y1 = -0.33f;
            auto dirAt = [&](float u) {
                const float a = (u - 0.5f) * 2 * SHIN_HALF;
                const Vec3 x = cross(axis, front);
                return front * std::cos(a) + x * std::sin(a);
            };
            ProbeGrid g(pr, 9, 6, [&](float u, float v) { return W(S, sh, {0, y0 + (y1 - y0) * v, 0}) + dirAt(u) * 0.12f; },
                        [&](float u, float) { return dirAt(u) * -1.0f; }, 0.12f);
            g.smooth(3);
            g.clearOf(pr, 0.001f);
            auto f = [&](float u, float v, Vec3& p, Vec3& n) {
                const float keel = std::max(0.0f, 1.0f - std::abs(u - 0.5f) * 4.0f);
                g.at(u, v, 0.002f + 0.006f * keel * keel, p, n);
            };
            if (!shinModelled) plate.append(hs::plate(f, 9, 6, 0.004f, 0.003f));
            for (float u : {0.14f, 0.86f})
                for (float v : {0.1f, 0.9f}) {
                    if (shinModelled) break;
                    Vec3 p, n;
                    f(u, v, p, n);
                    trim.append(hs::rivet(p + n * 0.004f, n, 0.0038f));
                }
            for (int i = 0; i < RING; ++i) {  // straps ride over the plate
                const float a = -PI + 2 * PI * float(i) / float(RING);
                push[size_t(i)] = std::abs(a) < SHIN_HALF + 0.15f ? 0.0105f : std::abs(a) < SHIN_HALF + 0.45f ? 0.005f : 0.0f;
            }
        }

        // ---- turned cuff at the top of the shaft
        if (d.cuff) {
            const float y0 = d.top + 0.006f, y1 = d.top - 0.04f;
            auto dirAt = [&](float u) {
                const float a = -PI + 2 * PI * u;
                return front * std::cos(a) + cross(axis, front) * std::sin(a);
            };
            const ProbeGrid g(pr, 20, 2, [&](float u, float v) { return W(S, sh, {0, y0 + (y1 - y0) * v, 0}) + dirAt(u) * 0.12f; },
                              [&](float u, float) { return dirAt(u) * -1.0f; }, 0.12f);
            auto f = [&](float u, float v, Vec3& p, Vec3& n) { g.at(u, v, 0.0025f + 0.005f * v, p, n); };
            leather.append(hs::trimmedPlate(f, [](float, float) { return 1.0f; }, 20, 2, 0.004f, true).soup);
            std::vector<Vec3> roll;
            for (int k = 0; k < 20; ++k) {
                Vec3 p, n;
                f(float(k) / 20.0f, 0.0f, p, n);
                roll.push_back(p + n * 0.002f);
            }
            leather.append(hs::sweep(hs::circle(0.0045f, 6), roll, true, axis));
        }

        // ---- buckled straps up the shaft and one round the ankle
        std::vector<float> ys;
        for (int i = 0; i < d.straps; ++i) ys.push_back(d.top - (d.cuff ? 0.07f : 0.035f) - 0.065f * float(i));
        if (d.ankleStrap) ys.push_back(-0.33f);
        for (float y : ys) {
            if (y < -0.36f) continue;
            if (strapsModelled && !(d.ankleStrap && y == -0.33f)) continue;
            const std::vector<Hit> ring = pr.ring(W(S, sh, {0, y, 0}), axis, front, RING, 0.12f);
            ringStrap(ring, 0.014f, 0.0028f, axis, outward, push, strap, trim);
        }
        emit(S, ft, slot, std::move(sole));
        emit(S, ft, trimSlot, std::move(footTrim));
        emit(S, ft, plateSlot, std::move(footPlate));
        emit(S, sh, slot, std::move(leather));
        emit(S, sh, strapSlot, std::move(strap));
        emit(S, sh, trimSlot, std::move(trim));
        emit(S, sh, plateSlot, std::move(plate));
    }
}

}  // namespace game::sculpt
