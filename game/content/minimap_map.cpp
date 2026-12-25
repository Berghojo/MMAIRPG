#include "game/content/minimap_map.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/jobs.hpp"
#include "engine/world/mesh_collision.hpp"
#include "engine/world/terrain_grid.hpp"
#include "game/content/city.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {

struct Rgb {
    float r, g, b;
};
Rgb operator*(Rgb c, float k) { return {c.r * k, c.g * k, c.b * k}; }
Rgb mix(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }

void put(uint8_t* p, Rgb c, uint8_t a) {
    p[0] = uint8_t(std::clamp(c.r, 0.0f, 255.0f) + 0.5f);
    p[1] = uint8_t(std::clamp(c.g, 0.0f, 255.0f) + 0.5f);
    p[2] = uint8_t(std::clamp(c.b, 0.0f, 255.0f) + 0.5f);
    p[3] = a;
}

/** Blends `r` (world metres) into the image with fractional edge coverage, so streets and footprints a
 *  pixel or two wide keep their true width instead of snapping to whole pixels. */
void fillRect(MapImage& m, const Rect& r, Rgb c, float opacity = 1.0f) {
    const float k = 1.0f / m.metresPerPx;
    const float fx0 = (r.x0 - m.x0) * k, fx1 = (r.x1 - m.x0) * k, fz0 = (r.z0 - m.z0) * k, fz1 = (r.z1 - m.z0) * k;
    if (fx1 <= fx0 || fz1 <= fz0) return;
    const int i0 = std::max(0, int(std::floor(fx0))), i1 = std::min(m.w, int(std::ceil(fx1)));
    const int j0 = std::max(0, int(std::floor(fz0))), j1 = std::min(m.h, int(std::ceil(fz1)));
    for (int j = j0; j < j1; ++j) {
        const float cz = std::min(float(j + 1), fz1) - std::max(float(j), fz0);
        for (int i = i0; i < i1; ++i) {
            const float cx = std::min(float(i + 1), fx1) - std::max(float(i), fx0);
            const float a = std::clamp(cx * cz, 0.0f, 1.0f) * opacity;
            uint8_t* p = &m.rgba[(size_t(j) * size_t(m.w) + size_t(i)) * 4];
            put(p, mix({float(p[0]), float(p[1]), float(p[2])}, c, a), p[3]);
        }
    }
}

/** Footprint with an ink outline `edge` metres wide. */
void footprint(MapImage& m, const Rect& r, Rgb fill, Rgb ink, float edge) {
    fillRect(m, r, ink);
    const Rect in{r.x0 + edge, r.z0 + edge, r.x1 - edge, r.z1 - edge};
    fillRect(m, in, fill);
}

float distToRect(const Rect& r, Vec2 p) {
    const float dx = std::max({r.x0 - p.x, 0.0f, p.x - r.x1});
    const float dz = std::max({r.z0 - p.y, 0.0f, p.y - r.z1});
    return std::sqrt(dx * dx + dz * dz);
}

}  // namespace

// ------------------------------------------------------------------ open world

