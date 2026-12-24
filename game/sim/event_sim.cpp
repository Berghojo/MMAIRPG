#include <algorithm>
#include <cmath>

#include "game/content/maps.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float FIRST_EVENT_DELAY = 6.0f;
constexpr float EVENT_GAP_MIN = 35.0f, EVENT_GAP_MAX = 70.0f;
constexpr float NEARBY_EVENT_RANGE = 300.0f, NEARBY_EVENT_DELAY = 8.0f;
constexpr float ENGAGE_RANGE = 110.0f, LEAVE_RANGE = 150.0f;
constexpr float ANNOUNCE_RANGE = 400.0f;
constexpr float SITE_CLEARANCE = 60.0f, SITE_NOT_ON_TOP = 25.0f, SITE_REST = 240.0f;
constexpr float PRESENCE_RANGE = 35.0f, PRESENCE_FOR_REWARD = 8.0f;
constexpr float SCALING_RANGE = 60.0f;
constexpr float SPAWN_JITTER = 2.0f;
constexpr float ESCORT_SPEED = 1.6f, ESCORT_REACH = 9.0f, ESCORT_BLOCK_RANGE = 10.0f;
constexpr float VALVE_REACH = 3.0f;
constexpr float PICK_UP_REACH = 1.6f, FLEE_RANGE = 6.0f, FLEE_LEASH = 18.0f;
constexpr float HOLD_RADIUS = 7.0f;
constexpr float JUMP_RANGE = 6.0f;
constexpr float WORK_REACH = 3.0f, WORK_THREAT_RANGE = 7.0f, WORK_HELPER_SHARE = 0.5f;
constexpr float DROP_OFF_REACH = 3.5f, CARRY_HEIGHT_BEHIND = 0.6f;
constexpr float HAZARD_RANGE = 26.0f, HAZARD_SPREAD = 3.0f;
constexpr float CONTRIBUTION_PER_EVENT = 30.0f;
constexpr float DISTRICT_ANNOUNCE_SECONDS = 2.0f;
constexpr float SHAKING_SPEED = 6.5f, SHAKE_DAMAGE = 25.0f;

Vec2 flatOf(Vec3 p) { return {p.x, p.z}; }

float pathLength(const std::vector<Vec2>& path) {
    float total = 0;
    for (size_t i = 1; i < path.size(); ++i) total += length(path[i] - path[i - 1]);
    return total;
}

Vec2 alongPath(const std::vector<Vec2>& path, float distance) {
    for (size_t i = 1; i < path.size(); ++i) {
        const Vec2 step = path[i] - path[i - 1];
        const float len = length(step);
        if (distance <= len && len > 0) return path[i - 1] + step * (distance / len);
        distance -= len;
    }
    return path.back();
}

int siteKey(const EventCatalog& catalog, int def, int site) {
    int key = site;
    for (int i = 0; i < def; ++i) key += int(catalog.events[size_t(i)].sites.size());
    return key;
}

struct SiteChoice {
    int def, site;
    float distance;
};

int drawEventKind(const std::vector<SiteChoice>& open, const EventCatalog& catalog, Rng& rng) {
    std::vector<int> kinds;
    float total = 0;
    for (const SiteChoice& c : open) {
        if (std::find(kinds.begin(), kinds.end(), c.def) != kinds.end()) continue;
        kinds.push_back(c.def);
        total += catalog.events[size_t(c.def)].weight;
    }
    float ticket = float(rng.range(0.0, double(total)));
    for (const int kind : kinds) {
        ticket -= catalog.events[size_t(kind)].weight;
        if (ticket < 0) return kind;
    }
    return kinds.back();
}
}

void WorldSim::setEvents(const EventCatalog* catalog, uint32_t directorSeed) {
    eventDefs_ = catalog;
    eventRng_ = Rng(uint64_t(directorSeed) * 0x9e3779b97f4a7c15ull + seed_);
    clearEvents();
}

