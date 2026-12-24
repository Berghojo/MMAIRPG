#include "game/minimap.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

#include "engine/core/jobs.hpp"
#include "engine/core/math.hpp"
#include "engine/world/mesh_collision.hpp"
#include "game/content/city.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/raid_escape.hpp"
#include "game/sim/world_sim.hpp"
#include "game/ui/hud_kit.hpp"

namespace game {
using namespace mm;

namespace {

const char* MAP_VS = R"(#version 450 core
layout(location = 0) in vec2 a_corner;
uniform vec4 u_rect;      // centre xy and half size z, in pixels (origin top left)
uniform vec2 u_viewport;
out vec2 v_p;             // pixels from the map centre, +y down
void main() {
  v_p = (a_corner * 2.0 - 1.0) * u_rect.z;
  vec2 px = u_rect.xy + v_p;
  gl_Position = vec4(px.x / u_viewport.x * 2.0 - 1.0, 1.0 - px.y / u_viewport.y * 2.0, 0.0, 1.0);
})";

// Map disc + brass bezel in one pass. The world point under a pixel is centre + (right * x - fwd * y) * metres
// per pixel, i.e. the inverse of game::worldToMap (keep both in sync).
const char* MAP_FS = R"(#version 450 core
uniform sampler2D u_map;
uniform vec2 u_centre;    // world xz under the map centre
uniform vec4 u_axes;      // world directions shown right (xy) and up (zw)
uniform float u_mPerPx;   // metres per screen pixel
uniform vec4 u_tex;       // layer origin xz, 1 / extent xz (metres)
uniform float u_radius;   // map disc radius (px)
uniform float u_bezel;    // brass ring width (px)
uniform int u_mode;       // 0 open world (survey paper), 1 Undercity (dark glass, fog of war)
uniform vec4 u_seen[16];  // Undercity: one flag per room (alpha of the layer = room index + 1)
in vec2 v_p;
out vec4 o_color;

float hash(vec2 p) {  // sin-free (stays stable for world coordinates in the thousands)
  vec3 q = fract(vec3(p.xyx) * 0.1031);
  q += dot(q, q.yzx + 33.33);
  return fract((q.x + q.y) * q.z);
}

vec3 mapColour(vec2 world) {
  vec2 uv = (world - u_tex.xy) * u_tex.zw;
  bool inside = all(greaterThanEqual(uv, vec2(0.0))) && all(lessThanEqual(uv, vec2(1.0)));
  if (u_mode == 0) {
    if (inside) return texture(u_map, uv).rgb;
    float hatch = step(0.86, fract((world.x + world.y) * 0.125));  // uncharted: blank sheet, diagonal hatching
    return vec3(0.70, 0.63, 0.49) * (1.0 - 0.14 * hatch);
  }
  vec3 rock = vec3(0.055, 0.07, 0.063);
  if (!inside) return rock;
  ivec2 size = textureSize(u_map, 0);
  vec4 t = texelFetch(u_map, clamp(ivec2(floor(uv * vec2(size))), ivec2(0), size - 1), 0);  // nearest: room ids must not blend
  int room = int(t.a * 255.0 + 0.5) - 1;
  if (room >= 0 && room < 64 && u_seen[room >> 2][room & 3] < 0.5) return rock;
  return t.rgb;
}

void main() {
  float r = length(v_p);
  float outer = u_radius + u_bezel;
  if (r > outer + 1.0) discard;
  vec2 world = u_centre + (u_axes.xy * v_p.x - u_axes.zw * v_p.y) * u_mPerPx;
  vec3 c = mapColour(world);
  float k = r / u_radius;
  if (u_mode == 0) {  // aged paper: grain that turns with the sheet, burnt rim
    c *= 1.0 + 0.06 * (hash(floor(world * 2.0)) - 0.5);
    float burn = smoothstep(0.6, 1.0, k);
    c = mix(c, c * vec3(0.62, 0.52, 0.40), burn);
    float ring = 1.0 - smoothstep(0.0, 1.2, abs(r - u_radius * 0.5));
    c = mix(c, vec3(0.35, 0.26, 0.16), ring * 0.22);
  } else {  // dark glass: phosphor scanlines, faint centre glow, glint
    c *= 0.9 + 0.1 * step(0.5, fract(v_p.y * 0.5));
    c += vec3(0.0, 0.03, 0.015) * (1.0 - smoothstep(0.0, 1.0, k));
    float ring = 1.0 - smoothstep(0.0, 1.2, abs(r - u_radius * 0.5));
    c = mix(c, vec3(0.25, 0.65, 0.40), ring * 0.18);
    c = mix(c, c * 0.5, smoothstep(0.7, 1.0, k));
    c += vec3(0.06) * smoothstep(0.35, 0.0, length(v_p / u_radius - vec2(-0.42, -0.5)));
  }
  c *= mix(1.0, 0.55, smoothstep(u_radius - u_bezel * 0.9, u_radius, r));  // the bezel's shadow on the map

  // brass bezel: rounded profile lit from the top left, a little verdigris, eight rivets
  vec2 n = v_p / max(r, 1e-3);
  float t = clamp((r - u_radius) / u_bezel, 0.0, 1.0);
  vec2 hn = -n * cos(t * 3.14159265);  // inner half faces the centre, outer half faces out
  vec2 light = vec2(-0.6, -0.8);
  float lit = 0.62 + 0.55 * dot(hn, light);
  float ang = atan(n.y, n.x);
  vec3 brass = vec3(0.70, 0.53, 0.27);
  brass = mix(brass, vec3(0.38, 0.45, 0.33), 0.18 * smoothstep(0.3, 1.0, 0.5 + 0.5 * sin(ang * 3.0 + 1.3) * sin(ang * 7.0)));
  vec3 bez = brass * lit + vec3(0.25, 0.2, 0.12) * pow(max(dot(hn, light), 0.0), 8.0);
  float step8 = 3.14159265 / 4.0;
  float ra = floor((ang - step8 * 0.5) / step8 + 0.5) * step8 + step8 * 0.5;
  vec2 rp = vec2(cos(ra), sin(ra)) * (u_radius + u_bezel * 0.5);
  float rr = u_bezel * 0.24;
  vec2 dq = (v_p - rp) / max(rr, 1e-3);
  float rivet = 1.0 - smoothstep(0.8, 1.0, length(dq));
  bez = mix(bez, vec3(0.42, 0.31, 0.15) * (0.8 + 0.7 * max(dot(dq, light), 0.0)), rivet);
  float lip = max(1.0 - smoothstep(0.0, 1.0, abs(r - u_radius)), 1.0 - smoothstep(0.0, 1.0, abs(r - outer + 0.5)));
  bez *= 1.0 - 0.6 * lip;

  float onMap = 1.0 - smoothstep(u_radius - 0.5, u_radius + 0.5, r);
  o_color = vec4(mix(bez, c, onMap), 1.0 - smoothstep(outer - 0.5, outer + 0.5, r));
})";

