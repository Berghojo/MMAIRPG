#include <algorithm>
#include <cmath>

#include "game/content/civil_defs.hpp"
#include "game/content/maps.hpp"
#include "game/sim/event_reach.hpp"
#include "game/sim/reconstruction.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {

WorldPhase worldPhaseOf(DistrictPhase phase) {
    switch (phase) {
        case DistrictPhase::Escalation: return WorldPhase::Awakening;
        case DistrictPhase::Encounter: return WorldPhase::Encounter;
        case DistrictPhase::Aftermath: return WorldPhase::Aftermath;
        case DistrictPhase::Reconstruction: return WorldPhase::Reconstruction;
        case DistrictPhase::Restored: return WorldPhase::Restored;
        case DistrictPhase::Normal:
        case DistrictPhase::Count: break;
    }
    return WorldPhase::Normal;
}

constexpr float FIRST_EVENT_DELAY = 6.0f;
constexpr float EVENT_GAP_MIN = 35.0f, EVENT_GAP_MAX = 70.0f;
constexpr float NEARBY_EVENT_RANGE = 300.0f, NEARBY_EVENT_DELAY = 8.0f;
constexpr float SITE_CLEARANCE = 60.0f, SITE_NOT_ON_TOP = 25.0f, SITE_REST = 240.0f;
constexpr float PRESENCE_RANGE = 35.0f, PRESENCE_FOR_REWARD = 8.0f;
constexpr float SCALING_RANGE = 60.0f;
constexpr float SPAWN_JITTER = 2.0f, WARBAND_SPREAD = 6.0f;
constexpr float BATTLE_TIME = 1.6f;
constexpr int ARRIVALS_PER_STEP = 1;
constexpr float ESCORT_SPEED = 1.6f;
constexpr float PICK_UP_REACH = 1.6f, FLEE_RANGE = 6.0f, FLEE_LEASH = 18.0f;
constexpr float WORK_HELPER_SHARE = 0.5f;
constexpr float CARRY_HEIGHT_BEHIND = 0.6f;
constexpr float HAZARD_RANGE = 26.0f, HAZARD_SPREAD = 3.0f;
constexpr float CONTRIBUTION_PER_EVENT = 30.0f;
constexpr float DISTRICT_ANNOUNCE_SECONDS = 2.0f;
constexpr float FRONT_FROM_COLOSSUS = 110.0f, EVENT_SPACING = 70.0f;
constexpr float ZONE_RETRY = 6.0f, TRAVEL_TIME = 45.0f;
constexpr std::array<float, size_t(EncounterZone::Count)> FIRST_ZONE_EVENTS{6.0f, 16.0f, 30.0f};
constexpr float CITY_LIFE_GOES_ON = 300.0f;
constexpr int MOST_EVENTS_AFAR = 6;
constexpr float HERO_REST = 20.0f, NEAR_ENOUGH = 60.0f;
constexpr float TRIAL_SECONDS = 160.0f;
constexpr float HELPING_HAND = 2.0f;
constexpr float DEED = 8.0f, KILL = 4.0f, STEADY = 1.0f, PARTIAL_REWARD = 0.5f;
constexpr float REFORM_SOON = 2.0f;
constexpr float OVERRUN_RANGE = 45.0f;
constexpr float SHAKING_SPEED = 6.5f, SHAKE_DAMAGE = 25.0f;

Vec2 flatOf(Vec3 p) { return {p.x, p.z}; }

/** A chased thief stays alone and a load that must not be shaken is no battlefield. */
bool fieldsWarband(const EventStage& stage) { return stage.goal != EventGoal::Chase && !stage.gentle; }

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

}

struct SiteChoice {
    int def, site, structure;
    EncounterZone zone;
    mm::Vec2 at;
    float distance, weight;
};

namespace {
std::pair<int, int> restKey(int def, int site, int structure) { return {def, structure >= 0 ? -1 - structure : site}; }

int drawEventKind(const std::vector<SiteChoice>& open, Rng& rng) {
    std::map<int, float> kinds;
    for (const SiteChoice& c : open) kinds[c.def] = std::max(kinds[c.def], c.weight);
    float total = 0;
    for (const auto& kind : kinds) total += kind.second;
    float ticket = float(rng.range(0.0, double(total)));
    for (const auto& [def, weight] : kinds)
        if ((ticket -= weight) < 0) return def;
    return kinds.rbegin()->first;
}
}

void WorldSim::setEvents(const EventCatalog* catalog, uint32_t directorSeed) {
    eventDefs_ = catalog;
    eventRng_ = Rng(uint64_t(directorSeed) * 0x9e3779b97f4a7c15ull + seed_);
    clearEvents();
}

WorldPhase WorldSim::worldPhase() const {
    if (outfitState_.forced() || !district()) return outfitState_.phase();
    return worldPhaseOf(districts_->status(map_->id).phase);
}

void WorldSim::clearEvents() {
    worldEvents_.clear();
    traces_.clear();
    outfitState_.reset();
    siteRestUntil_.clear();
    eventRestUntil_.clear();
    lastEventDef_ = earlierEventDef_ = -1;
    eventChain_.clear();
    zoneTimer_ = FIRST_ZONE_EVENTS;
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

const EventSite& WorldSim::eventSite(const WorldEvent& e) const {
    if (e.structure >= 0) return district()->structures[size_t(e.structure)].yard;
    return eventDefs_->events[size_t(e.def)].sites[size_t(e.site)];
}

Vec2 WorldSim::eventFocus(const WorldEvent& e) const {
    const EventSite& site = eventSite(e);
    return site.path.empty() ? clearOfFeet(site.at) : site.at + alongPath(site.path, e.travelled);
}

Vec2 WorldSim::eventObjective(const WorldEvent& e, size_t index) const {
    const EventSite& site = eventSite(e);
    return clearOfFeet(site.at + site.objectives[index]);
}

Vec2 WorldSim::raidGoal(const WorldEvent& e, int member) const {
    const EventSite& site = eventSite(e);
    const EventGoal goal = eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)].goal;
    if ((goal == EventGoal::Defend || goal == EventGoal::Valves) && !site.objectives.empty())
        return eventObjective(e, size_t(member) % site.objectives.size());
    return eventFocus(e);
}