void WorldSim::clearEvents() {
    worldEvents_.clear();
    siteRestUntil_.clear();
    eventRestUntil_.clear();
    lastEventDef_ = earlierEventDef_ = -1;
    directorTimer_ = FIRST_EVENT_DELAY;
}

float WorldSim::nearestPlayerDistance(Vec2 at) const {
    float best = 1e9f;
    for (const Actor& a : actors_)
        if (a.faction == Faction::Player && a.slot >= 0 && !a.bot && !a.external) best = std::min(best, length(flatOf(a.anim.pos) - at));
    return best;
}

int WorldSim::partyMembersNear(Vec2 at, float radius) const {
    int count = 0;
    for (const Actor& a : actors_)
        if (partyMember(a) && a.alive() && length(flatOf(a.anim.pos) - at) < radius) ++count;
    return count;
}

Vec2 WorldSim::eventFocus(const WorldEvent& e) const {
    const EventSite& site = eventDefs_->events[size_t(e.def)].sites[size_t(e.site)];
    return site.path.empty() ? site.at : site.at + alongPath(site.path, e.travelled);
}

Vec2 WorldSim::raidGoal(const WorldEvent& e, int member) const {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    const EventSite& site = def.sites[size_t(e.site)];
    const EventGoal goal = def.stages[size_t(e.stage)].goal;
    if ((goal == EventGoal::Defend || goal == EventGoal::Valves) && !site.objectives.empty())
        return site.at + site.objectives[size_t(member) % site.objectives.size()];
    return eventFocus(e);
}

bool WorldSim::siteBusy(int def, int site) const {
    const Vec2 at = eventDefs_->events[size_t(def)].sites[size_t(site)].at;
    return std::any_of(worldEvents_.begin(), worldEvents_.end(), [&](const WorldEvent& e) { return length(eventFocus(e) - at) < SITE_CLEARANCE; });
}

int WorldSim::nearestEventSite(int def, Vec2 from) const {
    const EventDef* d = eventDefs_ ? eventDefs_->event(def) : nullptr;
    if (!d) return -1;
    int best = -1;
    float bestDistance = 1e9f;
    for (size_t s = 0; s < d->sites.size(); ++s)
        if (const float distance = length(d->sites[s].at - from); distance < bestDistance) bestDistance = distance, best = int(s);
    return best;
}

void WorldSim::updateDirector(float dt) {
    const Vec2 hero = flatOf(actors_[0].anim.pos);
    const bool quiet = std::none_of(worldEvents_.begin(), worldEvents_.end(),
                                    [&](const WorldEvent& e) { return length(eventFocus(e) - hero) < NEARBY_EVENT_RANGE; });
    if (const DistrictPhaseDef* phase = districtPhase(); phase && phase->events == 0) return;
    if (quiet) directorTimer_ = std::min(directorTimer_, NEARBY_EVENT_DELAY);
    directorTimer_ -= dt;
    if (directorTimer_ > 0) return;
    const DistrictPhaseDef* phase = districtPhase();
    const ValueRange gap = phase ? phase->eventGap : ValueRange{EVENT_GAP_MIN, EVENT_GAP_MAX};
    directorTimer_ = float(eventRng_.range(double(gap.min), double(gap.max) + 0.01));
    if (phase && phase->events > 0 && int(worldEvents_.size()) >= phase->events) return;

    const std::string here = map_->info().key;
    std::vector<SiteChoice> open;
    for (size_t d = 0; d < eventDefs_->events.size(); ++d) {
        const EventDef& def = eventDefs_->events[d];
        if (def.map != here || !eventFits(def)) continue;
        if (d < eventRestUntil_.size() && time_ < eventRestUntil_[d]) continue;
        for (size_t s = 0; s < def.sites.size(); ++s) {
            const size_t key = size_t(siteKey(*eventDefs_, int(d), int(s)));
            if (key < siteRestUntil_.size() && time_ < siteRestUntil_[key]) continue;
            const float distance = length(def.sites[s].at - hero);
            if (distance < SITE_NOT_ON_TOP || siteBusy(int(d), int(s))) continue;
            open.push_back({int(d), int(s), distance});
        }
    }
    auto narrow = [&](auto keep) {
        if (std::any_of(open.begin(), open.end(), keep)) std::erase_if(open, [&](const SiteChoice& c) { return !keep(c); });
    };
    if (quiet) narrow([](const SiteChoice& c) { return c.distance < NEARBY_EVENT_RANGE; });
    narrow([&](const SiteChoice& c) { return c.def != lastEventDef_; });
    narrow([&](const SiteChoice& c) { return c.def != earlierEventDef_; });
    if (open.empty()) return;
    const int def = drawEventKind(open, *eventDefs_, eventRng_);
    if (!eventRng_.chance(double(eventDefs_->events[size_t(def)].chance))) return;
    std::erase_if(open, [&](const SiteChoice& c) { return c.def != def; });
    startEvent(def, open[size_t(eventRng_.intRange(0, int(open.size()) - 1))].site);
}

