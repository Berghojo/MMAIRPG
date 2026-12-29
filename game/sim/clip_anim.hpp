#pragma once
#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "engine/anim/clip.hpp"
#include "game/sim/character.hpp"

namespace game {

enum class LocoGait : uint8_t { Idle, Walk, Run, Sprint, Count };
constexpr size_t LOCO_GAITS = size_t(LocoGait::Count);

struct ClipFoot {
    float x = 0, z = 0;
    float ankleY = 0;
    float pitch = 0;
    float support = 1;
};
using ClipFeet = std::array<ClipFoot, 2>;

struct LocoClip {
    const mm::AnimClip* clip = nullptr;
    float plantPhase = 0;
    float cycleStride = 0;
    std::array<float, 2> strideCentre{};
};

struct HumanoidClips {
    mm::ClipSet set;
    std::array<LocoClip, LOCO_GAITS> loco{};
    const mm::AnimClip* idleArmed = nullptr;
    const mm::AnimClip* idleShield = nullptr;
    const mm::AnimClip* jumpAir = nullptr;
    const mm::AnimClip* jumpLand = nullptr;
    const mm::AnimClip* hitFront = nullptr;
    const mm::AnimClip* hitHead = nullptr;
    const mm::AnimClip* cast = nullptr;
    const mm::AnimClip* startRun = nullptr;
    const mm::AnimClip* stopRun = nullptr;
    bool hasLocomotion() const;
};

/** Men and women stand, walk and run with clips of their own; everything else and the clip numbers are the same in both sets. */
const HumanoidClips& humanoidClips(bool feminine = false);
HumanoidClips analyseHumanoidClips(mm::ClipSet set, bool feminine = false);
bool clipAnimationEnabled();
void setClipAnimationEnabled(bool enabled);

ClipFeet clipFeetOf(const mm::Pose& pose);

struct LocoBlend {
    std::array<float, LOCO_GAITS> weight{};
    std::array<float, LOCO_GAITS> time{};
};
LocoBlend locoBlend(const HumanoidClips& clips, float speed, float moveK, float walkPhase, float idleClock);
float clipStrideScale(const LocoClip& loco, float speed, float heavy);

struct ActionClip {
    const mm::AnimClip* clip = nullptr;
    float time = 0;
    float rate = 1;
    bool mirror = false;
    bool additive = false;
    bool valid() const { return clip != nullptr; }
};
ActionClip actionClipOf(const HumanoidClips& clips, const CharacterState& s);
int clipIndexOf(const HumanoidClips& clips, const mm::AnimClip* clip);
const mm::AnimClip* clipAt(const HumanoidClips& clips, int index);

void mirrorPose(mm::Pose& pose);

}  // namespace game
