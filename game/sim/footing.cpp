#include <algorithm>
#include <cmath>
#include <iterator>

#include "game/content/maps.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float WAIST = 1.0f, DEEPEST_WATER = 8.0f, BED_LOOK = 0.2f, BED_TOLERANCE = 0.6f;
constexpr float WASHED_AFTER = 1.2f, QUAY_WIDTH = 3.0f, QUAY_HEIGHT = 4.0f, SHORE_FORGOTTEN = 60.0f;
constexpr int QUAY_SAMPLES = 8;
constexpr float LONGEST_STRIDE = 2.0f, SHORTEST_STRIDE = 1e-4f, WALL_STEEPNESS = 0.5f;
constexpr float WALL_PROBES[] = {0.65f, WAIST, 1.5f};

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
}

bool WorldSim::underWater(const Actor& a) const {
    const Vec3 at = a.anim.pos;
    const float surface = map_->water.surfaceAbove(flat(at), at.y + WAIST);
    if (surface > at.y + DEEPEST_WATER) return false;
    float bed = 0;
    if (!authoredCol_->supportHeight(at.x, at.z, surface - BED_LOOK, 0, Ground::FOOT_RADIUS, bed)) return false;
    return std::abs(bed - at.y) < BED_TOLERANCE;
}

bool WorldSim::onDryLand(const Actor& a) const {
    const Vec3 at = a.anim.pos;
    if (a.anim.airborne) return false;
    for (int i = 0; i < QUAY_SAMPLES; ++i) {
        const float angle = 2 * PI * float(i) / float(QUAY_SAMPLES);
        if (map_->water.covers(flat(at) + Vec2{std::sin(angle), std::cos(angle)} * QUAY_WIDTH, at.y - QUAY_HEIGHT)) return false;
    }
    return !map_->water.covers(flat(at), at.y - QUAY_HEIGHT);
}

void WorldSim::washAshore(float dt) {
    if (!map_ || map_->water.empty() || !authoredCol_ || authoredCol_->empty()) return;
    for (Actor& a : actors_) {
        if (a.slot < 0 || a.external || !a.alive()) continue;
        if (!underWater(a)) {
            a.submerged = 0;
            if (onDryLand(a)) a.shore = a.anim.pos;
            continue;
        }
        a.submerged += dt;
        if (a.submerged < WASHED_AFTER) continue;
        const Vec2 spawn = findSpawn(a.anim.pos.x, a.anim.pos.z);
        const bool remembered = length(flat(a.shore) - flat(a.anim.pos)) < SHORE_FORGOTTEN;
        a.anim.pos = remembered ? a.shore : Vec3{spawn.x, floorAt(spawn), spawn.y};
        a.anim.velocity = {0, 0};
        a.anim.vertVel = 0;
        a.anim.airborne = false;
        a.submerged = 0;
        a.course = {};
    }
}

bool WorldSim::wallBetween(Vec3 from, Vec3 to) const {
    const Vec3 way = to - from;
    const float distance = length(way);
    return std::any_of(std::begin(WALL_PROBES), std::end(WALL_PROBES), [&](float height) {
        float reached = 0;
        Vec3 normal;
        return authoredCol_->raycast(from + Vec3{0, height, 0}, way * (1.0f / distance), distance, reached, &normal) && std::abs(normal.y) < WALL_STEEPNESS;
    });
}

void WorldSim::keepOutOfWalls() {
    if (run_.active || !authoredCol_ || authoredCol_->empty()) return;
    for (Actor& a : actors_) {
        if (a.slot < 0 || a.external) continue;
        const float stride = length(a.anim.pos - a.stood);
        if (stride > SHORTEST_STRIDE && stride < LONGEST_STRIDE && wallBetween(a.stood, a.anim.pos)) {
            a.anim.pos = {a.stood.x, a.anim.pos.y, a.stood.z};
            a.anim.velocity = {0, 0};
        }
        a.stood = a.anim.pos;
    }
}

}
