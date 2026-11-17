#pragma once
#include <array>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/terrain/heightfield.hpp"
#include "game/sim/dungeon.hpp"

namespace game {

/** Humanoid bone indices + segment lengths. */
struct HumanoidRig {
    mm::Skeleton skel;
    int pelvis, spine, chest, neck, head;
    std::array<int, 2> shoulder, upperArm, foreArm, hand, thigh, shin, foot;  // [0] = left (+X), [1] = right (-X)
    float thighLen = 0.44f, shinLen = 0.43f, hipHeight = 0.95f;
};
const HumanoidRig& humanoidRig();

enum class Action { None, Attack1, Attack2, Attack3, Dodge, Hit, Death };

/** Everything the animator needs to know about a character this frame. */
struct CharacterState {
    mm::Vec3 pos;
    float yaw = 0;          // facing (0 = +Z)
    mm::Vec2 velocity;      // horizontal m/s
    float walkPhase = 0;    // stride cycle [0,1)
    Action action = Action::None;
    float actionTime = 0;   // seconds since the action started
    float blocking = 0;     // 0..1 guard blend
    bool airborne = false;  // jumping or falling (feet off the ground, no foot IK)
    float vertVel = 0;      // vertical m/s while airborne (+ = up)
    float time = 0;
    float scale = 1;
};

float actionDuration(Action a);
/** Normalised [0,1] window in which an attack deals damage. */
bool inHitWindow(Action a, float t);

/**
 * Procedural humanoid animation: locomotion from foot targets (two-bone IK onto the real terrain,
 * pelvis drops for the lower foot), sword guard, three-hit combo, dodge roll, hit reaction, death.
 */
class HumanoidAnimator {
public:
    void evaluate(const CharacterState& s, const Ground& ground, mm::Pose& out, mm::Mat4& root) const;
};

}  // namespace game
