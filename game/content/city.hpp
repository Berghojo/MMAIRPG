#pragma once
// The steam city district around the player spawn: a deterministic plan (pure function of the
// heightfield seed and the city seed) of streets, blocks, lots, buildings, street furniture, lights,
// steam emitters, collision and a walkable network for NPCs. No GPU code: the building kit
// (buildings.hpp) turns the plan into instanced module meshes for engine/render/static_props.
#include <cstdint>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/render/vegetation.hpp"  // mm::Collider
#include "engine/terrain/heightfield.hpp"
#include "game/content/interior.hpp"
#include "game/sim/dungeon.hpp"           // Rect

namespace mm {
class MeshCollisionBvh;
}

namespace game {

// ------------------------------------------------------------------ exports for other streams

/** A light source of the district (gaslight stream). `colour` is linear HDR (intensity included). */
struct CityLight {
    enum Kind : int { GasLamp = 0, Window = 1, Shop = 2, Furnace = 3 };
    mm::Vec3 pos;
    float radius = 8;      // metres of influence
    mm::Vec3 colour;
    float flicker = 0.1f;  // 0 steady .. 1 strong gas flicker
    int kind = GasLamp;    // windows and shops only light up at dusk/night (like their emissive glass)
};

/** A steam / smoke emitter (gaslight stream's particles). `dir` is unit length. */
struct CitySteam {
    mm::Vec3 pos;
    mm::Vec3 dir{0, 1, 0};
    float strength = 1;  // ~0.3 valve puff, 1 street vent, 3 factory chimney
};

/** Where the undercity entrance goes: a cleared yard at the edge of the district. */
struct CitySite {
    mm::Vec2 pos;   // centre of the yard (on the plateau)
    float yaw = 0;  // direction the entrance should face (towards the street), 0 = +z
    Rect area;      // free of buildings and props
};

// ------------------------------------------------------------------ plan

enum class StreetKind { Ring, Avenue, Street, Lane };
/** A street segment. `r` covers roadway and sidewalks; `alongX`: the street runs along the x axis. */
struct CityStreet {
    Rect r;
    StreetKind kind = StreetKind::Street;
    bool alongX = true;
    float sidewalk = 2.5f;  // width of each sidewalk (0 for lanes; the ring has one on the city side only)
    bool tram = false;      // tram rails in the roadway
};

enum class BlockKind { Perimeter, Factory, Plaza, Yard };
struct CityBlock {
    Rect r;  // between the street rectangles
    BlockKind kind = BlockKind::Perimeter;
};

enum class BuildingKind { Tenement, Factory, Gatehouse };
enum class RoofKind { Flat, Mansard, Gable, Sawtooth, Dome };
struct CityBuilding {
    Rect r;
    BuildingKind kind = BuildingKind::Tenement;
    RoofKind roof = RoofKind::Flat;
    int storeys = 4;
    float baseY = 0.0f;
    float height = 15;   // eaves / parapet base above the ground
    uint32_t seed = 0;
    int block = -1;
    uint8_t street = 0;  // sides facing a street: bit s for side s (0 -z, 1 +x, 2 +z, 3 -x)
    int style = 0;       // window family 0..3 (see Bay)
    bool ridgeAlongX = true;
    int chimneys = 0;    // roof stacks (tenements) or tall chimneys (factories)
    uint8_t turrets = 0; // corner turrets: bit c for corner c (0 (x1,z0), 1 (x1,z1), 2 (x0,z1), 3 (x0,z0))
    bool spire = false;  // slate spire over the roof
    float tower = 0;     // > 0: tower shaft of this height above the eaves (with a spire on top)
    bool clock = false;  // the tower carries clock faces (the plaza landmark)
};
/** Covered skybridge between two facing buildings across a street (deck at a.y, a -> b horizontal). */
struct CityBridge {
    mm::Vec3 a, b;
};
/** Airship moored in the sky over the district (static), nose along yaw. */
struct CityAirship {
    mm::Vec3 pos;
    float yaw = 0;
    uint32_t seed = 0;
};
constexpr float TURRET_R = 1.9f;
/** Spire width over a building and the clock tower's shaft width. */
float spireWidth(const struct CityBuilding& b);
float towerWidth(const struct CityBuilding& b);
constexpr float SPIRE_RISE = 4.75f;  // spire height in units of its width (gallery to vane)

enum class CityPropKind {
    GasLamp, SteamVent, Bench, MarketStall, Bollard, Crates, Monument, TramStop, GuardPost, DeadTree, SlagHeap, PipeBridge, WaterTank,
    Chimney,
    HeroStatue, AetherOrrery, HarborShip, HarborCrane, PierDeck, Banner, Windmill, ElevatorPavilion,
    GrandCathedral, StoneViaduct, TriumphalArch, FoundryReactor, ObservatoryDome, ClockCitadel, DrydockGantry
};
struct CityProp {
    CityPropKind kind;
    mm::Vec3 pos;      // base centre
    float yaw = 0;
    float scale = 1;   // uniform, or the length of a pipe bridge
    uint32_t seed = 0;
    float radius = 0;  // collision radius (0 = walk through)
};

struct CityGate {
    mm::Vec2 pos;    // centre of the opening in the wall
    float yaw = 0;   // 0: opening in a wall running along x
    float width = 14;
};

/** Facade bay types (one per storey and bay; see bayKind()). */
enum class Bay : uint8_t { Window, WindowArch, WindowPair, Balcony, Blank, Shop, Door, Arch, GroundWindow, FactoryWindow, FactoryGate };

/** One visible side of a building: modules run from `origin` along `along` (outward normal = `normal`). */
struct FacadeSide {
    int side = 0;          // 0 -z, 1 +x, 2 +z, 3 -x
    mm::Vec2 origin, along, normal;
    float length = 0;
    float yaw = 0;         // rotation of module space (local +z = outward) about +y
    int bays = 1;
    float bayWidth = 3.4f;
    float covered = 0;     // height hidden by the neighbouring building (firewall above it)
    bool street = false;   // faces a street (else a courtyard or yard)
};

struct CityPlan {
    uint32_t seed = 0;
    int theme = 0;
    Rect bounds;          // outer face of the city wall
    Rect inner;           // inside the wall
    float groundY = 0;    // plateau height (roadway level)
    mm::Heightfield::Plateau plateau;
    std::vector<float> linesX, linesZ;  // centre lines of the through streets (x = const / z = const)
    std::vector<CityStreet> streets;
    std::vector<CityBlock> blocks;
    std::vector<CityBuilding> buildings;
    std::vector<CityProp> props;
    std::vector<Rect> walls;            // city wall pieces (collision), gaps at the gates
    std::vector<CityGate> gates;
    Rect plaza;
    mm::Vec2 spawn;
    float spawnYaw = 0;
    CitySite dungeonSite;
    std::vector<CityLight> lights;
    std::vector<CitySteam> steam;
    std::vector<CityBridge> bridges;
    std::vector<CityAirship> airships;
    /** Walkable ground storey of every building (index = building); blocked() asks it inside the building. */
    std::vector<BuildingInterior> interiors;
    /** Hand-built districts: ground, floors, stairs and bridges come from their collision meshes instead of the
     *  plateau (groundAt and floorHeight ask it; the interiors then only carry the townsfolk's indoor spots). */
    const mm::MeshCollisionBvh* authoredGround = nullptr;

