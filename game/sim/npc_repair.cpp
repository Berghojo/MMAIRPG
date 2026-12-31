#include <algorithm>
#include <cmath>

#include "game/sim/npc.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float REPAIR_LOOK_INTERVAL = 0.5f;
constexpr float CALLED_FROM = 70.0f, CALM_FOR = 5.0f;
constexpr float FETCHED_FROM_LEAST = 14.0f, FETCHED_FROM_MOST = 60.0f, FETCHED_AFTER = 8.0f;
constexpr float GIVES_UP_AFTER = 45.0f;
constexpr float ARM_LENGTH = 0.55f;
constexpr float WITNESS_METRES = 22.0f;
constexpr int STANDS_TRIED = 8;
constexpr float SCOLDS_AGAIN_AFTER = 3.6f;

bool handy(NpcRole role) { return role == NpcRole::Worker || role == NpcRole::Loiterer || role == NpcRole::Vendor; }
}

void NpcSim::setRepairs(const std::vector<RepairSite>& sites) {
    std::erase_if(repairs_, [&](const Repair& r) { return std::none_of(sites.begin(), sites.end(), [&](const RepairSite& s) { return s.id == r.site.id; }); });
    for (const RepairSite& site : sites) {
        const auto known = std::find_if(repairs_.begin(), repairs_.end(), [&](const Repair& r) { return r.site.id == site.id; });
        if (known != repairs_.end()) known->site = site;
        else repairs_.push_back({site});
    }
}

NpcSim::Repair* NpcSim::repairOf(const Npc& n) {
    const auto found = std::find_if(repairs_.begin(), repairs_.end(), [&](const Repair& r) { return r.worker == n.id; });
    return n.activity != NpcActivity::Repair || found == repairs_.end() ? nullptr : &*found;
}

bool NpcSim::canRepair(const Npc& n) const {
    if (!handy(n.role) || n.hidden || n.indoors || n.fallen || n.actorId != 0 || n.threatAge < CALM_FOR || movedOut(n)) return false;
    return n.activity != NpcActivity::Repair && n.activity != NpcActivity::Toil && n.activity != NpcActivity::Flee && n.activity != NpcActivity::Engage && n.activity != NpcActivity::Investigate &&
           n.activity != NpcActivity::Down;
}

/** Nobody around: a townsperson from far away steps in from a side street the players do not look into. */
Npc* NpcSim::fetchRepairer(Vec2 site) {
    if (players_.empty()) return nullptr;
    const Observer* watcher = &players_.front();
    for (const Observer& p : players_)
        if (length(p.pos - site) < length(watcher->pos - site)) watcher = &p;
    if (length(watcher->pos - site) > NPC_BUBBLE_RADIUS) return nullptr;
    const auto far = [&](const Npc& n) { return std::all_of(players_.begin(), players_.end(), [&](const Observer& p) { return length(p.pos - n.pos) > NPC_BUBBLE_DESPAWN; }); };
    const auto helper = std::find_if(npcs_.begin(), npcs_.end(), [&](const Npc& n) { return handy(n.role) && recyclable(n) && canRepair(n) && far(n); });
    if (helper == npcs_.end()) return nullptr;
    scratchNodes_.clear();
    nav_.nodesNear(site, FETCHED_FROM_MOST, scratchNodes_);
    std::erase_if(scratchNodes_, [&](int node) { return length(nav_.nodePos(node) - site) < FETCHED_FROM_LEAST; });
    Vec2 at;
    if (!bubbleSpot(*helper, *watcher, false, at)) return nullptr;
    releaseSeat(*helper);
    helper->pos = at;
    helper->y = world_.height ? world_.height(at.x, at.y) : helper->y;
    helper->vel = {0, 0};
    helper->sinceMove = 0;
    helper->loaded = false;
    return &*helper;
}

