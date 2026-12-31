#include "game/sim/npc_anim.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/sim/anim_layers.hpp"
#include "game/sim/loose_body.hpp"
#include "game/sim/npc_body.hpp"

namespace game {
using namespace mm;

namespace {
Quat rx(float a) { return Quat::axisAngle({1, 0, 0}, a); }
Quat ry(float a) { return Quat::axisAngle({0, 1, 0}, a); }
Quat rz(float a) { return Quat::axisAngle({0, 0, 1}, a); }
Quat fwd(float a) { return rx(-a); }  // swing a hanging limb forward
float smooth(float a, float b, float x) { return smoothRange(a, b, x); }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }

constexpr float ADJUST_EVERY = 6.5f, ADJUST_SECONDS = 1.3f, PEEK_EVERY = 5.0f, SHADE_EVERY = 11.0f, SHADE_SECONDS = 3.4f;

float nowAndThen(float t, float every, float seconds) {
    const float at = std::fmod(t, every);
    return bump(0.0f, 0.35f * seconds, 0.6f * seconds, seconds, at);
}

float swayAt(float t, float rate) { return 0.65f * std::sin(t * rate) + 0.35f * std::sin(t * rate * 1.73f + 1.1f); }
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
        default: ii.weight *= 0.8f; break;
    }
    const IdlePose id = idleLayer(ii);
    const TownBody body = townBodyOf(s, moveK, runK);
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
        float lx = (side == 0 ? 0.1f : -0.1f) + (sideFeet ? id.footSide[side] : 0.0f);
        f += sideFeet ? id.footFwd[side] : 0.0f;
        const float stands = body.active ? 1.0f - moveK : 0.0f;
        const ClipFoot& keyed = body.feet[size_t(side)];
        up += sideFeet ? id.footLift[side] : 0.0f;
        lx += (keyed.x - (side == 0 ? 0.1f : -0.1f)) * stands;
        f += keyed.z * stands;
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
    float crouch = 0, spineRoll = 0, hipShift = 0, lyingRoll = 0;
    const float still = 1.0f - moveK, breath = std::sin(t * 1.7f), lateBreath = std::sin((t - 0.35f) * 1.7f);
    std::array<float, 2> shoulderUp{0.035f * breath, 0.035f * breath}, wrist{0.05f * lateBreath, 0.05f * lateBreath}, sitKnee{0, 0};
    const float handLag = -std::cos(ph - 0.95f) * (0.22f + 0.18f * runK) * moveK;
    wrist[0] += 0.12f + handLag, wrist[1] += 0.12f - handLag;
    lFwd += (0.07f * swayAt(t, 0.9f) + 0.045f * lateBreath) * still, rFwd += (0.07f * swayAt(t + 3.0f, 0.8f) + 0.045f * lateBreath) * still;
    spineRoll = 0.035f * swayAt(t + 1.0f, 0.75f) * still, spinePitch -= 0.022f * breath * still;
    lElbow += 0.08f * swayAt(t + 1.4f, 1.0f) * still, rElbow += 0.08f * swayAt(t + 5.0f, 0.92f) * still;
    switch (s.posture) {
        case NpcPosture::Sit:
            sitting = true;
            spinePitch = 0.12f + 0.05f * std::sin(t * 0.4f) + st.hunch;
            lFwd = rFwd = 0.55f, lElbow = rElbow = 0.95f;
            lOut = 0.15f, rOut = -0.15f;
            headPitch = 0.08f + 0.10f * swayAt(t, 0.33f);
            chestYaw = 0.10f * swayAt(t, 0.45f), spineRoll = 0.06f * swayAt(t + 2.0f, 0.38f);
            rFwd += 0.16f * nowAndThen(t, ADJUST_EVERY, 2.4f), rElbow += (0.55f + 0.18f * std::sin(t * 5.0f)) * nowAndThen(t, ADJUST_EVERY, 2.4f);
            lElbow += 0.12f * swayAt(t + 1.0f, 0.6f);
            sitKnee = {0.10f * swayAt(t, 0.55f), 0.16f * std::max(0.0f, std::sin(t * 6.5f)) * nowAndThen(t + 3.0f, 9.0f, 3.0f)};
            break;
        case NpcPosture::Vend: {  // calling out wares: alternate raised arms, turning the torso
            const float k = std::sin(t * 1.1f), early = std::sin(t * 1.1f + 0.35f), beat = std::sin(t * 5.2f);
            chestYaw = 0.28f * early, spineRoll = -0.06f * k, hipShift = 0.03f * early;
            rFwd = lerpf(0.3f, 1.6f, smooth(0.1f, 0.9f, k)), rElbow = lerpf(0.4f, 1.3f, smooth(0.2f, 0.95f, std::sin(t * 1.1f - 0.25f))) + 0.12f * beat * smooth(0.4f, 0.9f, k);
            lFwd = lerpf(0.3f, 1.2f, smooth(0.1f, 0.9f, -k)), lElbow = 0.9f + 0.14f * beat * smooth(0.4f, 0.9f, -k);
            shoulderUp[1] += 0.14f * smooth(0.0f, 0.9f, k), shoulderUp[0] += 0.10f * smooth(0.0f, 0.9f, -k);
            wrist[1] -= 0.35f * smooth(0.3f, 0.9f, k), wrist[0] -= 0.30f * smooth(0.3f, 0.9f, -k);
            headYaw += chestYaw * 0.6f;
            spinePitch = 0.02f + st.hunch;
            break;
        }
        case NpcPosture::Carry:  // a crate held in front of the chest
            lFwd = rFwd = 0.85f, lElbow = rElbow = 1.25f, lOut = 0.28f, rOut = -0.28f;
            spinePitch -= 0.06f;
            {
                const float hoist = nowAndThen(t, ADJUST_EVERY, ADJUST_SECONDS), knees = nowAndThen(t + 0.25f, ADJUST_EVERY, ADJUST_SECONDS);
                const float weight = swayAt(t, 0.9f);
                lFwd += 0.16f * hoist + 0.03f * lateBreath, rFwd += 0.16f * hoist + 0.03f * lateBreath, lElbow += 0.12f * hoist, rElbow += 0.12f * hoist;
                spinePitch -= 0.10f * hoist, crouch = 0.035f * knees * still;
                hipShift = 0.03f * weight * still, spineRoll = -0.05f * weight * still, chestYaw = 0.05f * swayAt(t + 2.0f, 0.6f) * still;
                shoulderUp[0] += 0.10f * hoist, shoulderUp[1] += 0.10f * hoist;
            }
            break;
        case NpcPosture::Cower:
            crouch = 0.3f;
            spinePitch = 0.55f;
            lFwd = rFwd = 2.3f, lElbow = rElbow = 1.9f, lOut = 0.3f, rOut = -0.3f;
            headPitch = 0.3f;
            {
                const float shiver = 0.018f * std::sin(t * 27.0f) + 0.012f * std::sin(t * 39.0f), peek = nowAndThen(t, PEEK_EVERY, 1.8f);
                spinePitch += 0.05f * std::sin(t * 3.1f) - 0.16f * peek, spineRoll = shiver, chestYaw = 0.12f * swayAt(t, 0.8f);
                headPitch -= 0.35f * peek, headYaw += 0.45f * peek * (std::fmod(t, 2.0f * PEEK_EVERY) < PEEK_EVERY ? 1.0f : -1.0f);
                lFwd += 2.0f * shiver - 0.25f * peek, rFwd -= 2.0f * shiver, lElbow += 0.08f * std::sin(t * 3.1f), rElbow += 0.08f * std::sin(t * 3.1f + 0.5f);
                crouch += 0.02f * std::sin(t * 3.1f);
                shoulderUp = {0.22f, 0.22f};
            }
            break;
        case NpcPosture::Wave: {
            const float k = smooth(0.0f, 0.3f, s.postureTime) * (1.0f - smooth(1.6f, 2.0f, s.postureTime));
            rOut = lerpf(rOut, -2.2f, k), rFwd = lerpf(rFwd, 0.3f, k), rElbow = lerpf(rElbow, 0.5f + 0.35f * std::sin(t * 9.0f), k);
            wrist[1] += 0.35f * std::sin(t * 9.0f - 0.9f) * k, shoulderUp[1] += 0.24f * k;
            spineRoll = 0.09f * k + 0.02f * std::sin(t * 9.0f) * k, hipShift = 0.03f * k, headPitch = -0.06f * k;
            break;
        }
        case NpcPosture::LampPole: {  // lantern staff raised to the lamp, looking up
            const float k = smooth(0.0f, 0.5f, s.postureTime) * (1.0f - smooth(2.1f, 2.6f, s.postureTime));
            rFwd = lerpf(rFwd, 2.5f, k), rElbow = lerpf(rElbow, 0.25f, k);
            lFwd = lerpf(lFwd, 1.9f, k), lElbow = lerpf(lElbow, 0.6f, k);
            const float reach = swayAt(t, 2.2f) * k;
            rFwd += 0.06f * reach, rElbow += 0.08f * reach, lFwd += 0.05f * reach, chestYaw = 0.07f * reach + 0.08f * k, spineRoll = 0.07f * k;
            shoulderUp[1] += 0.26f * k, shoulderUp[0] += 0.14f * k, wrist[1] += 0.12f * reach;
            headPitch = -0.45f * k, spinePitch -= 0.12f * k;
            break;
        }
        case NpcPosture::Fight:  // guard stance (the combat sim's animator takes over when an actor exists)
            rFwd = 0.35f, rOut = -0.15f, rElbow = 1.15f, lFwd = 0.4f, lElbow = 0.9f;
            {
                const BodyLife life = readyLife(s.seed, s.time, still, 1.0f);
                const float sparring = std::sin(t * 4.4f);
                rFwd += life.armFwd[1] + 0.05f * sparring, lFwd += life.armFwd[0] - 0.04f * sparring, rElbow += life.elbow[1], lElbow += life.elbow[0];
                chestYaw = life.chestYaw + 0.08f, spineRoll = life.spineRoll, spinePitch += life.spinePitch, headYaw += life.headYaw;
                hipShift = life.hipShift, crouch = 0.05f + life.crouch + 0.010f * sparring;
                for (size_t side = 0; side < 2; ++side) shoulderUp[side] += life.shoulderUp[side], wrist[side] += life.wrist[side];
            }
            break;
        case NpcPosture::Down:
            lying = true;
            spinePitch += 0.05f * breath, headYaw += 0.14f * swayAt(t, 0.5f), lyingRoll = 0.05f * swayAt(t, 0.42f);
            lElbow += 0.35f + 0.12f * swayAt(t, 0.7f), lOut += 0.25f, rFwd += 0.06f * breath;
            break;
        case NpcPosture::Hammer: {
            const float beat = s.postureTime / HAMMER_BEAT - std::floor(s.postureTime / HAMMER_BEAT);
            const float raised = smooth(0.0f, 0.45f, beat) * (1.0f - smooth(0.5f, HAMMER_LANDS, beat));
            const float ahead = beat + 0.07f - std::floor(beat + 0.07f), behind = beat - 0.05f - std::floor(beat - 0.05f);
            const float hips = smooth(0.0f, 0.45f, ahead) * (1.0f - smooth(0.5f, HAMMER_LANDS, ahead));
            const float cocked = smooth(0.0f, 0.45f, behind) * (1.0f - smooth(0.52f, HAMMER_LANDS + 0.02f, behind));
            const float jolt = std::exp(-14.0f * std::max(0.0f, beat - HAMMER_LANDS)) * (beat >= HAMMER_LANDS ? 1.0f : 0.0f);
            rFwd = lerpf(0.75f, 2.35f, raised) + 0.10f * jolt, rElbow = lerpf(0.45f, 1.5f, raised), rOut = -0.12f - 0.14f * raised;
            lFwd = 0.8f + 0.06f * hips, lElbow = 0.7f - 0.10f * hips + 0.08f * jolt, lOut = 0.18f;
            wrist[1] = lerpf(-0.25f, 0.55f, cocked), shoulderUp[1] += 0.24f * raised, spineRoll = -0.07f * hips, hipShift = -0.025f * hips;
            spinePitch = lerpf(0.42f, 0.2f, raised) + st.hunch;
            chestYaw = lerpf(0.14f, -0.24f, hips);
            headPitch = 0.22f + 0.05f * jolt;
            crouch = lerpf(0.12f, 0.07f, hips);
            break;
        }
        case NpcPosture::Look:
            headYaw += std::sin(t * 0.55f) * 0.7f;
            {
                const float shade = nowAndThen(t, SHADE_EVERY, SHADE_SECONDS), weight = swayAt(t, 0.7f);
                chestYaw = 0.22f * std::sin(t * 0.55f - 0.4f), hipShift = 0.03f * weight, spineRoll = -0.05f * weight;
                rFwd = lerpf(rFwd, 1.75f, shade), rOut = lerpf(rOut, -0.55f, shade), rElbow = lerpf(rElbow, 2.05f, shade), shoulderUp[1] += 0.16f * shade;
                headPitch = 0.08f * swayAt(t, 0.9f) - 0.06f * shade;
            }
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
    p.rootOffset = {id.hipShift + hipShift + 0.02f * (1.0f - 0.6f * runK) * stanceSway, pelvisDrop, 0};
    // counter-rotation: the hips turn with the forward leg, the shoulders against them
    const float hipYawA = (0.11f + 0.07f * runK) * moveK * st.sway, shoulderA = (0.08f + 0.08f * runK) * moveK * st.sway;
    const float bent = id.spineRoll + spineRoll;
    const Quat pelvisQ = ry(-std::cos(ph) * hipYawA + chestYaw * 0.3f) * rx(rootPitch) * rz(0.04f * stanceSway + id.hipRoll + hipShift);
    p.rotation[size_t(r.pelvis)] = pelvisQ;
    p.rotation[size_t(r.spine)] = rx(spinePitch * 0.5f) * ry(std::cos(ph) * hipYawA * 0.5f + chestYaw * 0.35f) * rz(bent * 0.5f);
    p.rotation[size_t(r.chest)] = rx(spinePitch * 0.5f) * ry(chestYaw * 0.35f + std::cos(ph) * (hipYawA * 0.5f + shoulderA)) * rz(bent * 0.5f);
    const float hy = std::clamp(headYaw, -1.2f, 1.2f);
    p.rotation[size_t(r.neck)] = rx(-spinePitch * 0.6f + headPitch * 0.4f) * ry(hy * 0.4f - chestYaw * 0.4f) * rz(id.headRoll * 0.4f);
    p.rotation[size_t(r.head)] = rx(-spinePitch * 0.3f + headPitch * 0.6f) * ry(hy * 0.6f) * rz(id.headRoll * 0.6f);
    p.rotation[size_t(r.shoulder[0])] = rz(shoulderUp[0] - id.shoulderDrop);
    p.rotation[size_t(r.shoulder[1])] = rz(id.shoulderDrop - shoulderUp[1]);
    p.rotation[size_t(r.upperArm[0])] = rz(lOut + id.shoulderDrop) * fwd(lFwd);
    p.rotation[size_t(r.foreArm[0])] = fwd(lElbow);
    p.rotation[size_t(r.upperArm[1])] = rz(rOut - id.shoulderDrop) * fwd(rFwd);
    p.rotation[size_t(r.foreArm[1])] = fwd(rElbow);
    p.rotation[size_t(r.hand[0])] = fwd(wrist[0]);
    p.rotation[size_t(r.hand[1])] = fwd(wrist[1] - 0.2f);

    if (body.active) {
        p.rootOffset.x += body.pose->rootOffset.x;
        p.rootOffset.z += body.pose->rootOffset.z * still;
        p.rootOffset.y += std::min(0.0f, body.pose->rootOffset.y) * still;
        layTownBody(s, body, moveK, p);
    }
    const Quat pelvisNow = p.rotation[size_t(r.pelvis)];
    const Vec3 pelvisPos = r.skel.bones()[size_t(r.pelvis)].offset + p.rootOffset;
    for (int side = 0; side < 2; ++side) {
        const size_t si = size_t(side);
        if (sitting) {  // thighs on the seat, shins down to the ground
            p.rootOffset.y = -(r.hipHeight - 0.5f);
            const float hipA = 1.5f + spinePitch * 0.3f, knee = 1.45f + (side ? 0.1f : -0.05f) + sitKnee[si];
            p.rotation[size_t(r.thigh[si])] = fwd(hipA);
            p.rotation[size_t(r.shin[si])] = rx(knee);
            p.rotation[size_t(r.foot[si])] = rx(hipA - knee);
        } else if (lying) {
            p.rotation[size_t(r.thigh[si])] = fwd(0.1f);
            p.rotation[size_t(r.shin[si])] = rx(0.15f);
            p.rotation[size_t(r.foot[si])] = rx(-0.05f);
        } else {
            const Vec3 ankle{footSide[side], footGround[side] + footLift[side] + 0.08f, footFwd[side] + crouch * 0.35f};
            const LegPose leg = solveLeg(r, side, pelvisNow, pelvisPos, ankle, footPitch[side]);
            p.rotation[size_t(r.thigh[si])] = leg.thigh;
            p.rotation[size_t(r.shin[si])] = leg.shin;
            p.rotation[size_t(r.foot[si])] = leg.foot;
        }
    }
    if (lying) {
        p.rootOffset = {0, -0.8f, 0};
        p.rotation[size_t(r.pelvis)] = rx(-(PI / 2 - 0.08f)) * rz(0.12f + lyingRoll);
    }
    root = Mat4::translate(s.pos) * Mat4::rotate(ry(s.yaw)) * Mat4::scale({s.scale, s.scale, s.scale});
}

}  // namespace game
