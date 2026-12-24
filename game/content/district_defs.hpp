#pragma once
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/vecmath.hpp"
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

struct Consequence {
    std::vector<std::pair<std::string, int>> flags;
    std::vector<std::pair<std::string, float>> repair, damage;
    float progress = 0;
    std::string text;

    bool empty() const { return flags.empty() && repair.empty() && damage.empty() && progress == 0 && text.empty(); }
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

struct StructureDef {
    std::string id, name, model;
    std::string building;
    mm::Vec2 half;
    float base = 0, roof = 0;
    std::vector<StructurePiece> rubble, scaffold;
    mm::Vec2 at;
    float yaw = 0;
    float integrity = 100;
    std::array<std::vector<SolidBox>, STRUCTURE_STATES> solid;
    float reach = 3;

    bool house() const { return !building.empty(); }
};

enum class PartRole : uint8_t { Shield, Mender, Weapon, Device };
enum class ColossalPattern : uint8_t { Slam, Rings, Zones, Beams, Rain, Summon, Raze };
enum class InfluenceOn : uint8_t { Health, Parts, Damage, Pressure, Summons, Destruction };

struct ColossalPartDef {
    std::string id, name, model, action;
    PartRole role = PartRole::Shield;
    mm::Vec2 at;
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
    float destruction = 0;
    int part = -1;
    std::vector<ColossalSummon> summons;
};

struct ColossalStageDef {
    float below = 1;
    std::string announce;
    std::vector<int> attacks;
    float tempo = 1;
    int anchor = 0;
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

struct ColossalDef {
    std::string id, name, title, announce, victory, defeat, meter, shardName, shardModel;
    int enemy = -1;
    std::string model;
    float scale = 8, sink = 0, girth = 2.6f;
    float yaw = 0;
    std::vector<mm::Vec2> anchors;
    float arena = 34;
    float health = 6000, partyHealth = 0.55f;
    float guarded = 0.12f, exposed = 1.4f;
    float pressurePerMinute = 0.03f, shardRelief = 0.02f, deviceRelief = 0.08f;
    int maxSummons = 12;
    std::vector<ColossalPartDef> parts;
    std::vector<ColossalAttackDef> attacks;
    std::vector<ColossalStageDef> stages;
    ColossalRitualDef ritual;
    std::vector<InfluenceDef> influences;
    float defeatDamage = 40, abandonedDamage = 70;
};

struct DistrictReward {
    int xp = 0, coins = 0;
};

struct DistrictDef {
    MapId map = MapId::Innenstadt;
    mm::Vec2 heart;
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
std::vector<DistrictNeed> readNeeds(const JsonReader& r, const char* key);
uint8_t readPhases(const JsonReader& r, const char* key, uint8_t usual);

bool addDistrictDefinition(const std::string& json, const EnemyCatalog& enemies, DistrictCatalog& catalog, std::vector<std::string>& problems);
DistrictCatalog loadDistrictCatalog(const std::string& directory, const EnemyCatalog& enemies, std::vector<std::string>& problems);
const DistrictCatalog& districtCatalog();

}
