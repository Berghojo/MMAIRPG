#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mm {

/** Helpers for 0xRRGGBB colours used by the procedural painters. */
constexpr uint32_t c8(double v) { return v < 0 ? 0u : (v > 255 ? 255u : uint32_t(v + 0.5)); }
constexpr uint32_t rgb(double r, double g, double b) { return (c8(r) << 16) | (c8(g) << 8) | c8(b); }

constexpr uint32_t shade(uint32_t hex, double f) {
    return rgb(((hex >> 16) & 255) * f, ((hex >> 8) & 255) * f, (hex & 255) * f);
}

constexpr uint32_t mixHex(uint32_t a, uint32_t b, double t) {
    auto ch = [&](int s) { return double((a >> s) & 255) + (double((b >> s) & 255) - double((a >> s) & 255)) * t; };
    return rgb(ch(16), ch(8), ch(0));
}

/** HSL (h in [0,1)) -> 0xRRGGBB */
inline uint32_t hsl(double h, double s, double l) {
    auto k = [&](double n) { return std::fmod(n + h * 12, 12.0); };
    const double a = s * std::min(l, 1 - l);
    auto f = [&](double n) { return l - a * std::max(-1.0, std::min({k(n) - 3, 9 - k(n), 1.0})); };
    return rgb(f(0) * 255, f(8) * 255, f(4) * 255);
}

}  // namespace mm
