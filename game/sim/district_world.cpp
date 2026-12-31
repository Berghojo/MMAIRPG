#include "game/sim/district_world.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

#include "engine/core/rng.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float DAMAGED_BELOW = 0.67f, HEAVY_BELOW = 0.34f;
constexpr float SCAFFOLD_FROM = 0.25f, STRUCTURE_FROM = 0.6f;
constexpr float LONGEST_STEP = 5.0f;
constexpr float DAMAGED_SHARE = 0.8f, HEAVY_SHARE = 0.45f;
constexpr float INFLUENCE_MIN = 0.4f, INFLUENCE_MAX = 1.8f;
constexpr float BRONZE_POINTS = 10.0f, SILVER_POINTS = 60.0f, GOLD_POINTS = 160.0f;
constexpr float RANK_SHARE[] = {0.0f, 0.5f, 0.8f, 1.0f};
constexpr const char* RANK_NAMES[] = {"-", "Bronze", "Silber", "Gold"};
constexpr const char* OUTCOME_KEYS[] = {"none", "won", "lost", "abandoned", "repelled", "expired"};
constexpr float MAX_POINTS = 1.0e6f;
constexpr const char* ALL_STRUCTURES = "*";
constexpr float ROAMING_STEP = 6.0f, SET_PIECE_HEIGHT = 6.0f, ROOF_MARGIN = 3.5f;
constexpr float PREPARED_REPAIR = 0.35f;
constexpr size_t SITES_AT_ONCE = 10;
constexpr float FINISHED = 1.0f - 1e-4f;

float hash01(uint32_t h) { return float(h >> 8) * (1.0f / 16777216.0f); }
float clamped(float v) { return std::clamp(v, 0.0f, 1.0f); }

bool standsWhole(const StructureStatus& s) { return !s.rebuilding && s.integrity >= 1.0f; }

template <typename Visit>
void eachStructure(const DistrictDef& def, const std::string& id, Visit visit) {
    if (id == ALL_STRUCTURES) {
        for (size_t i = 0; i < def.structures.size(); ++i) visit(int(i));
    } else if (const int index = def.structure(id); index >= 0) {
        visit(index);
    } else if (const int node = def.colossus.route.node(id); node >= 0) {
        for (const int near : def.colossus.route.nodes[size_t(node)].structures) visit(near);
    }
}

std::string quoted(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        if (static_cast<unsigned char>(c) >= 0x20) out += c;
    }
    return out + "\"";
}

float numberOf(const JsonVal& v, const char* key, float fallback) {
    const JsonVal* found = v.get(key);
    const float value = found ? found->asFloat(fallback) : fallback;
    return std::isfinite(value) ? value : fallback;
}

bool flagOf(const JsonVal& v, const char* key) {
    const JsonVal* found = v.get(key);
    return found && found->asBool();
}

void writeContribution(std::ostream& out, const std::string& hero, const Contribution& c) {
    out << "{\"hero\": " << quoted(hero) << ", \"claimed\": " << (c.claimed ? "true" : "false") << ", \"points\": [";
    for (size_t k = 0; k < c.points.size(); ++k) out << (k ? ", " : "") << c.points[k];
    out << "]}";
}

void writeRoute(std::ostream& out, const BossRouteGraph& graph, const RouteProgress& route) {
    out << "{\"visited\": [";
    for (size_t i = 0; i < route.visited.size(); ++i) out << (i ? ", " : "") << quoted(graph.nodes[size_t(route.visited[i])].id);
    out << "], \"heading\": " << quoted(route.travelling() ? graph.nodes[size_t(graph.edges[size_t(route.edge)].to)].id : "") << ", \"along\": " << route.along << ", \"halt\": " << route.halt
        << ", \"forced\": " << (route.forced ? "true" : "false") << "}";
}

int edgeBetween(const BossRouteGraph& graph, int from, int to) {
    for (const int k : graph.leaving(from))
        if (graph.edges[size_t(k)].to == to) return k;
    return -1;
}

