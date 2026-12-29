#pragma once
#include <algorithm>

namespace game {

/** The camera looks over the hero's right shoulder. Closer up they stand farther aside, so that they never cover the aim. */
constexpr float SHOULDER_DISTANCE = 2.9f, SHOULDER_PITCH = 0.12f, NEAREST_SHOULDER_ZOOM = 1.9f;
constexpr float SHOULDER_ASIDE_NEAR = 0.85f, SHOULDER_ASIDE_FAR = 0.55f, SHOULDER_WIDE_UNTIL = 3.5f, SHOULDER_NARROW_FROM = 7.0f;

inline float shoulderAside(float distance) {
    const float away = std::clamp((distance - SHOULDER_WIDE_UNTIL) / (SHOULDER_NARROW_FROM - SHOULDER_WIDE_UNTIL), 0.0f, 1.0f);
    return SHOULDER_ASIDE_NEAR + (SHOULDER_ASIDE_FAR - SHOULDER_ASIDE_NEAR) * away;
}

}  // namespace game
