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

enum class RoomKind { Entrance, Corridor, Chamber, BossArena };
struct Room {
    Rect r;
    RoomKind kind;
};

enum class PropKind {
    Plinth,      // raised foundation slab under a room (top = floor)
    Wall,        // ruined wall block
    Pillar,      // standing column
    Broken,      // toppled column drum / rubble block
    RuneStone,   // glowing obelisk (fantasy accent, emissive)
    Brazier,     // stone bowl with an ember glow
    Stairs,      // steps from the terrain up to the entrance
    Portal,      // rune arch in the open world that starts the instance
    Seal,        // rune barrier in front of the boss arena while it is sealed
    RuneCircle,  // glowing floor glyph in the boss arena
};

/** A static piece of the ruin. `size` is the full extent of its box (x, y, z) before rotation. */
struct Prop {
    PropKind kind;
    mm::Vec3 pos;  // centre of the bottom face
    mm::Vec3 size;
    float yaw = 0;
    uint32_t seed = 0;
};

enum class EnemyKind { None, Warrior, Brute, Boss };

struct PackSpawn {
    mm::Vec2 pos;
    std::vector<EnemyKind> members;
};

/**
 * One instanced dungeon: a ruined temple on a raised stone platform. Hybrid layout - the entrance
 * hall and the boss arena are fixed templates, the chambers and corridors between them are
 * generated from the seed. Everything walkable is a union of axis-aligned rooms at one floor height.
 */
struct DungeonLayout {
    std::string name;
    float floorY = 0;
    std::vector<Room> rooms;
    std::vector<Prop> props;
    std::vector<PackSpawn> packs;
    mm::Vec2 entrance;     // where the party appears inside
    mm::Vec2 portal;       // rune arch in the open world, in front of the entrance stairs
    float portalYaw = 0;   // facing away from the temple
    mm::Vec2 bossPos;
    Rect bossArena;
    Rect seal;             // doorway into the boss arena (blocked while sealed)
    Rect bounds;           // whole footprint including walls

    /** On the platform floor (any room). `margin` keeps a body radius away from the walls. */
    bool walkable(float x, float z, float margin = 0) const;
    /** Inside the raised foundation (floor height applies, open-world actors may not enter). */
    bool onPlatform(float x, float z) const;
    /** Circular obstacles inside rooms (pillars, rune stones, rubble). */
    void colliders(float x, float z, float radius, std::vector<mm::Collider>& out) const;
    /** Trash value of an enemy kind towards the completion percentage. */
    static int trashValue(EnemyKind k) { return k == EnemyKind::Warrior ? 2 : k == EnemyKind::Brute ? 5 : 0; }
};

/**
 * Generates the dungeon and places it on the flattest dry spot 120-450 m from `near` (deterministic
 * for a heightfield seed + dungeon seed).
 */
DungeonLayout generateDungeon(const mm::Heightfield& hf, mm::Vec2 near, uint32_t seed);

/** Ground height for simulation and animation: the dungeon floor where it exists, terrain elsewhere. */
struct Ground {
    const mm::Heightfield* hf = nullptr;
    const DungeonLayout* dungeon = nullptr;
    float height(float x, float z) const {
        if (dungeon && dungeon->onPlatform(x, z)) return dungeon->floorY;
        return hf->height(x, z);
    }
};

}  // namespace game
