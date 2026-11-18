#pragma once
// MAPS: the world is a set of separate, bounded maps (city districts and the countryside) linked only by
// elevators. This file holds the registry (names, kinds, mood and population data per map), the elevator
// links between maps, and planMap(): a deterministic content plan per map (ground, district, bounds,
// elevators, spawn, lights, steam, vegetation rules). GPU-free (mm_game_logic); the client turns a plan into
// GPU resources when the party arrives (game/game.cpp loadMap) and drops them when it leaves.
//
// Adding a district = a row in the registry (maps.cpp MAPS), a branch in planMap that builds its ground and
// layout (usually planCity with a CityStyle), and rows in LINKS for its elevators.
#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/render/vegetation.hpp"  // mm::PlacementRule
#include "engine/terrain/heightfield.hpp"
#include "game/content/city.hpp"
#include "game/sim/dungeon.hpp"

namespace game {

/** Every map of the world. Planned: Hafenviertel, Die Tiefe, Wissenschaftsbezirk (Aetherhaven) and Die Schmelze,
 *  Die Tiefe, Das Reaktorium, Die Kaverne (Atoxic, underground). */
enum class MapId : uint8_t { Innenstadt, Industriebezirk, Aussenbezirk, Count };
constexpr int MAP_COUNT = int(MapId::Count);

/** District = a walled quarter of the city (planCity); Nature = open country (terrain, forest, fields). */
enum class MapKind : uint8_t { District, Nature };
/** Which ambience bed plays in a map (game.cpp maps it onto the mixer's beds). */
enum class MapAmbience : uint8_t { Wind, Streets };

/** Per-map mood as data (filled in once the art direction is settled; neutral = 1 / white). */
struct MapMood {
    mm::Vec3 fogTint{1, 1, 1};  // multiplies the time-of-day fog tint
    float fogDensity = 1;       // multiplies the fog density
    float lampLevel = 1;        // multiplies the gas-lamp level at dusk
};

struct MapInfo {
    MapId id;
    const char* key;       // command line / tests: "innenstadt"
    const char* name;      // shown in the HUD and on the minimap
    const char* city;      // "Aetherhaven" (surface) or "Atoxic" (underground)
    MapKind kind;
    MapAmbience ambience;
    uint32_t salt;         // heightfield seed = world seed ^ salt
    float townsfolk;       // share of GameOptions::npcs living here (0 = nobody)
    int hostileGroups;     // roaming hostile groups (0 in the calm districts)
    MapMood mood;
};
const MapInfo& mapInfo(MapId id);
/** Accepts the key ("aussenbezirk") or a prefix of it ("aussen", "industrie"); false if unknown. */
bool parseMapId(const std::string& s, MapId& out);

// ------------------------------------------------------------------ elevators

/** One lift of a map. MapLift rides to its paired lift in another map; the Undercity lift is the existing
 *  dungeon entrance (WorldSim::enterInstance, the run's lift headframe). */
struct ElevatorSite {
    enum class Kind : uint8_t { MapLift, Undercity };
    Kind kind = Kind::MapLift;
    mm::Vec2 pos;            // centre of the headframe / cage
    float yaw = 0;           // the cage gate faces this way (0 = +z)
    mm::Vec2 arrival;        // where riders step out (in front of the gate)
    MapId to = MapId::Count; // MapLift: destination map
    int toElevator = -1;     // MapLift: index of the paired lift in `to`
    std::string label;       // destination as shown at the lift ("INDUSTRIEBEZIRK")
};

/** Elevator links: lift `siteA` of map `a` <-> lift `siteB` of map `b`. For districts the site is the wall gate
 *  (0 north / -z, 1 south / +z, 2 west / -x, 3 east / +x) the lift hall stands in front of; for nature maps it
 *  is the slot beside the farmstead. Each map's lifts are numbered in table order (the Undercity lift last). */
struct MapLink {
    MapId a;
    int siteA;
    MapId b;
    int siteB;
};
const std::vector<MapLink>& mapLinks();

/** Name of the raid lift destination (Industriebezirk -> Atoxic). */
constexpr const char* UNDERCITY_DESTINATION = "ATOXIC - DER REAKTOR (RAID)";
/** Interaction range around a lift's centre (m) and the lift's collision radius. */
constexpr float ELEVATOR_REACH = 5.0f, ELEVATOR_RADIUS = 2.6f;

// ------------------------------------------------------------------ plan

struct MapPlan {
    MapId id = MapId::Innenstadt;
    uint32_t seed = 0;            // world seed the plan was made from
    mm::Heightfield hf;           // the map's ground (seed + plateau)
    CityPlan city;                // the district, or the farmstead of a nature map
    Rect bounds;                  // actors never leave it (walls, forest edge)
    std::vector<ElevatorSite> elevators;
    mm::Vec2 spawn;
    float spawnYaw = 0;
    float calmMargin = 0;         // no hostile groups within this many metres of `city.bounds`
    float forestBelt = 0;         // nature: dense forest this deep along the bounds (inside and beyond)
    std::vector<Rect> vegetationClear;  // nothing grows here (district + margin, farmstead, lifts)
    std::vector<CityLight> lights;      // the district's lights, then the lift lamps
    std::vector<CitySteam> steam;

    const MapInfo& info() const { return mapInfo(id); }
    bool inBounds(float x, float z, float margin = 0) const { return bounds.contains(x, z, margin); }
    /** Index of the Undercity lift, or -1. */
    int undercityLift() const;
    /** The lift whose reach covers (x, z) (nearest), or -1. */
    int elevatorAt(float x, float z) const;
};

/** Deterministic plan of map `id` for world seed `worldSeed` (pure function: same inputs, same plan). */
MapPlan planMap(MapId id, uint32_t worldSeed);
/** The Undercity works below the Industriebezirk lift (exact site, as before the maps existed). */
DungeonLayout planUndercity(const MapPlan& industriebezirk, uint32_t worldSeed);
/** Tree and rock placement for the map; the rules read `hf` (the live heightfield: keep it alive). */
std::vector<mm::PlacementRule> mapPlacementRules(const MapPlan& plan, const mm::Heightfield& hf);

}  // namespace game
