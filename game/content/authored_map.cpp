#include "game/content/authored_map.hpp"
#include "game/sim/street_goods.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <unordered_map>

#include "engine/core/jobs.hpp"
#include "engine/core/math.hpp"
#include "engine/render/glb_loader.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/floor_kind.hpp"
#include "game/content/prop_body.hpp"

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
    if (!loadGlbAsset(full, asset, nullptr, GlbContent::ShapeOnly)) return nullptr;
    auto [ins, ok] = cache.emplace(relPath, std::move(asset));
    return &ins->second;
}

bool isCollisionChunk(const std::string& relPath) { return std::filesystem::path(relPath).filename().string().starts_with("c_"); }

std::vector<uint8_t> terrainFloors(const AuthoredTerrain& terrain) {
    std::vector<uint8_t> floors;
    floors.reserve(terrain.materials.size());
    for (const std::string& name : terrain.materials) floors.push_back(uint8_t(floorKindOf(name)));
    return floors;
}

std::shared_ptr<const MeshCollisionBvh> readCollisionShape(const std::string& relPath) {
    const std::string full = resolveAssetPath(relPath);
    if (full.empty()) return nullptr;
    GlbAsset asset;
    if (!loadGlbAsset(full, asset, nullptr, GlbContent::ShapeOnly)) return nullptr;
    auto shape = std::make_shared<MeshCollisionBvh>();
    const bool drawn = !isCollisionChunk(relPath);
    for (const GlbPrimitive& gp : asset.primitives)
        shape->addMesh(gp.mesh, Mat4{}, COL_WALKABLE | COL_SOLID, drawn ? uint8_t(floorKindOf(gp.materialName)) : UNKNOWN_MATERIAL);
    shape->build();
    return shape->triangles().empty() ? nullptr : shape;
}

using CollisionShapes = std::unordered_map<std::string, std::shared_ptr<const MeshCollisionBvh>>;

bool blocksOrCarries(const AuthoredProp& prop) { return (prop.collides || prop.walkable) && prop.lod != LOD_SHELL; }

CollisionShapes collisionShapes(const std::vector<AuthoredProp>& props) {
    static std::unordered_map<std::string, std::weak_ptr<const MeshCollisionBvh>> cache;
    CollisionShapes shapes;
    std::vector<std::string> unread;
    for (const AuthoredProp& prop : props) {
        const std::optional<PropBody> body = bodyOfDecoration(prop);
        if (!blocksOrCarries(prop) && !(body && body->shape == PropBody::Shape::Whole)) continue;
        const auto [entry, isNew] = shapes.try_emplace(prop.glb);
        if (!isNew) continue;
        if (const auto known = cache.find(prop.glb); known != cache.end()) entry->second = known->second.lock();
        if (!entry->second) unread.push_back(prop.glb);
    }
    std::vector<std::shared_ptr<const MeshCollisionBvh>> read(unread.size());
    JobSystem jobs;
    jobs.parallelFor(int(unread.size()), 1, [&](int begin, int end) {
        for (int i = begin; i < end; ++i) read[size_t(i)] = readCollisionShape(unread[size_t(i)]);
    });
    for (size_t i = 0; i < unread.size(); ++i) {
        shapes[unread[i]] = read[i];
        if (read[i]) cache[unread[i]] = read[i];
    }
    return shapes;
}

std::shared_ptr<const MeshCollisionBvh> poleShape(FloorKind kind) {
    MeshData pole;
    for (int k = 0; k < 8; ++k) pole.vertex({k & 1 ? 1.0f : -1.0f, k & 2 ? 1.0f : 0.0f, k & 4 ? 1.0f : -1.0f}, {0, 1, 0}, 0, 0);
    pole.indices = {0, 3, 1, 0, 2, 3, 4, 7, 6, 4, 5, 7, 0, 5, 4, 0, 1, 5, 2, 6, 7, 2, 7, 3, 0, 6, 2, 0, 4, 6, 1, 7, 5, 1, 3, 7};
    auto shape = std::make_shared<MeshCollisionBvh>();
    shape->addMesh(pole, Mat4{}, COL_SOLID, uint8_t(kind));
    shape->build();
    return shape;
}

struct PoleShapes {
    std::shared_ptr<const MeshCollisionBvh> trunk = poleShape(FloorKind::Wood), post = poleShape(FloorKind::Metal);
};

/** A leaning piece is put upright here: only instances that merely turn share their triangles. */
Mat4 uprightTransform(const AuthoredProp& p) {
    return Mat4::translate(p.pos) * Mat4::rotate(Quat::euler(0, p.rotEuler.y, 0));
}

