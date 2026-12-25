#pragma once
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace game {

struct WaterTriangle {
    mm::Vec3 a, b, c;
};

constexpr float NO_WATER = 1e9f;

class WaterMap {
public:
    bool load(const std::string& path);
    void build(std::vector<WaterTriangle> triangles);
    bool empty() const { return triangles_.empty(); }
    bool covers(mm::Vec2 at, float floor) const;
    float surfaceAbove(mm::Vec2 at, float floor) const;

private:
    int cellOf(mm::Vec2 at) const;

    std::vector<WaterTriangle> triangles_;
    std::vector<int> cellStart_, cellItems_;
    mm::Vec2 origin_{0, 0};
    int columns_ = 0, rows_ = 0;
};

}  // namespace game
