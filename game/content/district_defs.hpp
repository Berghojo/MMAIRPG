#pragma once
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/content/floor_kind.hpp"
#include "game/content/boss_route.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/content/maps.hpp"

namespace game {

enum class DistrictPhase : uint8_t { Normal, Escalation, Encounter, Aftermath, Reconstruction, Restored, Count };
constexpr int DISTRICT_PHASES = int(DistrictPhase::Count);

const char* phaseKey(DistrictPhase phase);
bool parseDistrictPhase(const std::string& key, DistrictPhase& out);
constexpr uint8_t phaseBit(DistrictPhase phase) { return uint8_t(1u << unsigned(phase)); }

enum class StructureState : uint8_t { Intact, Damaged, Heavy, Destroyed, Rebuilding, Restored, Count };
constexpr int STRUCTURE_STATES = int(StructureState::Count);

const char* structureStateKey(StructureState state);
const char* structureStateName(StructureState state);

constexpr const char* THIS_PLACE = "@";

struct Consequence {
    std::vector<std::pair<std::string, int>> flags;
    std::vector<std::pair<std::string, float>> repair, damage;
    std::vector<std::string> guard;
    float progress = 0, pressure = 0, raze = 0, stagger = 0;
    bool reform = false;
    std::string text;
    std::string trace;  // what an event leaves behind instead of what follows from its theme and task

    bool empty() const { return trace.empty() && flags.empty() && guard.empty() && repair.empty() && damage.empty() && progress == 0 && pressure == 0 && raze == 0 && stagger == 0 && !reform && text.empty(); }
};

struct DistrictNeed {
    std::string flag, structure;
    int min = 0, max = 1000000;
    uint8_t states = 0;
};

struct DistrictMood {
    mm::Vec3 fogTint{1, 1, 1}, light{1, 1, 1};
    float fogDensity = 1, haze = 1, lamps = 1, clouds = 1;
};

struct PhaseDressing {
    std::string model;
    std::vector<mm::Vec2> at;
    float yaw = 0, scale = 1, lift = 0, spin = 0, sway = 0;
};

struct DistrictPhaseDef {
    std::string title, announce, hint;
    ValueRange minutes{10, 10};
    ValueRange eventGap{35, 70};
    int events = 0;
    float hostility = 1;
    float townsfolk = 1;
    float gathering = 0;
    DistrictMood mood;
    std::vector<PhaseDressing> dressing;
};

struct SolidBox {
    mm::Vec2 at, half{1, 1};
    float height = 2;
};

struct StructurePiece {
    std::string model;
    mm::Vec2 at;
    float yaw = 0, scale = 1;
};

struct EventSite {
    mm::Vec2 at;
    std::vector<mm::Vec2> entries, objectives, path;
    /** The real things of the map this place belongs to: one per objective, then the goal of a haul; start and end of a trip. */
    std::vector<mm::Vec2> fixtures;
    std::string node;
};

struct StructureDef {
    std::string id, name, kind, model;
    FloorKind struck = FloorKind::Metal;
    EventSite yard;
    std::string building;
    mm::Vec2 half;
    float base = 0, roof = 0;
    std::vector<StructurePiece> rubble, scaffold;
    mm::Vec2 at;
    float yaw = 0;
    float integrity = 100;
    std::array<std::vector<SolidBox>, STRUCTURE_STATES> solid;
    float reach = 3;
    bool furnishing = false;

