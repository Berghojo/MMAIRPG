// Modelled armour detail over the hips, thighs and chest (docs/concept/classes_*.png): lamed tassets hanging from
// the belt, buckled thigh straps with pouches, the Klinge's leather cuirass (pectoral plates, belly lames, a sternum
// gauge, a back plate) and the flap pockets of the Schuetze's duster, plus the Bollwerk's lamed gorget. Like armour_gear.cpp the pieces are hard-surface soups laid
// onto the current layers by probing them (armour_kit.hpp), each bound fully to one bone.
#include <algorithm>
#include <array>
#include <cmath>

#include "game/content/armour_kit.hpp"
#include "game/content/items.hpp"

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

/** Emits a piece bound to `bone` that blends into `bone2`: weight `w2a` at bind point `ga` to `w2b` at `gb`. */
void emitBlend(Sculptor& S, int bone, int slot, hs::Soup s, int bone2, float w2a, float w2b, Vec3 ga, Vec3 gb) {
    if (s.idx.empty()) return;
    S.modelled.push_back({bone, slot, std::move(s)});
    Sculptor::Modelled& m = S.modelled.back();
    m.bone2 = bone2, m.w2a = w2a, m.w2b = w2b, m.ga = ga, m.gb = gb;
}

}  // namespace

void tassets(Sculptor& S, const TassetSpec& t) {
    const ItemInfo& top = equippedItem(S.look, EQ_TOP);
    if (t.hangers && top.id && Torso(top.piece) == Torso::Plated && (top.variant & TV_HORN)) return;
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
            (leather ? first : plate).append(hs::plate(f, 14, 4, leather ? 0.0045f : 0.0032f, leather ? 0.0f : 0.0021f, i + 1 == t.lames ? 5u : 1u));
            const float thick = leather ? 0.0045f : 0.0032f;
            for (float u : {0.1f, 0.5f, 0.9f}) {
                Vec3 p, n;
                f(u, leather ? 0.75f : 0.3f, p, n);
                trim.append(hs::rivet(p + n * thick, n, 0.0036f));
            }
            if (t.edgeTrim) {
                for (int e = 0; e < (i + 1 == t.lames ? 2 : 1); ++e) {
                    const float v = float(e);
                    std::vector<Vec3> edge;
                    for (int k = 0; k <= 14; ++k) {
                        Vec3 p, n;
                        f(float(k) / 14.0f, v, p, n);
                        edge.push_back(p + n * (thick + 0.0015f));
                    }
                    Vec3 p, n;
                    f(0.5f, v, p, n);
                    trim.append(hs::sweep(hs::roundRect(0.0045f, 0.009f, 0.001f), edge, false, cross(normalize(edge.back() - edge.front()), n)));
                }
            }
        }
        for (float u : {0.28f, 0.72f}) {
            if (!t.hangers) break;
            auto f = [&](float uu, float w, Vec3& p, Vec3& n) { g.at(uu, w, 0, p, n); };
            const float lift = t.stand + (t.firstSlot != t.slot ? 0.0045f : 0.0032f) + 0.0025f;
            const std::vector<Vec3> path = column(f, u, 0.0f, lm.top(0) + lm.span() * 0.8f, 8, lift);
            Vec3 p, n;
            f(u, lm.top(0) * 0.5f, p, n);
            if (std::abs(p.x - L.o.x) < 0.25f) {
                const Vec3 across = normalize(cross(L.axis, n));
                strap.append(hs::sweep(hs::roundRect(0.0035f, 0.015f, 0.001f), path, false, across));
                trim.append(buckle(p + n * (lift + 0.001f), n, L.axis, 0.022f, 0.02f));
            }
        }
        // hung from the belt: the top follows the pelvis, the lower lames more and more the thigh, so a lunge
        // tilts the skirt of lames instead of opening a gap under the belt (and lifting it into the belly)
        const Vec3 ga = L.o + L.axis * d0, gb = L.o + L.axis * d1;
        constexpr float TOP = 0.85f, BOTTOM = 0.1f;
        emitBlend(S, th, t.firstSlot, std::move(first), r.pelvis, TOP, BOTTOM, ga, gb);
        emitBlend(S, th, t.slot, std::move(plate), r.pelvis, TOP, BOTTOM, ga, gb);
        emitBlend(S, th, t.trimSlot, std::move(trim), r.pelvis, TOP, BOTTOM, ga, gb);
        emitBlend(S, th, t.strapSlot, std::move(strap), r.pelvis, TOP, BOTTOM, ga, gb);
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

