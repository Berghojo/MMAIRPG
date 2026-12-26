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
#include "game/content/event_defs.hpp"
#include "game/content/maps.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/raid_escape.hpp"
#include "game/sim/world_sim.hpp"
#include "game/ui/hud_kit.hpp"

namespace game {
using namespace mm;

namespace {

const char* MAP_VS = R"(#version 450 core
layout(location = 0) in vec2 a_corner;
uniform vec4 u_rect;      // centre xy and half size zw, in pixels (origin top left)
uniform vec2 u_viewport;
out vec2 v_p;             // pixels from the map centre, +y down
void main() {
  v_p = (a_corner * 2.0 - 1.0) * u_rect.zw;
  vec2 px = u_rect.xy + v_p;
  gl_Position = vec4(px.x / u_viewport.x * 2.0 - 1.0, 1.0 - px.y / u_viewport.y * 2.0, 0.0, 1.0);
})";

// Map disc + thin rim in one pass. The world point under a pixel is centre + (right * x - fwd * y) * metres
// per pixel, i.e. the inverse of game::worldToMap (keep both in sync).
const char* MAP_FS = R"(#version 450 core
uniform sampler2D u_map;
uniform vec2 u_centre;    // world xz under the map centre
uniform vec4 u_axes;      // world directions shown right (xy) and up (zw)
uniform float u_mPerPx;   // metres per screen pixel
uniform vec4 u_tex;       // layer origin xz, 1 / extent xz (metres)
uniform float u_radius;   // map disc radius (px)
uniform float u_bezel;    // rim width (px)
uniform int u_mode;       // 0 open world (survey paper), 1 Undercity (dark glass, fog of war), 2 whole district (square sheet)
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
  if (u_mode != 1) {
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
  if (u_mode == 2) {
    vec3 sheet = vec3(0.0);
    for (int i = 0; i < 4; ++i) {  // the sheet is shrunk: four taps per pixel keep the outlines calm
      vec2 q = v_p + vec2(i & 1, i >> 1) * 0.5 - 0.25;
      sheet += mapColour(u_centre + (u_axes.xy * q.x - u_axes.zw * q.y) * u_mPerPx) * 0.25;
    }
    o_color = vec4(sheet * 0.86, 1.0);
    return;
  }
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
  float ring = 1.0 - smoothstep(1.0, 2.0, abs(r - u_radius - 1.0));
  float onMap = 1.0 - smoothstep(u_radius - 0.5, u_radius + 0.5, r);
  o_color = vec4(mix(c, vec3(0.86, 0.88, 0.92), ring * 0.75), max(onMap, ring * 0.75));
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

constexpr std::array<uint32_t, size_t(MapPins::COLOURS)> PIN_COLOURS{packColor(240, 70, 62), packColor(70, 140, 255), packColor(205, 95, 240), packColor(95, 215, 95),
                                                                    packColor(250, 250, 250)};

uint32_t roleColour(uint8_t r) {  // damage in amber, not red: red is for hostiles
    return r == uint8_t(PartyRole::Tank) ? packColor(120, 175, 240) : r == uint8_t(PartyRole::Healer) ? packColor(110, 230, 140)
                                                                                                     : packColor(240, 190, 90);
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
                 const MeshCollisionBvh* authoredCol, const Rect& district)
    : dungeon_(dungeon), shader_(MAP_VS, MAP_FS, "minimap") {
    const auto t0 = std::chrono::steady_clock::now();
    MapImage world = (authoredCol && !authoredCol->empty())
                         ? bakeAuthoredWorldMap(*authoredCol, city.bounds, &jobs)
                         : bakeWorldMap(hf, city, &jobs);
    MapImage works = bakeDungeonMap(dungeon);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    world_ = upload(world, TexFilter::Linear);
    works_ = upload(works, TexFilter::Nearest);
    district_ = {std::max(district.x0, world_.x0), std::max(district.z0, world_.z0), std::min(district.x1, world_.x0 + world_.extentX),
                 std::min(district.z1, world_.z0 + world_.extentZ)};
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

void Minimap::drawSheet(int w, int h, Vec2 screenCentre, Vec2 half, const MapView& v, const Layer& layer, float bezel, int mode) {
    shader_.use()
        .setVec4("u_rect", screenCentre.x, screenCentre.y, half.x, half.y)
        .setVec2("u_viewport", float(w), float(h))
        .setVec2("u_centre", v.centre.x, v.centre.y)
        .setVec4("u_axes", v.right.x, v.right.y, v.fwd.x, v.fwd.y)
        .setFloat("u_mPerPx", 1.0f / v.pxPerMetre)
        .setVec4("u_tex", layer.x0, layer.z0, 1.0f / layer.extentX, 1.0f / layer.extentZ)
        .setFloat("u_radius", v.radiusPx)
        .setFloat("u_bezel", bezel)
        .setInt("u_mode", mode)
        .setVec4Array("u_seen", seen_.data(), MAP_MAX_ROOMS / 4)
        .setInt("u_map", 0);
    layer.tex->bind(0);
    setBlend(BlendMode::Alpha);
    gl::BindVertexArray(vao_);
    gl::DrawArrays(gl::TRIANGLE_STRIP, 0, 4);
    gl::BindVertexArray(0);
    gpuStats.drawCalls++;
    gpuStats.triangles += 2;
}

void Minimap::draw(const hud::Kit& K, int w, int h, float cameraYaw, const WorldSim& sim, const NpcSim* npcs, const MapPins& pins) {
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
    const float outer = L.radius + L.bezel + 2.0f;
    drawSheet(w, h, {L.cx, L.cy}, {outer, outer}, v, inside ? works_ : world_, L.bezel, inside ? 1 : 0);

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
    if (!inside)
        for (const HordeSighting& horde : sim.approachingHordes()) addPoiMarker(v, {horde.head.x, horde.head.z}, MapMarkerKind::Horde, true, markers_);
    if (!inside) addDistrictMarkers(v, sim, markers_);
    if (!inside)
        for (const MapPin& pin : pins.all()) addPoiMarker(v, pin.at, MapMarkerKind::Pin, true, markers_, pin.colour);
    selectActorMarkers(v, sim.actors(), p.id, inside, markers_);

    auto icon = [&](int which, Vec2 px, float size, uint32_t colour, float rot = 0) {
        batch.draw(*icons_, double(L.cx + px.x), double(L.cy + px.y), size, size, iconUv(which), colour, rot);
    };
    for (int i = 0; i < markers_.count; ++i) {
        const MapMarker& m = markers_.items[size_t(i)];
        switch (m.kind) {
            case MapMarkerKind::Lift: icon(SQUARE, m.px, 8 * s, packColor(240, 175, 80)); break;
            case MapMarkerKind::BossRoom: icon(DIAMOND, m.px, 10 * s, packColor(236, 130, 50)); break;
            case MapMarkerKind::Event: icon(DIAMOND, m.px, 11 * s, packColor(255, 205, 70)); break;
            case MapMarkerKind::Horde: icon(m.onRim ? ARROW : DIAMOND, m.px, 15 * s, packColor(255, 60, 40), m.onRim ? mapSpriteRotation(m.px) : 0.0f); break;
            case MapMarkerKind::Goal: icon(RING, m.px, 13 * s, packColor(245, 80, 55)); break;
            case MapMarkerKind::Next: icon(RING, m.px, 8 * s, packColor(240, 150, 60)); break;
            case MapMarkerKind::Shrine: icon(DIAMOND, m.px, 9 * s, packColor(200, 90, 240)); break;
            case MapMarkerKind::Device: icon(RING, m.px, 9 * s, packColor(90, 220, 230)); break;
            case MapMarkerKind::Ruin: icon(SQUARE, m.px, 6 * s, packColor(150, 84, 60)); break;
            case MapMarkerKind::Site: icon(SQUARE, m.px, 7 * s, packColor(236, 190, 90)); break;
            case MapMarkerKind::Pin: icon(m.onRim ? ARROW : DOT, m.px, 9 * s, PIN_COLOURS[m.role], m.onRim ? mapSpriteRotation(m.px) : 0.0f); break;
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
                ShapeStyle{packColor(11, 13, 18, 235), packColor(220, 224, 234, 190), stud / 2, std::max(1.0f, s * 0.5f), 1, 0.7f});
    K.text("N", L.cx + north.x, L.cy + north.y, K.label(10, packColor(242, 243, 246)).at(Align::Center, VAlign::Middle));
}

namespace {
constexpr float SHEET_TOP = 84.0f, SHEET_BOTTOM = 88.0f, SHEET_SIDE = 48.0f;
constexpr float SHEET_LABEL_LINE = 17.0f;
const uint32_t RESTING_SITE = packColor(255, 226, 160);
const uint32_t STATION = packColor(140, 205, 235);
constexpr float LANDING_REACH = 34.0f, LANDING_SIZE = 30.0f;
const uint32_t LANDING = packColor(110, 235, 160);
const uint32_t LANDING_CHOSEN = packColor(255, 220, 110);
const uint32_t LANDING_CLOSED = packColor(130, 126, 122);

std::string landingPrompt(const WorldSim& sim) {
    const AirDrop* chosen = sim.chosenAirDrop();
    if (!chosen) return "Linksklick auf einen Landepunkt: dort kommst du zurueck";
    const int seconds = int(std::ceil(std::max(0.0f, RESPAWN_SECONDS - sim.actors()[0].deadTime)));
    return "Luftabwurf ueber " + chosen->name + " in " + std::to_string(seconds) + " s";
}
}

Minimap::Sheet Minimap::districtSheet(int w, int h, float u) const {
    Sheet sheet;
    const float high = float(h) - (SHEET_TOP + SHEET_BOTTOM) * u;
    sheet.view = fitMapView(district_, float(w) - 2 * SHEET_SIDE * u, high);
    sheet.half = Vec2{district_.width(), district_.depth()} * (0.5f * sheet.view.pxPerMetre);
    sheet.centre = {float(w) * 0.5f, SHEET_TOP * u + high * 0.5f};
    return sheet;
}

Minimap::Sheet Minimap::landingSheet(int w, int h, float u, const WorldSim& sim) const {
    constexpr float MARGIN = 70.0f;
    Sheet sheet = districtSheet(w, h, u);
    const Vec3 fallen = sim.actors()[0].anim.pos;
    Vec2 low{fallen.x, fallen.z}, high = low;
    for (const AirDrop& drop : sim.district()->airDrops) {
        low = {std::min(low.x, drop.at.x), std::min(low.y, drop.at.y)};
        high = {std::max(high.x, drop.at.x), std::max(high.y, drop.at.y)};
    }
    const Vec2 span = high - low + Vec2{2 * MARGIN, 2 * MARGIN};
    const Vec2 closer = sheet.half * 2.0f;
    sheet.view.pxPerMetre = std::max(sheet.view.pxPerMetre, std::min(closer.x / span.x, closer.y / span.y));
    sheet.view.centre = (low + high) * 0.5f;
    return sheet;
}

bool Minimap::districtPoint(int w, int h, float u, Vec2 px, Vec2& world, float& metresPerPx) const {
    const Sheet sheet = districtSheet(w, h, u);
    const Vec2 off = px - sheet.centre;
    if (std::abs(off.x) > sheet.half.x || std::abs(off.y) > sheet.half.y) return false;
    world = mapToWorld(sheet.view, off);
    metresPerPx = 1.0f / sheet.view.pxPerMetre;
    return true;
}

const AirDrop* Minimap::airDropAt(int w, int h, float u, Vec2 px, const WorldSim& sim) const {
    if (!sim.awaitsAirDropChoice()) return nullptr;
    const Sheet sheet = landingSheet(w, h, u, sim);
    const AirDrop* under = nullptr;
    float nearest = LANDING_REACH * u;
    for (const AirDrop& drop : sim.district()->airDrops) {
        const float distance = length(sheet.centre + worldToMap(sheet.view, drop.at) - px);
        if (distance >= nearest || !sim.airDropOpen(drop)) continue;
        under = &drop, nearest = distance;
    }
    return under;
}

void Minimap::drawDistrict(const hud::Kit& K, int w, int h, const MapPlan& map, const WorldSim& sim, const MapPins& pins, const AirDrop* hovered) {
    if (sim.actors().empty()) return;
    SpriteBatch& batch = K.b;
    const float u = K.u;
    const bool landing = sim.awaitsAirDropChoice();
    const Sheet sheet = landing ? landingSheet(w, h, u, sim) : districtSheet(w, h, u);
    const MapView& v = sheet.view;
    const Vec2 centre = sheet.centre, half = sheet.half;
    auto onScreen = [&](Vec2 world) { return centre + worldToMap(v, world); };
    auto onSheet = [&](Vec2 world) {
        const Vec2 off = worldToMap(v, world);
        return std::abs(off.x) < half.x && std::abs(off.y) < half.y;
    };

    batch.rect(0, 0, float(w), float(h), packColor(8, 9, 12, 215));
    K.panel(centre.x - half.x - 6 * u, centre.y - half.y - 6 * u, 2 * half.x + 12 * u, 2 * half.y + 12 * u, hud::GOLD);
    batch.flush();
    drawSheet(w, h, centre, half, v, world_, 0.0f, 2);

    auto icon = [&](int which, Vec2 px, float size, uint32_t colour, float rot = 0) {
        batch.draw(*icons_, double(px.x), double(px.y), size, size, iconUv(which), colour, rot);
    };
    std::vector<Vec2> labels;  // taken label places: a new one moves down until it is free
    auto label = [&](const std::string& text, Vec2 at, uint32_t colour) {
        const TextStyle st = K.label(13, colour).outlined(hud::INK, std::max(1.0f, 1.6f * u)).at(Align::Center, VAlign::Middle);
        const float width = K.measure(text, st), line = SHEET_LABEL_LINE * u;
        at.x = std::clamp(at.x, centre.x - half.x + width / 2, std::max(centre.x + half.x - width / 2, centre.x - half.x + width / 2));
        auto taken = [&](Vec2 p) {
            return std::any_of(labels.begin(), labels.end(), [&](Vec2 l) { return std::abs(l.x - p.x) < 170 * u && std::abs(l.y - p.y) < line; });
        };
        while (taken(at)) at.y += line;
        labels.push_back(at);
        K.text(text, at.x, at.y, st);
    };

    if (landing) {
        const AirDrop* chosen = sim.chosenAirDrop();
        for (const AirDrop& drop : sim.district()->airDrops) {
            const Vec2 px = onScreen(drop.at);
            const bool open = sim.airDropOpen(drop);
            const uint32_t colour = !open ? LANDING_CLOSED : &drop == chosen ? LANDING_CHOSEN : LANDING;
            const float size = LANDING_SIZE * (open && (&drop == hovered || &drop == chosen) ? 1.35f : 1.0f) * u;
            batch.shape(px.x - size / 2, px.y - size / 2, size, size, ShapeStyle{hud::withAlpha(colour, 0.35f), colour, size / 2, 3 * u});
            icon(DIAMOND, px, size * 0.5f, colour);
            label(open ? drop.name : drop.name + " (Titan)", px + Vec2{0, size / 2 + 11 * u}, colour);
        }
    }

    // ---- event zones: every site where something can happen, the running events on top
    const EventCatalog* catalog = sim.eventDefs();
    const float zone = std::max(EVENT_ENGAGE_RANGE * v.pxPerMetre, 9 * u);
    auto ring = [&](Vec2 px, uint32_t fill, uint32_t border, float width) {
        batch.shape(px.x - zone, px.y - zone, 2 * zone, 2 * zone, ShapeStyle{fill, border, zone, width});
    };
    std::vector<Vec2> sites;
    if (catalog && !landing)
        for (const EventDef& def : catalog->events) {
            if (def.map != map.info().key) continue;
            for (const EventSite& site : def.sites)
                if (std::none_of(sites.begin(), sites.end(), [&](Vec2 s) { return length(s - site.at) < EVENT_ENGAGE_RANGE; })) sites.push_back(site.at);  // one ring per area
        }
    for (const Vec2& s : sites) ring(onScreen(s), hud::withAlpha(RESTING_SITE, 0.22f), hud::withAlpha(RESTING_SITE, 0.9f), 1.5f * u);
    if (catalog)
        for (const WorldEvent& e : sim.worldEvents())
            if (!landing) ring(onScreen(sim.eventFocus(e)), packColor(232, 100, 30, 130), packColor(255, 205, 70), 2.5f * u);

    for (const ElevatorSite& e : map.elevators) {
        if (landing) break;
        const Vec2 px = onScreen(e.pos);
        icon(SQUARE, px, 15 * u, STATION);
        label(e.label, px + Vec2{0, 16 * u}, STATION);
    }
    const Actor& p = sim.actors()[0];
    auto metresTo = [&](Vec2 to) { return std::to_string(int(std::lround(length(to - Vec2{p.anim.pos.x, p.anim.pos.z})))) + " m"; };
    if (catalog)
        for (const WorldEvent& e : sim.worldEvents()) {
            const Vec2 focus = sim.eventFocus(e), px = onScreen(focus);
            if (!onSheet(focus)) continue;
            icon(DIAMOND, px, 20 * u, packColor(255, 205, 70));
            label(catalog->events[size_t(e.def)].name + "  " + metresTo(focus), px + Vec2{0, landing ? 18 * u : zone + 10 * u}, hud::GOLD);
        }
    for (const Actor& a : sim.actors())
        if (a.slot >= 0 && a.id != p.id && !a.external && onSheet({a.anim.pos.x, a.anim.pos.z}))
            icon(DOT, onScreen({a.anim.pos.x, a.anim.pos.z}), 8 * u, a.alive() ? roleColour(uint8_t(classDef(a.cls).role)) : packColor(120, 120, 115));
    icon(ARROW, onScreen({p.anim.pos.x, p.anim.pos.z}), 24 * u, packColor(90, 235, 130), mapSpriteRotation({std::sin(p.anim.yaw), std::cos(p.anim.yaw)}));

    for (const MapPin& pin : pins.all()) {
        if (!onSheet(pin.at)) continue;
        const Vec2 px = onScreen(pin.at);
        const float size = 20 * u;
        batch.shape(px.x - size / 2, px.y - size / 2, size, size, ShapeStyle{PIN_COLOURS[pin.colour], packColor(12, 12, 14), size / 2, 2.5f * u});
        icon(DOT, px, 7 * u, packColor(12, 12, 14));
        label(metresTo(pin.at), px + Vec2{0, 20 * u}, PIN_COLOURS[pin.colour]);
    }

    // ---- title above, legend below
    K.text(landing ? std::string("Waehle deinen Landepunkt") : std::string(map.info().name), centre.x, 42 * u, K.title(32, hud::TEXT).at(Align::Center, VAlign::Middle));
    const float y = float(h) - 56 * u;
    const TextStyle st = K.body(15, hud::TEXT).at(Align::Left, VAlign::Middle);
    struct Entry {
        int icon;
        uint32_t colour;
        const char* text;
    };
    std::vector<Entry> legend{{ARROW, packColor(90, 235, 130), "Du"}};
    if (landing) legend.insert(legend.end(), {{DIAMOND, LANDING, "Landepunkt"}, {DIAMOND, LANDING_CLOSED, "Gesperrt: Titan zu nah"}, {DIAMOND, packColor(255, 205, 70), "Laufendes Ereignis"}});
    else legend.push_back({SQUARE, STATION, "Bahnhof / Aufzug"});
    if (!landing && sites.empty()) legend.push_back({RING, hud::FAINT, "Keine Ereignisse in diesem Bezirk"});
    if (!sites.empty()) legend.insert(legend.end(), {{DIAMOND, packColor(255, 205, 70), "Laufendes Ereignis"}, {RING, RESTING_SITE, "Ereignisort (ruht)"}});
    constexpr float ICON_ROOM = 22.0f, GAP = 30.0f;
    float total = -GAP * u;
    for (const Entry& e : legend) total += (ICON_ROOM + GAP) * u + K.measure(e.text, st);
    float x = centre.x - total / 2;
    for (const Entry& e : legend) {
        icon(e.icon, {x + 7 * u, y}, 15 * u, e.colour);
        x += ICON_ROOM * u;
        K.text(e.text, x, y, st);
        x += K.measure(e.text, st) + GAP * u;
    }
    if (landing) {
        K.text(landingPrompt(sim), centre.x, float(h) - 26 * u, K.label(17, sim.chosenAirDrop() ? LANDING_CHOSEN : LANDING).at(Align::Center, VAlign::Middle));
        return;
    }
    K.text("Linksklick: Markierung setzen oder Farbe wechseln     Rechtsklick: Markierung entfernen", centre.x, float(h) - 28 * u,
           K.body(14, hud::DIM).at(Align::Center, VAlign::Middle));
    const float cap = 20 * u;
    K.keycap("M", centre.x + half.x - K.keycapWidth("M", cap), 42 * u - cap / 2, cap);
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