MapImage bakeWorldMap(const Heightfield& hf, const CityPlan& city, JobSystem* jobs, int size, float metresPerPx) {
    MapImage m;
    m.w = m.h = size;
    m.metresPerPx = metresPerPx;
    const Vec2 c = city.bounds.center();
    m.x0 = c.x - float(size) * metresPerPx * 0.5f;
    m.z0 = c.y - float(size) * metresPerPx * 0.5f;
    m.rgba.assign(size_t(size) * size_t(size) * 4, 0);

    // heights at pixel centres with a one-pixel apron for the slopes; 7 octaves: the last two are below a pixel
    const int W = size + 2;
    std::vector<float> hgt(size_t(W) * size_t(W));
    auto heights = [&](int b, int e) {
        for (int j = b; j < e; ++j)
            for (int i = 0; i < W; ++i)
                hgt[size_t(j) * size_t(W) + size_t(i)] =
                    hf.height(m.x0 + (float(i) - 0.5f) * metresPerPx, m.z0 + (float(j) - 0.5f) * metresPerPx, 7);
    };
    if (jobs) jobs->parallelFor(W, 8, heights);
    else heights(0, W);
    auto H = [&](int i, int j) { return hgt[size_t(j + 1) * size_t(W) + size_t(i + 1)]; };

    // aged survey sheet: ochre lowland to pale upland, hillshade lit from the north-west, 10 m contours
    const Rgb low{186, 166, 118}, high{226, 212, 176}, shallow{126, 142, 128}, deep{76, 94, 94}, shore{60, 66, 58};
    const float lx = -0.55f, ly = 0.75f, lz = -0.55f;  // towards the light (north-west = -x, -z, above)
    const float ll = std::sqrt(lx * lx + ly * ly + lz * lz);
    auto shade = [&](int b, int e) {
        for (int j = b; j < e; ++j)
            for (int i = 0; i < size; ++i) {
                const float h = H(i, j);
                uint8_t* p = &m.rgba[(size_t(j) * size_t(size) + size_t(i)) * 4];
                if (h < Heightfield::SEA_LEVEL) {
                    Rgb col = mix(shallow, deep, std::clamp((Heightfield::SEA_LEVEL - h) / 12.0f, 0.0f, 1.0f));
                    const bool coast = H(i - 1, j) >= Heightfield::SEA_LEVEL || H(i + 1, j) >= Heightfield::SEA_LEVEL ||
                                       H(i, j - 1) >= Heightfield::SEA_LEVEL || H(i, j + 1) >= Heightfield::SEA_LEVEL;
                    put(p, coast ? shore : col, 255);
                    continue;
                }
                const float gx = (H(i + 1, j) - H(i - 1, j)) / (2 * metresPerPx);
                const float gz = (H(i, j + 1) - H(i, j - 1)) / (2 * metresPerPx);
                const float nl = std::sqrt(gx * gx + 1 + gz * gz);
                const float lit = (-gx * lx + ly - gz * lz) / (nl * ll) / (ly / ll);  // 1 on flat ground
                Rgb col = mix(low, high, std::clamp(h / 90.0f, 0.0f, 1.0f)) * std::clamp(0.45f + 0.55f * lit, 0.4f, 1.15f);
                const int band = int(std::floor(h / 10.0f));
                if (int(std::floor(H(i + 1, j) / 10.0f)) != band || int(std::floor(H(i, j + 1) / 10.0f)) != band)
                    col = col * (band % 5 == 0 ? 0.68f : 0.84f);  // every fifth contour (50 m) inked heavier
                put(p, col, 255);
            }
    };
    if (jobs) jobs->parallelFor(size, 16, shade);
    else shade(0, size);

    // the district: paved ground, streets, plaza, footprints, wall
    if (city.bounds.width() > 0) {
        const Rgb paving{204, 188, 148}, street{236, 224, 190}, plaza{228, 212, 172}, ink{62, 46, 30};
        fillRect(m, city.bounds, paving);
        for (const CityStreet& s : city.streets) fillRect(m, s.r, street);
        footprint(m, city.plaza, plaza, Rgb{150, 128, 94}, 0.6f);
        fillRect(m, city.dungeonSite.area, Rgb{176, 152, 112});  // the pumping-station yard
        for (const CityBuilding& b : city.buildings) {
            const Rgb fill = b.kind == BuildingKind::Factory ? Rgb{100, 80, 58} : b.kind == BuildingKind::Gatehouse ? Rgb{88, 70, 50}
                                                                                                                  : Rgb{132, 104, 74};
            footprint(m, b.r, fill, ink, 0.7f);
        }
        for (const Rect& w : city.walls) fillRect(m, w, ink);
    }
    return m;
}

