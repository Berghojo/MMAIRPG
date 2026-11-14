#pragma once
#include <cmath>

#include "engine/core/vecmath.hpp"

namespace mm {

/**
 * Third-person orbit camera around a target. World positions are doubles; the GPU gets
 * everything relative to `origin()` (camera-relative rendering, exact at any distance).
 */
class Camera3D {
public:
    double tx = 0, ty = 0, tz = 0;  // target (world, tiles)
    float yaw = 0;                  // radians, 0 = looking towards -Z
    float pitch = 0.95f;            // radians above the horizon
    float distance = 16;
    float fovY = 0.75f;
    float zNear = 0.3f, zFar = 260;

    void update(int width, int height) {
        width_ = width;
        height_ = height;
        ox_ = std::floor(tx / 256) * 256;
        oz_ = std::floor(tz / 256) * 256;
        const Vec3 t = target();
        const Vec3 back{std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
        eye_ = t + back * distance;
        view_ = Mat4::lookAt(eye_, t, {0, 1, 0});
        proj_ = Mat4::perspective(fovY, float(width) / float(std::max(1, height)), zNear, zFar);
        viewProj_ = proj_ * view_;
        forward_ = normalize(t - eye_);
        right_ = normalize(cross(forward_, {0, 1, 0}));
        up_ = cross(right_, forward_);
    }

    /** Origin-relative positions. */
    Vec3 target() const { return {float(tx - ox_), float(ty), float(tz - oz_)}; }
    Vec3 eye() const { return eye_; }
    Vec3 rel(double x, double y, double z) const { return {float(x - ox_), float(y), float(z - oz_)}; }
    double originX() const { return ox_; }
    double originZ() const { return oz_; }

    const Mat4& view() const { return view_; }
    const Mat4& proj() const { return proj_; }
    const Mat4& viewProj() const { return viewProj_; }
    Vec3 forward() const { return forward_; }
    Vec3 right() const { return right_; }
    Vec3 up() const { return up_; }
    int width() const { return width_; }
    int height() const { return height_; }

    /** World -> screen pixels (top-left origin). Returns false if behind the camera. */
    bool worldToScreen(double x, double y, double z, double& sx, double& sy) const {
        const Vec3 p = rel(x, y, z);
        const Vec4 c = viewProj_ * Vec4{p.x, p.y, p.z, 1};
        if (c.w <= 0.01f) return false;
        sx = (c.x / c.w * 0.5 + 0.5) * width_;
        sy = (0.5 - c.y / c.w * 0.5) * height_;
        return true;
    }

private:
    int width_ = 1, height_ = 1;
    double ox_ = 0, oz_ = 0;
    Vec3 eye_, forward_, right_, up_;
    Mat4 view_, proj_, viewProj_;
};

}  // namespace mm
