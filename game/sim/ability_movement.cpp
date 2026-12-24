#include "game/sim/ability_movement.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using mm::Vec2;

namespace {
constexpr float BACKSTEP_STEER = 0.6f;
constexpr float CHANNEL_TURN_RATE = 8.0f;
constexpr float SHORTEST_SHARE = 0.05f;

float yawOf(Vec2 direction) { return std::atan2(direction.x, direction.y); }
}  // namespace

Vec2 rightOf(Vec2 forward) { return {-forward.y, forward.x}; }

Vec2 unitOr(Vec2 v, Vec2 fallback) {
    const float l = length(v);
    return l > 1e-4f ? v * (1.0f / l) : fallback;
}

bool AbilityMovementController::facesTravel(const MotionDef& motion) {
    if (motion.mode != MotionMode::Dash && motion.mode != MotionMode::Teleport) return false;
    return motion.aim == StageAim::Natural || motion.aim == StageAim::Wish || motion.aim == StageAim::Forward;
}

Vec2 AbilityMovementController::baseDirection(const SkillDef& def, const Intent& in) {
    const bool steered = length(in.wish) > MIN_MOVE_INPUT;
    const Vec2 wanted = unitOr(in.wish, in.aim);
    if (def.motion.anyDirection && steered) return wanted;
    switch (def.motion.mode) {
        case MotionMode::Strafe: return rightOf(in.aim) * in.side;
        case MotionMode::Backstep:
            return unitOr(in.aim * -1.0f + rightOf(in.aim) * (BACKSTEP_STEER * dot(wanted, rightOf(in.aim)) * (steered ? 1.0f : 0.0f)), in.aim * -1.0f);
        case MotionMode::Teleport:
        case MotionMode::Channel: return steered ? wanted : in.aim;
        case MotionMode::Dash: return steered && (!in.hasEnemy || def.targeting == Targeting::FreeAim) ? wanted : in.aim;
        default: return rotateOnGround(in.aim, -def.motion.skew * in.side);
    }
}

AbilityMovementController::Leg AbilityMovementController::stageLeg(const MotionDef& stage, const Intent& in) {
    const auto towards = [&](Vec2 way) {
        const float metres = length(way);
        return Leg{unitOr(way, in.aim), std::clamp(metres / std::max(stage.distance, 0.01f), SHORTEST_SHARE, 1.0f)};
    };
    switch (stage.aim) {
        case StageAim::Natural:
        case StageAim::Forward: return {in.aim, 1};
        case StageAim::Back: return {in.aim * -1.0f, 1};
        case StageAim::Side: return {rightOf(in.aim) * in.side, 1};
        case StageAim::OtherSide: return {rightOf(in.aim) * -in.side, 1};
        case StageAim::Wish: return {length(in.wish) > MIN_MOVE_INPUT ? unitOr(in.wish, in.aim) : in.aim, 1};
        case StageAim::Target: return length(in.toTarget) > 0 ? towards(in.toTarget) : Leg{in.aim, 1};
        case StageAim::Origin: return towards(in.toOrigin);
    }
    return {in.aim, 1};
}

Vec2 AbilityMovementController::steered(const MotionDef& motion, Vec2 direction, Vec2 wish, float seconds) {
    if (!steerable(motion) || length(wish) <= MIN_MOVE_INPUT) return direction;
    const float rate = motion.turnRate > 0 ? motion.turnRate : CHANNEL_TURN_RATE;
    const float turn = std::remainder(yawOf(wish) - yawOf(direction), 2 * mm::PI) * (1.0f - std::exp(-seconds * rate));
    return rotateOnGround(direction, turn);
}

Vec2 AbilityMovementController::step(const MotionDef& motion, float from, float to, Vec2 direction, float side) {
    if (motion.mode == MotionMode::Channel) return direction * (motion.distance * (to - from));
    return pathOffset(motion, to, direction, side) - pathOffset(motion, from, direction, side);
}

}  // namespace game