bool WorldSim::siteBusy(Vec2 at) const {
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

int WorldSim::activeHeroes() const {
    return std::max(1, int(std::count_if(actors_.begin(), actors_.end(), [&](const Actor& a) { return partyMember(a) && !a.external; })));
}

float WorldSim::secondsUntilBoss(int node) const {
    const BossRouteGraph& graph = district()->colossus.route;
    const RouteProgress& route = colossalRoute();
    if (route.travelling() && graph.edges[size_t(route.edge)].to == node) {
        const BossRouteEdge& edge = graph.edges[size_t(route.edge)];
        return edge.seconds * (1.0f - route.along / edge.length);
    }
    const int from = route.travelling() ? graph.edges[size_t(route.edge)].to : route.node();
    float wait = route.travelling() ? graph.nodes[size_t(from)].halt : route.halt;
    for (const int k : graph.leaving(from))
        if (graph.edges[size_t(k)].to == node) wait += graph.edges[size_t(k)].seconds;
    return wait;
}

void WorldSim::openZone(EncounterZone zone, const DistrictPhaseDef& phase) {
    const EventScale scale{activeHeroes()};
    zoneTimer_[size_t(zone)] = scale.gap(phase.eventGap, float(eventRng_.range(0, 1)));
    if (int(worldEvents_.size()) >= scale.most(phase.events)) return;
    std::vector<SiteChoice> open = openSites(flatOf(actors_[0].anim.pos));
    std::erase_if(open, [&](const SiteChoice& c) { return c.zone != zone; });
    if (!startOne(std::move(open), false)) zoneTimer_[size_t(zone)] = std::min(zoneTimer_[size_t(zone)], ZONE_RETRY);
}

std::vector<Vec2> WorldSim::troubledPlaces() const {
    if (!district()) return {};
    const DistrictPhase phase = districts_->status(map_->id).phase;
    if (phase != DistrictPhase::Encounter && phase != DistrictPhase::Aftermath && phase != DistrictPhase::Reconstruction) return {};
    const BossRouteGraph& graph = district()->colossus.route;
    std::vector<Vec2> places;
    if (colossusFights()) places.push_back(colossus_.at);
    for (const int node : colossalRoute().visited) places.push_back(graph.nodes[size_t(node)].at);
    if (places.empty()) places.push_back(graph.nodes.empty() ? district()->heart : graph.nodes[size_t(graph.start)].at);
    return places;
}

/** The titan shakes only the part of the city it walks through: elsewhere people go on living and go on needing help. */
bool WorldSim::farFromTrouble(Vec2 at) const {
    const std::vector<Vec2> places = troubledPlaces();
    return !places.empty() && std::all_of(places.begin(), places.end(), [&](Vec2 p) { return length(p - at) > CITY_LIFE_GOES_ON; });
}

bool WorldSim::ordinaryDayAt(const EventDef& def, Vec2 at) const {
    return def.zone == EncounterZone::Count && (def.phases & phaseBit(DistrictPhase::Normal)) != 0 && farFromTrouble(at);
}

void WorldSim::updateDirector(float dt) {
    const DistrictPhaseDef* phase = districtPhase();
    const bool cityLife = farFromTrouble(flatOf(actors_[0].anim.pos));
    if (phase && phase->events == 0 && !cityLife) return;
    if (encounterZones() && !cityLife) {
        for (const EncounterZone zone : {EncounterZone::Front, EncounterZone::Active, EncounterZone::Rear})
            if ((zoneTimer_[size_t(zone)] -= dt) <= 0) openZone(zone, *phase);
        return;
    }
    zoneTimer_ = FIRST_ZONE_EVENTS;
    const Vec2 hero = flatOf(actors_[0].anim.pos);
    const int nearby = int(std::count_if(worldEvents_.begin(), worldEvents_.end(), [&](const WorldEvent& e) { return length(eventFocus(e) - hero) < NEARBY_EVENT_RANGE; }));
    const bool quiet = nearby == 0;
    if (quiet) directorTimer_ = std::min(directorTimer_, NEARBY_EVENT_DELAY);
    directorTimer_ -= dt;
    if (directorTimer_ > 0) return;
    const ValueRange gap = phase ? phase->eventGap : ValueRange{EVENT_GAP_MIN, EVENT_GAP_MAX};
    directorTimer_ = float(eventRng_.range(double(gap.min), double(gap.max) + 0.01));
    if (phase && phase->events > 0 && nearby >= phase->events) return;
    if (!quiet && int(worldEvents_.size()) - nearby >= MOST_EVENTS_AFAR) return;
    startOne(openSites(hero), quiet);
}

bool WorldSim::startOne(std::vector<SiteChoice> open, bool quiet) {
    auto narrow = [&](auto keep) {
        if (std::any_of(open.begin(), open.end(), keep)) std::erase_if(open, [&](const SiteChoice& c) { return !keep(c); });
    };
    if (quiet) narrow([](const SiteChoice& c) { return c.distance < NEARBY_EVENT_RANGE; });
    narrow([&](const SiteChoice& c) { return std::none_of(worldEvents_.begin(), worldEvents_.end(), [&](const WorldEvent& e) { return length(eventFocus(e) - c.at) < EVENT_SPACING; }); });
    narrow([&](const SiteChoice& c) { return std::none_of(worldEvents_.begin(), worldEvents_.end(), [&](const WorldEvent& e) { return e.def == c.def; }); });
    narrow([&](const SiteChoice& c) { return c.def != lastEventDef_; });
    narrow([&](const SiteChoice& c) { return c.def != earlierEventDef_; });
    if (open.empty()) return false;
    const int def = drawEventKind(open, eventRng_);
    if (!eventRng_.chance(double(eventDefs_->events[size_t(def)].chance))) return false;
    std::erase_if(open, [&](const SiteChoice& c) { return c.def != def; });
    float most = 0;
    for (const SiteChoice& c : open) most = std::max(most, c.weight);
    std::erase_if(open, [&](const SiteChoice& c) { return c.weight < most; });
    const SiteChoice& chosen = open[size_t(eventRng_.intRange(0, int(open.size()) - 1))];
    return beginEvent(chosen.def, chosen.site, chosen.structure, chosen.zone) != 0;
}

std::optional<MovingEncounterZoneManager> WorldSim::encounterZones() const {
    if (!district() || !districts_->status(map_->id).encounter.active) return std::nullopt;
    const BossRouteGraph& graph = district()->colossus.route;
    RouteProgress route = colossalRoute();
    return MovingEncounterZoneManager(graph, route, BossNavigationController(graph, route).position());
}

std::vector<SiteChoice> WorldSim::openSites(Vec2 hero) const {
    const std::string here = map_->info().key;
    const std::optional<MovingEncounterZoneManager> zones = encounterZones();
    std::optional<EventScene> scene;
    if (district()) scene = EventTriggerEvaluator::observe(districts_->status(map_->id), districts_->atDestination(map_->id));
    std::vector<SiteChoice> open;
    auto consider = [&](int d, int site, int structure, const EventSite& place, const std::string& name) {
        const EventDef& def = eventDefs_->events[size_t(d)];
        const float distance = length(place.at - hero);
        if (const auto rest = siteRestUntil_.find(restKey(d, site, structure)); rest != siteRestUntil_.end() && time_ < rest->second) return;
        if (distance < SITE_NOT_ON_TOP || siteBusy(place.at)) return;
        const bool ordinary = ordinaryDayAt(def, place.at);
        if (!ordinary && !eventFits(def, name)) return;
        const int node = zones ? district()->colossus.route.node(place.node) : -1;
        if (zones && def.zone != EncounterZone::Count && !zones->holds(def.zone, place.at, node)) return;
        if (zones && def.zone == EncounterZone::Count && !ordinary && length(place.at - zones->boss()) < FRONT_FROM_COLOSSUS) return;
        if (zones && def.zone == EncounterZone::Front && secondsUntilBoss(node) < TRAVEL_TIME) return;
        const float weight = def.weight * eventChain_.urge(d, name, time_) * (scene ? EventTriggerEvaluator::freshness(districts_->status(map_->id), def) : 1.0f);
        open.push_back({d, site, structure, def.zone, place.at, distance, weight});
    };
    for (size_t d = 0; d < eventDefs_->events.size(); ++d) {
        const EventDef& def = eventDefs_->events[d];
        if (def.map != here || (d < eventRestUntil_.size() && time_ < eventRestUntil_[d])) continue;
        if (scene && !EventTriggerEvaluator::ready(def, *scene)) continue;
        for (size_t s = 0; s < def.sites.size(); ++s) consider(int(d), int(s), -1, def.sites[s], def.sites[s].node);
        if (def.ruins.empty() || !district()) continue;
        for (const int ruin : damagedStructures(def, *district(), districts_->status(map_->id))) {
            const StructureDef& s = district()->structures[size_t(ruin)];
            consider(int(d), 0, ruin, s.yard, s.id);
        }
    }
    return open;
}

int WorldSim::startEvent(int def, int site) {
    const EventDef* d = eventDefs_ ? eventDefs_->event(def) : nullptr;
    if (!d) return 0;
    if (d->ruins.empty()) return site < 0 || site >= int(d->sites.size()) ? 0 : beginEvent(def, site, -1, d->zone);
    if (!district() || site < 0 || site >= int(district()->structures.size())) return 0;
    return beginEvent(def, 0, site, d->zone);
}

int WorldSim::beginEvent(int def, int site, int structure, EncounterZone zone) {
    const EventDef* d = eventDefs_->event(def);
    WorldEvent e;
    e.id = nextEvent_++;
    e.def = def;
    e.site = site;
    e.structure = structure;
    e.zone = zone;
    e.patienceLeft = d->patience;
    e.maxIntegrity = d->integrity;
    e.players = activeHeroes();
    worldEvents_.push_back(e);
    enterStage(worldEvents_.back(), 0);
    earlierEventDef_ = lastEventDef_;
    lastEventDef_ = def;
    if (nearestPlayerDistance(eventSite(worldEvents_.back()).at) < ANNOUNCE_RANGE) {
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
    const EventSite& site = eventSite(e);
    e.turned.assign(site.objectives.size(), 0);
    for (int i = 0; i < std::min(easedObjectives(def), int(site.objectives.size()) - 1); ++i) e.turned[size_t(i)] = 1;
    e.work.assign(site.objectives.size(), 0.0f);
    e.carriers.assign(site.objectives.size(), 0);
    e.hazardTimer = def.stages[size_t(stage)].hazard.gap;
    e.count = 0;
    e.items.clear();
    for (size_t i = 0; i < site.objectives.size(); ++i) e.items.push_back(eventObjective(e, i));
    e.actors.clear();
    e.reserves.clear();
}

void WorldSim::sendRaider(WorldEvent& e, const RaidReserve& raider) {
    const EventStage& stage = eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)];
    const EventSite& site = eventSite(e);
    const Vec2 focus = eventFocus(e), entry = site.entries[size_t(nextId_) % site.entries.size()];
    const double spread = double(raider.mass < 1 ? WARBAND_SPREAD : SPAWN_JITTER);
    const Vec2 jitter{float(rng_.range(-spread, spread)), float(rng_.range(-spread, spread))};
    const int id = spawnEnemy(raider.enemy, findSpawn(focus.x + entry.x + jitter.x, focus.y + entry.y + jitter.y));
    Actor* fresh = find(id);
    if (!fresh) return;
    fresh->enemy.mass = raider.mass;
    fresh->enemy.theme = raider.theme;
    fresh->hp = fresh->maxHp *= fresh->enemy.health();
    restoreEnemy(*fresh);
    fresh->enemy.event = e.id;
    fresh->enemy.objective = raidGoal(e, id);
    fresh->enemy.fleeing = stage.goal == EventGoal::Chase;
    if (!stage.alias.empty()) fresh->name = stage.alias;
    emerge(*fresh);
    e.actors.push_back(id);
}

