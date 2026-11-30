#pragma once
#include <cstdint>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/render/mesh.hpp"

namespace mm {

enum CollisionFlags : uint8_t {
    COL_WALKABLE = 1,
    COL_SOLID = 2,
};

struct CollisionTri {
    Vec3 a, b, c;
    Vec3 normal;
    Vec3 bmin, bmax;
    uint8_t flags = COL_WALKABLE | COL_SOLID;
};

struct CollisionNode {
    Vec3 bmin, bmax;
    int left = -1;
    int right = -1;
    int first = 0;
    int count = 0;
};

class MeshCollisionBvh {
public:
    void clear();
    void addMesh(const MeshData& mesh, const Mat4& xform, uint8_t flags = COL_WALKABLE | COL_SOLID);
    void build();

    bool empty() const { return tris_.empty(); }
    Vec3 boundsMin() const { return nodes_.empty() ? Vec3{} : nodes_[0].bmin; }
    Vec3 boundsMax() const { return nodes_.empty() ? Vec3{} : nodes_[0].bmax; }
    const std::vector<CollisionTri>& triangles() const { return tris_; }

    bool groundHeight(float x, float z, float refY, float maxStepUp, float& outY, Vec3* outNormal = nullptr) const;
    Vec3 resolveCapsule(Vec3 feetPos, float radius, float height) const;
    bool raycast(Vec3 origin, Vec3 dir, float maxDist, float& outT, Vec3* outNormal = nullptr) const;

private:
    int buildRange(int begin, int end);

    std::vector<CollisionTri> tris_;
    std::vector<int> indices_;
    std::vector<CollisionNode> nodes_;
};

}