/** The steps in front of every house door, which decoration may stand on but not block. */
class Doorsteps {
public:
    explicit Doorsteps(const AuthoredScene& scene) {
        for (const AuthoredBuilding& b : scene.buildings)
            for (const AuthoredDoor& door : b.doors) cells_[keyOf(cellOf(door.outside.x), cellOf(door.outside.z))].push_back(door.outside);
    }
    bool touchedBy(Vec3 at, float radius) const {
        const int reach = 1 + int(radius / CELL);
        for (int z = cellOf(at.z) - reach; z <= cellOf(at.z) + reach; ++z)
            for (int x = cellOf(at.x) - reach; x <= cellOf(at.x) + reach; ++x) {
                const auto cell = cells_.find(keyOf(x, z));
                if (cell == cells_.end()) continue;
                for (const Vec3& step : cell->second)
                    if (std::abs(step.y - at.y) < STOREY && std::hypot(step.x - at.x, step.z - at.z) < radius) return true;
            }
        return false;
    }

private:
    static constexpr float CELL = 4.0f, STOREY = 3.0f;
    static int cellOf(float v) { return int(std::floor(v / CELL)); }
    static int64_t keyOf(int x, int z) { return (int64_t(x) << 32) ^ int64_t(uint32_t(z)); }
    std::unordered_map<int64_t, std::vector<Vec3>> cells_;
};

/** The ways up through the houses onto their flat roofs, which a dome or chimney of the neighbour may not cut off. */
class RoofStairs {
public:
    explicit RoofStairs(const AuthoredScene& scene) {
        for (const AuthoredBuilding& b : scene.buildings)
            for (size_t i = 1; i < b.roofAccessPath.size(); ++i) addWay(b.roofAccessPath[i - 1], b.roofAccessPath[i]);
    }
    bool runThrough(const Mat4& at, Vec3 scale, const MeshCollisionBvh& shape) const {
        const Vec3 low = shape.boundsMin() * scale, high = shape.boundsMax() * scale;
        const Vec3 middle = at.transformPoint((low + high) * 0.5f);
        const float radius = 0.5f * std::hypot(high.x - low.x, high.z - low.z) + BODY_ROOM;
        const Mat4 inside = at.inverse();
        for (int z = cellOf(middle.z - radius); z <= cellOf(middle.z + radius); ++z)
            for (int x = cellOf(middle.x - radius); x <= cellOf(middle.x + radius); ++x) {
                const auto cell = cells_.find(keyOf(x, z));
                if (cell == cells_.end()) continue;
                for (const Vec3& step : cell->second)
                    if (blocks(inside.transformPoint(step), low, high)) return true;
            }
        return false;
    }

private:
    static constexpr float CELL = 4.0f, STEP = 0.4f, BODY_ROOM = 0.45f, BODY_HEIGHT = 1.9f;
    static int cellOf(float v) { return int(std::floor(v / CELL)); }
    static int64_t keyOf(int x, int z) { return (int64_t(x) << 32) ^ int64_t(uint32_t(z)); }
    static bool blocks(Vec3 p, Vec3 low, Vec3 high) {
        return p.x > low.x - BODY_ROOM && p.x < high.x + BODY_ROOM && p.z > low.z - BODY_ROOM && p.z < high.z + BODY_ROOM && p.y + BODY_HEIGHT > low.y && p.y < high.y;
    }
    void addWay(Vec3 from, Vec3 to) {
        const int steps = 1 + int(length(to - from) / STEP);
        for (int k = 0; k <= steps; ++k) {
            const Vec3 p = lerp3(from, to, float(k) / float(steps));
            cells_[keyOf(cellOf(p.x), cellOf(p.z))].push_back(p);
        }
    }
    std::unordered_map<int64_t, std::vector<Vec3>> cells_;
};

constexpr float ROOM_AT_DOOR = 1.1f, ROOM_UNDER_ARCH = 2.6f;

float footprintOf(const MeshCollisionBvh& shape) {
    const Vec3 low = shape.boundsMin(), high = shape.boundsMax();
    return std::max({std::abs(low.x), std::abs(high.x), std::abs(low.z), std::abs(high.z)});
}

