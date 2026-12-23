// Light modelled armour of the Klinge, Schuetze and Feldscherin (docs/concept/classes_*.png), built directly with
// the hard-surface kit like armour_heavy.cpp: faceted shoulder plates, segmented forearm lames, brass cuffs, knee
// cops with a gear boss, shin lames, and buckled straps over the chest. Every piece is bound fully to one bone and
// handed to buildCharacter through Sculptor::modelled (per-LOD reduction, merged into the slot meshes).
#include <algorithm>
#include <cmath>

#include "game/content/items.hpp"
#include "game/content/sculpt.hpp"

namespace game::sculpt {

using mm::Mat4;
using mm::PI;
using mm::Quat;
using mm::Vec2;
namespace hs = mm::hs;

namespace {

void emit(Sculptor& S, int bone, int slot, hs::Soup s) {
    if (!s.idx.empty()) S.modelled.push_back({bone, slot, std::move(s)});
}

/** Frame with +Z along the surface normal `n` and +Y as close to `up` as possible (extrusions lie on a surface). */
Mat4 frameZ(Vec3 at, Vec3 n, Vec3 up) {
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

/** Ellipsoid patch (o = outward, y = up, z = forward); theta from the top, phi around y from o. */
struct Dome {
    Vec3 c, o, y, z, r;
    void at(float th, float ph, Vec3& p, Vec3& n) const {
        const float st = std::sin(th), ct = std::cos(th), sp = std::sin(ph), cp = std::cos(ph);
        p = c + o * (r.x * st * cp) + y * (r.y * ct) + z * (r.z * st * sp);
        n = normalize(o * (st * cp / r.x) + y * (ct / r.y) + z * (st * sp / r.z));
    }
};

/** Point and normal of a loft at (t, a), `out` over it. */
void loftAt(const Loft& lf, float t, float a, float out, Vec3& p, Vec3& n) {
    p = lf.point(t, a, out);
    n = normalize(lf.point(t, a, out + 0.01f) - p);
}

/** A ring of `n` loft points at axis parameter t (closed). */
std::vector<Vec3> loftRing(const Loft& lf, float t, float out, int n, float a0 = -PI, float a1 = PI) {
    std::vector<Vec3> ring;
    const bool closed = a1 - a0 >= 2 * PI - 1e-3f;
    const int count = closed ? n : n + 1;
    for (int k = 0; k < count; ++k) ring.push_back(lf.point(t, a0 + (a1 - a0) * float(k) / float(n), out));
    return ring;
}

bool surfaceHit(Sculptor& S, Vec3 from, Vec3 dir, Vec3& hit, float len = 0.6f) {
    S.outerZ(from, 1);
    for (float d = 0; d < len; d += 0.002f) {
        const Vec3 q = from + dir * d;
        for (const Layer& L : S.layers)
            if (q.x >= L.lo.x && q.x <= L.hi.x && q.y >= L.lo.y && q.y <= L.hi.y && q.z >= L.lo.z && q.z <= L.hi.z && L.eval(q, 0) < 0) {
                hit = q - dir * 0.002f;
                return true;
            }
    }
    return false;
}

/** Flat brass buckle (frame, tongue bar) lying on a surface at `p` (normal n), the strap running along `along`. */
hs::Soup buckle(Vec3 p, Vec3 n, Vec3 along, float w, float h) {
    hs::Soup s;
    const Mat4 at = frameZ(p + n * 0.003f, n, along);
    s.append(hs::extrude(hs::roundRect(w, h, 0.004f), {hs::roundRect(w - 0.012f, h - 0.012f, 0.002f)}, {0.0028f}, 0.0012f), at);
    s.append(hs::box({0, 0, 0.002f}, {w * 0.5f - 0.004f, 0.0018f, 0.0018f}, 0.0006f), at);  // tongue bar
    return s;
}

}  // namespace

namespace {
/** Brass edging and rivets sized to read from the game camera (thinner ones vanish in the LOD budget). */
constexpr float EDGE_BAR_WIDTH = 0.016f, EDGE_BAR_HEIGHT = 0.0095f, BIG_RIVET = 0.0068f;
constexpr float SPIKE_RADIUS = 0.016f, SPIKE_LENGTH = 0.06f;
/** A forged cone from `base` along `dir`: faceted, tapering to a blunt point. */
hs::Soup spike(Vec3 base, Vec3 dir, float radius, float length) {
    const Mat4 along = frameZ(base, dir, std::abs(dir.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}) * Mat4::rotate(mm::Quat::axisAngle({1, 0, 0}, PI / 2));
    hs::Soup s;
    s.append(hs::lathe({{0, -0.004f}, {radius, -0.004f}, {radius * 0.85f, length * 0.35f}, {radius * 0.12f, length}, {0, length}}, 6), along);
    return s;
}
}  // namespace

constexpr int PAULDRON_SEGMENTS = 16;

namespace {
constexpr float CRESTED_LAME_POINT = 0.30f;
constexpr float CREST_THETA = 0.42f, CREST_SPAN = 1.25f, CREST_HEIGHT = 0.05f, CREST_THICKNESS = 0.006f;
constexpr int CREST_SEGMENTS = 10;

float crestRise(float u) { return std::sin(PI * u) * (1.25f - 0.5f * u); }

void crest(const Dome& d, float size, hs::Soup& plate, hs::Soup& trim) {
    auto f = [&](float u, float v, Vec3& p, Vec3& n) {
        Vec3 base, normal;
        d.at(CREST_THETA, CREST_SPAN * (1.0f - 2.0f * u), base, normal);
        p = base + d.y * (CREST_HEIGHT * size * crestRise(u) * v);
        n = normalize(normal - d.y * dot(normal, d.y));
    };
    plate.append(hs::plate(f, CREST_SEGMENTS, 2, CREST_THICKNESS));
    std::vector<Vec3> edge;
    for (int k = 0; k <= CREST_SEGMENTS; ++k) {
        Vec3 p, n;
        f(float(k) / float(CREST_SEGMENTS), 1.0f, p, n);
        edge.push_back(p + n * (CREST_THICKNESS * 0.5f) + d.y * 0.003f);
    }
    trim.append(hs::sweep(hs::roundRect(EDGE_BAR_WIDTH * 0.7f, EDGE_BAR_HEIGHT, 0.0015f), edge, false, d.o));
}
}  // namespace

namespace {
constexpr float CHEST_STRAP_OVER = 0.014f;
const char* pauldronAssetName(PauldronStyle style) {
    switch (style) {
        case PauldronStyle::Rounded: return "pauldron_rounded";
        case PauldronStyle::Crested: return "pauldron_crested";
        case PauldronStyle::Winged: return "pauldron_winged";
        default: return "pauldron_spiked";
    }
}
}  // namespace

void lightPauldron(Sculptor& S, int s, int slot, int trimSlot, float size, int lames, PauldronStyle style) {
    constexpr float NOMINAL_PAULDRON_SIZE = 1.08f;
    const HumanoidRig& r = S.r;
    const float sx = s == 0 ? 1.0f : -1.0f;
    const int ua = r.upperArm[size_t(s)];
    const float assetScale = size / NOMINAL_PAULDRON_SIZE;
    if (style != PauldronStyle::Spiked) emitArmourAsset(S, "pauldron_guard", r.shoulder[size_t(s)], s, {slot, trimSlot, LEATHER}, assetScale);
    if (emitArmourAsset(S, pauldronAssetName(style), ua, s, {slot, trimSlot, LEATHER}, assetScale)) return;
    const bool rounded = style == PauldronStyle::Rounded;
    const float sScale = rounded ? size * 0.90f : size;
    const float point = style == PauldronStyle::Crested ? CRESTED_LAME_POINT : style == PauldronStyle::Winged ? CRESTED_LAME_POINT * 1.15f : 0.0f;
    hs::Soup plate, trim;
    for (int i = 0; i < lames; ++i) {
        Dome d{{sx * 0.012f, (0.024f - 0.040f * float(i)) * sScale, 0.0f}, {sx, 0, 0}, {0, 1, 0}, {0, 0, 1},
               Vec3{0.084f + 0.006f * float(i), i == 0 ? 0.080f : 0.062f, 0.090f + 0.006f * float(i)} * sScale};
        const float th0 = i == 0 ? 0.0f : 0.95f, th1 = i == 0 ? (rounded ? 1.38f : 1.56f) : 1.74f;
        const float span = i == 0 ? 1.80f : 1.65f;
        auto f = [&](float u, float v, Vec3& p, Vec3& n) {
            const float chevron = point * (1.0f - std::abs(2.0f * u - 1.0f));
            d.at(th0 + (th1 + chevron - th0) * v, (u - 0.5f) * 2 * span, p, n);
        };
        plate.append(hs::plate(f, PAULDRON_SEGMENTS, i == 0 ? 5 : 3, 0.0055f));
        std::vector<Vec3> rim;
        for (int k = 0; k <= 14; ++k) {
            Vec3 p, n;
            f(float(k) / 14.0f, 1.0f, p, n);
            rim.push_back(p + n * 0.004f);
        }
        trim.append(hs::sweep(hs::roundRect(EDGE_BAR_WIDTH * (rounded ? 0.72f : 0.95f), EDGE_BAR_HEIGHT * (rounded ? 0.75f : 0.95f), 0.0015f), rim, false, {0, 1, 0}));
        for (int k = 1; k < 7; k += (i == 0 ? 1 : 2)) {
            Vec3 p, n;
            f(float(k) / 7.0f, 0.78f, p, n);
            trim.append(hs::rivet(p + n * 0.006f, n, BIG_RIVET * (rounded ? 0.75f : 1.0f)));
        }
    }
    Dome d{{sx * 0.012f, 0.024f * sScale, 0.0f}, {sx, 0, 0}, {0, 1, 0}, {0, 0, 1}, Vec3{0.084f, 0.080f, 0.090f} * sScale};
    std::vector<Vec3> ridge;
    for (int k = 0; k <= 6; ++k) {
        Vec3 p, n;
        d.at(0.6f, -1.4f + 2.8f * float(k) / 6.0f, p, n);
        ridge.push_back(p + n * 0.007f);
    }
    trim.append(hs::sweep(hs::roundRect(0.009f, 0.008f, 0.0f), ridge, false, {0, 1, 0}));
    if (style == PauldronStyle::Crested || style == PauldronStyle::Winged) {
        std::vector<Vec3> keel;
        for (int k = 0; k <= 8; ++k) {
            Vec3 p, n;
            d.at(0.22f + 1.45f * float(k) / 8.0f, 0.0f, p, n);
            keel.push_back(p + n * 0.0085f);
        }
        trim.append(hs::sweep(hs::roundRect(0.0085f, 0.010f, 0.0012f), keel, false, {0, 0, 1}));
    }
    if (style == PauldronStyle::Spiked) {
        Vec3 p, n;
        d.at(0.45f, -0.3f, p, n);
        plate.append(spike(p + n * 0.004f, normalize(n + Vec3{0, 0.7f, -0.45f}), SPIKE_RADIUS * sScale, SPIKE_LENGTH * sScale));
    }
    if (style == PauldronStyle::Crested) crest(d, sScale, plate, trim);
    if (style == PauldronStyle::Winged) {
        const std::vector<Vec2> wing{{-0.04f, 0.0f}, {0.055f, 0.01f}, {0.092f, 0.132f}, {0.015f, 0.095f}, {-0.028f, 0.142f}, {-0.055f, 0.055f}};
        const Mat4 wm = Mat4::translate({sx * 0.04f, 0.105f * sScale, -0.022f}) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, sx * 0.45f)) *
                        Mat4::rotate(Quat::axisAngle({0, 0, 1}, -sx * 0.25f)) * Mat4::scale({sScale, sScale, 1.0f});
        plate.append(hs::extrude(wing, 0.0045f, 0.0015f), wm);
        const std::vector<Vec2> wtrim{{-0.042f, 0.0f}, {0.058f, 0.01f}, {0.096f, 0.138f}, {0.072f, 0.12f}, {0.04f, 0.02f}, {-0.042f, 0.015f}};
        trim.append(hs::extrude(wtrim, 0.006f, 0.0015f), wm);
    }
    hs::Soup bp, bt;
    bp.append(plate, S.B[size_t(ua)]);
    bt.append(trim, S.B[size_t(ua)]);
    emit(S, ua, slot, std::move(bp));
    emit(S, ua, trimSlot, std::move(bt));
}

