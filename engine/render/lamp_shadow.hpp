#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/render/gaslight_math.hpp"

namespace mm {

inline constexpr int LAMP_SHADOWS = 4;
inline constexpr int LAMP_SHADOW_SIZE = 1024;
inline constexpr int LAMP_SHADOW_UNIT = 32;
inline constexpr float LAMP_SHADOW_NEAR = 0.6f, LAMP_SHADOW_FAR = 30.0f, LAMP_SHADOW_SPREAD = 3.2f;
inline constexpr float LAMP_SHADOW_REACH = 22.0f, LAMP_SHADOW_FADE = 5.0f;
inline constexpr float LAMP_LOWEST_ABOVE = 1.6f, LAMP_HIGHEST_ABOVE = 9.0f, LAMP_WIDEST = 26.0f;

struct ShadowLamp {
    Vec3 pos;
    float strength = 0;
};
using ShadowLamps = std::array<ShadowLamp, LAMP_SHADOWS>;

/** The lamps nearest to the hero that light the ground around them; the next one in line decides how far the last has faded. */
inline ShadowLamps chooseShadowLamps(const std::vector<PointLight>& lamps, const Vec3& focus, int count) {
    struct Candidate {
        const PointLight* lamp = nullptr;
        float distance = LAMP_SHADOW_REACH;
    };
    std::array<Candidate, LAMP_SHADOWS + 1> nearest;
    const int kept = std::min(count, LAMP_SHADOWS);
    for (const PointLight& lamp : lamps) {
        const float above = lamp.pos.y - focus.y;
        if (above < LAMP_LOWEST_ABOVE || above > LAMP_HIGHEST_ABOVE || lamp.radius > LAMP_WIDEST) continue;
        Candidate next{&lamp, std::hypot(lamp.pos.x - focus.x, lamp.pos.z - focus.z)};
        for (int k = 0; k <= kept; ++k)
            if (next.distance < nearest[size_t(k)].distance) std::swap(next, nearest[size_t(k)]);
    }
    ShadowLamps chosen{};
    const float limit = nearest[size_t(kept)].distance;
    for (int k = 0; k < kept; ++k) {
        const Candidate& c = nearest[size_t(k)];
        if (c.lamp) chosen[size_t(k)] = {c.lamp->pos, std::clamp((limit - c.distance) / LAMP_SHADOW_FADE, 0.0f, 1.0f)};
    }
    return chosen;
}

/** Looks straight down from the lamp; mirrored by `lampShadow` in glsl.hpp. */
inline Mat4 lampShadowMatrix(const Vec3& lamp) {
    const float depth = LAMP_SHADOW_SPREAD * LAMP_SHADOW_FAR / (LAMP_SHADOW_FAR - LAMP_SHADOW_NEAR);
    Mat4 m{};
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) m(r, c) = 0.0f;
    m(0, 0) = 1.0f, m(0, 3) = -lamp.x;
    m(1, 2) = 1.0f, m(1, 3) = -lamp.z;
    m(2, 1) = -depth, m(2, 3) = depth * (lamp.y - LAMP_SHADOW_NEAR);
    m(3, 1) = -LAMP_SHADOW_SPREAD, m(3, 3) = LAMP_SHADOW_SPREAD * lamp.y;
    return m;
}

}  // namespace mm
