#include "game/content/face_rig.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/content/humanbody.hpp"

namespace game {

using namespace mm;

namespace {

constexpr float DEGREES = PI / 180.0f;
constexpr float LID_NEAREST_SHARE = 0.80f, LID_FARTHEST_SHARE = 1.45f;
constexpr float OPENING_SEARCH_HALF_WIDTH = 18.0f * DEGREES, OPENING_SEARCH_HEIGHT = 45.0f * DEGREES;
constexpr float OPENING_INNER_CORNER = 42.0f * DEGREES, OPENING_OUTER_CORNER = 66.0f * DEGREES;
constexpr float LID_ENDS_SHARE = 1.65f, LID_FADES_SHARE = 1.25f;
constexpr float CLOSED_LID_SAG = 0.60f;
constexpr float LID_FOLD_ANGLE = 30.0f * DEGREES, LOWER_LID_FOLD_ANGLE = 30.0f * DEGREES;
constexpr float LID_CLEARANCE_WHEN_CLOSED = 0.05f;
constexpr float UPPER_LID_OVERTRAVEL = 1.38f;
constexpr float LID_FOLLOWS_GAZE = 0.55f;
constexpr float SQUINT_LOWERS_LID = 0.32f, SQUINT_RAISES_LOWER_LID = 0.85f;

constexpr Vec3 LAYOUT_MOUTH{0, 0.028f, 0.0985f}, LAYOUT_MOUTH_CORNER{0.0245f, 0.028f, 0.090f}, LAYOUT_JAW_HINGE{0, 0.075f, 0.005f},
    LAYOUT_BROW{0.032f, 0.120f, 0.088f};
constexpr float LARGEST_JAW_ANGLE = 13.0f * DEGREES;
constexpr float CHIN_BLEND = 0.016f, CHEEK_BLEND = 0.034f, JAW_FRONT_BLEND = 0.055f;
constexpr float CHIN_DROP = 0.055f, THROAT_DROP = 0.105f;
constexpr float LIP_LINE_RISE = 0.0011f, LIP_SPLIT = 0.0006f, LIP_FACING = 0.0030f, LIP_THICKNESS = 0.005f, MOUTH_POCKET_HEIGHT = 0.022f, MOUTH_BACK = 0.014f, CHEEK_CURVE = 0.020f;
constexpr float CORNER_REACH = 0.021f, CORNER_SHARE = 0.75f;
constexpr float BROW_REACH_ACROSS = 0.024f, BROW_REACH_UP = 0.013f, BROW_SHARE = 0.85f;
constexpr Vec3 SMILE_PULL{0.0050f, 0.0050f, -0.0030f};
constexpr float BROW_LIFT = 0.0055f, FROWN_DROP = 0.0040f, FROWN_PINCH = 0.0028f, FROWN_TILT = 9.0f * DEGREES;

float smooth(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

Vec3 position(const MeshVertex& v) { return {v.px, v.py, v.pz}; }

struct EyeView {
    float across, up, distance;
};

EyeView seenFrom(Vec3 centre, Vec3 p) {
    const Vec3 r = p - centre;
    return {std::atan2(r.x, r.z), std::atan2(r.y, std::hypot(r.x, r.z)), length(r)};
}

/** The widest gap between lid vertices straight ahead of the eye. */
void measureOpening(const MeshData& skin, EyeOpening& eye) {
    std::vector<float> heights{-OPENING_SEARCH_HEIGHT, OPENING_SEARCH_HEIGHT};
    for (const MeshVertex& v : skin.vertices) {
        const EyeView view = seenFrom(eye.centre, position(v));
        const bool lid = view.distance > LID_NEAREST_SHARE * eye.radius && view.distance < LID_FARTHEST_SHARE * eye.radius;
        if (lid && std::abs(view.across) < OPENING_SEARCH_HALF_WIDTH && std::abs(view.up) < OPENING_SEARCH_HEIGHT) heights.push_back(view.up);
    }
    std::sort(heights.begin(), heights.end());
    for (size_t i = 1; i < heights.size(); ++i)
        if (heights[i] - heights[i - 1] > eye.top - eye.bottom) eye.bottom = heights[i - 1], eye.top = heights[i];
}

struct FaceShare {
    int bone;
    float share;
};

struct LidTravel {
    float upper, lower;
};

LidTravel lidTravel(const EyeOpening& eye) {
    const float line = eye.closingLine(eye.acrossMiddle);
    return {eye.top - line, line - eye.bottom};
}

void addLidShares(const FaceRig& rig, Vec3 p, bool lashes, std::vector<FaceShare>& shares) {
    const int side = p.x > 0 ? 0 : 1;
    const EyeOpening& eye = rig.eyes[size_t(side)];
    const EyeView view = seenFrom(eye.centre, p);
    if (std::abs(view.across) > PI / 2) return;
    const bool upper = lashes || view.up > eye.closingLine(view.across);
    const LidTravel travel = lidTravel(eye);
    const float atEdge = std::abs(eye.edge(view.across, upper) - eye.closingLine(view.across)) / (upper ? travel.upper : travel.lower);
    const float beyondEdge = lashes ? 0.0f : std::max(0.0f, upper ? view.up - eye.edge(view.across, true) : eye.edge(view.across, false) - view.up);
    const float fold = 1.0f - smooth(0.0f, upper ? LID_FOLD_ANGLE : LOWER_LID_FOLD_ANGLE, beyondEdge);
    const float onLid = lashes ? 1.0f : 1.0f - smooth(LID_FADES_SHARE, LID_ENDS_SHARE, view.distance / eye.radius);
    const float share = std::min(atEdge, 1.0f) * fold * onLid;
    if (share > 0) shares.push_back({(upper ? FACE_UPPER_LID_L : FACE_LOWER_LID_L) + side, share});
}

/** Lips touch along the mouth line, so near it the way a vertex faces tells the lower lip (up) from the upper one. */
float jawShare(const FaceRig& rig, Vec3 p, Vec3 normal) {
    const float aside = std::abs(p.x) / rig.mouthHalfWidth;
    const float below = rig.mouth.y + LIP_LINE_RISE * smooth(0.0f, 0.45f, aside) + LIP_FACING * normal.y * (1.0f - smooth(0.8f, 1.1f, aside)) - p.y;
    const float besideMouth = smooth(0.95f, 1.9f, aside);
    const float split = LIP_SPLIT + (CHIN_BLEND + CHEEK_BLEND * besideMouth) * besideMouth;
    const float front = smooth(0.0f, JAW_FRONT_BLEND, p.z - rig.jawHinge.z);
    const float aboveThroat = 1.0f - smooth(CHIN_DROP, THROAT_DROP, rig.mouth.y - p.y);
    return smooth(-split, split, below) * front * aboveThroat;
}

void addMouthShares(const FaceRig& rig, Vec3 p, float jawShare, std::vector<FaceShare>& shares) {
    const int side = p.x > 0 ? 0 : 1;
    const Vec3 corner{(side ? -1.0f : 1.0f) * rig.mouthHalfWidth, rig.mouth.y, rig.mouth.z - 0.008f};
    const float away = length(p - corner) / CORNER_REACH;
    const float pull = CORNER_SHARE * std::exp(-away * away);
    const float jaw = jawShare * (1.0f - pull);
    if (pull > 0.02f) shares.push_back({FACE_MOUTH_CORNER_L + side, pull});
    if (jaw > 0.01f) shares.push_back({FACE_JAW, jaw});
}

bool insideMouth(const FaceRig& rig, Vec3 p, Vec3 normal) {
    const Vec3 r = p - rig.mouth;
    const float aside = std::abs(r.x) / rig.mouthHalfWidth;
    return aside < 1.1f && std::abs(r.y) < MOUTH_POCKET_HEIGHT && (r.z < -MOUTH_BACK - CHEEK_CURVE * aside * aside || (r.z < -LIP_THICKNESS && normal.z < 0.25f && aside < 0.9f));
}

void addBrowShare(const FaceRig& rig, Vec3 p, std::vector<FaceShare>& shares) {
    const int side = p.x > 0 ? 0 : 1;
    const Vec3 r = p - rig.brows[size_t(side)];
    if (r.z < -0.035f) return;
    const float x = r.x / BROW_REACH_ACROSS, y = r.y / BROW_REACH_UP;
    const float share = BROW_SHARE * std::exp(-x * x - y * y);
    if (share > 0.02f) shares.push_back({FACE_BROW_L + side, share});
}

float headShare(const SkinInfluence& s, int headBone) {
    float share = 0;
    for (int k = 0; k < 4; ++k)
        if (s.bone[k] == headBone) share += float(s.weight[k]) / 255.0f;
    return share;
}

/** Replaces the head's part of the weights by `shares` (the rest of it stays with the head), keeping the four strongest. */
SkinInfluence handedOver(const SkinInfluence& old, int headBone, int firstFaceBone, float head, std::vector<FaceShare> shares) {
    float sum = 0;
    for (const FaceShare& s : shares) sum += s.share;
    const float scale = sum > 1.0f ? 1.0f / sum : 1.0f;
    std::vector<std::pair<float, uint8_t>> all{{head * (1.0f - std::min(sum, 1.0f)), uint8_t(headBone)}};
    for (const FaceShare& s : shares) all.push_back({head * s.share * scale, uint8_t(firstFaceBone + s.bone)});
    for (int k = 0; k < 4; ++k)
        if (old.weight[k] > 0 && old.bone[k] != headBone) all.push_back({float(old.weight[k]) / 255.0f, old.bone[k]});
    std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    all.resize(4, {0.0f, uint8_t(headBone)});
    float kept = 0;
    for (const auto& [weight, bone] : all) kept += weight;
    SkinInfluence s;
    int left = 255;
    for (size_t k = 4; k-- > 0;) {
        const int weight = k == 0 ? left : std::min(left, int(std::lround(255.0f * all[k].first / kept)));
        s.bone[k] = all[k].second;
        s.weight[k] = uint8_t(weight);
        left -= weight;
    }
    return s;
}

Mat4 about(Vec3 pivot, const Mat4& motion) { return Mat4::translate(pivot) * motion * Mat4::translate(pivot * -1.0f); }

Mat4 turned(Vec3 axis, float angle) { return Mat4::rotate(Quat::axisAngle(axis, angle)); }

float unit(uint32_t seed, int k, int salt) { return float(hash2(seed, k, salt) & 0xffffu) / 65535.0f; }

constexpr float BLINK_EVERY = 3.8f, BLINK_LASTS = 0.24f, BLINK_SHUT_AT = 0.36f, DOUBLE_BLINK_CHANCE = 0.18f, DOUBLE_BLINK_AFTER = 0.34f;
constexpr float GLANCE_EVERY = 1.7f, GLANCE_TAKES = 0.07f;
constexpr float GLANCE_YAW = 11.0f * DEGREES, GLANCE_PITCH = 5.0f * DEGREES;
constexpr float SYLLABLES_PER_SECOND = 5.2f;

float blinkShape(float since) {
    if (since < 0 || since > BLINK_LASTS) return 0;
    const float t = since / BLINK_LASTS;
    return t < BLINK_SHUT_AT ? smooth(0, BLINK_SHUT_AT, t) : 1.0f - smooth(BLINK_SHUT_AT + 0.08f, 1.0f, t);
}

float blinkAt(float time, uint32_t seed) {
    const float shifted = time + BLINK_EVERY * unit(seed, 0, 11);
    const int turn = int(std::floor(shifted / BLINK_EVERY));
    const float start = (BLINK_EVERY - 2.0f * DOUBLE_BLINK_AFTER) * unit(seed, turn, 12);
    const float since = shifted - float(turn) * BLINK_EVERY - start;
    const float second = unit(seed, turn, 13) < DOUBLE_BLINK_CHANCE ? blinkShape(since - DOUBLE_BLINK_AFTER) : 0.0f;
    return std::max(blinkShape(since), second);
}

Vec2 glanceAt(float time, uint32_t seed) {
    const float shifted = time + GLANCE_EVERY * unit(seed, 0, 21);
    const int turn = int(std::floor(shifted / GLANCE_EVERY));
    auto target = [&](int k) {
        const bool straight = unit(seed, k, 24) < 0.45f;
        return straight ? Vec2{} : Vec2{GLANCE_YAW * (2 * unit(seed, k, 22) - 1), GLANCE_PITCH * (2 * unit(seed, k, 23) - 1)};
    };
    const float t = smooth(0, GLANCE_TAKES, shifted - float(turn) * GLANCE_EVERY);
    const Vec2 from = target(turn - 1), to = target(turn);
    return from + (to - from) * t;
}

float speakingJaw(float time, uint32_t seed) {
    const float beat = time * SYLLABLES_PER_SECOND;
    const int syllable = int(std::floor(beat));
    const float open = 0.18f + 0.60f * unit(seed, syllable, 31);
    return open * std::sin(PI * (beat - float(syllable)));
}

}  // namespace

float EyeOpening::closingLine(float across) const {
    const float x = std::clamp((across - acrossMiddle) / halfWidth, -1.0f, 1.0f);
    const float middle = 0.5f * (top + bottom);
    return middle - CLOSED_LID_SAG * (middle - bottom) * (1 - x * x);
}

float EyeOpening::edge(float across, bool upper) const {
    const float x = std::clamp((across - acrossMiddle) / halfWidth, -1.0f, 1.0f);
    const float middle = 0.5f * (top + bottom);
    return middle + ((upper ? top : bottom) - middle) * std::sqrt(1 - x * x);
}

FaceRig faceRigOf(const HumanBody& body, int headBone) {
    FaceRig rig;
    const Mat4& head = body.bind[size_t(headBone)];
    auto place = [&](Vec3 layout) { return head.transformPoint(body.headPoint(layout)); };
    for (size_t side = 0; side < 2; ++side) {
        EyeOpening& eye = rig.eyes[side];
        const float outward = side ? -1.0f : 1.0f;
        eye.centre = body.eyeCentre[side];
        eye.radius = body.eyeRadius;
        eye.acrossMiddle = outward * 0.5f * (OPENING_OUTER_CORNER - OPENING_INNER_CORNER);
        eye.halfWidth = 0.5f * (OPENING_OUTER_CORNER + OPENING_INNER_CORNER);
        measureOpening(body.body, eye);
        if (eye.top - eye.bottom < 4.0f * DEGREES) return rig;
        rig.brows[side] = place({outward * LAYOUT_BROW.x, LAYOUT_BROW.y, LAYOUT_BROW.z});
    }
    rig.jawHinge = place(LAYOUT_JAW_HINGE);
    rig.mouth = place(LAYOUT_MOUTH);
    rig.mouthHalfWidth = LAYOUT_MOUTH_CORNER.x * body.sx;
    rig.headBone = headBone;
    return rig;
}

void bindFace(const FaceRig& rig, FacePart part, int firstFaceBone, MeshData& mesh) {
    if (!rig.active()) return;
    std::vector<FaceShare> shares;
    for (size_t i = 0; i < mesh.skin.size(); ++i) {
        const float head = headShare(mesh.skin[i], rig.headBone);
        if (head <= 0) continue;
        const Vec3 p = position(mesh.vertices[i]);
        shares.clear();
        if (part == FacePart::Eyes) shares.push_back({FACE_EYE_L + (p.x > 0 ? 0 : 1), 1.0f});
        if (part == FacePart::Skin || part == FacePart::Lashes) {
            const float reach = length(p - rig.eyes[p.x > 0 ? 0 : 1].centre);
            if (reach < 0.030f) addLidShares(rig, p, part == FacePart::Lashes, shares);
        }
        if (part == FacePart::Skin) addBrowShare(rig, p, shares);
        const Vec3 normal = unpackPackedVec3(mesh.vertices[i].normal);
        if (part == FacePart::Skin || part == FacePart::Beard) addMouthShares(rig, p, jawShare(rig, p, normal), shares);
        if (part == FacePart::Skin && insideMouth(rig, p, normal)) mesh.vertices[i].ao = MOUTH_INTERIOR_AO;
        if (!shares.empty()) mesh.skin[i] = handedOver(mesh.skin[i], rig.headBone, firstFaceBone, head, shares);
    }
}

void bindCarvedFace(const FaceRig& rig, int firstFaceBone, Vec3 p, float jawShare, bool brows, SkinInfluence& skin) {
    const float head = headShare(skin, rig.headBone);
    if (head <= 0) return;
    std::vector<FaceShare> shares;
    if (brows) addBrowShare(rig, p, shares);
    addMouthShares(rig, p, jawShare, shares);
    if (!shares.empty()) skin = handedOver(skin, rig.headBone, firstFaceBone, head, shares);
}

FacePose livingFace(float time, uint32_t seed, FaceMood mood, bool speaking) {
    FacePose face;
    if (mood == FaceMood::Dead) {
        face.blink = 0.92f, face.jaw = 0.30f;
        return face;
    }
    face.blink = blinkAt(time, seed);
    const Vec2 glance = glanceAt(time, seed);
    face.gazeYaw = glance.x, face.gazePitch = glance.y;
    switch (mood) {
        case FaceMood::Friendly: face.smile = 0.45f, face.browRaise = 0.15f, face.squint = 0.12f; break;
        case FaceMood::Fighting: face.frown = 0.75f, face.squint = 0.35f, face.gazeYaw *= 0.25f, face.gazePitch *= 0.25f; break;
        case FaceMood::Pain: face.frown = 1.0f, face.squint = 0.95f, face.jaw = 0.40f; break;
        case FaceMood::Calm:
        case FaceMood::Dead: break;
    }
    if (speaking) face.jaw = std::max(face.jaw, speakingJaw(time, seed)), face.browRaise += 0.25f * std::sin(time * 1.9f);
    return face;
}

void appendFaceBones(const FaceRig& rig, const FacePose& pose, const Mat4& head, std::vector<Mat4>& palette) {
    if (!rig.active()) return;
    const size_t first = palette.size();
    palette.resize(first + FACE_BONES, head);
    auto place = [&](int bone, const Mat4& motion) { palette[first + size_t(bone)] = head * motion; };
    const float upperShut = std::max(pose.blink, SQUINT_LOWERS_LID * pose.squint);
    const float lowerShut = std::max(pose.blink, SQUINT_RAISES_LOWER_LID * pose.squint);
    for (int side = 0; side < 2; ++side) {
        const float outward = side ? -1.0f : 1.0f;
        const EyeOpening& eye = rig.eyes[size_t(side)];
        const LidTravel travel = lidTravel(eye);
        const float follow = LID_FOLLOWS_GAZE * pose.gazePitch * (1.0f - upperShut);
        const auto lid = [&](float up, float shut) {
            const float clear = 1.0f + LID_CLEARANCE_WHEN_CLOSED * shut;
            return about(eye.centre, turned({1, 0, 0}, -up) * Mat4::scale({clear, clear, clear}));
        };
        place(FACE_UPPER_LID_L + side, lid(-UPPER_LID_OVERTRAVEL * travel.upper * upperShut + follow, upperShut));
        place(FACE_LOWER_LID_L + side, lid(travel.lower * lowerShut + 0.5f * follow, lowerShut));
        place(FACE_EYE_L + side, about(eye.centre, turned({0, 1, 0}, pose.gazeYaw) * turned({1, 0, 0}, -pose.gazePitch)));
        place(FACE_MOUTH_CORNER_L + side, Mat4::translate(Vec3{outward * SMILE_PULL.x, SMILE_PULL.y, SMILE_PULL.z} * pose.smile) *
                                              about(rig.jawHinge, turned({1, 0, 0}, 0.5f * LARGEST_JAW_ANGLE * pose.jaw)));
        const Vec3 brow{-outward * FROWN_PINCH * pose.frown, BROW_LIFT * pose.browRaise - FROWN_DROP * pose.frown, 0.0f};
        place(FACE_BROW_L + side, Mat4::translate(brow) * about(rig.brows[size_t(side)], turned({0, 0, 1}, outward * FROWN_TILT * pose.frown)));
    }
    place(FACE_JAW, about(rig.jawHinge, turned({1, 0, 0}, LARGEST_JAW_ANGLE * pose.jaw)));
}

}  // namespace game