void lamedBracers(Sculptor& S, int slot, int trimSlot, int strapSlot, float inflate, int lames) {
    const HumanoidRig& r = S.r;
    for (int s = 0; s < 2; ++s) {
        if (S.mechArm[s]) continue;
        const int fa = r.foreArm[size_t(s)];
        LoftStyle st;
        st.drop = st.rise = 0.25f, st.smooth = 4;
        const Loft& fl = S.limbLoft(bit(R_FOREARM), s, fa, -0.02f, -0.24f, inflate, st);
        if (emitWrappedArmourAsset(S, "bracer_lamed", fa, s, {slot, trimSlot, strapSlot}, fl)) continue;
        hs::Soup plate, trim, strap;
        const float len = 0.17f / float(lames);
        for (int i = 0; i < lames; ++i) {
            // each lame further out than the one above it: shingles from the elbow to the wrist; open on the inside
            const float t0 = 0.045f + len * float(i), t1 = t0 + len * 1.3f, out = 0.004f + 0.0035f * float(i);
            auto f = [&](float u, float v, Vec3& p, Vec3& n) {
                const float a = -2.3f + 4.6f * u, t = t0 + (t1 - t0) * v;
                loftAt(fl, t, a, out + 0.004f * std::sin(PI * v), p, n);  // a little ridged across each lame
            };
            plate.append(hs::plate(f, 9, 2, 0.005f));
            std::vector<Vec3> edge;
            for (int k = 0; k <= 9; ++k) {
                Vec3 p, n;
                f(float(k) / 9.0f, 1.0f, p, n);
                edge.push_back(p + n * 0.0035f);
            }
            trim.append(hs::sweep(hs::roundRect(EDGE_BAR_WIDTH * 0.85f, EDGE_BAR_HEIGHT * 0.8f, 0.0012f), edge, false, {0, 1, 0}));
            for (float u : {0.25f, 0.75f}) {
                Vec3 p, n;
                f(u, 0.3f, p, n);
                trim.append(hs::rivet(p + n * 0.005f, n, BIG_RIVET * 0.85f));
            }
        }
        // two leather straps round the inside of the arm, buckled on the outside
        for (float t : {0.08f, 0.17f}) {
            strap.append(hs::sweep(hs::roundRect(0.004f, 0.014f, 0.0f), loftRing(fl, t, 0.003f, 12), true, {0, 1, 0}));
            Vec3 p, n;
            const float a = s == 0 ? 2.5f : -2.5f;  // under the open edge of the lames
            loftAt(fl, t, a, 0.005f, p, n);
            trim.append(buckle(p, n, fl.ay, 0.022f, 0.02f));
        }
        emit(S, fa, slot, std::move(plate));
        emit(S, fa, trimSlot, std::move(trim));
        emit(S, fa, strapSlot, std::move(strap));
    }
}

