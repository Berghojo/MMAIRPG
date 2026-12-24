#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float MUSTER_GAP = 1.2f;
constexpr float MUSTER_NEAREST = 40.0f, MUSTER_FARTHEST = 95.0f, MUSTER_UNSEEN = 32.0f;
constexpr int MUSTER_TRIES = 14;
constexpr float FRONT_REACH = 18.0f, FRONT_MOVED = 24.0f, FRONT_SPREAD = 13.0f, FRONT_CLOSE_UP = 5.0f;
constexpr float LAID_OUT_SECONDS = 45.0f, LAID_OUT_LONGEST = 150.0f, LAID_OUT_UNSEEN = 34.0f;

float share(uint32_t h) { return float(h % 4096u) / 4096.0f; }
}

float NpcSim::nearestPlayer(Vec2 at) const {
    float nearest = 1e9f;
    for (const Observer& p : players_) nearest = std::min(nearest, length(p.pos - at));
    return nearest;
}

int NpcSim::soldiersFighting() const {
    return int(std::count_if(npcs_.begin(), npcs_.end(), [](const Npc& n) { return n.drafted && !n.fallen; }));
}

void NpcSim::fall(Npc& n, WorldSim& world) {
    if (n.actorId != 0) world.removeActor(n.actorId);
    n.actorId = 0;
    setActivity(n, NpcActivity::Down, hour_);
    n.fallen = true;
    n.downTime = 0;
    n.vel = {0, 0};
    n.speed = 0;
    n.path.clear();
    n.wantPath = false;
    n.pending = NpcTrigger::Count;
    n.posture = NpcPosture::Down;
    ++casualties_;
}

void NpcSim::strikeDown(WorldSim& world) {
    for (const WorldSim::Impact& hit : world.impacts())
        for (Npc& n : npcs_)
            if (!n.fallen && !n.hidden && !n.indoors && length(n.pos - hit.at) < hit.radius) fall(n, world);
}

void NpcSim::tendFallen(Npc& n, float dt) {
    n.downTime += dt;
    n.posture = NpcPosture::Down;
    const bool noticed = nearestPlayer(n.pos) < LAID_OUT_UNSEEN;
    if (n.downTime < (noticed ? LAID_OUT_LONGEST : LAID_OUT_SECONDS)) return;
    n.fallen = n.drafted = false;
    n.threatAge = 1e9f;
    n.threatActor = 0;
    const int home = n.home >= 0 ? n.home : n.work;
    if (home >= 0) n.pos = nav_.data().pois[size_t(home)].pos;
    n.y = world_.height ? world_.height(n.pos.x, n.pos.y) : n.y;
    setActivity(n, scheduleActivity(n.role, n.shift, hour_, n.needs, NpcActivity::Count, roll(n, 211)), hour_);
}

bool NpcSim::draft(Npc& n) {
    if (n.role != NpcRole::Guard || n.drafted || n.fallen || n.hidden || n.indoors || n.actorId != 0 || n.activity == NpcActivity::Down) return false;
    if (length(n.pos - mood_.front) < MUSTER_FARTHEST) return n.drafted = true;
    if (nearestPlayer(n.pos) < MUSTER_UNSEEN) return false;
    scratchNodes_.clear();
    nav_.nodesNear(mood_.front, MUSTER_FARTHEST, scratchNodes_);
    for (int t = 0; t < MUSTER_TRIES && !scratchNodes_.empty(); ++t) {
        const int node = scratchNodes_[roll(n, 220 + uint32_t(t)) % scratchNodes_.size()];
        const auto kind = nav_.data().nodes[size_t(node)].kind;
        const Vec2 at = nav_.nodePos(node);
        if (kind == CityNav::NodeKind::Indoor || kind == CityNav::NodeKind::Door || length(at - mood_.front) < MUSTER_NEAREST) continue;
        if (nearestPlayer(at) < MUSTER_UNSEEN || (world_.blocked && world_.blocked(at.x, at.y))) continue;
        n.pos = at;
        n.y = world_.height ? world_.height(at.x, at.y) : n.y;
        n.vel = {0, 0};
        n.speed = n.sinceMove = 0;
        return n.drafted = true;
    }
    n.decisions++;
    return false;
}

void NpcSim::muster(float dt) {
    if (mood_.soldiers <= 0) {
        for (Npc& n : npcs_) n.drafted = n.drafted && n.fallen;
        return;
    }
    musterClock_ += dt;
    if (musterClock_ < MUSTER_GAP || soldiersFighting() >= mood_.soldiers || nav_.empty()) return;
    musterClock_ = 0;
    for (Npc& n : npcs_)
        if (draft(n)) return;
}

bool NpcSim::marchToFront(Npc& n, float hour) {
    if (n.threatAge < 0.1f && n.threatActor != 0) return false;
    if (n.activity == NpcActivity::Engage) return false;
    const float angle = 2 * PI * share(roll(n, 230)), reach = FRONT_SPREAD * (0.3f + 0.7f * share(roll(n, 231)));
    const Vec2 post = mood_.front + Vec2{std::sin(angle), std::cos(angle)} * reach;
    const bool underway = n.activity == NpcActivity::Investigate && !n.arrived && length(n.goal - mood_.front) < FRONT_MOVED;
    if (underway || length(n.pos - mood_.front) < FRONT_REACH + FRONT_CLOSE_UP) return n.activity == NpcActivity::Investigate;
    n.threat = clearGoal(post, nav_.nodePos(nav_.nearestNode(post)));
    setActivity(n, NpcActivity::Investigate, hour);
    n.commit = 30.0f;
    return true;
}

}
