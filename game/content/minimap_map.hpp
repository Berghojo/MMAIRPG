#pragma once
// MINIMAP: the GL-free half of the minimap (client view: game/minimap.*). Bakes the static map layers into
// RGBA8 images once at load (open world: hillshaded heightfield + water + the steam city's streets and
// footprints; Undercity: rooms and corridors with a room id per pixel for the fog of war), and holds the
// per-frame maths the HUD needs: the rotating world -> map transform, rim clamping and marker selection
// into a fixed-size list (no heap allocation per frame).
#include <array>
#include <cstdint>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/terrain/heightfield.hpp"
#include "game/sim/dungeon.hpp"

namespace mm {
class JobSystem;
class MeshCollisionBvh;
}

namespace game {

struct Actor;
struct CityPlan;
struct Npc;

// ------------------------------------------------------------------ baked layers

/** A baked map layer: RGBA8 rows along +z, columns along +x; pixel (i, j) covers
 *  [x0 + i * metresPerPx, x0 + (i + 1) * metresPerPx) x [z0 + j * ..). */
struct MapImage {
    int w = 0, h = 0;
    float x0 = 0, z0 = 0, metresPerPx = 1;
    std::vector<uint8_t> rgba;  // w * h * 4; dropped after the GPU upload
    int rooms = 0;              // dungeon: alpha = room index + 1 (0 = rock); open world: alpha = 255

