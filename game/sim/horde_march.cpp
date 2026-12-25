#include "game/sim/horde_march.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace game {
using namespace mm;

namespace {
constexpr float CELL = 1.5f;
constexpr int STRIDES = 2;
constexpr int CELL_OFFSET = 1 << 15;
constexpr float FARTHEST = 100.0f, NEAREST = 62.0f;
constexpr float LEAST_AIR_DISTANCE = 30.0f, CLEAR_OF_HEROES = 40.0f;
constexpr float WIDEST_SIDE = 5.0f, SIDE_STEP = 0.8f;
constexpr float WANTED_SIDE = 25.0f, FRESH_SIDE = 45.0f, NEAR_HERO_PENALTY = 80.0f, ROOM_VALUE = 3.0f;
constexpr int SMOOTHING_REACH = 3;
constexpr int CANDIDATE_STRIDE = 31;
constexpr std::array<std::array<int, 2>, 8> NEIGHBOURS{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}}};

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
uint32_t cellKey(int x, int z) { return uint32_t(x + CELL_OFFSET) << 16 | uint32_t(z + CELL_OFFSET); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
Vec2 directionOf(Vec2 v) { return length(v) > 1e-3f ? normalize(v) : Vec2{0, 1}; }

float roomBeside(const GroundProbe& probe, Vec3 at, Vec2 side) {
    float floor = at.y, room = 0;
    while (room + SIDE_STEP <= WIDEST_SIDE && probe(flat(at) + side * (room + SIDE_STEP), floor)) room += SIDE_STEP;
    return room;
}
}

HordeWay::Point HordeWay::pointAt(float along) const {
    if (points.empty()) return {};
    const auto next = std::lower_bound(points.begin(), points.end(), along, [](const Point& p, float a) { return p.along < a; });
    if (next == points.begin()) return points.front();
    if (next == points.end()) return points.back();
    const Point &a = *(next - 1), &b = *next;
    const float t = (along - a.along) / std::max(1e-3f, b.along - a.along);
    return {a.at + (b.at - a.at) * t, along, mix(a.left, b.left, t), mix(a.right, b.right, t)};
}

Vec2 HordeWay::headingAt(float along) const { return directionOf(flat(pointAt(along + CELL).at) - flat(pointAt(along - CELL).at)); }

Vec2 HordeWay::placeAt(float along, float side) const {
    const Point p = pointAt(along);
    const Vec2 heading = headingAt(along);
    return flat(p.at) + Vec2{heading.y, -heading.x} * (side < 0 ? side * p.left : side * p.right);
}

HordeScout::HordeScout(Vec2 goal, Vec2 start, float floor, size_t attempt)
    : goal_(goal), start_(start), attempt_(attempt), cells_{{0, 0, -1, floor, 0, false}}, known_{{cellKey(0, 0), 0}} {
    open_.push({0, 0});
}

Vec2 HordeScout::place(const Cell& c) const { return start_ + Vec2{float(c.x), float(c.z)} * CELL; }

bool HordeScout::reach(const GroundProbe& probe, const Cell& from, Cell& to) const {
    const Vec2 a = place(from), b = place(to);
    to.height = from.height;
    for (int k = 1; k <= STRIDES; ++k)
        if (!probe(a + (b - a) * (float(k) / float(STRIDES)), to.height)) return false;
    return true;
}

void HordeScout::search(const GroundProbe& probe, int cells) {
    while (cells > 0 && !open_.empty()) {
        const int current = open_.top().cell;
        open_.pop();
        if (cells_[size_t(current)].closed) continue;
        cells_[size_t(current)].closed = true;
        --cells;
        const Cell here = cells_[size_t(current)];
        farthest_ = std::max(farthest_, here.cost);
        for (const auto& step : NEIGHBOURS) {
            Cell next{here.x + step[0], here.z + step[1], current, 0, 0, false};
            next.cost = here.cost + length(place(next) - place(here));
            if (next.cost > FARTHEST) continue;
            const auto found = known_.find(cellKey(next.x, next.z));
            if (found != known_.end() && (cells_[size_t(found->second)].closed || cells_[size_t(found->second)].cost <= next.cost)) continue;
            if (!reach(probe, here, next)) continue;
            const int index = found != known_.end() ? found->second : int(cells_.size());
            if (found != known_.end()) cells_[size_t(index)] = next;
            else {
                cells_.push_back(next);
                known_.emplace(cellKey(next.x, next.z), index);
            }
            open_.push({next.cost, index});
        }
    }
    finished_ = open_.empty();
}

