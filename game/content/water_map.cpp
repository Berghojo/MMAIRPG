#include "game/content/water_map.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

#include "engine/core/json.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float CELL = 32.0f;
constexpr float SURFACE_MARGIN = 0.12f;
constexpr size_t TRIANGLE_NUMBERS = 9;

struct Extent {
    Vec2 low{1e9f, 1e9f}, high{-1e9f, -1e9f};
    void add(Vec3 p) {
        low = {std::min(low.x, p.x), std::min(low.y, p.z)};
        high = {std::max(high.x, p.x), std::max(high.y, p.z)};
    }
};

Extent extentOf(const WaterTriangle& t) {
    Extent e;
    e.add(t.a), e.add(t.b), e.add(t.c);
    return e;
}

float side(Vec3 from, Vec3 to, Vec2 p) { return (to.x - from.x) * (p.y - from.z) - (to.z - from.z) * (p.x - from.x); }

bool contains(const WaterTriangle& t, Vec2 p) {
    const float ab = side(t.a, t.b, p), bc = side(t.b, t.c, p), ca = side(t.c, t.a, p);
    return (ab >= 0 && bc >= 0 && ca >= 0) || (ab <= 0 && bc <= 0 && ca <= 0);
}
}  // namespace

bool WaterMap::load(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    JsonVal document;
    if (text.empty() || !parseJson(text, document)) return false;
    const JsonVal* list = document.get("triangles");
    if (!list) return false;
    std::vector<WaterTriangle> triangles;
    for (const JsonVal& t : list->arr) {
        if (t.arr.size() != TRIANGLE_NUMBERS) return false;
        auto corner = [&](size_t k) { return Vec3{t.arr[k].asFloat(), t.arr[k + 1].asFloat(), t.arr[k + 2].asFloat()}; };
        triangles.push_back({corner(0), corner(3), corner(6)});
    }
    build(std::move(triangles));
    return true;
}

void WaterMap::build(std::vector<WaterTriangle> triangles) {
    triangles_ = std::move(triangles);
    cellStart_.clear();
    cellItems_.clear();
    columns_ = rows_ = 0;
    if (triangles_.empty()) return;
    Extent all;
    for (const WaterTriangle& t : triangles_) all.add(t.a), all.add(t.b), all.add(t.c);
    origin_ = all.low;
    columns_ = int((all.high.x - all.low.x) / CELL) + 1;
    rows_ = int((all.high.y - all.low.y) / CELL) + 1;
    std::vector<std::vector<int>> cells(size_t(columns_) * size_t(rows_));
    for (size_t i = 0; i < triangles_.size(); ++i) {
        const Extent e = extentOf(triangles_[i]);
        const int first = cellOf(e.low), last = cellOf(e.high);
        for (int row = first / columns_; row <= last / columns_; ++row)
            for (int column = first % columns_; column <= last % columns_; ++column) cells[size_t(row * columns_ + column)].push_back(int(i));
    }
    for (const std::vector<int>& cell : cells) {
        cellStart_.push_back(int(cellItems_.size()));
        cellItems_.insert(cellItems_.end(), cell.begin(), cell.end());
    }
    cellStart_.push_back(int(cellItems_.size()));
}

int WaterMap::cellOf(Vec2 at) const {
    const int column = int(std::floor((at.x - origin_.x) / CELL)), row = int(std::floor((at.y - origin_.y) / CELL));
    if (column < 0 || row < 0 || column >= columns_ || row >= rows_) return -1;
    return row * columns_ + column;
}

bool WaterMap::covers(Vec2 at, float floor) const { return surfaceAbove(at, floor) < NO_WATER; }

float WaterMap::surfaceAbove(Vec2 at, float floor) const {
    const int cell = triangles_.empty() ? -1 : cellOf(at);
    if (cell < 0) return NO_WATER;
    float lowest = NO_WATER;
    for (int k = cellStart_[size_t(cell)]; k < cellStart_[size_t(cell) + 1]; ++k) {
        const WaterTriangle& t = triangles_[size_t(cellItems_[size_t(k)])];
        const float surface = std::max({t.a.y, t.b.y, t.c.y});
        if (floor <= surface + SURFACE_MARGIN && contains(t, at)) lowest = std::min(lowest, surface);
    }
    return lowest;
}

}  // namespace game