// ---- marker icons: white shapes with a dark outline (tinted by the sprite colour), 32 px cells
enum Icon { ARROW, DOT, DIAMOND, RING, SQUARE, ICONS };
constexpr int CELL = 32;

float sdPolygon(Vec2 p, const Vec2* v, int n) {
    float d = dot(p - v[0], p - v[0]), sgn = 1;
    for (int i = 0, j = n - 1; i < n; j = i, ++i) {
        const Vec2 e = v[j] - v[i], w = p - v[i];
        const Vec2 b = w - e * std::clamp(dot(w, e) / dot(e, e), 0.0f, 1.0f);
        d = std::min(d, dot(b, b));
        const bool c1 = p.y >= v[i].y, c2 = p.y < v[j].y, c3 = e.x * w.y > e.y * w.x;
        if ((c1 && c2 && c3) || (!c1 && !c2 && !c3)) sgn = -sgn;
    }
    return sgn * std::sqrt(d);
}

float iconDistance(int icon, Vec2 p) {  // p in [-1, 1], +y down; < 0 inside
    switch (icon) {
        case ARROW: {
            static const Vec2 v[4] = {{0, -0.95f}, {0.74f, 0.86f}, {0, 0.42f}, {-0.74f, 0.86f}};
            return sdPolygon(p, v, 4);
        }
        case DOT: return length(p) - 0.8f;
        case DIAMOND: return (std::abs(p.x) + std::abs(p.y) - 0.92f) * 0.7071f;
        case RING: return std::abs(length(p) - 0.62f) - 0.26f;
        default: return std::max(std::abs(p.x), std::abs(p.y)) - 0.7f;
    }
}

