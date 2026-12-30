// Heavy plate of the Bollwerk (docs/concept/classes_*.png), modelled directly with the hard-surface kit: stacked
// pauldron lames, layered rerebraces, elbow cops with fans, flared gauntlet cuffs, the great helm with its slit
// faceplate, and the plate belt. Parts are built in their bone's frame (head: head-local, mapped onto the fitted head)
// and handed to buildCharacter through Sculptor::modelled (per-LOD reduction, skinned 100 % to the bone).
#include <cmath>

#include "game/content/class_sets.hpp"
#include "game/content/sculpt.hpp"

namespace game::sculpt {

using mm::Mat4;
using mm::PI;
using mm::Quat;
using mm::Vec2;
namespace hs = mm::hs;

namespace {

/** Bind-pose soup from a bone-local one (affine bones). */
hs::Soup toBind(const Sculptor& S, int bone, const hs::Soup& local) {
    hs::Soup out;
    out.append(local, S.B[size_t(bone)]);
    return out;
}
/** Head-local -> bind pose through the fitted head (MakeHuman heads are not affine). */
hs::Soup headToBind(const Sculptor& S, const hs::Soup& local) {
    hs::Soup out = local;
    for (Vec3& p : out.p) p = S.P(S.r.head, p);
    return out;
}
void emit(Sculptor& S, int bone, int slot, hs::Soup s) {
    if (!s.idx.empty()) S.modelled.push_back({bone, slot, std::move(s)});
}

/** Ellipsoid patch in a frame (o = outward, y = up, z = forward), angles: phi around y from o, theta from the top. */
struct Dome {
    Vec3 c, o, y, z, r;
    void at(float th, float ph, Vec3& p, Vec3& n) const {
        const float st = std::sin(th), ct = std::cos(th), sp = std::sin(ph), cp = std::cos(ph);
        p = c + o * (r.x * st * cp) + y * (r.y * ct) + z * (r.z * st * sp);
        n = normalize(o * (st * cp / r.x) + y * (ct / r.y) + z * (st * sp / r.z));
    }
};

}  // namespace

constexpr float HEAVY_GUARD_SCALE = 1.34f;

void heavyPauldrons(Sculptor& S, int slot, int trimSlot, std::array<float, 2> sizes, bool winged) {
    const HumanoidRig& r = S.r;
    for (int s = 0; s < 2; ++s) {
        const float size = sizes[size_t(s)];
        if (size <= 0) continue;
        const float sx = s == 0 ? 1.0f : -1.0f;
        const int ua = r.upperArm[size_t(s)];
        if (emitArmourAsset(S, "pauldron_heavy", ua, s, {slot, trimSlot, trimSlot}, size)) {
            if (winged) emitArmourAsset(S, "pauldron_guard", r.shoulder[size_t(s)], s, {slot, trimSlot, trimSlot}, HEAVY_GUARD_SCALE);
            continue;
        }
        hs::Soup plate, trim;
        const int LAMES = 4;
        for (int i = 0; i < LAMES; ++i) {
            Dome d{{sx * 0.012f, (0.032f - 0.048f * float(i)) * size, 0.0f}, {sx, 0, 0}, {0, 1, 0}, {0, 0, 1},
                   Vec3{0.106f + 0.007f * float(i), i == 0 ? 0.096f : 0.076f, 0.112f + 0.007f * float(i)} * size};
            const float th0 = i == 0 ? 0.0f : 1.12f, th1 = i == 0 ? 1.44f : 1.76f;
            const float span = i == 0 ? 1.88f : 1.78f;
            auto f = [&](float u, float v, Vec3& p, Vec3& n) {
                const float gothic = 0.26f * (1.0f - std::abs(2.0f * u - 1.0f));
                d.at(th0 + (th1 + gothic - th0) * v, (u - 0.5f) * 2 * span, p, n);
            };
            plate.append(hs::plate(f, 14, i == 0 ? 5 : 3, 0.0072f));
            for (float vEdge : {1.0f, 0.12f}) {
                if (i == 0 && vEdge < 0.5f) continue;
                std::vector<Vec3> rim;
                for (int k = 0; k <= 14; ++k) {
                    Vec3 p, n;
                    f(float(k) / 14.0f, vEdge, p, n);
                    rim.push_back(p + n * 0.0045f);
                }
                trim.append(hs::sweep(hs::roundRect(0.012f, 0.008f, 0.001f), rim, false, {0, 1, 0}));
            }
            for (int k = 1; k < 8; ++k) {
                Vec3 p, n;
                f(float(k) / 8.0f, 0.80f, p, n);
                trim.append(hs::rivet(p + n * 0.007f, n, 0.0056f));
            }
        }
        {
            Dome d{{sx * 0.012f, 0.032f * size, 0.0f}, {sx, 0, 0}, {0, 1, 0}, {0, 0, 1}, Vec3{0.106f, 0.096f, 0.112f} * size};
            std::vector<Vec3> ridge;
            for (int k = 0; k <= 12; ++k) {
                Vec3 p, n;
                const float ph = -1.6f + 3.2f * float(k) / 12.0f;
                d.at(0.55f, ph, p, n);
                ridge.push_back(p + n * 0.0095f);
            }
            trim.append(hs::sweep(hs::roundRect(0.012f, 0.010f, 0.001f), ridge, false, {0, 1, 0}));
            std::vector<Vec3> keel;
            for (int k = 0; k <= 10; ++k) {
                Vec3 p, n;
                d.at(0.25f + 1.43f * float(k) / 10.0f, 0.0f, p, n);
                keel.push_back(p + n * 0.010f);
            }
            trim.append(hs::sweep(hs::roundRect(0.010f, 0.012f, 0.0015f), keel, false, {0, 0, 1}));
            Vec3 p, n;
            d.at(0.0f, 0.0f, p, n);
            trim.append(hs::rivet(p + n * 0.009f, n, 0.016f, 8));
            if (winged) {
                const std::vector<Vec2> wing{{-0.055f, 0.0f}, {0.065f, 0.01f}, {0.11f, 0.155f}, {0.025f, 0.115f}, {-0.03f, 0.165f}, {-0.07f, 0.07f}};
                const Mat4 wm = Mat4::translate({sx * 0.045f, 0.125f * size, -0.028f}) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, sx * 0.50f)) *
                                Mat4::rotate(Quat::axisAngle({0, 0, 1}, -sx * 0.30f)) * Mat4::scale({size, size, 1.0f});
                plate.append(hs::extrude(wing, 0.0065f, 0.002f), wm);
                const std::vector<Vec2> wtrim{{-0.058f, 0.0f}, {0.068f, 0.01f}, {0.116f, 0.162f}, {0.088f, 0.142f}, {0.05f, 0.025f}, {-0.058f, 0.02f}};
                trim.append(hs::extrude(wtrim, 0.0085f, 0.002f), wm);
            }
        }
        emit(S, ua, slot, toBind(S, ua, plate));
        emit(S, ua, trimSlot, toBind(S, ua, trim));
    }
}

