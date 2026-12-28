#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/json.hpp"
#include "game/sim/enemy_anim.hpp"

namespace game {

struct SkillPose;
struct CharacterState;

enum class MotionPart : uint8_t { Torso, Head, RightArm, LeftArm, Stand, Legs, Body, Front, Total };
constexpr size_t MOTION_PARTS = size_t(MotionPart::Total), MOTION_NUMBERS = 6;
using PartShift = std::array<float, MOTION_NUMBERS>;

struct EnemyMotionKey {
    float at = 0;
    PartShift shift{};
};

struct EnemyClip {
    std::string name;
    SkillAnim anim = SkillAnim::None;
    bool blow = false;
    float seconds = 1;
    std::array<std::vector<EnemyMotionKey>, MOTION_PARTS> tracks;

    const std::vector<EnemyMotionKey>& track(MotionPart part) const { return tracks[size_t(part)]; }
    bool moves(MotionPart part) const { return !track(part).empty(); }
};

struct EnemyMotions {
    EnemyClip idle, walk, hit, alarm;
    std::vector<EnemyClip> abilities;

    const EnemyClip* find(const std::string& ability) const;
};

struct RestingShift {
    std::array<PartShift, MOTION_PARTS> parts{};

    float of(MotionPart part, size_t number) const { return parts[size_t(part)][number]; }
};

EnemyMotions readEnemyMotions(const mm::JsonVal& root, const std::string& where, std::vector<std::string>& problems);
EnemyMotions loadEnemyMotions(const std::string& directory, const std::string& enemy, std::vector<std::string>& problems);

const EnemyClip* clipOf(const CharacterState& state);
PartShift shiftDuring(const EnemyClip& clip, MotionPart part, float seconds);
PartShift shiftInLoop(const EnemyClip& clip, MotionPart part, float round);
SkillPose clipPose(const EnemyClip& clip, float seconds);
SkillPose enemySkillPose(const CharacterState& state);
RestingShift restingShift(const EnemyMotions& motions, const CharacterState& state);

}
