#include "game/sim/npc_anim.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/sim/anim_layers.hpp"

namespace game {
using namespace mm;

namespace {
Quat rx(float a) { return Quat::axisAngle({1, 0, 0}, a); }
Quat ry(float a) { return Quat::axisAngle({0, 1, 0}, a); }
Quat rz(float a) { return Quat::axisAngle({0, 0, 1}, a); }
Quat fwd(float a) { return rx(-a); }  // swing a hanging limb forward
float smooth(float a, float b, float x) { return smoothRange(a, b, x); }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
}  // namespace

void evaluateNpcPose(const NpcPoseInput& s, Pose& p, Mat4& root) {
    const HumanoidRig& r = humanoidRig();
    p.rotation.assign(r.skel.size(), Quat{});  // reuses the caller's storage (no per-frame allocation)
    p.rootOffset = {};
    const SpeciesStyle& st = speciesStyle(s.species);
    const float invScale = 1.0f / std::max(0.3f, s.scale);  // the pose is scaled with the root: plant feet in world metres
    const float seedPh = float(s.seed % 1000) * 0.00628f;
    const float speed = s.speed;
    const float moveK = smooth(0.08f, 0.6f, speed);
    const float runK = smooth(2.2f, 3.6f, speed);
    const float ph = s.walkPhase * 2 * PI;
    const float t = s.time + seedPh;

    // ---- idle layer (shared with the combatants), varied per NPC by its seed; only standing NPCs fidget
    IdleInput ii;
    ii.seed = s.seed;
    ii.species = s.species;
    ii.time = s.time;
    ii.stillClock = s.time + 600.0f * float(hashToFloat(hashU32(s.seed ^ 0x1d1eu)));  // a crowd never fidgets in sync
    ii.weight = 1.0f - moveK;
    ii.variants = s.posture == NpcPosture::Stand;
    ii.look = s.posture == NpcPosture::Stand || s.posture == NpcPosture::Sit;
    switch (s.posture) {
        case NpcPosture::Stand: case NpcPosture::Sit: case NpcPosture::Look: break;
        case NpcPosture::Fight: ii.combat = 1; break;
        case NpcPosture::Down: ii.weight = 0; break;
        default: ii.weight *= 0.5f; break;  // busy postures: just breathing and a little sway
    }
    const IdlePose id = idleLayer(ii);
    const float headFree = 1.0f - smooth(0.05f, 0.3f, std::abs(s.headYaw));  // the sim turns the head: no glances

    // ---- legs: planted feet. The sim advances walkPhase by speed / (2 * step), so during the stance
    // part of the cycle the body moves stanceFrac * 2 * step: that is exactly how far the foot slides back.
    const float stanceFrac = lerpf(0.6f, 0.3f, runK);  // running: short ground contact, a flight phase
    const float stride = 2.0f * npcStepLength(speed) * stanceFrac * moveK * invScale;
    const float lift = (0.08f + 0.14f * runK) * moveK;
    const float cy = std::cos(s.yaw), sy = std::sin(s.yaw);
    const bool sideFeet = s.posture != NpcPosture::Sit;
    float footGround[2] = {0, 0}, footFwd[2], footSide[2], footLift[2], footPitch[2];
    for (int side = 0; side < 2; ++side) {
        const float phase = std::fmod(s.walkPhase + (side ? 0.5f : 0.0f), 1.0f);
        float f, up = 0, pitch;
        if (phase < stanceFrac) {
            f = lerpf(0.5f, -0.5f, phase / stanceFrac) * stride;
            pitch = 0.4f * smooth(0.65f, 1.0f, phase / stanceFrac);
        } else {
            const float k = (phase - stanceFrac) / (1.0f - stanceFrac);
            f = lerpf(-0.5f, 0.5f, smooth(0, 1, k)) * stride;
            up = std::sin(k * PI) * lift;
            pitch = 0.4f * (1.0f - smooth(0.0f, 0.35f, k)) - 0.2f * bump(0.5f, 0.85f, 0.95f, 1.0f, k);
        }
        const float lx = (side == 0 ? 0.1f : -0.1f) + (sideFeet ? id.footSide[side] : 0.0f);
        f += sideFeet ? id.footFwd[side] : 0.0f;
        up += sideFeet ? id.footLift[side] : 0.0f;
        if (s.ground) {
            const float wf = f * s.scale, wl = lx * s.scale;
            const float wx = s.pos.x + wl * cy + wf * sy, wz = s.pos.z - wl * sy + wf * cy;
            footGround[side] = (s.ground->height(wx, wz, s.pos.y) - s.pos.y) * invScale;
        }
        footFwd[side] = f;
        footSide[side] = lx;
        footLift[side] = up;
        footPitch[side] = pitch * moveK;
    }
    // bob: high over the stance leg when walking, low at mid-stance when running
    const float mid = 4 * PI * (s.walkPhase - stanceFrac * 0.5f);
    const float bob = lerpf((std::cos(mid) - 1.0f) * 0.5f * 0.03f, -(1.0f + std::cos(mid)) * 0.5f * 0.05f, runK) * moveK * st.bounce;
    float pelvisDrop = bob + std::min(0.0f, std::min(footGround[0], footGround[1])) - 0.02f * moveK - 0.03f * runK - id.crouch;

    float spinePitch = 0.03f + 0.04f * moveK + 0.2f * runK + st.hunch, chestYaw = 0, rootPitch = 0, headPitch = 0;
    float headYaw = s.headYaw;
    // arms: relaxed, swinging against the legs (right arm forward with the left leg)
    const float swing = -std::cos(ph - 0.3f) * (0.26f + 0.42f * runK) * moveK * st.armSwing;
    float lFwd = swing + 0.05f, rFwd = -swing + 0.05f, lOut = 0.1f, rOut = -0.1f;
    float lElbow = 0.15f + 0.25f * moveK + 1.1f * runK, rElbow = lElbow;
    bool sitting = false, lying = false;
    float crouch = 0;
    switch (s.posture) {
        case NpcPosture::Sit:
            sitting = true;
            spinePitch = 0.12f + 0.05f * std::sin(t * 0.4f) + st.hunch;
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
            spinePitch = 0.02f + st.hunch;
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
            break;
        case NpcPosture::Down:
            lying = true;
            break;
        case NpcPosture::Hammer: {
            const float beat = s.postureTime / HAMMER_BEAT - std::floor(s.postureTime / HAMMER_BEAT);
            const float raised = smooth(0.0f, 0.45f, beat) * (1.0f - smooth(0.5f, HAMMER_LANDS, beat));
            rFwd = lerpf(0.75f, 2.35f, raised), rElbow = lerpf(0.45f, 1.5f, raised), rOut = -0.12f;
            lFwd = 0.8f, lElbow = 0.7f, lOut = 0.18f;
            spinePitch = lerpf(0.42f, 0.2f, raised) + st.hunch;
            chestYaw = lerpf(0.12f, -0.18f, raised);
            headPitch = 0.22f;
            crouch = 0.1f;
            break;
        }
        case NpcPosture::Look:
            headYaw += std::sin(t * 0.55f) * 0.7f;
            break;
        default: break;
    }
    // idle offsets on top of the posture
    spinePitch += id.spinePitch;
    chestYaw += id.chestYaw;
    headYaw += id.headYaw * headFree;
    headPitch += id.headPitch * headFree;
    lFwd += id.lFwd, lOut += id.lOut, lElbow += id.lElbow;
    rFwd += id.rFwd, rOut += id.rOut, rElbow += id.rElbow;
    pelvisDrop -= crouch;
    // hips sway over the stance leg while walking
    const float stanceSway = std::cos(2 * PI * (s.walkPhase - stanceFrac * 0.5f)) * moveK * st.sway;
    p.rootOffset = {id.hipShift + 0.02f * (1.0f - 0.6f * runK) * stanceSway, pelvisDrop, 0};
    // counter-rotation: the hips turn with the forward leg, the shoulders against them
    const float hipYawA = (0.11f + 0.07f * runK) * moveK * st.sway, shoulderA = (0.08f + 0.08f * runK) * moveK * st.sway;
    const Quat pelvisQ = ry(-std::cos(ph) * hipYawA + chestYaw * 0.3f) * rx(rootPitch) * rz(0.04f * stanceSway + id.hipRoll);
    p.rotation[size_t(r.pelvis)] = pelvisQ;
    p.rotation[size_t(r.spine)] = rx(spinePitch * 0.5f) * ry(std::cos(ph) * hipYawA * 0.5f + chestYaw * 0.35f) * rz(id.spineRoll * 0.5f);
    p.rotation[size_t(r.chest)] = rx(spinePitch * 0.5f) * ry(chestYaw * 0.35f + std::cos(ph) * (hipYawA * 0.5f + shoulderA)) * rz(id.spineRoll * 0.5f);
    const float hy = std::clamp(headYaw, -1.2f, 1.2f);
    p.rotation[size_t(r.neck)] = rx(-spinePitch * 0.6f + headPitch * 0.4f) * ry(hy * 0.4f - chestYaw * 0.4f) * rz(id.headRoll * 0.4f);
    p.rotation[size_t(r.head)] = rx(-spinePitch * 0.3f + headPitch * 0.6f) * ry(hy * 0.6f) * rz(id.headRoll * 0.6f);
    p.rotation[size_t(r.shoulder[0])] = rz(-id.shoulderDrop);
    p.rotation[size_t(r.shoulder[1])] = rz(id.shoulderDrop);
    p.rotation[size_t(r.upperArm[0])] = rz(lOut + id.shoulderDrop) * fwd(lFwd);
    p.rotation[size_t(r.foreArm[0])] = fwd(lElbow);
    p.rotation[size_t(r.upperArm[1])] = rz(rOut - id.shoulderDrop) * fwd(rFwd);
    p.rotation[size_t(r.foreArm[1])] = fwd(rElbow);
    p.rotation[size_t(r.hand[1])] = fwd(-0.2f);

    const Vec3 pelvisPos = r.skel.bones()[size_t(r.pelvis)].offset + p.rootOffset;
    for (int side = 0; side < 2; ++side) {
        const size_t si = size_t(side);
        if (sitting) {  // thighs on the seat, shins down to the ground
            p.rootOffset.y = -(r.hipHeight - 0.5f);
            const float hipA = 1.5f + spinePitch * 0.3f, knee = 1.45f + (side ? 0.1f : -0.05f);
            p.rotation[size_t(r.thigh[si])] = fwd(hipA);
            p.rotation[size_t(r.shin[si])] = rx(knee);
            p.rotation[size_t(r.foot[si])] = rx(hipA - knee);
        } else if (lying) {
            p.rotation[size_t(r.thigh[si])] = fwd(0.1f);
            p.rotation[size_t(r.shin[si])] = rx(0.15f);
            p.rotation[size_t(r.foot[si])] = rx(-0.05f);
        } else {
            const Vec3 ankle{footSide[side], footGround[side] + footLift[side] + 0.08f, footFwd[side] + crouch * 0.35f};
            const LegPose leg = solveLeg(r, side, pelvisQ, pelvisPos, ankle, footPitch[side]);
            p.rotation[size_t(r.thigh[si])] = leg.thigh;
            p.rotation[size_t(r.shin[si])] = leg.shin;
            p.rotation[size_t(r.foot[si])] = leg.foot;
        }
    }
    if (lying) {
        p.rootOffset = {0, -0.8f, 0};
        p.rotation[size_t(r.pelvis)] = rx(-(PI / 2 - 0.08f)) * rz(0.12f);
    }
    root = Mat4::translate(s.pos) * Mat4::rotate(ry(s.yaw)) * Mat4::scale({s.scale, s.scale, s.scale});
}

}  // namespace game
