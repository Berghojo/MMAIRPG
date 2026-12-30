#include "game/sim/loose_body.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/sim/anim_layers.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float FULL_TURN = 2.0f * PI;
constexpr float GESTURE_EVERY = 5.5f, GESTURE_SPREAD = 3.0f;
constexpr float HIP_LEAD_SECONDS = 0.045f, MOST_HIP_LEAD = 0.34f, HIP_OMEGA = 26.0f, HIP_ZETA = 0.75f;
constexpr float NOD_SECONDS = 0.030f, MOST_NOD = 0.20f, NOD_OMEGA = 18.0f, NOD_ZETA = 0.5f;
constexpr float WRIST_SECONDS = 0.030f, MOST_WRIST = 0.42f, WRIST_OMEGA = 24.0f, WRIST_ZETA = 0.45f;
constexpr float LONGEST_STEP = 1.0f / 240.0f;

float chance(uint32_t seed, int a, int b = 0) { return float(hashToFloat(hash2(seed, a, b))); }

float wander(uint32_t seed, int voice, float time, float rate) {
    const float phase = chance(seed, 50 + voice) * FULL_TURN;
    return 0.65f * std::sin(time * rate + phase) + 0.35f * std::sin(time * rate * 1.73f + phase * 2.3f);
}

float gestureSeconds(ReadyGesture gesture) {
    switch (gesture) {
        case ReadyGesture::ShiftFeet: return 1.4f;
        case ReadyGesture::Regrip: return 1.2f;
        case ReadyGesture::RollShoulders: return 1.7f;
        case ReadyGesture::Scan: return 2.8f;
        default: return 1.0f;
    }
}

void addGesture(BodyLife& life, const GestureSlot& slot, float weight, float free) {
    const float u = slot.share;
    const size_t side = size_t(slot.side);
    const float outward = slot.side == 0 ? 1.0f : -1.0f;
    switch (slot.gesture) {
        case ReadyGesture::ShiftFeet: {
            const float over = bump(0.0f, 0.3f, 0.72f, 1.0f, u) * weight;
            life.hipShift -= outward * 0.045f * over, life.hipRoll -= outward * 0.05f * over, life.spineRoll += outward * 0.05f * over;
            life.crouch += 0.02f * bump(0.2f, 0.42f, 0.6f, 0.85f, u) * weight;
            life.footLift[side] += 0.05f * (bump(0.2f, 0.3f, 0.32f, 0.44f, u) + bump(0.64f, 0.74f, 0.76f, 0.88f, u)) * weight;
            life.footSide[side] += outward * 0.07f * bump(0.24f, 0.42f, 0.66f, 0.86f, u) * weight;
            break;
        }
        case ReadyGesture::Regrip: {
            const float up = bump(0.0f, 0.28f, 0.55f, 1.0f, u) * weight * free;
            const float roll = std::sin(FULL_TURN * smoothRange(0.15f, 0.9f, u)) * weight * free;
            life.elbow[1] += 0.24f * up, life.armFwd[1] += 0.10f * up;
            life.wrist[1] += 0.30f * roll, life.wristSide[1] -= 0.22f * up;
            life.headPitch += 0.10f * up, life.spinePitch += 0.03f * up;
            break;
        }
        case ReadyGesture::RollShoulders: {
            for (size_t arm = 0; arm < 2; ++arm) {
                const float late = arm == size_t(slot.side) ? 0.0f : 0.14f;
                life.shoulderUp[arm] += 0.16f * bump(0.0f + late, 0.26f + late, 0.42f + late, 0.8f + late, u) * weight;
            }
            life.spinePitch -= 0.07f * bump(0.1f, 0.4f, 0.55f, 1.0f, u) * weight;
            life.headPitch -= 0.06f * bump(0.2f, 0.5f, 0.6f, 1.0f, u) * weight;
            break;
        }
        case ReadyGesture::Scan: {
            const float first = bump(0.0f, 0.22f, 0.40f, 0.58f, u), second = bump(0.44f, 0.64f, 0.80f, 1.0f, u);
            const float chestFirst = bump(0.05f, 0.29f, 0.44f, 0.64f, u), chestSecond = bump(0.50f, 0.71f, 0.84f, 1.0f, u);
            life.headYaw += outward * (0.42f * first - 0.38f * second) * weight;
            life.chestYaw += outward * (0.13f * chestFirst - 0.12f * chestSecond) * weight;
            break;
        }
        default: break;
    }
}

float clamped(float value, float most) { return std::clamp(value, -most, most); }

void pull(float& value, float& speed, float target, float omega, float zeta, float dt) {
    speed += (omega * omega * (target - value) - 2.0f * zeta * omega * speed) * dt;
    value += speed * dt;
}
}

GestureSlot readyGestureAt(uint32_t seed, float time) {
    const float period = GESTURE_EVERY + GESTURE_SPREAD * chance(seed, 41), clock = time + period * chance(seed, 42);
    const int round = int(std::floor(clock / period));
    const int first = int(hash2(seed, 43, 0) % 4u), stride = chance(seed, 44) < 0.5f ? 1 : 3;
    const ReadyGesture gesture = ReadyGesture(1 + (first + round * stride) % (int(ReadyGesture::Count) - 1));
    const float share = (clock - float(round) * period) / gestureSeconds(gesture);
    if (share >= 1.0f) return {};
    return {gesture, share, chance(seed, 45, round) < 0.5f ? 0 : 1};
}