constexpr float STRONG_ELBOW_RADIUS = 0.124f;

void heavyArms(Sculptor& S, int slot, int trimSlot, float inflate) {
    const HumanoidRig& r = S.r;
    for (int s = 0; s < 2; ++s) {
        if (S.mechArm[s]) continue;
        const float sx = s == 0 ? 1.0f : -1.0f;
        const int ua = r.upperArm[size_t(s)], fa = r.foreArm[size_t(s)];
        // rerebrace: three closed lames down the upper arm under the pauldron
        LoftStyle st;
        st.drop = st.rise = 0.3f, st.smooth = 4;
        const Loft& ul = S.limbLoft(bit(R_UPPERARM), s, ua, -0.08f, -0.27f, inflate, st);
        const MaterialRoles roles{slot, trimSlot, LEATHER};
        const bool armModelled = emitWrappedArmourAsset(S, "rerebrace_heavy", ua, s, roles, ul);
        const float copScale = (STRONG_ELBOW_RADIUS + inflate) / 0.074f;
        const bool copModelled = emitArmourAsset(S, "elbow_cop_heavy", fa, s, roles, copScale);
        const Loft& fl = S.limbLoft(bit(R_FOREARM), s, fa, -0.15f, -0.25f, inflate, st);
        const bool cuffModelled = emitWrappedArmourAsset(S, "cuff_heavy", fa, s, roles, fl);
        if (armModelled && copModelled && cuffModelled) continue;
        hs::Soup plate, trim;
        for (int i = 0; i < 3 && !armModelled; ++i) {
            const float t0 = 0.12f + 0.047f * float(i), t1 = t0 + 0.055f, out = 0.012f + 0.004f * float(i);
            auto f = [&](float u, float v, Vec3& p, Vec3& n) {
                const float a = u * 2 * PI, t = t0 + (t1 - t0) * v;
                p = ul.point(t, a, out);
                n = normalize(ul.point(t, a, out + 0.01f) - p);
            };
            plate.append(hs::trimmedPlate(f, [](float, float) { return 1.0f; }, 14, 3, 0.0065f, true).soup);
            std::vector<Vec3> ring;
            for (int k = 0; k < 14; ++k) {
                Vec3 p, n;
                f(float(k) / 14.0f, 1.0f, p, n);
                ring.push_back(p + n * 0.004f);
            }
            trim.append(hs::sweep(hs::roundRect(0.008f, 0.011f, 0.001f), ring, true, {0, 1, 0}));
        }
        emit(S, ua, slot, std::move(plate));
        emit(S, ua, trimSlot, std::move(trim));
        if (!copModelled) {
            hs::Soup cup;
            Dome d{{0, 0.0f, -0.015f}, {0, 0, -1}, {0, 1, 0}, {sx, 0, 0}, {0.066f + inflate, 0.072f, 0.072f}};
            auto f = [&](float u, float v, Vec3& p, Vec3& n) { d.at(0.35f + 1.9f * v, (u - 0.5f) * 2.4f, p, n); };
            cup.append(hs::plate(f, 10, 5, 0.007f));
            emit(S, fa, slot, toBind(S, fa, cup));
        }
        if (!cuffModelled) {
            hs::Soup cuff, rim;
            auto f = [&](float u, float v, Vec3& p, Vec3& n) {
                const float a = u * 2 * PI, t = 0.19f + 0.075f * v;
                const float out = 0.012f + 0.032f * v * v;
                p = fl.point(t, a, out);
                n = normalize(fl.point(t, a, out + 0.01f) - p);
            };
            cuff.append(hs::trimmedPlate(f, [](float, float) { return 1.0f; }, 14, 3, 0.006f, true).soup);
            std::vector<Vec3> ring;
            for (int k = 0; k < 14; ++k) {
                Vec3 p, n;
                f(float(k) / 14.0f, 1.0f, p, n);
                ring.push_back(p + n * 0.003f);
            }
            rim.append(hs::sweep(hs::roundRect(0.008f, 0.011f, 0.001f), ring, true, {0, 1, 0}));
            emit(S, fa, slot, std::move(cuff));
            emit(S, fa, trimSlot, std::move(rim));
        }
    }
}

