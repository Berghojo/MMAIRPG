#pragma once
#include <memory>

#include "engine/gfx/gpu.hpp"
#include "engine/gfx/shader.hpp"
#include "engine/render/camera.hpp"

namespace mm {

/**
 * Fully GPU-generated grass: a compute shader scatters clumps on a jittered grid around the
 * camera every frame (terrain height, slope and forest density decide where grass grows),
 * frustum-culls them and appends to an instance buffer with an indirect draw command.
 * The vertex shader builds curved, wind-animated blades from the instance data (vertex pulling),
 * so there is no CPU work and no mesh memory at all.
 */
class GrassSystem {
public:
    GrassSystem();
    ~GrassSystem();
    void generate(const Camera& cam);
    void draw();
    void drawShadowless() { draw(); }
    float radius = 38.0f;
    float nearRadius = 12.0f;
    float cell = 0.15f;
    static constexpr uint32_t NEAR_CAPACITY = 60000;
    static constexpr uint32_t FAR_CAPACITY = 90000;
    // LOD0: 7 blades x 5 segments (27 vertices), LOD1: 3 wider blades x 2 segments (9 vertices)
    static constexpr int NEAR_VERTS = 7 * 27;
    static constexpr int FAR_VERTS = 3 * 9;

private:
    Buffer instances_, command_, commandTemplate_;
    std::unique_ptr<Shader> compute_, render_;
    gl::GLuint vao_ = 0;
};

}  // namespace mm