    bool house() const { return !building.empty(); }
    float distanceToHouse(mm::Vec2 from) const;
};

enum class PartRole : uint8_t { Shield, Mender, Weapon, Device };
enum class ColossalPattern : uint8_t { Slam, Rings, Zones, Beams, Rain, Summon, Raze, Stomp, Lanes, Wheel, Quake };
constexpr float COLOSSAL_DEATH_SECONDS = 12.0f;
constexpr float ROUND_GAP = 1.7f;
constexpr float SLAM_GAP = 0.85f;
enum class InfluenceOn : uint8_t { Health, Parts, Damage, Pressure, Summons, Destruction };

struct ColossalPartDef {
    std::string id, name, model, action;
    PartRole role = PartRole::Shield;
    float health = 0;
    float height = 2.4f;
    float reform = 60;
    float mend = 0;
    int shards = 0;
};

struct ColossalSummon {
    int enemy = -1;
    int count = 1;
};

struct ColossalAttackDef {
    std::string id, name;
    ColossalPattern pattern = ColossalPattern::Slam;
    SkillAnim anim = SkillAnim::HeavySwing;
    float windup = 2, cooldown = 12;
    float radius = 5, reach = 24, spacing = 4;
    int count = 1;
    float speed = 0, seconds = 0;
    float damage = 20, slow = 0, slowTime = 0, knockback = 0;
    int echoes = 0;
    int rounds = 1;
    float bend = 0, swing = 0, uneven = 0;
    float destruction = 0, wake = 0;
    int part = -1;
    std::vector<ColossalSummon> summons;
};

struct ColossalStageDef {
    float below = 1;
    std::string announce;
    std::vector<int> attacks;
    float tempo = 1;
    bool reform = false;
};

struct ColossalRitualDef {
    std::string name;
    float gap = 45, seconds = 9, pressure = 0.12f, mend = 0, stagger = 10, breakShare = 0.02f, destruction = 0;
};

struct InfluenceDef {
    std::string flag, text;
    InfluenceOn on = InfluenceOn::Health;
    float per = 0;
};

struct ColossalLegsDef {
    std::string model;
    float hip = 44, thigh = 21, shin = 21, ankle = 5;
    float foot = 6, lift = 11;
    float speed = 6.5f, step = 2.4f;
    bool glides = false;
    std::vector<mm::Vec2> mounts, stance;
};

enum class FigureMotion : uint8_t { Still, Sway, Swing, Strike, Raise, Spin, Dangle, Bob, Breathe };

struct FigurePiece {
    std::string id, model;
    int parent = -1;
    mm::Vec3 at, axis{0, 1, 0}, turn;
    float scale = 1;
    FigureMotion motion = FigureMotion::Still;
    float amount = 0, rate = 1, phase = 0;
};

/** Out to `metres` from its middle a titan fills everything higher than `above` over its footing. */
struct ColossalRing {
    float metres = 0, above = 0;
};

struct ColossalDef {
    std::string id, name, title, announce, victory, defeat, meter, shardName, shardModel;
    int enemy = -1;
    std::string vessel;
    std::vector<FigurePiece> figure;
    float scale = 8, girth = 10, height = 80;
    std::vector<ColossalRing> outline;  // what it sweeps away on its way, from the middle outwards
    float reachAt(float height) const;
    std::string finale, objective;
    BossRouteGraph route;
    ColossalLegsDef legs;
    float bombardGap = 0;
    int wake = -1;
    float wakeGap = 6;
    std::string riftModel;
    float arena = 34;
    float health = 6000, partyHealth = 0.55f;
    float guarded = 0.12f, exposed = 3.0f;
    float openSeconds = 14.0f, stationShare = 0.22f, trialShare = 0.17f;
    float pressurePerMinute = 0.03f, shardRelief = 0.02f, deviceRelief = 0.08f;
    int maxSummons = 12;
    std::vector<ColossalPartDef> parts;
    std::vector<ColossalAttackDef> attacks;
    std::vector<ColossalStageDef> stages;
    ColossalRitualDef ritual;
    std::vector<InfluenceDef> influences;
    float defeatDamage = 40, abandonedDamage = 70, blastRadius = 140;
};

struct DistrictReward {
    int xp = 0, coins = 0;
};

/** Fixed place where fallen heroes come back, falling from the sky. */
struct AirDrop {
    std::string id, name;
    mm::Vec2 at;
};

struct DistrictDef {
    MapId map = MapId::Innenstadt;
    mm::Vec2 heart;
    std::vector<AirDrop> airDrops;
    std::array<DistrictPhaseDef, DISTRICT_PHASES> phases;
    std::vector<StructureDef> structures;
    ColossalDef colossus;
    DistrictReward victory, defeat;

    const DistrictPhaseDef& phase(DistrictPhase p) const { return phases[size_t(p)]; }
    int structure(const std::string& id) const;
};

struct DistrictCatalog {
    std::vector<DistrictDef> districts;

    const DistrictDef* of(MapId map) const;
};

class JsonReader;
Consequence readConsequence(const JsonReader& r);
std::vector<mm::Vec2> readPoints(const JsonReader& r, const char* key);
EventSite readSite(const JsonReader& r);
std::vector<DistrictNeed> readNeeds(const JsonReader& r, const char* key);
uint8_t readPhases(const JsonReader& r, const char* key, uint8_t usual);

bool addDistrictDefinition(const std::string& json, const EnemyCatalog& enemies, DistrictCatalog& catalog, std::vector<std::string>& problems);
DistrictCatalog loadDistrictCatalog(const std::string& directory, const EnemyCatalog& enemies, std::vector<std::string>& problems);
const DistrictCatalog& districtCatalog();

}
