#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/json.hpp"
#include "game/content/district_defs.hpp"
#include "game/sim/ally_roster.hpp"
#include "game/sim/boss_navigation.hpp"

namespace game {

enum class EncounterOutcome : uint8_t { None, Won, Lost, Abandoned, Repelled, Expired };
constexpr bool titanFell(EncounterOutcome o) { return o == EncounterOutcome::Won || o == EncounterOutcome::Repelled; }

struct StructureStatus {
    float integrity = 1;
    float repair = 0;
    bool rebuilding = false;
    bool restored = false;
    bool ruined = false;
    bool warded = false;

    StructureState state() const;
    int buildStage() const;
    float standingShare() const;
};

struct PartStatus {
    float health = 1;
    float reform = 0;
};

/** A fight that heroes have joined is lost once none of them has been near the titan for this long. */
constexpr float DESERTION_SECONDS = 90.0f;
constexpr float LAST_STAND_SHARE = 0.2f;  // health a titan always brings to its goal

struct EncounterStatus {
    bool active = false;
    bool joined = false;  // a hero has struck the titan
    float deserted = 0;   // seconds since a living hero was last near
    float health = 1, pressure = 0;
    float floor = 0;      // the titan leaves its station rather than fall below this health
    bool trial = false;   // at this station an event wounds it, not weapons
    int stage = 0;
    std::vector<PartStatus> parts;
    RouteProgress route;

    bool forsaken() const { return active && joined && deserted > 1.0f; }
};

enum class ContributionKind : uint8_t { Damage, Objective, Repair, Presence, Support, Escort, Interaction, Count };
constexpr int CONTRIBUTION_KINDS = int(ContributionKind::Count);

struct Contribution {
    std::array<float, CONTRIBUTION_KINDS> points{};
    bool claimed = false;
    float total() const;
};

enum class ContributionRank : uint8_t { None, Bronze, Silver, Gold };
ContributionRank contributionRank(const Contribution& c);
const char* contributionRankName(ContributionRank rank);

struct RewardSummary {
    EncounterOutcome outcome = EncounterOutcome::None;
    ContributionRank rank = ContributionRank::None;
    Contribution contribution;
    int xp = 0, coins = 0;
};

struct EventTally {
    std::array<int, size_t(EventOutcome::Count)> times{};
    int total() const;
};

struct DistrictStatus {
    DistrictPhase phase = DistrictPhase::Normal;
    float progress = 0;
    float duration = 1;
    float elapsed = 0;
    int cycle = 1;
    std::map<std::string, int> flags;
    std::map<std::string, EventTally> tally;
    std::vector<StructureStatus> structures;
    EncounterStatus encounter;
    EncounterOutcome outcome = EncounterOutcome::None;
    std::map<std::string, Contribution> contributions;
    int structureRevision = 0;
    int readiness = USUAL_READINESS;
    float championRest = 0;

    float remaining() const { return duration * (1.0f - progress); }
    int flag(const std::string& name) const;
};

/** Whether a titan standing at `at` knocks this building down. */
bool touches(const ColossalDef& titan, const StructureDef& s, mm::Vec2 at, std::optional<float> footing);

class DistrictWorld {
public:
    DistrictWorld(const DistrictCatalog& catalog, uint32_t seed);

    void advance(float seconds);
    float tempo = 1;

    const DistrictCatalog& catalog() const { return *catalog_; }
    const DistrictDef* def(MapId map) const { return catalog_->of(map); }
    const DistrictStatus& status(MapId map) const { return status_[size_t(map)]; }

    bool allows(MapId map, const DistrictNeed& need) const;
    bool allows(MapId map, const std::vector<DistrictNeed>& needs) const;
    void apply(MapId map, const Consequence& c);
    void remember(MapId map, const std::string& event, EventOutcome outcome) { ++status_[size_t(map)].tally[event].times[size_t(outcome)]; }
    void enterPhase(MapId map, DistrictPhase phase);
    void skipPhase(MapId map);

    bool strike(MapId map, int structure, float damage);
    bool repair(MapId map, int structure, float share);
    void restore(MapId map, int structure);

    float influence(MapId map, InfluenceOn on) const;
    EncounterStatus& encounter(MapId map) { return status_[size_t(map)].encounter; }
    const EncounterStatus& encounter(MapId map) const { return status_[size_t(map)].encounter; }
    void concludeEncounter(MapId map, EncounterOutcome outcome);
    void changeReadiness(MapId map, int by);
    void restChampion(MapId map) { status_[size_t(map)].championRest = CHAMPION_REST_SECONDS; }
    bool atDestination(MapId map) const;
    EncounterOutcome victoryHere(MapId map) const { return atDestination(map) ? EncounterOutcome::Won : EncounterOutcome::Repelled; }

    DynamicRouteEvaluator evaluator(MapId map) const;
    RouteChoice decideRoute(MapId map) const;
    void depart(MapId map, RouteChoice choice);
    void skipTrial(MapId map);
    void arrive(MapId map);
    void attend(MapId map) { attended_[size_t(map)] = ATTENDANCE_SECONDS; }
    void beginStation(const DistrictDef& def, DistrictStatus& s) const;
    /** Everything the titan touches at `at` falls; without its `footing` each house is taken to stand level with it. */
    int trample(MapId map, mm::Vec2 at, std::optional<float> footing = std::nullopt);

    void credit(MapId map, const std::string& hero, ContributionKind kind, float points);
    std::optional<RewardSummary> claim(MapId map, const std::string& hero);

    std::string write() const;
    bool read(const mm::JsonVal& root, std::vector<std::string>& problems);
    void follow(MapId map, const DistrictStatus& status) { status_[size_t(map)] = status; }

private:
    static constexpr float ATTENDANCE_SECONDS = 3.0f;
    void roam(const DistrictDef& def, DistrictStatus& s, float seconds);
    float rollMinutes(const DistrictDef& def, const DistrictStatus& s, DistrictPhase phase) const;
    void step(const DistrictDef& def, DistrictStatus& s, float seconds);
    void begin(const DistrictDef& def, DistrictStatus& s, DistrictPhase phase);
    void startEncounter(const DistrictDef& def, DistrictStatus& s) const;
    static void startRebuilding(const DistrictDef& def, DistrictStatus& s);
    /** Hands `houses` worth of work to the crews; they finish the sites nearest to the heart first and never start more than a few. */
    void rebuild(const DistrictDef& def, DistrictStatus& s, float houses);
    static void abandonSites(DistrictStatus& s);
    static void finishRebuilding(DistrictStatus& s);
    static void setBack(DistrictStatus& s, float share);
    static void startNextCycle(DistrictStatus& s);
    bool readStatus(const mm::JsonVal& v, const DistrictDef& def, DistrictStatus& out) const;

    const DistrictCatalog* catalog_;
    uint32_t seed_;
    std::array<DistrictStatus, size_t(MAP_COUNT)> status_;
    std::array<float, size_t(MAP_COUNT)> attended_{};
};

}