void greatHelm(Sculptor& S, int slot, int trimSlot, bool crested) {
    if (emitHeadArmourAsset(S, wearsOpenHelm(S.look) ? "helm_great_open" : "helm_great", {slot, trimSlot, trimSlot})) {
        if (crested) emitHeadArmourAsset(S, "helm_crest", {slot, trimSlot, trimSlot});
        return;
    }
    hs::Soup shell, trim, glow;
    const std::vector<Vec2> prof{{0, -0.045f}, {0.112f, -0.045f}, {0.132f, 0.03f}, {0.134f, 0.165f}, {0.108f, 0.246f}, {0.045f, 0.282f}, {0, 0.288f}};
    shell.append(hs::lathe(prof, 18, PI / 18, PI / 18 + 2 * PI), Mat4::scale({0.93f, 1.0f, 1.06f}));
    const std::vector<Vec2> face{{-0.1f, 0.0f}, {-0.105f, 0.12f}, {-0.09f, 0.2f}, {0, 0.215f}, {0.09f, 0.2f}, {0.105f, 0.12f}, {0.1f, 0.0f}, {0.06f, -0.05f}, {0, -0.065f}, {-0.06f, -0.05f}};
    std::vector<std::vector<Vec2>> slits;
    for (int k = 0; k < 4; ++k) {
        const float x = -0.045f + 0.03f * float(k);
        slits.push_back({{x - 0.0065f, 0.085f}, {x + 0.0065f, 0.085f}, {x + 0.0065f, 0.165f}, {x, 0.172f}, {x - 0.0065f, 0.165f}});
    }
    const float fz = 0.138f * 1.06f + 0.004f;
    shell.append(hs::extrude(face, slits, {0.008f}, 0.002f), Mat4::translate({0, 0.0f, fz}));
    glow.append(hs::box({0, 0.128f, fz - 0.012f}, {0.075f, 0.05f, 0.003f}, 0));
    std::vector<Vec3> brow;
    for (int k = 0; k <= 20; ++k) {
        const float a = -1.9f + 3.8f * float(k) / 20.0f;
        brow.push_back({0.141f * 0.93f * std::sin(a), 0.205f, 0.141f * 1.06f * std::cos(a)});
    }
    trim.append(hs::sweep(hs::roundRect(0.014f, 0.016f, 0.0f), brow, false, {0, 1, 0}));
    std::vector<Vec3> crest;
    for (int k = 0; k <= 16; ++k) {
        const float a = -1.25f + 2.6f * float(k) / 16.0f;
        const float rr = 0.29f;
        crest.push_back({0, 0.03f + rr * std::cos(a) * 0.88f, rr * std::sin(a) * 0.5f});
    }
    trim.append(hs::sweep(hs::roundRect(0.014f, 0.026f, 0.0f), crest, false, {1, 0, 0}));
    trim.append(hs::lathe({{0, 0.0f}, {0.022f, 0.0f}, {0.022f, 0.012f}, {0.012f, 0.02f}, {0.012f, 0.04f}, {0.028f, 0.046f}, {0.028f, 0.052f}, {0, 0.054f}}, 10),
                Mat4::translate({0, 0.28f, -0.02f}));
    for (float sx : {1.0f, -1.0f}) {
        trim.append(hs::cylinder(0.026f, 0.0f, 0.02f, 12, 0.004f), Mat4::translate({sx * 0.125f, 0.08f, 0.0f}) * Mat4::rotate(Quat::axisAngle({0, 0, 1}, -sx * PI / 2)));
        std::vector<Vec3> pipe{{sx * 0.13f, 0.06f, 0.06f}, {sx * 0.14f, 0.1f, -0.03f}, {sx * 0.125f, 0.2f, -0.1f}, {sx * 0.06f, 0.26f, -0.11f}};
        trim.append(hs::sweep(hs::circle(0.0085f, 7), pipe));
        for (int k = 0; k < 3; ++k) trim.append(hs::rivet({sx * 0.085f, 0.02f + 0.06f * float(k), fz + 0.009f}, {0, 0, 1}, 0.006f));
    }
    if (crested) {
        const std::vector<Vec2> fin{{-0.03f, 0.22f}, {0.095f, 0.21f}, {0.115f, 0.275f}, {0.02f, 0.355f}, {-0.125f, 0.34f}, {-0.14f, 0.24f}};
        const Mat4 fm = Mat4::rotate(Quat::axisAngle({0, 1, 0}, -PI * 0.5f));
        trim.append(hs::extrude(fin, 0.009f, 0.002f), fm);
        for (float sx : {1.0f, -1.0f}) {
            const Mat4 stackM = Mat4::translate({sx * 0.095f, 0.21f, -0.045f}) * Mat4::rotate(Quat::axisAngle({0, 0, 1}, -sx * 0.32f));
            shell.append(hs::cylinder(0.017f, 0.0f, 0.095f, 8, 0.003f), stackM);
            trim.append(hs::cylinder(0.021f, 0.082f, 0.102f, 8, 0.002f), stackM);
        }
    }
    emit(S, S.r.head, slot, headToBind(S, shell));
    emit(S, S.r.head, trimSlot, headToBind(S, trim));
    emit(S, S.r.head, GLOW, headToBind(S, glow));
}

