#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mm {

constexpr uint8_t FADE_SOLID = 0, FADE_FULL = 127, FADE_INVERSE = 128;

/** Share of the pixels a model still covers at `distance` when it gives way to the next level at `reach`: 1 near, 0 from `reach` on. */
inline float lodPresence(float distance, float reach, float band) {
    return std::clamp((reach - distance) / std::max(band, 1e-3f), 0.0f, 1.0f);
}

/** The level that disappears at the distance (`FADE_SOLID` = not dithered at all). */
inline uint8_t fadeOut(float presence) {
    if (presence >= 1.0f) return FADE_SOLID;
    return uint8_t(std::clamp(int(std::lround(presence * float(FADE_FULL))), 1, int(FADE_FULL) - 1));
}

/** The level that takes over: exactly the pixels the disappearing level leaves free. */
inline uint8_t fadeIn(float presence) {
    if (presence <= 0.0f) return FADE_SOLID;
    return uint8_t(FADE_INVERSE | std::clamp(int(std::lround(presence * float(FADE_FULL))), 1, int(FADE_FULL) - 1));
}

}  // namespace mm