void addDecoration(const AuthoredProp& prop, const PropBody& body, const MeshCollisionBvh* whole, const PoleShapes& poles, const Doorsteps& doors, const RoofStairs& stairs, int breakable, MeshCollisionBvh& out) {
    const Mat4 at = uprightTransform(prop);
    const bool freeStanding = prop.building < 0;
    if (body.shape == PropBody::Shape::Whole) {
        const float broad = std::max(prop.scale.x, prop.scale.z);
        if (!whole || (freeStanding && doors.touchedBy(prop.pos, footprintOf(*whole) * broad + ROOM_AT_DOOR))) return;
        if (prop.storey == STOREY_ROOF && stairs.runThrough(at, {broad, prop.scale.y, broad}, *whole)) return;
        out.addInstance(whole, at * Mat4::scale({broad, prop.scale.y, broad}), COL_WALKABLE | COL_SOLID, prop.building, breakable);
        return;
    }
    const MeshCollisionBvh* pole = (body.trunk ? poles.trunk : poles.post).get();
    for (int k = 0; k < body.poles(); ++k) {
        const Vec3 foot{body.aside * prop.scale.x * float(k == 0 ? -1 : 1), 0, 0};
        if (freeStanding && doors.touchedBy(at.transformPoint(foot), body.poles() > 1 ? ROOM_UNDER_ARCH : body.radius + ROOM_AT_DOOR)) continue;
        out.addInstance(pole, at * Mat4::translate(foot) * Mat4::scale({body.radius * prop.scale.z, body.height * prop.scale.y, body.radius * prop.scale.z}), COL_SOLID, prop.building, breakable);
    }
}

CityNav::PoiKind parsePoiKind(const std::string& k);

constexpr const char* WATER_FILE = "water.json";
constexpr const char* LANDMARK_PREFIX = "/kit/any/prop_";
constexpr float NAV_LEVEL_WEIGHT = 4.0f;
constexpr float INTERIOR_SHELL = 0.4f;

class NavNodeGrid {
public:
    explicit NavNodeGrid(const std::vector<AuthoredNavNode>& nodes) : nodes_(nodes) {
        if (nodes.empty()) return;
        Vec2 low{nodes[0].pos.x, nodes[0].pos.z}, high = low;
        for (const AuthoredNavNode& n : nodes) {
            low = {std::min(low.x, n.pos.x), std::min(low.y, n.pos.z)};
            high = {std::max(high.x, n.pos.x), std::max(high.y, n.pos.z)};
        }
        origin_ = low;
        columns_ = cellOf(high.x - low.x) + 1;
        rows_ = cellOf(high.y - low.y) + 1;
        cells_.resize(size_t(columns_) * size_t(rows_));
        for (size_t i = 0; i < nodes.size(); ++i)
            cells_[index(cellOf(nodes[i].pos.x - low.x), cellOf(nodes[i].pos.z - low.y))].push_back(int(i));
    }

    int nearest(Vec3 p) const {
        Best best;
        const int column = cellOf(p.x - origin_.x), row = cellOf(p.z - origin_.y);
        const int farthest = std::max({column, row, columns_ - 1 - column, rows_ - 1 - row});
        for (int ring = 0; ring <= farthest; ++ring) {
            const float reached = float(ring - 1) * CELL;
            if (best.node >= 0 && ring > 0 && best.cost < reached * reached) break;
            searchRing(p, column, row, ring, best);
        }
        return best.node;
    }

private:
    struct Best {
        int node = -1;
        float cost = 1e30f;
    };
    static constexpr float CELL = 6.0f;
    static int cellOf(float offset) { return int(std::floor(offset / CELL)); }
    size_t index(int column, int row) const { return size_t(row) * size_t(columns_) + size_t(column); }

    void searchRing(Vec3 p, int column, int row, int ring, Best& best) const {
        for (int r = std::max(row - ring, 0); r <= std::min(row + ring, rows_ - 1); ++r) {
            const bool wholeRow = std::abs(r - row) == ring;
            for (int c = column - ring; c <= column + ring; c += wholeRow || ring == 0 ? 1 : 2 * ring)
                if (c >= 0 && c < columns_) searchCell(p, cells_[index(c, r)], best);
        }
    }
    void searchCell(Vec3 p, const std::vector<int>& cell, Best& best) const {
        for (const int i : cell) {
            const Vec3 d = nodes_[size_t(i)].pos - p;
            const float cost = d.x * d.x + d.z * d.z + d.y * d.y * NAV_LEVEL_WEIGHT;
            if (cost < best.cost || (cost == best.cost && i < best.node)) best = {i, cost};
        }
    }

    const std::vector<AuthoredNavNode>& nodes_;
    Vec2 origin_{};
    int columns_ = 0, rows_ = 0;
    std::vector<std::vector<int>> cells_;
};