void brassCuffs(Sculptor& S, int slot, float inflate, float end, float bell) {
    const HumanoidRig& r = S.r;
    for (int s = 0; s < 2; ++s) {
        if (S.mechArm[s]) continue;
        const int fa = r.foreArm[size_t(s)];
        LoftStyle st;
        st.drop = st.rise = 0.25f, st.smooth = 4;
        const Loft& fl = S.limbLoft(bit(R_FOREARM), s, fa, -0.12f, end - 0.01f, inflate, st);
        // Outfit::sleeves blends a cone (radius 0.05 + inflate at the elbow to 0.05 + bell at the hand) into the
        // sleeve, which the anatomy loft does not see: the cuff stays outside both
        const float len = length(S.P(r.hand[size_t(s)], {0, 0, 0}) - S.P(fa, {0, 0, 0}));
        if (emitWrappedArmourAsset(S, "cuff_brass", fa, s, {slot, slot, slot}, fl)) continue;
        const float t0 = -end - 0.055f;
        hs::Soup cuff;
        auto f = [&](float u, float v, Vec3& p, Vec3& n) {
            // a flared brass band over the end of the sleeve: bars at both edges, a rivet row between
            const float a = u * 2 * PI, t = t0 + 0.05f * v;
            const float cone = 0.05f + inflate + (bell - inflate) * std::clamp(t / len, 0.0f, 1.0f);
            const float rad = std::max(fl.radius(t, a), cone) + 0.006f + 0.007f * v;
            p = fl.o + fl.ay * t + fl.dir(a) * rad;
            n = fl.dir(a);
        };
        cuff.append(hs::trimmedPlate(f, [](float, float) { return 1.0f; }, 12, 2, 0.004f, true).soup);
        for (float v : {0.0f, 1.0f}) {
            std::vector<Vec3> ring;
            for (int k = 0; k < 12; ++k) {
                Vec3 p, n;
                f(float(k) / 12.0f, v, p, n);
                ring.push_back(p + n * 0.003f);
            }
            cuff.append(hs::sweep(hs::roundRect(0.006f, 0.006f, 0.0f), ring, true, {0, 1, 0}));
        }
        for (int k = 0; k < 6; ++k) {
            Vec3 p, n;
            f((float(k) + 0.5f) / 6.0f, 0.5f, p, n);
            cuff.append(hs::rivet(p + n * 0.004f, n, 0.0035f));
        }
        emit(S, fa, slot, std::move(cuff));
    }
}

