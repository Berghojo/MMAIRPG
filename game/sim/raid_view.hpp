#pragma once
#include <algorithm>

#include "game/sim/dungeon.hpp"

namespace game {

constexpr float RAID_BANNER_SECONDS = 4.5f;
constexpr float RAID_VALVE_HOLD_NEEDED = 3.0f;
constexpr float RAID_RING_HOLD_NEEDED = 4.0f;
constexpr float RAID_BANNER_FADE_IN = 0.5f;
constexpr float RAID_BANNER_FADE_OUT = 1.2f;

inline float raidBannerAlpha(float secondsLeft) {
    const float shown = RAID_BANNER_SECONDS - secondsLeft;
    const float fadeIn = std::clamp(shown / RAID_BANNER_FADE_IN, 0.0f, 1.0f);
    const float fadeOut = std::clamp(secondsLeft / RAID_BANNER_FADE_OUT, 0.0f, 1.0f);
    return std::min(fadeIn, fadeOut);
}

struct InstanceRun;

const char* raidObjective(const InstanceRun& run, RaidBoss boss);

}  // namespace game
