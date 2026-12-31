#include <algorithm>
#include <cmath>

#include "game/sim/npc.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float LOOK_INTERVAL = 0.6f, DRAGGED_FROM = 70.0f, FETCHED_AFTER = 3.0f;
constexpr float COWERS_WITHIN = 4.2f, STAYS_DOWN = 1.6f, REST_EVERY = 9.0f, REST_SECONDS = 2.2f, CHEERS_FOR = 6.0f;
}

/** Places where an occupying faction makes townsfolk work; each wants a few hands. */
void NpcSim::setLabour(const std::vector<LabourPost>& posts) {
    for (const Labour& old : labour_)
        if (std::none_of(posts.begin(), posts.end(), [&](const LabourPost& p) { return p.id == old.post.id; })) releaseToilers(old);
    std::erase_if(labour_, [&](const Labour& l) { return std::none_of(posts.begin(), posts.end(), [&](const LabourPost& p) { return p.id == l.post.id; }); });
    for (const LabourPost& post : posts) {
        const auto known = std::find_if(labour_.begin(), labour_.end(), [&](const Labour& l) { return l.post.id == post.id; });
        if (known != labour_.end()) known->post = post;
        else labour_.push_back({post});
    }
}

void NpcSim::releaseToilers(const Labour& labour) {
    for (Npc& n : npcs_)
        if (n.activity == NpcActivity::Toil && std::find(labour.toilers.begin(), labour.toilers.end(), n.id) != labour.toilers.end()) {
            n.commit = n.activityTime + (n.arrived ? CHEERS_FOR * (0.6f + 0.4f * float(n.seed % 7) / 7.0f) : 0.0f);
            n.posture = n.arrived && labour.post.freed ? NpcPosture::Wave : NpcPosture::Stand;
            n.postureTime = 0;
        }
}

const NpcSim::Labour* NpcSim::labourOf(const Npc& n) const {
    const auto found = std::find_if(labour_.begin(), labour_.end(), [&](const Labour& l) { return std::find(l.toilers.begin(), l.toilers.end(), n.id) != l.toilers.end(); });
    return n.activity != NpcActivity::Toil || found == labour_.end() ? nullptr : &*found;
}

Vec2 NpcSim::toilStand(const Npc& n) const {
    const Labour* labour = labourOf(n);
    if (!labour) return n.pos;
    const auto slot = std::find(labour->toilers.begin(), labour->toilers.end(), n.id) - labour->toilers.begin();
    const float turn = 2 * PI * (float(slot) + 0.5f) / float(TOILERS_PER_POST) + 0.5f * float(labour->post.id % 5);
    return labour->post.at + Vec2{std::sin(turn), std::cos(turn)} * labour->post.radius;
}

void NpcSim::assignToilers(float dt, float hour) {
    for (Labour& l : labour_) l.waits += dt;
    if ((labourClock_ += dt) < LOOK_INTERVAL) return;
    labourClock_ = 0;
    for (Labour& l : labour_)
        for (int& toiler : l.toilers) {
            const Npc* worker = toiler ? find(toiler) : nullptr;
            if (worker && worker->activity == NpcActivity::Toil) continue;
            toiler = 0;
            Npc* best = nullptr;
            for (Npc& n : npcs_)
                if (canRepair(n) && n.activity != NpcActivity::Toil && length(n.pos - l.post.at) < (best ? length(best->pos - l.post.at) : DRAGGED_FROM)) best = &n;
            if (!best && l.waits > FETCHED_AFTER) best = fetchRepairer(l.post.at);
            if (!best) continue;
            toiler = best->id;
            setActivity(*best, NpcActivity::Toil, hour);
            best->commit = 1e9f;
        }
}

/** Under the eyes of an overseer people duck, the moment he turns away they toil on and now and then straighten their backs. */
void NpcSim::tendToilers(float dt) {
    for (Npc& n : npcs_) {
        const bool toils = n.activity == NpcActivity::Toil;
        if (n.hidden || n.indoors || n.fallen || (!toils && (!n.arrived || n.activity == NpcActivity::Flee || n.actorId != 0))) continue;
        n.cowed = std::max(0.0f, n.cowed - dt);
        const Observer* master = nullptr;
        for (const Observer& o : overseers_)
            if (length(o.pos - n.pos) - o.girth < COWERS_WITHIN && (!master || length(o.pos - n.pos) < length(master->pos - n.pos))) master = &o;
        if (master) n.cowed = STAYS_DOWN;
        if (!toils) {
            if (n.anchored || n.posture == NpcPosture::Sit) continue;
            if (n.cowed > 0) n.posture = NpcPosture::Cower;
            else if (n.posture == NpcPosture::Cower) n.posture = NpcPosture::Stand;
            continue;
        }
        const Labour* labour = labourOf(n);
        if (!labour || !n.arrived) continue;
        if (labour->post.freed) {
            n.posture = NpcPosture::Wave;
            continue;
        }
        if (n.cowed > 0) {
            n.posture = NpcPosture::Cower;
            if (master) n.goalYaw = std::atan2(master->pos.x - n.pos.x, master->pos.y - n.pos.y);
            continue;
        }
        const Vec2 to = labour->post.at - n.pos;
        n.goalYaw = std::atan2(to.x, to.y);
        const float rhythm = std::fmod(n.activityTime + float(n.seed % 90) * 0.1f, REST_EVERY);
        n.posture = rhythm < REST_SECONDS ? NpcPosture::Look : NpcPosture::Hammer;
    }
}

int NpcSim::toilersAtWork() const {
    return int(std::count_if(npcs_.begin(), npcs_.end(), [](const Npc& n) { return n.activity == NpcActivity::Toil && n.arrived; }));
}

}  // namespace game
