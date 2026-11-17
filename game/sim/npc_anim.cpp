#include "game/sim/npc_anim.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {
Quat rx(float a) { return Quat::axisAngle({1, 0, 0}, a); }
Quat ry(float a) { return Quat::axisAngle({0, 1, 0}, a); }
Quat rz(float a) { return Quat::axisAngle({0, 0, 1}, a); }
Quat fwd(float a) { return rx(-a); }  // swing a hanging limb forward
float smooth(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
}  // namespace

void evaluateNpcPose(const NpcPoseInput& s, Pose& p, Mat4& root) {
    const HumanoidRig& r = humanoidRig();
    p.rotation.assign(r.skel.size(), Quat{});  // reuses the caller's storage (no per-frame allocation)
    p.rootOffset = {};
    const float invScale = 1.0f / std::max(0.3f, s.scale);  // the pose is scaled with the root: plant feet in world metres
    const float seedPh = float(s.seed % 1000) * 0.00628f;
    const float speed = s.speed;
    const float moveK = smooth(0.08f, 0.6f, speed);
    const float runK = smooth(2.2f, 3.6f, speed);
    const float ph = s.walkPhase * 2 * PI;
    const float t = s.time + seedPh;

    // ---- legs: planted feet. The sim advances walkPhase by speed / (2 * step), so during the stance
    // part of the cycle the body moves stanceFrac * 2 * step: that is exactly how far the foot slides back.
    const float stanceFrac = lerpf(0.6f, 0.3f, runK);  // running: short ground contact, a flight phase
    const float stride = 2.0f * npcStepLength(speed) * stanceFrac * moveK * invScale;
    const float lift = (0.08f + 0.12f * runK) * moveK;
    const float cy = std::cos(s.yaw), sy = std::sin(s.yaw);
    float footGround[2] = {0, 0}, footFwd[2], footLift[2];
    for (int side = 0; side < 2; ++side) {
        const float phase = std::fmod(s.walkPhase + (side ? 0.5f : 0.0f), 1.0f);
        float f, up = 0;
        if (phase < stanceFrac) {
            f = lerpf(0.5f, -0.5f, phase / stanceFrac) * stride;
        } else {
            const float k = (phase - stanceFrac) / (1.0f - stanceFrac);
            f = lerpf(-0.5f, 0.5f, smooth(0, 1, k)) * stride;
            up = std::sin(k * PI) * lift;
        }
        const float lx = side == 0 ? 0.1f : -0.1f;
        if (s.ground) {
            const float wf = f * s.scale, wl = lx * s.scale;
            const float wx = s.pos.x + wl * cy + wf * sy, wz = s.pos.z - wl * sy + wf * cy;
            footGround[side] = (s.ground->height(wx, wz) - s.pos.y) * invScale;
        }
        footFwd[side] = f;
        footLift[side] = up;
    }
    const float bob = -std::abs(std::sin(ph)) * (0.025f + 0.02f * runK) * moveK;
    float pelvisDrop = bob + std::min(0.0f, std::min(footGround[0], footGround[1])) - 0.02f * moveK - 0.03f * runK;
    const float breathe = std::sin(t * 1.7f) * 0.012f;

    float spinePitch = 0.03f + 0.04f * moveK + 0.2f * runK, chestYaw = 0, rootPitch = 0, headPitch = 0;
    float headYaw = s.headYaw;
    // arms: relaxed, swinging against the legs (right arm forward with the left leg)
    const float swing = std::cos(ph) * (0.22f + 0.4f * runK) * moveK;
    float lFwd = -swing + 0.05f, rFwd = swing + 0.05f, lOut = 0.1f, rOut = -0.1f;
    float lElbow = 0.15f + 0.2f * moveK + 1.1f * runK, rElbow = lElbow;
    bool sitting = false, lying = false;
    float crouch = 0;
    switch (s.posture) {
        case NpcPosture::Sit:
            sitting = true;
            spinePitch = 0.12f + 0.05f * std::sin(t * 0.4f);
            lFwd = rFwd = 0.55f, lElbow = rElbow = 0.95f;
            lOut = 0.15f, rOut = -0.15f;
            headPitch = 0.08f;
            break;
        case NpcPosture::Vend: {  // calling out wares: alternate raised arms, turning the torso
            const float k = std::sin(t * 1.1f);
            chestYaw = 0.25f * k;
            rFwd = lerpf(0.3f, 1.6f, smooth(0.2f, 0.9f, k)), rElbow = lerpf(0.4f, 1.3f, smooth(0.2f, 0.9f, k));
            lFwd = lerpf(0.3f, 1.2f, smooth(0.2f, 0.9f, -k)), lElbow = 0.9f;
            headYaw += chestYaw * 0.6f;
            spinePitch = 0.02f;
            break;
        }
        case NpcPosture::Carry:  // a crate held in front of the chest
            lFwd = rFwd = 0.85f, lElbow = rElbow = 1.25f, lOut = 0.28f, rOut = -0.28f;
            spinePitch -= 0.06f;
            break;
        case NpcPosture::Cower:
            crouch = 0.3f;
            spinePitch = 0.55f;
            lFwd = rFwd = 2.3f, lElbow = rElbow = 1.9f, lOut = 0.3f, rOut = -0.3f;
            headPitch = 0.3f;
            break;
        case NpcPosture::Wave: {
            const float k = smooth(0.0f, 0.3f, s.postureTime) * (1.0f - smooth(1.6f, 2.0f, s.postureTime));
            rOut = lerpf(rOut, -2.2f, k), rFwd = lerpf(rFwd, 0.3f, k), rElbow = lerpf(rElbow, 0.5f + 0.35f * std::sin(t * 9.0f), k);
            break;
        }
        case NpcPosture::LampPole: {  // lantern staff raised to the lamp, looking up
            const float k = smooth(0.0f, 0.5f, s.postureTime) * (1.0f - smooth(2.1f, 2.6f, s.postureTime));
            rFwd = lerpf(rFwd, 2.5f, k), rElbow = lerpf(rElbow, 0.25f, k);
            lFwd = lerpf(lFwd, 1.9f, k), lElbow = lerpf(lElbow, 0.6f, k);
            headPitch = -0.45f * k, spinePitch -= 0.12f * k;
            break;
        }
        case NpcPosture::Fight:  // guard stance (the combat sim's animator takes over when an actor exists)
            rFwd = 0.35f, rOut = -0.15f, rElbow = 1.15f, lFwd = 0.4f, lElbow = 0.9f;
            crouch = 0.05f;
            break;
        case NpcPosture::Down:
            lying = true;
            break;
        case NpcPosture::Look:
            headYaw += std::sin(t * 0.55f) * 0.7f;
            break;
        default: break;
    }
    // idle weight shift
    const float sway = std::sin(t * 0.35f) * 0.04f * (1.0f - moveK);
    pelvisDrop -= crouch;
    p.rootOffset = {sway * 0.3f, pelvisDrop, 0};
    p.rotation[size_t(r.pelvis)] = ry(std::sin(ph) * 0.1f * moveK + chestYaw * 0.3f) * rx(rootPitch) * rz(sway);
    p.rotation[size_t(r.spine)] = rx(spinePitch * 0.5f + breathe) * ry(-std::sin(ph) * 0.07f * moveK + chestYaw * 0.35f) * rz(-sway * 0.6f);
    p.rotation[size_t(r.chest)] = rx(spinePitch * 0.5f + breathe) * ry(chestYaw * 0.35f - std::sin(ph) * 0.08f * moveK);
    const float hy = std::clamp(headYaw, -1.2f, 1.2f);
    p.rotation[size_t(r.neck)] = rx(-spinePitch * 0.6f + headPitch * 0.4f) * ry(hy * 0.4f - chestYaw * 0.4f);
    p.rotation[size_t(r.head)] = rx(-spinePitch * 0.3f + headPitch * 0.6f) * ry(hy * 0.6f);
    p.rotation[size_t(r.upperArm[0])] = rz(lOut) * fwd(lFwd);
    p.rotation[size_t(r.foreArm[0])] = fwd(lElbow);
    p.rotation[size_t(r.upperArm[1])] = rz(rOut) * fwd(rFwd);
    p.rotation[size_t(r.foreArm[1])] = fwd(rElbow);
    p.rotation[size_t(r.hand[1])] = fwd(-0.2f);

    for (int side = 0; side < 2; ++side) {
        float hipA, knee;
        if (sitting) {  // thighs on the seat, shins down to the ground
            p.rootOffset.y = -(r.hipHeight - 0.5f);
            hipA = 1.5f + spinePitch * 0.3f;
            knee = 1.45f + (side ? 0.1f : -0.05f);
        } else if (lying) {
            hipA = 0.1f, knee = 0.15f;
        } else {
            const float down = r.hipHeight + pelvisDrop - (footGround[side] + footLift[side]) - 0.08f;
            twoBoneIK(r.thighLen, r.shinLen, {footFwd[side] + crouch * 0.35f, down}, hipA, knee);
            hipA -= spinePitch * 0.15f;
        }
        p.rotation[size_t(r.thigh[size_t(side)])] = fwd(hipA);
        p.rotation[size_t(r.shin[size_t(side)])] = rx(knee);
        p.rotation[size_t(r.foot[size_t(side)])] = rx(hipA - knee);
    }
    if (lying) {
        p.rootOffset = {0, -0.8f, 0};
        p.rotation[size_t(r.pelvis)] = rx(-(PI / 2 - 0.08f)) * rz(0.12f);
    }
    root = Mat4::translate(s.pos) * Mat4::rotate(ry(s.yaw)) * Mat4::scale({s.scale, s.scale, s.scale});
}

}  // namespace game