namespace {
constexpr float THIGH_GUARD_BOTTOM = 0.39f;
constexpr int THIGH_GUARD_LAMES = 2;
constexpr float THIGH_GUARD_FRONT = -0.95f, THIGH_GUARD_OUTSIDE = 1.75f;
constexpr float THIGH_GUARD_POINT = 0.03f;
constexpr float THIGH_GUARD_EDGE_WIDTH = 0.012f, THIGH_GUARD_EDGE_HEIGHT = 0.007f;
constexpr int THIGH_GUARD_SEGMENTS = 12;
constexpr float GARTER_TOP = 0.04f;
constexpr std::array<float, 2> GARTER_ANGLES{-0.3f, 1.25f};
constexpr int GARTER_KNOTS = 7;

float frontPoint(float u) {
    const float front = -THIGH_GUARD_FRONT / (THIGH_GUARD_OUTSIDE - THIGH_GUARD_FRONT);
    return std::max(0.0f, 1.0f - std::abs(u - front) * 2.0f);
}
}  // namespace

void thighGuards(Sculptor& S, int slot, int trimSlot, int strapSlot, float over) {
    const HumanoidRig& r = S.r;
    for (int s = 0; s < 2; ++s) {
        if (S.mechLeg[s]) continue;
        const int th = r.thigh[size_t(s)];
        const LimbFrame L(S, th);
        LoftStyle st;
        st.drop = st.rise = 0.3f, st.smooth = 4;
        const Loft& kl = S.limbLoft(bit(R_THIGH), s, th, 0.0f, -0.42f, over, st);
        if (emitWrappedArmourAsset(S, "thigh_guard", th, s, {slot, trimSlot, strapSlot}, kl)) continue;
        const float aOut = dot(kl.ax, L.out) >= 0 ? 1.0f : -1.0f;
        hs::Soup plate, trim, strap;
        const float len = (THIGH_GUARD_BOTTOM - THIGH_GUARD_TOP) / float(THIGH_GUARD_LAMES);
        for (int i = 0; i < THIGH_GUARD_LAMES; ++i) {
            const float t0 = THIGH_GUARD_TOP + len * float(i), t1 = t0 + len * 1.25f, out = 0.006f + 0.004f * float(i);
            auto f = [&](float u, float v, Vec3& p, Vec3& n) {
                const float a = aOut * (THIGH_GUARD_FRONT + (THIGH_GUARD_OUTSIDE - THIGH_GUARD_FRONT) * u);
                const float t = t0 + (t1 - t0 + THIGH_GUARD_POINT * frontPoint(u)) * v;
                const float lift = out + 0.004f * std::sin(PI * v);
                p = kl.point(t, a, lift);
                n = normalize(kl.point(t, a, lift + 0.01f) - p);
            };
            plate.append(hs::plate(f, THIGH_GUARD_SEGMENTS, 3, 0.005f));
            for (float v : {0.0f, 1.0f}) {
                std::vector<Vec3> edge;
                for (int k = 0; k <= THIGH_GUARD_SEGMENTS; ++k) {
                    Vec3 p, n;
                    f(float(k) / float(THIGH_GUARD_SEGMENTS), v, p, n);
                    edge.push_back(p + n * 0.004f);
                }
                trim.append(hs::sweep(hs::roundRect(THIGH_GUARD_EDGE_WIDTH, THIGH_GUARD_EDGE_HEIGHT, 0.001f), edge, false, kl.ay));
            }
            for (float u : {0.1f, 0.5f, 0.9f}) {
                Vec3 p, n;
                f(u, 0.3f, p, n);
                trim.append(hs::rivet(p + n * 0.005f, n, 0.004f));
            }
        }
        std::vector<Vec3> band;
        for (int k = 0; k < 20; ++k) band.push_back(kl.point(THIGH_GUARD_TOP + 0.012f, -PI + 2 * PI * float(k) / 20.0f, 0.003f));
        strap.append(hs::sweep(hs::roundRect(0.0035f, 0.016f, 0.001f), band, true, kl.ay));
        for (float angle : GARTER_ANGLES) {
            const float a = aOut * angle;
            std::vector<Vec3> path;
            for (int k = 0; k < GARTER_KNOTS; ++k) {
                const float t = GARTER_TOP + (THIGH_GUARD_TOP + 0.012f - GARTER_TOP) * float(k) / float(GARTER_KNOTS - 1);
                path.push_back(kl.point(t, a, 0.0025f));
            }
            const float mid = (GARTER_TOP + THIGH_GUARD_TOP) * 0.5f;
            const Vec3 around = normalize(kl.point(mid, a + 0.05f, 0.0025f) - kl.point(mid, a - 0.05f, 0.0025f));
            strap.append(hs::sweep(hs::roundRect(0.003f, 0.012f, 0.001f), path, false, around));
            const Vec3 clip = kl.point(GARTER_TOP + 0.03f, a, 0.004f), n = normalize(kl.point(GARTER_TOP + 0.03f, a, 0.014f) - clip);
            trim.append(buckle(clip, n, kl.ay, 0.018f, 0.016f));
        }
        emit(S, th, slot, std::move(plate));
        emit(S, th, trimSlot, std::move(trim));
        emit(S, th, strapSlot, std::move(strap));
    }
}

