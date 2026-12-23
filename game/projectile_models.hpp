#pragma once
// Draws the skill projectiles and thrown props as their hand-made models (game/content/projectile_props.hpp).
#include <array>
#include <vector>

#include "engine/render/mesh.hpp"
#include "engine/render/renderer.hpp"
#include "game/content/projectile_props.hpp"
#include "game/sim/world_sim.hpp"

namespace game {

class ProjectileModels {
public:
    static constexpr int LODS = 3;
    /** Loads every prop asset and adds one mesh per LOD and material slot to the pool (before MeshPool::upload). */
    void load(mm::MeshPool& pool);
    /** Appends one instance per slot for every projectile in flight. */
    void append(const WorldSim& sim, const mm::Vec3& camera, std::vector<mm::DynamicInstance>& out) const;
    /** The device an ability left standing: the drone over its nest, the healing beacon. */
    void appendZone(const AbilityZone& zone, const mm::Vec3& camera, std::vector<mm::DynamicInstance>& out) const;
    /** Triangles of the prop at `lod` (0 when it did not load). */
    size_t triangles(ProjectileProp p, int lod) const { return triangles_[size_t(p)][size_t(lod)]; }

private:
    using SlotMeshes = std::array<mm::MeshHandle, SLOT_COUNT>;
    std::array<std::array<SlotMeshes, LODS>, size_t(ProjectileProp::Count)> meshes_{};
    std::array<std::array<size_t, LODS>, size_t(ProjectileProp::Count)> triangles_{};
    std::array<std::array<SlotMaterial, SLOT_COUNT>, size_t(ProjectileProp::Count)> palettes_{};

    void draw(ProjectileProp prop, const mm::Mat4& model, float distance, std::vector<mm::DynamicInstance>& out) const;
};

}  // namespace game
