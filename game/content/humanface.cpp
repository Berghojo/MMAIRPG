#include "game/content/humanface.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/humanbody.hpp"

namespace game {

using mm::Vec3;

namespace {

constexpr float JAW_NARROWING_AT_CHIN = 0.17f;
constexpr float CHIN_FOCUS = 0.4f;
constexpr float JAW_TAPER_STARTS_BELOW_EYES = 0.55f;
constexpr float CHIN_BELOW_MOUTH = 1.05f;
constexpr float JAW_BACK_FIXED = 2.6f, JAW_FRONT_FREE = 1.1f;

constexpr float BROW_TRAVEL = 0.004f;
constexpr float BROW_INNER_END = 0.35f, BROW_TAIL_END = 2.1f;
constexpr float BROW_BAND_LOW = 0.005f, BROW_BAND_LOW_FULL = 0.01f, BROW_BAND_HIGH_FULL = 0.03f, BROW_BAND_HIGH = 0.045f;
constexpr float BROW_BACK_FIXED = 1.6f, BROW_FRONT_FREE = 0.65f;

constexpr float UPPER_LIP_RESHAPE = 0.72f, UPPER_LIP_FULL_SHARE = 0.5f;
constexpr float UPPER_LIP_REACH = 0.016f;
constexpr float MOUTH_HALF_WIDTH = 1.05f, MOUTH_FULL_RESHAPE = 0.7f;

constexpr float JOWL_NARROWING = 0.2f, JOWL_HOLLOW = 0.04f;
constexpr float JOWL_TOP_ABOVE_MOUTH = 0.06f, JOWL_FULL_BELOW_MOUTH = 0.55f;
constexpr float JOWL_FULL_ABOVE_CHIN = 0.12f, JOWL_END_BELOW_CHIN = 0.95f;
constexpr float JOWL_INNER = 0.2f, JOWL_FULL_SIDE = 1.15f;

constexpr float PAINTED_BROW_INNER_START = 0.28f, PAINTED_BROW_INNER_SOFT_UNTIL = 0.78f;
constexpr float PAINTED_BROW_OUTER = 2.6f;
constexpr float PAINTED_BROW_LOW = 0.15f, PAINTED_BROW_HIGH = 3.6f;
constexpr float EYE_SHADOW_HALF_WIDTH = 1.45f, EYE_SHADOW_UP = 1.0f, EYE_SHADOW_DOWN = 0.62f;
constexpr float EYE_SHADOW_CORE = 0.55f, EYE_SHADOW_EDGE = 1.0f;
constexpr float EYE_REGION_BEHIND = 1.4f, EYE_REGION_FRONT = 0.2f;

float ramp(float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

float headShare(const mm::SkinInfluence& skin, int headBone) {
    float share = 0;
    for (size_t k = 0; k < 4; ++k)
        if (skin.bone[k] == headBone) share += float(skin.weight[k]) / 255.0f;
    return share;
}

float taperedX(Vec3 p, const FaceAnchors& a, float taper) {
    const float eyeToMouth = a.eyeMid.y - a.mouthY;
    const float chinY = a.mouthY - eyeToMouth * CHIN_BELOW_MOUTH;
    const float down = ramp(a.eyeMid.y - eyeToMouth * JAW_TAPER_STARTS_BELOW_EYES, chinY, p.y);
    const float front = ramp(a.eyeMid.z - a.eyeHalfDistance * JAW_BACK_FIXED, a.eyeMid.z - a.eyeHalfDistance * JAW_FRONT_FREE, p.z);
    const float towardsChin = down * (1.0f - CHIN_FOCUS + CHIN_FOCUS * down);
    return p.x * (1.0f - taper * JAW_NARROWING_AT_CHIN * towardsChin * front);
}

float browLift(Vec3 p, const FaceAnchors& a, float level) {
    const float inner = a.eyeHalfDistance * BROW_INNER_END, tail = a.eyeHalfDistance * BROW_TAIL_END;
    const float across = std::abs(p.x);
    const float along = std::clamp((across - inner) / (tail - inner), 0.0f, 1.0f);
    const float aboveEye = p.y - a.eyeMid.y;
    const float band = ramp(BROW_BAND_LOW, BROW_BAND_LOW_FULL, aboveEye) * ramp(BROW_BAND_HIGH, BROW_BAND_HIGH_FULL, aboveEye);
    const float front = ramp(a.eyeMid.z - a.eyeHalfDistance * BROW_BACK_FIXED, a.eyeMid.z - a.eyeHalfDistance * BROW_FRONT_FREE, p.z);
    return level * BROW_TRAVEL * std::cos(mm::PI * along) * ramp(0.0f, inner, across) * band * front;
}

float upperLipShift(Vec3 p, const FaceAnchors& a, float height) {
    const float aboveMouth = p.y - a.mouthY;
    if (aboveMouth <= 0 || aboveMouth >= UPPER_LIP_REACH) return 0;
    const float mouthHalf = a.eyeHalfDistance * MOUTH_HALF_WIDTH;
    const float across = ramp(mouthHalf, mouthHalf * MOUTH_FULL_RESHAPE, std::abs(p.x));
    const float front = ramp(a.eyeMid.z - a.eyeHalfDistance, a.eyeMid.z, p.z);
    return height * UPPER_LIP_RESHAPE * aboveMouth * ramp(UPPER_LIP_REACH, UPPER_LIP_REACH * UPPER_LIP_FULL_SHARE, aboveMouth) * across * front;
}

float jowlShare(Vec3 p, const FaceAnchors& a) {
    const float eyeToMouth = a.eyeMid.y - a.mouthY;
    const float chinY = a.mouthY - eyeToMouth * CHIN_BELOW_MOUTH;
    const float belowCheek = ramp(a.mouthY + eyeToMouth * JOWL_TOP_ABOVE_MOUTH, a.mouthY - eyeToMouth * JOWL_FULL_BELOW_MOUTH, p.y);
    const float aboveNeck = ramp(chinY - eyeToMouth * JOWL_END_BELOW_CHIN, chinY + eyeToMouth * JOWL_FULL_ABOVE_CHIN, p.y);
    const float beside = ramp(a.eyeHalfDistance * JOWL_INNER, a.eyeHalfDistance * JOWL_FULL_SIDE, std::abs(p.x));
    const float front = ramp(a.eyeMid.z - a.eyeHalfDistance * JAW_BACK_FIXED, a.eyeMid.z - a.eyeHalfDistance * JAW_FRONT_FREE, p.z);
    return belowCheek * aboveNeck * beside * front;
}

float paintedBrowSoftness(Vec3 p, Vec3 eye, float eyeHalfDistance, float eyeRadius, float softness) {
    const float above = p.y - eye.y;
    const float across = std::abs(p.x);
    const bool onBrow = above > eyeRadius * PAINTED_BROW_LOW && above < eyeRadius * PAINTED_BROW_HIGH && across < eyeHalfDistance * PAINTED_BROW_OUTER &&
                        p.z > eye.z - eyeRadius * EYE_REGION_BEHIND;
    if (!onBrow) return 0;
    const float innerStart = ramp(eyeHalfDistance * PAINTED_BROW_INNER_SOFT_UNTIL, eyeHalfDistance * PAINTED_BROW_INNER_START, across);
    return softness + (1.0f - softness) * innerStart;
}

float eyeShadowShare(Vec3 p, Vec3 eye, float eyeRadius) {
    const float across = (p.x - eye.x) / (eyeRadius * EYE_SHADOW_HALF_WIDTH);
    const float along = (p.y - eye.y) / (eyeRadius * (p.y >= eye.y ? EYE_SHADOW_UP : EYE_SHADOW_DOWN));
    const float front = ramp(eye.z - eyeRadius * EYE_REGION_BEHIND, eye.z - eyeRadius * EYE_REGION_FRONT, p.z);
    return ramp(EYE_SHADOW_EDGE, EYE_SHADOW_CORE, std::sqrt(across * across + along * along)) * front;
}

uint8_t unitByte(float value) { return uint8_t(std::lround(255.0f * std::clamp(value, 0.0f, 1.0f))); }

}  // namespace

FaceCorrective faceCorrectiveOf(const Appearance& look) {
    return {look.c(SL_JAW_TAPER), look.c(SL_BROW_LEVEL), look.c(SL_UPPER_LIP_HEIGHT), look.c(SL_JOWL_SLIM)};
}

FaceBlend faceBlendOf(const Appearance& look) { return {std::max(look.c(SL_BROW_SOFTNESS), 0.0f), std::max(look.c(SL_EYE_SHADOW), 0.0f)}; }

void paintFaceBlend(const HumanBody& body, const FaceBlend& blend, mm::MeshData& skin) {
    if (!blend.active()) return;
    const float eyeHalfDistance = length(body.eyeCentre[0] - body.eyeCentre[1]) * 0.5f;
    for (mm::MeshVertex& v : skin.vertices) {
        const Vec3 p{v.px, v.py, v.pz};
        const Vec3 eye = body.eyeCentre[p.x > 0 ? 0 : 1];
        v.b = unitByte(blend.browSoftness > 0 ? paintedBrowSoftness(p, eye, eyeHalfDistance, body.eyeRadius, blend.browSoftness) : 0.0f);
        v.a = unitByte(blend.eyeShadow * eyeShadowShare(p, eye, body.eyeRadius));
    }
}

void refineFace(std::vector<Vec3>& positions, const std::vector<mm::SkinInfluence>& skin, int headBone, const FaceAnchors& anchors,
                const FaceCorrective& corrective) {
    if (!corrective.active()) return;
    for (size_t v = 0; v < positions.size(); ++v) {
        const float share = headShare(skin[v], headBone);
        if (share <= 0) continue;
        const Vec3 p = positions[v];
        const float jowl = corrective.jowlSlim * jowlShare(p, anchors);
        const float x = taperedX(p, anchors, corrective.jawTaper) * (1.0f - JOWL_NARROWING * jowl);
        const float z = p.z - anchors.eyeHalfDistance * JOWL_HOLLOW * jowl;
        const float y = p.y + browLift(p, anchors, corrective.browLevel) + upperLipShift(p, anchors, corrective.upperLipHeight);
        positions[v] = p + (Vec3{x, y, z} - p) * share;
    }
}

}  // namespace game
