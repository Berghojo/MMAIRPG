#pragma once
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/render/mesh.hpp"
#include "engine/world/terrain_grid.hpp"

namespace mm {

enum CollisionFlags : uint8_t {
    COL_WALKABLE = 1,
    COL_SOLID = 2,
};

constexpr uint8_t UNKNOWN_MATERIAL = 0;

struct CollisionTri {
    Vec3 a, b, c;
    Vec3 normal;
    Vec3 bmin, bmax;
    uint8_t flags = COL_WALKABLE | COL_SOLID;
    uint8_t material = UNKNOWN_MATERIAL;
    int prop = -1;
};

struct CollisionNode {
    Vec3 bmin, bmax;
    int left = -1;
    int right = -1;
    int first = 0;
    int count = 0;
};

class MeshCollisionBvh;

/** A shared local-space BVH placed in the world (yaw, translation and a scale that is equal on x and z). */
struct CollisionInstance {
    const MeshCollisionBvh* shape = nullptr;
    Mat4 xform, inverse;
    Vec3 bmin, bmax;
    float scaleXZ = 1.0f, scaleY = 1.0f;
    uint8_t flags = COL_WALKABLE | COL_SOLID;
    int building = -1;
    int prop = -1;
};

struct RazedBuilding {
    int building = -1;
    float height = 0;
};

class MeshCollisionBvh {
public:
    void clear();
    void addMesh(const MeshData& mesh, const Mat4& xform, uint8_t flags = COL_WALKABLE | COL_SOLID, uint8_t material = UNKNOWN_MATERIAL, int prop = -1);
    /** Adds `shape` (built, kept alive by the caller) without copying its triangles; false if the transform is not supported. */
    bool addInstance(const MeshCollisionBvh* shape, const Mat4& xform, uint8_t flags = COL_WALKABLE | COL_SOLID, int building = -1, int prop = -1);
    /** Takes a placed prop out of the way or puts it back; nobody may read the tree meanwhile. */
    void setPresent(int prop, bool present);
    void setTerrain(std::shared_ptr<const TerrainGrid> terrain) { terrain_ = std::move(terrain); }
    void setTerrainMaterials(std::vector<uint8_t> materials) { terrainMaterials_ = std::move(materials); }
    const TerrainGrid* terrain() const { return terrain_.get(); }
    void build();

    bool empty() const { return tris_.empty() && instances_.empty() && !terrain_; }
    Vec3 boundsMin() const { return bmin_; }
    Vec3 boundsMax() const { return bmax_; }
    const std::vector<CollisionTri>& triangles() const { return tris_; }
    size_t instanceCount() const { return instances_.size(); }

    float terrainHeight(float x, float z, float fallback) const;
    bool groundHeight(float x, float z, float refY, float maxStepUp, float& outY, Vec3* outNormal = nullptr) const;
    bool supportHeight(float x, float z, float refY, float maxStepUp, float footRadius, float& outY, Vec3* outNormal = nullptr) const;
    uint8_t floorMaterial(Vec3 feet, float reach) const;
    Vec3 resolveCapsule(Vec3 feetPos, float radius, float height) const;
    bool raycast(Vec3 origin, Vec3 dir, float maxDist, float& outT, Vec3* outNormal = nullptr, uint8_t* outMaterial = nullptr) const;
    void setOverlay(std::shared_ptr<const MeshCollisionBvh> overlay) { overlay_ = std::move(overlay); }
    void setRazed(std::vector<RazedBuilding> razed) { razed_ = std::move(razed); }

private:
    struct ColumnEntry {
        float bottom = 0, top = 0;
        int instance = 0;
    };
    /** The instances above every square of the map, in the order the tree would visit them. */
    struct ColumnIndex {
        float x0 = 0, z0 = 0;
        int cols = 0, rows = 0;
        std::vector<uint32_t> first;
        std::vector<ColumnEntry> entries;
        std::pair<const ColumnEntry*, const ColumnEntry*> around(float x, float z) const;
        bool covers(Vec2 start, Vec2 now, float radius) const;
    };
    static std::shared_ptr<const ColumnIndex> indexColumns(const std::vector<CollisionInstance>& instances, const std::vector<int>& order);
    std::vector<int> instanceVisitOrder() const;
    bool pushOutOfInstance(const CollisionInstance& in, Vec3& p, float radius, float yMin, float yMax) const;
    bool pushOutOfColumn(Vec3& p, float radius, float yMin, float yMax, bool& moved) const;
    bool pushOutOfInstances(Vec3& p, float radius, float yMin, float yMax) const;
    int buildRange(int begin, int end);
    int buildInstanceRange(int begin, int end);
    bool fallen(const CollisionInstance& in) const;
    const RazedBuilding* ruinOf(const CollisionInstance& in) const;
    float floorLimit(const CollisionInstance& in, float ceilY) const;
    bool brokenOffBelow(const CollisionInstance& in, float y) const;
    bool groundLocal(float x, float z, float ceilY, uint8_t mask, float& bestY, Vec3& bestN) const;
    void materialLocal(Vec3 feet, float ceilY, float& bestY, uint8_t& material) const;
    void terrainMaterial(Vec3 feet, float ceilY, float& bestY, uint8_t& material) const;
    bool pushLocal(Vec3& p, float radius, float yMin, float yMax, uint8_t mask) const;
    bool rayLocal(Vec3 origin, Vec3 dir, uint8_t mask, float& bestT, Vec3& bestN, uint8_t& material) const;

    std::vector<CollisionTri> tris_;
    std::vector<int> indices_;
    std::vector<CollisionNode> nodes_;
    std::vector<CollisionInstance> instances_;
    std::vector<int> instanceIndices_;
    struct PlacedProp {
        int instance = -1;
        std::vector<int> looseTriangles;
        uint8_t flags = 0;
    };
    std::unordered_map<int, PlacedProp> placedProps_;
    std::shared_ptr<const ColumnIndex> columns_;
    std::vector<CollisionNode> instanceNodes_;
    std::shared_ptr<const TerrainGrid> terrain_;
    std::vector<uint8_t> terrainMaterials_;
    Vec3 bmin_{}, bmax_{};
    std::shared_ptr<const MeshCollisionBvh> overlay_;
    std::vector<RazedBuilding> razed_;
};

}