SpotKind parseSpotKind(const std::string& k) {
    if (k == "Seat") return SpotKind::Seat;
    if (k == "Counter") return SpotKind::Counter;
    if (k == "Craft") return SpotKind::Craft;
    if (k == "Browse") return SpotKind::Browse;
    return SpotKind::Chat;
}

Rect outlineBounds(const std::vector<Vec2>& outline) {
    Rect r{1e9f, 1e9f, -1e9f, -1e9f};
    for (const Vec2& p : outline) r = {std::min(r.x0, p.x), std::min(r.z0, p.y), std::max(r.x1, p.x), std::max(r.z1, p.y)};
    return r;
}

void addAuthoredBuilding(const AuthoredBuilding& ab, CityPlan& city) {
    CityBuilding cb;
    cb.r = outlineBounds(ab.outline);
    cb.baseY = ab.baseY;
    cb.storeys = ab.floors;
    BuildingInterior in;
    in.building = int(city.buildings.size());
    in.inner = {cb.r.x0 + INTERIOR_SHELL, cb.r.z0 + INTERIOR_SHELL, cb.r.x1 - INTERIOR_SHELL, cb.r.z1 - INTERIOR_SHELL};
    in.floorY = 0.0f;
    in.ceilingY = ab.storeys.size() > 1 ? (ab.storeys[1] - ab.baseY) : std::max(4.0f, ab.roofY - ab.baseY);
    in.hasUpperFloor = ab.floors > 1 && ab.storeys.size() > 1;
    in.upperFloorY = in.hasUpperFloor ? (ab.storeys[1] - ab.baseY) : in.ceilingY;
    in.rooms.push_back({in.inner, HouseRoom::Hall});
    for (const AuthoredDoor& d : ab.doors) {
        InteriorDoor door;
        const Vec2 out{d.outside.x, d.outside.z}, inside{d.inside.x, d.inside.z};
        door.normal = normalize(out - inside);
        door.pos = (out + inside) * 0.5f;
        door.exterior = true;
        in.doors.push_back(door);
    }
    for (const AuthoredSpot& s : ab.spots) {
        IndoorSpot spot;
        spot.pos = {s.pos.x, s.pos.y - ab.baseY, s.pos.z};
        spot.yaw = s.yaw;
        spot.floor = uint8_t(std::clamp(s.floor, 0, 255));
        spot.kind = parseSpotKind(s.kind);
        in.spots.push_back(spot);
    }
    city.buildings.push_back(cb);
    city.interiors.push_back(std::move(in));
}

