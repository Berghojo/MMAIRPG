#pragma once
#include <algorithm>
#include <cmath>

namespace game {

struct CurvePoint {
    float at = 0, value = 0;
    bool blow = false;
};

constexpr float CURVE_BLOW_SPEED = 2.4f, CURVE_STEEPEST = 3.0f;

inline float curveSlopeThrough(float before, float after) {
    if (before * after <= 0) return 0;
    const float steepest = CURVE_STEEPEST * std::min(std::abs(before), std::abs(after));
    return std::clamp(0.5f * (before + after), -steepest, steepest);
}

inline float curveBetween(const CurvePoint& before, const CurvePoint& from, const CurvePoint& to, const CurvePoint& after, float at) {
    const auto slope = [](const CurvePoint& a, const CurvePoint& b) { return b.at > a.at ? (b.value - a.value) / (b.at - a.at) : 0.0f; };
    const float span = std::max(1e-4f, to.at - from.at), own = slope(from, to);
    const float leaving = from.blow ? 0.0f : curveSlopeThrough(slope(before, from), own);
    const float arriving = to.blow ? CURVE_BLOW_SPEED * own : curveSlopeThrough(own, slope(to, after));
    const float t = std::clamp((at - from.at) / span, 0.0f, 1.0f), t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * from.value + (t3 - 2 * t2 + t) * span * leaving + (3 * t2 - 2 * t3) * to.value + (t3 - t2) * span * arriving;
}

}