std::shared_ptr<const HordeWay> HordeScout::wayFrom(const GroundProbe& probe, int cell) const {
    std::vector<Vec3> raw;
    for (int at = cell; at >= 0; at = cells_[size_t(at)].parent) {
        const Vec2 spot = place(cells_[size_t(at)]);
        raw.push_back({spot.x, cells_[size_t(at)].height, spot.y});
    }
    auto way = std::make_shared<HordeWay>();
    for (int i = 0; i < int(raw.size()); ++i) {
        const int reach = std::min({SMOOTHING_REACH, i, int(raw.size()) - 1 - i});
        Vec3 sum{};
        for (int k = i - reach; k <= i + reach; ++k) sum = sum + raw[size_t(k)];
        const Vec3 mean = sum * (1.0f / float(2 * reach + 1));
        float floor = raw[size_t(i)].y;
        const Vec3 at = probe(flat(mean), floor) ? Vec3{mean.x, floor, mean.z} : raw[size_t(i)];
        const float along = way->points.empty() ? 0.0f : way->points.back().along + length(flat(at) - flat(way->points.back().at));
        way->points.push_back({at, along, 0, 0});
    }
    for (HordeWay::Point& p : way->points) {
        const Vec2 heading = way->headingAt(p.along), right{heading.y, -heading.x};
        p.left = roomBeside(probe, p.at, right * -1.0f);
        p.right = roomBeside(probe, p.at, right);
    }
    return way;
}

std::shared_ptr<const HordeWay> HordeScout::choose(const GroundProbe& probe, Vec2 wanted, const std::vector<Vec2>& used, const std::vector<Vec2>& heroes) const {
    if (farthest_ < TOO_SHORT) return nullptr;
    const float enough = std::min(NEAREST, farthest_ * 0.85f);
    int best = -1;
    float bestScore = -1e9f;
    for (size_t i = 0; i < cells_.size(); i += CANDIDATE_STRIDE) {
        const Cell& c = cells_[i];
        const Vec2 at = place(c), out = at - goal_;
        if (c.cost < enough || length(out) < LEAST_AIR_DISTANCE) continue;
        const Vec2 direction = directionOf(out);
        float score = c.cost * 0.5f + WANTED_SIDE * dot(direction, directionOf(wanted));
        for (const Vec2 taken : used) score -= FRESH_SIDE * std::max(0.0f, dot(direction, taken));
        for (const Vec2 hero : heroes)
            if (length(hero - at) < CLEAR_OF_HEROES) score -= NEAR_HERO_PENALTY;
        const Vec3 spot{at.x, c.height, at.y};
        const Vec2 beside{direction.y, -direction.x};
        if (score + ROOM_VALUE * 2 * WIDEST_SIDE <= bestScore) continue;
        score += ROOM_VALUE * (roomBeside(probe, spot, beside) + roomBeside(probe, spot, beside * -1.0f));
        if (score > bestScore) bestScore = score, best = int(i);
    }
    return best < 0 ? nullptr : wayFrom(probe, best);
}

float HordeWay::nearestAlong(Vec2 at, float from, float to) const {
    float best = from, distance = 1e9f;
    for (const Point& p : points)
        if (const float d = mm::length(flat(p.at) - at); p.along >= from && p.along <= to && d < distance) distance = d, best = p.along;
    return best;
}

float hordeSide(int rank) {
    const int file = rank % HORDE_FILES;
    const float step = 2.0f / float(HORDE_FILES - 1);
    return float((file + 1) / 2) * step * (file % 2 ? 1.0f : -1.0f);
}

const char* compassName(Vec2 direction) {
    static constexpr std::array<const char*, 8> NAMES{"Norden", "Nordosten", "Osten", "Suedosten", "Sueden", "Suedwesten", "Westen", "Nordwesten"};
    const float turn = std::atan2(direction.x, -direction.y) / (2 * PI) * 8.0f;
    return NAMES[size_t((int(std::lround(turn)) + 8) % 8)];
}

}