int WorldSim::startEvent(int def, int site) {
    const EventDef* d = eventDefs_ ? eventDefs_->event(def) : nullptr;
    if (!d || site < 0 || site >= int(d->sites.size())) return 0;
    WorldEvent e;
    e.id = nextEvent_++;
    e.def = def;
    e.site = site;
    e.patienceLeft = d->patience;
    e.maxIntegrity = d->integrity;
    worldEvents_.push_back(e);
    enterStage(worldEvents_.back(), 0);
    earlierEventDef_ = lastEventDef_;
    lastEventDef_ = def;
    if (nearestPlayerDistance(d->sites[size_t(site)].at) < ANNOUNCE_RANGE) {
        announce(d->announce);
        notices_.push_back({RewardNotice::EventStarted, d->name, 0});
    }
    return e.id;
}

void WorldSim::enterStage(WorldEvent& e, int stage) {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    e.stage = stage;
    e.stageTime = 0;
    e.wavesSpawned = e.wavesCleared = 0;
    e.integrity = e.maxIntegrity;
    const EventSite& site = def.sites[size_t(e.site)];
    e.turned.assign(site.objectives.size(), 0);
    for (int i = 0; i < easedObjectives(def); ++i) e.turned[size_t(i)] = 1;
    e.work.assign(site.objectives.size(), 0.0f);
    e.carriers.assign(site.objectives.size(), 0);
    e.hazardTimer = def.stages[size_t(stage)].hazard.gap;
    e.count = 0;
    e.items.clear();
    for (const Vec2& o : site.objectives) e.items.push_back(site.at + o);
    e.actors.clear();
}

void WorldSim::spawnWave(WorldEvent& e, const EventWave& wave) {
    const EventSite& site = eventDefs_->events[size_t(e.def)].sites[size_t(e.site)];
    const Vec2 focus = eventFocus(e);
    const int extraMembers = std::max(0, partyMembersNear(focus, SCALING_RANGE) - 1);
    int spawned = 0;
    for (const WaveMember& member : wave.members) {
        const int count = member.count + int(member.perExtraMember * float(extraMembers));
        for (int i = 0; i < count; ++i, ++spawned) {
            const Vec2 entry = site.entries[size_t(e.wavesSpawned + spawned) % site.entries.size()];
            const Vec2 jitter{float(rng_.range(double(-SPAWN_JITTER), double(SPAWN_JITTER))),
                              float(rng_.range(double(-SPAWN_JITTER), double(SPAWN_JITTER)))};
            const int id = spawnEnemy(member.enemy, findSpawn(focus.x + entry.x + jitter.x, focus.y + entry.y + jitter.y));
            Actor* fresh = find(id);
            if (!fresh) continue;
            fresh->enemy.event = e.id;
            fresh->enemy.objective = raidGoal(e, id);
            const EventStage& stage = eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)];
            fresh->enemy.fleeing = stage.goal == EventGoal::Chase;
            if (!stage.alias.empty()) fresh->name = stage.alias;
            emerge(*fresh);
            e.actors.push_back(id);
        }
    }
}