MapImage bakeAuthoredWorldMap(const mm::MeshCollisionBvh& col, const Rect& bounds, JobSystem* jobs, int maxSize) {
    MapImage m;
    m.metresPerPx = std::max({bounds.width(), bounds.depth(), 1.0f}) / float(maxSize);
    m.w = std::clamp(int(std::ceil(bounds.width() / m.metresPerPx)), 1, maxSize);
    m.h = std::clamp(int(std::ceil(bounds.depth() / m.metresPerPx)), 1, maxSize);
    m.x0 = bounds.x0, m.z0 = bounds.z0;
    m.rgba.resize(size_t(m.w) * size_t(m.h) * 4);
    const mm::TerrainGrid* terrain = col.terrain();
    const int W = m.w + 2, Hn = m.h + 2;
    std::vector<float> ground(size_t(W) * size_t(Hn), 0.0f), top(size_t(W) * size_t(Hn), -1e30f);
    auto sample = [&](int b, int e) {
        for (int j = b; j < e; ++j)
            for (int i = 0; i < W; ++i) {
                const float x = m.x0 + (float(i) - 0.5f) * m.metresPerPx, z = m.z0 + (float(j) - 0.5f) * m.metresPerPx;
                float ty = 0.0f;
                if (terrain) terrain->height(x, z, ty);
                ground[size_t(j) * size_t(W) + size_t(i)] = ty;
                float hy = 0.0f;
                if (col.groundHeight(x, z, ty + 60.0f, 0.0f, hy)) top[size_t(j) * size_t(W) + size_t(i)] = hy;
            }
    };
    if (jobs) jobs->parallelFor(Hn, 8, sample);
    else sample(0, Hn);
    auto G = [&](int i, int j) { return ground[size_t(j + 1) * size_t(W) + size_t(i + 1)]; };
    auto T = [&](int i, int j) { return top[size_t(j + 1) * size_t(W) + size_t(i + 1)]; };
    float lo = 1e30f, hi = -1e30f;
    for (float g : ground) lo = std::min(lo, g), hi = std::max(hi, g);
    const float range = std::max(hi - lo, 1.0f);
    const Rgb low{150, 150, 104}, high{214, 204, 172}, street{236, 224, 190}, roof{118, 90, 64}, ink{62, 46, 30};
    const float lx = -0.55f, ly = 0.75f, lz = -0.55f;
    const float ll = std::sqrt(lx * lx + ly * ly + lz * lz);
    auto shade = [&](int b, int e) {
        for (int j = b; j < e; ++j)
            for (int i = 0; i < m.w; ++i) {
                uint8_t* p = &m.rgba[(size_t(j) * size_t(m.w) + size_t(i)) * 4];
                const float g = G(i, j), t = T(i, j);
                if (t > g + 2.0f) {
                    const bool edge = T(i - 1, j) <= G(i - 1, j) + 2.0f || T(i + 1, j) <= G(i + 1, j) + 2.0f ||
                                      T(i, j - 1) <= G(i, j - 1) + 2.0f || T(i, j + 1) <= G(i, j + 1) + 2.0f;
                    put(p, edge ? ink : roof, 255);
                    continue;
                }
                if (t > g + 0.01f) {
                    put(p, street, 255);
                    continue;
                }
                const float gx = (G(i + 1, j) - G(i - 1, j)) / (2 * m.metresPerPx);
                const float gz = (G(i, j + 1) - G(i, j - 1)) / (2 * m.metresPerPx);
                const float nl = std::sqrt(gx * gx + 1 + gz * gz);
                const float lit = (-gx * lx + ly - gz * lz) / (nl * ll) / (ly / ll);
                Rgb c = mix(low, high, std::clamp((g - lo) / range, 0.0f, 1.0f)) * std::clamp(0.45f + 0.55f * lit, 0.4f, 1.15f);
                const int band = int(std::floor(g / 10.0f));
                if (int(std::floor(G(i + 1, j) / 10.0f)) != band || int(std::floor(G(i, j + 1) / 10.0f)) != band)
                    c = c * (band % 5 == 0 ? 0.7f : 0.86f);
                put(p, c, 255);
            }
    };
    if (jobs) jobs->parallelFor(m.h, 16, shade);
    else shade(0, m.h);
    return m;
}

// ------------------------------------------------------------------ undercity

int mapRoomAt(const DungeonLayout& d, float x, float z) {
    int pool = -1;
    for (size_t r = 0; r < d.rooms.size(); ++r) {
        if (!d.rooms[r].r.contains(x, z)) continue;
        if (d.rooms[r].kind != RoomKind::Pool) return int(r);
        if (pool < 0) pool = int(r);
    }
    return pool;
}