namespace {
bool footGearPresent(const Sculptor& S) {
    const int fl = S.r.foot[0], fr = S.r.foot[1];
    for (const Sculptor::Modelled& m : S.modelled)
        if (m.bone == fl || m.bone == fr) return true;
    for (const Layer& L : S.layers)
        for (const Shape& sh : L.shapes)
            if (sh.kind == Shape::Box && (sh.bone == fl || sh.bone == fr)) return true;
    return false;
}

bool shoesProvideKneeCops(const Appearance& look) {
    const ItemInfo& shoes = equippedItem(look, EQ_SHOES);
    if (!shoes.id || !(shoes.variant & FV_KNEE)) return false;
    return Footwear(shoes.piece) == Footwear::HighBoots || (shoes.variant & FV_SHIN) != 0;
}
}

void kneeCops(Sculptor& S, int slot, int trimSlot, float over, bool gear) {
    if (!footGearPresent(S) && shoesProvideKneeCops(S.look)) return;
    const HumanoidRig& r = S.r;
    for (int s = 0; s < 2; ++s) {
        if (S.mechLeg[s]) continue;
        const float sx = s == 0 ? 1.0f : -1.0f;
        const int sh = r.shin[size_t(s)];
        LoftStyle st;
        st.drop = st.rise = 0.3f, st.smooth = 4;
        const Loft& kl = S.limbLoft(bit(R_SHIN) | bit(R_THIGH), s, sh, 0.09f, -0.12f, over, st);
        if (emitWrappedArmourAsset(S, gear ? "knee_cop_gear" : "knee_cop", sh, s, {slot, trimSlot, LEATHER}, kl)) continue;
        hs::Soup cop, trim;
        // the cop: a faceted cap over the front of the knee, highest in the middle
        auto f = [&](float u, float v, Vec3& p, Vec3& n) {
            const float a = (u - 0.5f) * 2.0f, t = -0.045f + 0.095f * v;
            const float bulge = std::sin(PI * v) * std::cos(0.75f * a);
            loftAt(kl, t, a, 0.004f + 0.024f * bulge * bulge, p, n);  // a dome, highest over the kneecap
        };
        cop.append(hs::plate(f, 12, 6, 0.005f));
        for (float v : {0.0f, 1.0f}) {
            std::vector<Vec3> edge;
            for (int k = 0; k <= 12; ++k) {
                Vec3 p, n;
                f(float(k) / 12.0f, v, p, n);
                edge.push_back(p + n * 0.0035f);
            }
            trim.append(hs::sweep(hs::roundRect(0.008f, 0.006f, 0.001f), edge, false, {0, 1, 0}));
        }
        // a fan (wing) on the outside of the knee
        auto w = [&](float u, float v, Vec3& p, Vec3& n) {
            const float a = sx * (1.05f + 0.75f * u), t = -0.035f + 0.08f * v;
            loftAt(kl, t, a, 0.012f + 0.01f * std::sin(PI * v), p, n);
        };
        cop.append(hs::plate(w, 3, 2, 0.004f));
        // straps round the back of the leg above and below the knee
        for (float t : {-0.06f, 0.065f}) trim.append(hs::sweep(hs::roundRect(0.004f, 0.012f, 0.0f), loftRing(kl, t, 0.002f, 12), true, {0, 1, 0}));
        Vec3 p, n;
        f(0.5f, 0.5f, p, n);
        if (gear) {  // the Feldscherin's brass gear boss
            const Mat4 at = frameZ(p + n * 0.004f, n, kl.ay);
            trim.append(hs::extrude(hs::gearOutline(10, 0.017f, 0.022f), {hs::circle(0.0065f, 10)}, {0.003f}, 0.001f), at);
            trim.append(hs::rivet(p + n * 0.006f, n, 0.0055f, 8));
        } else {
            trim.append(hs::rivet(p + n * 0.005f, n, 0.009f, 8));
        }
        emit(S, sh, slot, std::move(cop));
        emit(S, sh, trimSlot, std::move(trim));
    }
}

