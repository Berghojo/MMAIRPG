#pragma once
// Walkable house interiors of the steam city (milestone 1: the ground storey of every building).
//
// planInterior() is a pure function of the plan and the building's seed: the shell (exterior walls with the door
// openings of the facade's door bays), rooms from a BSP split of the floor connected by doorways (every split gets
// one, so all rooms are reachable from every entrance), a stairwell, furniture with collision boxes that keep the
// doorways clear, and a lamp per room. CityPlan::blocked() uses it for collision (rooms are walkable, walls and
// furniture block); buildings.cpp turns it into kit pieces. No GPU code.
#include <cstdint>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/sim/dungeon.hpp"  // Rect

namespace game {

struct CityPlan;

/** Axis-aligned wall slab of the ground storey (y above the plan's groundY). */
struct InteriorWall {
    Rect r;
    float y0 = 0, y1 = 0;
    bool exterior = false;  // part of the shell (else a partition)
};

struct InteriorDoor {
    mm::Vec2 pos;          // centre of the opening, on the wall's centre line
    mm::Vec2 normal;       // across the opening (exterior doors: outwards)
    float width = 1.0f;
    bool exterior = false;
    int side = -1, bay = -1;  // exterior doors: facade side and bay (buildings.cpp draws an open doorway there)
};

enum class HouseRoom : uint8_t { Hall, Parlour, Kitchen, Bedroom, Store, Shop, Workshop };
struct InteriorRoom {
    Rect r;
    HouseRoom kind = HouseRoom::Parlour;
};

enum class FurnitureKind : uint8_t { Table, Chair, Bed, Shelf, Stove, Counter, Crates, Barrel, Workbench, Stairs, Lamp, Count };
struct Furniture {
    FurnitureKind kind;
    mm::Vec3 pos;           // base centre (y = floor)
    float yaw = 0;          // multiples of 90 degrees
    mm::Vec2 half{0, 0};    // collision half extents in world x / z (0 = walk through, e.g. lamps)
};

struct BuildingInterior {
    int building = -1;
    Rect inner;  // floor inside the shell
    float floorY = 0, ceilingY = 0;  // above groundY
    std::vector<InteriorRoom> rooms;
    std::vector<InteriorWall> walls;
    std::vector<InteriorDoor> doors;
    std::vector<Furniture> furniture;

    /** Walls or furniture within `margin` of (x, z) (only meaningful inside the building's rect grown by margin). */
    bool blocked(float x, float z, float margin) const;
    /** Index of the room containing (x, z), or -1. */
    int roomAt(float x, float z) const;
};

/** Work in progress: collision only lets actors into houses once buildings.cpp draws the interiors (shell with door
 *  openings, rooms, furniture). Until then houses stay solid; the interiors are planned and tested regardless. */
constexpr bool HOUSES_WALKABLE = false;

constexpr float SHELL = 0.45f;      // exterior wall thickness (facade panels included)
constexpr float PARTITION = 0.15f;  // interior walls
constexpr float DOORWAY = 1.0f;     // interior doorway width

/** Interior of building `index` (plan.buildings must be final; facadeSides() decides the entrances). */
BuildingInterior planInterior(const CityPlan& plan, int index);

}  // namespace game
