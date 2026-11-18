// Modelled armour detail over the hips, thighs and chest (docs/concept/classes_*.png): lamed tassets hanging from
// the belt, buckled thigh straps with pouches, the Klinge's leather cuirass (pectoral plates, belly lames, a sternum
// gauge) and the flap pockets of the Schuetze's duster. Like armour_gear.cpp the pieces are hard-surface soups laid
// onto the current layers by probing them (armour_kit.hpp), each bound fully to one bone.
#include <algorithm>
#include <cmath>

#include "game/content/armour_kit.hpp"

namespace game::sculpt {

using namespace kit;

namespace {

Vec3 Wd(const Sculptor& S, int bone, Vec3 d) { return normalize(S.B[size_t(bone)].transformDir(d)); }

/** Frame of a limb in the bind pose: `axis` down the bone, `front` and `out` (away from the body's midline). */
struct LimbFrame {
    Vec3 o, axis, front, out;
    LimbFrame(const Sculptor& S, int bone)
        : o(S.P(bone, {0, 0, 0})), axis(Wd(S, bone, {0, -1, 0})), front(across(Wd(S, bone, {0, 0, 1}), axis)), out(away(normalize(cross(axis, front)), o)) {}
    static Vec3 across(Vec3 f, Vec3 axis) { return normalize(f - axis * dot(f, axis)); }
    static Vec3 away(Vec3 x, Vec3 o) { return x.x * o.x < 0 ? x * -1.0f : x; }
    /** Direction round the limb: angle 0 = front, > 0 towards the outside. */
    Vec3 dir(float a) const { return front * std::cos(a) + out * std::sin(a); }
};

/** Points of one parameter column of a surface, lifted by `lift`. */
template <class F>
std::vector<Vec3> column(F f, float u, float v0, float v1, int n, float lift) {
    std::vector<Vec3> path;
    for (int k = 0; k <= n; ++k) {
        Vec3 p, nn;
        f(u, v0 + (v1 - v0) * float(k) / float(n), p, nn);
        path.push_back(p + nn * lift);
    }
    return path;
}

/** Shingled lames over a probe grid (w in [w0, 1] of the grid's v): lame i lies `step` further out than the one
 * above and overlaps its lower edge (they ride up over each other when the leg lifts). */
struct Lames {
    int n;
    float w0, overlap = 0.3f;
    float span() const { return (1.0f - w0) / (float(n) - float(n - 1) * overlap); }
    float top(int i) const { return w0 + float(i) * span() * (1 - overlap); }
    float bottom(int i) const { return top(i) + span(); }
};

}  // namespace

void tassets(Sculptor& S, const TassetSpec& t) {
    const HumanoidRig& r = S.r;
    const Probe pr(S);
    for (int s = 0; s < 2; ++s) {
        const int th = r.thigh[size_t(s)];
        const LimbFrame L(S, th);
        // distance down the thigh axis to the top of the tassets (pelvis-local height t.top) and a little above
        const float yTop = S.P(r.pelvis, {0, t.top, 0}).y;
        const float dTop = (L.o.y - yTop) / std::max(0.3f, -L.axis.y), above = 0.05f;
        const float d0 = dTop - above, d1 = dTop + t.len;
        auto ang = [&](float u) { return t.a0 + (t.a1 - t.a0) * u; };
        ProbeGrid g(pr, 12, 12, [&](float u, float w) { return L.o + L.axis * (d0 + (d1 - d0) * w) + L.dir(ang(u)) * 0.26f; },
                    [&](float u, float) { return L.dir(ang(u)) * -1.0f; }, 0.26f);
        g.smooth(6);
        g.clearOf(pr, 0.0015f);
        const Lames lm{t.lames, above / (d1 - d0)};
        hs::Soup first, plate, trim, strap;
        for (int i = 0; i < t.lames; ++i) {
            const float w0 = lm.top(i), w1 = lm.bottom(i), out = t.stand + t.step * float(i);
            const float flare = t.flare * float(i + 1) / float(t.lames);  // the lower lames stand off the thigh
            auto f = [&, w0, w1, out, flare](float u, float v, Vec3& p, Vec3& n) {
                g.at(u, w0 + (w1 - w0) * v, out + flare * v + t.bow * std::sin(PI * u), p, n);
            };
            const bool leather = i == 0 && t.firstSlot != t.slot;
            (leather ? first : plate).append(hs::plate(f, 10, 3, leather ? 0.0045f : 0.0032f, leather ? 0.0f : 0.0021f, i + 1 == t.lames ? 5u : 1u));
            const float thick = leather ? 0.0045f : 0.0032f;
            for (float u : {0.1f, 0.5f, 0.9f}) {
                Vec3 p, n;
                f(u, leather ? 0.75f : 0.3f, p, n);
                trim.append(hs::rivet(p + n * thick, n, 0.0036f));
            }
            if (t.edgeTrim) {  // forged brass bar along the visible (upper) edge, and under the last lame
                for (int e = 0; e < (i + 1 == t.lames ? 2 : 1); ++e) {
                    const float v = float(e);
                    std::vector<Vec3> edge;
                    for (int k = 0; k <= 10; ++k) {
                        Vec3 p, n;
                        f(float(k) / 10.0f, v, p, n);
                        edge.push_back(p + n * (thick + 0.0015f));
                    }
                    Vec3 p, n;
                    f(0.5f, v, p, n);
                    trim.append(hs::sweep(hs::roundRect(0.0045f, 0.009f, 0.001f), edge, false, cross(normalize(edge.back() - edge.front()), n)));
                }
            }
        }
        // two hanger straps from the belt down over the first lame, buckled just under the belt
        for (float u : {0.28f, 0.72f}) {
            if (!t.hangers) break;
            auto f = [&](float uu, float w, Vec3& p, Vec3& n) { g.at(uu, w, 0, p, n); };
            const float lift = t.stand + (t.firstSlot != t.slot ? 0.0045f : 0.0032f) + 0.0025f;
            const std::vector<Vec3> path = column(f, u, 0.0f, lm.top(0) + lm.span() * 0.8f, 8, lift);
            Vec3 p, n;
            f(u, lm.top(0) * 0.5f, p, n);
            const Vec3 across = normalize(cross(L.axis, n));
            strap.append(hs::sweep(hs::roundRect(0.0035f, 0.015f, 0.001f), path, false, across));
            trim.append(buckle(p + n * (lift + 0.001f), n, L.axis, 0.022f, 0.02f));
        }
        emit(S, th, t.firstSlot, std::move(first));
        emit(S, th, t.slot, std::move(plate));
        emit(S, th, t.trimSlot, std::move(trim));
        emit(S, th, t.strapSlot, std::move(strap));
    }
}

void thighRig(Sculptor& S, int strapSlot, int trimSlot, int pouchSlot, float over, unsigned pouchSides) {
    const HumanoidRig& r = S.r;
    for (int s = 0; s < 2; ++s) {
        if (S.mechLeg[s]) continue;
        const int th = r.thigh[size_t(s)];
        const LimbFrame L(S, th);
        LoftStyle st;
        st.drop = st.rise = 0.3f, st.smooth = 4;
        const Loft& kl = S.limbLoft(bit(R_THIGH), s, th, -0.16f, -0.38f, over, st);
        // the loft's angle runs from its +Z towards +X: outward is +a on the side where +X points away from the body
        const float aOut = dot(kl.ax, L.out) >= 0 ? 1.0f : -1.0f;
        hs::Soup strap, trim, pouch;
        for (float tt : {0.235f, 0.315f}) {
            std::vector<Vec3> ring;
            for (int k = 0; k < 20; ++k) ring.push_back(kl.point(tt, -PI + 2 * PI * float(k) / 20.0f, 0.0028f));
            strap.append(hs::sweep(hs::roundRect(0.0035f, 0.016f, 0.001f), ring, true, kl.ay));
            const float a = aOut * 0.45f;
            const Vec3 p = kl.point(tt, a, 0.005f), n = normalize(kl.point(tt, a, 0.015f) - p);
            const Vec3 along = normalize(kl.point(tt, a + 0.05f, 0.005f) - kl.point(tt, a - 0.05f, 0.005f));
            trim.append(buckle(p, n, along, 0.024f, 0.022f));
        }
        if (pouchSides & (1u << s)) {  // a pouch on the outside of the thigh, strapped on between the two straps
            const float a = aOut * 1.3f, tt = 0.275f;
            const Vec3 p = kl.point(tt, a, 0.0f), n = normalize(kl.point(tt, a, 0.01f) - p);
            const float hd = 0.017f;
            const Mat4 at = frameZ(p + n * (hd + 0.006f), n, kl.ay * -1.0f);
            pouch.append(hs::box({0, -0.004f, 0}, {0.036f, 0.044f, hd}, 0.006f), at);
            pouch.append(hs::box({0, 0.014f, hd + 0.0012f}, {0.0385f, 0.03f, 0.0024f}, 0.0016f), at);  // flap over the front
            pouch.append(hs::box({0, 0.0415f, 0}, {0.0385f, 0.0028f, hd + 0.0012f}, 0.0014f), at);     // ... and the top
            trim.append(hs::rivet(at.transformPoint({0, -0.012f, hd + 0.0036f}), n, 0.0045f, 8));      // brass stud
            for (float x : {-0.026f, 0.026f}) trim.append(hs::rivet(at.transformPoint({x, 0.036f, hd + 0.0036f}), n, 0.0025f));
        }
        emit(S, th, strapSlot, std::move(strap));
        emit(S, th, trimSlot, std::move(trim));
        emit(S, th, pouchSlot, std::move(pouch));
    }
}

void leatherCuirass(Sculptor& S, int slot, int trimSlot, int glowSlot) {
    const HumanoidRig& r = S.r;
    const Probe pr(S);
    const Vec3 c0 = S.P(r.chest, {0, 0, 0});
    const float hip = S.P(r.pelvis, {0, 0, 0}).y;
    // rays towards a vertical axis through the chest: angle 0 = front, > 0 = +x
    auto radial = [&](float a) { return Vec3{std::sin(a), 0, std::cos(a)}; };
    auto grid = [&](float a0, float a1, float y0, float y1, int nu, int nv) {
        return ProbeGrid(pr, nu, nv, [&](float u, float v) { return Vec3{c0.x, y0 + (y1 - y0) * v, c0.z} + radial(a0 + (a1 - a0) * u) * 0.4f; },
                         [&](float u, float) { return radial(a0 + (a1 - a0) * u) * -1.0f; }, 0.4f);
    };
    hs::Soup chest, belly, trim, glow;
    // pectoral plates: from beside the sternum round to the armpit, top under the collar
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? 1.0f : -1.0f;
        ProbeGrid g = grid(sx * 0.07f, sx * 0.8f, c0.y + 0.15f, c0.y - 0.02f, 10, 8);  // short of the arm
        g.smooth(5);
        g.clearOf(pr, 0.0015f);
        auto f = [&](float u, float v, Vec3& p, Vec3& n) {
            // the outer top corner is cut back along the line to the armpit
            const float vv = v * (1.0f - 0.45f * u * u) + 0.45f * u * u;
            g.at(u, vv, 0.0015f + 0.003f * std::sin(PI * u) * std::sin(PI * vv), p, n);
        };
        chest.append(hs::plate(f, 10, 8, 0.004f, 0.002f, 15));
        for (const auto& [p, n] : hs::plateBorder(f, 2, 5, 0.004f, 0.012f)) trim.append(hs::rivet(p, n, 0.0032f));
        for (const auto& [p, n] : hs::plateBorder(f, 3, 4, 0.004f, 0.012f)) trim.append(hs::rivet(p, n, 0.0032f));
    }
    // belly lames down to the belt, each lapping over the one above
    {
        const float yTop = c0.y - 0.035f, yBot = hip + 0.03f;
        ProbeGrid g = grid(-0.95f, 0.95f, yTop, yBot, 14, 9);
        g.smooth(5);
        g.clearOf(pr, 0.0015f);
        const Lames lm{3, 0.0f, 0.22f};
        for (int i = 0; i < 3; ++i) {
            const float w0 = lm.top(i), w1 = lm.bottom(i), out = 0.0015f + 0.003f * float(i);
            auto f = [&, w0, w1, out](float u, float v, Vec3& p, Vec3& n) { g.at(u, w0 + (w1 - w0) * v, out + 0.002f * std::sin(PI * u), p, n); };
            belly.append(hs::plate(f, 14, 3, 0.0035f, 0.0018f, 1));
            for (float u : {0.06f, 0.94f}) {
                Vec3 p, n;
                f(u, 0.45f, p, n);
                trim.append(hs::rivet(p + n * 0.0035f, n, 0.0034f));
            }
        }
    }
    // a pressure gauge on the sternum between the plates
    {
        Hit h;
        const Vec3 from{c0.x, c0.y + 0.1f, c0.z + 0.4f};
        if (pr.hit(from, {0, 0, -1}, 0.4f, h)) {
            const Mat4 at = frameZ(h.p + h.n * 0.002f, h.n, {0, 1, 0});
            trim.append(hs::extrude(hs::circle(0.021f, 18), {hs::circle(0.0165f, 18)}, {0.004f}, 0.0012f), at * Mat4::translate({0, 0, 0.004f}));
            trim.append(hs::extrude(hs::circle(0.0175f, 18), 0.0015f), at * Mat4::translate({0, 0, 0.0015f}));  // back plate
            glow.append(hs::extrude(hs::circle(0.0165f, 18), 0.0008f), at * Mat4::translate({0, 0, 0.0036f}));
            trim.append(hs::box({0.004f, 0.006f, 0.0048f}, {0.0012f, 0.011f, 0.0006f}), at * Mat4::rotate(mm::Quat::axisAngle({0, 0, 1}, -0.6f)));  // needle
            trim.append(hs::rivet(at.transformPoint({0, 0, 0.0052f}), h.n, 0.0022f));
            trim.append(hs::box({0, 0.025f, 0.004f}, {0.004f, 0.006f, 0.004f}, 0.001f), at);  // stem
        }
    }
    emit(S, r.chest, slot, std::move(chest));
    emit(S, r.spine, slot, std::move(belly));
    emit(S, r.chest, trimSlot, std::move(trim));
    emit(S, r.chest, glowSlot, std::move(glow));
}

