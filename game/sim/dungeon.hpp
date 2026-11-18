#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/render/vegetation.hpp"
#include "engine/terrain/heightfield.hpp"

namespace game {

/** Axis-aligned rectangle on the ground plane (world metres). */
struct Rect {
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    bool contains(float x, float z, float margin = 0) const { return x >= x0 + margin && x <= x1 - margin && z >= z0 + margin && z <= z1 - margin; }
    bool overlaps(const Rect& o, float margin = 0) const {
        return x0 < o.x1 + margin && o.x0 < x1 + margin && z0 < o.z1 + margin && o.z0 < z1 + margin;
    }
    mm::Vec2 center() const { return {(x0 + x1) * 0.5f, (z0 + z1) * 0.5f}; }
    float width() const { return x1 - x0; }
    float depth() const { return z1 - z0; }
};

/**
 * Pool: not walkable (toxic pool or abyss under catwalks and platforms); it still counts as inside the works
 * (floor height, ceiling). Rooms may overlap (a round hall is a union of rectangles).
 */
enum class RoomKind { Entrance, Corridor, Chamber, BossArena, Pool };
struct Room {
    Rect r;
    RoomKind kind;
    float height = 4;  // clear height under the ceiling (vault crown for halls)
    float spring = 0;  // halls: height where the vault springs from the walls (0: flat ceiling)
    int section = 0;   // raid section (DungeonLayout::sections)
    int segment = -1;  // >= 0: destructible platform piece, bit `segment` of the sim's destroyed mask
};

/**
 * Pieces of the Undercity pump works. "Facing" is the horizontal direction (sin yaw, cos yaw), yaw 0 = +z.
 * Unless noted, `pos` is the centre of the bottom face and `size` the full box extent before rotation.
 */
enum class PropKind {
    Floor,      // floor slab of a room (top = floor)
    Wall,       // sooty brick wall block (full height; lintels above doorways)
    Ceiling,    // flat ceiling slab, pos = its underside
    Vault,      // brick barrel vault: size = (span, rise, length), springs from pos.y
    Girder,     // riveted iron beam / tie rod / catwalk deck (box)
    Pillar,     // cast-iron column with base and capital (collider)
    Pipe,       // pipe along the facing: pos = start of the axis, size = (diameter, diameter, length)
    Valve,      // handwheel facing out of the wall, pos = wheel centre, size.x = diameter
    Gauge,      // pressure gauge with a phosphor dial, pos = dial centre, size.x = diameter
    Boiler,     // upright boiler, furnace door on its facing side (collider, light, vent)
    Brazier,    // gas brazier: iron bowl with a flame (collider, light)
    Grating,    // floor grating over a drain (flat)
    Rail,       // catwalk railing along the facing, size = (thickness, height, length)
    Gear,       // flywheel / gear on a wall, pos = centre, size = (diameter, -, thickness)
    Scrap,      // crates and scrap iron (collider)
    Lift,       // lift headframe in the open world: starts the instance
    LiftCage,   // brass lift cage inside (arrival in the entrance hall)
    Seal,       // steam curtain in front of the boss arena while it is sealed
    FloorSeal,  // brass turbine grate in the boss arena floor
    // ---- Atoxic reactor raid (blockout pieces; the look is parked until the art direction is settled)
    IronWall,       // riveted dark iron wall plate (box, like Wall)
    ReactorColumn,  // glowing green reactor column: pos = bottom centre, size = (diameter, height, -) (collider, light)
    ToxicPool,      // toxic liquid surface in a pool room: pos = centre of the surface, size = box extent
    Track,          // maintenance rails on the floor along the facing, size = (gauge, -, length)
    Gallery,        // one tier of the round hall's galleries: pos = hall centre at deck height, size = (radius, -, deck depth)
    GasLamp,        // wall gas lamp facing out of the wall (light)
    CoolantValve,   // coolant valve platform (Kernwaechter), tag = valve index
    ShieldZone,     // lead-glass radiation shield: standing inside sheds radiation, size.x = diameter
    PurgeVent,      // purge vent: interacting cleanses radiation, tag = vent index
    ControlRing,    // purple control ring on the platform floor (Dampfladung), size.x = diameter
    PlatformTile,   // destructible platform piece, tag = segment
    ArcPylon,       // tesla pylon of the collapse: blue-white arcs (light)
};

/** A static piece of the works. */
struct Prop {
    PropKind kind;
    mm::Vec3 pos;
    mm::Vec3 size;
    float yaw = 0;
    uint32_t seed = 0;
    float pitch = 0;  // Pipe: angle above the horizontal (pi/2 = straight up)
    int tag = -1;     // raid pieces: valve / vent / segment index, seal: boss site index
};

/** Light-emitting prop (gas brazier, furnace mouth, gauge glow, lift lamp) for the renderer's point lights. */
struct DungeonLight {
    mm::Vec3 pos;
    mm::Vec3 colour;     // linear RGB, already scaled by intensity (HDR, ~1-6)
    float radius = 6;    // range in metres (falloff to zero)
    bool inside = true;  // false: the lift head in the open world
};

/** Steam vent (safety valve, leaking pipe flange, floor grate) for steam particles. */
struct SteamVent {
    mm::Vec3 pos;
    mm::Vec3 dir{0, 1, 0};           // unit direction of the jet
    float radius = 1;                // plume size in metres (length of the jet ~ 3x)
    mm::Vec3 colour{0.9f, 0.9f, 0.88f};  // linear tint (hot vents are warmer)
    bool inside = true;
};

enum class EnemyKind { None, Warrior, Brute, Boss };

struct PackSpawn {
    mm::Vec2 pos;
    std::vector<EnemyKind> members;
    int section = 0;  // raid section the pack guards
    int look = -1;    // trash look (Actor::look) of the pack, -1 = mixed
};

/** The three raid bosses of the Atoxic reactor, in order. */
enum class RaidBoss : uint8_t { Kernwaechter, Dampfladung, Geistermaschine };
constexpr int RAID_BOSSES = 3;
const char* raidBossName(RaidBoss b);

/** Where a boss fight happens. Entry seals close behind the raid while it fights; the exit stays shut until the boss is down. */
struct BossSite {
    RaidBoss boss = RaidBoss::Kernwaechter;
    int section = 0;
    Rect arena;          // engagement area (inside the round hall or the platform grid)
    mm::Vec2 pos;        // boss start; the chest of the last boss
    float yaw = 0;       // boss start facing
    Rect entry, exit;    // seal rectangles in the doorways
    mm::Vec2 rally;      // in front of the entry: where a wiped raid gathers again
    int firstSegment = -1, segments = 0;  // destructible floor pieces of this arena
};

/** Mechanic spots on the floor. */
struct RaidSite {
    enum Kind : uint8_t { CoolantValve, ShieldZone, PurgeVent, ControlRing } kind;
    mm::Vec2 pos;
    float radius = 1.5f;
    int boss = -1;  // boss site it belongs to (-1: any time)
};

/** One of the five sections of the raid, in order. */
struct RaidSection {
    const char* name;
    Rect area;
    float radiation = 0;  // ambient radiation outside boss fights (0..1)
};

/**
 * One instanced dungeon: ATOXIC - RAID: DER REAKTOR, buried below the terrain and reached by a lift. Five
 * sections in a row towards +z: Eingang - Die Wartungstunnel, Die Giftkammern, Der Reaktor-Kern (Kernwaechter),
 * Die Steuerplattformen (Dampfladung), Der Zusammenbruch (Geistermaschine). The plan is a fixed template;
 * the seed varies decoration and trash. Everything walkable is a union of axis-aligned rooms at one floor height.
 * `bossArena`/`bossPos`/`seal` are the last boss's (chest, minimap).
 */
struct DungeonLayout {
    std::string name;
    float floorY = 0;
    std::vector<Room> rooms;
    std::vector<Prop> props;
    std::vector<DungeonLight> lights;
    std::vector<SteamVent> vents;
    std::vector<PackSpawn> packs;
    mm::Vec2 entrance;     // where the party appears inside (in front of the lift cage)
    mm::Vec2 portal;       // lift headframe in the open world, in front of the buried entrance hall
    float portalYaw = 0;   // direction the headframe's gate faces (0 = +z); the exit spot lies 4 m that way
    mm::Vec2 bossPos;
    Rect bossArena;
    Rect seal;             // doorway into the boss arena (blocked while sealed)
    Rect bounds;           // whole footprint including walls (kept clear of trees above)
    float roofY = 0;       // highest ceiling top; the terrain is above it everywhere
    // ---- raid
    std::vector<RaidSection> sections;
    std::vector<BossSite> bossSites;
    std::vector<RaidSite> sites;
    std::vector<mm::Collider> solids;  // circular obstacles (columns, boilers, braziers, scrap, reactor columns)

