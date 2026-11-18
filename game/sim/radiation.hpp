#pragma once
// Rising radiation of the Atoxic reactor raid: a raid-wide ambient level (0..1) that grows over a boss fight and
// with each phase, and per party member a stacking debuff (0..RAD_MAX stacks) that burns health. Standing in a
// lead-glass shield sheds stacks, a purge vent clears them. Pure functions: tests and the sim share them.
#include <algorithm>

namespace game {

constexpr float RAD_MAX = 10.0f;          // stacks
constexpr float RAD_GAIN = 0.55f;         // stacks per second at ambient level 1
constexpr float RAD_SHED = 1.6f;          // stacks per second shed inside a shield
constexpr float RAD_DECAY = 0.3f;         // stacks per second lost where the air is clean (ambient 0)
constexpr float RAD_BURN = 0.0028f;       // fraction of max health per stack and second
constexpr float RAD_PURGE_COOLDOWN = 20;  // seconds a purge vent needs to build pressure again

/** Stacks after `dt` seconds at ambient level `ambient` (0..1), inside a shield or not. */
inline float radiationStep(float stacks, float ambient, bool shielded, float dt) {
    if (shielded) stacks -= RAD_SHED * dt;
    else if (ambient > 0.001f) stacks += RAD_GAIN * std::clamp(ambient, 0.0f, 1.0f) * dt;
    else stacks -= RAD_DECAY * dt;
    return std::clamp(stacks, 0.0f, RAD_MAX);
}

/** Health lost in `dt` seconds by a member with `stacks` stacks and `maxHp` health. */
inline float radiationDamage(float stacks, float maxHp, float dt) { return std::clamp(stacks, 0.0f, RAD_MAX) * RAD_BURN * maxHp * dt; }

/**
 * Ambient level of a boss fight: a base that creeps up with the seconds fought (full rise after ~4 min) plus a step
 * per phase; the collapse adds its own. Outside fights the section's own level applies.
 */
inline float bossRadiation(float fightSeconds, int phase, bool collapse) {
    const float creep = std::min(fightSeconds / 240.0f, 1.0f) * 0.35f;
    return std::clamp(0.1f + creep + 0.15f * float(std::max(phase, 1) - 1) + (collapse ? 0.3f : 0.0f), 0.0f, 1.0f);
}

}  // namespace game
