#pragma once
#include <memory>

#include "engine/core/vecmath.hpp"
#include "engine/gfx/gpu.hpp"
#include "engine/gfx/shader.hpp"

namespace mm {

/**
 * Physically based single-scattering atmosphere (Rayleigh + Mie, Nishita-style ray march).
 * Renders a small equirectangular sky-radiance LUT that drives the sky, aerial perspective and
 * image based ambient light. The LUT is only re-rendered when the sun moved noticeably.
 */
class Atmosphere {
public:
    Atmosphere();
    ~Atmosphere();
    /** Returns true if the LUT was re-rendered this frame. */
    bool update(Vec3 sunDir, bool force = false);
    const GpuTexture& lut() const { return lut_; }

    /** Sun radiance arriving at ground level (CPU evaluation of the same model). */
    static Vec3 sunRadiance(Vec3 sunDir);
    static constexpr float SUN_INTENSITY = 20.0f;

private:
    GpuTexture lut_;
    FrameTarget target_;
    std::unique_ptr<Shader> shader_;
    Vec3 lastSun_{0, -2, 0};
    gl::GLuint vao_ = 0;
};

}  // namespace mm
