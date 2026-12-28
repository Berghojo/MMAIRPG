#pragma once
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

#include "engine/gfx/gpu.hpp"
#include "engine/gfx/shader.hpp"
#include "engine/render/camera.hpp"
#include "engine/render/ground_plants.hpp"

namespace mm {

/**
 * Fully GPU-generated grass: a compute shader scatters clumps on a jittered grid around the
 * camera every frame (terrain height, slope and forest density decide where grass grows),
 * frustum-culls them and appends to an instance buffer with an indirect draw command.
 * The vertex shader builds curved, wind-animated blades from the instance data (vertex pulling),
 * so there is no CPU work and no mesh memory at all.
 * On authored maps the ground comes from a sampler: a window of height and plant kind follows the camera (`followGround`)
 * and the same shaders grow lawn, crops, scrub or glowing sprouts from it.
 */
class GrassSystem {
public:
    GrassSystem();
    ~GrassSystem();
    void generate(const Camera& cam);
    void draw();
    /** The authored ground; an empty sampler returns to the generated world. */
    void setGround(PlantSampler sampler, std::vector<PlantLook> looks);
    bool onAuthoredGround() const { return bool(sampler_); }
    void followGround(Vec3 eye);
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
    static constexpr int WINDOW = 160;
    static constexpr float WINDOW_CELL = 0.5f;
    static constexpr int REFRESHED_PER_FRAME = 500;

    Buffer instances_, command_, commandTemplate_, window_;
    std::unique_ptr<Shader> compute_, groundCompute_, render_;
    PlantSampler sampler_;
    std::vector<PlantLook> looks_;
    std::vector<PlantSpot> spots_;
    std::vector<int32_t> spotX_, spotZ_;
    std::vector<uint8_t> waiting_;
    int windowX_ = std::numeric_limits<int>::max(), windowZ_ = std::numeric_limits<int>::max(), open_ = 0;
    gl::GLuint vao_ = 0;
};

}  // namespace mm