    static constexpr float WALL = 2.2f;          // wall thickness
    static constexpr float WALL_HEIGHT = 7.5f;
    static constexpr float GROUND_STOREY = 4.4f, STOREY = 3.5f;
    static constexpr float SIDEWALK_Y = 0.08f;   // sidewalk top above groundY (roadway is flush)

    /** A wall, furniture or the city wall within `margin` (inside buildings their interior decides: rooms are walkable). */
    float groundAt(float x, float z) const;
    bool stoopHeight(float x, float z, float& outY) const;
    bool blocked(float x, float z, float margin = 0) const;
    bool blockedAt(float x, float z, float worldY, float margin = 0) const;
    float floorHeight(float x, float z, float currentWorldY) const;
    bool onStairs(float x, float z) const;
    /** Height above groundY of the building or wall blocking (x, z) with `margin` (roof and stacks
     *  included), or 0 when nothing blocks it. */
    float blockedTop(float x, float z, float margin = 0) const;
    /** Reachable on foot from the spawn (flood fill over REACH_CELL cells, ACTOR_MARGIN clearance from
     *  buildings, walls and props). Sealed courtyards are not; points outside the walls' grid are. */
    bool reachable(float x, float z) const;
    /** Interior of the building whose floor (inside the shell) contains (x, z), or nullptr. */
    const BuildingInterior* interiorAt(float x, float z) const;
    /** Index of the building containing (x, z), or -1. */
    int buildingAt(float x, float z) const;
    /** On a street, a sidewalk or the plaza. */
    bool onStreet(float x, float z) const;
    /** Round obstacles near (x, z): lamps, bollards, stalls, monument ... */
    void colliders(float x, float z, float radius, std::vector<mm::Collider>& out) const;

