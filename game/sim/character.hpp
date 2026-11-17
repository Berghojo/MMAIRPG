#pragma once
#include <array>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/terrain/heightfield.hpp"
#include "game/sim/classes.hpp"  // AttackStyle (SIM -> ANIM)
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

/** Cast: a quick one-arm gesture (shot, throw, heal, whistle) that leaves the legs free to keep moving. */
enum class Action { None, Attack1, Attack2, Attack3, Dodge, Hit, Death, Cast };

/**
 * Secondary-motion state of the procedural animation (springs), advanced by stepAnimation() once per
 * sim step: deterministic from the sim state, cheap (a few dozen floats per actor).
 */
struct AnimDynamics {
    static constexpr int POSE = 11;   // springed upper-body parameters (see character.cpp)
    bool init = false;
    std::array<float, POSE> pose{}, poseVel{};
    mm::Vec2 lean, leanVel;           // x: roll into turns, y: pitch into acceleration (+ = forward)
    mm::Vec2 lastVel;
    float lastYaw = 0;
    float land = 0, landVel = 0;      // landing compression (pelvis drop, m)
    bool wasAirborne = false;
    float lastVertVel = 0;
    float look = 0;                   // head look-at weight
};

/** Everything the animator needs to know about a character this frame. */
struct CharacterState {
    mm::Vec3 pos;
    float yaw = 0;          // facing (0 = +Z)
    mm::Vec2 velocity;      // horizontal m/s
    float walkPhase = 0;    // stride cycle [0,1)
    Action action = Action::None;
    float actionTime = 0;   // seconds since the action started
    bool airborne = false;  // jumping or falling (feet off the ground, no foot IK)
    float vertVel = 0;      // vertical m/s while airborne (+ = up)
    float weaponDrawn = 0;  // 0 stowed .. 1 in hand; the weapon switches socket at 0.5 (hand at the holster)
    int stowReach = 0;      // holster of the weapon (StowReach: 0 none, 1 hip, 2 back, 3 lower back), set by the renderer
    float hitDir = 0;       // direction of the last blow relative to the facing (+ = from the left)
    mm::Vec2 dodgeDir;      // SIM -> ANIM: dodge dash direction in the local frame (x = right, y = forward, unit), set at its start
    AttackStyle attackStyle = AttackStyle::Sword;  // SIM -> ANIM: basic attack style of Attack1..3 (classes.hpp)
    uint8_t attackStep = 0;  // SIM -> ANIM: step of that attack (0-based; Klinge 3 = finisher, Rifle 1 = vent), timing attackStepDuration
    mm::Vec3 lookAt;        // head look-at target (world), valid while lookW > 0
    float lookW = 0;
    AnimDynamics dyn;
    float time = 0;
    float scale = 1;
};

float actionDuration(Action a);
/** Normalised [0,1] window in which an attack deals damage. */
bool inHitWindow(Action a, float t);
/** The weapon is in the hand (else in its holster): the hand reaches the holster at weaponDrawn 0.5. */
inline bool weaponInHand(const CharacterState& s) { return s.weaponDrawn >= 0.5f; }
/** Advances the animation springs (momentum lean, pose transitions, landing, look-at) by one sim step. */
void stepAnimation(CharacterState& s, float dt);

/**
 * Procedural humanoid animation: locomotion from foot targets (two-bone IK onto the real terrain,
 * pelvis drops for the lower foot), sword guard, three-hit combo, skill cast, dodge roll, hit reaction, death.
 */
class HumanoidAnimator {
public:
    void evaluate(const CharacterState& s, const Ground& ground, mm::Pose& out, mm::Mat4& root) const;
};

}  // namespace game
