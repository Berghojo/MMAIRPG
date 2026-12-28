#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "game/sim/classes.hpp"

namespace game {

constexpr int SKILL_ICON_COUNT = int(ClassId::Count) * SKILL_SLOTS;

struct IconAtlas {
    int cell = 0, cols = 0, rows = 0;
    std::vector<uint8_t> rgba;
    int width() const { return cell * cols; }
    int height() const { return cell * rows; }
    /** u0 v0 u1 v1 of icon `index` (v = 0 at the top row), inset half a texel against bleeding. */
    std::array<float, 4> uv(int index) const;
};

inline int skillIconIndex(ClassId cls, int slot) { return int(cls) * SKILL_SLOTS + slot; }

/** The painted abilities of assets/abilities/icons.png at `cell` px each (>= 16) in a bevelled frame, SKILL_SLOTS columns, one row per class. */
IconAtlas buildSkillIcons(int cell);

}  // namespace game