void shinLames(Sculptor& S, int slot, int trimSlot, int strapSlot, float over) {
    if (equippedItem(S.look, EQ_SHOES).variant & FV_SHIN) return;
    const HumanoidRig& r = S.r;
    for (int s = 0; s < 2; ++s) {
        if (S.mechLeg[s]) continue;
        const int sh = r.shin[size_t(s)];
        LoftStyle st;
        st.drop = st.rise = 0.3f, st.smooth = 4;
        const Loft& assetLoft = S.limbLoft(bit(R_SHIN), s, sh, -0.02f, -0.33f, std::max(over, 0.008f), st);
        if (emitWrappedArmourAsset(S, "shin_plate", sh, s, {slot, trimSlot, strapSlot}, assetLoft)) continue;
        st.ridge = 0.006f, st.ridgeW = 0.5f;
        const Loft& gl = S.limbLoft(bit(R_SHIN), s, sh, -0.06f, -0.36f, over, st);
        hs::Soup plate, trim, strap;
        for (int i = 0; i < 3; ++i) {
            const float t0 = 0.085f + 0.072f * float(i), t1 = t0 + 0.088f, out = 0.008f + 0.004f * float(i);
            const float half = 1.2f - 0.08f * float(i);
            auto f = [&](float u, float v, Vec3& p, Vec3& n) { loftAt(gl, t0 + (t1 - t0) * v, (u - 0.5f) * 2 * half, out, p, n); };
            plate.append(hs::plate(f, 10, 3, 0.005f));
            std::vector<Vec3> edge;
            for (int k = 0; k <= 10; ++k) {
                Vec3 p, n;
                f(float(k) / 10.0f, 1.0f, p, n);
                edge.push_back(p + n * 0.0035f);
            }
            trim.append(hs::sweep(hs::roundRect(0.008f, 0.005f, 0.0f), edge, false, {0, 1, 0}));
            for (float u : {0.12f, 0.88f}) {
                Vec3 p, n;
                f(u, 0.25f, p, n);
                trim.append(hs::rivet(p + n * 0.005f, n, 0.0045f));
            }
        }
        for (float t : {0.13f, 0.26f}) strap.append(hs::sweep(hs::roundRect(0.004f, 0.016f, 0.0f), loftRing(gl, t, 0.004f, 12), true, {0, 1, 0}));
        emit(S, sh, slot, std::move(plate));
        emit(S, sh, trimSlot, std::move(trim));
        emit(S, sh, strapSlot, std::move(strap));
    }
}