    /** On the floor (any open room). `margin` keeps a body radius away from the walls; `down` = destroyed segments. */
    bool walkable(float x, float z, float margin = 0, uint64_t down = 0) const;
    /** Index of the open room containing (x, z), or -1. */
    int roomAt(float x, float z, uint64_t down = 0) const;
    /** Section of the room at (x, z) (or the nearest section area), 0 outside. */
    int sectionAt(float x, float z) const;
    /** Builds the lookup grid and the solid list (generateDungeon calls it; again after editing rooms/props by hand). */
    void buildIndex();
    /** Inside the works' footprint (floor height applies while in the instance). */
    bool onPlatform(float x, float z) const;
    /** Lowest ceiling over (x, z) inside the works, or a huge value outside. */
    float ceilingAt(float x, float z) const;
    /** Circular obstacles inside rooms (columns, boilers, braziers, scrap). */
    void colliders(float x, float z, float radius, std::vector<mm::Collider>& out) const;
    /** Trash value of an enemy kind towards the completion percentage. */
    static int trashValue(EnemyKind k) { return k == EnemyKind::Warrior ? 2 : k == EnemyKind::Brute ? 5 : 0; }

private:
    // uniform grid over `bounds` (rooms grown by a wall's thickness), compressed rows: cell -> room indices
    float cell_ = 2.0f;
    int gw_ = 0, gh_ = 0;
    std::vector<uint32_t> cellStart_;
    std::vector<uint16_t> cellRooms_;
    template <class F>
    void forRoomsAt(float x, float z, F&& f) const;
};

/**
 * Generates the works and buries them below the terrain; the lift head stands on the driest, gentlest
 * spot `minDist`..`maxDist` m from `near` (deterministic for a heightfield seed + dungeon seed). The headframe's
 * gate faces `liftYaw` (0 = +z); the buried works keep their own fixed layout.
 */
/** Horizontal offset of the headframe's exhaust stack from its centre (beside the gate, turns with the gate). */
inline mm::Vec2 liftStackOffset(float liftYaw) { return {-1.6f * std::cos(liftYaw), 1.6f * std::sin(liftYaw)}; }

DungeonLayout generateDungeon(const mm::Heightfield& hf, mm::Vec2 near, uint32_t seed, float minDist = 120, float maxDist = 450,
                              float liftYaw = mm::PI);

/** Ground height for simulation and animation: the dungeon floor where it exists (`dungeon` is only set
 * while a run is active, the works are buried), terrain elsewhere. */
struct Ground {
    const mm::Heightfield* hf = nullptr;
    const DungeonLayout* dungeon = nullptr;
    float height(float x, float z) const {
        if (dungeon && dungeon->onPlatform(x, z)) return dungeon->floorY;
        return hf->height(x, z);
    }
};

}  // namespace game