BodyLife readyLife(uint32_t seed, float time, float weight, float free) {
    BodyLife life;
    if (weight <= 0.001f) return life;
    const float phase = chance(seed, 40) * FULL_TURN;
    const auto breath = [&](float late) { return std::sin((time - late) * 1.9f + phase) * weight; };
    const float sway = wander(seed, 0, time, 0.85f) * weight, turn = wander(seed, 1, time, 0.62f) * weight;
    life.spinePitch = -0.026f * breath(0.0f);
    life.headPitch = 0.018f * breath(0.25f);
    life.hipShift = 0.022f * sway, life.hipRoll = 0.030f * sway, life.spineRoll = -0.034f * sway;
    life.chestYaw = 0.050f * turn, life.headYaw = -0.035f * turn;
    life.crouch = 0.007f * (1.0f + std::sin(time * 3.8f + phase)) * weight;
    for (size_t side = 0; side < 2; ++side) {
        const float late = side == 0 ? 0.32f : 0.20f, own = wander(seed, 2 + int(side), time, 1.15f) * weight * free;
        life.shoulderUp[side] = 0.030f * breath(0.12f);
        life.armFwd[side] = (0.030f * breath(late) * free) + 0.035f * own;
        life.elbow[side] = -0.045f * breath(late + 0.15f) * free + 0.030f * own;
        life.wrist[side] = 0.055f * breath(late + 0.30f) * free + 0.050f * own;
    }
    addGesture(life, readyGestureAt(seed, time), weight, free);
    return life;
}

BodyLife heldPoseLife(uint32_t seed, float time, float weight, float free) {
    BodyLife life;
    if (weight <= 0.001f) return life;
    life.spinePitch = 0.016f * wander(seed, 4, time, 2.3f) * weight;
    life.spineRoll = 0.016f * wander(seed, 5, time, 1.7f) * weight;
    life.chestYaw = 0.022f * wander(seed, 6, time, 1.9f) * weight;
    life.headPitch = 0.022f * wander(seed, 7, time, 2.1f) * weight;
    for (size_t side = 0; side < 2; ++side) {
        life.armFwd[side] = 0.022f * wander(seed, 8 + int(side), time, 2.6f) * weight * free;
        life.elbow[side] = 0.030f * wander(seed, 10 + int(side), time, 2.9f) * weight * free;
        life.wrist[side] = 0.040f * wander(seed, 12 + int(side), time, 3.3f) * weight * free;
    }
    return life;
}

BodyLife operator+(const BodyLife& a, const BodyLife& b) {
    BodyLife sum = a;
    sum.spinePitch += b.spinePitch, sum.spineRoll += b.spineRoll, sum.chestYaw += b.chestYaw;
    sum.headYaw += b.headYaw, sum.headPitch += b.headPitch;
    sum.hipShift += b.hipShift, sum.hipRoll += b.hipRoll, sum.crouch += b.crouch;
    for (size_t side = 0; side < 2; ++side) {
        sum.armFwd[side] += b.armFwd[side], sum.armOut[side] += b.armOut[side], sum.elbow[side] += b.elbow[side];
        sum.shoulderUp[side] += b.shoulderUp[side], sum.wrist[side] += b.wrist[side], sum.wristSide[side] += b.wristSide[side];
        sum.footLift[side] += b.footLift[side], sum.footSide[side] += b.footSide[side];
    }
    return sum;
}

Quat collarboneWith(size_t side, float armFwd, float armOut, float weight) {
    const float up = (0.30f * smoothRange(0.9f, 2.6f, armFwd) + 0.24f * smoothRange(0.5f, 1.5f, std::abs(armOut))) * weight;
    const float reach = 0.15f * std::clamp(armFwd, -1.0f, 1.5f) * weight;
    const float left = side == 0 ? 1.0f : -1.0f;
    return Quat::axisAngle({0, 1, 0}, -left * reach) * Quat::axisAngle({0, 0, 1}, left * up);
}

void stepFollowThrough(FollowThrough& follow, const UpperSpeeds& speeds, float weight, float dt) {
    const int steps = std::max(1, int(std::ceil(dt / LONGEST_STEP)));
    const float step = dt / float(steps);
    const float lead = clamped(speeds.chestYaw * HIP_LEAD_SECONDS, MOST_HIP_LEAD) * weight;
    const float nod = clamped(-speeds.spinePitch * NOD_SECONDS, MOST_NOD) * weight;
    for (int i = 0; i < steps; ++i) {
        pull(follow.hipLead, follow.hipLeadVel, lead, HIP_OMEGA, HIP_ZETA, step);
        pull(follow.nod, follow.nodVel, nod, NOD_OMEGA, NOD_ZETA, step);
        for (size_t side = 0; side < 2; ++side) {
            const float bend = clamped(-(speeds.armFwd[side] + speeds.elbow[side]) * WRIST_SECONDS, MOST_WRIST) * weight;
            const float tilt = clamped(-speeds.armOut[side] * WRIST_SECONDS, MOST_WRIST) * weight;
            pull(follow.wrist[side].x, follow.wristVel[side].x, bend, WRIST_OMEGA, WRIST_ZETA, step);
            pull(follow.wrist[side].y, follow.wristVel[side].y, tilt, WRIST_OMEGA, WRIST_ZETA, step);
        }
    }
}

Quat trailingWrist(const FollowThrough& follow, size_t side) {
    return Quat::axisAngle({1, 0, 0}, -follow.wrist[side].x) * Quat::axisAngle({0, 0, 1}, follow.wrist[side].y);
}

}