std::vector<uint8_t> bakeIcons() {
    std::vector<uint8_t> px(size_t(ICONS * CELL) * CELL * 4);
    const float perUnit = CELL * 0.5f, outline = 0.2f;
    for (int icon = 0; icon < ICONS; ++icon)
        for (int y = 0; y < CELL; ++y)
            for (int x = 0; x < CELL; ++x) {
                const Vec2 p{(float(x) + 0.5f) / perUnit - 1.0f, (float(y) + 0.5f) / perUnit - 1.0f};
                const float d = iconDistance(icon, p);
                const float a = std::clamp(0.5f - d * perUnit, 0.0f, 1.0f);
                const float ink = std::clamp((d + outline) * perUnit + 0.5f, 0.0f, 1.0f);  // 1 in the outline band
                uint8_t* o = &px[(size_t(y) * size_t(ICONS * CELL) + size_t(icon * CELL + x)) * 4];
                o[0] = o[1] = o[2] = uint8_t(255.0f * (1.0f - ink) + 0.5f);
                o[3] = uint8_t(255.0f * a + 0.5f);
            }
    return px;
}

UvRect iconUv(int icon) {
    const float u = 1.0f / float(ICONS);
    return {float(icon) * u, 0, float(icon + 1) * u, 1};
}

}  // namespace

Minimap::Layer Minimap::upload(MapImage& img, TexFilter filter) {
    Layer l;
    l.tex = std::make_unique<Texture>(img.w, img.h, TexFormat::RGBA8, filter, img.rgba.data());
    l.x0 = img.x0, l.z0 = img.z0;
    l.extentX = float(img.w) * img.metresPerPx, l.extentZ = float(img.h) * img.metresPerPx;
    std::vector<uint8_t>().swap(img.rgba);  // the GPU copy is all we need
    return l;
}

Minimap::Minimap(JobSystem& jobs, const Heightfield& hf, const CityPlan& city, const DungeonLayout& dungeon, gl::GLuint quad,
                 const MeshCollisionBvh* authoredCol, Vec2)
    : dungeon_(dungeon), shader_(MAP_VS, MAP_FS, "minimap") {
    const auto t0 = std::chrono::steady_clock::now();
    MapImage world = (authoredCol && !authoredCol->empty())
                         ? bakeAuthoredWorldMap(*authoredCol, city.bounds, &jobs)
                         : bakeWorldMap(hf, city, &jobs);
    MapImage works = bakeDungeonMap(dungeon);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    world_ = upload(world, TexFilter::Linear);
    works_ = upload(works, TexFilter::Nearest);
    const std::vector<uint8_t> icons = bakeIcons();
    icons_ = std::make_unique<Texture>(ICONS * CELL, CELL, TexFormat::RGBA8, TexFilter::Linear, icons.data());
    bossRoom_ = bossRoom(dungeon);
    gl::GenVertexArrays(1, &vao_);
    gl::BindVertexArray(vao_);
    bindUnitQuad(quad);
    gl::BindVertexArray(0);
    std::printf("Karte: Oberwelt %dx%d (%.2f m/px), Tiefe %dx%d, gebacken in %.0f ms\n", world_.tex->width(), world_.tex->height(),
                double(world_.extentX / float(world_.tex->width())), works_.tex->width(), works_.tex->height(), ms);
}

Minimap::~Minimap() {
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
}

namespace {
void addDistrictMarkers(const MapView& v, const WorldSim& sim, MapMarkers& out) {
    const DistrictDef* def = sim.district();
    if (!def) return;
    const DistrictStatus& s = sim.districts()->status(def->map);
    for (size_t i = 0; i < def->structures.size(); ++i) {
        const StructureState state = s.structures[i].state();
        if (state == StructureState::Rebuilding) addPoiMarker(v, def->structures[i].at, MapMarkerKind::Site, false, out);
        else if (state == StructureState::Heavy || state == StructureState::Destroyed) addPoiMarker(v, def->structures[i].at, MapMarkerKind::Ruin, false, out);
    }
    if (!sim.colossusFights()) return;
    const ColossalDef& c = def->colossus;
    addPoiMarker(v, sim.colossus().at, MapMarkerKind::Boss, true, out);
    RouteProgress route = sim.colossalRoute();
    if (!sim.colossusAtGoal()) addPoiMarker(v, c.route.nodes[size_t(c.route.goal)].at, MapMarkerKind::Goal, true, out);
    for (const int next : BossNavigationController(c.route, route).ahead())
        if (next != c.route.goal) addPoiMarker(v, c.route.nodes[size_t(next)].at, MapMarkerKind::Next, true, out);
    for (size_t i = 0; i < c.parts.size(); ++i)
        if (s.encounter.parts[i].health > 0) addPoiMarker(v, sim.colossalPartAt(i), c.parts[i].role == PartRole::Device ? MapMarkerKind::Device : MapMarkerKind::Shrine, true, out);
}
}  // namespace

