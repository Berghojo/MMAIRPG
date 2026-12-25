#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace game {

struct DistrictNeed;

enum class Locomotion : uint8_t { Walk, Hover, Portal, Count };
constexpr uint8_t locomotionBit(Locomotion l) { return uint8_t(1u << unsigned(l)); }

struct FlagWeight {
    std::string flag;
    float per = 0;
};

struct BossRouteNode {
    std::string id, name, announce;
    mm::Vec2 at, field;
    std::vector<mm::Vec2> parts;
    float width = 20, clearance = 40;
    float halt = 40;
    uint8_t locomotion = locomotionBit(Locomotion::Walk);
    std::vector<std::string> objectives;
    std::vector<int> attacks, structures;
    std::vector<FlagWeight> delays;
    std::string trap;
};

struct BossRouteEdge {
    int from = 0, to = 0;
    std::vector<mm::Vec2> way, trail;
    Locomotion via = Locomotion::Walk;
    float length = 0, seconds = 0;
    float resistance = 1, destruction = 0, weight = 1;
    std::string condition;
    std::vector<DistrictNeed> needs;
    std::vector<FlagWeight> influences;
};

constexpr float NO_ROUTE = 1e9f;

struct BossRouteGraph {
    std::vector<BossRouteNode> nodes;
    std::vector<BossRouteEdge> edges;
    int start = 0, goal = 0;
    int leastSectors = 1;
    float longest = 1500;

    int node(const std::string& id) const;
    std::vector<int> leaving(int node) const;
    std::vector<mm::Vec2> line(int edge) const;
    std::vector<mm::Vec2> walk(int edge) const;
    float remaining(int from, const std::vector<int>& visited) const;
};

float polylineLength(const std::vector<mm::Vec2>& points);
mm::Vec2 alongPolyline(const std::vector<mm::Vec2>& points, float metres);
float nearestAlong(const std::vector<mm::Vec2>& points, mm::Vec2 from);

}
