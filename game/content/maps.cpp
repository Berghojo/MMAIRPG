#include "game/content/maps.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "engine/core/math.hpp"
#include "engine/core/rng.hpp"
#include "game/content/world_rules.hpp"

namespace game {
using namespace mm;

namespace {
// clang-format off
// id, key, name, city, kind, ambience, heightfield salt, townsfolk share, hostile groups, mood
const std::array<MapInfo, MAP_COUNT> MAPS{{
    {MapId::Innenstadt,      "innenstadt",      "INNENSTADT",      "AETHERHAVEN", MapKind::District, MapAmbience::Streets, 0x1a5e7u, 1.0f, 0, {}},
    // the original steam city: same ground, plan and Undercity as before the maps existed (salt 0)
    {MapId::Industriebezirk, "industriebezirk", "INDUSTRIEBEZIRK", "AETHERHAVEN", MapKind::District, MapAmbience::Streets, 0u,       0.6f, 0, {}},
    // the old open world's meadows and forests (salt 0: the screenshot coordinates of meadow/forest still apply)
    {MapId::Aussenbezirk,    "aussenbezirk",    "AUSSENBEZIRK",    "AETHERHAVEN", MapKind::Nature,   MapAmbience::Wind,    0u,       0.0f, 3, {}},
}};
// clang-format on

const std::vector<MapLink> LINKS = {
    {MapId::Innenstadt, 0, MapId::Industriebezirk, 1},  // north gate of the Innenstadt <-> south gate of the Industriebezirk
    {MapId::Innenstadt, 2, MapId::Aussenbezirk, 0},     // west gate <-> the lift beside the farmstead
};

float smooth01(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

/** The lifts of map `m` in table order: (link index, site, destination map, index of the partner lift there). */
struct LiftSlot {
    int site;
    MapId to;
    int toElevator;
};
std::vector<LiftSlot> liftSlots(MapId m) {
    std::vector<LiftSlot> out;
    auto indexIn = [](MapId map, size_t link) {
        int k = 0;
        for (size_t i = 0; i < link; ++i) k += (LINKS[i].a == map) + (LINKS[i].b == map);
        return k;
    };
    for (size_t i = 0; i < LINKS.size(); ++i) {
        const MapLink& l = LINKS[i];
        if (l.a == m) out.push_back({l.siteA, l.b, indexIn(l.b, i)});
        if (l.b == m) out.push_back({l.siteB, l.a, indexIn(l.a, i)});
    }
    return out;
}

ElevatorSite mapLift(Vec2 pos, Vec2 facing, const LiftSlot& s) {
    ElevatorSite e;
    e.kind = ElevatorSite::Kind::MapLift;
    e.pos = pos;
    e.yaw = std::atan2(facing.x, facing.y);
    e.arrival = pos + facing * 5.0f;
    e.to = s.to;
    e.toElevator = s.toElevator;
    e.label = mapInfo(s.to).name;
    return e;
}

/** Lamp over each lift gate and steam from its exhaust stack (the headframe is drawn by the client). */
void liftDressing(MapPlan& m) {
    const Vec3 gas{1.0f * 3.2f, 0.62f * 3.2f, 0.3f * 3.2f};
    for (const ElevatorSite& e : m.elevators) {
        if (e.kind != ElevatorSite::Kind::MapLift) continue;  // the Undercity headframe brings its own (DungeonLayout)
        const float y = m.hf.height(e.pos.x, e.pos.y);
        const Vec2 f{std::sin(e.yaw), std::cos(e.yaw)};
        m.lights.push_back({{e.pos.x + f.x * 2.6f, y + 3.9f, e.pos.y + f.y * 2.6f}, 10.0f, gas, 0.1f, CityLight::GasLamp});
        const Vec2 st = liftStackOffset(e.yaw);
        m.steam.push_back({{e.pos.x + st.x, y + 9.2f, e.pos.y + st.y}, {0, 1, 0}, 0.35f});
    }
}

// ------------------------------------------------------------------ districts

MapPlan planDistrict(MapId id, uint32_t worldSeed) {
    MapPlan m;
    m.id = id;
    m.seed = worldSeed;
    m.hf.seed = worldSeed ^ mapInfo(id).salt;
    CityStyle style;
    style.openGates = false;  // a bounded map: the wall closes every gateway
    if (id == MapId::Innenstadt) {  // power and splendour: no factories, taller houses, more domes, no slag outside
        style.factories = 0;
        style.storeyBonus = 1.5f;
        style.domeChance = 0.3f;
        style.fringe = false;
    }
    // the Industriebezirk keeps the original plan (same seed and style apart from the walled gates)
    m.city = planCity(m.hf, worldSeed ^ 0xc17du, {0, 0}, style);
    m.hf.plateau = m.city.plateau;
    m.bounds = m.city.inner;
    m.spawn = m.city.spawn;
    m.spawnYaw = m.city.spawnYaw;
    m.calmMargin = 120.0f;  // calm district: no hostile groups near the wall
    m.vegetationClear.push_back({m.city.bounds.x0 - 6, m.city.bounds.z0 - 6, m.city.bounds.x1 + 6, m.city.bounds.z1 + 6});
    // lift halls in front of the walled-up gates, their cage gates facing into the district
    const Vec2 c = m.city.bounds.center();
    for (const LiftSlot& s : liftSlots(id)) {
        const CityGate& g = m.city.gates[size_t(std::clamp(s.site, 0, int(m.city.gates.size()) - 1))];
        const Vec2 in = g.yaw == 0 ? Vec2{0, c.y > g.pos.y ? 1.0f : -1.0f} : Vec2{c.x > g.pos.x ? 1.0f : -1.0f, 0};
        m.elevators.push_back(mapLift(g.pos + in * (CityPlan::WALL / 2 + 4.6f), in, s));
    }
    if (id == MapId::Industriebezirk) {  // the raid lift in the pumping-station yard (DungeonLayout::portal stands exactly here)
        ElevatorSite u;
        u.kind = ElevatorSite::Kind::Undercity;
        u.pos = m.city.dungeonSite.pos;
        u.yaw = m.city.dungeonSite.yaw;
        u.arrival = u.pos + Vec2{std::sin(u.yaw), std::cos(u.yaw)} * 4.0f;  // where leaveInstance puts the player
        u.label = UNDERCITY_DESTINATION;
        m.elevators.push_back(u);
    }
    m.lights = m.city.lights;
    m.steam = m.city.steam;
    liftDressing(m);
    return m;
}

// ------------------------------------------------------------------ nature

/** Driest, moderately hilly square of half size `half` near `near` (natural terrain). */
Vec2 natureSite(const Heightfield& hf, Vec2 near, float half) {
    Vec2 best = near;
    float bestScore = 1e9f;
    std::vector<float> h;
    for (int gz = -8; gz <= 8; ++gz)
        for (int gx = -8; gx <= 8; ++gx) {
            const Vec2 c{near.x + float(gx) * 60.0f, near.y + float(gz) * 60.0f};
            if (length(c - near) > 480.0f) continue;
            h.clear();
            int wet = 0;
            for (float z = -half; z <= half; z += 30)
                for (float x = -half; x <= half; x += 30) {
                    const float y = hf.naturalHeight(c.x + x, c.y + z, 6);
                    wet += y < 2.0f;
                    h.push_back(y);
                }
            std::sort(h.begin(), h.end());
            const float p10 = h[h.size() / 10], p50 = h[h.size() / 2], p90 = h[h.size() * 9 / 10];
            const float score = float(wet) * 10.0f + std::max(0.0f, p50 - 40.0f) + std::max(0.0f, p90 - p10 - 45.0f) + length(c - near) * 0.004f;
            if (score < bestScore) bestScore = score, best = c;
        }
    return best;
}

MapPlan planNature(MapId id, uint32_t worldSeed) {
    MapPlan m;
    m.id = id;
    m.seed = worldSeed;
    m.hf.seed = worldSeed ^ mapInfo(id).salt;
    const float half = 240.0f;
    const Vec2 centre = natureSite(m.hf, {220.0f, -170.0f}, half);
    m.bounds = {centre.x - half, centre.y - half, centre.x + half, centre.y + half};
    m.forestBelt = 32.0f;
    m.calmMargin = 45.0f;

    // the farmstead: the flattest dry 60 m square near the middle (its plateau is the map's flat ground)
    Vec2 farm = centre;
    float farmY = 10, best = 1e9f;
    for (int gz = -7; gz <= 7; ++gz)
        for (int gx = -7; gx <= 7; ++gx) {
            const Vec2 c{centre.x + float(gx) * 20.0f, centre.y + float(gz) * 20.0f};
            float lo = 1e9f, hi = -1e9f, sum = 0;
            for (int j = -2; j <= 2; ++j)
                for (int i = -2; i <= 2; ++i) {
                    const float y = m.hf.naturalHeight(c.x + float(i) * 15.0f, c.y + float(j) * 15.0f, 6);
                    lo = std::min(lo, y), hi = std::max(hi, y), sum += y;
                }
            if (lo < 4.0f || hi > 58.0f) continue;
            const float score = (hi - lo) + length(c - centre) * 0.02f;
            if (score < best) best = score, farm = c, farmY = sum / 25.0f;
        }
    CityPlan& f = m.city;
    f.seed = worldSeed ^ 0xfa3du;
    f.groundY = std::max(farmY, 4.5f);
    f.bounds = {farm.x - 30, farm.y - 30, farm.x + 30, farm.y + 30};
    f.inner = {farm.x - 22, farm.y - 8, farm.x + 20, farm.y + 3};  // the cobbled yard between the buildings
    f.plaza = f.inner;
    f.plateau = {f.bounds.x0, f.bounds.z0, f.bounds.x1, f.bounds.z1, f.groundY, 35.0f};
    m.hf.plateau = f.plateau;
    auto building = [&](Rect r, BuildingKind kind, RoofKind roof, int storeys, float height, uint32_t s) {
        CityBuilding b;
        b.r = r;
        b.kind = kind;
        b.roof = roof;
        b.storeys = storeys;
        b.height = height;
        b.seed = hash2(f.seed, int(r.x0), int(r.z0)) ^ s;
        b.street = 0;  // farm walls: doors and plain windows, no shop fronts
        b.ridgeAlongX = r.width() >= r.depth();
        b.chimneys = kind == BuildingKind::Tenement ? 1 : 0;
        f.buildings.push_back(b);
    };
    building({farm.x - 24, farm.y - 22, farm.x - 10, farm.y - 12}, BuildingKind::Tenement, RoofKind::Gable, 2, CityPlan::GROUND_STOREY + CityPlan::STOREY, 1);
    building({farm.x + 2, farm.y - 26, farm.x + 22, farm.y - 12}, BuildingKind::Factory, RoofKind::Gable, 1, 8.0f, 2);  // barn: big doors
    building({farm.x - 26, farm.y + 8, farm.x - 18, farm.y + 14}, BuildingKind::Tenement, RoofKind::Gable, 1, CityPlan::GROUND_STOREY, 3);
    const float Y = f.groundY;
    auto prop = [&](CityPropKind k, Vec2 at, float yaw, float radius, uint32_t s) {
        f.props.push_back({k, {at.x, Y, at.y}, yaw, 1, hash2(f.seed, int(at.x * 4), int(at.y * 4)) ^ s, radius});
    };
    prop(CityPropKind::WaterTank, {farm.x - 4, farm.y - 16}, 0.4f, 1.8f, 1);
    prop(CityPropKind::MarketStall, {farm.x + 6, farm.y + 1}, PI, 1.4f, 2);  // the farm stand
    prop(CityPropKind::Bench, {farm.x - 14, farm.y - 10}, 0, 0.6f, 3);
    for (int k = 0; k < 4; ++k) prop(CityPropKind::Crates, {farm.x + 4 + float(k) * 4.5f, farm.y - 9.5f}, float(k) * 1.3f, 0.9f, 10u + uint32_t(k));
    for (float x : {-12.0f, 8.0f}) prop(CityPropKind::GasLamp, {farm.x + x, farm.y - 9.0f}, 0, 0.2f, 20u + uint32_t(x + 20));
    f.spawn = f.inner.center();
    f.buildGrid();
    f.buildReach();
    const Vec3 gas{1.0f * 3.2f, 0.62f * 3.2f, 0.3f * 3.2f};
    for (const CityProp& p : f.props)
        if (p.kind == CityPropKind::GasLamp) f.lights.push_back({p.pos + Vec3{std::sin(p.yaw) * 0.55f, 3.75f, std::cos(p.yaw) * 0.55f}, 11.0f, gas, 0.12f});
    for (const CityBuilding& b : f.buildings)
        for (const Vec3& t : buildingChimneys(f, b)) f.steam.push_back({t, {0, 1, 0}, 0.3f});
    m.vegetationClear.push_back({f.bounds.x0 - 8, f.bounds.z0 - 8, f.bounds.x1 + 8, f.bounds.z1 + 8});

    // lifts on the farmstead's flat ground east of the yard, gates facing the yard (slot k a little further north)
    for (const LiftSlot& s : liftSlots(id)) {
        const Vec2 pos{farm.x + 22.0f, farm.y + 18.0f - float(s.site) * 14.0f};
        m.elevators.push_back(mapLift(pos, Vec2{-1, 0}, s));
    }
    m.spawn = m.elevators.empty() ? f.spawn : m.elevators[0].arrival;
    m.spawnYaw = -PI / 2;
    m.lights = f.lights;
    m.steam = f.steam;
    liftDressing(m);
    return m;
}

}  // namespace

const MapInfo& mapInfo(MapId id) { return MAPS[size_t(std::min(int(id), MAP_COUNT - 1))]; }

bool parseMapId(const std::string& s, MapId& out) {
    if (s.empty()) return false;
    for (const MapInfo& i : MAPS)
        if (std::string(i.key).compare(0, s.size(), s) == 0) {
            out = i.id;
            return true;
        }
    return false;
}

const std::vector<MapLink>& mapLinks() { return LINKS; }

int MapPlan::undercityLift() const {
    for (size_t i = 0; i < elevators.size(); ++i)
        if (elevators[i].kind == ElevatorSite::Kind::Undercity) return int(i);
    return -1;
}

int MapPlan::elevatorAt(float x, float z) const {
    int best = -1;
    float bd = ELEVATOR_REACH;
    for (size_t i = 0; i < elevators.size(); ++i)
        if (const float d = length(elevators[i].pos - Vec2{x, z}); d < bd) bd = d, best = int(i);
    return best;
}

MapPlan planMap(MapId id, uint32_t worldSeed) {
    return mapInfo(id).kind == MapKind::Nature ? planNature(id, worldSeed) : planDistrict(id, worldSeed);
}

DungeonLayout planUndercity(const MapPlan& m, uint32_t worldSeed) {
    const CitySite site = cityDungeonSite(m.city);
    return generateDungeon(m.hf, site.pos, worldSeed ^ 0x5eedu, 0.0f, 0.0f, site.yaw);
}

std::vector<PlacementRule> mapPlacementRules(const MapPlan& plan, const Heightfield& hf) {
    std::vector<PlacementRule> rules = placementRules(hf, plan.vegetationClear);
    if (plan.forestBelt <= 0) return rules;
    // nature: a dense spruce belt along the map edge, continuing beyond it - the edge reads as deep forest
    const Rect b = plan.bounds;
    const float belt = plan.forestBelt;
    for (PlacementRule& rule : rules) {
        if (rule.type != VT_SPRUCE) continue;
        auto base = std::move(rule.density);
        rule.density = [base, b, belt](float x, float z, float y, Vec3 n, uint32_t hash) {
            const float out = std::max(std::max(b.x0 - x, x - b.x1), std::max(b.z0 - z, z - b.z1));  // > 0 outside
            const float edge = smooth01(-belt, 0.0f, out) * 0.85f * smooth01(2.5f, 5.0f, y) * smooth01(0.7f, 0.8f, n.y);
            return std::max(base(x, z, y, n, hash), edge);
        };
    }
    return rules;
}

}  // namespace game