void plateBelt(Sculptor& S, const Loft& lf, float t, float out, int bone, int beltSlot, int trimSlot) {
    hs::Soup belt, trim;
    std::vector<Vec3> ring;
    const int N = 40;
    for (int k = 0; k < N; ++k) ring.push_back(lf.point(t, -PI + 2 * PI * float(k) / float(N), out));
    belt.append(hs::sweep(hs::roundRect(0.014f, 0.07f, 0.004f), ring, true, {0, 1, 0}));
    auto frame = [&](float a, float off) {
        const Vec3 p = lf.point(t, a, out + off), q = lf.point(t, a, out + off + 0.01f);
        const Vec3 n = normalize(q - p);
        const Vec3 x = normalize(cross(Vec3{0, 1, 0}, n));
        Mat4 m;
        m(0, 0) = x.x, m(1, 0) = x.y, m(2, 0) = x.z;
        m(0, 2) = n.x, m(1, 2) = n.y, m(2, 2) = n.z;
        m(0, 3) = p.x, m(1, 3) = p.y, m(2, 3) = p.z;
        return m;
    };
    // big brass buckle at the front, pouches on the hips
    trim.append(hs::extrude(hs::roundRect(0.11f, 0.09f, 0.012f), {hs::roundRect(0.07f, 0.05f, 0.006f)}, {0.006f}, 0.002f), frame(0.0f, 0.012f));
    trim.append(hs::box({0, 0, 0.0f}, {0.008f, 0.03f, 0.008f}, 0.002f), frame(0.0f, 0.014f));
    for (float a : {0.95f, -0.95f, 1.6f, -1.6f}) {
        belt.append(hs::box({0, -0.048f, 0.018f}, {0.034f, 0.044f, 0.018f}, 0.006f), frame(a, 0.0f));
        trim.append(hs::rivet({0, -0.02f, 0.037f}, {0, 0, 1}, 0.006f), frame(a, 0.0f));
    }
    emit(S, bone, beltSlot, std::move(belt));
    emit(S, bone, trimSlot, std::move(trim));
}