RouteProgress readRoute(const JsonVal& v, const BossRouteGraph& graph) {
    RouteProgress route;
    const JsonVal* visited = v.get("visited");
    if (visited && visited->arr.empty()) return route;
    BossNavigationController(graph, route).begin();
    for (size_t i = 1; visited && i < visited->arr.size(); ++i) {
        const int edge = edgeBetween(graph, route.node(), graph.node(visited->arr[i].asStr()));
        if (edge < 0 || route.passed(graph.edges[size_t(edge)].to)) return route;
        route.visited.push_back(graph.edges[size_t(edge)].to);
        route.travelled += graph.edges[size_t(edge)].length;
    }
    route.halt = std::clamp(numberOf(v, "halt", 0), 0.0f, 600.0f);
    route.forced = flagOf(v, "forced");
    const int heading = v.get("heading") ? graph.node(v.get("heading")->asStr()) : -1;
    if (heading < 0 || route.passed(heading)) return route;
    route.edge = edgeBetween(graph, route.node(), heading);
    if (route.travelling()) route.along = std::clamp(numberOf(v, "along", 0), 0.0f, graph.edges[size_t(route.edge)].length);
    return route;
}

void writeStatus(std::ostream& out, const DistrictDef& def, const DistrictStatus& s) {
    out << "{\"map\": " << quoted(mapInfo(def.map).key) << ", \"phase\": " << quoted(phaseKey(s.phase)) << ", \"cycle\": " << s.cycle
        << ", \"progress\": " << s.progress << ", \"duration\": " << s.duration << ", \"elapsed\": " << s.elapsed
        << ", \"readiness\": " << s.readiness << ", \"championRest\": " << s.championRest
        << ", \"outcome\": " << quoted(OUTCOME_KEYS[size_t(s.outcome)]) << ", \"flags\": {";
    bool first = true;
    for (const auto& [name, value] : s.flags) {
        out << (first ? "" : ", ") << quoted(name) << ": " << value;
        first = false;
    }
    out << "}, \"events\": {";
    first = true;
    for (const auto& [event, told] : s.tally) {
        out << (first ? "" : ", ") << quoted(event) << ": [";
        for (size_t k = 0; k < told.times.size(); ++k) out << (k ? ", " : "") << told.times[k];
        out << "]";
        first = false;
    }
    out << "}, \"structures\": [";
    for (size_t i = 0; i < s.structures.size(); ++i) {
        const StructureStatus& b = s.structures[i];
        out << (i ? ", " : "") << "{\"id\": " << quoted(def.structures[i].id) << ", \"integrity\": " << b.integrity << ", \"repair\": " << b.repair
            << ", \"rebuilding\": " << (b.rebuilding ? "true" : "false") << ", \"restored\": " << (b.restored ? "true" : "false")
            << ", \"ruined\": " << (b.ruined ? "true" : "false") << ", \"warded\": " << (b.warded ? "true" : "false") << "}";
    }
    out << "], \"encounter\": {\"active\": " << (s.encounter.active ? "true" : "false") << ", \"health\": " << s.encounter.health << ", \"trial\": " << (s.encounter.trial ? "true" : "false") << ", \"floor\": " << s.encounter.floor
        << ", \"joined\": " << (s.encounter.joined ? "true" : "false") << ", \"deserted\": " << s.encounter.deserted
        << ", \"pressure\": " << s.encounter.pressure << ", \"stage\": " << s.encounter.stage << ", \"parts\": [";
    for (size_t i = 0; i < s.encounter.parts.size(); ++i)
        out << (i ? ", " : "") << "[" << s.encounter.parts[i].health << ", " << s.encounter.parts[i].reform << "]";
    out << "], \"route\": ";
    writeRoute(out, def.colossus.route, s.encounter.route);
    out << "}, \"contributions\": [";
    first = true;
    for (const auto& [hero, c] : s.contributions) {
        out << (first ? "" : ", ");
        writeContribution(out, hero, c);
        first = false;
    }
    out << "]}";
}
}

StructureState StructureStatus::state() const {
    if (rebuilding) return StructureState::Rebuilding;
    if (integrity <= 0) return StructureState::Destroyed;
    if (integrity < HEAVY_BELOW) return StructureState::Heavy;
    if (integrity < DAMAGED_BELOW) return StructureState::Damaged;
    return restored ? StructureState::Restored : StructureState::Intact;
}

float StructureStatus::standingShare() const {
    switch (state()) {
        case StructureState::Damaged: return DAMAGED_SHARE;
        case StructureState::Heavy: return HEAVY_SHARE;
        case StructureState::Destroyed: return 0;
        case StructureState::Rebuilding: return clamped((repair - SCAFFOLD_FROM) / (1.0f - SCAFFOLD_FROM));
        default: return 1;
    }
}

