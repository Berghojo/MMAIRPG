#pragma once
#include <algorithm>
#include <array>

#include "engine/core/math.hpp"
#include "game/sim/party.hpp"

namespace game::raidhud {

constexpr int GROUPS = RAID_SIZE / GROUP_SIZE;
constexpr float FRAME_WIDTH = 176;
constexpr float FRAME_HEIGHT = 30;
constexpr float FRAME_GAP = 4;
constexpr float HEADER_HEIGHT = 18;
constexpr float GROUP_GAP = 12;

struct Box {
    float x = 0, y = 0, w = 0, h = 0;
    bool overlaps(const Box& o) const { return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h; }
};

struct FrameLayout {
    std::array<Box, PARTY_SIZE> frame{};
    std::array<Box, GROUPS> header{};
    float bottom = 0;
};

inline FrameLayout frameLayout(float u, float x, float y) {
    FrameLayout L;
    float cursor = y;
    for (int g = 0; g < GROUPS; ++g) {
        L.header[size_t(g)] = {x, cursor, FRAME_WIDTH * u, HEADER_HEIGHT * u};
        cursor += (HEADER_HEIGHT + FRAME_GAP) * u;
        for (int k = 0; k < GROUP_SIZE; ++k) {
            L.frame[size_t(g * GROUP_SIZE + k)] = {x, cursor, FRAME_WIDTH * u, FRAME_HEIGHT * u};
            cursor += (FRAME_HEIGHT + FRAME_GAP) * u;
        }
        cursor += GROUP_GAP * u - FRAME_GAP * u;
    }
    L.bottom = cursor - GROUP_GAP * u;
    return L;
}

inline float radiationFraction(float stacks, float maxStacks) { return maxStacks > 0 ? std::clamp(stacks / maxStacks, 0.0f, 1.0f) : 0.0f; }

inline uint32_t radiationColour(float fraction) {
    const float k = std::clamp(fraction, 0.0f, 1.0f);
    auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    const bool upper = k >= 0.5f;
    const float t = upper ? (k - 0.5f) * 2 : k * 2;
    const float r = upper ? lerp(236, 232, t) : lerp(120, 236, t);
    const float g = upper ? lerp(194, 60, t) : lerp(222, 194, t);
    const float b = upper ? lerp(72, 40, t) : lerp(130, 72, t);
    return mm::packColor(uint32_t(r), uint32_t(g), uint32_t(b));
}

}  // namespace game::raidhud