std::vector<int> WorldSim::warbandOf(const EventWave& wave, int raiders, int waveNumber) const {
    std::vector<int> authored, allies, elites;
    const auto addOnce = [](std::vector<int>& list, int enemy) {
        if (std::find(list.begin(), list.end(), enemy) == list.end()) list.push_back(enemy);
    };
    for (const WaveMember& member : wave.members)
        if (const EnemyDef* def = enemies_->enemy(member.enemy); def && !def->towering()) addOnce(authored, member.enemy);
    if (authored.empty()) return {};
    const int home = enemies_->enemy(authored.front())->faction;
    for (int i = 0; i < int(enemies_->enemies.size()); ++i) {
        const EnemyDef& def = enemies_->enemies[size_t(i)];
        const bool local = def.faction == home || enemies_->factions[size_t(def.faction)].groupsOn(map_->info().key) > 0;
        if (local && !def.towering() && std::find(authored.begin(), authored.end(), i) == authored.end()) allies.push_back(i);
        if (def.faction == home && def.rank == EnemyRank::Elite) elites.push_back(i);
    }
    const int bodies = std::clamp(raiders * BODIES_PER_RAIDER, SMALLEST_WARBAND, LARGEST_WARBAND);
    std::vector<int> band;
    for (int i = 0; i < bodies; ++i) {
        const bool ally = i % 2 == 1 && !allies.empty();
        const std::vector<int>& kinds = ally ? allies : authored;
        band.push_back(kinds[size_t(i / 2 + (ally ? waveNumber : 0)) % kinds.size()]);
    }
    if (waveNumber > 0 && !elites.empty()) band.back() = elites.front();
    return band;
}