namespace {
constexpr float APRON_OVER = 0.05f;
constexpr float BELT_RIG_OVER = 0.02f;
constexpr float LEATHER_CUIRASS_OVER = 0.014f;
}  // namespace

void leatherCuirass(Sculptor& S, int slot, int trimSlot, int glowSlot, int strapSlot, bool neckline) {
    const HumanoidRig& r = S.r;
    const Probe pr(S);
    const Vec3 c0 = S.P(r.chest, {0, 0, 0});
    const float hip = S.P(r.pelvis, {0, 0, 0}).y;
    {
        LoftStyle st;
        st.drop = 0.15f, st.rise = 0.7f, st.smooth = 8;
        const Loft& body = S.torsoLoft(bit(R_TORSO) | bit(R_HIPS), LEATHER_CUIRASS_OVER, c0.y - 0.3f, c0.y + 0.2f, st);
        if (emitLoftArmourAsset(S, "cuirass_leather", r.chest, {slot, trimSlot, strapSlot}, body, c0.y, 0.16f, 0.0f)) return;
    }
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
        ProbeGrid g = grid(sx * (neckline ? 0.12f : 0.07f), sx * 0.8f, c0.y + 0.15f, c0.y - 0.02f, 10, 8);  // short of the arm
        g.smooth(5);
        g.clearOf(pr, 0.0015f);
        auto f = [&](float u, float v, Vec3& p, Vec3& n) {
            // the outer top corner is cut back along the line to the armpit (and the inner one along the V neckline)
            const float cut = 0.45f * u * u + (neckline ? 0.55f * (1 - u) * (1 - u) : 0.0f);
            const float vv = v * (1.0f - cut) + cut;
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
    // back plate: a shield over the shoulder blades with a riveted spine bar, lames below it down to the belt,
    // and buckled straps over the flanks holding the front and back halves together
    hs::Soup back, backLames, sides;
    {
        ProbeGrid g = grid(PI - 0.8f, PI + 0.8f, c0.y + 0.13f, c0.y - 0.035f, 12, 8);
        g.smooth(5);
        g.clearOf(pr, 0.0015f);
        auto f = [&](float u, float v, Vec3& p, Vec3& n) {
            const float q = (2 * u - 1) * (2 * u - 1), vv = v * (1.0f - 0.35f * q) + 0.35f * q;  // shoulders cut back
            g.at(u, vv, 0.0015f + 0.003f * std::sin(PI * u), p, n);
        };
        back.append(hs::plate(f, 12, 8, 0.004f, 0.002f, 15));
        for (int b : {1, 3})
            for (const auto& [p, n] : hs::plateBorder(f, b, 4, 0.004f, 0.012f)) trim.append(hs::rivet(p, n, 0.0032f));
        std::vector<Vec3> spine;
        for (int k = 0; k <= 8; ++k) {
            Vec3 p, n;
            f(0.5f, 0.04f + 0.92f * float(k) / 8.0f, p, n);
            spine.push_back(p + n * 0.0055f);
        }
        trim.append(hs::sweep(hs::roundRect(0.003f, 0.012f, 0.001f), spine, false, {1, 0, 0}));
        for (int k = 0; k < 4; ++k) {
            Vec3 p, n;
            f(0.5f, 0.15f + 0.24f * float(k), p, n);
            trim.append(hs::rivet(p + n * 0.007f, n, 0.0034f));
        }
    }
    {
        const float yTop = c0.y - 0.035f, yBot = hip + 0.03f;
        ProbeGrid g = grid(PI - 0.95f, PI + 0.95f, yTop, yBot, 14, 9);
        g.smooth(5);
        g.clearOf(pr, 0.0015f);
        const Lames lm{3, 0.0f, 0.22f};
        for (int i = 0; i < 3; ++i) {
            const float w0 = lm.top(i), w1 = lm.bottom(i), out = 0.0015f + 0.003f * float(i);
            auto f = [&, w0, w1, out](float u, float v, Vec3& p, Vec3& n) { g.at(u, w0 + (w1 - w0) * v, out + 0.002f * std::sin(PI * u), p, n); };
            backLames.append(hs::plate(f, 14, 3, 0.0035f, 0.0018f, 1));
            for (float u : {0.06f, 0.5f, 0.94f}) {
                Vec3 p, n;
                f(u, 0.45f, p, n);
                trim.append(hs::rivet(p + n * 0.0035f, n, 0.0034f));
            }
        }
        for (int s = 0; s < 2; ++s) {
            const float sx = s == 0 ? 1.0f : -1.0f;
            for (float y : {c0.y - 0.075f, hip + 0.085f}) {
                std::vector<Vec3> path;
                Vec3 mid{}, midN{};
                for (int k = 0; k <= 10; ++k) {
                    const float a = sx * (0.85f + (PI - 1.7f) * float(k) / 10.0f);
                    Hit h;
                    const Vec3 d = radial(a);
                    if (!pr.hit(Vec3{c0.x, y, c0.z} + d * 0.24f, d * -1.0f, 0.24f, h)) continue;
                    if (std::abs(h.p.x - c0.x) > 0.22f) continue;
                    path.push_back(h.p + h.n * 0.0075f);
                    if (k == 5) mid = h.p + h.n * 0.0075f, midN = h.n;
                }
                if (path.size() < 4) continue;
                sides.append(hs::sweep(hs::roundRect(0.0025f, 0.016f, 0.001f), path, false, {0, 1, 0}));
                if (length(midN) > 0.5f) trim.append(buckle(mid, midN, cross({0, 1, 0}, midN), 0.024f, 0.022f));
            }
        }
    }
    // a pressure gauge on the sternum between the plates
    {
        Hit h;
        const Vec3 from{c0.x, c0.y + (neckline ? 0.02f : 0.1f), c0.z + 0.4f};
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
    emit(S, r.chest, slot, std::move(back));
    emit(S, r.spine, slot, std::move(belly));
    emit(S, r.spine, slot, std::move(backLames));
    emit(S, r.spine, strapSlot, std::move(sides));
    emit(S, r.chest, trimSlot, std::move(trim));
    emit(S, r.chest, glowSlot, std::move(glow));
}

void heavyGorget(Sculptor& S, int slot, int trimSlot) {
    const HumanoidRig& r = S.r;
    const Probe pr(S);
    // from the breastplate's shoulder line up under the great helm's rim (head-local y -0.045, radius ~0.11)
    const Vec3 n0 = S.P(r.neck, {0, 0, 0}), h0 = S.P(r.head, {0, -0.03f, 0});
    const float yb = S.P(r.chest, {0, 0.2f, 0}).y - 0.06f, yt = h0.y;
    auto centre = [&](float y) {
        const float t = std::clamp((y - n0.y) / std::max(0.01f, h0.y - n0.y), 0.0f, 1.0f);
        return Vec3{n0.x + (h0.x - n0.x) * t, y, n0.z + (h0.z - n0.z) * t};
    };
    auto radial = [](float a) { return Vec3{std::sin(a), 0, std::cos(a)}; };
    // radius of the outer surface (breastplate, tunic collar, neck) per angle and height, then made monotone
    // (never wider above than below: a cone of lames) and smoothed round the neck
    constexpr int NA = 32, NY = 14;
    std::vector<float> R(size_t(NA * (NY + 1)));
    auto at = [&](int a, int y) -> float& { return R[size_t(y * NA + (a + NA) % NA)]; };
    for (int j = 0; j <= NY; ++j)
        for (int i = 0; i < NA; ++i) {
            const float y = yb + (yt - yb) * float(j) / float(NY), a = 2 * PI * float(i) / float(NA);
            const Vec3 c = centre(y), d = radial(a);
            Hit h;
            float rr = 0.055f;
            if (pr.hit(c + d * 0.4f, d * -1.0f, 0.4f, h)) rr = std::max(rr, dot(h.p - c, d));
            at(i, j) = rr;
        }
    const std::vector<float> surface = R;
    for (int j = NY - 1; j >= 0; --j)
        for (int i = 0; i < NA; ++i) at(i, j) = std::max(at(i, j), at(i, j + 1));
    for (int it = 0; it < 3; ++it) {
        std::vector<float> s = R;
        for (int j = 0; j <= NY; ++j)
            for (int i = 0; i < NA; ++i) s[size_t(j * NA + i)] = std::max(at(i, j), (at(i - 1, j) + 2 * at(i, j) + at(i + 1, j)) * 0.25f);
        R = std::move(s);
    }
    auto radius = [&](float a, float y) {
        const float fy = std::clamp((y - yb) / (yt - yb), 0.0f, 1.0f) * float(NY), fa = a / (2 * PI) * float(NA);
        const int j = std::min(int(fy), NY - 1), i = int(std::floor(fa));
        const float ty = fy - float(j), ta = fa - float(i);
        auto bilinear = [&](auto&& grid) {
            const float r0 = grid(i, j) + (grid(i + 1, j) - grid(i, j)) * ta, r1 = grid(i, j + 1) + (grid(i + 1, j + 1) - grid(i, j + 1)) * ta;
            return r0 + (r1 - r0) * ty;
        };
        const float rr = bilinear(at);
        const float skin = bilinear([&](int ia, int iy) { return surface[size_t(iy * NA + (ia + NA) % NA)]; });
        const float top = std::clamp((y - yb) / (yt - yb) * 4.0f - 3.0f, 0.0f, 1.0f);
        return rr + (std::max(std::min(rr, 0.1f), skin) - rr) * top;
    };
    // four lames, the lower ones outside the upper ones (shingled downwards, as forged gorgets are)
    constexpr int N = 4;
    const float band = (yt - yb) / (float(N) - 0.3f * float(N - 1));
    hs::Soup plate, trim;
    for (int i = 0; i < N; ++i) {
        const float y0 = yb + float(i) * band * 0.7f, y1 = y0 + band;
        const float out = 0.004f + 0.005f * float(N - 1 - i), thick = 0.0038f;
        auto f = [&, y0, y1, out](float u, float v, Vec3& p, Vec3& n) {
            const float a = 2 * PI * u, y = y0 + (y1 - y0) * v;
            const float flare = i == 0 ? 0.012f * (1 - v) : 0.0f;  // the bottom lame rolls out over the breastplate
            const float rr = radius(a, y) + out + flare;
            p = centre(y) + radial(a) * rr;
            const float e = 0.004f;
            const float dr = (radius(a, y + e) - radius(a, y - e)) / (2 * e) - (i == 0 ? 0.012f / (y1 - y0) : 0.0f);
            const Vec3 tA = Vec3{std::cos(a), 0, -std::sin(a)}, tY = Vec3{0, 1, 0} + radial(a) * dr;
            n = normalize(cross(tY, tA));
            if (dot(n, radial(a)) < 0) n = n * -1.0f;
        };
        const hs::Trimmed t = hs::trimmedPlate(f, [](float, float) { return 1.0f; }, NA, 3, thick, true);
        plate.append(t.soup);
        // brass bar along the lower edge, rivets round the middle
        std::vector<Vec3> edge;
        for (int k = 0; k < NA; ++k) {
            Vec3 p, n;
            f(float(k) / float(NA), 0.0f, p, n);
            edge.push_back(p + n * (thick + 0.0012f));
        }
        trim.append(hs::sweep(hs::roundRect(0.003f, 0.007f, 0.0008f), edge, true, {0, 1, 0}));
        for (int k = 0; k < 8; ++k) {
            Vec3 p, n;
            f((float(k) + 0.5f) / 8.0f, 0.55f, p, n);
            trim.append(hs::rivet(p + n * thick, n, 0.0036f));
        }
    }
    // the gorget rides between the chest and the head: the top follows the neck, the bottom the chest
    emitBlend(S, r.neck, slot, std::move(plate), r.chest, 1.0f, 0.2f, centre(yb), centre(yt));
    emitBlend(S, r.neck, trimSlot, std::move(trim), r.chest, 1.0f, 0.2f, centre(yb), centre(yt));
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
        if (!S.mechLeg[s]) {
            LoftStyle st;
            st.drop = st.rise = 0.3f, st.smooth = 4;
            const MaterialRoles roles{slot, trimSlot, LEATHER};
            const Loft& tl = S.limbLoft(bit(R_THIGH), s, th, -0.12f, -0.44f, 0.008f, st);
            const bool cuisse = emitWrappedArmourAsset(S, "cuisse_heavy", th, s, roles, tl);
            bool greave = true;
            if (covered[s]) {
                const Loft& gl = S.limbLoft(bit(R_SHIN), s, sh, -0.05f, -0.32f, 0.008f, st);
                greave = emitWrappedArmourAsset(S, "greave_heavy", sh, s, roles, gl);
            }
            if (cuisse && greave) continue;
        }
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

void drapedCoattails(Sculptor& S, int slot, int trimSlot) {
    const HumanoidRig& r = S.r;
    const Probe pr(S);
    const float yTop = S.P(r.pelvis, {0, 0.01f, 0}).y;
    for (int s = 0; s < 2; ++s) {
        const int th = r.thigh[size_t(s)];
        const LimbFrame L(S, th);
        const float dTop = (L.o.y - yTop) / std::max(0.3f, -L.axis.y);
        const float d0 = dTop - 0.02f, d1 = dTop + 0.56f;
        auto ang = [](float u) { return 0.95f + 1.90f * u; };
        ProbeGrid g(pr, 10, 10, [&](float u, float w) { return L.o + L.axis * (d0 + (d1 - d0) * w) + L.dir(ang(u)) * 0.28f; },
                    [&](float u, float) { return L.dir(ang(u)) * -1.0f; }, 0.28f);
        g.smooth(5);
        g.clearOf(pr, 0.002f);
        hs::Soup cloth, trim;
        auto f = [&](float u, float v, Vec3& p, Vec3& n) {
            const float flare = 0.008f + 0.052f * v * v + 0.007f * std::sin(PI * u);
            g.at(u, v, flare, p, n);
        };
        cloth.append(hs::plate(f, 10, 8, 0.0045f, 0.0f, 5u));
        std::vector<Vec3> hem, frontEdge;
        for (int k = 0; k <= 10; ++k) {
            Vec3 p, n;
            f(float(k) / 10.0f, 1.0f, p, n);
            hem.push_back(p + n * 0.005f);
        }
        for (int k = 0; k <= 8; ++k) {
            Vec3 p, n;
            f(0.0f, float(k) / 8.0f, p, n);
            frontEdge.push_back(p + n * 0.005f);
        }
        Vec3 mp, mn, fp, fn;
        f(0.5f, 1.0f, mp, mn);
        f(0.0f, 0.5f, fp, fn);
        trim.append(hs::sweep(hs::roundRect(0.0038f, 0.0095f, 0.001f), hem, false, cross(normalize(hem.back() - hem.front()), mn)));
        trim.append(hs::sweep(hs::roundRect(0.0038f, 0.0085f, 0.001f), frontEdge, false, cross(normalize(frontEdge.back() - frontEdge.front()), fn)));
        const Vec3 ga = L.o + L.axis * d0, gb = L.o + L.axis * d1;
        emitBlend(S, th, slot, std::move(cloth), r.pelvis, 0.85f, 0.15f, ga, gb);
        emitBlend(S, th, trimSlot, std::move(trim), r.pelvis, 0.85f, 0.15f, ga, gb);
    }
}

void coatCollar(Sculptor& S, int slot, int trimSlot) {
    const HumanoidRig& r = S.r;
    const Probe pr(S);
    const Vec3 chPos = S.P(r.chest, {0, 0.17f, 0});
    const Vec3 nkPos = S.P(r.neck, {0, 0.055f, 0});
    const float yb = chPos.y - 0.015f, yt = std::max(yb + 0.06f, nkPos.y);
    auto center = [&](float y) {
        const float t = std::clamp((y - yb) / std::max(0.01f, yt - yb), 0.0f, 1.0f);
        return Vec3{chPos.x + (nkPos.x - chPos.x) * t, y, chPos.z + (nkPos.z - chPos.z) * t};
    };
    auto radial = [](float a) { return Vec3{std::sin(a), 0, std::cos(a)}; };
    ProbeGrid g(pr, 16, 4,
                [&](float u, float v) {
                    const float a = 0.52f + (2.0f * PI - 1.04f) * u;
                    return center(yb + (yt - yb) * v) + radial(a) * 0.24f;
                },
                [&](float u, float) { return radial(0.52f + (2.0f * PI - 1.04f) * u) * -1.0f; }, 0.24f);
    g.smooth(3);
    g.clearOf(pr, 0.002f);
    hs::Soup collar, trim;
    auto f = [&](float u, float v, Vec3& p, Vec3& n) {
        const float a = 0.52f + (2.0f * PI - 1.04f) * u;
        const float rise = 0.004f + 0.014f * v * (0.4f + 0.6f * std::max(0.0f, -std::cos(a)));
        g.at(u, v, rise, p, n);
    };
    collar.append(hs::plate(f, 16, 4, 0.0045f, 0.0f, 5u));
    std::vector<Vec3> topEdge;
    for (int k = 0; k <= 16; ++k) {
        Vec3 p, n;
        f(float(k) / 16.0f, 1.0f, p, n);
        topEdge.push_back(p + n * 0.005f);
    }
    trim.append(hs::sweep(hs::roundRect(0.003f, 0.007f, 0.001f), topEdge, false, {0, 1, 0}));
    for (float u : {0.04f, 0.96f}) {
        Vec3 p, n;
        f(u, 0.55f, p, n);
        trim.append(hs::rivet(p + n * 0.005f, n, 0.0045f));
    }
    emitBlend(S, r.neck, slot, std::move(collar), r.chest, 0.78f, 0.22f, center(yb), center(yt));
    emitBlend(S, r.neck, trimSlot, std::move(trim), r.chest, 0.78f, 0.22f, center(yb), center(yt));
}

void beltPouches(Sculptor& S, int slot, int trimSlot, int glowSlot, bool vials, bool holsters) {
    const HumanoidRig& r = S.r;
    const Probe pr(S);
    const Vec3 p0 = S.P(r.pelvis, {0, 0.042f, 0});
    {
        LoftStyle st;
        st.drop = st.rise = 0.3f, st.smooth = 6;
        const Loft& hips = S.torsoLoft(bit(R_HIPS) | bit(R_TORSO), BELT_RIG_OVER, p0.y - 0.32f, p0.y + 0.12f, st);
        const MaterialRoles roles{slot, trimSlot, slot};
        const bool rig = emitLoftArmourAsset(S, "belt_rig", r.pelvis, roles, hips, p0.y, 0.16f, 0.0f);
        const bool flasks = !vials || emitLoftArmourAsset(S, "belt_vials", r.pelvis, roles, hips, p0.y, 0.16f, 0.0f);
        if (holsters)
            for (int s = 0; s < 2; ++s) {
                const size_t from = S.modelled.size();
                emitArmourAsset(S, "cleaver_holster", r.pelvis, s, roles, 1.0f);
                const float side = s == 0 ? 1.0f : -1.0f;
                const Vec3 anchor = hips.point(p0.y, PI - side * 0.55f, 0.014f);
                const Vec3 ref = S.B[size_t(r.pelvis)].transformPoint({side * 0.092f, 0.025f, -0.098f});
                const Vec3 delta{0.0f, anchor.y - ref.y, anchor.z - ref.z};
                for (size_t i = from; i < S.modelled.size(); ++i) {
                    for (Vec3& p : S.modelled[i].soup.p) p += delta;
                    for (auto& lod : S.modelled[i].fartherLods)
                        for (Vec3& p : lod.p) p += delta;
                }
            }
        if (vials) {
            const Loft& apron = S.torsoLoft(bit(R_HIPS) | bit(R_TORSO), APRON_OVER, p0.y - 0.32f, p0.y + 0.12f, st);
            emitLoftArmourAsset(S, "apron_plates", r.pelvis, {METAL, TRIM, LEATHER}, apron, p0.y, 0.16f, 0.0f);
        }
        if (rig && flasks) return;
    }
    hs::Soup pouch, trim, glow;
    for (float a : {-1.42f, 1.42f, 0.78f}) {
        const Vec3 dir{std::sin(a), 0, std::cos(a)};
        Hit h;
        if (!pr.hit(p0 + dir * 0.35f, dir * -1.0f, 0.35f, h) || std::abs(h.p.x - p0.x) > 0.26f) continue;
        const Mat4 at = frameZ(h.p + h.n * 0.015f, h.n, {0, 1, 0});
        pouch.append(hs::box({0, -0.005f, 0}, {0.032f, 0.038f, 0.016f}, 0.005f), at);
        pouch.append(hs::box({0, 0.012f, 0.016f}, {0.035f, 0.026f, 0.003f}, 0.002f), at);
        trim.append(hs::rivet(at.transformPoint({0, -0.01f, 0.020f}), h.n, 0.0048f, 8));
    }
    if (vials) {
        for (float a : {-0.72f, -0.88f}) {
            const Vec3 dir{std::sin(a), 0, std::cos(a)};
            Hit h;
            if (!pr.hit(p0 + dir * 0.35f, dir * -1.0f, 0.35f, h) || std::abs(h.p.x - p0.x) > 0.26f) continue;
            const Mat4 at = Mat4::translate(h.p + h.n * 0.014f);
            trim.append(hs::cylinder(0.012f, 0.035f, 0.048f, 8, 0.001f), at);
            trim.append(hs::cylinder(0.012f, -0.038f, -0.024f, 8, 0.001f), at);
            glow.append(hs::cylinder(0.0105f, -0.025f, 0.036f, 8), at);
        }
    }
    emit(S, r.pelvis, slot, std::move(pouch));
    emit(S, r.pelvis, trimSlot, std::move(trim));
    emit(S, r.pelvis, glowSlot, std::move(glow));
}

}  // namespace game::sculpt