void blendWith(const Sculptor& S, Sculptor::Modelled& piece, int bone, float share) {
    piece.bone2 = bone;
    piece.w2a = piece.w2b = share;
    piece.ga = S.P(S.r.neck, {0, 0, 0}), piece.gb = S.P(S.r.head, {0, 0, 0});
}

Vec3 clearOfSkin(const Sculptor& S, Vec3 p, Vec3 outward) {
    constexpr float CLEARANCE = 0.004f;
    constexpr int STEPS = 8;
    if (!S.mh) return p;
    for (int step = 0; step < STEPS; ++step) {
        const float distance = S.mh->field.sample(p, 0xffffffffu, 1.0f);
        if (distance >= CLEARANCE) break;
        p = p + outward * (CLEARANCE - distance);
    }
    return p;
}

Vec3 ontoYoke(const Sculptor& S, const Loft& chestLoft, float ringY, float out, Vec3 p) {
    constexpr float NOMINAL_RADIUS = 0.16f, SHOULDER = 0.20f;
    constexpr float NECK_RADIUS = 0.098f, NECK_DEPTH = 0.96f, NECK_BASE_DROP = 0.012f, FRONT_FULLNESS = 0.55f;
    const float a = std::atan2(p.x, p.z), height = std::sqrt(p.x * p.x + p.z * p.z) - NOMINAL_RADIUS;
    const Vec3 outward = chestLoft.dir(a);
    if (p.y <= 0.0f) return clearOfSkin(S, chestLoft.point(ringY + p.y, a, out + height), outward);
    const Vec3 chestRing = chestLoft.point(ringY, a, out);
    const Vec3 neckBase = S.P(S.r.neck, {0, -NECK_BASE_DROP, 0});
    const Vec3 neckRing = neckBase + Vec3{std::sin(a) * NECK_RADIUS, 0, std::cos(a) * NECK_RADIUS * NECK_DEPTH};
    if (p.y >= SHOULDER) {
        const Vec3 along = S.P(S.r.neck, {0, p.y - SHOULDER - NECK_BASE_DROP, 0}) - neckBase;
        return clearOfSkin(S, neckRing + along + outward * height, normalize(outward + Vec3{0, 1, 0}));
    }
    const float v = p.y / SHOULDER, quarter = v * PI * 0.5f;
    const float side = std::fabs(std::sin(a)), fullness = FRONT_FULLNESS + (1.0f - FRONT_FULLNESS) * side;
    const float rise = v + (std::sin(quarter) - v) * fullness, inward = v + (1.0f - std::cos(quarter) - v) * fullness;
    const Vec3 flat{chestRing.x + (neckRing.x - chestRing.x) * inward, chestRing.y + (neckRing.y - chestRing.y) * rise,
                    chestRing.z + (neckRing.z - chestRing.z) * inward};
    const Vec3 normal = normalize(outward * std::cos(quarter) + Vec3{0, 1, 0} * std::sin(quarter));
    return clearOfSkin(S, flat + normal * height, normal);
}

void heavyYoke(Sculptor& S, const Loft& chestLoft, float ringY, float out, int slot, int trimSlot) {
    const MaterialRoles roles{slot, trimSlot, trimSlot};
    const auto onto = [&](Vec3 p) { return ontoYoke(S, chestLoft, ringY, out, p); };
    constexpr float COLLAR_CHEST_SHARE = 0.7f;
    emitFittedArmourAsset(S, "gorget_yoke", S.r.chest, roles, onto);
    const size_t firstCollarPart = S.modelled.size();
    emitFittedArmourAsset(S, "gorget_collar", S.r.neck, roles, onto);
    for (size_t i = firstCollarPart; i < S.modelled.size(); ++i) blendWith(S, S.modelled[i], S.r.chest, COLLAR_CHEST_SHARE);
}

