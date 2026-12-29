#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mm {

/** What is painted onto a struck area of the ground. The numbers are the `FIG_*` of the shader. */
enum class GroundFigure : uint8_t { None = 0, Arcane = 1, Shock = 2, Gears = 3, Wind = 4, Roots = 5, Clock = 6, Glass = 7, Seal = 8 };

constexpr float LANE_WAVE_PER_METRE = 0.095f, LANE_CALM_METRES = 14.0f;

/** How far the middle of a winding lane lies beside its straight axis. The same as `laneSway` in the shader. */
inline float laneSway(float along, float inner, float bend) {
    const float run = std::max(0.0f, along - inner);
    return bend * std::sin(run * LANE_WAVE_PER_METRE) * std::min(1.0f, run / LANE_CALM_METRES);
}

inline const char* const LANE_SWAY_GLSL = R"(
float laneSway(float along, float inner, float bend) {
  float run = max(0.0, along - inner);
  return bend * sin(run * 0.095) * min(1.0, run / 14.0);
}
)";

}