CityNav authoredCityNav(const AuthoredScene& sc) {
    CityNav cn;
    cn.nodes.reserve(sc.navNodes.size());
    for (const AuthoredNavNode& n : sc.navNodes)
        cn.nodes.push_back({{n.pos.x, n.pos.z}, CityNav::NodeKind(std::clamp(n.kind, 0, int(CityNav::NodeKind::Indoor)))});
    for (const AuthoredNavEdge& e : sc.navEdges)
        cn.edges.push_back({e.a, e.b, std::max(1.2f, e.width), CityNav::EdgeKind(std::clamp(e.kind, 0, int(CityNav::EdgeKind::Stairs)))});
    const NavNodeGrid grid(sc.navNodes);
    for (const AuthoredPoi& ap : sc.pois) {
        const int node = grid.nearest(ap.pos);
        if (node < 0) continue;
        cn.pois.push_back({{ap.pos.x, ap.pos.z}, ap.yaw, parsePoiKind(ap.kind), ap.building, node});
    }
    return cn;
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

void numberLandmarks(AuthoredScene& scene) {
    int next = int(scene.buildings.size());
    for (AuthoredProp& prop : scene.props)
        if (prop.building < 0 && prop.lod == LOD_ALWAYS && prop.glb.find(LANDMARK_PREFIX) != std::string::npos) prop.building = next++;
}

int buildingIndex(const AuthoredScene& scene, const std::string& name) {
    for (size_t i = 0; i < scene.buildings.size(); ++i)
        if (scene.buildings[i].name == name) return int(i);
    for (const AuthoredProp& prop : scene.props)
        if (prop.building >= int(scene.buildings.size()) && prop.glb.ends_with("/" + name + ".glb")) return prop.building;
    return -1;
}

bool loadAuthoredMap(MapId id, uint32_t worldSeed, MapPlan& outPlan, AuthoredMapData& outData) {
    outData = AuthoredMapData{};
    const std::string key = authoredMapKey(id);
    const std::string sceneRel = "maps/" + key + "/scene.json";
    const std::string sceneFull = resolveAssetPath(sceneRel);
    if (sceneFull.empty()) return false;
    if (!loadAuthoredScene(sceneFull, outData.scene)) return false;

    numberLandmarks(outData.scene);
    const AuthoredScene& sc = outData.scene;
    if (!sc.terrain.layers.empty()) {
        auto grid = std::make_shared<TerrainGrid>();
        for (const AuthoredTerrainLayer& al : sc.terrain.layers) {
            TerrainLayer layer;
            if (loadTerrainLayer(al.png, al.x0, al.z0, al.cell, al.minY, al.step, layer)) grid->layers.push_back(std::move(layer));
        }
        grid->updateRange();
        if (!grid->empty()) {
            outData.terrain = grid;
            outData.collision.setTerrain(grid);
            outData.collision.setTerrainMaterials(terrainFloors(sc.terrain));
        }
    }
    const CollisionShapes used = collisionShapes(sc.props);
    const PoleShapes poles;
    const Doorsteps doors(sc);
    const RoofStairs stairs(sc);
    for (size_t index = 0; index < sc.props.size(); ++index) {
        const AuthoredProp& prop = sc.props[index];
        const int breakable = prop.building < 0 && breakableKind(prop.glb) ? int(index) : -1;
        if (const std::optional<PropBody> body = bodyOfDecoration(prop)) {
            const auto whole = used.find(prop.glb);
            addDecoration(prop, *body, whole == used.end() ? nullptr : whole->second.get(), poles, doors, stairs, breakable, outData.collision);
            continue;
        }
        if (!blocksOrCarries(prop)) continue;
        const Mat4 xf = propTransform(prop);
        const uint8_t flags = uint8_t((prop.walkable ? COL_WALKABLE : 0) | (prop.collides ? COL_SOLID : 0));
        const auto it = used.find(prop.glb);
        if (!it->second) continue;
        if (!outData.collision.addInstance(it->second.get(), xf, flags, prop.building, breakable)) {
            const GlbAsset* asset = cachedEnvGlb(prop.glb);
            if (!asset) continue;
            for (const GlbPrimitive& gp : asset->primitives) outData.collision.addMesh(gp.mesh, xf, flags, uint8_t(floorKindOf(gp.materialName)), breakable);
        }
    }
    for (auto& [path, shape] : used)
        if (shape) outData.shapes.push_back(shape);
    outData.shapes.push_back(poles.trunk);
    outData.shapes.push_back(poles.post);
    outData.collision.build();

    bool navOk = !sc.navNodes.empty();
    if (!navOk && !sc.navmesh.empty()) {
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
    outData.cityNav = sc.navNodes.empty() ? navMeshToCityNav(outData.navmesh, sc) : authoredCityNav(sc);

    outPlan = MapPlan{};
    outPlan.id = id;
    outPlan.water.load((std::filesystem::path(sceneFull).parent_path() / WATER_FILE).string());
    outPlan.seed = worldSeed;
    outPlan.bounds = {sc.bounds[0], sc.bounds[1], sc.bounds[2], sc.bounds[3]};
    outPlan.spawn = {sc.playerSpawn.x, sc.playerSpawn.z};
    outPlan.spawnYaw = sc.spawnYaw;
    outPlan.spawnY = sc.playerSpawn.y;
    outPlan.city.seed = worldSeed ^ mapInfo(id).salt;
    outPlan.city.theme = int(id);
    outPlan.city.groundY = sc.groundY;
    outPlan.city.bounds = outPlan.bounds;
    outPlan.city.inner = {outPlan.spawn.x - 18.0f, outPlan.spawn.y - 18.0f, outPlan.spawn.x + 18.0f, outPlan.spawn.y + 18.0f};
    outPlan.city.plaza = outPlan.city.inner;
    outPlan.city.spawn = outPlan.spawn;
    outPlan.city.authoredGround = &outData.collision;
    for (const AuthoredBuilding& ab : sc.buildings) addAuthoredBuilding(ab, outPlan.city);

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
            e.floorY = p.pos.y;
            e.yaw = p.yaw;
            e.arrival = e.pos + Vec2{std::sin(p.yaw), std::cos(p.yaw)} * 4.0f;
            e.label = UNDERCITY_DESTINATION;
            outPlan.elevators.push_back(std::move(e));
        }
    }
    std::stable_partition(outPlan.elevators.begin(), outPlan.elevators.end(),
                          [](const ElevatorSite& e) { return e.kind == ElevatorSite::Kind::MapLift; });

    outData.loaded = true;
    return true;
}

}