void WorldSim::spawnWave(WorldEvent& e, const EventWave& wave) {
    if (!enemies_) return;
    const EventStage& stage = eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)];
    const int extraMembers = std::max(0, partyMembersNear(eventFocus(e), SCALING_RANGE) - 1);
    EventWave scaled = wave;
    for (WaveMember& member : scaled.members) member.count += int(member.perExtraMember * float(extraMembers));
    const auto reserve = [&](int enemy, float mass) {
        return RaidReserve{enemy, mass, enemies_->overlaid(enemy, wave.theme) ? wave.theme : -1};
    };
    int lesser = 0;
    for (const WaveMember& member : scaled.members) {
        const EnemyDef* def = enemies_->enemy(member.enemy);
        if (def && !def->towering() && fieldsWarband(stage)) lesser += member.count;
        else e.reserves.insert(e.reserves.end(), size_t(member.count), reserve(member.enemy, 1.0f));
    }
    if (lesser == 0) return;
    const std::vector<int> band = warbandOf(wave, lesser, e.wavesSpawned);
    for (const int enemy : band) e.reserves.push_back(reserve(enemy, float(lesser) / float(band.size())));
}

void WorldSim::pourIn(WorldEvent& e) {
    if (e.reserves.empty()) return;
    int here = 0, everywhere = 0;
    for (const Actor& a : actors_) {
        if (!a.enemy.event || !a.alive()) continue;
        ++everywhere;
        here += a.enemy.event == e.id ? 1 : 0;
    }
    const int room = std::min({MOST_RAIDERS_AT_ONCE - here, MOST_RAIDERS_ON_MAP - everywhere, ARRIVALS_PER_STEP, int(e.reserves.size())});
    for (int i = 0; i < room; ++i) sendRaider(e, e.reserves[size_t(i)]);
    if (room > 0) e.reserves.erase(e.reserves.begin(), e.reserves.begin() + room);
}

void WorldSim::collapse(Actor& a) {
    cancelEnemyAbility(a);
    a.hp = 0;
    a.deadTime = 0;
    a.fx = {};
    startAction(a, Action::Death);
}