void coatPockets(Sculptor& S, int slot, int flapSlot, int trimSlot) {
    const HumanoidRig& r = S.r;
    const Probe pr(S);
    const Vec3 c0 = S.P(r.pelvis, {0, 0, 0});
    auto radial = [&](float a) { return Vec3{std::sin(a), 0, std::cos(a)}; };
    hs::Soup cloth, flaps, trim;
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? 1.0f : -1.0f;
        const float a0 = sx * 0.5f, a1 = sx * 1.15f, y0 = c0.y - 0.035f, y1 = c0.y - 0.2f;
        ProbeGrid g(pr, 8, 8, [&](float u, float v) { return Vec3{c0.x, y0 + (y1 - y0) * v, c0.z} + radial(a0 + (a1 - a0) * u) * 0.45f; },
                    [&](float u, float) { return radial(a0 + (a1 - a0) * u) * -1.0f; }, 0.45f);
        g.smooth(4);
        g.clearOf(pr, 0.0015f);
        auto bag = [&](float u, float v, Vec3& p, Vec3& n) { g.at(u, 0.12f + 0.88f * v, 0.001f + 0.006f * std::sin(PI * u) * std::sin(PI * v), p, n); };
        cloth.append(hs::plate(bag, 8, 7, 0.003f, 0.0016f, 14));
        auto flap = [&](float u, float v, Vec3& p, Vec3& n) {
            const float uu = -0.04f + 1.08f * u;
            g.at(uu, 0.36f * v, 0.0045f + 0.004f * std::sin(PI * std::clamp(uu, 0.0f, 1.0f)) * v, p, n);
        };
        flaps.append(hs::plate(flap, 8, 3, 0.0035f, 0.002f, 4));
        Vec3 p, n;
        flap(0.5f, 0.78f, p, n);
        trim.append(hs::rivet(p + n * 0.0035f, n, 0.0065f, 8));
    }
    emit(S, r.pelvis, slot, std::move(cloth));
    emit(S, r.pelvis, flapSlot, std::move(flaps));
    emit(S, r.pelvis, trimSlot, std::move(trim));
}

