#pragma once
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/world/mesh_collision.hpp"

namespace game {

struct OpenWayLimits {
    float cell = 1.0f, reached = 2.0f, margin = 60.0f, deepestDrop = 3.0f;
    float bodyRadius = 0.38f, bodyHeight = 1.8f;
    int mostCells = 25000;
};

std::vector<mm::Vec2> findOpenWay(const mm::MeshCollisionBvh& world, mm::Vec3 from, mm::Vec2 to, const OpenWayLimits& limits = {});

}