void Minimap::draw(const hud::Kit& K, int w, int h, float cameraYaw, const WorldSim& sim, const NpcSim* npcs) {
    SpriteBatch& batch = K.b;
    const float s = K.u * 2;  // the map's layout unit (2 at 1080p)
    if (sim.actors().empty()) return;
    const MinimapLayout L = minimapLayout(s, w);
    const bool inside = sim.run().active;
    const Actor& p = sim.actors()[0];  // WorldSim::player()
    const Vec2 me{p.anim.pos.x, p.anim.pos.z};
    const MapView v = makeMapView(me, cameraYaw, northUp_, inside ? 45.0f : 70.0f, L.radius);

    // fog of war: a fresh run starts dark; rooms appear as the player comes within a few metres of them
    if (inside && !wasInside_) seen_.fill(0.0f);
    wasInside_ = inside;
    if (inside) revealRooms(dungeon_, me, 3.0f, seen_);

    // ---- the map disc: one quad, everything else in the fragment shader
    batch.flush();
    const Layer& layer = inside ? works_ : world_;
    shader_.use()
        .setVec4("u_rect", L.cx, L.cy, L.radius + L.bezel + 2.0f, 0.0f)
        .setVec2("u_viewport", float(w), float(h))
        .setVec2("u_centre", me.x, me.y)
        .setVec4("u_axes", v.right.x, v.right.y, v.fwd.x, v.fwd.y)
        .setFloat("u_mPerPx", 1.0f / v.pxPerMetre)
        .setVec4("u_tex", layer.x0, layer.z0, 1.0f / layer.extentX, 1.0f / layer.extentZ)
        .setFloat("u_radius", L.radius)
        .setFloat("u_bezel", L.bezel)
        .setInt("u_mode", inside ? 1 : 0)
        .setVec4Array("u_seen", seen_.data(), MAP_MAX_ROOMS / 4)
        .setInt("u_map", 0);
    layer.tex->bind(0);
    setBlend(BlendMode::Alpha);
    gl::BindVertexArray(vao_);
    gl::DrawArrays(gl::TRIANGLE_STRIP, 0, 4);
    gl::BindVertexArray(0);
    gpuStats.drawCalls++;
    gpuStats.triangles += 2;

    // ---- markers (fixed-size list, sprite batch)
    markers_.clear();
    if (!inside) {
        addPoiMarker(v, dungeon_.portal, MapMarkerKind::Lift, true, markers_);  // the lift headframe = dungeon entrance
        if (npcs) selectVendorMarkers(v, npcs->npcs(), markers_);
    } else {
        addPoiMarker(v, dungeon_.entrance, MapMarkerKind::Lift, false, markers_);  // the lift cage back up
        const InstanceRun& run = sim.run();
        if (bossRoom_ >= 0 && (bossRoom_ >= MAP_MAX_ROOMS || seen_[size_t(bossRoom_)] > 0 || run.bossEngaged) && !run.bossDead)
            addPoiMarker(v, dungeon_.rooms[size_t(bossRoom_)].r.center(), MapMarkerKind::BossRoom, true, markers_);
    }
    if (!inside)
        for (const WorldEvent& e : sim.worldEvents()) addPoiMarker(v, sim.eventFocus(e), MapMarkerKind::Event, true, markers_);
    if (!inside) addDistrictMarkers(v, sim, markers_);
    selectActorMarkers(v, sim.actors(), p.id, inside, markers_);

    auto icon = [&](int which, Vec2 px, float size, uint32_t colour, float rot = 0) {
        batch.draw(*icons_, double(L.cx + px.x), double(L.cy + px.y), size, size, iconUv(which), colour, rot);
    };
    auto roleColour = [](uint8_t r) {  // damage in amber, not red: red is for hostiles
        return r == uint8_t(PartyRole::Tank) ? packColor(120, 175, 240) : r == uint8_t(PartyRole::Healer) ? packColor(110, 230, 140)
                                                                                                         : packColor(240, 190, 90);
    };
    for (int i = 0; i < markers_.count; ++i) {
        const MapMarker& m = markers_.items[size_t(i)];
        switch (m.kind) {
            case MapMarkerKind::Lift: icon(SQUARE, m.px, 8 * s, packColor(240, 175, 80)); break;
            case MapMarkerKind::BossRoom: icon(DIAMOND, m.px, 10 * s, packColor(236, 130, 50)); break;
            case MapMarkerKind::Event: icon(DIAMOND, m.px, 11 * s, packColor(255, 205, 70)); break;
            case MapMarkerKind::Goal: icon(RING, m.px, 13 * s, packColor(245, 80, 55)); break;
            case MapMarkerKind::Next: icon(RING, m.px, 8 * s, packColor(240, 150, 60)); break;
            case MapMarkerKind::Shrine: icon(DIAMOND, m.px, 9 * s, packColor(200, 90, 240)); break;
            case MapMarkerKind::Device: icon(RING, m.px, 9 * s, packColor(90, 220, 230)); break;
            case MapMarkerKind::Ruin: icon(SQUARE, m.px, 6 * s, packColor(150, 84, 60)); break;
            case MapMarkerKind::Site: icon(SQUARE, m.px, 7 * s, packColor(236, 190, 90)); break;
            case MapMarkerKind::Vendor: icon(RING, m.px, 6 * s, packColor(240, 205, 115)); break;
            case MapMarkerKind::Hostile: icon(DOT, m.px, 4 * s, packColor(190, 60, 48)); break;
            case MapMarkerKind::Engaged: icon(DOT, m.px, 5 * s, packColor(245, 72, 50)); break;
            case MapMarkerKind::Boss: icon(DIAMOND, m.px, 8 * s, packColor(245, 80, 55)); break;
            case MapMarkerKind::Party: {
                const uint32_t c = m.dim ? packColor(120, 120, 115) : roleColour(m.role);
                if (m.onRim) icon(ARROW, m.px, 7 * s, c, mapSpriteRotation(m.px));  // points out towards the member
                else icon(DOT, m.px, 5 * s, c);
                break;
            }
        }
    }
    // the player: arrow at the centre along the facing
    const Vec2 face = worldDirToMap(v, {std::sin(p.anim.yaw), std::cos(p.anim.yaw)});
    icon(ARROW, {0, 0}, 10 * s, inside ? packColor(150, 255, 170) : packColor(60, 170, 95), mapSpriteRotation(face));

    // N on the rim: a dark brass stud with the letter
    const Vec2 north = normalize(worldDirToMap(v, {0, -1})) * (L.radius + L.bezel * 0.5f);
    const float stud = 9.5f * s;
    batch.shape(L.cx + north.x - stud / 2, L.cy + north.y - stud / 2, stud, stud,
                ShapeStyle{packColor(34, 24, 14, 245), packColor(214, 170, 96, 230), stud / 2, std::max(1.0f, s * 0.5f), 1, 0.7f});
    K.text("N", L.cx + north.x, L.cy + north.y, K.label(10, packColor(250, 224, 160)).at(Align::Center, VAlign::Middle));
}