int StructureStatus::buildStage() const { return repair < SCAFFOLD_FROM ? 0 : repair < STRUCTURE_FROM ? 1 : 2; }

float Contribution::total() const {
    float sum = 0;
    for (const float p : points) sum += p;
    return sum;
}

ContributionRank contributionRank(const Contribution& c) {
    const float total = c.total();
    return total >= GOLD_POINTS     ? ContributionRank::Gold
           : total >= SILVER_POINTS ? ContributionRank::Silver
           : total >= BRONZE_POINTS ? ContributionRank::Bronze
                                    : ContributionRank::None;
}

const char* contributionRankName(ContributionRank rank) { return RANK_NAMES[size_t(rank)]; }

int EventTally::total() const {
    int sum = 0;
    for (const int n : times) sum += n;
    return sum;
}

int DistrictStatus::flag(const std::string& name) const {
    const auto found = flags.find(name);
    return found == flags.end() ? 0 : found->second;
}

DistrictWorld::DistrictWorld(const DistrictCatalog& catalog, uint32_t seed) : catalog_(&catalog), seed_(seed) {
    for (const DistrictDef& def : catalog.districts) {
        DistrictStatus& s = status_[size_t(def.map)];
        s.structures.assign(def.structures.size(), {});
        s.encounter.parts.assign(def.colossus.parts.size(), {});
        begin(def, s, DistrictPhase::Normal);
        s.progress = 0.6f * hash01(hashU32(seed_ ^ (uint32_t(def.map) * 7919u)));
        s.elapsed = s.progress * s.duration;
    }
}

float DistrictWorld::rollMinutes(const DistrictDef& def, const DistrictStatus& s, DistrictPhase phase) const {
    const ValueRange& range = def.phase(phase).minutes;
    const uint32_t key = hashU32(seed_ + uint32_t(def.map) * 131u + uint32_t(s.cycle) * 7u + uint32_t(phase) * 65537u);
    return range.min + (range.max - range.min) * hash01(key);
}

void DistrictWorld::startEncounter(const DistrictDef& def, DistrictStatus& s) const {
    s.encounter = {};
    s.encounter.active = true;
    s.encounter.parts.assign(def.colossus.parts.size(), {});
    s.outcome = EncounterOutcome::None;
    BossNavigationController(def.colossus.route, s.encounter.route).begin();
    beginStation(def, s);
}

void DistrictWorld::beginStation(const DistrictDef& def, DistrictStatus& s) const {
    const bool lastStand = s.encounter.route.node() == def.colossus.route.goal;
    const bool everySecond = s.encounter.route.visited.size() % 2 == 0;
    s.encounter.trial = !lastStand && everySecond && s.encounter.health - def.colossus.trialShare >= LAST_STAND_SHARE;
    s.encounter.floor = lastStand ? 0.0f : std::max(LAST_STAND_SHARE, s.encounter.health - def.colossus.stationShare);
}

void DistrictWorld::skipTrial(MapId map) { encounter(map).trial = false; }

/** Only fallen houses need a building site; one that merely lost its top is patched up while the rubble is cleared. */
void DistrictWorld::startRebuilding(const DistrictDef& def, DistrictStatus& s) {
    for (size_t i = 0; i < s.structures.size(); ++i) {
        StructureStatus& b = s.structures[i];
        b.warded = false;
        if (standsWhole(b)) continue;
        b.ruined = b.integrity <= 0;
        if (def.structures[i].house() && !b.ruined) {
            b = {};
            b.restored = true;
            continue;
        }
        b.rebuilding = true;
        b.repair = std::max(b.repair, b.integrity);
    }
}

/** Nobody builds while a titan is about: what already had a scaffold counts as finished instead of standing half built for hours. */
void DistrictWorld::abandonSites(DistrictStatus& s) {
    for (StructureStatus& b : s.structures)
        if (b.rebuilding) b = {};
}

