#include <algorithm>
#include <cmath>

#include "game/content/maps.hpp"
#include "game/sim/objective_guide.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float TRIAL_REEL = 4.0f, TRIAL_WARNING = 3.0f;
constexpr float TRIAL_LOST_PRESSURE = 0.06f, MOST_TRIAL_PRESSURE = 0.6f;
constexpr float AT_TASK = 0.6f, ON_THE_SPOT = 0.5f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
}

bool WorldSim::colossusOnTrial() const { return colossusFights() && !colossusMarches() && districts_->status(map_->id).encounter.trial; }

const WorldEvent* WorldSim::titanTrial() const {
    if (!colossusOnTrial()) return nullptr;
    const auto found = std::find_if(worldEvents_.begin(), worldEvents_.end(), [&](const WorldEvent& e) { return e.id == colossus_.trialEvent && e.def >= 0; });
    return found == worldEvents_.end() ? nullptr : &*found;
}

std::vector<std::pair<int, int>> WorldSim::trialsAt(const std::string& station) const {
    std::vector<std::pair<int, int>> found;
    for (size_t d = 0; eventDefs_ && d < eventDefs_->events.size(); ++d) {
        const EventDef& def = eventDefs_->events[d];
        if (def.map != map_->info().key || def.zone != EncounterZone::Active) continue;
        for (size_t s = 0; s < def.sites.size(); ++s)
            if (def.sites[s].node == station && eventFits(def, station)) found.push_back({int(d), int(s)});
    }
    if (found.size() > 1) std::erase_if(found, [&](const std::pair<int, int>& t) { return t.first == lastEventDef_; });
    return found;
}

void WorldSim::beginTrial(const DistrictDef& def) {
    const std::vector<std::pair<int, int>> open = trialsAt(colossalStop().id);
    if (open.empty()) {
        districts_->skipTrial(def.map);
        return;
    }
    const auto [event, site] = open[size_t(rng_.intRange(0, int(open.size()) - 1))];
    colossus_.trialWon.reset();
    colossus_.trialEvent = beginEvent(event, site, -1, EncounterZone::Active);
    colossus_.pause = std::max(colossus_.pause, TRIAL_WARNING);
}

void WorldSim::tendTrial(const DistrictDef& def) {
    if (!colossusOnTrial() || colossus_.rising > 0 || !eventDefs_) return;
    if (!colossus_.trialEvent) beginTrial(def);
    else if (!titanTrial()) concludeTrial(false);
}

void WorldSim::concludeTrial(bool won) {
    const DistrictDef& def = *district();
    EncounterStatus& e = districts_->encounter(def.map);
    Actor* boss = find(colossus_.body);
    if (!boss) return;
    colossus_.trialEvent = 0;
    colossus_.trialWon = won;
    e.trial = false;
    e.route.halt = 0;
    const int body = colossus_.body;
    std::erase_if(telegraphs_, [body](const Telegraph& t) { return t.owner == body; });
    if (won) {
        e.health = std::max(LAST_STAND_SHARE, boss->hp / boss->maxHp - def.colossus.trialShare);
        boss->hp = boss->maxHp * e.health;
        colossus_.stagger = TRIAL_REEL;
        colossus_.pause = std::max(colossus_.pause, TRIAL_REEL);
        events_.push_back({CombatEvent::Interrupt, actors_[0].id, boss->id, 0, boss->anim.pos + Vec3{0, 1.4f * boss->anim.scale, 0}});
    } else {
        e.pressure = std::max(e.pressure, std::min(MOST_TRIAL_PRESSURE, e.pressure + TRIAL_LOST_PRESSURE));
    }
    e.floor = e.health;
}

bool WorldSim::trialErrand(Actor& a, Intent& in) {
    const WorldEvent* trial = a.id == actors_[0].id ? titanTrial() : nullptr;
    if (!trial) return false;
    const ObjectiveGuide guide = guideThroughEvent(*this, *trial, a);
    if (guide.urgent) return false;
    const float reach = guide.ring > 0 ? guide.ring * AT_TASK : ON_THE_SPOT;
    in.interact = nearbyHandle(a.anim.pos).has_value();
    const float away = length(flat(a.anim.pos) - guide.at);
    if (away > reach) in.move = botMove(a, guide.at, ON_THE_SPOT);
    in.sprint = away > 2.0f * reach + 4.0f;
    return true;
}

}