void WorldSim::trackWaves(WorldEvent& e) {
    if (!e.reserves.empty()) return;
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
        due = e.travelled >= wave.progress * pathLength(eventSite(e).path);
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
    const Vec2 home = eventSite(e).at;
    for (size_t i = 0; i < e.items.size(); ++i) {
        if (e.turned[i]) continue;
        const Actor* chaser = nearestPartyMember(e.items[i]);
        if (!chaser) continue;
        const Vec2 away = e.items[i] - flatOf(chaser->anim.pos);
        const float distance = length(away);
        if (distance < PICK_UP_REACH && (flee > 0 || chaser->bot)) {
            e.turned[i] = 1;
            contribute(e, chaser->id, ContributionKind::Interaction, DEED);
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

bool WorldSim::raidersWithin(const WorldEvent& e, Vec2 at, float range) const {
    return std::any_of(e.actors.begin(), e.actors.end(), [&](int id) {
        const Actor* a = find(id);
        return a && a->alive() && length(flatOf(a->anim.pos) - at) < range;
    });
}

float WorldSim::paceWithin(const WorldEvent& e, Vec2 at, float radius) const { return raidersWithin(e, at, radius) ? CONTESTED_PACE : 1.0f; }

void WorldSim::updateHold(WorldEvent& e, float dt) {
    const Vec2 post = eventFocus(e);
    if (partyMembersNear(post, HOLD_RADIUS) == 0) return;
    e.count += dt * paceWithin(e, post, HOLD_RADIUS);
    e.presence = std::max(e.presence, std::min(e.count, PRESENCE_FOR_REWARD));
    for (const Actor& a : actors_)
        if (partyMember(a) && a.alive() && length(flatOf(a.anim.pos) - post) < HOLD_RADIUS) contribute(e, a.id, ContributionKind::Objective, STEADY * dt);
}

int WorldSim::easedObjectives(const EventDef& def) const {
    if (!districts_ || !map_ || def.easedBy.empty()) return 0;
    return std::max(0, districts_->status(map_->id).flag(def.easedBy));
}

/** Circles overlap where work lies close together; everybody works on the nearest piece only. */
std::optional<size_t> WorldSim::workPlaceOf(const WorldEvent& e, const Actor& a) const {
    const float reach = workReach(eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)]);
    std::optional<size_t> best;
    float nearest = reach;
    for (size_t i = 0; i < e.work.size(); ++i) {
        const float distance = length(flatOf(a.anim.pos) - e.items[i]);
        if (!e.turned[i] && distance < nearest) best = i, nearest = distance;
    }
    return best;
}

void WorldSim::advanceWork(WorldEvent& e, size_t item, float seconds) {
    e.work[item] += seconds;
    e.presence = std::max(e.presence, std::min(e.presence + seconds, PRESENCE_FOR_REWARD));
    if (e.work[item] < stageAmount(e)) return;
    e.turned[item] = 1;
    e.presence = std::max(e.presence, PRESENCE_FOR_REWARD);
}

void WorldSim::updateWork(WorldEvent& e, float dt) {
    const float reach = workReach(eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)]);
    std::vector<int> hands(e.work.size(), 0);
    for (size_t i = 0; i < e.work.size(); ++i)
        if (!e.turned[i]) e.items[i] = clearOfFeet(e.items[i]);
    for (const Actor& a : actors_) {
        const std::optional<size_t> place = partyMember(a) && a.alive() ? workPlaceOf(e, a) : std::nullopt;
        if (!place) continue;
        ++hands[*place];
        contribute(e, a.id, ContributionKind::Repair, STEADY * dt);
    }
    for (size_t i = 0; i < hands.size(); ++i)
        if (hands[i] > 0) advanceWork(e, i, dt * (1.0f + WORK_HELPER_SHARE * float(hands[i] - 1)) * paceWithin(e, e.items[i], reach));
}

void WorldSim::updateDeliver(WorldEvent& e) {
    const Vec2 home = eventFocus(e);
    for (size_t i = 0; i < e.items.size(); ++i) {
        if (e.turned[i]) continue;
        const Actor* carrier = e.carriers[i] ? find(e.carriers[i]) : nullptr;
        if (carrier && carrier->alive()) {
            const float yaw = carrier->anim.yaw;
            e.items[i] = flatOf(carrier->anim.pos) - Vec2{std::sin(yaw), std::cos(yaw)} * CARRY_HEIGHT_BEHIND;
            if (length(flatOf(carrier->anim.pos) - home) > DROP_OFF_REACH) continue;
            e.turned[i] = 1;
            e.carriers[i] = 0;
            contribute(e, carrier->id, ContributionKind::Repair, DEED);
            continue;
        }
        e.carriers[i] = 0;
        e.items[i] = clearOfFeet(e.items[i]);
        const Actor* near = nearestPartyMember(e.items[i]);
        if (!near || !near->bot || length(flatOf(near->anim.pos) - e.items[i]) > PICK_UP_REACH) continue;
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
        contribute(e, a.id, ContributionKind::Interaction, DEED);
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
    for (const Actor& a : actors_)
        if (partyMember(a) && a.alive() && length(flatOf(a.anim.pos) - wagon) < ESCORT_REACH) contribute(e, a.id, ContributionKind::Escort, STEADY * dt);
    const float end = pathLength(eventSite(e).path);
    e.travelled = std::min(end, e.travelled + ESCORT_SPEED * paceWithin(e, wagon, ESCORT_REACH) * dt);
}

bool WorldSim::stageWon(const WorldEvent& e) const {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    const EventStage& stage = def.stages[size_t(e.stage)];
    if (stage.goal == EventGoal::Hold || stage.goal == EventGoal::Jump) return e.count >= stageAmount(e);
    const bool counted = stage.goal == EventGoal::Valves || stage.goal == EventGoal::Collect || stage.goal == EventGoal::Work || stage.goal == EventGoal::Deliver;
    if (counted) return std::all_of(e.turned.begin(), e.turned.end(), [](uint8_t t) { return t != 0; });
    if (stage.goal == EventGoal::Escort) return e.travelled >= pathLength(eventSite(e).path);
    return e.wavesCleared == int(stage.waves.size());
}

bool WorldSim::stageLost(const WorldEvent& e) const {
    return e.integrity <= 0 || e.stageTime >= stageTimeLimit(e);
}

float WorldSim::stageAmount(const WorldEvent& e) const {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    return EventScale{e.players}.amount(def, def.stages[size_t(e.stage)].amount);
}

float WorldSim::stageTimeLimit(const WorldEvent& e) const {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    const EventStage& stage = def.stages[size_t(e.stage)];
    const float limit = EventScale{e.players}.time(def, stage.time) * (!stage.waves.empty() && fieldsWarband(stage) ? BATTLE_TIME : 1.0f);
    return e.id == colossus_.trialEvent ? std::min(limit, TRIAL_SECONDS) : limit;
}

float WorldSim::stageShare(const WorldEvent& e) const {
    const EventStage& stage = eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)];
    const float amount = std::max(0.01f, stageAmount(e));
    switch (stage.goal) {
        case EventGoal::Hold:
        case EventGoal::Jump: return std::min(1.0f, e.count / amount);
        case EventGoal::Escort: return e.travelled / std::max(1.0f, pathLength(eventSite(e).path));
        case EventGoal::Defend:
        case EventGoal::Hunt:
        case EventGoal::Chase: return stage.waves.empty() ? 0.0f : float(e.wavesCleared) / float(stage.waves.size());
        default: break;
    }
    float done = 0;
    for (size_t i = 0; i < e.turned.size(); ++i) done += e.turned[i] ? 1.0f : stage.goal == EventGoal::Work ? std::min(1.0f, e.work[i] / amount) : 0.0f;
    return e.turned.empty() ? 0.0f : done / float(e.turned.size());
}

