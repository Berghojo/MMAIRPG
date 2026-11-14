#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mm {

template <typename T>
constexpr T clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

constexpr double lerp(double a, double b, double t) { return a + (b - a) * t; }

inline double smoothstep(double e0, double e1, double x) {
    const double t = clamp((x - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

/** Frame-rate independent exponential smoothing. */
inline double damp(double current, double target, double lambda, double dt) {
    return lerp(current, target, 1.0 - std::exp(-lambda * dt));
}

/** RGBA bytes -> u32 with memory byte order r,g,b,a (little endian). */
constexpr uint32_t packColor(uint32_t r, uint32_t g, uint32_t b, uint32_t a = 255) {
    return ((a & 255u) << 24) | ((b & 255u) << 16) | ((g & 255u) << 8) | (r & 255u);
}

/** 0xRRGGBB -> packed u32. */
constexpr uint32_t hexToPacked(uint32_t hex, uint32_t a = 255) {
    return packColor((hex >> 16) & 255u, (hex >> 8) & 255u, hex & 255u, a);
}

struct Rgb {
    float r = 1, g = 1, b = 1;
};

constexpr Rgb hexToRgb(uint32_t hex) {
    return {float((hex >> 16) & 255u) / 255.f, float((hex >> 8) & 255u) / 255.f, float(hex & 255u) / 255.f};
}

struct Vec2 {
    double x = 0, y = 0;
};

}  // namespace mm
