#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/render/vegetation.hpp"
#include "engine/terrain/heightfield.hpp"
#include "game/content/city.hpp"
#include "game/content/water_map.hpp"
#include "game/sim/dungeon.hpp"

namespace game {

enum class MapId : uint8_t { Innenstadt, Industriebezirk, Hafenviertel, DieTiefe, Wissenschaftsbezirk, Aussenbezirk, Atoxic, Count };
constexpr int MAP_COUNT = int(MapId::Count);

enum class MapKind : uint8_t { District, Nature };
enum class MapAmbience : uint8_t { Wind, Streets };

struct MapMood {
    mm::Vec3 fogTint{1, 1, 1};
    float fogDensity = 1;
    float lampLevel = 1;
};

struct MapInfo {
    MapId id;
    const char* key;
    const char* name;
    const char* motto;
    const char* city;
    MapKind kind;
    MapAmbience ambience;
    uint32_t salt;
    float townsfolk;
    int hostileGroups;
    MapMood mood;
};
const MapInfo& mapInfo(MapId id);
bool parseMapId(const std::string& s, MapId& out);

enum class TransitMode : uint8_t { Train, Elevator };

int mapLevel(MapId id);
TransitMode transitBetween(MapId a, MapId b);
const char* transitVehicleName(TransitMode mode);

constexpr float TRAIN_SETBACK = 2.6f;

struct ElevatorSite {
    enum class Kind : uint8_t { MapLift, Undercity };
    Kind kind = Kind::MapLift;
    TransitMode mode = TransitMode::Elevator;
    mm::Vec2 pos;
    float yaw = 0;
    mm::Vec2 arrival;
    float floorY = NO_HEIGHT;
    MapId to = MapId::Count;
    int toElevator = -1;
    std::string label;

    mm::Vec2 facing() const { return {std::sin(yaw), std::cos(yaw)}; }
    mm::Vec2 trackAxis() const { return {std::cos(yaw), -std::sin(yaw)}; }
    mm::Vec2 vehicleCentre() const { return mode == TransitMode::Train ? pos - facing() * TRAIN_SETBACK : pos; }
};

struct MapLink {
    MapId a;
    int siteA;
    MapId b;
    int siteB;
    TransitMode mode() const { return transitBetween(a, b); }
};
const std::vector<MapLink>& mapLinks();

constexpr const char* UNDERCITY_DESTINATION = "ATOXIC - DER REAKTOR (RAID)";
constexpr float ELEVATOR_REACH = 5.0f, ELEVATOR_RADIUS = 2.6f;

struct MapPlan {
    MapId id = MapId::Innenstadt;
    uint32_t seed = 0;
    mm::Heightfield hf;
    CityPlan city;
    WaterMap water;
    Rect bounds;
    std::vector<ElevatorSite> elevators;
    mm::Vec2 spawn;
    float spawnYaw = 0;
    float spawnY = NO_HEIGHT;
    float forestBelt = 0;
    std::vector<Rect> vegetationClear;
    std::vector<CityLight> lights;
    std::vector<CitySteam> steam;

    const MapInfo& info() const { return mapInfo(id); }
    bool inBounds(float x, float z, float margin = 0) const { return bounds.contains(x, z, margin); }
    int undercityLift() const;
    int elevatorAt(float x, float z) const;
};

MapPlan planMap(MapId id, uint32_t worldSeed);
DungeonLayout planUndercity(const MapPlan& industriebezirk, uint32_t worldSeed);
void anchorUndercity(DungeonLayout& works, const ElevatorSite& lift);
std::vector<mm::PlacementRule> mapPlacementRules(const MapPlan& plan, const mm::Heightfield& hf);

}