std::string WorldSim::eventPlace(const WorldEvent& e) const { return e.structure >= 0 && district() ? district()->structures[size_t(e.structure)].id : eventSite(e).node; }

void WorldSim::contribute(WorldEvent& e, int actor, ContributionKind kind, float points) {
    e.efforts.add(actor, points);
    if (points >= KILL) e.presence = std::max(e.presence, PRESENCE_FOR_REWARD);
    const Actor* hero = find(actor);
    if (hero && !hero->bot && district()) districts_->credit(map_->id, hero->name, kind, points);
}

void WorldSim::creditHelpers(const WorldEvent& e, float quality) {
    if (!district()) return;
    for (const Actor& a : actors_) {
        if (!partyMember(a) || a.bot) continue;
        const EffortShare effort = e.efforts.judge(a.id, helpsAt(e, a));
        if (effort.rewarded()) districts_->credit(map_->id, a.name, ContributionKind::Objective, CONTRIBUTION_PER_EVENT * effort.share() * quality);
    }
}

bool WorldSim::helpsAt(const WorldEvent& e, const Actor& a) const {
    return heroIdle_ < HERO_REST && length(flatOf(a.anim.pos) - eventFocus(e)) < NEAR_ENOUGH;
}

void WorldSim::rewardEvent(const WorldEvent& e, EventOutcome outcome) {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    const float quality = outcome == EventOutcome::Partial ? PARTIAL_REWARD : 1.0f;
    creditHelpers(e, quality);
    const EffortShare effort = e.efforts.judge(actors_[0].id, helpsAt(e, actors_[0]));
    if (!effort.rewarded()) return;
    const float share = effort.share() * quality;
    notices_.push_back({RewardNotice::EventDone, def.name, 0});
    if (const int coins = int(std::lround(float(def.coins) * share)); coins > 0) {
        progress_.coins += coins;
        notices_.push_back({RewardNotice::Coins, def.name, coins});
    }
    grantExperience(int(std::lround(float(def.xp) * share)));
    if (map_) gainLegendary(ContributionRewardManager::forEvent(map_->id, def.phases, share));
}

void WorldSim::advanceEvent(WorldEvent& e, EventOutcome outcome) {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    const EventStage& stage = def.stages[size_t(e.stage)];
    const bool success = outcome == EventOutcome::Success;
    if (outcome == EventOutcome::Timeout && !def.partial.empty() && stageShare(e) >= def.partialFrom) outcome = EventOutcome::Partial;
    const int next = success ? stage.next : stage.fallback;
    for (const int id : e.actors) {
        Actor* a = find(id);
        if (!a || !a->alive()) continue;
        if (!success) {
            removeActor(id);
            continue;
        }
        a->enemy.event = 0;
        if (a->enemy.lesser()) collapse(*a);
    }
    if (next >= 0) {
        enterStage(e, next);
        announce(def.stages[size_t(next)].text);
        return;
    }
    settleEvent(e, outcome);
    if (success || outcome == EventOutcome::Partial) rewardEvent(e, outcome);
    else notices_.push_back({RewardNotice::EventFailed, def.name, 0});
    restSite(e);
    e.def = -1;
}

void WorldSim::restSite(const WorldEvent& e) { siteRestUntil_[restKey(e.def, e.site, e.structure)] = time_ + SITE_REST; }

bool WorldSim::eventFits(const EventDef& def, const std::string& place) const {
    if (!districts_ || !map_ || !districts_->def(map_->id)) return (def.phases & phaseBit(DistrictPhase::Normal)) != 0 && def.needs.empty();
    if ((def.phases & phaseBit(districts_->status(map_->id).phase)) == 0) return false;
    std::vector<DistrictNeed> needs = def.needs;
    for (DistrictNeed& need : needs) need.flag = nameAt(need.flag, place), need.structure = nameAt(need.structure, place);
    return districts_->allows(map_->id, needs);
}

const DistrictPhaseDef* WorldSim::districtPhase() const {
    const DistrictDef* def = districts_ && map_ ? districts_->def(map_->id) : nullptr;
    return def ? &def->phase(districts_->status(map_->id).phase) : nullptr;
}

void WorldSim::razeAround(Vec2 at, float radius) {
    const DistrictDef* def = district();
    for (size_t i = 0; def && i < def->structures.size(); ++i)
        if (def->structures[i].distanceToHouse(at) < radius) districts_->strike(def->map, int(i), def->structures[i].integrity);
}