void heavyChest(Sculptor& S, const Loft& lf, float yc, float out, const Loft& pl, float pBot, float pOut, int chest, int spine, int slot,
                int trimSlot) {
    const MaterialRoles roles{slot, trimSlot, trimSlot};
    const bool chestModelled = emitLoftArmourAsset(S, "cuirass_boiler", chest, roles, lf, yc, 0.16f, out);
    heavyYoke(S, lf, yc + HEAVY_BREASTPLATE_TOP, out, slot, trimSlot);
    const bool bandsModelled = emitLoftArmourAsset(S, "plackart_heavy", spine, roles, pl, pBot, 0.16f, pOut);
    if (chestModelled && bandsModelled) return;
    hs::Soup trim, glow, plate;
    // gauge (porthole) on the upper right chest: bezel, dial, needle, rivet ring
    {
        const float t = yc + 0.07f, a = -0.42f;
        const Vec3 p = lf.point(t, a, out), q = lf.point(t, a, out + 0.01f);
        const Vec3 n = normalize(q - p);
        const Mat4 at = hs::frameY(p, n);
        trim.append(hs::lathe({{0, -0.004f}, {0.058f, -0.004f}, {0.062f, 0.006f}, {0.06f, 0.018f}, {0.048f, 0.022f}, {0.044f, 0.012f}, {0, 0.012f}}, 20), at);
        glow.append(hs::cylinder(0.044f, 0.012f, 0.015f, 20), at);
        trim.append(hs::box({0.0f, 0.017f, 0.018f}, {0.003f, 0.002f, 0.022f}, 0), at * Mat4::rotate(Quat::axisAngle({0, 1, 0}, 0.6f)));
        for (int k = 0; k < 8; ++k) {
            const float b = float(k) * PI / 4;
            trim.append(hs::rivet({0.052f * std::cos(b), 0.02f, 0.052f * std::sin(b)}, {0, 1, 0}, 0.0045f), at);
        }
    }
    // three raised, riveted bands across the plackart (the layered belly plates of the concept art)
    for (int i = 0; i < 3; ++i) {
        const float t = pBot + 0.085f + 0.05f * float(i);
        std::vector<Vec3> band;
        for (int k = 0; k <= 20; ++k) band.push_back(pl.point(t, -1.15f + 2.3f * float(k) / 20.0f, pOut + 0.004f));
        plate.append(hs::sweep(hs::roundRect(0.01f, 0.032f, 0.0f), band, false, {0, 1, 0}));
        for (int k = 0; k < 7; ++k) {
            const float a = -1.0f + 2.0f * float(k) / 6.0f;
            const Vec3 p = pl.point(t, a, pOut + 0.008f), q = pl.point(t, a, pOut + 0.018f);
            trim.append(hs::rivet(p, normalize(q - p), 0.0045f));
        }
    }
    for (float sx : {-1.0f, 1.0f}) {
        std::vector<Vec3> rib;
        for (int k = 0; k <= 8; ++k) {
            const float u = float(k) / 8.0f;
            const float a = sx * 0.68f * u;
            const float ty = yc - 0.02f + 0.17f * u;
            rib.push_back(lf.point(ty, a, out + 0.007f));
        }
        trim.append(hs::sweep(hs::roundRect(0.009f, 0.013f, 0.002f), rib, false, {0, 1, 0}));
    }
    {
        const Vec3 p = lf.point(yc - 0.01f, 0.0f, out + 0.006f), q = lf.point(yc - 0.01f, 0.0f, out + 0.016f);
        const Mat4 at = hs::frameY(p, normalize(q - p));
        trim.append(hs::extrude(hs::gearOutline(8, 0.032f, 0.042f), {hs::circle(0.014f, 8)}, {0.006f}, 0.0015f), at);
        glow.append(hs::cylinder(0.014f, 0.003f, 0.008f, 12), at);
    }
    emit(S, chest, trimSlot, std::move(trim));
    emit(S, chest, GLOW, std::move(glow));
    emit(S, spine, slot, std::move(plate));
}

