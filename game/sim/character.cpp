#include "game/sim/character.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace game {
using namespace mm;

namespace {
Quat rx(float a) { return Quat::axisAngle({1, 0, 0}, a); }
Quat ry(float a) { return Quat::axisAngle({0, 1, 0}, a); }
Quat rz(float a) { return Quat::axisAngle({0, 0, 1}, a); }
/** Positive = swing a hanging limb forward (towards +Z). */
Quat fwd(float a) { return rx(-a); }
float smooth(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
float lerpf(float a, float b, float t) { return a + (b - a) * t; }

/** Piecewise-smooth keyframe track over normalised time. */
float track(float t, std::initializer_list<std::pair<float, float>> keys) {
    auto it = keys.begin();
    auto prev = *it;
    if (t <= prev.first) return prev.second;
    for (++it; it != keys.end(); ++it) {
        if (t <= it->first) return lerpf(prev.second, it->second, smooth(prev.first, it->first, t));
        prev = *it;
    }
    return prev.second;
}
}  // namespace

const HumanoidRig& humanoidRig() {
    static const HumanoidRig rig = [] {
        HumanoidRig r;
        Skeleton& s = r.skel;
        r.pelvis = s.add("pelvis", -1, {0, 1.0f, 0});
        r.spine = s.add("spine", r.pelvis, {0, 0.12f, 0});
        r.chest = s.add("chest", r.spine, {0, 0.2f, 0});
        r.neck = s.add("neck", r.chest, {0, 0.24f, 0});
        r.head = s.add("head", r.neck, {0, 0.08f, 0});
        for (int side = 0; side < 2; ++side) {
            const float sx = side == 0 ? 1.0f : -1.0f;
            r.shoulder[size_t(side)] = s.add(side ? "shoulder_r" : "shoulder_l", r.chest, {0.19f * sx, 0.19f, 0});
            r.upperArm[size_t(side)] = s.add(side ? "upperarm_r" : "upperarm_l", r.shoulder[size_t(side)], {0.03f * sx, 0, 0});
            r.foreArm[size_t(side)] = s.add(side ? "forearm_r" : "forearm_l", r.upperArm[size_t(side)], {0, -0.29f, 0});
            r.hand[size_t(side)] = s.add(side ? "hand_r" : "hand_l", r.foreArm[size_t(side)], {0, -0.26f, 0});
            r.thigh[size_t(side)] = s.add(side ? "thigh_r" : "thigh_l", r.pelvis, {0.1f * sx, -0.05f, 0});
            r.shin[size_t(side)] = s.add(side ? "shin_r" : "shin_l", r.thigh[size_t(side)], {0, -r.thighLen, 0});
            r.foot[size_t(side)] = s.add(side ? "foot_r" : "foot_l", r.shin[size_t(side)], {0, -r.shinLen, 0});
        }
        return r;
    }();
    return rig;
}

float actionDuration(Action a) {
    switch (a) {
        case Action::Attack1: return 0.62f;
        case Action::Attack2: return 0.62f;
        case Action::Attack3: return 0.9f;
        case Action::Dodge: return 0.62f;
        case Action::Hit: return 0.38f;
        case Action::Death: return 1.2f;
        default: return 0;
    }
}

bool inHitWindow(Action a, float t) {
    if (a == Action::Attack1 || a == Action::Attack2) return t > 0.3f && t < 0.5f;
    if (a == Action::Attack3) return t > 0.42f && t < 0.58f;
    return false;
}

void HumanoidAnimator::evaluate(const CharacterState& s, const Ground& ground, Pose& p, Mat4& root) const {
    const HumanoidRig& r = humanoidRig();
    p = Pose(r.skel.size());
    const float speed = length(s.velocity);
    // airborne (jump or fall): tucked legs instead of the stride; a roll or death keeps its own legs
    const bool jump = s.airborne && s.action != Action::Dodge && s.action != Action::Death;
    const float moveK = jump ? 0.0f : smooth(0.1f, 1.2f, speed);
    const float runK = smooth(2.5f, 5.0f, speed);
    const float ph = s.walkPhase * 2 * PI;
    const float dur = actionDuration(s.action);
    const float t = dur > 0 ? std::clamp(s.actionTime / dur, 0.0f, 1.0f) : 0;

    // ---- legs: foot targets from the stride cycle along the actual movement (which may differ from the
    // facing: strafing / backpedalling while swinging), IK onto the terrain
    const float stride = std::clamp(speed * 0.36f, 0.0f, 1.25f);
    const float lift = 0.07f + 0.13f * runK;
    const float cy = std::cos(s.yaw), sy = std::sin(s.yaw);
    auto toWorld = [&](float lx, float lz) { return Vec2{s.pos.x + lx * cy + lz * sy, s.pos.z - lx * sy + lz * cy}; };
    const Vec2 dir = speed > 0.05f ? Vec2{s.velocity.x * cy - s.velocity.y * sy, s.velocity.x * sy + s.velocity.y * cy} * (1.0f / speed)
                                   : Vec2{0, 1};  // local movement direction (+Y forward, +X left)
    float footGround[2], footFwd[2], footSide[2], footLift[2];
    for (int side = 0; side < 2; ++side) {
        float phase = std::fmod(s.walkPhase + (side ? 0.5f : 0.0f), 1.0f);
        float f, up;
        if (phase < 0.6f) {  // stance: foot moves backwards on the ground
            f = lerpf(0.5f, -0.5f, phase / 0.6f) * stride;
            up = 0;
        } else {             // swing: forward through the air
            const float k = (phase - 0.6f) / 0.4f;
            f = lerpf(-0.5f, 0.5f, smooth(0, 1, k)) * stride;
            up = std::sin(k * PI) * lift * moveK;
        }
        const float lx = side == 0 ? 0.11f : -0.11f;
        const Vec2 w = toWorld(lx + dir.x * f, dir.y * f);
        footGround[side] = ground.height(w.x, w.y) - s.pos.y;   // terrain relative to the root
        footFwd[side] = dir.y * f;
        footSide[side] = dir.x * f;
        footLift[side] = up;
    }
    // pelvis: bob while moving, sink so that the lower foot can reach the ground
    const float bob = -std::abs(std::sin(ph)) * (0.03f + 0.04f * runK) * moveK;
    const float sink = std::min(0.0f, std::min(footGround[0], footGround[1]));
    float pelvisDrop = bob + sink - 0.03f * moveK - 0.06f * runK;

    // ---- actions shape the whole body
    float spinePitch = (0.06f * moveK + 0.16f * runK) * (0.35f + 0.65f * std::max(dir.y, 0.0f)), spineYaw = 0, chestYaw = 0, rootPitch = 0, rootRoll = 0;
    float armSwing = std::sin(ph) * (0.25f + 0.35f * runK) * moveK;
    // sword arm guard pose (right): upper arm forward, elbow bent, sword up/forward
    float rShoulderFwd = 0.35f, rShoulderOut = -0.15f, rElbow = 1.15f, rTwist = 0.0f;
    float lShoulderFwd = 0.1f + armSwing, lShoulderOut = 0.12f, lElbow = 0.35f + 0.5f * runK;
    // swings are layered over the locomotion: they drive spine, arms and sword while the legs keep the
    // stride, blending in and out over 0.08 s (a combo passes through the guard pose between swings)
    float* const upper[] = {&spinePitch, &chestYaw, &rShoulderFwd, &rShoulderOut, &rElbow, &rTwist, &lShoulderFwd, &lElbow, &pelvisDrop};
    float base[std::size(upper)];
    for (size_t i = 0; i < std::size(upper); ++i) base[i] = *upper[i];
    const bool swing = s.action == Action::Attack1 || s.action == Action::Attack2 || s.action == Action::Attack3;
    const float swingW = swing ? smooth(0.0f, 0.08f, s.actionTime) * (1.0f - smooth(dur - 0.08f, dur, s.actionTime)) : 0.0f;
    switch (s.action) {
        case Action::Attack1:  // forehand slash, right -> left
            chestYaw = track(t, {{0.0f, 0.0f}, {0.28f, -0.75f}, {0.45f, 0.65f}, {0.7f, 0.4f}, {1.0f, 0.0f}});
            rShoulderFwd = track(t, {{0.0f, 0.35f}, {0.28f, 1.2f}, {0.45f, 1.45f}, {1.0f, 0.35f}});
            rShoulderOut = track(t, {{0.0f, -0.15f}, {0.28f, -1.25f}, {0.45f, 0.35f}, {0.7f, 0.5f}, {1.0f, -0.15f}});
            rElbow = track(t, {{0.0f, 1.15f}, {0.28f, 1.5f}, {0.45f, 0.25f}, {1.0f, 1.15f}});
            spinePitch += track(t, {{0.0f, 0.0f}, {0.45f, 0.18f}, {1.0f, 0.0f}});
            break;
        case Action::Attack2:  // backhand, left -> right
            chestYaw = track(t, {{0.0f, 0.4f}, {0.28f, 0.8f}, {0.45f, -0.6f}, {0.7f, -0.35f}, {1.0f, 0.0f}});
            rShoulderFwd = track(t, {{0.0f, 0.5f}, {0.28f, 1.3f}, {0.45f, 1.4f}, {1.0f, 0.35f}});
            rShoulderOut = track(t, {{0.0f, 0.4f}, {0.28f, 0.8f}, {0.45f, -1.1f}, {0.7f, -0.9f}, {1.0f, -0.15f}});
            rElbow = track(t, {{0.0f, 1.0f}, {0.28f, 1.7f}, {0.45f, 0.2f}, {1.0f, 1.15f}});
            rTwist = track(t, {{0.0f, 0.0f}, {0.3f, 1.2f}, {0.6f, 1.2f}, {1.0f, 0.0f}});
            spinePitch += track(t, {{0.0f, 0.0f}, {0.45f, 0.15f}, {1.0f, 0.0f}});
            break;
        case Action::Attack3:  // overhead chop
            rShoulderFwd = track(t, {{0.0f, 0.35f}, {0.38f, 3.0f}, {0.52f, 0.9f}, {0.75f, 0.7f}, {1.0f, 0.35f}});
            rShoulderOut = track(t, {{0.0f, -0.15f}, {0.38f, -0.3f}, {0.52f, -0.05f}, {1.0f, -0.15f}});
            rElbow = track(t, {{0.0f, 1.15f}, {0.38f, 1.6f}, {0.52f, 0.15f}, {0.75f, 0.3f}, {1.0f, 1.15f}});
            lShoulderFwd = track(t, {{0.0f, 0.1f}, {0.38f, 2.6f}, {0.52f, 0.8f}, {1.0f, 0.1f}});
            lElbow = track(t, {{0.0f, 0.35f}, {0.38f, 1.4f}, {0.52f, 0.3f}, {1.0f, 0.35f}});
            spinePitch += track(t, {{0.0f, 0.0f}, {0.38f, -0.25f}, {0.55f, 0.45f}, {0.8f, 0.3f}, {1.0f, 0.0f}});
            pelvisDrop += track(t, {{0.0f, 0.0f}, {0.55f, -0.12f}, {1.0f, 0.0f}});
            break;
        case Action::Dodge:    // forward roll around the pelvis
            rootPitch = smooth(0.05f, 0.85f, t) * 2 * PI;
            pelvisDrop -= std::sin(t * PI) * 0.45f;
            spinePitch += std::sin(t * PI) * 0.9f;
            rShoulderFwd = lShoulderFwd = 0.9f * std::sin(t * PI) + 0.3f;
            rElbow = lElbow = 1.4f;
            break;
        case Action::Hit:
            spinePitch -= std::sin(t * PI) * 0.35f;
            chestYaw += std::sin(t * PI) * 0.2f;
            rShoulderFwd -= std::sin(t * PI) * 0.4f;
            break;
        case Action::Death:
            rootPitch = -smooth(0.0f, 0.7f, t) * (PI / 2 - 0.08f);
            rootRoll = smooth(0.2f, 0.8f, t) * 0.15f;
            pelvisDrop -= smooth(0.0f, 0.7f, t) * 0.75f;
            rShoulderFwd = lerpf(rShoulderFwd, 1.6f, smooth(0.0f, 0.6f, t));
            lShoulderFwd = lerpf(lShoulderFwd, 1.4f, smooth(0.0f, 0.6f, t));
            rShoulderOut = lerpf(rShoulderOut, -0.9f, t);
            lShoulderOut = lerpf(lShoulderOut, 0.9f, t);
            rElbow = lElbow = 0.2f;
            break;
        default: break;
    }
    if (swing)
        for (size_t i = 0; i < std::size(upper); ++i) *upper[i] = lerpf(base[i], *upper[i], swingW);
    // jump: knees pull up towards the apex and stretch again for the landing, free arm lifts for balance
    float tuck = 0;
    if (jump) {
        tuck = 1.0f - 0.45f * std::clamp(std::abs(s.vertVel) / 7.0f, 0.0f, 1.0f);
        pelvisDrop = -0.04f * tuck;  // no terrain under the feet to sink towards
        spinePitch += 0.1f * tuck;
        lShoulderFwd = lerpf(lShoulderFwd, 0.75f, 0.8f);
        lShoulderOut = 0.55f;
        lElbow = 0.9f;
        if (s.action == Action::None) rShoulderOut -= 0.3f, rShoulderFwd += 0.25f;
    }
    // guard: raise the sword across the body
    if (s.blocking > 0 && s.action == Action::None) {
        rShoulderFwd = lerpf(rShoulderFwd, 1.3f, s.blocking);
        rShoulderOut = lerpf(rShoulderOut, 0.6f, s.blocking);
        rElbow = lerpf(rElbow, 1.5f, s.blocking);
        rTwist = lerpf(rTwist, 1.4f, s.blocking);
    }
    const float breathe = std::sin(s.time * 1.9f) * 0.015f * (1 - moveK);

    p.rootOffset = {0, pelvisDrop, 0};
    p.rotation[size_t(r.pelvis)] = ry(std::sin(ph) * 0.12f * moveK + chestYaw * 0.3f) * rx(rootPitch) * rz(rootRoll);
    p.rotation[size_t(r.spine)] = rx(spinePitch * 0.5f + breathe) * ry(spineYaw - std::sin(ph) * 0.08f * moveK + chestYaw * 0.35f);
    p.rotation[size_t(r.chest)] = rx(spinePitch * 0.5f + breathe) * ry(chestYaw * 0.35f - std::sin(ph) * 0.1f * moveK);
    p.rotation[size_t(r.neck)] = rx(-spinePitch * 0.6f) * ry(-chestYaw * 0.4f);
    p.rotation[size_t(r.head)] = rx(-spinePitch * 0.3f);

    // arms ([0] left, [1] right)
    p.rotation[size_t(r.upperArm[0])] = rz(lShoulderOut) * fwd(lShoulderFwd);
    p.rotation[size_t(r.foreArm[0])] = fwd(lElbow);
    p.rotation[size_t(r.upperArm[1])] = rz(rShoulderOut) * fwd(rShoulderFwd - armSwing * 0.3f * (1.0f - swingW)) * ry(rTwist);
    p.rotation[size_t(r.foreArm[1])] = fwd(rElbow);
    p.rotation[size_t(r.hand[1])] = fwd(-0.35f);

    // legs via IK (in the pelvis-yaw-free leg plane); skip IK while rolling / dead / airborne
    const bool ik = s.action != Action::Dodge && s.action != Action::Death && !jump;
    for (int side = 0; side < 2; ++side) {
        float hipA, knee, roll = 0;
        if (jump) {  // left leg leads higher
            hipA = 0.15f + (side == 0 ? 0.85f : 0.45f) * tuck;
            knee = 0.25f + (side == 0 ? 1.35f : 0.95f) * tuck;
        } else if (ik) {
            const float down = r.hipHeight + pelvisDrop - (footGround[side] + footLift[side]) - 0.08f;
            roll = std::atan2(footSide[side], down);  // sideways step: swing the leg out of the sagittal plane
            twoBoneIK(r.thighLen, r.shinLen, {footFwd[side], std::sqrt(down * down + footSide[side] * footSide[side])}, hipA, knee);
            hipA -= spinePitch * 0.15f;
        } else {
            hipA = s.action == Action::Dodge ? 1.6f * std::sin(t * PI) : 0.3f;
            knee = s.action == Action::Dodge ? 2.0f * std::sin(t * PI) : 0.2f;
        }
        p.rotation[size_t(r.thigh[size_t(side)])] = rz(roll) * fwd(hipA);
        p.rotation[size_t(r.shin[size_t(side)])] = rx(knee);
        p.rotation[size_t(r.foot[size_t(side)])] = rx(hipA - knee) * rz(-roll);  // keep the sole level
    }
    root = Mat4::translate(s.pos) * Mat4::rotate(ry(s.yaw)) * Mat4::scale({s.scale, s.scale, s.scale});
}

}  // namespace game