void WorldSim::trackWaves(WorldEvent& e) {
    const bool anyAlive = std::any_of(e.actors.begin(), e.actors.end(), [&](int id) {
        const Actor* a = find(id);
        return a && a->alive();
    });
    if (anyAlive) return;
    e.wavesCleared = e.wavesSpawned;
    e.actors.clear();
}

void WorldSim::spawnWaves(WorldEvent& e) {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    const EventStage& stage = def.stages[size_t(e.stage)];
    if (e.wavesSpawned >= int(stage.waves.size())) return;
    const EventWave& wave = stage.waves[size_t(e.wavesSpawned)];
    bool due = false;
    if (stage.goal == EventGoal::Escort) {
        due = e.travelled >= wave.progress * pathLength(def.sites[size_t(e.site)].path);
    } else {
        const bool cleared = e.wavesSpawned > 0 && e.wavesCleared == e.wavesSpawned;
        due = cleared || e.stageTime >= wave.delay;
    }
    if (!due) return;
    spawnWave(e, wave);
    ++e.wavesSpawned;
}

const Actor* WorldSim::nearestPartyMember(Vec2 at) const {
    const Actor* best = nullptr;
    float bestDistance = 1e9f;
    for (const Actor& a : actors_)
        if (const float d = length(flatOf(a.anim.pos) - at); partyMember(a) && a.alive() && d < bestDistance) best = &a, bestDistance = d;
    return best;
}

void WorldSim::updateCollect(WorldEvent& e, float dt) {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    const float flee = def.stages[size_t(e.stage)].flee;
    const Vec2 home = def.sites[size_t(e.site)].at;
    for (size_t i = 0; i < e.items.size(); ++i) {
        if (e.turned[i]) continue;
        const Actor* chaser = nearestPartyMember(e.items[i]);
        if (!chaser) continue;
        const Vec2 away = e.items[i] - flatOf(chaser->anim.pos);
        const float distance = length(away);
        if (distance < PICK_UP_REACH) {
            e.turned[i] = 1;
            e.presence = std::max(e.presence, PRESENCE_FOR_REWARD);
            continue;
        }
        if (flee <= 0 || distance > FLEE_RANGE) continue;
        const Vec2 forward = away * (1.0f / distance), side{-forward.y, forward.x};
        for (const Vec2 heading : {forward, side, side * -1.0f}) {
            const Vec2 next = e.items[i] + heading * (flee * dt);
            if (length(next - home) > FLEE_LEASH || !walkable(*chaser, next.x, next.y)) continue;
            e.items[i] = next;
            break;
        }
    }
}

void WorldSim::updateHold(WorldEvent& e, float dt) {
    const Vec2 post = eventFocus(e);
    if (partyMembersNear(post, HOLD_RADIUS) == 0) return;
    const bool overrun = std::any_of(e.actors.begin(), e.actors.end(), [&](int id) {
        const Actor* a = find(id);
        return a && a->alive() && length(flatOf(a->anim.pos) - post) < HOLD_RADIUS;
    });
    if (overrun) return;
    e.count += dt;
    e.presence = std::max(e.presence, std::min(e.count, PRESENCE_FOR_REWARD));
}

int WorldSim::easedObjectives(const EventDef& def) const {
    if (!districts_ || !map_ || def.easedBy.empty()) return 0;
    const int most = def.sites.empty() ? 0 : int(def.sites.front().objectives.size()) - 1;
    return std::clamp(districts_->status(map_->id).flag(def.easedBy), 0, std::max(0, most));
}

void WorldSim::updateWork(WorldEvent& e, float dt) {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    const EventStage& stage = def.stages[size_t(e.stage)];
    const float reach = stage.reach > 0 ? stage.reach : WORK_REACH;
    for (size_t i = 0; i < e.work.size(); ++i) {
        if (e.turned[i]) continue;
        const int hands = partyMembersNear(e.items[i], reach);
        const bool harried = std::any_of(e.actors.begin(), e.actors.end(), [&](int id) {
            const Actor* a = find(id);
            return a && a->alive() && length(flatOf(a->anim.pos) - e.items[i]) < std::max(reach, WORK_THREAT_RANGE);
        });
        if (hands == 0 || harried) continue;
        const float worked = dt * (1.0f + WORK_HELPER_SHARE * float(hands - 1));
        e.work[i] += worked;
        e.presence = std::max(e.presence, std::min(e.presence + worked, PRESENCE_FOR_REWARD));
        if (e.work[i] < stage.amount) continue;
        e.turned[i] = 1;
        e.presence = std::max(e.presence, PRESENCE_FOR_REWARD);
    }
}