void valkyrieCirclet(Sculptor& S, int slot, int trimSlot) {
    if (emitHeadArmourAsset(S, "circlet_valkyrie", {slot, trimSlot, trimSlot})) return;
    hs::Soup metal, trim, glow;
    std::vector<Vec3> band;
    for (int k = 0; k <= 28; ++k) {
        const float a = float(k) / 28.0f * 2.0f * PI;
        const float dip = -0.018f * std::max(0.0f, std::cos(a));
        band.push_back({0.094f * std::sin(a), 0.158f + dip, -0.012f + 0.114f * std::cos(a)});
    }
    metal.append(hs::sweep(hs::roundRect(0.006f, 0.018f, 0.002f), band, true, {0, 1, 0}));
    const std::vector<Vec2> peak{{-0.034f, 0.0f}, {0.0f, 0.044f}, {0.034f, 0.0f}, {0.0f, -0.018f}};
    trim.append(hs::extrude(peak, 0.005f, 0.0015f), Mat4::translate({0, 0.155f, 0.105f}));
    glow.append(hs::box({0, 0.158f, 0.111f}, {0.008f, 0.012f, 0.004f}, 0.002f));
    const std::vector<Vec2> wing{{0.0f, -0.01f}, {0.042f, 0.025f}, {0.056f, 0.088f}, {0.012f, 0.045f}};
    for (float sx : {1.0f, -1.0f}) {
        const Mat4 wm = Mat4::translate({sx * 0.096f, 0.158f, 0.018f}) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, sx * (PI * 0.5f - 0.35f))) *
                        Mat4::rotate(Quat::axisAngle({0, 0, 1}, -0.18f));
        trim.append(hs::extrude(wing, 0.0035f, 0.001f), wm);
    }
    emit(S, S.r.head, slot, headToBind(S, metal));
    emit(S, S.r.head, trimSlot, headToBind(S, trim));
    emit(S, S.r.head, GLOW, headToBind(S, glow));
}

void plagueMask(Sculptor& S, int slot, int trimSlot, int strapSlot) {
    hs::Soup leather, trim, glow, strap;
    const Mat4 snout = Mat4::translate({0, 0.085f, 0.105f}) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, 1.38f));
    const std::vector<Vec2> beak{{0.0f, -0.025f}, {0.054f, -0.018f}, {0.046f, 0.028f}, {0.028f, 0.095f}, {0.012f, 0.155f}, {0.0f, 0.165f}};
    leather.append(hs::lathe(beak, 8), snout * Mat4::scale({0.88f, 1.0f, 0.72f}));
    const std::vector<Vec2> cowl{{-0.072f, 0.04f}, {0.072f, 0.04f}, {0.068f, 0.135f}, {0.0f, 0.155f}, {-0.068f, 0.135f}};
    leather.append(hs::extrude(cowl, 0.014f, 0.004f), Mat4::translate({0, 0.02f, 0.095f}));
    std::vector<Vec3> ridge;
    for (int k = 0; k <= 6; ++k) {
        const float t = float(k) / 6.0f;
        ridge.push_back({0, 0.125f - 0.062f * t, 0.108f + 0.145f * t});
    }
    trim.append(hs::sweep(hs::roundRect(0.007f, 0.006f, 0.001f), ridge, false, {1, 0, 0}));
    for (float sx : {1.0f, -1.0f}) {
        const Mat4 eyeM = Mat4::translate({sx * 0.036f, 0.112f, 0.106f}) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, sx * 0.25f)) *
                          Mat4::rotate(Quat::axisAngle({1, 0, 0}, PI * 0.5f));
        trim.append(hs::cylinder(0.021f, -0.008f, 0.012f, 12, 0.002f), eyeM);
        glow.append(hs::cylinder(0.015f, 0.009f, 0.014f, 10), eyeM);
    }
    std::vector<Vec3> headStrap;
    for (int k = 0; k <= 16; ++k) {
        const float a = float(k) / 16.0f * 2.0f * PI;
        headStrap.push_back({0.09f * std::sin(a), 0.112f, -0.014f + 0.108f * std::cos(a)});
    }
    strap.append(hs::sweep(hs::roundRect(0.005f, 0.016f, 0.001f), headStrap, true, {0, 1, 0}));
    emit(S, S.r.head, slot, headToBind(S, leather));
    emit(S, S.r.head, trimSlot, headToBind(S, trim));
    emit(S, S.r.head, GLOW, headToBind(S, glow));
    emit(S, S.r.head, strapSlot, headToBind(S, strap));
}

void aetherCoils(Sculptor& S, int slot, int trimSlot, float outer) {
    const int ch = S.r.chest;
    const Vec3 chPos = S.P(ch, {0, 0, 0});
    const float lift = std::max(0.0f, outer);
    hs::Soup metal, trim, glow;
    for (float sx : {1.0f, -1.0f}) {
        const Vec3 base = chPos + Vec3{sx * (0.145f + lift * 0.5f), 0.205f + lift * 0.3f, -0.015f};
        const Mat4 m = Mat4::translate(base) * Mat4::rotate(Quat::axisAngle({0, 0, 1}, -sx * 0.34f));
        metal.append(hs::box({0, 0.02f, 0}, {0.036f, 0.028f, 0.044f}, 0.006f), m);
        trim.append(hs::cylinder(0.024f, 0.02f, 0.04f, 10, 0.003f), m);
        trim.append(hs::cylinder(0.024f, 0.105f, 0.128f, 10, 0.003f), m);
        glow.append(hs::cylinder(0.017f, 0.038f, 0.108f, 10), m);
        metal.append(hs::cylinder(0.008f, 0.125f, 0.155f, 6), m);
        trim.append(hs::rivet(m.transformPoint({sx * 0.028f, 0.025f, 0.042f}), {0, 0, 1}, 0.006f));
    }
    std::vector<Vec3> arch;
    for (int k = 0; k <= 8; ++k) {
        const float u = -1.0f + 2.0f * float(k) / 8.0f;
        arch.push_back(chPos + Vec3{u * 0.14f, 0.235f + (1.0f - u * u) * 0.035f, -0.055f});
    }
    trim.append(hs::sweep(hs::circle(0.0065f, 6), arch, false, {0, 1, 0}));
    emit(S, ch, slot, std::move(metal));
    emit(S, ch, trimSlot, std::move(trim));
    emit(S, ch, GLOW, std::move(glow));
}

