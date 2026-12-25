#pragma once
#include "engine/core/vecmath.hpp"

namespace mm {

/** Perspective camera with reverse-Z infinite projection. */
struct Camera {
    Vec3 eye{0, 10, 10};
    Vec3 target{0, 0, 0};
    float fovY = 0.9f;
    float zNear = 0.1f;
    int width = 1, height = 1;

    Vec2 jitter{0, 0};
    Mat4 view, proj, viewProj, invViewProj;
    Mat4 unjitteredProj, unjitteredViewProj, unjitteredInvViewProj;
    Frustum frustum;
    Vec3 forward, right, up;

    void update(int w, int h) {
        width = w;
        height = h;
        view = Mat4::lookAt(eye, target, {0, 1, 0});
        unjitteredProj = Mat4::perspectiveReverseZ(fovY, float(w) / float(h > 0 ? h : 1), zNear);
        unjitteredViewProj = unjitteredProj * view;
        unjitteredInvViewProj = unjitteredViewProj.inverse();
        proj = unjitteredProj;
        proj(0, 2) = -jitter.x;
        proj(1, 2) = -jitter.y;
        viewProj = proj * view;
        invViewProj = viewProj.inverse();
        frustum = Frustum::fromMatrix(unjitteredViewProj);
        forward = normalize(target - eye);
        right = normalize(cross(forward, {0, 1, 0}));
        up = cross(right, forward);
    }
    float aspect() const { return float(width) / float(height > 0 ? height : 1); }

    /** World -> screen pixels (top-left origin); false if behind the camera. */
    bool worldToScreen(Vec3 p, float& sx, float& sy) const {
        const Vec4 c = viewProj * Vec4{p.x, p.y, p.z, 1};
        if (c.w <= 0.05f) return false;
        sx = (c.x / c.w * 0.5f + 0.5f) * float(width);
        sy = (0.5f - c.y / c.w * 0.5f) * float(height);
        return true;
    }
};

}  // namespace mm