MapImage bakeDungeonMap(const DungeonLayout& d, int maxSize) {
    MapImage m;
    const float pad = 6;
    const Rect b{d.bounds.x0 - pad, d.bounds.z0 - pad, d.bounds.x1 + pad, d.bounds.z1 + pad};
    m.metresPerPx = std::max({b.width(), b.depth(), 1.0f}) / float(maxSize);
    m.w = std::clamp(int(std::ceil(b.width() / m.metresPerPx)), 1, maxSize);
    m.h = std::clamp(int(std::ceil(b.depth() / m.metresPerPx)), 1, maxSize);
    m.x0 = b.x0, m.z0 = b.z0;
    m.rooms = int(d.rooms.size());
    m.rgba.assign(size_t(m.w) * size_t(m.h) * 4, 0);

    std::vector<int16_t> id(size_t(m.w) * size_t(m.h), -1);
    for (int j = 0; j < m.h; ++j)
        for (int i = 0; i < m.w; ++i) {
            const float x = m.x0 + (float(i) + 0.5f) * m.metresPerPx, z = m.z0 + (float(j) + 0.5f) * m.metresPerPx;
            id[size_t(j) * size_t(m.w) + size_t(i)] = int16_t(mapRoomAt(d, x, z));
        }
    auto idAt = [&](int i, int j) { return i < 0 || j < 0 || i >= m.w || j >= m.h ? -1 : int(id[size_t(j) * size_t(m.w) + size_t(i)]); };

    // dark glass with a faint 5 m survey grid; floors dim green, the boss hall dim amber; phosphor outlines
    const Rgb rock{14, 18, 16}, grid{22, 34, 26}, floor{34, 54, 40}, tunnel{28, 44, 34}, hall{58, 44, 24};
    const Rgb phosphor{110, 224, 140}, amber{236, 172, 72}, pillar{12, 16, 14}, toxic{52, 86, 22};
    const int gridPx = std::max(1, int(std::lround(5.0f / m.metresPerPx)));
    for (int j = 0; j < m.h; ++j)
        for (int i = 0; i < m.w; ++i) {
            const int r = idAt(i, j);
            uint8_t* p = &m.rgba[(size_t(j) * size_t(m.w) + size_t(i)) * 4];
            if (r < 0) {
                put(p, i % gridPx == 0 || j % gridPx == 0 ? grid : rock, 0);
                continue;
            }
            const RoomKind k = d.rooms[size_t(r)].kind;
            if (k == RoomKind::Pool) {
                put(p, toxic, uint8_t(std::min(r + 1, 255)));
                continue;
            }
            const bool edge = idAt(i - 1, j) < 0 || idAt(i + 1, j) < 0 || idAt(i, j - 1) < 0 || idAt(i, j + 1) < 0;
            const Rgb fill = k == RoomKind::BossArena ? hall : k == RoomKind::Corridor ? tunnel : floor;
            put(p, edge ? (k == RoomKind::BossArena ? amber : phosphor) : fill, uint8_t(std::min(r + 1, 255)));
        }
    // columns and boilers as dark blots (alpha keeps the room id)
    for (const Prop& pr : d.props) {
        if (pr.kind != PropKind::Pillar && pr.kind != PropKind::Boiler && pr.kind != PropKind::ReactorColumn) continue;
        const float rad = std::max(pr.size.x, pr.size.z) * 0.5f;
        const Rect r{pr.pos.x - rad, pr.pos.z - rad, pr.pos.x + rad, pr.pos.z + rad};
        const int i0 = std::max(0, int((r.x0 - m.x0) / m.metresPerPx)), i1 = std::min(m.w - 1, int((r.x1 - m.x0) / m.metresPerPx));
        const int j0 = std::max(0, int((r.z0 - m.z0) / m.metresPerPx)), j1 = std::min(m.h - 1, int((r.z1 - m.z0) / m.metresPerPx));
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i) {
                const float x = m.x0 + (float(i) + 0.5f) * m.metresPerPx - pr.pos.x, z = m.z0 + (float(j) + 0.5f) * m.metresPerPx - pr.pos.z;
                if (x * x + z * z > rad * rad || idAt(i, j) < 0) continue;
                uint8_t* p = &m.rgba[(size_t(j) * size_t(m.w) + size_t(i)) * 4];
                put(p, pillar, p[3]);
            }
    }
    return m;
}