    // spatial hash over buildings, walls and props (built by planCity)
    static constexpr float CELL = 16.0f;
    int gridW = 0, gridH = 0;
    std::vector<std::vector<int>> gridBuildings, gridProps;  // building / prop indices per cell (walls: -1 - wallIndex)
    void buildGrid();

    // reachability mask over bounds grown by REACH_PAD (built by planCity via buildReach)
    static constexpr float REACH_CELL = 1.0f, REACH_PAD = 8.0f, ACTOR_MARGIN = 0.5f;
    int reachW = 0, reachH = 0;
    std::vector<uint8_t> reach;
    void buildReach();
};

/**
 * Plans the district on the most suitable dry, gentle site near `near` (natural terrain of `hf`;
 * `hf.plateau` is ignored). Set `hf.plateau = plan.plateau` afterwards so terrain, physics and
 * rendering use the flattened ground.
 */
struct CityStyle {
    float size = 300.0f;
    int factories = 3;
    float storeyBonus = 0.0f;
    float domeChance = 0.08f;
    bool fringe = true;
    bool openGates = true;
    int airships = 3;
    int theme = 0;
    bool coastal = false;
    float bridgeDensity = 0.35f;
};

CityPlan planCity(const mm::Heightfield& hf, uint32_t seed, mm::Vec2 near = {0, 0}, const CityStyle& style = {});

/** Where the undercity entrance should go (a sunken pumping station yard at the district edge). */
inline CitySite cityDungeonSite(const CityPlan& p) { return p.dungeonSite; }
inline const std::vector<CityLight>& cityLights(const CityPlan& p) { return p.lights; }
inline const std::vector<CitySteam>& citySteam(const CityPlan& p) { return p.steam; }

// ------------------------------------------------------------------ facade layout (shared with buildings.cpp)

/** Visible sides of a building with their bay layout. */
std::vector<FacadeSide> facadeSides(const CityPlan& plan, int building);
/** Storey `s` (0 = ground) spans [storeyBase(s), storeyBase(s + 1)) above groundY. */
inline float storeyBase(int s) { return s <= 0 ? 0.0f : CityPlan::GROUND_STOREY + float(s - 1) * CityPlan::STOREY; }
Bay bayKind(const CityBuilding& b, const FacadeSide& f, int storey, int bay);
/** Lit window at night (deterministic; the shader gets the same flag per module instance). */
bool windowLit(const CityBuilding& b, int side, int storey, int bay);
/** Height of the roof above the eaves (parapet, mansard, gable ridge, sawtooth). */
float roofRise(const CityBuilding& b);
/** Tops of the roof stacks / factory chimneys of a building (world space). */
std::vector<mm::Vec3> buildingChimneys(const CityPlan& plan, const CityBuilding& b);

// ------------------------------------------------------------------ navigation (NPC stream)

/**
 * Walkable network of the district as plain data. Nodes lie on sidewalks (block corners and points in
 * front of doors / stops), at street intersections, on the plaza and at doors. Edges are straight
 * walkable segments (`width` = free width in metres). Every POI references the node an NPC walks to.
 */
struct CityNav {
    enum class NodeKind { Street, Sidewalk, Plaza, Door, TramStop, Indoor };
    enum class EdgeKind { Sidewalk, Street, Crossing, Stairs };
    enum class PoiKind { MarketStall, Bench, LampPost, TavernDoor, WorkshopDoor, FactoryGate, GuardPost, TramStop };
    struct Node {
        mm::Vec2 pos;
        NodeKind kind = NodeKind::Sidewalk;
    };
    struct Edge {
        int a = 0, b = 0;
        float width = 2;
        EdgeKind kind = EdgeKind::Sidewalk;
    };
    struct Poi {
        mm::Vec2 pos;
        float facing = 0;   // yaw an NPC using it faces (0 = +z)
        PoiKind kind = PoiKind::Bench;
        int building = -1;  // CityPlan::buildings index (doors, gates), else -1
        int node = -1;      // nearest node it is reached from (straight, unobstructed)
    };
    std::vector<Node> nodes;
    std::vector<Edge> edges;
    std::vector<Poi> pois;
};
CityNav cityNav(const CityPlan& plan);

}  // namespace game