void NpcSim::assignRepairs(float dt, float hour) {
    for (Repair& r : repairs_) {
        r.waits += dt;
        const Npc* worker = r.worker ? find(r.worker) : nullptr;
        if (worker && worker->activity != NpcActivity::Repair) r.worker = 0;
    }
    repairClock_ += dt;
    if (repairClock_ < REPAIR_LOOK_INTERVAL) return;
    repairClock_ = 0;
    for (Repair& r : repairs_) {
        if (r.worker != 0) continue;
        Npc* best = nullptr;
        for (Npc& n : npcs_)
            if (canRepair(n) && n.id != r.gaveUp && length(n.pos - r.site.at) < (best ? length(best->pos - r.site.at) : CALLED_FROM)) best = &n;
        if (!best && r.waits > FETCHED_AFTER) best = fetchRepairer(r.site.at);
        if (!best) continue;
        r.worker = best->id;
        setActivity(*best, NpcActivity::Repair, hour);
        best->commit = 1e9f;
    }
}

Vec2 NpcSim::repairStand(const Npc& n, const RepairSite& site) const {
    const Vec2 from = n.pos - site.at;
    const float straight = std::atan2(from.x, from.y), reach = site.radius + ARM_LENGTH;
    for (int k = 0; k < STANDS_TRIED; ++k) {
        const float turn = straight + float((k + 1) / 2) * (k % 2 ? 1.0f : -1.0f) * 2 * PI / float(STANDS_TRIED);
        const Vec2 stand = site.at + Vec2{std::sin(turn), std::cos(turn)} * reach;
        const bool taken = std::any_of(movingObstacles_.begin(), movingObstacles_.end(), [&](const Collider& c) { return length(Vec2{c.x, c.z} - stand) < c.radius; });
        if (!taken && (!world_.blocked || !world_.blocked(stand.x, stand.y))) return stand;
    }
    return site.at + (length(from) > 0.01f ? normalize(from) : Vec2{0, 1}) * reach;
}

void NpcSim::tendRepairs(float dt) {
    repaired_.clear();
    for (Npc& n : npcs_) {
        if (n.activity != NpcActivity::Repair) continue;
        Repair* job = repairOf(n);
        if (!job) {
            n.commit = 0;
            continue;
        }
        if (!n.arrived) {
            if (n.activityTime > GIVES_UP_AFTER) job->gaveUp = n.id, job->worker = 0, n.commit = 0;
            continue;
        }
        const Vec2 to = job->site.at - n.pos;
        n.goalYaw = std::atan2(to.x, to.y);
        if (job->site.obstructed) {
            n.posture = NpcPosture::Stand;
            if (n.barkCooldown <= 0) n.pending = NpcTrigger::InTheWay;
            continue;
        }
        n.posture = NpcPosture::Hammer;
        job->worked += dt / REPAIR_SECONDS;
        if (job->scolds == 1 && n.barkCooldown <= 0 && job->worked * REPAIR_SECONDS > SCOLDS_AGAIN_AFTER) n.pending = NpcTrigger::Mend, ++job->scolds;
        if (job->worked < 1) continue;
        repaired_.push_back(job->site.id);
        n.pending = NpcTrigger::Mended;
        n.posture = NpcPosture::Look;
        n.commit = n.activityTime + 4.0f;
        job->worker = 0;
    }
    std::erase_if(repairs_, [](const Repair& r) { return r.worked >= 1; });
}

float NpcSim::repairShare(int site) const {
    const auto found = std::find_if(repairs_.begin(), repairs_.end(), [&](const Repair& r) { return r.site.id == site; });
    return found == repairs_.end() ? 0.0f : std::min(found->worked, 1.0f);
}

/** The nearest townsperson who saw it happen loses their temper; whoever sat on it gets up. */
void NpcSim::witnessSmash(Vec2 at, float radius, float hour) {
    Npc* nearest = nullptr;
    for (Npc& n : npcs_) {
        if (n.hidden || n.indoors || n.fallen || n.activity == NpcActivity::Flee || n.activity == NpcActivity::Down) continue;
        const float distance = length(n.pos - at);
        if (n.posture == NpcPosture::Sit && distance < radius + ARM_LENGTH) setActivity(n, NpcActivity::Stroll, hour);
        const bool speaks = handy(n.role) || n.role == NpcRole::Beggar || n.role == NpcRole::Lamplighter;
        if (speaks && distance < (nearest ? length(nearest->pos - at) : WITNESS_METRES)) nearest = &n;
    }
    if (nearest && nearest->pending == NpcTrigger::Count) nearest->pending = NpcTrigger::Smashed;
}

}  // namespace game
