#include "game/content/humanbeard.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "game/content/humanbody.hpp"

namespace game {

using mm::MeshData;
using mm::Vec3;

namespace {

constexpr float STUBBLE_DENSITY = 0.7f;
constexpr float SPARSE_HAIR_DENSITY = 0.08f, FULL_HAIR_DENSITY = 0.95f;
constexpr float EDGE_TAPER = 0.004f;
constexpr float BARE_SKIN_BURIES_HAIR = 0.0045f;
constexpr float OUTSIDE_FACE_BURIES_HAIR = 1.0f;
constexpr float SIDEBURN_DENSITY = 0.65f;
constexpr float STUBBLE_FEATHER = 0.018f;
constexpr float FACE_TOP = 0.14f, FACE_BOTTOM = -0.09f;

float smooth(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

struct Growth {
    float density = 0, length = 0;
};

struct BeardLength {
    float upperLip, cheek, chin;
};

BeardLength beardLength(FacialHair kind) {
    switch (kind) {
        case FacialHair::FullBeard: return {0.0045f, 0.0055f, 0.011f};
        case FacialHair::ShortBeard: return {0.0035f, 0.004f, 0.006f};
        case FacialHair::GroomedBeard: return {0.0058f, 0.0048f, 0.0085f};
        case FacialHair::MuttonChops: return {0.005f, 0.007f, 0.007f};
        case FacialHair::Goatee: return {0.005f, 0.005f, 0.011f};
        case FacialHair::Moustache: return {0.0055f, 0.0f, 0.0f};
        default: return {0, 0, 0};
    }
}

float lipsMask(float ax, Vec3 l) {
    return smooth(0.032f, 0.02f, ax) * smooth(0.01f, 0.019f, l.y) * smooth(0.04f, 0.032f, l.y) * smooth(0.078f, 0.088f, l.z);
}

float lerp(float a, float b, float t) { return a + (b - a) * std::clamp(t, 0.0f, 1.0f); }

float cheekLine(Vec3 l) {
    constexpr float SIDEBURN_FOOT_Z = 0.005f, SIDEBURN_FOOT_Y = 0.07f, MOUTH_CORNER_Z = 0.075f, MOUTH_CORNER_Y = 0.036f;
    return lerp(SIDEBURN_FOOT_Y, MOUTH_CORNER_Y, (l.z - SIDEBURN_FOOT_Z) / (MOUTH_CORNER_Z - SIDEBURN_FOOT_Z));
}

float frontOfEar(Vec3 l, float feather) {
    const float besideEar = smooth(-0.008f - feather, 0.004f, l.z), behindJaw = smooth(-0.022f - feather, -0.004f, l.z);
    return lerp(behindJaw, besideEar, smooth(0.02f, 0.045f, l.y));
}

float belowJaw(Vec3 l, float feather) {
    constexpr float NAPE_SIDE_Z = -0.02f, NAPE_SIDE_Y = 0.005f, THROAT_Z = 0.05f, THROAT_Y = -0.035f;
    const float neckline = lerp(NAPE_SIDE_Y, THROAT_Y, (l.z - NAPE_SIDE_Z) / (THROAT_Z - NAPE_SIDE_Z));
    return smooth(neckline - 0.01f - feather, neckline + 0.01f, l.y);
}

float sideburnBand(float ax, Vec3 l) {
    return smooth(0.045f, 0.06f, ax) * smooth(0.135f, 0.1f, l.y) * smooth(-0.006f, 0.002f, l.z) * smooth(0.034f, 0.016f, l.z);
}

float mouthCorners(float ax, Vec3 l) {
    return smooth(0.024f, 0.03f, ax) * smooth(0.046f, 0.036f, ax) * smooth(0.012f, 0.022f, l.y) * smooth(0.046f, 0.036f, l.y) * smooth(0.06f, 0.07f, l.z);
}

float chinWeight(float ax, Vec3 l) { return smooth(0.03f, -0.02f, l.y) * smooth(0.05f, 0.0f, ax); }

struct GroomedMouth {
    static constexpr float CENTRE_Y = 0.0295f, HALF_WIDTH = 0.0305f, UPPER = 0.0103f, LOWER = 0.0138f;
};

float lipOpening(float ax, Vec3 l) {
    constexpr float SOFT = 0.0012f, FRONT_FROM = 0.074f, FRONT_FULL = 0.084f;
    const float across = std::clamp(ax / GroomedMouth::HALF_WIDTH, 0.0f, 1.0f);
    const float bulge = 1.0f - across * across;
    const float top = GroomedMouth::CENTRE_Y + GroomedMouth::UPPER * bulge, bottom = GroomedMouth::CENTRE_Y - GroomedMouth::LOWER * bulge;
    return smooth(top + SOFT, top - SOFT, l.y) * smooth(bottom - SOFT, bottom + SOFT, l.y) *
           smooth(GroomedMouth::HALF_WIDTH + SOFT, GroomedMouth::HALF_WIDTH - SOFT, ax) * smooth(FRONT_FROM, FRONT_FULL, l.z);
}

float fullMoustache(float ax, Vec3 l, float feather) {
    constexpr float HALF_WIDTH = 0.047f, TOP_Y = 0.0472f, DROP_AT_ENDS = 0.0245f, LOWEST_Y = 0.012f, ENDS_TURN_DOWN_FROM = 0.5f, ENDS_TURN_DOWN_FULL = 0.85f;
    constexpr float SOFT_ABOVE = 0.0022f, SOFT_BELOW = 0.002f, SKIN_SHADOW_REACH = 0.3f, SKIN_FRONT_FROM = 0.058f, SKIN_FRONT_FULL = 0.07f;
    const float reach = feather * SKIN_SHADOW_REACH;
    const float across = std::clamp(ax / HALF_WIDTH, 0.0f, 1.0f);
    const float top = TOP_Y - DROP_AT_ENDS * across * across;
    const float bottom = lerp(GroomedMouth::CENTRE_Y, LOWEST_Y, smooth(ENDS_TURN_DOWN_FROM, ENDS_TURN_DOWN_FULL, across));
    return smooth(top + SOFT_ABOVE + reach, top - SOFT_BELOW, l.y) * smooth(bottom - SOFT_BELOW, bottom + SOFT_BELOW, l.y) *
           smooth(HALF_WIDTH + SOFT_ABOVE + reach, HALF_WIDTH - SOFT_BELOW, ax) * smooth(SKIN_FRONT_FROM, SKIN_FRONT_FULL, l.z);
}

float soulPatchGap(float ax, Vec3 l, float feather) {
    constexpr float TOP_Y = 0.0175f, TIP_Y = 0.0088f, HALF_WIDTH_AT_LIP = 0.0064f, SOFT = 0.0012f;
    constexpr float FRONT_FROM = 0.07f, FRONT_FULL = 0.08f, SHADOW_KEPT_IN_GAP = 0.7f;
    const float halfWidth = HALF_WIDTH_AT_LIP * std::clamp((l.y - TIP_Y) / (TOP_Y - TIP_Y), 0.0f, 1.0f);
    const float belowLip = smooth(TOP_Y + SOFT, TOP_Y - SOFT, l.y);
    const float gap = smooth(halfWidth + SOFT, halfWidth - SOFT, ax) * smooth(TIP_Y - SOFT, TIP_Y + SOFT, l.y) * belowLip * smooth(FRONT_FROM, FRONT_FULL, l.z);
    return feather > 0.0f ? gap * (1.0f - SHADOW_KEPT_IN_GAP) : gap;
}

float groomedCheek(Vec3 l, float feather) {
    constexpr float SIDEBURN_Z = 0.005f, SIDEBURN_Y = 0.074f, CORNER_Z = 0.08f, CORNER_Y = 0.034f, CONCAVE = 0.016f;
    constexpr float SOFT_ABOVE = 0.006f, SOFT_BELOW = 0.008f, SKIN_SHADOW_REACH = 1.6f, SKIN_SHADOW_HOLDS = 0.5f;
    const float along = std::clamp((l.z - SIDEBURN_Z) / (CORNER_Z - SIDEBURN_Z), 0.0f, 1.0f);
    const float edge = lerp(SIDEBURN_Y, CORNER_Y, along) - CONCAVE * std::sin(mm::PI * along);
    const float reach = feather * SKIN_SHADOW_REACH;
    return smooth(edge + SOFT_ABOVE + reach, edge - SOFT_BELOW + reach * SKIN_SHADOW_HOLDS, l.y) * frontOfEar(l, feather);
}

float aboveRoundedJaw(float ax, Vec3 l, float feather) {
    constexpr float UNDER_CHIN_Y = -0.036f, UNDER_CORNER_Y = 0.004f, JAW_CORNER_AX = 0.075f, NAPE_SIDE_Z = -0.02f, NAPE_SIDE_Y = 0.005f, THROAT_Z = 0.05f;
    constexpr float SOFT_BELOW = 0.005f, SOFT_ABOVE = 0.004f;
    const float across = std::clamp(ax / JAW_CORNER_AX, 0.0f, 1.0f);
    const float jawline = UNDER_CHIN_Y + (UNDER_CORNER_Y - UNDER_CHIN_Y) * across * across;
    const float behindJaw = lerp(NAPE_SIDE_Y, UNDER_CHIN_Y, (l.z - NAPE_SIDE_Z) / (THROAT_Z - NAPE_SIDE_Z));
    const float underside = std::max(jawline, behindJaw);
    return smooth(underside - SOFT_BELOW - feather, underside + SOFT_ABOVE, l.y);
}

Growth groomedGrowth(Vec3 l, float feather) {
    const float ax = std::abs(l.x);
    const float moustache = fullMoustache(ax, l, feather);
    const float jaw = aboveRoundedJaw(ax, l, feather);
    const float sideburn = SIDEBURN_DENSITY * sideburnBand(ax, l);
    const float beard = std::max(groomedCheek(l, feather), sideburn) * jaw;
    const float density = std::max(moustache, beard) * (1.0f - soulPatchGap(ax, l, feather)) * (1.0f - lipOpening(ax, l));
    const BeardLength len = beardLength(FacialHair::GroomedBeard);
    const float length = len.cheek + (len.chin - len.cheek) * chinWeight(ax, l);
    return {density, length + (len.upperLip - length) * moustache};
}

Growth growth(FacialHair kind, Vec3 l, float feather) {
    if (kind == FacialHair::GroomedBeard) return groomedGrowth(l, feather);
    const float ax = std::abs(l.x);
    const float upperLip = smooth(0.031f, 0.037f, l.y) * smooth(0.07f, 0.08f, l.z) * smooth(0.036f, 0.026f, ax) * smooth(0.058f, 0.047f, l.y);
    const float edge = cheekLine(l);
    const float sideburn = SIDEBURN_DENSITY * sideburnBand(ax, l);
    const float belowCheek = std::max(smooth(edge + 0.008f + feather, edge - 0.014f, l.y), sideburn) * frontOfEar(l, feather);
    const float moustache = std::max(upperLip, mouthCorners(ax, l));
    const float goateeOval = std::sqrt((ax / 0.024f) * (ax / 0.024f) + ((l.y + 0.004f) / 0.03f) * ((l.y + 0.004f) / 0.03f));
    const float goatee = smooth(1.1f, 0.8f, goateeOval) * smooth(0.05f, 0.066f, l.z) * smooth(0.024f, 0.014f, l.y);
    const float neck = belowJaw(l, feather);
    float density = 0;
    switch (kind) {
        case FacialHair::FullBeard:
        case FacialHair::ShortBeard:
        case FacialHair::Stubble:
            density = std::max(moustache, belowCheek * neck) * (kind == FacialHair::Stubble ? STUBBLE_DENSITY : 1.0f);
            break;
        case FacialHair::MuttonChops:
            density = std::max({moustache, sideburnBand(ax, l) * neck, belowCheek * neck * smooth(0.024f, 0.046f, ax)});
            break;
        case FacialHair::Goatee: density = std::max(moustache, goatee); break;
        case FacialHair::Moustache: density = upperLip; break;
        default: break;
    }
    density *= 1.0f - lipsMask(ax, l);
    const BeardLength len = beardLength(kind);
    const float beard = len.cheek + (len.chin - len.cheek) * chinWeight(ax, l);
    return {density, beard + (len.upperLip - beard) * upperLip};
}

float taperedDensity(FacialHair kind, Vec3 l) {
    constexpr Vec3 AROUND[] = {{EDGE_TAPER, 0, 0}, {-EDGE_TAPER, 0, 0}, {0, EDGE_TAPER, 0}, {0, -EDGE_TAPER, 0}, {0, 0, EDGE_TAPER}, {0, 0, -EDGE_TAPER}};
    float sum = 2.0f * growth(kind, l, 0.0f).density;
    for (const Vec3& offset : AROUND) sum += growth(kind, l + offset, 0.0f).density;
    return sum / (2.0f + float(std::size(AROUND)));
}

}  // namespace

FacialHairGrowth::FacialHairGrowth(const HumanBody& hb, FacialHair kind, int headBone)
    : hb_(hb), kind_(kind), toHead_(hb.bind[size_t(headBone)].inverse()) {}

Vec3 FacialHairGrowth::headLocal(Vec3 bindPoint) const {
    const Vec3 q = toHead_.transformPoint(bindPoint);
    return Vec3{q.x / hb_.sx, 0.1f + (q.y - hb_.eyeMid.y) / (q.y >= hb_.eyeMid.y ? hb_.syUp : hb_.syLow),
                0.078f + (q.z - hb_.eyeMid.z) / (q.z >= hb_.eyeMid.z ? hb_.szFront : hb_.szBack)};
}

float FacialHairGrowth::density(Vec3 bindPoint) const {
    const Vec3 l = headLocal(bindPoint);
    if (kind_ == FacialHair::None || l.y < FACE_BOTTOM || l.y > FACE_TOP) return 0.0f;
    return std::clamp(growth(kind_, l, STUBBLE_FEATHER).density, 0.0f, 1.0f);
}

float FacialHairGrowth::thickness(Vec3 bindPoint) const {
    const Vec3 l = headLocal(bindPoint);
    if (kind_ == FacialHair::None || l.y < FACE_BOTTOM || l.y > FACE_TOP) return -OUTSIDE_FACE_BURIES_HAIR;
    const float tapered = taperedDensity(kind_, l);
    if (tapered <= 0.0f) return -OUTSIDE_FACE_BURIES_HAIR;
    const Growth g = growth(kind_, l, 0.0f);
    const float full = g.length * hb_.headScale();
    return -BARE_SKIN_BURIES_HAIR + (full + BARE_SKIN_BURIES_HAIR) * smooth(SPARSE_HAIR_DENSITY, FULL_HAIR_DENSITY, tapered);
}

float FacialHairGrowth::maxThickness() const {
    const BeardLength len = beardLength(kind_);
    return std::max({len.upperLip, len.cheek, len.chin}) * hb_.headScale();
}

void beardShadow(const HumanBody& hb, FacialHair kind, int headBone, MeshData& body) {
    const FacialHairGrowth hair(hb, kind, headBone);
    for (mm::MeshVertex& v : body.vertices) v.r = uint8_t(std::lround(255.0f * hair.density({v.px, v.py, v.pz})));
}

}  // namespace game
