#pragma once
#include <vector>

#include "engine/render/mesh.hpp"
#include "engine/world/mesh_collision.hpp"
#include "game/content/boss_route.hpp"

namespace game {

/** A few metres of the rubble a titan leaves behind: drawn and walked on as the same mesh, relative to `middle`. */
struct SwathPiece {
    struct Heap {
        mm::Vec3 at;
        float yaw = 0, scale = 1;
        bool roof = false;
    };
    int edge = 0;
    float from = 0, until = 0;  // metres along the edge
    mm::Vec3 middle;
    mm::MeshData mesh;
    std::vector<Heap> heaps;
};

struct SwathSource {
    const mm::MeshCollisionBvh& ground;  // with the houses in the way already fallen
    float referenceHeight = 0;
    float halfWidth = 8;
};

/** Fills foundations, pits and ledges on the titan's way along `edge` until a hero can simply walk there. Level ground stays bare. */
std::vector<SwathPiece> swathAlong(const SwathSource& source, const BossRouteGraph& graph, int edge);

}  // namespace game
