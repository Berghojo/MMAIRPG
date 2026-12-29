#pragma once
#include <queue>
#include <unordered_map>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/world/mesh_collision.hpp"

namespace game {

struct OpenWayLimits {
    float cell = 1.0f, reached = 2.0f, margin = 60.0f, deepestDrop = 3.0f;
    float bodyRadius = 0.38f, bodyHeight = 1.8f;
    int mostCells = 25000;
};

/** A search on foot across the collision mesh that can be spread over many ticks: it costs about 4 us per cell. */
class OpenWaySearch {
public:
    OpenWaySearch(mm::Vec3 from, mm::Vec2 to, const OpenWayLimits& limits);
    /** Looks at `cells` more cells; true once the search is over. */
    bool advance(const mm::MeshCollisionBvh& world, int cells);
    /** The way to the target, or to the nearest place found so far. */
    std::vector<mm::Vec2> way() const;

private:
    struct Visited {
        int x = 0, z = 0, parent = -1;
        float height = 0, cost = 0;
        bool closed = false;
    };
    struct Open {
        float estimate = 0;
        int node = 0;
        bool operator<(const Open& o) const { return estimate != o.estimate ? estimate > o.estimate : node > o.node; }
    };
    mm::Vec2 place(const Visited& v) const;

    OpenWayLimits limits_;
    mm::Vec2 start_, to_, low_, high_;
    std::vector<Visited> visited_;
    std::unordered_map<uint32_t, int> known_;
    std::priority_queue<Open> open_;
    int nearest_ = 0, expanded_ = 0;
    float shortfall_ = 0;
};

std::vector<mm::Vec2> findOpenWay(const mm::MeshCollisionBvh& world, mm::Vec3 from, mm::Vec2 to, const OpenWayLimits& limits = {});

}