    /** Texture coordinate of a world point (0..1 inside the image). */
    mm::Vec2 uv(mm::Vec2 world) const {
        return {(world.x - x0) / (float(w) * metresPerPx), (world.y - z0) / (float(h) * metresPerPx)};
    }
    const uint8_t* at(int i, int j) const { return &rgba[(size_t(j) * size_t(w) + size_t(i)) * 4]; }
};

/** Open world around the city centre: hillshade, 10 m contours, water, then streets, plaza, walls and
 *  building footprints of `city`. `jobs` may be null (single-threaded). Pure function of its inputs. */
MapImage bakeWorldMap(const mm::Heightfield& hf, const CityPlan& city, mm::JobSystem* jobs, int size = 1024, float metresPerPx = 1.25f);
/** Authored map fitted to `bounds` (longest side `maxSize` px): hillshaded terrain with 10 m contours, raised walkways pale,
 *  roofs dark with inked outlines. `jobs` may be null. */
MapImage bakeAuthoredWorldMap(const mm::MeshCollisionBvh& col, const Rect& bounds, mm::JobSystem* jobs, int maxSize = 2048);
/** The Undercity works: floors, phosphor outlines, columns and boilers; alpha = room index + 1. */
int mapRoomAt(const DungeonLayout& d, float x, float z);
MapImage bakeDungeonMap(const DungeonLayout& d, int maxSize = 512);

/** Rooms tracked by the fog of war (the shader gets one flag per room; rooms beyond it are always shown). */
inline constexpr int MAP_MAX_ROOMS = 64;
using RoomsSeen = std::array<float, MAP_MAX_ROOMS>;  // 0 / 1, uploaded as vec4[16]
/** Marks every room whose rectangle lies within `reach` metres of `pos` as seen; true if a flag changed. */
bool revealRooms(const DungeonLayout& d, mm::Vec2 pos, float reach, RoomsSeen& seen);
/** Index of the boss arena in `d.rooms`, or -1. */
int bossRoom(const DungeonLayout& d);

// ------------------------------------------------------------------ view transform

/** Map orientation: `right` / `fwd` are the world (x, z) directions shown to the right / up on screen. */
struct MapView {
    mm::Vec2 centre;
    mm::Vec2 right{1, 0}, fwd{0, -1};  // north-up default: north = -z
    float pxPerMetre = 1;
    float radiusPx = 100;
};

/** Player-up: the camera's ground forward (-sin yaw, -cos yaw) points up; northUp: -z points up. */
MapView makeMapView(mm::Vec2 centre, float cameraYaw, bool northUp, float radiusMetres, float radiusPx);
/** North-up view of the whole of `bounds`, centred and as large as fits into w x h pixels. */
MapView fitMapView(const Rect& bounds, float w, float h);
/** Pixels from the map centre: +x right, +y down (screen convention). */
mm::Vec2 worldToMap(const MapView& v, mm::Vec2 world);
mm::Vec2 mapToWorld(const MapView& v, mm::Vec2 px);
/** A world direction (x, z) in map pixels per metre. */
mm::Vec2 worldDirToMap(const MapView& v, mm::Vec2 dir);
/** SpriteBatch rotation that turns an icon drawn pointing up (-y) towards `screenDir`. */
float mapSpriteRotation(mm::Vec2 screenDir);
/** Pulls a point outside `rimPx` back onto the rim (same direction); `clamped` tells whether it moved. */
mm::Vec2 clampToRim(mm::Vec2 px, float rimPx, bool& clamped);

/** Screen placement of the minimap at HUD scale `s` (top right): centre, map radius, bezel width, and
 *  `bottom` = lowest pixel row it occupies (panels below it start there). */
struct MinimapLayout {
    float cx = 0, cy = 0, radius = 0, bezel = 0, bottom = 0;
};
MinimapLayout minimapLayout(float s, int screenW);

// ------------------------------------------------------------------ boss arena panel

/** Fixed top-down view of one boss arena inside a panel: x to the right, deeper into the arena (+z) up. */
struct ArenaView {
    float left = 0, bottom = 0, x0 = 0, z0 = 0, pxPerMetre = 1;
    mm::Vec2 toPanel(mm::Vec2 world) const { return {left + (world.x - x0) * pxPerMetre, bottom - (world.y - z0) * pxPerMetre}; }
};
/** Fits `arena` into the panel (x, y, w, h) with `margin` px around it, centred, keeping the aspect ratio. */
ArenaView makeArenaView(const Rect& arena, float x, float y, float w, float h, float margin);
/** Panel rectangle of a world rectangle clipped to `clip` (x, y = top left); false when nothing is left. */
bool arenaPanelRect(const ArenaView& v, const Rect& clip, const Rect& r, float& x, float& y, float& w, float& h);

// ------------------------------------------------------------------ the player's own pins

struct MapPin {
    mm::Vec2 at;
    uint8_t colour = 0;
};

/** Pins the player sets on the district map. `reach` = how close (metres) a click must be to mean an existing pin. */
class MapPins {
public:
    static constexpr int COLOURS = 5;
    static constexpr size_t MOST = 32;
    /** Swaps the colour of the pin there, or sets a new one in the next colour. */
    void click(mm::Vec2 at, float reach);
    /** Takes the pin there away; false when there is none. */
    bool remove(mm::Vec2 at, float reach);
    /** Takes over saved pins; the colours go on after the last one. */
    void restore(const std::vector<MapPin>& saved);
    const std::vector<MapPin>& all() const { return pins_; }

private:
    int nearest(mm::Vec2 at, float reach) const;
    std::vector<MapPin> pins_;
    uint8_t next_ = 0;
};

// ------------------------------------------------------------------ markers

enum class MapMarkerKind : uint8_t { Party, Hostile, Engaged, Boss, Vendor, Lift, BossRoom, Event, Shrine, Device, Ruin, Site, Goal, Next, Pin, Horde };
struct MapMarker {
    mm::Vec2 px;  // from the map centre
    MapMarkerKind kind = MapMarkerKind::Party;
    uint8_t role = 0;  // party: PartyRole, pin: its colour
    bool onRim = false;
    bool dim = false;  // party member down
};

/** Fixed-capacity marker list: filled every frame without touching the heap. */
struct MapMarkers {
    static constexpr int CAPACITY = 192;
    std::array<MapMarker, CAPACITY> items{};
    int count = 0;
    void clear() { count = 0; }
    bool push(const MapMarker& m) {
        if (count >= CAPACITY) return false;
        items[size_t(count++)] = m;
        return true;
    }
};

/** Hostiles further away than this are only shown while engaged. */
inline constexpr float MAP_RADAR_RANGE = 40.0f;

/**
 * Party members (not `playerId`; clamped to the rim), and hostiles of the current world (instance actors
 * only while `inInstance`) that are alive and either engaged (clamped to the rim) or within
 * MAP_RADAR_RANGE and inside the map (dropped otherwise). The boss gets its own kind.
 */
void selectActorMarkers(const MapView& v, const std::vector<Actor>& actors, int playerId, bool inInstance, MapMarkers& out);
/** Vendors (NpcRole::Vendor) in the street and inside the map. */
void selectVendorMarkers(const MapView& v, const std::vector<Npc>& npcs, MapMarkers& out);
/** A fixed point of interest; `rim`: clamp onto the rim instead of dropping it when outside. */
void addPoiMarker(const MapView& v, mm::Vec2 world, MapMarkerKind kind, bool rim, MapMarkers& out, uint8_t role = 0);

}  // namespace game
