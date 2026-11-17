#pragma once
// Pedestrian navigation for the open-world NPCs (no GPU, deterministic): a graph over the city's
// walkable network (CityNav), A* with a route cache, corridor string pulling within the lane widths,
// a uniform spatial hash for neighbour queries and ORCA local avoidance (reciprocal velocity obstacles).
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/content/city.hpp"

namespace game {

/** Small synthetic town for unit tests: `nx` x `nz` blocks of `block` metres with sidewalk rings,
 * crossings, a plaza ring in the middle block and a few POIs of every kind. */
CityNav makeTestTown(mm::Vec2 origin, int nx = 3, int nz = 3, float block = 24.0f);

class NavGraph {
public:
    NavGraph() = default;
    explicit NavGraph(const CityNav& nav);

    const CityNav& data() const { return nav_; }
    int nodeCount() const { return int(nav_.nodes.size()); }
    mm::Vec2 nodePos(int n) const { return nav_.nodes[size_t(n)].pos; }
    bool empty() const { return nav_.nodes.empty(); }

    /** Nearest node to p (grid accelerated). -1 for an empty graph. */
    int nearestNode(mm::Vec2 p) const;
    /** Appends the nodes within `radius` of p to `out`, nearest first (ties by index). */
    void nodesNear(mm::Vec2 p, float radius, std::vector<int>& out) const;
    /** Cheapest node sequence from -> to (pedestrians prefer sidewalks over roadway). Cached; deterministic. */
    bool route(int from, int to, std::vector<int>& nodes);
    /** Route length in metres along the nodes (no cost multipliers). */
    float routeLength(const std::vector<int>& nodes) const;
    /**
     * Walkable polyline from `from` to `goal` via the route between the nearest node of `from` and
     * `goalNode`, string-pulled (funnel algorithm) inside the corridor of the edges' widths, shrunk by
     * `radius`. `keepRight` in [0, 1) narrows the corridor to its right part so that opposing streams
     * use different sides. Returns false when the goal is unreachable.
     */
    bool findPath(mm::Vec2 from, int goalNode, mm::Vec2 goal, float radius, float keepRight, std::vector<mm::Vec2>& out);
    /** Width of the edge a-b (0 if they are not connected). */
    float edgeWidth(int a, int b) const;

    struct Stats {
        int searches = 0, cacheHits = 0, expanded = 0;
    };
    Stats stats;

private:
    struct Arc {
        int to;
        float len, cost, width;
    };
    CityNav nav_;
    std::vector<int> arcStart_;  // CSR adjacency
    std::vector<Arc> arcs_;
    // node grid for nearestNode()
    float x0_ = 0, z0_ = 0, cell_ = 16;
    int gw_ = 0, gh_ = 0;
    std::vector<int> gridStart_, gridItems_;
    std::unordered_map<uint64_t, std::vector<int>> cache_;
    // A* scratch (single-threaded use: NpcSim resolves path requests serially)
    std::vector<float> g_;
    std::vector<int> parent_, stamp_;
    int stampId_ = 0;
};

/** Uniform grid over points, rebuilt each tick with a counting sort (no per-tick allocation once warm). */
class SpatialHash {
public:
    void build(const std::vector<mm::Vec2>& points, float cell);
    /** Calls fn(index) for every point within `radius` of p (unordered by distance, stable order). */
    template <typename F>
    void query(mm::Vec2 p, float radius, F&& fn) const {
        if (points_ == nullptr || w_ == 0) return;
        const int cx0 = cellX(p.x - radius), cx1 = cellX(p.x + radius), cz0 = cellZ(p.y - radius), cz1 = cellZ(p.y + radius);
        const float r2 = radius * radius;
        for (int cz = cz0; cz <= cz1; ++cz)
            for (int cx = cx0; cx <= cx1; ++cx) {
                const int c = cz * w_ + cx;
                for (int k = start_[size_t(c)]; k < start_[size_t(c) + 1]; ++k) {
                    const int i = items_[size_t(k)];
                    const mm::Vec2 d = (*points_)[size_t(i)] - p;
                    if (dot(d, d) <= r2) fn(i);
                }
            }
    }

private:
    int cellX(float x) const { return std::clamp(int((x - x0_) / cell_), 0, w_ - 1); }
    int cellZ(float z) const { return std::clamp(int((z - z0_) / cell_), 0, h_ - 1); }
    const std::vector<mm::Vec2>* points_ = nullptr;
    float x0_ = 0, z0_ = 0, cell_ = 4;
    int w_ = 0, h_ = 0;
    std::vector<int> start_, items_, cellOf_;
};

/** ORCA (van den Berg et al. 2011) in 2D: the velocity closest to `preferred` that is collision free
 * for `horizon` seconds against every neighbour, sharing the avoidance effort by `responsibility`. */
struct OrcaAgent {
    mm::Vec2 pos, vel;
    float radius = 0.35f;
    float responsibility = 0.5f;  // 0.5: the other agent avoids too; 1: it does not (players, walls)
    float horizon = 2.0f;         // seconds of look-ahead (obstacles use a shorter one)
};
mm::Vec2 orcaVelocity(mm::Vec2 pos, mm::Vec2 vel, float radius, mm::Vec2 preferred, float maxSpeed, const OrcaAgent* others, int count,
                      float dt);

}  // namespace game