void DistrictWorld::rebuild(const DistrictDef& def, DistrictStatus& s, float houses) {
    std::vector<int> open;
    for (size_t i = 0; i < s.structures.size(); ++i)
        if (s.structures[i].rebuilding) open.push_back(int(i));
    const auto sooner = [&](int a, int b) {
        const bool begunA = s.structures[size_t(a)].repair >= SCAFFOLD_FROM, begunB = s.structures[size_t(b)].repair >= SCAFFOLD_FROM;
        if (begunA != begunB) return begunA;
        const float awayA = length(def.structures[size_t(a)].at - def.heart), awayB = length(def.structures[size_t(b)].at - def.heart);
        return awayA != awayB ? awayA < awayB : a < b;
    };
    while (houses > 1e-6f && !open.empty()) {
        const size_t sites = std::min(open.size(), SITES_AT_ONCE);
        std::partial_sort(open.begin(), open.begin() + std::ptrdiff_t(sites), open.end(), sooner);
        float share = houses / float(sites);
        for (size_t k = 0; k < sites; ++k) share = std::min(share, std::max(1e-4f, 1.0f - s.structures[size_t(open[k])].repair));
        for (size_t k = 0; k < sites; ++k) repair(def.map, open[k], share);
        houses -= share * float(sites);
        std::erase_if(open, [&](int i) { return !s.structures[size_t(i)].rebuilding; });
    }
}

void DistrictWorld::setBack(DistrictStatus& s, float share) {
    for (StructureStatus& b : s.structures) {
        if (!b.rebuilding) continue;
        const int stage = b.buildStage();
        b.repair = std::max(0.0f, b.repair - share);
        if (b.buildStage() != stage) ++s.structureRevision;
    }
}

void DistrictWorld::finishRebuilding(DistrictStatus& s) {
    for (StructureStatus& b : s.structures) {
        if (standsWhole(b)) continue;
        b = {};
        b.restored = true;
    }
}

void DistrictWorld::startNextCycle(DistrictStatus& s) {
    ++s.cycle;
    s.flags.clear();
    s.tally.clear();
    s.contributions.clear();
    s.outcome = EncounterOutcome::None;
    s.encounter = {};
    for (StructureStatus& b : s.structures) b.restored = b.warded = false;
}

void DistrictWorld::begin(const DistrictDef& def, DistrictStatus& s, DistrictPhase phase) {
    if (s.encounter.active && phase != DistrictPhase::Encounter) s.encounter.active = false;
    if (phase != DistrictPhase::Reconstruction && phase != DistrictPhase::Restored) abandonSites(s);
    if (phase == DistrictPhase::Reconstruction) startRebuilding(def, s);
    if (phase == DistrictPhase::Restored) finishRebuilding(s);
    if (phase == DistrictPhase::Normal && s.phase == DistrictPhase::Restored) startNextCycle(s);
    if (phase == DistrictPhase::Encounter) startEncounter(def, s);
    s.phase = phase;
    s.progress = 0;
    s.elapsed = 0;
    s.duration = rollMinutes(def, s, phase) * 60.0f;
    ++s.structureRevision;
}

void DistrictWorld::enterPhase(MapId map, DistrictPhase phase) {
    if (const DistrictDef* d = def(map)) begin(*d, status_[size_t(map)], phase);
}

void DistrictWorld::skipPhase(MapId map) {
    enterPhase(map, DistrictPhase((int(status(map).phase) + 1) % DISTRICT_PHASES));
}

void DistrictWorld::concludeEncounter(MapId map, EncounterOutcome outcome) {
    const DistrictDef* d = def(map);
    DistrictStatus& s = status_[size_t(map)];
    if (!d || s.phase != DistrictPhase::Encounter || !s.encounter.active) return;
    s.outcome = outcome;
    s.encounter.active = false;
    const float ruin = titanFell(outcome) ? 0.0f : outcome == EncounterOutcome::Abandoned ? d->colossus.abandonedDamage : d->colossus.defeatDamage;
    const Vec2 centre = BossNavigationController(d->colossus.route, s.encounter.route).position();
    for (size_t i = 0; ruin > 0 && i < d->structures.size(); ++i)
        if (length(d->structures[i].at - centre) < d->colossus.blastRadius) strike(map, int(i), ruin * 0.01f * d->structures[i].integrity);
    begin(*d, s, DistrictPhase::Aftermath);
}

bool DistrictWorld::atDestination(MapId map) const {
    const DistrictDef* d = def(map);
    RouteProgress route = status(map).encounter.route;
    return d && BossNavigationController(d->colossus.route, route).atGoal();
}

DynamicRouteEvaluator DistrictWorld::evaluator(MapId map) const {
    return {def(map)->colossus.route, {[this, map](const std::vector<DistrictNeed>& needs) { return allows(map, needs); }, [this, map](const std::string& flag) { return status(map).flag(flag); }}};
}