void WorldSim::settleEvent(const WorldEvent& e, EventOutcome outcome) {
    settleSquad(e.id, outcome == EventOutcome::Success || outcome == EventOutcome::Partial);
    if (district() && outcome == EventOutcome::Success) districts_->changeReadiness(map_->id, 1);
    else if (district() && outcome != EventOutcome::Partial && e.begun()) districts_->changeReadiness(map_->id, -1);
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    leaveTrace(e, outcome);
    const size_t index = size_t(e.def);
    if (def.cooldown > 0) {
        if (eventRestUntil_.size() <= index) eventRestUntil_.resize(index + 1, 0.0f);
        eventRestUntil_[index] = time_ + def.cooldown;
    }
    if (!districts_ || !map_) return;
    const std::string place = eventPlace(e);
    eventChain_.conclude(*eventDefs_, def, outcome, place, time_);
    districts_->remember(map_->id, def.id, outcome);
    const Consequence* const results[] = {&def.success, &def.partial, &def.failure, &def.timeout};
    const Consequence consequence = consequenceAt(*results[size_t(outcome)], place);
    const bool ofThisPhase = (def.phases & phaseBit(districts_->status(map_->id).phase)) != 0;
    if (ofThisPhase || !ordinaryDayAt(def, eventSite(e).at)) districts_->apply(map_->id, consequence);
    if (consequence.stagger > 0 && colossusFights()) colossus_.stagger = std::max(colossus_.stagger, consequence.stagger);
    if (consequence.reform && colossusFights()) restoreParts();
    if (consequence.raze > 0) razeAround(eventFocus(e), consequence.raze);
    if (e.id == colossus_.trialEvent && colossusOnTrial()) concludeTrial(outcome == EventOutcome::Success || outcome == EventOutcome::Partial);
    if (!consequence.text.empty()) {
        aftermathText_ = consequence.text;
        aftermathDelay_ = DISTRICT_ANNOUNCE_SECONDS;
    }
}

void WorldSim::restoreParts() {
    for (PartStatus& p : districts_->encounter(map_->id).parts)
        if (p.health <= 0) p.reform = std::min(p.reform, REFORM_SOON);
}

bool WorldSim::outOfZone(const WorldEvent& e) const {
    const std::optional<MovingEncounterZoneManager> zones = encounterZones();
    if (!zones || e.zone != EncounterZone::Front) return false;
    const int node = district()->colossus.route.node(eventSite(e).node);
    return std::find(zones->ahead().begin(), zones->ahead().end(), node) == zones->ahead().end();
}

void WorldSim::overrun(WorldEvent& e) {
    if (e.zone != EncounterZone::Front || !colossusFights() || length(eventFocus(e) - colossus_.at) > OVERRUN_RANGE) return;
    announce(eventDefs_->events[size_t(e.def)].name + ": Der Koloss hat alles ueberrannt!");
    advanceEvent(e, stageShare(e) >= eventDefs_->events[size_t(e.def)].partialFrom ? EventOutcome::Timeout : EventOutcome::Failure);
}

/** Gives an unsolved event up. One from a past phase is only remembered as lost, its price belonged to that phase. */
void WorldSim::forfeit(WorldEvent& e, bool pays) {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    restSite(e);
    if (pays) settleEvent(e, EventOutcome::Timeout);
    else if (district()) districts_->remember(map_->id, def.id, EventOutcome::Timeout);
    notices_.push_back({RewardNotice::EventFailed, def.name, 0});
    e.def = -1;
}

void WorldSim::forfeitBegunEvents() {
    for (WorldEvent& e : worldEvents_)
        if (e.def >= 0 && e.begun()) forfeit(e, true);
}

void WorldSim::yieldToColossus() {
    for (WorldEvent& e : worldEvents_) {
        if (ordinaryDayAt(eventDefs_->events[size_t(e.def)], eventSite(e).at)) continue;
        disengage(e);
        forfeit(e, false);
    }
    std::erase_if(worldEvents_, [](const WorldEvent& e) { return e.def < 0; });
}

void WorldSim::leavePastPhase() {
    if (district()) noticePhase();
    for (WorldEvent& e : worldEvents_) {
        const EventDef& def = eventDefs_->events[size_t(e.def)];
        if (e.engaged || ordinaryDayAt(def, eventSite(e).at) || (eventFits(def, eventPlace(e)) && !outOfZone(e))) continue;
        const bool samePhase = !district() || (def.phases & phaseBit(districts_->status(map_->id).phase)) != 0;
        const bool titanBeaten = district() && !samePhase && titanFell(districts_->status(map_->id).outcome);
        if (e.begun() && !titanBeaten) forfeit(e, samePhase);
        e.def = -1;
    }
    std::erase_if(worldEvents_, [](const WorldEvent& e) { return e.def < 0; });
}

void WorldSim::disengage(WorldEvent& e) {
    e.engaged = false;
    for (const int id : e.actors) removeActor(id);
    e.actors.clear();
    e.reserves.clear();
    e.wavesSpawned = e.wavesCleared;
}

void WorldSim::updateEvent(WorldEvent& e, float dt) {
    const float distance = nearestPlayerDistance(eventFocus(e));
    if (!e.engaged && distance < EVENT_ENGAGE_RANGE) e.engaged = true;
    else if (e.engaged && distance > EVENT_LEAVE_RANGE) disengage(e);
    if (!e.engaged) {
        e.patienceLeft -= dt;
        if (e.begun()) e.stageTime += dt;
        if (e.patienceLeft <= 0 || e.stageTime >= stageTimeLimit(e)) forfeit(e, true);
        return;
    }
    e.stageTime += dt;
    e.handPause = std::max(0.0f, e.handPause - dt);
    if (distance < PRESENCE_RANGE) e.presence += dt;
    trackWaves(e);
    spawnWaves(e);
    pourIn(e);
    const EventGoal goal = eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)].goal;
    if (goal == EventGoal::Escort) updateEscort(e, dt);
    else if (goal == EventGoal::Collect) updateCollect(e, dt);
    else if (goal == EventGoal::Hold) updateHold(e, dt);
    else if (goal == EventGoal::Work) updateWork(e, dt);
    else if (goal == EventGoal::Deliver) updateDeliver(e);
    updateHazard(e, dt);
    if (stageWon(e)) advanceEvent(e, EventOutcome::Success);
    else if (stageLost(e)) advanceEvent(e, e.integrity <= 0 ? EventOutcome::Failure : EventOutcome::Timeout);
}

