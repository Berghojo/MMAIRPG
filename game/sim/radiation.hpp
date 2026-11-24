#pragma once
#include <algorithm>

namespace game {

constexpr float RAD_MAX = 10.0f;
constexpr float RAD_GAIN = 0.55f;
constexpr float RAD_SHED = 1.6f;
constexpr float RAD_DECAY = 0.3f;
constexpr float RAD_BURN = 0.0028f;
constexpr float RAD_PURGE_COOLDOWN = 20;
constexpr float RAD_CLEAN_AIR = 0.001f;
constexpr float RAD_FULL_CREEP_SECONDS = 240.0f;
constexpr float RAD_CREEP = 0.35f;
constexpr float RAD_FIGHT_BASE = 0.1f;
constexpr float RAD_PER_PHASE = 0.15f;
constexpr float RAD_COLLAPSE = 0.3f;

inline float radiationStep(float stacks, float ambient, bool shielded, float dt) {
    if (shielded) stacks -= RAD_SHED * dt;
    else if (ambient > RAD_CLEAN_AIR) stacks += RAD_GAIN * std::clamp(ambient, 0.0f, 1.0f) * dt;
    else stacks -= RAD_DECAY * dt;
    return std::clamp(stacks, 0.0f, RAD_MAX);
}

inline float radiationDamage(float stacks, float maxHp, float dt) { return std::clamp(stacks, 0.0f, RAD_MAX) * RAD_BURN * maxHp * dt; }

inline float bossRadiation(float fightSeconds, int phase, bool collapse) {
    const float creep = std::min(fightSeconds / RAD_FULL_CREEP_SECONDS, 1.0f) * RAD_CREEP;
    const float phaseStep = RAD_PER_PHASE * float(std::max(phase, 1) - 1);
    return std::clamp(RAD_FIGHT_BASE + creep + phaseStep + (collapse ? RAD_COLLAPSE : 0.0f), 0.0f, 1.0f);
}

}  // namespace game
