#include "game/sim/titan_swath.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <map>
#include <queue>

#include "engine/core/rng.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float SLOPE = 0.5f, SHOULDER_SLOPE = 1.1f, SHOULDER = 5.0f;
constexpr float FIRST_STEP_UP = 1.35f, TALLEST_LEDGE = 5.0f, DEEPEST_FLOOR = 30.0f, TERRAIN_WITHIN = 12.0f;
constexpr float WORTH_FILLING = 0.12f, TUCKED_IN = 0.08f, BUMP = 0.09f, SKIRT = 4.0f;
constexpr float KNEE = 0.7f, TALLEST_BURIED = 3.2f, OVER_THE_TOP = 0.05f;
constexpr int BURYING_ROUNDS = 3;
constexpr float PIECE_METRES = 8.0f, TILE_METRES = 4.0f, HEAPS_PER_METRE = 0.05f;
constexpr uint32_t SWATH_SEED = 4177u;
constexpr float NOTHING = -1e9f;
constexpr std::array<std::array<int, 2>, 8> AROUND{{{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {-1, -1}, {1, -1}}};

float roll01(int x, int z) { return float(hashToFloat(hash2(SWATH_SEED, x, z))); }

struct Spot {
    float along = 0, aside = 1e9f;
    float floor = NOTHING, level = NOTHING, seenFrom = NOTHING;
    bool reached = false;
    float searchedAt = NOTHING;  // the level at which nothing was found in the way
};

class SwathGrid {
public:
    SwathGrid(const SwathSource& source, std::vector<Vec2> line) : source_(source), line_(std::move(line)) {
        measure();
        findFloors();
        for (int round = 0; round < BURYING_ROUNDS; ++round) {
            pileUp();
            if (!buryObstacles()) break;
        }
        pileUp();
    }

    std::vector<SwathPiece> pieces(int edge) const {
        std::map<int, SwathPiece> out;
        std::map<int, std::map<int, uint32_t>> corners;
        for (int z = 0; z + 1 < rows_; ++z)
            for (int x = 0; x + 1 < columns_; ++x) {
                if (!covered(x, z)) continue;
                const int number = int(spots_[index(x, z)].along / PIECE_METRES);
                addSquare(out[number], corners[number], x, z);
            }
        std::vector<SwathPiece> finished;
        for (auto& [number, piece] : out) {
            piece.edge = edge;
            piece.from = float(number) * PIECE_METRES, piece.until = piece.from + PIECE_METRES;
            settle(piece);
            finished.push_back(std::move(piece));
        }
        return finished;
    }

private:
    size_t index(int x, int z) const { return size_t(z) * size_t(columns_) + size_t(x); }
    bool inside(int x, int z) const { return x >= 0 && z >= 0 && x < columns_ && z < rows_; }
    Vec2 place(int x, int z) const { return corner_ + Vec2{float(x), float(z)}; }
    bool onLane(const Spot& s) const { return s.aside <= source_.halfWidth; }
    bool nearLane(const Spot& s) const { return s.aside <= source_.halfWidth + SHOULDER; }
    bool filled(const Spot& s) const { return s.level > NOTHING && (s.floor <= NOTHING || s.level > s.floor + WORTH_FILLING); }

    static bool searched(const Spot& s) { return s.level <= NOTHING || s.searchedAt == s.level; }

    void measure() {
        const float margin = source_.halfWidth + SHOULDER + 1.0f;
        Vec2 low = line_.front(), high = low;
        for (const Vec2 p : line_) low = {std::min(low.x, p.x), std::min(low.y, p.y)}, high = {std::max(high.x, p.x), std::max(high.y, p.y)};
        corner_ = {std::floor(low.x - margin), std::floor(low.y - margin)};
        columns_ = int(std::ceil(high.x + margin - corner_.x)) + 1, rows_ = int(std::ceil(high.y + margin - corner_.y)) + 1;
        spots_.assign(size_t(columns_) * size_t(rows_), {});
        const float length = polylineLength(line_);
        for (float along = 0; along <= length; along += 1.0f) {
            const Vec2 at = alongPolyline(line_, along);
            const int reach = int(margin) + 1, cx = int(at.x - corner_.x), cz = int(at.y - corner_.y);
            for (int z = std::max(0, cz - reach); z <= std::min(rows_ - 1, cz + reach); ++z)
                for (int x = std::max(0, cx - reach); x <= std::min(columns_ - 1, cx + reach); ++x) {
                    Spot& spot = spots_[index(x, z)];
                    if (const float aside = mm::length(place(x, z) - at); aside < spot.aside) spot.aside = aside, spot.along = along;
                }
        }
    }

    bool floorAt(Vec2 at, float from, float stepUp, float& floor) const {
        if (source_.ground.groundHeight(at.x, at.y, from, stepUp, floor) && floor > from - DEEPEST_FLOOR) return true;
        floor = source_.ground.terrainHeight(at.x, at.y, NOTHING);
        return floor > NOTHING && std::abs(floor - from) < TERRAIN_WITHIN;
    }

    /** Spreads out from the line, so that every floor is looked for from the height of its neighbour. */
    void findFloors() {
        std::deque<std::array<int, 2>> open;
        const auto look = [&](int x, int z, float from, float stepUp) {
            Spot& spot = spots_[index(x, z)];
            spot.reached = true;
            float floor = 0;
            const bool known = floorAt(place(x, z), from, stepUp, floor);
            if (known) spot.floor = floor;
            spot.seenFrom = known ? floor : from;
            open.push_back({x, z});
        };
        const Vec2 start = line_.front();
        const float arrival = std::max(source_.referenceHeight, source_.ground.terrainHeight(start.x, start.y, source_.referenceHeight));
        look(int(std::lround(start.x - corner_.x)), int(std::lround(start.y - corner_.y)), arrival, FIRST_STEP_UP);
        while (!open.empty()) {
            const auto [x, z] = open.front();
            open.pop_front();
            const float from = spots_[index(x, z)].seenFrom;
            for (size_t k = 0; k < 4; ++k) {
                const int nx = x + AROUND[k][0], nz = z + AROUND[k][1];
                if (inside(nx, nz) && nearLane(spots_[index(nx, nz)]) && !spots_[index(nx, nz)].reached) look(nx, nz, from, TALLEST_LEDGE);
            }
        }
    }

    /** The lowest surface over all floors of the lane that is nowhere steeper than a walkable slope. */
    void pileUp() {
        std::priority_queue<std::pair<float, size_t>> open;
        for (size_t i = 0; i < spots_.size(); ++i) {
            Spot& spot = spots_[i];
            if (onLane(spot)) spot.level = std::max(spot.level, spot.floor);
            if (spot.level > NOTHING) open.push({spot.level, i});
        }
        while (!open.empty()) {
            const auto [level, i] = open.top();
            open.pop();
            if (level < spots_[i].level) continue;
            const int x = int(i % size_t(columns_)), z = int(i / size_t(columns_));
            for (const auto& [dx, dz] : AROUND) {
                if (!inside(x + dx, z + dz)) continue;
                Spot& next = spots_[index(x + dx, z + dz)];
                if (!nearLane(next)) continue;
                const float fall = (onLane(next) ? SLOPE : SHOULDER_SLOPE) * std::hypot(float(dx), float(dz));
                if (level - fall <= std::max(next.level, onLane(next) ? NOTHING : next.floor)) continue;
                next.level = level - fall;
                open.push({next.level, index(x + dx, z + dz)});
            }
        }
    }

    /** Walls and wreckage that still stand on the lane but are no higher than a storey go under the rubble. */
    bool buryObstacles() {
        bool buried = false;
        const std::vector<Spot> before = spots_;
        for (int z = 0; z < rows_; ++z)
            for (int x = 0; x < columns_; ++x)
                for (size_t k = 0; k < 6; ++k) {
                    if (k == 2 || k == 3 || !inside(x + AROUND[k][0], z + AROUND[k][1])) continue;
                    Spot &here = spots_[index(x, z)], &there = spots_[index(x + AROUND[k][0], z + AROUND[k][1])];
                    if (searched(here) && searched(there)) continue;
                    buried |= buryBetween(here, place(x, z), there, place(x + AROUND[k][0], z + AROUND[k][1]));
                }
        for (size_t i = 0; i < spots_.size(); ++i) spots_[i].searchedAt = before[i].level;
        return buried;
    }

    bool buryBetween(Spot& a, Vec2 from, Spot& b, Vec2 to) const {
        if (!onLane(a) || !onLane(b) || a.level <= NOTHING || b.level <= NOTHING) return false;
        const Vec3 start{from.x, a.level + KNEE, from.y}, way = Vec3{to.x, b.level + KNEE, to.y} - start;
        const float distance = length(way);
        const Vec3 ahead = way * (1.0f / distance);
        float hit = 0, down = 0;
        if (!source_.ground.raycast(start, ahead, distance, hit)) return false;
        const Vec3 inIt = start + ahead * std::min(distance, hit + 0.06f);
        const float above = std::max(a.level, b.level) + TALLEST_BURIED;
        if (!source_.ground.raycast({inIt.x, above, inIt.z}, {0, -1, 0}, TALLEST_BURIED, down) || down < OVER_THE_TOP) return false;
        const float top = above - down + OVER_THE_TOP;
        if (top <= std::min(a.level, b.level) + OVER_THE_TOP) return false;
        a.level = std::max(a.level, top), b.level = std::max(b.level, top);
        return true;
    }

    std::array<std::array<int, 2>, 4> cornersOf(int x, int z) const { return {{{x, z}, {x, z + 1}, {x + 1, z + 1}, {x + 1, z}}}; }

    bool covered(int x, int z) const {
        if (!inside(x, z) || !inside(x + 1, z + 1)) return false;
        bool any = false;
        for (const auto& [cx, cz] : cornersOf(x, z)) {
            const Spot& spot = spots_[index(cx, cz)];
            if (spot.level <= NOTHING && spot.floor <= NOTHING) return false;
            any |= filled(spot);
        }
        return any;
    }

    Vec3 surface(int x, int z) const {
        const Spot& spot = spots_[index(x, z)];
        const Vec2 at = place(x, z);
        if (!filled(spot)) return {at.x, spot.floor - TUCKED_IN, at.y};
        return {at.x, spot.level + BUMP * (roll01(x + int(corner_.x), z + int(corner_.y)) - 0.5f), at.y};
    }

    uint32_t cornerOf(SwathPiece& piece, std::map<int, uint32_t>& corners, int x, int z) const {
        const auto [found, added] = corners.try_emplace(int(index(x, z)), 0u);
        if (added) {
            const Vec3 at = surface(x, z);
            found->second = piece.mesh.vertex(at, {0, 1, 0}, at.x / TILE_METRES, at.z / TILE_METRES);
        }
        return found->second;
    }

    void addSquare(SwathPiece& piece, std::map<int, uint32_t>& corners, int x, int z) const {
        const auto square = cornersOf(x, z);
        std::array<uint32_t, 4> c{};
        for (size_t k = 0; k < 4; ++k) c[k] = cornerOf(piece, corners, square[k][0], square[k][1]);
        piece.mesh.quad(c[0], c[1], c[2], c[3]);
        constexpr std::array<std::array<int, 2>, 4> BESIDE{{{-1, 0}, {0, 1}, {1, 0}, {0, -1}}};
        for (size_t k = 0; k < 4; ++k)
            if (!covered(x + BESIDE[k][0], z + BESIDE[k][1])) addSkirt(piece, surface(square[k][0], square[k][1]), surface(square[(k + 1) % 4][0], square[(k + 1) % 4][1]));
        const Vec3 at = surface(x, z);
        if (filled(spots_[index(x, z)]) && roll01(int(at.x) * 7 + 3, int(at.z) * 5 + 1) < HEAPS_PER_METRE) {
            const float roll = roll01(int(at.x) + 91, int(at.z) - 17);
            piece.heaps.push_back({at, roll * 2 * PI, 0.28f + 0.2f * roll01(int(at.z), int(at.x)), roll > 0.6f});
        }
    }

    static void addSkirt(SwathPiece& piece, Vec3 a, Vec3 b) {
        const Vec3 down{0, -SKIRT, 0}, out = normalize(cross(down, b - a));
        const auto put = [&](Vec3 p) { return piece.mesh.vertex(p, out, (p.x + p.z) / TILE_METRES, p.y / TILE_METRES); };
        piece.mesh.quad(put(a), put(a + down), put(b + down), put(b));
    }

    static void settle(SwathPiece& piece) {
        piece.mesh.computeNormals();
        float radius = 0;
        piece.mesh.bounds(piece.middle, radius);
        for (MeshVertex& v : piece.mesh.vertices) v.px -= piece.middle.x, v.py -= piece.middle.y, v.pz -= piece.middle.z;
        piece.mesh.computeTangents();
    }

    const SwathSource& source_;
    std::vector<Vec2> line_;
    Vec2 corner_;
    int columns_ = 0, rows_ = 0;
    std::vector<Spot> spots_;
};
}

std::vector<SwathPiece> swathAlong(const SwathSource& source, const BossRouteGraph& graph, int edge) {
    if (graph.edges[size_t(edge)].via == Locomotion::Portal) return {};
    return SwathGrid(source, graph.line(edge)).pieces(edge);
}

}  // namespace game