RouteChoice DistrictWorld::decideRoute(MapId map) const {
    const DistrictStatus& s = status(map);
    uint32_t key = hashU32(seed_ + uint32_t(map) * 977u + uint32_t(s.cycle) * 31u);
    for (const int node : s.encounter.route.visited) key = hashU32(key + uint32_t(node) * 2654435761u);
    return evaluator(map).choose(s.encounter.route, hash01(key));
}

void DistrictWorld::depart(MapId map, RouteChoice choice) {
    if (const DistrictDef* d = def(map); d && choice.edge >= 0) BossNavigationController(d->colossus.route, encounter(map).route).depart(choice);
}

void DistrictWorld::arrive(MapId map) {
    const DistrictDef* d = def(map);
    if (!d) return;
    BossNavigationController controller(d->colossus.route, encounter(map).route);
    float held = 0;
    for (const FlagWeight& delay : d->colossus.route.nodes[size_t(controller.heading())].delays) held += delay.per * float(status(map).flag(delay.flag));
    controller.arrive(held);
    beginStation(*d, status_[size_t(map)]);
}

bool touches(const ColossalDef& titan, const StructureDef& s, Vec2 at, std::optional<float> footing) {
    if (!s.house()) return length(s.at - at) < titan.reachAt(SET_PIECE_HEIGHT);
    return s.distanceToHouse(at) < titan.reachAt(s.roof - ROOF_MARGIN - footing.value_or(s.base));
}

int DistrictWorld::trample(MapId map, Vec2 at, std::optional<float> footing) {
    const DistrictDef* d = def(map);
    int fallen = 0;
    for (size_t i = 0; d && i < d->structures.size(); ++i)
        if (const StructureDef& s = d->structures[i]; status(map).structures[i].integrity > 0 && touches(d->colossus, s, at, footing)) fallen += strike(map, int(i), s.integrity) ? 1 : 0;
    return fallen;
}

void DistrictWorld::roam(const DistrictDef& def, DistrictStatus& s, float seconds) {
    const ColossalDef& c = def.colossus;
    RouteProgress& route = s.encounter.route;
    const BossNavigationController controller(c.route, route);
    if (controller.atGoal()) {
        s.encounter.pressure = clamped(s.encounter.pressure + c.pressurePerMinute * influence(def.map, InfluenceOn::Pressure) * seconds / 60.0f);
        if (s.encounter.pressure >= 1) concludeEncounter(def.map, s.contributions.empty() ? EncounterOutcome::Abandoned : EncounterOutcome::Lost);
        return;
    }
    if (!route.travelling()) {
        route.halt -= seconds;
        if (route.halt <= 0) depart(def.map, decideRoute(def.map));
        return;
    }
    const BossRouteEdge& edge = c.route.edges[size_t(route.edge)];
    for (float left = seconds * edge.length / edge.seconds; left > 0 && route.along < edge.length; left -= ROAMING_STEP) {
        route.along = std::min(edge.length, route.along + std::min(left, ROAMING_STEP));
        trample(def.map, controller.position());
    }
    if (route.along >= edge.length) arrive(def.map);
}

void DistrictWorld::step(const DistrictDef& def, DistrictStatus& s, float seconds) {
    s.elapsed += seconds;
    s.progress = clamped(s.progress + seconds / s.duration);
    if (s.phase != DistrictPhase::Encounter && s.elapsed >= def.phase(s.phase).minutes.max * 60.0f) s.progress = 1;
    if (s.phase == DistrictPhase::Reconstruction) {
        const auto touched = std::count_if(s.structures.begin(), s.structures.end(), [](const StructureStatus& b) { return b.rebuilding || b.restored; });
        rebuild(def, s, float(touched) * seconds / s.duration);
        if (std::none_of(s.structures.begin(), s.structures.end(), [](const StructureStatus& b) { return b.rebuilding; })) s.progress = 1;
    }
    const DistrictPhase before = s.phase;
    if (s.phase == DistrictPhase::Encounter && s.encounter.active && attended_[size_t(def.map)] <= 0) roam(def, s, seconds);
    if (s.progress < 1 || s.phase != before) return;
    switch (s.phase) {
        case DistrictPhase::Normal: begin(def, s, DistrictPhase::Escalation); break;
        case DistrictPhase::Escalation: begin(def, s, DistrictPhase::Encounter); break;
        case DistrictPhase::Encounter:
            concludeEncounter(def.map, s.contributions.empty() ? EncounterOutcome::Abandoned : EncounterOutcome::Expired);
            break;
        case DistrictPhase::Aftermath: begin(def, s, DistrictPhase::Reconstruction); break;
        case DistrictPhase::Reconstruction: begin(def, s, DistrictPhase::Restored); break;
        case DistrictPhase::Restored: begin(def, s, DistrictPhase::Normal); break;
        case DistrictPhase::Count: break;
    }
}