namespace {
constexpr float ARENA_MARGIN = 8.0f;
constexpr float ARENA_TITLE_HEIGHT = 22.0f;
constexpr float ARENA_PULSE_HZ = 2.5f;

const uint32_t FLOOR_FIXED = packColor(52, 58, 62, 255);
const uint32_t FLOOR_PIECE = packColor(74, 84, 88, 255);
const uint32_t FLOOR_PENDING = packColor(226, 70, 44, 255);
const uint32_t FLOOR_HOLE = packColor(8, 8, 10, 255);
const uint32_t FLOOR_EDGE = packColor(18, 20, 22, 255);

uint32_t siteColour(RaidSite::Kind kind) {
    switch (kind) {
        case RaidSite::CoolantValve: return packColor(90, 200, 240);
        case RaidSite::ShieldZone: return packColor(120, 230, 150);
        case RaidSite::PurgeVent: return packColor(236, 194, 112);
        case RaidSite::ControlRing: return packColor(220, 140, 255);
    }
    return packColor(255, 255, 255);
}

bool siteLive(const InstanceRun& run, const RaidSite& s, size_t index) {
    switch (s.kind) {
        case RaidSite::CoolantValve: return run.overload > 0;
        case RaidSite::ControlRing: return run.ringTime > 0;
        case RaidSite::PurgeVent: return index >= size_t(RAID_MAX_SITES) || run.purgeCooldown[index] <= 0;
        case RaidSite::ShieldZone: return true;
    }
    return true;
}

uint32_t roleTint(PartyRole role) {
    return role == PartyRole::Tank ? packColor(120, 175, 240) : role == PartyRole::Healer ? packColor(110, 230, 140) : packColor(240, 190, 90);
}
}  // namespace