void chestStraps(Sculptor& S, int strapSlot, int trimSlot, bool cross, float lift) {
    const HumanoidRig& r = S.r;
    const int ch = r.chest;
    const Vec3 c0 = S.P(ch, {0, 0, 0});
    {
        LoftStyle st;
        st.drop = lift > 0.0f ? 0.55f : 0.15f, st.rise = 0.7f, st.smooth = lift > 0.0f ? 6 : 8;
        const Loft& body = S.torsoLoft(bit(R_TORSO) | bit(R_HIPS), CHEST_STRAP_OVER + lift, c0.y - 0.3f, c0.y + 0.2f, st);
        const bool harness = emitLoftArmourAsset(S, cross ? "harness_cross" : "bandolier", ch, {strapSlot, trimSlot, strapSlot}, body, c0.y, 0.16f, 0.0f);
        const ItemInfo& top = equippedItem(S.look, EQ_TOP);
        if (cross && top.id && Torso(top.piece) == Torso::FieldCoat)
            emitLoftArmourAsset(S, "lantern_hook", ch, {strapSlot, trimSlot, strapSlot}, body, c0.y, 0.16f, 0.0f);
        if (harness) return;
    }
    const float top = c0.y + 0.2f, hip = S.P(r.pelvis, {0, 0, 0}).y + 0.04f;
    hs::Soup strap, trim;
    const float off = 0.008f + lift;
    for (int k = 0; k < (cross ? 2 : 1); ++k) {
        const float sx = k == 0 ? 1.0f : -1.0f;
        std::vector<Vec3> front, back, over;
        constexpr int STEPS = 18;
        for (int i = 0; i <= STEPS; ++i) {
            const float u = float(i) / float(STEPS);
            const float x = c0.x + sx * (0.115f - 0.235f * u), y = top - 0.06f - (top - 0.06f - hip) * u;
            Vec3 hf, hb;
            if (surfaceHit(S, {x, y, c0.z + 0.5f}, {0, 0, -1}, hf)) front.push_back(hf + Vec3{0, 0, off});
            if (surfaceHit(S, {x, y, c0.z - 0.5f}, {0, 0, 1}, hb)) back.push_back(hb - Vec3{0, 0, off});
        }
        const Vec3 q{c0.x + sx * 0.115f, top - 0.06f, c0.z};
        for (int i = 1; i < 12; ++i) {
            const float ph = PI * (1.0f - float(i) / 12.0f);
            const Vec3 o{0, std::sin(ph), std::cos(ph)};
            Vec3 h;
            if (surfaceHit(S, q + o * 0.4f, o * -1.0f, h)) over.push_back(h + o * off);
        }
        std::vector<Vec3> path(back.rbegin(), back.rend());
        path.insert(path.end(), over.begin(), over.end());
        path.insert(path.end(), front.begin(), front.end());
        if (path.size() >= 2) strap.append(hs::sweep(hs::roundRect(0.005f, 0.032f, 0.001f), path, false, {1, 0, 0}));
        for (int i : {5, 13}) {
            if (size_t(i + 1) >= front.size() || i == 0) continue;
            const Vec3 along = normalize(front[size_t(i + 1)] - front[size_t(i - 1)]);
            trim.append(buckle(front[size_t(i)], {0, 0, 1}, along, 0.038f, 0.034f));
        }
    }
    if (cross) {
        Vec3 p;
        if (surfaceHit(S, {c0.x, c0.y + 0.05f, c0.z + 0.5f}, {0, 0, -1}, p)) {
            p = p + Vec3{0, 0, off + 0.004f};
            trim.append(hs::extrude(hs::circle(0.024f, 16), {hs::circle(0.014f, 16)}, {0.004f}, 0.0015f), frameZ(p, {0, 0, 1}, {0, 1, 0}));
        }
    }
    emit(S, ch, strapSlot, std::move(strap));
    emit(S, ch, trimSlot, std::move(trim));
}

}  // namespace game::sculpt
