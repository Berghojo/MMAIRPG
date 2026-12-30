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
    Brush,
    Flare,
    Orbit,
    Element,
    Magma,  // oven ground: dark crust with lava pushing through; `span` 0 = a round patch, 1..2 = a rift torn open ahead by span - 1
    Flame,  // one licking tongue of fire, `height` tall
    IceSheet,  // frozen ground: clear ice with deep cracks, white with rime towards its ragged edge
    Stream,  // energy flowing from `pos` along `up` over `height` metres, made of the element in `span`
    BloodPool,
    HolyGround,
    Bolt,  // lightning from `pos` along `up`, `height` metres long; `span` 0 = a straight, thick beam
    Eclipse,  // a black sun facing `yaw`: dark disc, thin burning rim, long fine rays
    Count
};

/** The figure inside a ground seal (`sealFigure`, EFFECT_FS). */
enum class SealMotif : uint8_t { Gears, Petals, Blades, Reticle };

/** What a class fights with: the form of `EffectKind::Element` and what breaks out of an `Orbit` (`elementForm`, EFFECT_FS). */
enum class Element : uint8_t { Storm, Fire, Nature, Shadow, Frost, Steam, Quake, Holy, Blood, Radiant, Tech, Wind, Water };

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
    float height = 1;  // Dome, Pillar, Spiral, Ghost: metres; Streak: length; Slash: tilt in radians; Brush: angle of the middle
    float span = 2;    // Slash, Brush: radians swept (sign = direction); Spiral: turns (negative = flaring cyclone funnel); GroundRune: SealMotif; Orbit, Element: Element, + CLOSED_RIBBON for a whole ring; Smoke: negative = burning inside, -1 = a fireball that cools to smoke
    float seed = 0;
};
constexpr float CLOSED_RIBBON = 16;
constexpr int EFFECT_FLOATS = 20;

}  // namespace mm