void Minimap::drawArena(const hud::Kit& K, const WorldSim& sim, float x, float y, float w, float h) {
    const InstanceRun& run = sim.run();
    if (!run.active || run.bossDead || run.encounter < 0 || run.encounter >= int(dungeon_.bossSites.size())) return;
    SpriteBatch& batch = K.b;
    const float u = K.u;
    const BossSite& site = dungeon_.bossSites[size_t(run.encounter)];
    K.panel(x, y, w, h, hud::GOLD);
    K.text(raidBossName(site.boss), x + 12 * u, y + 8 * u, K.label(12, hud::GOLD));
    const float titleH = ARENA_TITLE_HEIGHT * u;
    const ArenaView v = makeArenaView(site.arena, x, y + titleH, w, h - titleH, ARENA_MARGIN * u);
    const uint64_t pending = pendingSegments(sim.telegraphs());
    const float pulse = 0.55f + 0.45f * std::sin(run.elapsed * ARENA_PULSE_HZ * 2 * PI);
    float rx, ry, rw, rh;
    for (const Room& room : dungeon_.rooms) {
        if (room.kind == RoomKind::Pool || !arenaPanelRect(v, site.arena, room.r, rx, ry, rw, rh)) continue;
        const bool fallen = (run.platformsDown & segmentMask(room.segment)) != 0;
        const bool doomed = (pending & segmentMask(room.segment)) != 0;
        const uint32_t base = room.segment < 0 ? FLOOR_FIXED : FLOOR_PIECE;
        const uint32_t fill = fallen ? FLOOR_HOLE : doomed ? hud::mix(base, FLOOR_PENDING, pulse) : base;
        batch.shape(rx, ry, rw, rh, ShapeStyle{fill, FLOOR_EDGE, 0, std::max(1.0f, u)});
    }
    batch.shape(v.toPanel({site.arena.x0, site.arena.z1}).x, v.toPanel({site.arena.x0, site.arena.z1}).y, site.arena.width() * v.pxPerMetre,
                site.arena.depth() * v.pxPerMetre, ShapeStyle{0, hud::withAlpha(hud::GOLD_DEEP, 0.8f), 0, std::max(1.0f, 1.5f * u)});
    for (size_t i = 0; i < dungeon_.sites.size(); ++i) {
        const RaidSite& s = dungeon_.sites[i];
        if ((s.boss != run.encounter && s.boss >= 0) || !site.arena.contains(s.pos.x, s.pos.y)) continue;
        const Vec2 at = v.toPanel(s.pos);
        const bool live = siteLive(run, s, i);
        const float r = std::max(3.0f * u, s.radius * v.pxPerMetre);
        const uint32_t c = hud::withAlpha(siteColour(s.kind), live ? 1.0f : 0.35f);
        batch.shape(at.x - r, at.y - r, 2 * r, 2 * r, ShapeStyle{hud::withAlpha(c, 0.18f), c, r, std::max(1.0f, 1.5f * u)});
    }
    auto drawDot = [&](Vec2 world, float size, uint32_t colour) {
        const Vec2 at = v.toPanel(world);
        batch.draw(*icons_, double(at.x), double(at.y), size, size, iconUv(DOT), colour);
    };
    for (const Actor& a : sim.actors()) {
        const Vec2 at{a.anim.pos.x, a.anim.pos.z};
        if (!a.instance || !a.alive() || !site.arena.contains(at.x, at.y, -0.2f)) continue;
        if (a.faction == Faction::Player && a.slot >= 0) drawDot(at, (a.id == sim.actors()[0].id ? 9.0f : 6.0f) * u, roleTint(classDef(a.cls).role));
        else if (a.id == run.bossId) {
            const Vec2 p = v.toPanel(at);
            batch.draw(*icons_, double(p.x), double(p.y), 13 * u, 13 * u, iconUv(DIAMOND), packColor(245, 80, 55));
        } else if (a.faction == Faction::Hostile) drawDot(at, 4 * u, packColor(190, 60, 48));
    }
}

}  // namespace game
