#pragma once
// Keyframed poses of the class skill animations (Action::Skill): one function of the skill and its time, keyed to
// the skill's timing in its SkillDef (release frame = castTime, travel = dashTime after it, length = animTime).
// character.cpp lays the pose over the locomotion: the upper body acts, the lower body only where the skill
// roots or the caster stands (upper/lower body layering), and some poses take over the feet (travel, spin, kneel).
// Pure, allocation free, deterministic.
#include <cmath>

#include "game/sim/classes.hpp"

namespace game {

/** Pose of a skill at one instant (rig conventions of character.cpp: arms fwd/out/elbow in radians, out + = away
 *  from the body for the left arm, - for the right; chest yaw + = turn left; spine pitch + = bend forward). */
struct SkillPose {
    float w = 0;  // envelope of the whole layer: 0 at the start and the end of the animation, 1 in between
    // ---- upper body (springed by the animator)
    float spinePitch = 0, spineRoll = 0, chestYaw = 0;         // additive (rad; roll + = towards the right side)
    float rFwd = 0, rOut = 0, rElbow = 0, rTwist = 0, wR = 0;  // right arm target and its weight (0 = keep the guard)
    float lFwd = 0, lOut = 0, lElbow = 0, wL = 0;              // left arm target and its weight
    float headPitch = 0;                                       // additive (+ = look down)
    float kick = 0;                                            // rifle recoil (0..~2.5), laid on like a basic shot's kick
    bool rifleAim = false;                                     // the rifle is shouldered / held ready (aim spring)
    bool rifleGrip = false;                                    // the off hand holds the fore-end (grip IK)
    // ---- lower body and root (not springed; faded with the layer)
    float drop = 0;                    // pelvis drop (m, + = lower); while running only partly (layering)
    float lunge = 0, side = 0;         // pelvis shift (m; + = forward / left)
    float pelvisPitch = 0;             // whole-body pitch (+ = forward)
    float spin = 0;                    // whole-body yaw on top of the facing (rad; ends on a multiple of 2 pi)
    float hop = 0;                     // root height above the ground (m): leap / back-jump arcs
    float footFwd[2] = {0, 0}, footSide[2] = {0, 0}, footLift[2] = {0, 0}, footPitch[2] = {0, 0};  // [0] left (m, rad)
    float legOverride = 0;             // 0: the stride / stance feet + the offsets above (standing only)
                                       // 1: the feet above replace the stride (travel, spin, kneel), even on the move
};

/** The pose of skill animation `a` `sec` seconds after the key press (None or past the end: an empty pose). */
SkillPose skillPose(SkillAnim a, float sec);

/** Rifle recoil `sec` seconds after a shot: a hard kick within ~10 ms that settles (shared with the basic shot). */
inline float recoilKick(float sec) {
    if (sec <= 0) return 0;
    return (1.0f - std::exp(-sec * 160.0f)) * std::exp(-sec * 13.0f);
}

}  // namespace game
