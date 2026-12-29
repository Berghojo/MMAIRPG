#pragma once
#include <array>
#include <cstdint>

#include "engine/core/vecmath.hpp"

namespace game {

/** Small movements of somebody who stands ready or holds a pose, added on top of it. Radians and metres. */
struct BodyLife {
    float spinePitch = 0, spineRoll = 0, chestYaw = 0;
    float headYaw = 0, headPitch = 0;
    float hipShift = 0, hipRoll = 0, crouch = 0;
    std::array<float, 2> armFwd{}, armOut{}, elbow{}, shoulderUp{}, wrist{}, wristSide{};
    std::array<float, 2> footLift{}, footSide{};
};

enum class ReadyGesture : uint8_t { None, ShiftFeet, Regrip, RollShoulders, Scan, Count };

struct GestureSlot {
    ReadyGesture gesture = ReadyGesture::None;
    float share = 0;
    int side = 0;
};

GestureSlot readyGestureAt(uint32_t seed, float time);
/** Standing with the weapon in hand: breath, weight from foot to foot and now and then a gesture. `free` = how far the arms may move. */
BodyLife readyLife(uint32_t seed, float time, float weight, float free);
/** A pose that is held for a while never stands perfectly still. */
BodyLife heldPoseLife(uint32_t seed, float time, float weight, float free);
BodyLife operator+(const BodyLife& a, const BodyLife& b);

/** The collarbone goes along when the arm rises or reaches: `side` 0 = left. */
mm::Quat collarboneWith(size_t side, float armFwd, float armOut, float weight);

/** Parts that come after the movement that carries them: the hips lead, the wrists trail and whip through. */
struct FollowThrough {
    float hipLead = 0, hipLeadVel = 0;
    float nod = 0, nodVel = 0;
    std::array<mm::Vec2, 2> wrist{}, wristVel{};
};

struct UpperSpeeds {
    float chestYaw = 0, spinePitch = 0;
    std::array<float, 2> armFwd{}, armOut{}, elbow{};
};

void stepFollowThrough(FollowThrough& follow, const UpperSpeeds& speeds, float weight, float dt);
mm::Quat trailingWrist(const FollowThrough& follow, size_t side);

}