void DistrictWorld::advance(float seconds) {
    if (!(seconds > 0)) return;
    for (const DistrictDef& def : catalog_->districts) {
        DistrictStatus& s = status_[size_t(def.map)];
        for (float left = seconds * tempo; left > 0;) {
            const float slice = std::min({left, std::max(LONGEST_STEP, seconds * tempo * 0.001f), std::max(0.01f, s.remaining())});
            step(def, s, slice);
            left -= slice;
        }
        s.championRest = std::max(0.0f, s.championRest - seconds);
        attended_[size_t(def.map)] = std::max(0.0f, attended_[size_t(def.map)] - seconds);
        if (s.encounter.active && s.encounter.joined && (s.encounter.deserted += seconds) >= DESERTION_SECONDS) concludeEncounter(def.map, EncounterOutcome::Lost);
    }
}

bool DistrictWorld::allows(MapId map, const DistrictNeed& need) const {
    const DistrictStatus& s = status(map);
    if (!need.flag.empty()) {
        const int value = s.flag(need.flag);
        return value >= need.min && value <= need.max;
    }
    const DistrictDef* d = def(map);
    const int index = d ? d->structure(need.structure) : -1;
    return index >= 0 && (need.states & (1u << unsigned(s.structures[size_t(index)].state()))) != 0;
}

bool DistrictWorld::allows(MapId map, const std::vector<DistrictNeed>& needs) const {
    return std::all_of(needs.begin(), needs.end(), [&](const DistrictNeed& n) { return allows(map, n); });
}

void DistrictWorld::apply(MapId map, const Consequence& c) {
    const DistrictDef* d = def(map);
    if (!d) return;
    DistrictStatus& s = status_[size_t(map)];
    for (const auto& [name, delta] : c.flags) s.flags[name] += delta;
    for (const std::string& id : c.guard)
        eachStructure(*d, id, [&](int i) {
            StructureStatus& b = s.structures[size_t(i)];
            if (b.integrity > 0 && !b.rebuilding) b.warded = true;
        });
    for (const auto& [id, share] : c.repair) {
        if (id == ALL_STRUCTURES && s.phase == DistrictPhase::Reconstruction)
            rebuild(*d, s, share * float(std::count_if(s.structures.begin(), s.structures.end(), [](const StructureStatus& b) { return b.rebuilding; })));
        else
            eachStructure(*d, id, [&, part = share](int i) { repair(map, i, part); });
    }
    for (const auto& [id, amount] : c.damage) eachStructure(*d, id, [&](int i) { strike(map, i, amount); });
    if (s.phase != DistrictPhase::Encounter) s.progress = clamped(s.progress + c.progress);
    if (s.phase == DistrictPhase::Reconstruction && c.progress < 0) setBack(s, -c.progress);
    if (s.encounter.active) s.encounter.pressure = clamped(s.encounter.pressure + c.pressure);
}

bool DistrictWorld::strike(MapId map, int structure, float damage) {
    const DistrictDef* d = def(map);
    DistrictStatus& s = status_[size_t(map)];
    if (!d || structure < 0 || structure >= int(s.structures.size()) || damage <= 0) return false;
    StructureStatus& b = s.structures[size_t(structure)];
    if (b.rebuilding || b.warded || b.integrity <= 0) return false;
    const StructureState before = b.state();
    b.integrity = clamped(b.integrity - damage / d->structures[size_t(structure)].integrity);
    if (b.integrity < 1e-3f) b.integrity = 0;
    if (b.state() == before) return false;
    ++s.structureRevision;
    return true;
}

