#pragma once
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

#include "engine/core/jobs.hpp"
#include "engine/gfx/gpu.hpp"
#include "engine/gfx/shader.hpp"
#include "engine/render/gpu_cull.hpp"
#include "engine/render/mesh.hpp"
#include "engine/terrain/heightfield.hpp"

namespace mm {

/** GPU instance record (std430 + vertex attribute compatible). */
struct VegInstance {
    float x, y, z, scale;
    float rot, type, seed, pad;
};

struct VegetationType {
    MeshHandle lod0, lod1;
    float lodDistance = 60;
    float maxDistance = 400;
    float collisionRadius = 0.3f;  // at scale 1 (0 = no collision)
};

/** Deterministic placement rule evaluated on a jittered grid inside every world cell. */
struct PlacementRule {
    int type = 0;
    float spacing = 6;  // grid spacing in metres
    float minScale = 0.8f, maxScale = 1.2f;
    /** Probability [0,1] of a candidate at (x, z) with terrain height h and normal n. */
    std::function<float(float x, float z, float h, Vec3 n, uint32_t hash)> density;
};

struct Collider {
    float x, z, radius;
};

/**
 * Streams vegetation around the camera and renders it GPU-driven:
 *  - CPU: deterministic placement per 64 m cell on worker threads, uploaded into fixed slots
 *  - GPU: one compute pass culls every instance against the camera and all shadow cascades,
 *         selects the LOD and appends to compact lists + indirect draw commands
 *  - draw: one glMultiDrawElementsIndirect per view for all vegetation types and LODs
 */
class VegetationSystem {
public:
    static constexpr float CELL = 64.0f;
    static constexpr int CELL_RADIUS = 7;
    static constexpr int SLOTS_PER_CELL = 320;
    static constexpr int MAX_VIEWS = CullViews::MAX;
    static constexpr uint32_t CAPACITY = 12288;  // per (view, type, lod)
    /** Quality knobs: LOD switch distance and view distance multipliers, LOD1 for shadow casters. */
    float lodScale = 1.0f, distanceScale = 1.0f;
    bool shadowLod1 = false;

    VegetationSystem(JobSystem& jobs, const Heightfield& hf, const MeshPool& pool, std::vector<VegetationType> types,
                     std::vector<PlacementRule> rules);
    ~VegetationSystem();

    /** Streams cells in/out around `cam`. `budget` = max cells generated per call (0 = all). */
    void update(Vec3 cam, int budget);
    /** GPU culling for view 0 (camera) and views 1.. (cascades). */
    void cull(const CullViews& views, Vec3 cam);
    void draw(int view);
    void rebindPool();
    void colliders(float x, float z, float radius, std::vector<Collider>& out) const;
    size_t instanceCount() const { return liveInstances_; }
    size_t cellCount() const { return cells_.size(); }

private:
    struct Cell {
        int cx, cz, slot;
        std::vector<VegInstance> instances;
    };
    void generate(Cell& c) const;

    JobSystem& jobs_;
    const Heightfield& hf_;
    const MeshPool& pool_;
    std::vector<VegetationType> types_;
    std::vector<PlacementRule> rules_;
    std::unordered_map<int64_t, std::unique_ptr<Cell>> cells_;
    std::vector<int> freeSlots_;
    std::vector<VegInstance> emptySlot_;
    std::vector<VegInstance> slotScratch_;
    Buffer instances_, visible_, commands_, commandTemplate_, typeInfo_;
    std::unique_ptr<Shader> cull_;
    gl::GLuint vao_ = 0;
    int totalSlots_;
    size_t liveInstances_ = 0;
};

}  // namespace mm