void aetherPack(Sculptor& S, int slot, int trimSlot) {
    const int ch = S.r.chest;
    const Vec3 chPos = S.P(ch, {0, 0, 0});
    const float zb = S.outerZ({0, chPos.y + 0.02f, chPos.z}, -1) - 0.015f;
    hs::Soup metal, trim, glow;
    metal.append(hs::box({chPos.x, chPos.y + 0.01f, zb - 0.038f}, {0.105f, 0.145f, 0.032f}, 0.008f));
    for (float sx : {1.0f, -1.0f}) {
        const Vec3 c{chPos.x + sx * 0.056f, chPos.y - 0.095f, zb - 0.072f};
        const Mat4 m = Mat4::translate(c);
        trim.append(hs::cylinder(0.033f, -0.015f, 0.012f, 10, 0.003f), m);
        trim.append(hs::cylinder(0.033f, 0.185f, 0.215f, 10, 0.003f), m);
        glow.append(hs::cylinder(0.026f, 0.01f, 0.188f, 10), m);
        metal.append(hs::cylinder(0.012f, 0.21f, 0.265f, 8, 0.002f), m);
        trim.append(hs::rivet({c.x, c.y + 0.1f, c.z - 0.033f}, {0, 0, -1}, 0.007f));
    }
    trim.append(hs::cylinder(0.024f, zb - 0.112f, zb - 0.088f, 10, 0.003f),
                Mat4::translate({chPos.x, chPos.y + 0.02f, 0.0f}) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, PI * 0.5f)));
    emit(S, ch, slot, std::move(metal));
    emit(S, ch, trimSlot, std::move(trim));
    emit(S, ch, GLOW, std::move(glow));
}

void steamThruster(Sculptor& S, int slot, int trimSlot) {
    const int ch = S.r.chest;
    const Vec3 chPos = S.P(ch, {0, 0, 0});
    const float zb = S.outerZ({0, chPos.y + 0.02f, chPos.z}, -1) - 0.018f;
    hs::Soup metal, trim, glow;
    metal.append(hs::box({chPos.x, chPos.y + 0.02f, zb - 0.055f}, {0.115f, 0.15f, 0.05f}, 0.012f));
    trim.append(hs::cylinder(0.045f, -0.015f, 0.018f, 12, 0.003f),
                Mat4::translate({chPos.x, chPos.y + 0.03f, zb - 0.108f}) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, PI * 0.5f)));
    glow.append(hs::cylinder(0.032f, 0.014f, 0.021f, 10),
                Mat4::translate({chPos.x, chPos.y + 0.03f, zb - 0.108f}) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, PI * 0.5f)));
    const std::vector<Vec2> noz{{0.024f, 0.0f}, {0.038f, 0.02f}, {0.044f, 0.11f}, {0.026f, 0.14f}, {0.0f, 0.14f}};
    for (float sx : {1.0f, -1.0f}) {
        const Mat4 nm = Mat4::translate({chPos.x + sx * 0.095f, chPos.y - 0.12f, zb - 0.068f}) * Mat4::rotate(Quat::axisAngle({0, 0, 1}, -sx * 0.25f)) *
                        Mat4::rotate(Quat::axisAngle({1, 0, 0}, 0.18f));
        metal.append(hs::lathe(noz, 10), nm);
        trim.append(hs::cylinder(0.042f, 0.008f, 0.028f, 10, 0.002f), nm);
        glow.append(hs::cylinder(0.026f, -0.004f, 0.012f, 8), nm);
    }
    emit(S, ch, slot, std::move(metal));
    emit(S, ch, trimSlot, std::move(trim));
    emit(S, ch, GLOW, std::move(glow));
}

}