bool DistrictWorld::repair(MapId map, int structure, float share) {
    DistrictStatus& s = status_[size_t(map)];
    if (structure < 0 || structure >= int(s.structures.size()) || share <= 0) return false;
    StructureStatus& b = s.structures[size_t(structure)];
    if (!b.rebuilding) {
        if (b.integrity >= 1) return false;
        b.repair = std::max(b.repair, std::min(PREPARED_REPAIR, b.repair + share));
        return true;
    }
    const int stage = b.buildStage();
    b.repair = clamped(b.repair + share);
    if (b.repair >= FINISHED) {
        b = {};
        b.restored = true;
        ++s.structureRevision;
        return true;
    }
    if (b.buildStage() == stage) return false;
    ++s.structureRevision;
    return true;
}

void DistrictWorld::restore(MapId map, int structure) {
    DistrictStatus& s = status_[size_t(map)];
    if (structure < 0 || structure >= int(s.structures.size())) return;
    s.structures[size_t(structure)] = {};
    ++s.structureRevision;
}

void DistrictWorld::changeReadiness(MapId map, int by) {
    int& readiness = status_[size_t(map)].readiness;
    readiness = std::clamp(readiness + by, LOWEST_READINESS, HIGHEST_READINESS);
}

float DistrictWorld::influence(MapId map, InfluenceOn on) const {
    const DistrictDef* d = def(map);
    if (!d) return 1;
    float factor = 1;
    for (const InfluenceDef& i : d->colossus.influences)
        if (i.on == on) factor += i.per * float(std::max(0, status(map).flag(i.flag)));
    return std::clamp(factor, INFLUENCE_MIN, INFLUENCE_MAX);
}

void DistrictWorld::credit(MapId map, const std::string& hero, ContributionKind kind, float points) {
    const DistrictStatus& s = status(map);
    const bool counts = s.phase == DistrictPhase::Escalation || s.phase == DistrictPhase::Encounter;
    if (!def(map) || !counts || hero.empty() || !(points > 0)) return;
    float& sum = status_[size_t(map)].contributions[hero].points[size_t(kind)];
    sum = std::min(MAX_POINTS, sum + points);
}

std::optional<RewardSummary> DistrictWorld::claim(MapId map, const std::string& hero) {
    const DistrictDef* d = def(map);
    DistrictStatus& s = status_[size_t(map)];
    const auto entry = s.contributions.find(hero);
    if (!d || s.outcome == EncounterOutcome::None || entry == s.contributions.end() || entry->second.claimed) return std::nullopt;
    RewardSummary summary;
    summary.outcome = s.outcome;
    summary.contribution = entry->second;
    summary.rank = contributionRank(entry->second);
    if (summary.rank == ContributionRank::None) return std::nullopt;
    const DistrictReward& reward = titanFell(s.outcome) ? d->victory : d->defeat;
    summary.xp = int(std::lround(float(reward.xp) * RANK_SHARE[size_t(summary.rank)]));
    summary.coins = int(std::lround(float(reward.coins) * RANK_SHARE[size_t(summary.rank)]));
    entry->second.claimed = true;
    return summary;
}

std::string DistrictWorld::write() const {
    std::ostringstream out;
    out << "[";
    for (size_t i = 0; i < catalog_->districts.size(); ++i) {
        out << (i ? ",\n    " : "\n    ");
        writeStatus(out, catalog_->districts[i], status(catalog_->districts[i].map));
    }
    out << "\n  ]";
    return out.str();
}

