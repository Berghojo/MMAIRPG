#include "engine/world/fov.hpp"

#include <algorithm>

namespace mm {
namespace {
constexpr int MULT[4][8] = {
    {1, 0, 0, -1, -1, 0, 0, 1},
    {0, 1, -1, 0, 0, -1, 1, 0},
    {0, 1, 1, 0, 0, -1, -1, 0},
    {1, 0, 0, 1, -1, 0, 0, -1},
};
}

FieldOfView::FieldOfView(int radius) : radius_(radius), size_(radius * 2 + 1), visible_(size_t(size_ * size_)) {}

void FieldOfView::compute(int ox, int oy, OpaqueFn isOpaque, VisibleFn onVisible) {
    std::fill(visible_.begin(), visible_.end(), 0);
    ox_ = ox;
    oy_ = oy;
    opaque_ = std::move(isOpaque);
    onVisible_ = std::move(onVisible);
    mark(ox, oy);
    for (int oct = 0; oct < 8; ++oct) cast(1, 1.0, 0.0, MULT[0][oct], MULT[1][oct], MULT[2][oct], MULT[3][oct]);
    version_++;
}

bool FieldOfView::isVisible(int x, int y) const {
    const int lx = x - ox_ + radius_, ly = y - oy_ + radius_;
    if (lx < 0 || ly < 0 || lx >= size_ || ly >= size_) return false;
    return visible_[size_t(ly * size_ + lx)] != 0;
}

void FieldOfView::mark(int x, int y) {
    auto& v = visible_[size_t((y - oy_ + radius_) * size_ + (x - ox_ + radius_))];
    if (!v) {
        v = 1;
        if (onVisible_) onVisible_(x, y);
    }
}

void FieldOfView::cast(int row, double start, double end, int xx, int xy, int yx, int yy) {
    if (start < end) return;
    const double r2 = (radius_ + 0.5) * (radius_ + 0.5);
    double newStart = 0;
    for (int j = row; j <= radius_; ++j) {
        int dx = -j - 1;
        const int dy = -j;
        bool blocked = false;
        while (dx <= 0) {
            ++dx;
            const int X = ox_ + dx * xx + dy * xy;
            const int Y = oy_ + dx * yx + dy * yy;
            const double lSlope = (dx - 0.5) / (dy + 0.5);
            const double rSlope = (dx + 0.5) / (dy - 0.5);
            if (start < rSlope) continue;
            if (end > lSlope) break;
            if (dx * dx + dy * dy <= r2) mark(X, Y);
            const bool opaque = opaque_(X, Y);
            if (blocked) {
                if (opaque) {
                    newStart = rSlope;
                    continue;
                }
                blocked = false;
                start = newStart;
            } else if (opaque && j < radius_) {
                blocked = true;
                cast(j + 1, start, lSlope, xx, xy, yx, yy);
                newStart = rSlope;
            }
        }
        if (blocked) break;
    }
}

}  // namespace mm
