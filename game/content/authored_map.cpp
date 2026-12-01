#include "game/content/authored_map.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <unordered_map>

#include "engine/core/math.hpp"
#include "engine/render/glb_loader.hpp"
#include "game/content/asset_paths.hpp"

namespace game {
using namespace mm;

namespace {

constexpr float TRANSIT_ARRIVAL_DISTANCE = 4.0f;

Mat4 propTransform(const AuthoredProp& p) {
    return Mat4::translate(p.pos) * Mat4::rotate(Quat::euler(p.rotEuler.x, p.rotEuler.y, p.rotEuler.z)) * Mat4::scale(p.scale);
}

const GlbAsset* cachedEnvGlb(const std::string& relPath) {
    static std::unordered_map<std::string, GlbAsset> cache;
    auto it = cache.find(relPath);
    if (it != cache.end()) return &it->second;
    const std::string full = resolveAssetPath(relPath);
    if (full.empty()) return nullptr;
    GlbAsset asset;
    if (!loadGlbAsset(full, asset)) return nullptr;
    asset.images.clear();
    auto [ins, ok] = cache.emplace(relPath, std::move(asset));
    return &ins->second;
}

CityNav::PoiKind parsePoiKind(const std::string& k) {
    if (k == "market" || k == "stall") return CityNav::PoiKind::MarketStall;
    if (k == "bench") return CityNav::PoiKind::Bench;
    if (k == "lamp") return CityNav::PoiKind::LampPost;
    if (k == "tavern") return CityNav::PoiKind::TavernDoor;
    if (k == "workshop") return CityNav::PoiKind::WorkshopDoor;
    if (k == "factory") return CityNav::PoiKind::FactoryGate;
    if (k == "guard") return CityNav::PoiKind::GuardPost;
    if (k == "tram") return CityNav::PoiKind::TramStop;
    return CityNav::PoiKind::Bench;
}

}  // namespace

const char* authoredMapKey(MapId id) {
    switch (id) {
        case MapId::Innenstadt: return "innenstadt";
        case MapId::Industriebezirk: return "industriebezirk";
        case MapId::Hafenviertel: return "hafenviertel";
        case MapId::DieTiefe: return "dietiefe";
        case MapId::Wissenschaftsbezirk: return "wissenschaftsbezirk";
        case MapId::Aussenbezirk: return "aussenbezirk";
        case MapId::Atoxic: return "atoxic";
        default: return "innenstadt";
    }
}

CityNav navMeshToCityNav(const NavMesh& nav, const AuthoredScene& scene) {
    CityNav cn;
    const auto& polys = nav.polys();
    if (polys.empty()) return cn;
    cn.nodes.reserve(polys.size());
    for (const NavPoly& p : polys) {
        cn.nodes.push_back({{p.center.x, p.center.z}, CityNav::NodeKind::Sidewalk});
    }
    for (size_t i = 0; i < polys.size(); ++i) {
        for (int e = 0; e < 3; ++e) {
            const int nb = polys[i].neighbors[e];
            if (nb > int(i)) {
                cn.edges.push_back({int(i), nb, std::max(1.5f, polys[i].edgeWidth[e]), CityNav::EdgeKind::Sidewalk});
            }
        }
    }
    for (const AuthoredPoi& ap : scene.pois) {
        const int nearest = nav.nearestPoly(ap.pos);
        if (nearest < 0) continue;
        cn.pois.push_back({{ap.pos.x, ap.pos.z}, ap.yaw, parsePoiKind(ap.kind), -1, nearest});
    }
    return cn;
}

bool loadAuthoredMap(MapId id, uint32_t worldSeed, MapPlan& outPlan, AuthoredMapData& outData) {
    outData = AuthoredMapData{};
    const std::string key = authoredMapKey(id);
    const std::string sceneRel = "maps/" + key + "/scene.json";
    const std::string sceneFull = resolveAssetPath(sceneRel);
    if (sceneFull.empty()) return false;
    if (!loadAuthoredScene(sceneFull, outData.scene)) return false;

    const AuthoredScene& sc = outData.scene;
    for (const AuthoredProp& prop : sc.props) {
        if (!prop.collides && !prop.walkable) continue;
        const GlbAsset* asset = cachedEnvGlb(prop.glb);
        if (!asset) continue;
        const Mat4 xf = propTransform(prop);
        const uint8_t flags = uint8_t((prop.walkable ? COL_WALKABLE : 0) | (prop.collides ? COL_SOLID : 0));
        for (const GlbPrimitive& gp : asset->primitives) {
            outData.collision.addMesh(gp.mesh, xf, flags);
        }
    }
    outData.collision.build();

    bool navOk = false;
    if (!sc.navmesh.empty()) {
        const std::string navFull = resolveAssetPath(sc.navmesh);
        if (!navFull.empty()) navOk = outData.navmesh.loadBinary(navFull);
    }
    if (!navOk) {
        outData.navmesh.buildFromCollision(outData.collision, 0.65f, 3.0f);
        if (!sc.navmesh.empty()) {
            const std::filesystem::path p = std::filesystem::path(sceneFull).parent_path() / "navmesh.bin";
            outData.navmesh.saveBinary(p.string());
        }
    }
    outData.cityNav = navMeshToCityNav(outData.navmesh, sc);

    outPlan = MapPlan{};
    outPlan.id = id;
    outPlan.seed = worldSeed;
    outPlan.bounds = {sc.bounds[0], sc.bounds[1], sc.bounds[2], sc.bounds[3]};
    outPlan.spawn = {sc.playerSpawn.x, sc.playerSpawn.z};
    outPlan.spawnYaw = sc.spawnYaw;
    outPlan.spawnY = sc.playerSpawn.y;
    outPlan.calmMargin = id == MapId::Atoxic ? 0.0f : 12.0f;
    outPlan.city.seed = worldSeed ^ mapInfo(id).salt;
    outPlan.city.theme = int(id);
    outPlan.city.groundY = sc.groundY;
    outPlan.city.bounds = outPlan.bounds;
    outPlan.city.inner = {outPlan.spawn.x - 18.0f, outPlan.spawn.y - 18.0f, outPlan.spawn.x + 18.0f, outPlan.spawn.y + 18.0f};
    outPlan.city.plaza = outPlan.city.inner;
    outPlan.city.spawn = outPlan.spawn;

    for (const AuthoredLight& l : sc.lights) {
        outPlan.lights.push_back({l.pos, l.radius, l.color * l.intensity, 0.08f, CityLight::GasLamp});
    }
    for (const AuthoredSteamVent& v : sc.steamVents) {
        outPlan.steam.push_back({v.pos, v.dir, v.radius});
    }
    for (const AuthoredPoi& p : sc.pois) {
        if (p.kind == "lift" || p.kind == "station") {
            ElevatorSite e;
            e.kind = ElevatorSite::Kind::MapLift;
            e.pos = {p.pos.x, p.pos.z};
            e.yaw = p.yaw;
            e.arrival = e.pos + e.facing() * TRANSIT_ARRIVAL_DISTANCE;
            e.floorY = p.pos.y;
            MapId dest = MapId::Innenstadt;
            if (parseMapId(p.targetMap, dest)) {
                e.to = dest;
                e.toElevator = std::max(0, p.targetSite);
                e.label = mapInfo(dest).name;
            } else {
                e.to = MapId::Innenstadt;
                e.toElevator = 0;
                e.label = "AETHERHAVEN";
            }
            e.mode = transitBetween(id, e.to);
            outPlan.elevators.push_back(std::move(e));
        } else if (p.kind == "undercity") {
            ElevatorSite e;
            e.kind = ElevatorSite::Kind::Undercity;
            e.pos = {p.pos.x, p.pos.z};
            e.yaw = p.yaw;
            e.arrival = e.pos + Vec2{std::sin(p.yaw), std::cos(p.yaw)} * 4.0f;
            e.label = UNDERCITY_DESTINATION;
            outPlan.elevators.push_back(std::move(e));
        }
    }

    outData.loaded = true;
    return true;
}

}