void WorldSim::updateDeliver(WorldEvent& e) {
    const Vec2 home = eventDefs_->events[size_t(e.def)].sites[size_t(e.site)].at;
    for (size_t i = 0; i < e.items.size(); ++i) {
        if (e.turned[i]) continue;
        const Actor* carrier = e.carriers[i] ? find(e.carriers[i]) : nullptr;
        if (carrier && carrier->alive()) {
            const float yaw = carrier->anim.yaw;
            e.items[i] = flatOf(carrier->anim.pos) - Vec2{std::sin(yaw), std::cos(yaw)} * CARRY_HEIGHT_BEHIND;
            if (length(flatOf(carrier->anim.pos) - home) > DROP_OFF_REACH) continue;
            e.turned[i] = 1;
            e.carriers[i] = 0;
            e.presence = std::max(e.presence, PRESENCE_FOR_REWARD);
            continue;
        }
        e.carriers[i] = 0;
        const Actor* near = nearestPartyMember(e.items[i]);
        if (!near || length(flatOf(near->anim.pos) - e.items[i]) > PICK_UP_REACH) continue;
        if (std::find(e.carriers.begin(), e.carriers.end(), near->id) == e.carriers.end()) e.carriers[i] = near->id;
    }
}

void WorldSim::updateHazard(WorldEvent& e, float dt) {
    const EventHazard& hazard = eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)].hazard;
    if (hazard.gap <= 0 || (e.hazardTimer -= dt) > 0) return;
    e.hazardTimer = hazard.gap;
    std::vector<Vec2> targets;
    for (const Actor& a : actors_)
        if (partyMember(a) && a.alive() && length(flatOf(a.anim.pos) - eventFocus(e)) < HAZARD_RANGE) targets.push_back(flatOf(a.anim.pos));
    for (int k = 0; k < hazard.count && !targets.empty(); ++k) {
        Telegraph t;
        const float spread = k == 0 ? 0.5f : HAZARD_SPREAD * float(k);
        t.center = targets[size_t(k) % targets.size()] + Vec2{float(rng_.range(double(-spread), double(spread))), float(rng_.range(double(-spread), double(spread)))};
        t.radius = hazard.radius;
        t.windup = hazard.windup + 0.25f * float(k);
        t.amount = hazard.damage;
        t.animStarted = true;
        telegraphs_.push_back(t);
    }
}

void WorldSim::cheerJump(const Actor& a) {
    for (WorldEvent& e : worldEvents_) {
        if (!e.engaged || eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)].goal != EventGoal::Jump) continue;
        if (length(flatOf(a.anim.pos) - eventFocus(e)) > JUMP_RANGE) continue;
        e.count += 1;
        e.presence = std::max(e.presence, PRESENCE_FOR_REWARD);
    }
}

void WorldSim::updateEscort(WorldEvent& e, float dt) {
    const Vec2 wagon = eventFocus(e);
    if (eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)].gentle) {
        const bool shaken = std::any_of(actors_.begin(), actors_.end(), [&](const Actor& a) {
            return partyMember(a) && !a.bot && length(a.anim.velocity) > SHAKING_SPEED && length(flatOf(a.anim.pos) - wagon) < ESCORT_REACH;
        });
        if (shaken) e.integrity -= SHAKE_DAMAGE * dt;
    }
    if (partyMembersNear(wagon, ESCORT_REACH) == 0) return;
    const bool blocked = std::any_of(e.actors.begin(), e.actors.end(), [&](int id) {
        const Actor* a = find(id);
        return a && a->alive() && length(flatOf(a->anim.pos) - wagon) < ESCORT_BLOCK_RANGE;
    });
    if (blocked) return;
    const float end = pathLength(eventDefs_->events[size_t(e.def)].sites[size_t(e.site)].path);
    e.travelled = std::min(end, e.travelled + ESCORT_SPEED * dt);
}

