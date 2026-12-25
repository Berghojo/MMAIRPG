#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <queue>
#include <unordered_map>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace game {

/** A walkable line from the place where a horde gathers to the place it is after, with the free room beside it. */
struct HordeWay {
    struct Point {
        mm::Vec3 at;
        float along = 0, left = 0, right = 0;
    };
    std::vector<Point> points;

    float length() const { return points.empty() ? 0.0f : points.back().along; }
    Point pointAt(float along) const;
    mm::Vec2 headingAt(float along) const;
    mm::Vec2 placeAt(float along, float side) const;
    float nearestAlong(mm::Vec2 at, float from, float to) const;
};

using GroundProbe = std::function<bool(mm::Vec2 to, float& floor)>;

/** Searches the ground around a goal a few cells at a time, so that a whole district costs no noticeable frame. */
class HordeScout {
public:
    HordeScout(mm::Vec2 goal, mm::Vec2 start, float floor, size_t attempt);
    void search(const GroundProbe& probe, int cells);
    bool finished() const { return finished_; }
    mm::Vec2 goal() const { return goal_; }
    size_t attempt() const { return attempt_; }
    bool walledIn() const { return finished_ && farthest_ < TOO_SHORT; }
    std::shared_ptr<const HordeWay> choose(const GroundProbe& probe, mm::Vec2 wanted, const std::vector<mm::Vec2>& used, const std::vector<mm::Vec2>& heroes) const;

private:
    struct Cell {
        int x = 0, z = 0, parent = -1;
        float height = 0, cost = 0;
        bool closed = false;
    };
    struct Open {
        float cost = 0;
        int cell = 0;
        bool operator<(const Open& o) const { return cost != o.cost ? cost > o.cost : cell > o.cell; }
    };
    mm::Vec2 place(const Cell& c) const;
    bool reach(const GroundProbe& probe, const Cell& from, Cell& to) const;
    std::shared_ptr<const HordeWay> wayFrom(const GroundProbe& probe, int cell) const;

    static constexpr float TOO_SHORT = 38.0f;
    mm::Vec2 goal_, start_;
    size_t attempt_ = 0;
    float farthest_ = 0;
    std::vector<Cell> cells_;
    std::unordered_map<uint32_t, int> known_;
    std::priority_queue<Open> open_;
    bool finished_ = false;
};

struct HordeColumn {
    int id = 0;
    std::shared_ptr<const HordeWay> way;
    int strength = 0;
    float front = 0, pace = 0, age = 0;
    bool charging = false, heralded = false;
};

struct HordeSighting {
    mm::Vec3 head;
    int strength = 0;
};

inline constexpr int HORDE_FILES = 7;
inline constexpr float HORDE_ROW_SPACING = 1.7f;
inline int hordeRows(int strength) { return (strength + HORDE_FILES - 1) / HORDE_FILES; }
float hordeSide(int rank);
const char* compassName(mm::Vec2 direction);

}
