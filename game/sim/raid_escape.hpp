#pragma once
#include <cstdint>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/sim/dungeon.hpp"

namespace game {

struct Telegraph;

uint64_t segmentMask(int segment);
uint64_t pendingSegments(const std::vector<Telegraph>& telegraphs);
bool standsOnSegments(const DungeonLayout& d, mm::Vec2 p, uint64_t segments);
bool safeFloorGoal(const DungeonLayout& d, int site, uint64_t unsafe, mm::Vec2 from, mm::Vec2& goal);

}  // namespace game
