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
constexpr const char* OUTCOME_KEYS[] = {"none", "won", "lost", "abandoned"};
constexpr float MAX_POINTS = 1.0e6f;
constexpr const char* ALL_STRUCTURES = "*";

float hash01(uint32_t h) { return float(h >> 8) * (1.0f / 16777216.0f); }
float clamped(float v) { return std::clamp(v, 0.0f, 1.0f); }

bool standsWhole(const StructureStatus& s) { return !s.rebuilding && s.integrity >= 1.0f; }

template <typename Visit>
void eachStructure(const DistrictDef& def, const std::string& id, Visit visit) {
    if (id == ALL_STRUCTURES) {
        for (size_t i = 0; i < def.structures.size(); ++i) visit(int(i));
    } else if (const int index = def.structure(id); index >= 0) {
        visit(index);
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

void writeStatus(std::ostream& out, const DistrictDef& def, const DistrictStatus& s) {
    out << "{\"map\": " << quoted(mapInfo(def.map).key) << ", \"phase\": " << quoted(phaseKey(s.phase)) << ", \"cycle\": " << s.cycle
        << ", \"progress\": " << s.progress << ", \"duration\": " << s.duration << ", \"elapsed\": " << s.elapsed
        << ", \"outcome\": " << quoted(OUTCOME_KEYS[size_t(s.outcome)]) << ", \"flags\": {";
    bool first = true;
    for (const auto& [name, value] : s.flags) {
        out << (first ? "" : ", ") << quoted(name) << ": " << value;
        first = false;
    }
    out << "}, \"structures\": [";
    for (size_t i = 0; i < s.structures.size(); ++i) {
        const StructureStatus& b = s.structures[i];
        out << (i ? ", " : "") << "{\"id\": " << quoted(def.structures[i].id) << ", \"integrity\": " << b.integrity << ", \"repair\": " << b.repair
            << ", \"rebuilding\": " << (b.rebuilding ? "true" : "false") << ", \"restored\": " << (b.restored ? "true" : "false")
            << ", \"ruined\": " << (b.ruined ? "true" : "false") << "}";
    }
    out << "], \"encounter\": {\"active\": " << (s.encounter.active ? "true" : "false") << ", \"health\": " << s.encounter.health
        << ", \"pressure\": " << s.encounter.pressure << ", \"stage\": " << s.encounter.stage << ", \"parts\": [";
    for (size_t i = 0; i < s.encounter.parts.size(); ++i)
        out << (i ? ", " : "") << "[" << s.encounter.parts[i].health << ", " << s.encounter.parts[i].reform << "]";
    out << "]}, \"contributions\": [";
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
}

void DistrictWorld::startRebuilding(DistrictStatus& s) {
    for (StructureStatus& b : s.structures) {
        if (standsWhole(b)) continue;
        b.ruined = b.integrity <= 0;
        b.rebuilding = true;
        b.repair = std::max(b.repair, b.integrity);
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
    s.contributions.clear();
    s.outcome = EncounterOutcome::None;
    s.encounter = {};
    for (StructureStatus& b : s.structures) b.restored = false;
}

void DistrictWorld::begin(const DistrictDef& def, DistrictStatus& s, DistrictPhase phase) {
    if (s.encounter.active && phase != DistrictPhase::Encounter) s.encounter.active = false;
    if (phase == DistrictPhase::Reconstruction) startRebuilding(s);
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

void DistrictWorld::concludeEncounter(MapId map, EncounterOutcome outcome) {
    const DistrictDef* d = def(map);
    DistrictStatus& s = status_[size_t(map)];
    if (!d || s.phase != DistrictPhase::Encounter || !s.encounter.active) return;
    s.outcome = outcome;
    s.encounter.active = false;
    const float ruin = outcome == EncounterOutcome::Lost ? d->colossus.defeatDamage : outcome == EncounterOutcome::Abandoned ? d->colossus.abandonedDamage : 0.0f;
    for (size_t i = 0; ruin > 0 && i < d->structures.size(); ++i) strike(map, int(i), ruin * 0.01f * d->structures[i].integrity);
    begin(*d, s, DistrictPhase::Aftermath);
}

void DistrictWorld::step(const DistrictDef& def, DistrictStatus& s, float seconds) {
    s.elapsed += seconds;
    s.progress = clamped(s.progress + seconds / s.duration);
    if (s.phase == DistrictPhase::Normal && s.elapsed >= def.phase(s.phase).minutes.max * 60.0f) s.progress = 1;
    if (s.phase == DistrictPhase::Reconstruction) {
        bool open = false;
        for (size_t i = 0; i < s.structures.size(); ++i) {
            repair(def.map, int(i), seconds / s.duration);
            open |= s.structures[i].rebuilding;
        }
        if (!open) s.progress = 1;
    }
    if (s.progress < 1) return;
    switch (s.phase) {
        case DistrictPhase::Normal: begin(def, s, DistrictPhase::Escalation); break;
        case DistrictPhase::Escalation: begin(def, s, DistrictPhase::Encounter); break;
        case DistrictPhase::Encounter:
            concludeEncounter(def.map, s.contributions.empty() ? EncounterOutcome::Abandoned : EncounterOutcome::Lost);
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
    for (const auto& [id, share] : c.repair) eachStructure(*d, id, [&](int i) { repair(map, i, share); });
    for (const auto& [id, amount] : c.damage) eachStructure(*d, id, [&](int i) { strike(map, i, amount); });
    if (s.phase != DistrictPhase::Encounter) s.progress = clamped(s.progress + c.progress);
}

bool DistrictWorld::strike(MapId map, int structure, float damage) {
    const DistrictDef* d = def(map);
    DistrictStatus& s = status_[size_t(map)];
    if (!d || structure < 0 || structure >= int(s.structures.size()) || damage <= 0) return false;
    StructureStatus& b = s.structures[size_t(structure)];
    if (b.rebuilding || b.integrity <= 0) return false;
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
    if (!b.rebuilding) return false;
    const int stage = b.buildStage();
    b.repair = clamped(b.repair + share);
    if (b.repair >= 1.0f - 1e-4f) {
        b = {};
        b.restored = true;
        ++s.structureRevision;
        return true;
    }
    if (b.buildStage() == stage) return false;
    ++s.structureRevision;
    return true;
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
    const DistrictPhase phase = status(map).phase;
    const bool counts = phase == DistrictPhase::Escalation || phase == DistrictPhase::Encounter;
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
    const DistrictReward& reward = s.outcome == EncounterOutcome::Won ? d->victory : d->defeat;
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
    const std::string outcome = v.get("outcome") ? v.get("outcome")->asStr() : "";
    for (size_t k = 0; k < std::size(OUTCOME_KEYS); ++k)
        if (outcome == OUTCOME_KEYS[k]) s.outcome = EncounterOutcome(k);
    s.flags.clear();
    if (const JsonVal* flags = v.get("flags"))
        for (const auto& [name, value] : flags->obj) s.flags[name] = value.asInt();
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
        }
    s.encounter = {};
    s.encounter.parts.assign(def.colossus.parts.size(), {});
    if (const JsonVal* e = v.get("encounter")) {
        s.encounter.active = flagOf(*e, "active") && s.phase == DistrictPhase::Encounter;
        s.encounter.health = clamped(numberOf(*e, "health", 1));
        s.encounter.pressure = clamped(numberOf(*e, "pressure", 0));
        s.encounter.stage = std::clamp(int(numberOf(*e, "stage", 0)), 0, int(def.colossus.stages.size()) - 1);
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
