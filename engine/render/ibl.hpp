#pragma once
#include <memory>

#include "engine/core/vecmath.hpp"
#include "engine/gfx/gpu.hpp"
#include "engine/gfx/shader.hpp"

namespace mm {

class IblEnvironment {
public:
    IblEnvironment();
    ~IblEnvironment();

    void updateFromEquirect(const GpuTexture& equirect, Vec3 groundBounce, float intensity, bool force = false);
    void setGroundBounce(Vec3 bounce, float intensity);

    const GpuTexture& irradiance() const { return irradiance_; }
    const GpuTexture& prefilter() const { return prefilter_; }
    const GpuTexture& brdfLut() const { return brdfLut_; }

private:
    void bakeBrdfLut();

    GpuTexture irradiance_;
    GpuTexture prefilter_;
    GpuTexture brdfLut_;
    FrameTarget target_;
    std::unique_ptr<Shader> irradianceShader_;
    std::unique_ptr<Shader> prefilterShader_;
    std::unique_ptr<Shader> brdfShader_;
    gl::GLuint vao_ = 0;
    Vec3 lastBounce_{0.18f, 0.14f, 0.10f};
    float lastIntensity_ = 1.0f;
    gl::GLuint lastSourceId_ = 0;
};

}  // namespace mm
