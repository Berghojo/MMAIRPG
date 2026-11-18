#include "engine/gfx/camera.hpp"

#include <cmath>

namespace mm {

static constexpr double ORIGIN_GRID = 4096;

void Camera2D::prepare(int w, int h) {
    vw_ = w;
    vh_ = h;
    renderX_ = std::round(x * zoom) / zoom;
    renderY_ = std::round(y * zoom) / zoom;
    // odd viewport sizes would put the centre between two pixels
    if (w & 1) renderX_ += 0.5 / zoom;
    if (h & 1) renderY_ += 0.5 / zoom;
    originX_ = std::floor(renderX_ / ORIGIN_GRID) * ORIGIN_GRID;
    originY_ = std::floor(renderY_ / ORIGIN_GRID) * ORIGIN_GRID;
}

}  // namespace mm