bool revealRooms(const DungeonLayout& d, Vec2 pos, float reach, RoomsSeen& seen) {
    bool changed = false;
    const size_t n = std::min(d.rooms.size(), size_t(MAP_MAX_ROOMS));
    for (size_t i = 0; i < n; ++i)
        if (seen[i] == 0.0f && distToRect(d.rooms[i].r, pos) <= reach) {
            seen[i] = 1.0f;
            changed = true;
        }
    return changed;
}

int bossRoom(const DungeonLayout& d) {
    const int finalHall = mapRoomAt(d, d.bossPos.x, d.bossPos.y);
    if (finalHall >= 0) return finalHall;
    for (size_t i = 0; i < d.rooms.size(); ++i)
        if (d.rooms[i].kind == RoomKind::BossArena) return int(i);
    return -1;
}

// ------------------------------------------------------------------ view transform

MapView makeMapView(Vec2 centre, float cameraYaw, bool northUp, float radiusMetres, float radiusPx) {
    MapView v;
    v.centre = centre;
    if (!northUp) {
        v.fwd = {-std::sin(cameraYaw), -std::cos(cameraYaw)};  // Game::update's camera ground forward
        v.right = {-v.fwd.y, v.fwd.x};
    }
    v.radiusPx = radiusPx;
    v.pxPerMetre = radiusPx / std::max(radiusMetres, 1e-3f);
    return v;
}

MapView fitMapView(const Rect& bounds, float w, float h) {
    MapView v;
    v.centre = bounds.center();
    v.pxPerMetre = std::min(w / std::max(bounds.width(), 1.0f), h / std::max(bounds.depth(), 1.0f));
    v.radiusPx = length(Vec2{bounds.width(), bounds.depth()}) * 0.5f * v.pxPerMetre;
    return v;
}

Vec2 worldToMap(const MapView& v, Vec2 world) {
    const Vec2 d = world - v.centre;
    return {dot(d, v.right) * v.pxPerMetre, -dot(d, v.fwd) * v.pxPerMetre};
}

Vec2 mapToWorld(const MapView& v, Vec2 px) { return v.centre + v.right * (px.x / v.pxPerMetre) + v.fwd * (-px.y / v.pxPerMetre); }

Vec2 worldDirToMap(const MapView& v, Vec2 dir) { return {dot(dir, v.right) * v.pxPerMetre, -dot(dir, v.fwd) * v.pxPerMetre}; }

float mapSpriteRotation(Vec2 screenDir) { return std::atan2(screenDir.x, -screenDir.y); }

Vec2 clampToRim(Vec2 px, float rimPx, bool& clamped) {
    const float l = length(px);
    clamped = l > rimPx;
    return clamped ? px * (rimPx / l) : px;
}

MinimapLayout minimapLayout(float s, int screenW) {
    MinimapLayout l;
    l.radius = 52 * s;
    l.bezel = 5 * s;
    const float margin = 12 * s;
    l.cx = float(screenW) - margin - l.bezel - l.radius;
    l.cy = margin + l.bezel + l.radius;
    l.bottom = l.cy + l.radius + l.bezel;
    return l;
}

ArenaView makeArenaView(const Rect& arena, float x, float y, float w, float h, float margin) {
    ArenaView v;
    const float scale = std::min((w - 2 * margin) / std::max(arena.width(), 0.01f), (h - 2 * margin) / std::max(arena.depth(), 0.01f));
    v.pxPerMetre = scale;
    v.x0 = arena.x0;
    v.z0 = arena.z0;
    v.left = x + (w - arena.width() * scale) / 2;
    v.bottom = y + (h + arena.depth() * scale) / 2;
    return v;
}