void WorldSim::updateEvents(float dt) {
    if (!eventDefs_ || !map_ || actors_.empty()) return;
    leavePastPhase();
    updateDirector(dt);
    for (WorldEvent& e : worldEvents_) {
        updateEvent(e, dt);
        if (e.def >= 0) overrun(e);
    }
    std::erase_if(worldEvents_, [](const WorldEvent& e) { return e.def < 0; });
    updateTraces(dt);
    const bool fighting = std::any_of(worldEvents_.begin(), worldEvents_.end(), [](const WorldEvent& e) { return e.engaged; });
    outfitState_.update(dt, fighting, phaseTimings(civilCatalog()));
}

void WorldSim::creditRaider(const Actor& raider) {
    if (!raider.enemy.event) return;
    for (WorldEvent& e : worldEvents_)
        if (e.id == raider.enemy.event) {
            e.presence = std::max(e.presence, PRESENCE_FOR_REWARD);
            for (const Actor& a : actors_)
                if (partyMember(a) && raider.threat.of(a.id) > 1.0f) contribute(e, a.id, ContributionKind::Damage, KILL * raider.enemy.mass);
        }
}

std::optional<EventHandle> WorldSim::handleOf(const WorldEvent& e, Vec2 at) const {
    if (!e.engaged || e.def < 0) return std::nullopt;
    const EventStage& stage = eventDefs_->events[size_t(e.def)].stages[size_t(e.stage)];
    std::optional<EventHandle> best;
    float nearest = HAND_REACH;
    auto offer = [&](HandWork kind, size_t item, Vec2 place) {
        const float distance = length(at - place);
        if (distance < nearest) best = EventHandle{e.id, kind, item, place}, nearest = distance;
    };
    const size_t objectives = eventSite(e).objectives.size();
    switch (stage.goal) {
        case EventGoal::Valves:
            for (size_t i = 0; i < std::min(e.turned.size(), objectives); ++i)
                if (!e.turned[i]) offer(HandWork::Turn, i, eventObjective(e, i));
            break;
        case EventGoal::Work:
            for (size_t i = 0; i < e.items.size(); ++i)
                if (!e.turned[i]) offer(HandWork::Help, i, e.items[i]);
            break;
        case EventGoal::Deliver:
            for (size_t i = 0; i < e.items.size(); ++i)
                if (!e.turned[i] && !e.carriers[i]) offer(HandWork::Lift, i, e.items[i]);
            break;
        case EventGoal::Collect:
            for (size_t i = 0; i < e.items.size() && stage.flee <= 0; ++i)
                if (!e.turned[i]) offer(HandWork::Gather, i, e.items[i]);
            break;
        case EventGoal::Hold: offer(HandWork::Help, 0, eventFocus(e)); break;
        case EventGoal::Escort: offer(HandWork::Mend, 0, eventFocus(e)); break;
        case EventGoal::Defend:
            for (size_t i = 0; i < objectives; ++i) offer(HandWork::Mend, i, eventObjective(e, i));
            break;
        default: break;
    }
    if (best && best->kind == HandWork::Mend && e.integrity >= e.maxIntegrity) return std::nullopt;
    return best;
}

std::optional<EventHandle> WorldSim::nearbyHandle(Vec3 at) const {
    for (const WorldEvent& e : worldEvents_)
        if (const std::optional<EventHandle> handle = handleOf(e, flatOf(at))) return handle;
    return std::nullopt;
}

bool WorldSim::carriesFor(const WorldEvent& e, int actor) const { return std::find(e.carriers.begin(), e.carriers.end(), actor) != e.carriers.end(); }

bool WorldSim::handleEvent(Actor& a) {
    const std::optional<EventHandle> handle = a.alive() ? nearbyHandle(a.anim.pos) : std::nullopt;
    if (!handle) return false;
    WorldEvent& e = *std::find_if(worldEvents_.begin(), worldEvents_.end(), [&](const WorldEvent& other) { return other.id == handle->event; });
    const bool repeated = handle->kind == HandWork::Help || handle->kind == HandWork::Mend;
    if (repeated && e.handPause > 0) return true;
    switch (handle->kind) {
        case HandWork::Turn:
        case HandWork::Gather: e.turned[handle->item] = 1; break;
        case HandWork::Lift:
            if (carriesFor(e, a.id)) return true;
            e.carriers[handle->item] = a.id;
            break;
        case HandWork::Mend: e.integrity = std::min(e.maxIntegrity, e.integrity + HAND_MENDS); break;
        case HandWork::Help:
            if (e.work.empty()) e.count += HAND_WORK_SECONDS;
            else advanceWork(e, handle->item, HAND_WORK_SECONDS);
            break;
    }
    if (repeated) e.handPause = HAND_PAUSE;
    if (a.anim.action == Action::None) startAction(a, Action::Cast);
    ++e.handled;
    e.handledAt = handle->at;
    contribute(e, a.id, handle->kind == HandWork::Mend ? ContributionKind::Repair : ContributionKind::Interaction, repeated ? HELPING_HAND : DEED);
    return true;
}

}
