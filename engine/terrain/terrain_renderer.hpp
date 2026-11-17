#pragma once
#include <memory>
#include <vector>

#include "engine/gfx/gpu.hpp"
#include "engine/gfx/shader.hpp"
#include "engine/render/camera.hpp"
#include "engine/render/material_arrays.hpp"
#include "engine/terrain/heightfield.hpp"

namespace mm {

/**
 * CDLOD terrain (Strugar 2010): a quadtree is selected on the CPU every frame and every selected
 * node is drawn as an instance of one 33x33 grid. Heights and normals are computed in the vertex
 * shader from the shared height function; vertices morph smoothly towards the next coarser LOD,
 * so there are neither cracks nor popping. The whole ground is a single instanced draw call.
 */
class TerrainRenderer {
public:
    static constexpr int GRID = 32;
    static constexpr int LODS = 10;
    static constexpr float LEAF_SIZE = 16.0f;

    TerrainRenderer(const Heightfield& hf, MaterialArrays materials);
    ~TerrainRenderer();

    void select(const Camera& cam, float camAltitude);
    void drawMain(RingBuffer& ring, float camAltitude);
    /** Draws the selected nodes that intersect a shadow cascade (depth only). */
    void drawShadow(RingBuffer& ring, const Frustum& cascade, const Mat4& lightViewProj, float camAltitude);
    size_t nodeCount() const { return nodes_.size(); }
    /** Shadow casters are selected around the camera without view-frustum culling. */
    float shadowRange = 320.0f;
    /** Detail normals near the camera (one extra normal fetch). */
    bool detail = true;
    /** Parallax occlusion mapping: fade-out distance in metres (0 = off), search steps, relief depth in metres. */
    float parallaxRange = 0.0f;
    int parallaxSteps = 8;
    float parallaxDepth = 0.06f;
    const MaterialArrays& materials() const { return materials_; }
    float range(int lod) const { return ranges_[size_t(lod)]; }

private:
    struct Node {
        float x, z, size, lod;
    };
    void selectNode(float x, float z, int lod, const Camera& cam, float alt, bool shadow);
    void draw(RingBuffer& ring, const std::vector<Node>& nodes, Shader& s, float camAltitude);

    std::vector<Node> nodes_, shadowNodes_, scratch_;
    std::vector<float> ranges_;
    Buffer gridVbo_, gridIbo_;
    gl::GLuint vao_ = 0;
    gl::GLsizei indexCount_ = 0;
    std::unique_ptr<Shader> main_, shadow_;
    MaterialArrays materials_;
};

}  // namespace mm