void heavyLegs(Sculptor& S, int slot, int trimSlot, bool covered[2]) {
    const HumanoidRig& r = S.r;
    const Probe pr(S);
    for (int s = 0; s < 2; ++s) {
        const int th = r.thigh[size_t(s)], sh = r.shin[size_t(s)];
        const LimbFrame T(S, th), K(S, sh);
        hs::Soup plate, trim, kTrim;
        auto onLimb = [&](const LimbFrame& L, float d, float a, Hit& h) {
            return pr.hit(L.o + L.axis * d + L.dir(a) * 0.25f, L.dir(a) * -1.0f, 0.25f, h);
        };
        auto rivetRow = [&](hs::Soup& out, const LimbFrame& L, float a, float d0, float d1, int n, float rr) {
            for (int k = 0; k < n; ++k) {
                Hit h;
                if (onLimb(L, d0 + (d1 - d0) * float(k) / float(std::max(1, n - 1)), a, h)) out.append(hs::rivet(h.p + h.n * 0.0005f, h.n, rr));
            }
        };
        // cuisse: rivet rows down both edges
        rivetRow(trim, T, -0.15f, 0.16f, 0.31f, 4, 0.0042f);
        rivetRow(trim, T, 1.3f, 0.16f, 0.31f, 4, 0.0042f);
        if (covered[s]) {
            // an articulated lame between the cuisse and the knee cop, brass bar along its lower edge
            ProbeGrid g(pr, 10, 2, [&](float u, float v) { return T.o + T.axis * (0.325f + 0.075f * v) + T.dir(-0.45f + 1.95f * u) * 0.25f; },
                        [&](float u, float) { return T.dir(-0.45f + 1.95f * u) * -1.0f; }, 0.25f);
            g.smooth(2);
            g.clearOf(pr, 0.002f);
            auto f = [&](float u, float v, Vec3& p, Vec3& n) { g.at(u, v, 0.003f + 0.003f * std::sin(PI * u), p, n); };
            plate.append(hs::plate(f, 10, 2, 0.0035f, 0.0022f, 1));
            std::vector<Vec3> edge;
            for (int k = 0; k <= 10; ++k) {
                Vec3 p, n;
                f(float(k) / 10.0f, 1.0f, p, n);
                edge.push_back(p + n * 0.005f);
            }
            trim.append(hs::sweep(hs::roundRect(0.005f, 0.009f, 0.001f), edge, false, T.axis));
            for (float u : {0.08f, 0.92f}) {
                Vec3 p, n;
                f(u, 0.45f, p, n);
                trim.append(hs::rivet(p + n * 0.0035f, n, 0.0045f));
            }
            // knee: a brass gear boss on the cop
            Hit h;
            if (onLimb(K, 0.0f, 0.0f, h)) {
                const Mat4 at = frameZ(h.p, h.n, K.axis * -1.0f);
                kTrim.append(hs::extrude(hs::gearOutline(12, 0.021f, 0.027f), {hs::circle(0.008f, 12)}, {0.0035f}, 0.0012f), at * Mat4::translate({0, 0, 0.002f}));
                kTrim.append(hs::rivet(at.transformPoint({0, 0, 0.004f}), h.n, 0.0075f, 8));
            }
            // greave: brass rim round the top, a keel bar down the front, rivet rows down the sides
            std::vector<Vec3> rimPath;
            for (int k = 0; k <= 12; ++k) {
                Hit q;
                if (onLimb(K, 0.07f, -1.35f + 2.7f * float(k) / 12.0f, q)) rimPath.push_back(q.p + q.n * 0.003f);
            }
            if (rimPath.size() > 2) kTrim.append(hs::sweep(hs::roundRect(0.0055f, 0.01f, 0.001f), rimPath, false, K.axis));
            std::vector<Vec3> keel;
            for (int k = 0; k <= 8; ++k) {
                Hit q;
                if (onLimb(K, 0.085f + 0.2f * float(k) / 8.0f, 0.0f, q)) keel.push_back(q.p + q.n * 0.0025f);
            }
            if (keel.size() > 2) {
                Hit q;
                onLimb(K, 0.18f, 0.0f, q);
                kTrim.append(hs::sweep(hs::roundRect(0.005f, 0.008f, 0.0015f), keel, false, cross(K.axis, q.n)));
            }
            rivetRow(kTrim, K, -1.0f, 0.1f, 0.27f, 4, 0.0042f);
            rivetRow(kTrim, K, 1.0f, 0.1f, 0.27f, 4, 0.0042f);
        }
        emit(S, th, slot, std::move(plate));
        emit(S, th, trimSlot, std::move(trim));
        emit(S, sh, trimSlot, std::move(kTrim));
    }
}

}  // namespace game::sculpt
