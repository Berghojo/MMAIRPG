#pragma once
// GPU-driven instanced static props (the city's building modules, street furniture, ground).
//  - startup: all instances are uploaded once, sorted by type (persistent SSBO binding 10)
//  - per frame: one compute pass culls every instance against the camera and all shadow cascades,
//    picks a LOD from the camera distance and appends its index to a compact per (view, lod, type)
//    range (exact capacity: no overflow); then one glMultiDrawElementsIndirect per view
//  - CPU cost per frame: one buffer copy + two dispatches, independent of the instance count
#include <memory>
#include <vector>

#include "engine/gfx/gpu.hpp"
#include "engine/gfx/shader.hpp"
#include "engine/render/gpu_cull.hpp"
#include "engine/render/static_instance.hpp"

namespace mm {

class StaticProps {
public:
    static constexpr int MAX_VIEWS = CullViews::MAX;
    static constexpr int LODS = 3;
    /** SSBO bindings that stay bound for the draw shaders (instance data, type table). */
    static constexpr int INSTANCE_SSBO = 10, TYPE_SSBO = 11;
    float lodScale = 1.0f;

    /** `instances` must be sorted by type (params[0]). */
    StaticProps(const MeshPool& pool, std::vector<StaticPropType> types, const std::vector<StaticInstance>& instances);
    ~StaticProps();
    /** GPU culling for view 0 (camera) and views 1.. (cascades), like VegetationSystem::cull. */
    void cull(const CullViews& views, Vec3 cam);
    void draw(int view);
    void rebindPool(const MeshPool& pool);
    size_t instanceCount() const { return count_; }

private:
    std::vector<StaticPropType> types_;
    size_t count_ = 0;
    Buffer instances_, typeInfo_, visible_, commands_, commandTemplate_;
    std::unique_ptr<Shader> cull_;
    gl::GLuint vao_ = 0;
};

}  // namespace mm