bool WorldSim::stageWon(const WorldEvent& e) const {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    const EventStage& stage = def.stages[size_t(e.stage)];
    if (stage.goal == EventGoal::Hold || stage.goal == EventGoal::Jump) return e.count >= stage.amount;
    const bool counted = stage.goal == EventGoal::Valves || stage.goal == EventGoal::Collect || stage.goal == EventGoal::Work || stage.goal == EventGoal::Deliver;
    if (counted) return std::all_of(e.turned.begin(), e.turned.end(), [](uint8_t t) { return t != 0; });
    if (stage.goal == EventGoal::Escort) return e.travelled >= pathLength(def.sites[size_t(e.site)].path);
    return e.wavesCleared == int(stage.waves.size());
}

bool WorldSim::stageLost(const WorldEvent& e) const {
    const EventStage& stage = eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)];
    return e.integrity <= 0 || e.stageTime >= stage.time;
}

void WorldSim::advanceEvent(WorldEvent& e, bool success) {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    const EventStage& stage = def.stages[size_t(e.stage)];
    const int next = success ? stage.next : stage.fallback;
    for (const int id : e.actors) {
        Actor* a = find(id);
        if (!a || !a->alive()) continue;
        if (success) a->enemy.event = 0;
        else removeActor(id);
    }
    if (next >= 0) {
        enterStage(e, next);
        announce(def.stages[size_t(next)].text);
        return;
    }
    const bool contributed = e.presence >= PRESENCE_FOR_REWARD;
    settleEvent(def, success, contributed);
    if (success && contributed) {
        notices_.push_back({RewardNotice::EventDone, def.name, 0});
        if (def.coins > 0) {
            progress_.coins += def.coins;
            notices_.push_back({RewardNotice::Coins, def.name, def.coins});
        }
        grantExperience(def.xp);
    } else if (!success) {
        notices_.push_back({RewardNotice::EventFailed, def.name, 0});
    }
    const size_t key = size_t(siteKey(*eventDefs_, e.def, e.site));
    if (siteRestUntil_.size() <= key) siteRestUntil_.resize(key + 1, 0.0f);
    siteRestUntil_[key] = time_ + SITE_REST;
    e.def = -1;
}

bool WorldSim::eventFits(const EventDef& def) const {
    if (!districts_ || !map_ || !districts_->def(map_->id)) return (def.phases & phaseBit(DistrictPhase::Normal)) != 0 && def.needs.empty();
    return (def.phases & phaseBit(districts_->status(map_->id).phase)) != 0 && districts_->allows(map_->id, def.needs);
}

const DistrictPhaseDef* WorldSim::districtPhase() const {
    const DistrictDef* def = districts_ && map_ ? districts_->def(map_->id) : nullptr;
    return def ? &def->phase(districts_->status(map_->id).phase) : nullptr;
}

void WorldSim::settleEvent(const EventDef& def, bool success, bool contributed) {
    const size_t index = size_t(&def - eventDefs_->events.data());
    if (def.cooldown > 0) {
        if (eventRestUntil_.size() <= index) eventRestUntil_.resize(index + 1, 0.0f);
        eventRestUntil_[index] = time_ + def.cooldown;
    }
    if (!districts_ || !map_) return;
    const Consequence& consequence = success ? def.success : def.failure;
    districts_->apply(map_->id, consequence);
    if (success && contributed) creditHeroes(ContributionKind::Objective, CONTRIBUTION_PER_EVENT, 1e9f);
    if (!consequence.text.empty()) {
        aftermathText_ = consequence.text;
        aftermathDelay_ = DISTRICT_ANNOUNCE_SECONDS;
    }
}

