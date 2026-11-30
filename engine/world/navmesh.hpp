#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/world/mesh_collision.hpp"

namespace mm {

struct NavPoly {
    Vec3 verts[3];
    Vec3 center;
    int neighbors[3]{-1, -1, -1};
    float edgeWidth[3]{0, 0, 0};
};

class NavMesh {
public:
    void clear();
    bool buildFromCollision(const MeshCollisionBvh& col, float maxSlopeCos = 0.65f, float cell = 3.0f);
    bool saveBinary(const std::string& path) const;
    bool loadBinary(const std::string& path);

    bool empty() const { return polys_.empty(); }
    const std::vector<NavPoly>& polys() const { return polys_; }
    int nearestPoly(Vec3 p) const;
    bool findPath(Vec3 start, Vec3 goal, float radius, std::vector<Vec3>& out) const;

private:
    void buildSpatialGrid();

    std::vector<NavPoly> polys_;
    float x0_ = 0.0f, z0_ = 0.0f, cell_ = 6.0f;
    int gw_ = 0, gh_ = 0;
    std::vector<int> gridStart_, gridPolys_;
};

}
