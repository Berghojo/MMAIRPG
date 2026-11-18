#pragma once
// Procedural skill icons: one square cell per class skill (classes x SKILL_SLOTS), painted from 2D signed
// distance shapes with antialiasing, a class-coloured ground and a brass frame. A pure function of the cell
// size (no assets, no GPU): the client uploads the atlas once, `mm_icons` writes it as PNG for review.
#include <array>
#include <cstdint>
#include <vector>

#include "game/sim/classes.hpp"

namespace game {

constexpr int SKILL_ICON_COUNT = int(ClassId::Count) * SKILL_SLOTS;

struct IconAtlas {
    int cell = 0, cols = 0, rows = 0;
    std::vector<uint8_t> rgba;  // width() x height(), straight alpha, row 0 = top
    int width() const { return cell * cols; }
    int height() const { return cell * rows; }
    /** u0 v0 u1 v1 of icon `index` (v = 0 at the top row), inset half a texel against bleeding. */
    std::array<float, 4> uv(int index) const;
};

inline int skillIconIndex(ClassId cls, int slot) { return int(cls) * SKILL_SLOTS + slot; }

/** All class skill icons, `cell` px each (>= 16), SKILL_SLOTS columns, one row per class. */
IconAtlas buildSkillIcons(int cell);

}  // namespace game
