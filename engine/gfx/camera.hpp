#pragma once

namespace mm {

struct Bounds {
    double x0, y0, x1, y1;
};

/**
 * 2D camera with camera-relative rendering. World coordinates are doubles (16 px per tile)
 * and grow without bound in an endless world; GPU floats are 32 bit, so everything is
 * uploaded relative to a coarse render origin near the camera.
 */
class Camera2D {
public:
    double x = 0, y = 0;  // centre in world px
    int zoom = 3;         // device px per world px (integer = crisp pixel art)
    int minZoom = 1, maxZoom = 10;

    void setZoom(int z) { zoom = z < minZoom ? minZoom : (z > maxZoom ? maxZoom : z); }
    /** Call once per frame before rendering. */
    void prepare(int viewportWidth, int viewportHeight);

    double renderX() const { return renderX_; }
    double renderY() const { return renderY_; }
    double originX() const { return originX_; }
    double originY() const { return originY_; }
    /** Camera centre relative to the render origin (u_cam in shaders). */
    float relX() const { return float(renderX_ - originX_); }
    float relY() const { return float(renderY_ - originY_); }
    int viewportWidth() const { return vw_; }
    int viewportHeight() const { return vh_; }

    Bounds bounds(double margin = 0) const;
    void worldToScreen(double wx, double wy, double& sx, double& sy) const;
    void screenToWorld(double sx, double sy, double& wx, double& wy) const;

private:
    int vw_ = 1, vh_ = 1;
    double renderX_ = 0, renderY_ = 0, originX_ = 0, originY_ = 0;
};

}  // namespace mm