bool DistrictWorld::readStatus(const JsonVal& v, const DistrictDef& def, DistrictStatus& out) const {
    DistrictStatus s = out;
    if (!parseDistrictPhase(v.get("phase") ? v.get("phase")->asStr() : "", s.phase)) return false;
    s.cycle = std::max(1, int(numberOf(v, "cycle", 1)));
    s.progress = clamped(numberOf(v, "progress", 0));
    s.duration = std::clamp(numberOf(v, "duration", 60), 1.0f, def.phase(s.phase).minutes.max * 60.0f);
    s.elapsed = std::max(0.0f, numberOf(v, "elapsed", 0));
    s.readiness = std::clamp(int(numberOf(v, "readiness", USUAL_READINESS)), LOWEST_READINESS, HIGHEST_READINESS);
    s.championRest = std::clamp(numberOf(v, "championRest", 0), 0.0f, CHAMPION_REST_SECONDS);
    const std::string outcome = v.get("outcome") ? v.get("outcome")->asStr() : "";
    for (size_t k = 0; k < std::size(OUTCOME_KEYS); ++k)
        if (outcome == OUTCOME_KEYS[k]) s.outcome = EncounterOutcome(k);
    s.flags.clear();
    if (const JsonVal* flags = v.get("flags"))
        for (const auto& [name, value] : flags->obj) s.flags[name] = value.asInt();
    s.tally.clear();
    if (const JsonVal* events = v.get("events"))
        for (const auto& [event, counts] : events->obj)
            for (size_t k = 0; k < size_t(EventOutcome::Count) && k < counts.arr.size(); ++k) s.tally[event].times[k] = std::clamp(counts.arr[k].asInt(), 0, 1000);
    s.structures.assign(def.structures.size(), {});
    if (const JsonVal* list = v.get("structures"))
        for (const JsonVal& b : list->arr) {
            const int index = b.get("id") ? def.structure(b.get("id")->asStr()) : -1;
            if (index < 0) continue;
            StructureStatus& stored = s.structures[size_t(index)];
            stored.integrity = clamped(numberOf(b, "integrity", 1));
            stored.repair = clamped(numberOf(b, "repair", 0));
            stored.rebuilding = flagOf(b, "rebuilding") && s.phase == DistrictPhase::Reconstruction;
            stored.restored = flagOf(b, "restored");
            stored.ruined = flagOf(b, "ruined");
            stored.warded = flagOf(b, "warded");
            if (flagOf(b, "rebuilding") && !stored.rebuilding) stored = {};
        }
    s.encounter = {};
    s.encounter.parts.assign(def.colossus.parts.size(), {});
    BossNavigationController(def.colossus.route, s.encounter.route).begin();
    if (const JsonVal* e = v.get("encounter")) {
        s.encounter.active = flagOf(*e, "active") && s.phase == DistrictPhase::Encounter;
        s.encounter.joined = flagOf(*e, "joined");
        s.encounter.deserted = std::clamp(numberOf(*e, "deserted", 0), 0.0f, DESERTION_SECONDS);
        s.encounter.health = clamped(numberOf(*e, "health", 1));
        s.encounter.floor = clamped(numberOf(*e, "floor", 0));
        s.encounter.trial = flagOf(*e, "trial");
        s.encounter.pressure = clamped(numberOf(*e, "pressure", 0));
        s.encounter.stage = std::clamp(int(numberOf(*e, "stage", 0)), 0, int(def.colossus.stages.size()) - 1);
        if (const JsonVal* route = e->get("route")) s.encounter.route = readRoute(*route, def.colossus.route);
        const JsonVal* parts = e->get("parts");
        for (size_t i = 0; parts && i < parts->arr.size() && i < s.encounter.parts.size(); ++i)
            if (const JsonVal &p = parts->arr[i]; p.at(0) && p.at(1)) s.encounter.parts[i] = {clamped(p.at(0)->asFloat()), std::clamp(p.at(1)->asFloat(), 0.0f, 600.0f)};
    }
    if (s.phase == DistrictPhase::Encounter && !s.encounter.active) startEncounter(def, s);
    s.contributions.clear();
    if (const JsonVal* list = v.get("contributions"))
        for (const JsonVal& c : list->arr) {
            const std::string hero = c.get("hero") ? c.get("hero")->asStr() : "";
            const JsonVal* points = c.get("points");
            if (hero.empty() || !points) continue;
            Contribution& stored = s.contributions[hero];
            stored.claimed = flagOf(c, "claimed");
            for (size_t k = 0; k < stored.points.size() && k < points->arr.size(); ++k) stored.points[k] = std::clamp(points->arr[k].asFloat(), 0.0f, MAX_POINTS);
        }
    s.structureRevision = out.structureRevision + 1;
    out = std::move(s);
    return true;
}

bool DistrictWorld::read(const JsonVal& root, std::vector<std::string>& problems) {
    if (root.kind != JsonVal::Arr) {
        problems.push_back("Weltzustand ist keine Liste");
        return false;
    }
    bool clean = true;
    for (const JsonVal& v : root.arr) {
        MapId map;
        const std::string key = v.get("map") ? v.get("map")->asStr() : "";
        const DistrictDef* d = parseMapId(key, map) ? def(map) : nullptr;
        if (d && readStatus(v, *d, status_[size_t(map)])) continue;
        problems.push_back("Weltzustand: Bezirk '" + key + "' ist nicht lesbar");
        clean = false;
    }
    return clean;
}

}
