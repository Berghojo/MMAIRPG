#pragma once
#include <vector>

#include "engine/gfx/camera.hpp"
#include "engine/gfx/shader.hpp"
#include "engine/gfx/texture.hpp"
#include "engine/gfx/tilemap_renderer.hpp"

namespace mm {

/** Additive, instanced point lights with hard shadows raymarched through the tile grid. */
class LightRenderer {
public:
    explicit LightRenderer(gl::GLuint quad);
    ~LightRenderer();

    void render(const std::vector<PlacedLight>& lights, const Camera2D& camera, const Texture& tileInfo,
                float infoOriginX, float infoOriginY, float time);

private:
    static constexpr int FLOATS = 10;
    Shader shader_;
    gl::GLuint vao_ = 0, buffer_ = 0;
    std::vector<float> data_;
};

}  // namespace mm
