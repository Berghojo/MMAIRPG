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

Bounds Camera2D::bounds(double margin) const {
    const double hw = vw_ / 2.0 / zoom + margin, hh = vh_ / 2.0 / zoom + margin;
    return {renderX_ - hw, renderY_ - hh, renderX_ + hw, renderY_ + hh};
}

void Camera2D::worldToScreen(double wx, double wy, double& sx, double& sy) const {
    sx = (wx - renderX_) * zoom + vw_ / 2.0;
    sy = (wy - renderY_) * zoom + vh_ / 2.0;
}

void Camera2D::screenToWorld(double sx, double sy, double& wx, double& wy) const {
    wx = renderX_ + (sx - vw_ / 2.0) / zoom;
    wy = renderY_ + (sy - vh_ / 2.0) / zoom;
}

}  // namespace mm
