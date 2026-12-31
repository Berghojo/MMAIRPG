#pragma once
#include <cmath>

#include "game/sim/ability.hpp"
#include "game/sim/enemy_anim.hpp"

namespace game {

struct SkillPose {
    float weight = 0;
    float spinePitch = 0, spineRoll = 0, chestYaw = 0, headPitch = 0;
    float rFwd = 0, rOut = 0, rElbow = 0, rTwist = 0, rightWeight = 0;
    float lFwd = 0, lOut = 0, lElbow = 0, leftWeight = 0;
    float rWrist = 0, lWrist = 0;   // radians, negative lays the weapon out along the arm
    float offhandFree = 0;  // 0..1: releases left hand from two-hand hilt IK (e.g. Susanoo open-arm summon)
    float recoil = 0;
    float riflePitch = 0;
    bool rifleAim = false;
    bool rifleGrip = false;
    float scope = 0;
    float drop = 0;
    float lunge = 0, side = 0;
    float pelvisPitch = 0;
    float spin = 0;
    float hop = 0;
    float tumble = 0;  // radians head over heels, towards where the body dodges
    float footFwd[2] = {0, 0}, footSide[2] = {0, 0}, footLift[2] = {0, 0}, footPitch[2] = {0, 0};
    float legOverride = 0;
};

/** Pose of an ability `sec` seconds after its start; `side` +1 when it moves to the right. Every race wears it: angles and
 *  foot offsets are in the shared rig and scaled with the body. */
SkillPose skillPose(AbilityId id, float sec, float side, const AbilityBuild& build = {});

/** Fits the hand-keyed clip of an ability to its evolved timeline. The clip plays once as it is; every further movement
 *  stage plays its travelling part again, so steps, shots and arrivals stay on their markers. */
class AnimationEventController {
public:
    static float clipTime(const SkillDef& evolved, const SkillDef& clip, float sec);
    /** Lean, spin and reach the ranks add, on the movement stage under way. */
    static void addAccent(SkillPose& pose, const SkillDef& evolved, const SkillDef& clip, float sec);
};

SkillPose enemySkillPose(SkillAnim anim, float sec);
struct CharacterState;
float bodyPresence(const CharacterState& state);

inline float recoilKick(float sec) {
    if (sec <= 0) return 0;
    return (1.0f - std::exp(-sec * 160.0f)) * std::exp(-sec * 13.0f);
}

}  // namespace game
