#include "game/content/maps.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "engine/core/math.hpp"
#include "engine/core/rng.hpp"
#include "game/content/city_layouts.hpp"
#include "game/content/interior.hpp"
#include "game/content/world_rules.hpp"

namespace game {
using namespace mm;

namespace {
const std::array<MapInfo, MAP_COUNT> MAPS{{
    {MapId::Innenstadt, "innenstadt", "INNENSTADT", "Macht, Pracht und Politik", "AETHERHAVEN", MapKind::District, MapAmbience::Streets, 0x1a5e7u, 1.0f, 0,
     {{1.04f, 0.98f, 0.90f}, 0.88f, 1.0f}},
    {MapId::Industriebezirk, "industriebezirk", "INDUSTRIEBEZIRK", "Dampf, Stahl und Fortschritt", "AETHERHAVEN", MapKind::District, MapAmbience::Streets, 0u,
     0.65f, 0, {{1.08f, 0.88f, 0.72f}, 1.25f, 1.15f}},
    {MapId::Hafenviertel, "hafenviertel", "HAFENVIERTEL", "Handel, Waren und Abenteuer", "AETHERHAVEN", MapKind::District, MapAmbience::Streets, 0x4a7e1u, 0.85f,
     0, {{0.96f, 0.98f, 1.05f}, 1.10f, 1.05f}},
    {MapId::DieTiefe, "dietiefe", "DIE TIEFE", "Schmutz, Armut und Geheimnisse", "AETHERHAVEN", MapKind::District, MapAmbience::Streets, 0x71e7eu, 0.75f, 2,
     {{0.76f, 0.78f, 0.88f}, 1.45f, 1.35f}},
    {MapId::Wissenschaftsbezirk, "wissenschaftsbezirk", "WISSENSCHAFTSBEZIRK", "Forschung, Erfindung und Erkenntnis", "AETHERHAVEN", MapKind::District,
     MapAmbience::Streets, 0x5c1e4u, 0.80f, 0, {{0.92f, 0.99f, 1.10f}, 0.82f, 1.10f}},
    {MapId::Aussenbezirk, "aussenbezirk", "AUSSENBEZIRK", "Felder, Anlagen und Weite", "AETHERHAVEN", MapKind::Nature, MapAmbience::Wind, 0u, 0.45f, 3,
     {{1.0f, 1.0f, 1.0f}, 0.92f, 1.0f}},
    {MapId::Atoxic, "atoxic", "ATOXIC", "Das dunkle Herz unter der Stadt", "ATOXIC", MapKind::District, MapAmbience::Streets, 0xa70c1u, 0.55f, 4,
     {{0.25f, 0.65f, 0.62f}, 1.65f, 1.45f}},
}};

const std::vector<MapLink> LINKS = {
    {MapId::Innenstadt, 0, MapId::Industriebezirk, 1},
    {MapId::Innenstadt, 1, MapId::DieTiefe, 0},
    {MapId::Innenstadt, 2, MapId::Aussenbezirk, 0},
    {MapId::Innenstadt, 3, MapId::Wissenschaftsbezirk, 2},
    {MapId::Industriebezirk, 3, MapId::Hafenviertel, 2},
    {MapId::Hafenviertel, 1, MapId::Wissenschaftsbezirk, 0},
    {MapId::DieTiefe, 3, MapId::Hafenviertel, 0},
    {MapId::DieTiefe, 2, MapId::Aussenbezirk, 1},
    {MapId::Industriebezirk, 2, MapId::Atoxic, 0},
};

float smooth01(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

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

ElevatorSite mapLift(MapId from, Vec2 pos, Vec2 facing, const LiftSlot& s) {
    ElevatorSite e;
    e.kind = ElevatorSite::Kind::MapLift;
    e.mode = transitBetween(from, s.to);
    e.pos = pos;
    e.yaw = std::atan2(facing.x, facing.y);
    e.arrival = pos + facing * 4.5f;
    e.to = s.to;
    e.toElevator = s.toElevator;
    e.label = mapInfo(s.to).name;
    return e;
}

void liftDressing(MapPlan& m) {
    const Vec3 gas{1.0f * 3.2f, 0.62f * 3.2f, 0.3f * 3.2f};
    for (const ElevatorSite& e : m.elevators) {
        if (e.kind != ElevatorSite::Kind::MapLift) continue;
        const float y = m.hf.height(e.pos.x, e.pos.y);
        const Vec2 f{std::sin(e.yaw), std::cos(e.yaw)};
        m.city.props.push_back({CityPropKind::ElevatorPavilion, {e.pos.x, y, e.pos.y}, e.yaw, 1.0f, hash2(m.seed, int(e.pos.x), int(e.pos.y)), 0.0f});
        m.lights.push_back({{e.pos.x + f.x * 2.2f, y + 5.75f, e.pos.y + f.y * 2.2f}, 11.0f, gas, 0.1f, CityLight::GasLamp});
        const Vec2 st = liftStackOffset(e.yaw);
        m.steam.push_back({{e.pos.x + st.x, y + 9.6f, e.pos.y + st.y}, {0, 1, 0}, 0.35f});
    }
}

CityStyle districtStyle(MapId id) {
    CityStyle style;
    style.size = 440.0f;
    style.openGates = false;
    style.theme = int(id);
    switch (id) {
        case MapId::Innenstadt:
            style.factories = 0;
            style.storeyBonus = 1.6f;
            style.domeChance = 0.34f;
            style.fringe = false;
            style.airships = 5;
            break;
        case MapId::Industriebezirk:
            style.factories = 6;
            style.storeyBonus = 0.2f;
            style.domeChance = 0.06f;
            style.fringe = true;
            style.airships = 4;
            break;
        case MapId::Hafenviertel:
            style.factories = 4;
            style.storeyBonus = -0.3f;
            style.domeChance = 0.10f;
            style.fringe = false;
            style.airships = 6;
            style.coastal = true;
            break;
        case MapId::DieTiefe:
            style.factories = 2;
            style.storeyBonus = 1.2f;
            style.domeChance = 0.02f;
            style.fringe = false;
            style.airships = 2;
            style.bridgeDensity = 0.80f;
            break;
        case MapId::Wissenschaftsbezirk:
            style.factories = 0;
            style.storeyBonus = 1.8f;
            style.domeChance = 0.45f;
            style.fringe = false;
            style.airships = 5;
            break;
        default: break;
    }
    return style;
}

MapPlan planDistrict(MapId id, uint32_t worldSeed) {
    MapPlan m;
    m.id = id;
    m.seed = worldSeed;
    m.hf.seed = worldSeed ^ mapInfo(id).salt;
    const CityStyle style = districtStyle(id);
    if (!loadHandPlacedCity(id, m.hf, worldSeed ^ 0xc17du, {0, 0}, style.openGates, m.city))
        m.city = planCity(m.hf, worldSeed ^ 0xc17du, {0, 0}, style);
    m.hf.plateau = m.city.plateau;
    if (id == MapId::Hafenviertel) {
        m.hf.basin = {m.city.bounds.x0 - 30.0f, m.city.bounds.z1 + 4.0f, m.city.bounds.x1 + 30.0f, m.city.bounds.z1 + 170.0f, -6.0f, 6.0f};
    }
    m.bounds = m.city.inner;
    m.spawn = m.city.spawn;
    m.spawnYaw = m.city.spawnYaw;
    m.calmMargin = id == MapId::DieTiefe ? 0.0f : 120.0f;
    m.vegetationClear.push_back({m.city.bounds.x0 - 6, m.city.bounds.z0 - 6, m.city.bounds.x1 + 6, m.city.bounds.z1 + 6});
    const Vec2 c = m.city.bounds.center();
    for (const LiftSlot& s : liftSlots(id)) {
        const CityGate& g = m.city.gates[size_t(std::clamp(s.site, 0, int(m.city.gates.size()) - 1))];
        const Vec2 in = g.yaw == 0 ? Vec2{0, c.y > g.pos.y ? 1.0f : -1.0f} : Vec2{c.x > g.pos.x ? 1.0f : -1.0f, 0};
        m.elevators.push_back(mapLift(id, g.pos + in * (CityPlan::WALL / 2 + 4.6f), in, s));
    }
    if (id == MapId::Industriebezirk) {
        ElevatorSite u;
        u.kind = ElevatorSite::Kind::Undercity;
        u.pos = m.city.dungeonSite.pos;
        u.yaw = m.city.dungeonSite.yaw;
        u.arrival = u.pos + Vec2{std::sin(u.yaw), std::cos(u.yaw)} * 4.0f;
        u.label = UNDERCITY_DESTINATION;
        m.elevators.push_back(u);
    }
    m.lights = m.city.lights;
    m.steam = m.city.steam;
    liftDressing(m);
    return m;
}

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
    if (loadHandPlacedNature(id, Heightfield{}, worldSeed, m)) {
        const Vec2 farm = m.city.bounds.center();
        for (const LiftSlot& s : liftSlots(id)) {
            const Vec2 pos{farm.x + 25.0f, farm.y + 12.0f - float(s.site) * 16.0f};
            m.elevators.push_back(mapLift(id, pos, Vec2{-1, 0}, s));
        }
        m.spawn = m.elevators.empty() ? m.city.spawn : m.elevators[0].arrival;
        m.spawnYaw = -PI / 2;
        liftDressing(m);
        return m;
    }
    m.id = id;
    m.seed = worldSeed;
    m.hf.seed = worldSeed ^ mapInfo(id).salt;
    const float half = 480.0f;
    const Vec2 centre = natureSite(m.hf, {220.0f, -170.0f}, 240.0f);
    m.bounds = {centre.x - half, centre.y - half, centre.x + half, centre.y + half};
    m.forestBelt = 90.0f;
    m.calmMargin = 25.0f;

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
    f.theme = int(MapId::Aussenbezirk);
    f.groundY = std::max(farmY, 4.5f);
    f.bounds = {farm.x - 32, farm.y - 32, farm.x + 32, farm.y + 32};
    f.inner = {farm.x - 22, farm.y - 8, farm.x + 20, farm.y + 3};
    f.plaza = f.inner;
    f.plateau = {f.bounds.x0 - 4, f.bounds.z0 - 4, f.bounds.x1 + 4, f.bounds.z1 + 4, f.groundY, 35.0f};
    m.hf.plateau = f.plateau;
    auto building = [&](Rect r, BuildingKind kind, RoofKind roof, int storeys, float height, uint32_t s) {
        CityBuilding b;
        b.r = r;
        b.kind = kind;
        b.roof = roof;
        b.storeys = storeys;
        b.baseY = f.groundY;
        b.height = height;
        b.seed = hash2(f.seed, int(r.x0), int(r.z0)) ^ s;
        b.street = 0;
        b.ridgeAlongX = r.width() >= r.depth();
        b.chimneys = kind == BuildingKind::Tenement ? 1 : 0;
        f.buildings.push_back(b);
    };
    building({farm.x - 24, farm.y - 22, farm.x - 10, farm.y - 12}, BuildingKind::Tenement, RoofKind::Gable, 2, CityPlan::GROUND_STOREY + CityPlan::STOREY, 1);
    building({farm.x + 2, farm.y - 26, farm.x + 22, farm.y - 12}, BuildingKind::Factory, RoofKind::Gable, 1, 8.0f, 2);
    building({farm.x - 26, farm.y + 8, farm.x - 18, farm.y + 14}, BuildingKind::Tenement, RoofKind::Gable, 1, CityPlan::GROUND_STOREY, 3);
    const float Y = f.groundY;
    f.buildGrid();
    for (int i = 0; i < int(f.buildings.size()); ++i) {
        f.interiors.push_back(planInterior(f, i));
        for (const Furniture& item : f.interiors.back().furniture)
            if (item.kind == FurnitureKind::Lamp)
                f.lights.push_back({{item.pos.x, Y + item.pos.y - 0.75f, item.pos.z}, 5.5f, Vec3{1.0f, 0.62f, 0.3f} * 2.2f, 0.06f, CityLight::Window});
    }
    auto prop = [&](CityPropKind k, Vec2 at, float yaw, float radius, uint32_t s) {
        f.props.push_back({k, {at.x, Y, at.y}, yaw, 1, hash2(f.seed, int(at.x * 4), int(at.y * 4)) ^ s, radius});
    };
    prop(CityPropKind::WaterTank, {farm.x - 4, farm.y - 16}, 0.4f, 1.8f, 1);
    prop(CityPropKind::MarketStall, {farm.x + 6, farm.y + 1}, PI, 1.4f, 2);
    prop(CityPropKind::Bench, {farm.x - 14, farm.y - 10}, 0, 0.6f, 3);
    for (int k = 0; k < 4; ++k) prop(CityPropKind::Crates, {farm.x + 4 + float(k) * 4.5f, farm.y - 9.5f}, float(k) * 1.3f, 0.9f, 10u + uint32_t(k));
    for (float x : {-12.0f, 8.0f}) prop(CityPropKind::GasLamp, {farm.x + x, farm.y - 9.0f}, 0, 0.2f, 20u + uint32_t(x + 20));
    const Vec2 millOffs[3] = {{-46.0f, -34.0f}, {52.0f, -26.0f}, {-42.0f, 44.0f}};
    for (int k = 0; k < 3; ++k) {
        const Vec2 mp = farm + millOffs[k];
        const float my = m.hf.height(mp.x, mp.y);
        if (my > 2.5f) {
            f.props.push_back({CityPropKind::Windmill, {mp.x, my - 0.6f, mp.y}, 0.4f + float(k) * 0.7f, 1.0f, hash2(f.seed, k, 901), 3.6f});
            m.vegetationClear.push_back({mp.x - 8.0f, mp.y - 8.0f, mp.x + 8.0f, mp.y + 8.0f});
        }
    }
    f.spawn = f.inner.center();
    f.buildGrid();
    f.buildReach();
    const Vec3 gas{1.0f * 3.2f, 0.62f * 3.2f, 0.3f * 3.2f};
    for (const CityProp& p : f.props)
        if (p.kind == CityPropKind::GasLamp) f.lights.push_back({p.pos + Vec3{std::sin(p.yaw) * 0.55f, 3.75f, std::cos(p.yaw) * 0.55f}, 11.0f, gas, 0.12f});
    for (const CityBuilding& b : f.buildings)
        for (const Vec3& t : buildingChimneys(f, b)) f.steam.push_back({t, {0, 1, 0}, 0.3f});
    m.vegetationClear.push_back({f.bounds.x0 - 8, f.bounds.z0 - 8, f.bounds.x1 + 8, f.bounds.z1 + 8});

    for (const LiftSlot& s : liftSlots(id)) {
        const Vec2 pos{farm.x + 25.0f, farm.y + 12.0f - float(s.site) * 16.0f};
        m.elevators.push_back(mapLift(id, pos, Vec2{-1, 0}, s));
    }
    m.spawn = m.elevators.empty() ? f.spawn : m.elevators[0].arrival;
    m.spawnYaw = -PI / 2;
    m.lights = f.lights;
    m.steam = f.steam;
    liftDressing(m);
    return m;
}

}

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

int mapLevel(MapId id) {
    switch (id) {
        case MapId::DieTiefe: return -1;
        case MapId::Atoxic: return -2;
        default: return 0;
    }
}

TransitMode transitBetween(MapId a, MapId b) { return mapLevel(a) == mapLevel(b) ? TransitMode::Train : TransitMode::Elevator; }

const char* transitVehicleName(TransitMode mode) { return mode == TransitMode::Train ? "Zug" : "Aufzug"; }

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

void anchorUndercity(DungeonLayout& works, const ElevatorSite& lift) {
    works.portal = lift.pos;
    works.portalYaw = lift.yaw;
    works.portalY = lift.floorY;
    std::erase_if(works.lights, [](const DungeonLight& l) { return !l.inside; });
    std::erase_if(works.vents, [](const SteamVent& v) { return !v.inside; });
}

std::vector<PlacementRule> mapPlacementRules(const MapPlan& plan, const Heightfield& hf) {
    std::vector<PlacementRule> rules = placementRules(hf, plan.vegetationClear);
    if (plan.forestBelt <= 0) return rules;
    const Rect b = plan.bounds;
    const float belt = plan.forestBelt;
    for (PlacementRule& rule : rules) {
        if (rule.type != VT_SPRUCE) continue;
        auto base = std::move(rule.density);
        rule.density = [base, b, belt](float x, float z, float y, Vec3 n, uint32_t hash) {
            const float out = std::max(std::max(b.x0 - x, x - b.x1), std::max(b.z0 - z, z - b.z1));
            const float edge = smooth01(-belt, 0.0f, out) * 0.85f * smooth01(2.5f, 5.0f, y) * smooth01(0.7f, 0.8f, n.y);
            return std::max(base(x, z, y, n, hash), edge);
        };
    }
    return rules;
}

}