bool arenaPanelRect(const ArenaView& v, const Rect& clip, const Rect& r, float& x, float& y, float& w, float& h) {
    const float x0 = std::max(r.x0, clip.x0), x1 = std::min(r.x1, clip.x1);
    const float z0 = std::max(r.z0, clip.z0), z1 = std::min(r.z1, clip.z1);
    if (x1 <= x0 || z1 <= z0) return false;
    const Vec2 topLeft = v.toPanel({x0, z1});
    x = topLeft.x, y = topLeft.y;
    w = (x1 - x0) * v.pxPerMetre, h = (z1 - z0) * v.pxPerMetre;
    return true;
}

// ------------------------------------------------------------------ the player's own pins

int MapPins::nearest(Vec2 at, float reach) const {
    int best = -1;
    for (size_t i = 0; i < pins_.size(); ++i)
        if (const float d = length(pins_[i].at - at); d <= reach) best = int(i), reach = d;
    return best;
}

void MapPins::click(Vec2 at, float reach) {
    if (const int i = nearest(at, reach); i >= 0) {
        uint8_t& colour = pins_[size_t(i)].colour;
        colour = uint8_t((colour + 1) % COLOURS);
        return;
    }
    if (pins_.size() >= MOST) return;
    pins_.push_back({at, next_});
    next_ = uint8_t((next_ + 1) % COLOURS);
}

void MapPins::restore(const std::vector<MapPin>& saved) {
    pins_.assign(saved.begin(), saved.begin() + std::ptrdiff_t(std::min(saved.size(), MOST)));
    for (MapPin& pin : pins_) pin.colour = uint8_t(pin.colour % COLOURS);
    next_ = pins_.empty() ? uint8_t(0) : uint8_t((pins_.back().colour + 1) % COLOURS);
}

bool MapPins::remove(Vec2 at, float reach) {
    const int i = nearest(at, reach);
    if (i < 0) return false;
    pins_.erase(pins_.begin() + i);
    return true;
}

// ------------------------------------------------------------------ markers

void selectActorMarkers(const MapView& v, const std::vector<Actor>& actors, int playerId, bool inInstance, MapMarkers& out) {
    const float rim = v.radiusPx * 0.93f;
    for (const Actor& a : actors) {  // hostiles first: party members are drawn on top
        if (a.faction != Faction::Hostile || !a.alive() || a.instance != inInstance || a.external || a.enemy.hidden()) continue;
        const Vec2 w{a.anim.pos.x, a.anim.pos.z};
        const bool engaged = a.engaged || a.ai == Actor::Ai::Chase || a.ai == Actor::Ai::Strafe;
        const MapMarkerKind kind = a.kind == EnemyKind::Boss ? MapMarkerKind::Boss : engaged ? MapMarkerKind::Engaged : MapMarkerKind::Hostile;
        bool clamped = false;
        const Vec2 px = clampToRim(worldToMap(v, w), rim, clamped);
        if (!engaged && (clamped || length(w - v.centre) > MAP_RADAR_RANGE)) continue;
        if (!out.push({px, kind, 0, clamped, false})) return;
    }
    for (const Actor& a : actors) {
        if (a.slot < 0 || a.id == playerId || a.external) continue;
        bool clamped = false;
        const Vec2 px = clampToRim(worldToMap(v, {a.anim.pos.x, a.anim.pos.z}), rim, clamped);
        if (!out.push({px, MapMarkerKind::Party, uint8_t(classDef(a.cls).role), clamped, !a.alive()})) return;
    }
}

void selectVendorMarkers(const MapView& v, const std::vector<Npc>& npcs, MapMarkers& out) {
    const float rim = v.radiusPx * 0.93f;
    for (const Npc& n : npcs) {
        if (n.role != NpcRole::Vendor || n.hidden) continue;
        const Vec2 px = worldToMap(v, n.pos);
        if (dot(px, px) > rim * rim) continue;
        if (!out.push({px, MapMarkerKind::Vendor, 0, false, false})) return;
    }
}

void addPoiMarker(const MapView& v, Vec2 world, MapMarkerKind kind, bool rim, MapMarkers& out, uint8_t role) {
    bool clamped = false;
    const Vec2 px = clampToRim(worldToMap(v, world), v.radiusPx * 0.93f, clamped);
    if (clamped && !rim) return;
    out.push({px, kind, role, clamped, false});
}

}  // namespace game