void WorldSim::leavePastPhase() {
    for (WorldEvent& e : worldEvents_) {
        if (e.engaged || eventFits(eventDefs_->events[size_t(e.def)])) continue;
        e.def = -1;
    }
    std::erase_if(worldEvents_, [](const WorldEvent& e) { return e.def < 0; });
}

void WorldSim::disengage(WorldEvent& e) {
    e.engaged = false;
    for (const int id : e.actors) removeActor(id);
    e.actors.clear();
    e.wavesSpawned = e.wavesCleared;
}

void WorldSim::updateEvent(WorldEvent& e, float dt) {
    const float distance = nearestPlayerDistance(eventFocus(e));
    if (!e.engaged && distance < ENGAGE_RANGE) e.engaged = true;
    else if (e.engaged && distance > LEAVE_RANGE) disengage(e);
    if (!e.engaged) {
        e.patienceLeft -= dt;
        if (e.patienceLeft > 0) return;
        const size_t key = size_t(siteKey(*eventDefs_, e.def, e.site));
        if (siteRestUntil_.size() <= key) siteRestUntil_.resize(key + 1, 0.0f);
        siteRestUntil_[key] = time_ + SITE_REST;
        settleEvent(eventDefs_->events[size_t(e.def)], false, false);
        notices_.push_back({RewardNotice::EventFailed, eventDefs_->events[size_t(e.def)].name, 0});
        e.def = -1;
        return;
    }
    e.stageTime += dt;
    if (distance < PRESENCE_RANGE) e.presence += dt;
    trackWaves(e);
    spawnWaves(e);
    const EventGoal goal = eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)].goal;
    if (goal == EventGoal::Escort) updateEscort(e, dt);
    else if (goal == EventGoal::Collect) updateCollect(e, dt);
    else if (goal == EventGoal::Hold) updateHold(e, dt);
    else if (goal == EventGoal::Work) updateWork(e, dt);
    else if (goal == EventGoal::Deliver) updateDeliver(e);
    updateHazard(e, dt);
    if (stageWon(e)) advanceEvent(e, true);
    else if (stageLost(e)) advanceEvent(e, false);
}

void WorldSim::updateEvents(float dt) {
    if (!eventDefs_ || !map_ || actors_.empty()) return;
    leavePastPhase();
    updateDirector(dt);
    for (WorldEvent& e : worldEvents_) updateEvent(e, dt);
    std::erase_if(worldEvents_, [](const WorldEvent& e) { return e.def < 0; });
}

void WorldSim::creditRaider(const Actor& raider) {
    if (!raider.enemy.event || raider.threat.of(actors_[0].id) <= 1.0f) return;
    for (WorldEvent& e : worldEvents_)
        if (e.id == raider.enemy.event) e.presence = std::max(e.presence, PRESENCE_FOR_REWARD);
}

int WorldSim::nearbyValve(Vec3 at) const {
    for (const WorldEvent& e : worldEvents_) {
        const EventDef& def = eventDefs_->events[size_t(e.def)];
        if (!e.engaged || def.stages[size_t(e.stage)].goal != EventGoal::Valves) continue;
        const EventSite& site = def.sites[size_t(e.site)];
        for (size_t i = 0; i < e.turned.size(); ++i)
            if (!e.turned[i] && length(flatOf(at) - (site.at + site.objectives[i])) < VALVE_REACH) return e.id;
    }
    return 0;
}

bool WorldSim::turnValve(const Actor& a) {
    const int id = a.alive() ? nearbyValve(a.anim.pos) : 0;
    for (WorldEvent& e : worldEvents_) {
        if (e.id != id) continue;
        const EventSite& site = eventDefs_->events[size_t(e.def)].sites[size_t(e.site)];
        for (size_t i = 0; i < e.turned.size(); ++i) {
            if (e.turned[i] || length(flatOf(a.anim.pos) - (site.at + site.objectives[i])) >= VALVE_REACH) continue;
            e.turned[i] = 1;
            e.presence += PRESENCE_FOR_REWARD;
            return true;
        }
    }
    return false;
}

}
