#pragma once
#include <cstdint>

#include "engine/core/vecmath.hpp"

namespace mm {

/** Forms the effect shader draws (`EFFECT_VS` / `EFFECT_FS`, shaders_effects.hpp; the numbers are shared with GLSL). */
enum class EffectKind : uint8_t {
    GroundRune,
    GroundCrack,
    Shockwave,
    Dome,
    Slash,
    Pillar,
    Orb,
    GearRing,
    Spiral,
    Smoke,
    Star,
    Streak,
    Ghost,
    Rays,
    Cross,
    MoonSeal,
    Count
};

/** One glowing form of an ability, a pure function of its values: no history, no texture. */
struct EffectShape {
    EffectKind kind = EffectKind::Orb;
    Vec3 pos;
    float size = 1;  // radius or half width in metres
    Vec3 up{0, 1, 0};
    float yaw = 0;   // facing about +Y, 0 = +Z
    Vec3 color{1, 1, 1};
    float alpha = 1;
    Vec3 accent{1, 1, 1};
    float age = 0;     // 0 appears .. 1 gone
    float height = 1;  // Dome, Pillar, Spiral, Ghost: metres; Streak: length; Slash: tilt in radians
    float span = 2;    // Slash: radians swept (sign = direction); Spiral: turns
    float seed = 0;
};
constexpr int EFFECT_FLOATS = 20;

}  // namespace mm
