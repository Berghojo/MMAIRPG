#include "tests/shared_map.hpp"
#include "tests/test.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "engine/core/jobs.hpp"
#include "engine/gfx/image.hpp"
#include "engine/render/glb_loader.hpp"
#include "engine/render/texcodec.hpp"
#include "engine/world/authored_scene.hpp"
#include "game/content/ground_cover.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/authored_map.hpp"
#include "game/content/buildings.hpp"
#include "game/content/maps.hpp"
#include "game/content/materials.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/travel.hpp"
#include "game/sim/world_sim.hpp"

using namespace mm;

namespace {

const game::MapPlan& cachedMap(game::MapId id) {
    static std::array<game::MapPlan, game::MAP_COUNT> cache;
    static std::array<bool, game::MAP_COUNT> built{};
    const size_t k = size_t(int(id));
    if (!built[k]) {
        cache[k] = game::planMap(id, 1337);
        built[k] = true;
    }
    return cache[k];
}

constexpr float DOOR_CLEAR_HALF_WIDTH = 0.55f;
constexpr float DOOR_PROBE_HEIGHTS[] = {0.4f, 1.2f, 2.1f};
constexpr float WALK_SAMPLE = 0.1f;
constexpr float MAX_STEP = 0.3f;
constexpr float FOOT_RADIUS = 0.25f;
constexpr float MIN_WALKABLE_NORMAL_Y = 0.5f;
constexpr float ROOF_ACCESS_SHARE = 0.6f;
constexpr float MANSARD_TOWN_ROOF_ACCESS_SHARE = 0.5f;
constexpr float BODY_PROBE_HEIGHTS[] = {0.9f, 1.7f};
constexpr int STREET_NODE = 0;
constexpr size_t MIN_LIT_BUILDINGS = 1000;
constexpr float DOOR_NODE_SNAP = 0.9f;

bool walkable(const mm::MeshCollisionBvh& col, Vec3 from, Vec3 to, float& y, bool checkBody) {
    const Vec3 d = to - from;
    const float len = std::sqrt(d.x * d.x + d.z * d.z);
    const int steps = std::max(1, int(std::ceil(len / WALK_SAMPLE)));
    for (int k = 1; k <= steps; ++k) {
        const float t = float(k) / float(steps);
        float next = 0.0f;
        Vec3 n{0, 1, 0};
        if (!col.supportHeight(from.x + d.x * t, from.z + d.z * t, y, MAX_STEP, FOOT_RADIUS, next, &n)) return false;
        if (next < y - MAX_STEP || n.y < MIN_WALKABLE_NORMAL_Y) return false;
        y = next;
    }
    if (!checkBody || len < 1e-3f) return true;
    for (float h : BODY_PROBE_HEIGHTS) {
        float hit = 0.0f;
        const Vec3 origin{from.x, from.y + h, from.z};
        const Vec3 dir = to - from;
        const float dist = std::sqrt(dot(dir, dir));
        if (col.raycast(origin, dir * (1.0f / dist), dist, hit)) return false;
    }
    return true;
}

bool doorOpen(const mm::MeshCollisionBvh& col, const mm::AuthoredDoor& dr) {
    const Vec3 dir = dr.inside - dr.outside;
    const float dist = std::sqrt(dot(dir, dir));
    const Vec3 fwd = dir * (1.0f / dist);
    const Vec3 side{-fwd.z, 0.0f, fwd.x};
    for (float h : DOOR_PROBE_HEIGHTS)
        for (float off : {-DOOR_CLEAR_HALF_WIDTH, 0.0f, DOOR_CLEAR_HALF_WIDTH}) {
            float hit = 0.0f;
            const Vec3 origin = dr.outside + side * off + Vec3{0.0f, h, 0.0f};
            if (col.raycast(origin, fwd, dist, hit)) return false;
        }
    float y = 0.0f;
    if (!col.groundHeight(dr.outside.x, dr.outside.z, dr.outside.y + MAX_STEP, 0.0f, y)) return false;
    if (!walkable(col, Vec3{dr.outside.x, y, dr.outside.z}, dr.inside, y, false)) return false;
    return std::abs(y - dr.inside.y) < MAX_STEP;
}

bool isInside(const mm::AuthoredBuilding& building, const Vec3& p) {
    return p.y > building.baseY && p.y < building.roofY && building.containsXZ(p.x, p.z);
}

bool roofReachable(const mm::MeshCollisionBvh& col, const mm::AuthoredBuilding& b) {
    const std::vector<Vec3>& path = b.roofAccessPath;
    if (path.size() < 2) return false;
    float y = path[0].y;
    for (size_t i = 1; i < path.size(); ++i)
        if (!walkable(col, Vec3{path[i - 1].x, y, path[i - 1].z}, path[i], y, true)) return false;
    return std::abs(y - path.back().y) < MAX_STEP && y >= b.roofY - 0.05f;
}

std::vector<bool> streetReachable(const mm::AuthoredScene& sc) {
    std::vector<std::vector<int>> adj(sc.navNodes.size());
    for (const mm::AuthoredNavEdge& e : sc.navEdges) {
        if (e.a < 0 || e.b < 0 || size_t(e.a) >= adj.size() || size_t(e.b) >= adj.size()) continue;
        adj[size_t(e.a)].push_back(e.b);
        adj[size_t(e.b)].push_back(e.a);
    }
    std::vector<bool> seen(sc.navNodes.size(), false);
    std::vector<int> open;
    for (size_t i = 0; i < sc.navNodes.size(); ++i)
        if (sc.navNodes[i].kind == STREET_NODE) seen[i] = true, open.push_back(int(i));
    while (!open.empty()) {
        const int i = open.back();
        open.pop_back();
        for (int j : adj[size_t(i)])
            if (!seen[size_t(j)]) seen[size_t(j)] = true, open.push_back(j);
    }
    return seen;
}

int64_t navCell(float x, float z) {
    return (int64_t(std::floor(x)) << 32) ^ int64_t(uint32_t(int32_t(std::floor(z))));
}

}

TEST("Karten: jede Haustuer offen, stufenlos begehbar und ans Strassennetz angebunden, Dachtreppen auf die Flachdaecher") {
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        game::MapPlan plan;
        game::AuthoredMapData data;
        CHECK(mmtest::copyMap(game::MapId(i), plan, data));
        if (!data.loaded) continue;
        const mm::AuthoredScene& sc = data.scene;
        const std::vector<bool> reach = streetReachable(sc);
        std::unordered_map<int64_t, std::vector<int>> cells;
        for (size_t n = 0; n < sc.navNodes.size(); ++n) cells[navCell(sc.navNodes[n].pos.x, sc.navNodes[n].pos.z)].push_back(int(n));
        auto connected = [&](const Vec3& p) {
            for (int dx = -1; dx <= 1; ++dx)
                for (int dz = -1; dz <= 1; ++dz) {
                    const auto it = cells.find(navCell(p.x + float(dx), p.z + float(dz)));
                    if (it == cells.end()) continue;
                    for (int n : it->second) {
                        const Vec3 d = sc.navNodes[size_t(n)].pos - p;
                        if (dot(d, d) < DOOR_NODE_SNAP * DOOR_NODE_SNAP && reach[size_t(n)]) return true;
                    }
                }
            return false;
        };
        size_t open = 0, linked = 0, doors = 0, roofs = 0, roofsReached = 0;
        for (const mm::AuthoredBuilding& b : sc.buildings) {
            for (const mm::AuthoredDoor& dr : b.doors) {
                ++doors;
                if (doorOpen(data.collision, dr)) ++open;
                else std::cout << "        versperrte Haustuer: " << sc.id << "/" << b.name << " bei (" << dr.outside.x << ", " << dr.outside.z << ")\n";
                if (connected(dr.outside)) ++linked;
            }
            if (b.roofAccessPath.empty()) continue;
            ++roofs;
            if (roofReachable(data.collision, b)) ++roofsReached;
            else std::cout << "        Dach nicht erreichbar: " << sc.id << "/" << b.name << " bei (" << b.roofAccessPath[0].x << ", " << b.roofAccessPath[0].z << ")\n";
        }
        CHECK_EQ(open, doors);
        CHECK_EQ(linked, doors);
        const float roofShare = game::MapId(i) == game::MapId::Innenstadt ? MANSARD_TOWN_ROOF_ACCESS_SHARE : ROOF_ACCESS_SHARE;
        CHECK(float(roofs) >= roofShare * float(sc.buildings.size()));
        CHECK_EQ(roofsReached, roofs);
    }
}

TEST("Karten: sechs Aetherhaven-Bezirke und Atoxic deterministisch, gueltige Namen und Schluessel") {
    static_assert(game::MAP_COUNT == 7);
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        const game::MapId id = game::MapId(i);
        const game::MapInfo& info = game::mapInfo(id);
        CHECK(info.key && *info.key);
        CHECK(info.name && *info.name);
        CHECK(info.motto && *info.motto);
        const char* expectedCity = id == game::MapId::Atoxic ? "ATOXIC" : "AETHERHAVEN";
        CHECK(std::strcmp(info.city, expectedCity) == 0);
        game::MapId parsed = game::MapId::Count;
        CHECK(game::parseMapId(info.key, parsed));
        CHECK_EQ(int(parsed), i);
        const game::MapPlan& a = cachedMap(id);
        const game::MapPlan b = game::planMap(id, 1337);
        CHECK_EQ(a.city.buildings.size(), b.city.buildings.size());
        CHECK_EQ(a.elevators.size(), b.elevators.size());
        CHECK(a.inBounds(a.spawn.x, a.spawn.y));
    }
    game::MapId dummy = game::MapId::Count;
    CHECK(!game::parseMapId("", dummy));
    CHECK(!game::parseMapId("unbekannt", dummy));
}

TEST("Karten: Aufzugsnetz symmetrisch und alle sieben Karten gegenseitig erreichbar") {
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        const game::MapPlan& m = cachedMap(game::MapId(i));
        for (size_t ei = 0; ei < m.elevators.size(); ++ei) {
            const game::ElevatorSite& e = m.elevators[ei];
            if (e.kind == game::ElevatorSite::Kind::Undercity) {
                CHECK_EQ(i, int(game::MapId::Industriebezirk));
                continue;
            }
            CHECK(e.to != m.id && int(e.to) < game::MAP_COUNT);
            const game::MapPlan& target = cachedMap(e.to);
            CHECK(e.toElevator >= 0 && e.toElevator < int(target.elevators.size()));
            const game::ElevatorSite& back = target.elevators[size_t(e.toElevator)];
            CHECK(back.kind == game::ElevatorSite::Kind::MapLift);
            CHECK_EQ(int(back.to), i);
            CHECK_EQ(back.toElevator, int(ei));
            CHECK(m.inBounds(e.pos.x, e.pos.y, 1.0f));
            CHECK(m.inBounds(e.arrival.x, e.arrival.y, 1.0f));
        }
    }
    CHECK(cachedMap(game::MapId::Industriebezirk).undercityLift() >= 0);

    std::array<bool, game::MAP_COUNT> seen{};
    std::vector<game::MapId> queue{game::MapId::Innenstadt};
    seen[size_t(int(game::MapId::Innenstadt))] = true;
    for (size_t q = 0; q < queue.size(); ++q) {
        const game::MapPlan& m = cachedMap(queue[q]);
        for (const game::ElevatorSite& e : m.elevators) {
            if (e.kind != game::ElevatorSite::Kind::MapLift) continue;
            const size_t k = size_t(int(e.to));
            if (!seen[k]) {
                seen[k] = true;
                queue.push_back(e.to);
            }
        }
    }
    for (int i = 0; i < game::MAP_COUNT; ++i) CHECK(seen[size_t(i)]);
}

TEST("Karten: riesige Bezirke und 100 Prozent begehbare Gebaeude in jedem Bezirk") {
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        const game::MapId id = game::MapId(i);
        const game::MapPlan& m = cachedMap(id);
        if (m.info().kind == game::MapKind::District) {
            CHECK(m.city.bounds.width() >= 420.0f);
            CHECK(m.city.bounds.depth() >= 420.0f);
        } else {
            CHECK(m.bounds.width() >= 900.0f);
        }
        CHECK(!m.city.buildings.empty());
        CHECK_EQ(m.city.interiors.size(), m.city.buildings.size());
        for (size_t b = 0; b < m.city.buildings.size(); ++b) {
            const game::BuildingInterior& in = m.city.interiors[b];
            CHECK(in.walkable());
            bool hasExterior = false;
            for (const game::InteriorDoor& d : in.doors)
                if (d.exterior) hasExterior = true;
            CHECK(hasExterior);
        }
        const std::vector<mm::StaticInstance> inst = game::cityInstances(m.city);
        CHECK(inst.size() < 200000);
        CHECK(m.lights.size() < 60000);
        auto hasPiece = [&](game::Piece piece) {
            return std::any_of(inst.begin(), inst.end(), [&](const mm::StaticInstance& s) { return int(s.params[0]) == int(piece); });
        };
        if (id == game::MapId::Innenstadt) CHECK(hasPiece(game::Piece::GrandCathedral) && hasPiece(game::Piece::ClockCitadel));
        if (id == game::MapId::Industriebezirk) CHECK(hasPiece(game::Piece::FoundryReactor) && hasPiece(game::Piece::StoneViaduct));
        if (id == game::MapId::Hafenviertel) CHECK(hasPiece(game::Piece::DrydockGantry) && hasPiece(game::Piece::HarborShip));
        if (id == game::MapId::Wissenschaftsbezirk) CHECK(hasPiece(game::Piece::ObservatoryDome) && hasPiece(game::Piece::AetherOrrery));
        if (id == game::MapId::DieTiefe) CHECK(hasPiece(game::Piece::StoneViaduct));
        if (id == game::MapId::Aussenbezirk) CHECK(hasPiece(game::Piece::Windmill));
    }
}

TEST("Karten: handmodellierte Bezirke mit Wegenetz, Haustueren und Rueckweg im Transit") {
    std::array<AuthoredScene, game::MAP_COUNT> scenes;
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        const std::string path = game::resolveAssetPath(std::string("maps/") + game::authoredMapKey(game::MapId(i)) + "/scene.json");
        CHECK(!path.empty());
        if (path.empty()) return;
        CHECK(loadAuthoredScene(path, scenes[size_t(i)]));
    }
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        const AuthoredScene& sc = scenes[size_t(i)];
        const float w = sc.bounds[2] - sc.bounds[0];
        const float d = sc.bounds[3] - sc.bounds[1];
        CHECK(w >= 1750.0f);
        CHECK(d >= 1750.0f);
        CHECK(w * d >= 3000000.0f);
        CHECK(sc.playerSpawn.x > sc.bounds[0] && sc.playerSpawn.x < sc.bounds[2]);
        CHECK(sc.playerSpawn.z > sc.bounds[1] && sc.playerSpawn.z < sc.bounds[3]);
        CHECK(sc.navNodes.size() >= 12000u);
        CHECK(sc.navEdges.size() * 10 >= sc.navNodes.size() * 9);
        CHECK(sc.buildings.size() >= 1000u);
        size_t walkable = 0;
        float maxHeight = 0.0f;
        for (const AuthoredBuilding& b : sc.buildings) {
            if (!b.doors.empty() && b.outline.size() >= 3 && !b.storeys.empty() && b.roofY > b.baseY) ++walkable;
            maxHeight = std::max(maxHeight, b.roofY - b.baseY);
        }
        CHECK_EQ(walkable, sc.buildings.size());
        CHECK(maxHeight >= 22.0f);
        int transit = 0;
        for (const AuthoredPoi& p : sc.pois) {
            if (p.kind != "lift" && p.kind != "station") continue;
            ++transit;
            game::MapId to = game::MapId::Count;
            CHECK(game::parseMapId(p.targetMap, to));
            if (to == game::MapId::Count) continue;
            CHECK(p.pos.x > sc.bounds[0] && p.pos.x < sc.bounds[2] && p.pos.z > sc.bounds[1] && p.pos.z < sc.bounds[3]);
            const AuthoredScene& back = scenes[size_t(int(to))];
            const std::string self = game::authoredMapKey(game::MapId(i));
            CHECK(std::any_of(back.pois.begin(), back.pois.end(), [&](const AuthoredPoi& q) { return q.targetMap == self && q.kind == p.kind; }));
        }
        CHECK(transit > 0);
    }
}

TEST("Aufzug: Zustandsmaschine, Blende, Gitter und Tausch-Schritt") {
    game::Travel tr;
    CHECK(!tr.active());
    CHECK_EQ(tr.fade(), 0.0f);
    CHECK_EQ(tr.gate(), 0.0f);
    CHECK(tr.start(game::MapId::Innenstadt, 0, game::MapId::Industriebezirk, 0));
    CHECK(!tr.start(game::MapId::Innenstadt, 1, game::MapId::DieTiefe, 0));
    CHECK(tr.phase() == game::Travel::Phase::Closing);
    tr.update(game::Travel::CLOSE_TIME + 0.01f);
    CHECK(tr.phase() == game::Travel::Phase::Descending);
    tr.update(game::Travel::DESCEND_TIME + 0.01f);
    CHECK(tr.phase() == game::Travel::Phase::Loading);
    CHECK(tr.swapNow());
    CHECK_EQ(tr.fade(), 1.0f);
    CHECK_EQ(tr.gate(), 1.0f);
    CHECK_EQ(tr.inCage(), 1.0f);
    CHECK(tr.cageOffset() < -5.0f);
    tr.update(1.0f);
    CHECK(tr.swapNow());
    tr.loaded();
    CHECK(tr.phase() == game::Travel::Phase::Arriving);
    CHECK_EQ(tr.elevator(), 0);
    tr.update(game::Travel::ARRIVE_TIME + 0.01f);
    CHECK(tr.phase() == game::Travel::Phase::Opening);
    tr.update(game::Travel::OPEN_TIME + 0.01f);
    CHECK(!tr.active());
    CHECK_EQ(tr.fade(), 0.0f);
    CHECK_EQ(tr.gate(), 0.0f);
    CHECK_EQ(tr.inCage(), 0.0f);
    CHECK_EQ(tr.cageOffset(), 0.0f);
}

TEST("Karten: Bahnhoefe verbinden Bezirke einer Ebene, Aufzuege fuehren in die Tiefe") {
    int trains = 0, lifts = 0;
    for (const game::MapLink& link : game::mapLinks()) {
        const bool sameLevel = game::mapLevel(link.a) == game::mapLevel(link.b);
        CHECK((link.mode() == game::TransitMode::Train) == sameLevel);
        const bool underground = link.a == game::MapId::DieTiefe || link.b == game::MapId::DieTiefe || link.a == game::MapId::Atoxic ||
                                 link.b == game::MapId::Atoxic;
        CHECK((link.mode() == game::TransitMode::Elevator) == underground);
        (link.mode() == game::TransitMode::Train ? trains : lifts)++;
    }
    CHECK(trains >= 5);
    CHECK(lifts >= 3);
    CHECK(game::mapLevel(game::MapId::Atoxic) < game::mapLevel(game::MapId::DieTiefe));
    CHECK(game::mapLevel(game::MapId::DieTiefe) < game::mapLevel(game::MapId::Innenstadt));

    std::array<bool, game::MAP_COUNT> byTrain{};
    std::vector<game::MapId> queue{game::MapId::Innenstadt};
    byTrain[size_t(int(game::MapId::Innenstadt))] = true;
    for (size_t q = 0; q < queue.size(); ++q) {
        const game::MapPlan& m = cachedMap(queue[q]);
        for (const game::ElevatorSite& e : m.elevators) {
            if (e.kind != game::ElevatorSite::Kind::MapLift) continue;
            CHECK(e.mode == game::transitBetween(m.id, e.to));
            if (e.mode != game::TransitMode::Train || byTrain[size_t(int(e.to))]) continue;
            byTrain[size_t(int(e.to))] = true;
            queue.push_back(e.to);
        }
    }
    for (int i = 0; i < game::MAP_COUNT; ++i) CHECK(byTrain[size_t(i)] == (game::mapLevel(game::MapId(i)) == 0));
}

TEST("Bahnfahrt: Zug faehrt aus, Ladeschirm, Zug faehrt ein; der Aufzug bleibt senkrecht") {
    game::Travel train;
    CHECK(train.start(game::MapId::Innenstadt, 0, game::MapId::Hafenviertel, 1, game::TransitMode::Train));
    CHECK(train.mode() == game::TransitMode::Train);
    train.update(game::Travel::CLOSE_TIME + 0.01f);
    CHECK_EQ(train.trainOffset(), 0.0f);
    train.update(game::Travel::DESCEND_TIME * 0.5f);
    const float leaving = train.trainOffset();
    CHECK(leaving > 0.0f);
    train.update(game::Travel::DESCEND_TIME * 0.5f + 0.01f);
    CHECK(train.swapNow());
    CHECK(train.trainOffset() >= leaving);
    CHECK_EQ(train.cageOffset(), 0.0f);
    train.loaded();
    CHECK(train.trainOffset() < 0.0f);
    train.update(game::Travel::ARRIVE_TIME + 0.01f);
    CHECK_EQ(train.trainOffset(), 0.0f);

    game::Travel lift;
    CHECK(lift.start(game::MapId::Innenstadt, 1, game::MapId::DieTiefe, 0, game::TransitMode::Elevator));
    lift.update(game::Travel::CLOSE_TIME + 0.01f);
    lift.update(game::Travel::DESCEND_TIME + 0.01f);
    CHECK(lift.cageOffset() < -5.0f);
    CHECK_EQ(lift.trainOffset(), 0.0f);
}

TEST("Karten: WorldSim::changeMap wechselt Bezirk, Gruppe bleibt erhalten, Aufzug blockiert") {
    const game::MapPlan& stadt = cachedMap(game::MapId::Innenstadt);
    const game::MapPlan& wissen = cachedMap(game::MapId::Wissenschaftsbezirk);
    const game::MapPlan& tiefe = cachedMap(game::MapId::DieTiefe);

    game::WorldSim sim(stadt.hf, 1337, [](float, float, float, std::vector<Collider>&) {});
    sim.setMap(&stadt);
    sim.spawnPlayer("P", stadt.spawn, game::ClassId::Klinge, game::Sex::Female);
    sim.fillParty(3);
    CHECK_EQ(sim.actors().size(), size_t(3));
    CHECK_EQ(sim.nearElevator(), -1);

    const game::ElevatorSite& lift = stadt.elevators[0];
    sim.changeMap(&stadt, nullptr, lift.arrival, lift.yaw);
    CHECK_EQ(sim.nearElevator(), 0);
    const Vec2 toLift = normalize(lift.pos - Vec2{sim.player().anim.pos.x, sim.player().anim.pos.z});
    for (int step = 0; step < 90; ++step) {
        game::PlayerInput in;
        in.move = toLift;
        sim.update(1.0f / 60, in);
    }
    CHECK(length(Vec2{sim.player().anim.pos.x, sim.player().anim.pos.z} - lift.vehicleCentre()) >= game::ELEVATOR_RADIUS - 0.05f);
    CHECK(stadt.inBounds(sim.player().anim.pos.x, sim.player().anim.pos.z));

    const game::ElevatorSite& dst = wissen.elevators[0];
    sim.changeMap(&wissen, nullptr, dst.arrival, dst.yaw);
    CHECK(sim.map() == &wissen);
    CHECK_EQ(sim.actors().size(), size_t(3));
    CHECK(wissen.inBounds(sim.player().anim.pos.x, sim.player().anim.pos.z));

    const game::ElevatorSite& deep = tiefe.elevators[0];
    sim.changeMap(&tiefe, nullptr, deep.arrival, deep.yaw);
    CHECK(sim.actors().size() > 3);
}

TEST("Innenraeume: Treppen begehbar und zweites Stockwerk in mehrstoeckigen Gebaeuden") {
    const game::MapPlan& stadt = cachedMap(game::MapId::Innenstadt);
    const game::BuildingInterior* target = nullptr;
    float baseY = stadt.city.groundY;
    for (size_t i = 0; i < stadt.city.interiors.size(); ++i) {
        const game::BuildingInterior& in = stadt.city.interiors[i];
        if (in.hasUpperFloor && !in.stairs.empty()) {
            target = &in;
            baseY = stadt.city.buildings[i].baseY;
            break;
        }
    }
    CHECK(target != nullptr);
    const game::StairFlight& sf = target->stairs[0];
    const Vec2 dir = normalize(sf.top - sf.bottom);
    const Vec2 start = sf.bottom + dir * 0.1f;

    game::WorldSim sim(stadt.hf, 1337, [](float, float, float, std::vector<Collider>&) {});
    sim.setMap(&stadt);
    sim.spawnPlayer("P", start, game::ClassId::Klinge, game::Sex::Female);
    sim.player().anim.pos = {start.x, baseY + target->floorY, start.y};
    CHECK_NEAR(sim.player().anim.pos.y, baseY + target->floorY, 0.25f);

    for (int step = 0; step < 120; ++step) {
        game::PlayerInput in;
        in.move = dir;
        sim.update(1.0f / 60.0f, in);
        if (sim.player().anim.pos.y >= baseY + game::CityPlan::GROUND_STOREY - 0.15f) break;
    }
    CHECK(sim.player().anim.pos.y >= baseY + game::CityPlan::GROUND_STOREY - 0.15f);
    CHECK(target->inner.contains(sim.player().anim.pos.x, sim.player().anim.pos.z));
    for (int step = 0; step < 15; ++step) {
        game::PlayerInput in;
        in.move = dir;
        sim.update(1.0f / 60.0f, in);
    }
    CHECK_NEAR(sim.player().anim.pos.y, baseY + target->upperFloorY, 0.2f);
}

TEST("Karten: gestufte Strassenhoehen in allen Stadtbezirken und stetige Tuerstufen") {
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        const game::MapPlan& m = cachedMap(game::MapId(i));
        if (m.info().kind != game::MapKind::District) continue;
        float lo = 1e9f, hi = -1e9f;
        for (float z = m.city.inner.z0; z <= m.city.inner.z1; z += 16.0f)
            for (float x = m.city.inner.x0; x <= m.city.inner.x1; x += 16.0f) {
                const float h = m.city.groundAt(x, z);
                lo = std::min(lo, h);
                hi = std::max(hi, h);
            }
        CHECK(hi - lo >= 6.0f);
        for (size_t b = 0; b < m.city.buildings.size(); ++b) {
            const game::CityBuilding& cb = m.city.buildings[b];
            CHECK(cb.baseY >= m.city.groundAt(cb.r.x0, cb.r.z0));
            CHECK(cb.baseY >= m.city.groundAt(cb.r.x1, cb.r.z1));
        }
        int stoops = 0;
        for (size_t b = 0; b < m.city.interiors.size(); ++b) {
            const game::BuildingInterior& in = m.city.interiors[b];
            const float bf = m.city.buildings[b].baseY + in.floorY;
            for (const game::InteriorDoor& d : in.doors) {
                if (!d.exterior) continue;
                const Vec2 outP = d.pos + d.normal * 0.8f;
                const float hOut = m.city.floorHeight(outP.x, outP.y, bf);
                CHECK(hOut <= bf + 0.05f);
                CHECK(hOut >= m.city.groundAt(outP.x, outP.y) - 0.05f);
                if (bf - m.city.groundAt(d.pos.x, d.pos.y) > 0.1f) ++stoops;
            }
        }
        CHECK(stoops > 10);
    }
}

TEST("Innenraeume: Gebaeude sind voller Leben mit sichtbaren NPCs auf beiden Stockwerken") {
    const game::MapPlan& stadt = cachedMap(game::MapId::Innenstadt);
    const game::CityNav nav = game::cityNav(stadt.city);
    auto makeSim = [&]() {
        game::NpcWorld nw;
        nw.city = &stadt.city;
        nw.blocked = [&](float x, float z) { return stadt.city.blocked(x, z, 0.3f); };
        nw.reachable = [&](float x, float z) { return stadt.city.reachable(x, z); };
        nw.height = [&](float x, float z) { return stadt.city.floorHeight(x, z, stadt.city.groundAt(x, z)); };
        auto s = std::make_unique<game::NpcSim>(nav, 1337u, std::move(nw));
        s->populate(400, 16.5f);
        return s;
    };
    auto a = makeSim();
    auto b = makeSim();
    int visibleIndoor = 0, floor0 = 0, floor1 = 0, b0 = 0, b5 = 0, talkId = -1;
    for (const game::Npc& n : a->npcs()) {
        if (!n.indoors || n.hidden) continue;
        ++visibleIndoor;
        if (talkId < 0) talkId = n.id;
        if (n.building == 0) ++b0;
        if (n.building == 5) ++b5;
        if (n.indoorFloor == 0) ++floor0;
        if (n.indoorFloor == 1 && n.y >= stadt.city.buildings[size_t(n.building)].baseY + game::CityPlan::GROUND_STOREY - 0.1f) ++floor1;
    }
    CHECK(visibleIndoor >= 80);
    CHECK(floor0 >= 20);
    CHECK(floor1 >= 10);
    CHECK(b0 >= 1);
    CHECK(b5 >= 1);
    CHECK(talkId >= 0);
    CHECK(a->talk(talkId, 1));
    CHECK(!a->barks().empty());

    mm::JobSystem jobs(4);
    for (int t = 0; t < 300; ++t) {
        a->update(1.0f / 60.0f, 16.5f, nullptr, nullptr);
        b->update(1.0f / 60.0f, 16.5f, nullptr, &jobs);
    }
    CHECK_EQ(a->stateHash(), b->stateHash());
}

TEST("Fenster: Gebaeudeglas ist BLEND mit RGBA-Textur und beleuchtete Raeume haben Innenlichter") {
    for (const char* rel : {"models/env/kit/baroque/wall_win_34.glb", "models/env/kit/civic/wall_win_34.glb",
                            "models/env/kit/science/wall_win_34.glb", "models/env/kit/brick/wall_shop_40.glb"}) {
        const std::string full = game::resolveAssetPath(rel);
        CHECK(!full.empty());
        mm::GlbAsset asset;
        CHECK(mm::loadGlbAsset(full, asset));
        bool foundGlass = false;
        for (size_t i = 0; i < asset.materials.size(); ++i) {
            const mm::GlbMaterial& mat = asset.materials[i];
            if (mat.name.rfind("glass_", 0) != 0) continue;
            foundGlass = true;
            CHECK(mat.alphaMode == mm::GlbAlphaMode::Blend);
            CHECK(mat.doubleSided);
            CHECK(mat.baseColorTex >= 0 && size_t(mat.baseColorTex) < asset.images.size());
            const auto& imgBytes = asset.images[size_t(mat.baseColorTex)].bytes;
            mm::DecodedImage img;
            CHECK(mm::decodePng(imgBytes.data(), imgBytes.size(), img));
            size_t transparent = 0, opaque = 0;
            for (size_t k = 3; k < img.rgba.size(); k += 4) {
                transparent += img.rgba[k] < 128;
                opaque += img.rgba[k] == 255;
            }
            CHECK(transparent > 0u);
            CHECK(opaque > 0u);
            for (const mm::GlbPrimitive& p : asset.primitives)
                if (p.materialIndex == int(i)) CHECK_EQ(p.mesh.indices.size() / 3, size_t(2));
        }
        CHECK(foundGlass);
    }
    mm::AuthoredScene sc;
    const std::string scenePath = game::resolveAssetPath("maps/innenstadt/scene.json");
    CHECK(mm::loadAuthoredScene(scenePath, sc));
    CHECK(sc.lights.size() >= 200u);
    constexpr float MIN_LIT_BUILDING_SHARE = 0.9f;
    const auto litBuildings = std::count_if(sc.buildings.begin(), sc.buildings.end(), [&sc](const mm::AuthoredBuilding& building) {
        return std::any_of(sc.lights.begin(), sc.lights.end(), [&](const mm::AuthoredLight& light) { return isInside(building, light.pos); });
    });
    CHECK(size_t(litBuildings) >= MIN_LIT_BUILDINGS);
    CHECK(float(litBuildings) >= MIN_LIT_BUILDING_SHARE * float(sc.buildings.size()));
}

TEST("Karten: Bezirke besitzen vertikale Mehrgeschoss-Architektur und Dachkronen fuer die Skyline") {
    for (const char* rel : {"models/env/kit/civic/crown_spire.glb", "models/env/kit/science/crown_dome.glb",
                            "models/env/kit/baroque/crown_turret.glb", "models/env/kit/harbor/crown_cupola.glb",
                            "models/env/kit/soot/crown_stack.glb"}) {
        const std::string full = game::resolveAssetPath(rel);
        CHECK(!full.empty());
        mm::GlbAsset asset;
        CHECK(mm::loadGlbAsset(full, asset));
        CHECK(!asset.primitives.empty());
    }
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        mm::AuthoredScene sc;
        const std::string path = game::resolveAssetPath(std::string("maps/") + game::authoredMapKey(game::MapId(i)) + "/scene.json");
        CHECK(mm::loadAuthoredScene(path, sc));
        int maxFloors = 0;
        size_t tall = 0;
        for (const mm::AuthoredBuilding& b : sc.buildings) {
            maxFloors = std::max(maxFloors, b.floors);
            if (b.floors >= 5) ++tall;
        }
        const bool palaceTown = game::MapId(i) == game::MapId::Innenstadt;
        CHECK(maxFloors >= (palaceTown ? 6 : 8));
        CHECK(tall >= 400u);
        CHECK(sc.lights.size() < 60000u);
    }
}

namespace {
constexpr float HOUSE_BAY = 3.0f;
constexpr size_t TOWN_FRONT_TRIANGLES_PER_BAY = 3500;

mm::GlbAsset townPiece(const std::string& family, const std::string& piece) {
    mm::GlbAsset asset;
    const std::string path = game::resolveAssetPath("models/env/kit/" + family + "/" + piece + ".glb");
    CHECK(!path.empty());
    CHECK(mm::loadGlbAsset(path, asset));
    return asset;
}

bool triangleTouches(const mm::MeshData& mesh, size_t first, Vec3 lo, Vec3 hi) {
    Vec3 triangleLo{1e9f, 1e9f, 1e9f}, triangleHi{-1e9f, -1e9f, -1e9f};
    for (size_t k = 0; k < 3; ++k) {
        const mm::MeshVertex& v = mesh.vertices[mesh.indices[first + k]];
        const Vec3 p{v.px, v.py, v.pz};
        triangleLo = {std::min(triangleLo.x, p.x), std::min(triangleLo.y, p.y), std::min(triangleLo.z, p.z)};
        triangleHi = {std::max(triangleHi.x, p.x), std::max(triangleHi.y, p.y), std::max(triangleHi.z, p.z)};
    }
    return triangleLo.x < hi.x && triangleHi.x > lo.x && triangleLo.y < hi.y && triangleHi.y > lo.y && triangleLo.z < hi.z && triangleHi.z > lo.z;
}
}  // namespace

TEST("Stadthaeuser: modellierte Fronten halten Breite und Budget ein, und die Haustuer bleibt frei") {
    for (const std::string family : {"palace", "residence", "minster"})
        for (int bays = 2; bays <= 7; ++bays) {
            const std::string suffix = "_" + std::to_string(bays);
            const float width = HOUSE_BAY * float(bays), doorCentre = HOUSE_BAY * (float(bays / 2) + 0.5f);
            for (const char* piece : {"front_ground_40", "front_ground_34", "side_ground_40", "side_ground_34", "front_nobile", "front_mid", "front_attic"}) {
                const mm::GlbAsset asset = townPiece(family, piece + suffix);
                const bool hasDoor = std::string(piece).rfind("front_ground", 0) == 0;
                size_t triangles = 0, doorBlockers = 0;
                for (const mm::GlbPrimitive& primitive : asset.primitives) {
                    const mm::MeshData& mesh = primitive.mesh;
                    triangles += mesh.indices.size() / 3;
                    for (const mm::MeshVertex& v : mesh.vertices) CHECK(v.px > -0.5f && v.px < width + 0.5f && std::isfinite(v.py));
                    for (size_t i = 0; hasDoor && i + 2 < mesh.indices.size(); i += 3)
                        doorBlockers += triangleTouches(mesh, i, {doorCentre - 0.75f, 0.1f, -0.4f}, {doorCentre + 0.75f, 2.3f, 0.3f});
                }
                CHECK(triangles > 0u);
                CHECK(triangles <= TOWN_FRONT_TRIANGLES_PER_BAY * size_t(bays));
                CHECK_EQ(doorBlockers, size_t(0));
            }
        }
}

TEST("Karten: handmodellierte Bezirke sind ueber begehbare Himmelsbruecken in der Hoehe verbunden") {
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        const game::MapId id = game::MapId(i);
        mm::AuthoredScene sc;
        const std::string path = game::resolveAssetPath(std::string("maps/") + game::authoredMapKey(id) + "/scene.json");
        CHECK(mm::loadAuthoredScene(path, sc));
        int skybridges = 0;
        for (const mm::AuthoredNavEdge& e : sc.navEdges) {
            if (e.kind != 0 || e.a < 0 || e.b < 0) continue;
            if (size_t(e.a) >= sc.navNodes.size() || size_t(e.b) >= sc.navNodes.size()) continue;
            const mm::AuthoredNavNode& na = sc.navNodes[size_t(e.a)];
            const mm::AuthoredNavNode& nb = sc.navNodes[size_t(e.b)];
            if (na.kind != 1 || nb.kind != 1) continue;
            if (std::abs(na.pos.y - nb.pos.y) > 0.05f) continue;
            const float dx = nb.pos.x - na.pos.x, dz = nb.pos.z - na.pos.z;
            const float span = std::sqrt(dx * dx + dz * dz);
            if (span < 5.0f || span > 45.0f) continue;
            const float mx = 0.5f * (na.pos.x + nb.pos.x), mz = 0.5f * (na.pos.z + nb.pos.z);
            float nearGround = 1e9f;
            for (const mm::AuthoredBuilding& b : sc.buildings) {
                if (b.doors.empty()) continue;
                const float bdx = b.doors[0].outside.x - mx, bdz = b.doors[0].outside.z - mz;
                if (bdx * bdx + bdz * bdz <= 1600.0f) nearGround = std::min(nearGround, b.baseY);
            }
            if (nearGround < 1e8f && na.pos.y >= nearGround + 5.0f) ++skybridges;
        }
        if (id == game::MapId::Aussenbezirk) CHECK(skybridges >= 1);
        else CHECK(skybridges >= 2);
    }
}

TEST("Karten: jeder Bezirk traegt passende Vegetation") {
    struct FloraExpect {
        game::MapId id;
        const char* primary;
        const char* accent;
        int minTotal;
    };
    const FloraExpect expected[] = {
        {game::MapId::Innenstadt, "prop_cypress.glb", "prop_planter_baroque.glb", 45},
        {game::MapId::Industriebezirk, "prop_tree_soot.glb", "prop_planter_iron.glb", 80},
        {game::MapId::Hafenviertel, "prop_tree_coastal.glb", "prop_bush_coastal.glb", 70},
        {game::MapId::DieTiefe, "prop_tree_soot.glb", "prop_bush_moss.glb", 80},
        {game::MapId::Wissenschaftsbezirk, "prop_tree_botanical.glb", "prop_planter_botanical.glb", 80},
        {game::MapId::Aussenbezirk, "prop_tree_autumn.glb", "prop_bush_wild.glb", 80},
        {game::MapId::Atoxic, "prop_mushroom_giant.glb", "prop_planter_atoxic.glb", 100},
    };
    for (const FloraExpect& ex : expected) {
        mm::AuthoredScene sc;
        const std::string path = game::resolveAssetPath(std::string("maps/") + game::authoredMapKey(ex.id) + "/scene.json");
        CHECK(mm::loadAuthoredScene(path, sc));
        int primaryCount = 0, accentCount = 0;
        for (const mm::AuthoredProp& p : sc.props) {
            if (p.glb.ends_with(ex.primary)) ++primaryCount;
            if (p.glb.ends_with(ex.accent)) ++accentCount;
        }
        CHECK(primaryCount >= 10);
        CHECK(accentCount >= 10);
        CHECK(primaryCount + accentCount >= ex.minTotal);
    }
}

TEST("Karten: jeder Bezirk besitzt sein Hauptwahrzeichen und kuratierte Monumente") {
    struct LandmarkExpect {
        game::MapId id;
        const char* centerpiece;
    };
    const LandmarkExpect expected[] = {
        {game::MapId::Innenstadt, "prop_clocktower_imperial.glb"},
        {game::MapId::Innenstadt, "prop_koenigsdom.glb"},
        {game::MapId::Innenstadt, "prop_kuppelpalast.glb"},
        {game::MapId::Innenstadt, "prop_twin_minster.glb"},
        {game::MapId::Innenstadt, "prop_aether_clock_spire.glb"},
        {game::MapId::Innenstadt, "prop_steam_works.glb"},
        {game::MapId::Industriebezirk, "prop_steam_works.glb"},
        {game::MapId::Hafenviertel, "prop_twin_minster.glb"},
        {game::MapId::Wissenschaftsbezirk, "prop_aether_clock_spire.glb"},
        {game::MapId::Industriebezirk, "prop_blast_furnace_titan.glb"},
        {game::MapId::Hafenviertel, "prop_lighthouse_harbor.glb"},
        {game::MapId::DieTiefe, "prop_viaduct_arch_gate.glb"},
        {game::MapId::Wissenschaftsbezirk, "prop_aether_observatory.glb"},
        {game::MapId::Aussenbezirk, "prop_grand_wind_mill.glb"},
        {game::MapId::Atoxic, "prop_reactor_cathedral.glb"},
    };
    const char* bespoke[] = {
        "prop_clocktower_imperial.glb", "prop_blast_furnace_titan.glb", "prop_lighthouse_harbor.glb",
        "prop_aether_observatory.glb", "prop_viaduct_arch_gate.glb", "prop_grand_wind_mill.glb",
        "prop_reactor_cathedral.glb", "prop_triumphal_arch.glb", "prop_rotunda_pavilion.glb",
        "prop_bell_campanile.glb", "prop_obelisk_monument.glb", "prop_airship_mooring_mast.glb",
        "prop_statue_colossus.glb", "prop_tesla_spire.glb", "prop_glass_conservatory.glb",
        "prop_celestial_armillary.glb", "prop_alchemical_alembic.glb", "prop_gasholder_frame.glb",
        "prop_steam_hammer_gantry.glb", "prop_cooling_tower_hyper.glb", "prop_cogwheel_monument.glb",
        "prop_harbor_gantry_crane.glb", "prop_sea_watch_bastion.glb", "prop_maritime_signal_mast.glb",
        "prop_drydock_arch.glb", "prop_stone_watch_keep.glb", "prop_chapel_bell_gable.glb",
        "prop_granary_silo_pair.glb", "prop_wooden_wind_pump.glb", "prop_canyon_lift_tower.glb",
        "prop_sewer_siphon_dome.glb", "prop_hanging_lantern_pylon.glb", "prop_aether_condenser_tower.glb",
        "prop_cavern_drill_rig.glb", "prop_spore_cultivation_vat.glb", "prop_subterranean_relay_arch.glb",
    };
    for (const LandmarkExpect& ex : expected) {
        mm::AuthoredScene sc;
        const std::string path = game::resolveAssetPath(std::string("maps/") + game::authoredMapKey(ex.id) + "/scene.json");
        CHECK(mm::loadAuthoredScene(path, sc));
        bool foundCenter = false;
        int totalLandmarks = 0;
        for (const mm::AuthoredProp& p : sc.props) {
            if (p.glb.ends_with(ex.centerpiece)) {
                CHECK(p.lod == mm::LOD_ALWAYS);
                foundCenter = true;
            }
            for (const char* name : bespoke) {
                if (p.glb.ends_with(name)) {
                    CHECK(p.lod == mm::LOD_ALWAYS);
                    ++totalLandmarks;
                    break;
                }
            }
        }
        CHECK(foundCenter);
        CHECK(totalLandmarks >= 5);
    }
}

TEST("Karten: jeder Bezirk traegt seine eigenen handgebauten Bauwerke und Dekorationen") {
    struct SignatureSet {
        game::MapId id;
        std::vector<const char*> architecture;
        std::vector<const char*> decoration;
    };
    const SignatureSet sets[] = {
        {game::MapId::Innenstadt, {"prop_senate_palace.glb"}, {"prop_imperial_colonnade.glb", "prop_royal_carriage.glb"}},
        {game::MapId::Industriebezirk, {"prop_rolling_mill.glb", "prop_coal_tipple.glb"}, {"prop_ladle_wagon.glb", "prop_pipe_bridge.glb"}},
        {game::MapId::Hafenviertel, {"prop_trade_exchange.glb", "prop_tide_clock.glb"}, {"prop_whale_skeleton.glb", "prop_net_drying_rack.glb"}},
        {game::MapId::DieTiefe, {"prop_lantern_tenement.glb", "prop_scrap_temple.glb"}, {"prop_neon_gateway.glb", "prop_noodle_stall.glb"}},
        {game::MapId::Wissenschaftsbezirk, {"prop_aether_wheel_hall.glb", "prop_grand_library.glb"}, {"prop_aether_orrery.glb", "prop_specimen_dome.glb"}},
        {game::MapId::Aussenbezirk, {"prop_great_barn.glb", "prop_field_shrine.glb"}, {"prop_steam_harvester.glb", "prop_hay_wagon.glb"}},
        {game::MapId::Atoxic, {"prop_smelter_cascade.glb", "prop_colossus_archive.glb"}, {"prop_containment_coil.glb", "prop_crystal_lantern.glb"}},
    };
    for (const SignatureSet& home : sets) {
        mm::AuthoredScene sc;
        CHECK(mm::loadAuthoredScene(game::resolveAssetPath(std::string("maps/") + game::authoredMapKey(home.id) + "/scene.json"), sc));
        for (const SignatureSet& owner : sets) {
            const bool atHome = owner.id == home.id;
            for (const char* piece : owner.architecture) {
                int placed = 0;
                for (const mm::AuthoredProp& p : sc.props) {
                    if (!p.glb.ends_with(piece)) continue;
                    CHECK(p.lod == mm::LOD_ALWAYS);
                    ++placed;
                }
                CHECK_EQ(placed > 0, atHome);
            }
            for (const char* piece : owner.decoration) {
                const auto isPiece = [&](const mm::AuthoredProp& p) { return p.glb.ends_with(piece); };
                CHECK_EQ(std::any_of(sc.props.begin(), sc.props.end(), isPiece), atHome);
            }
        }
    }
}

TEST("Karten: kein Gelaende-Clipping durch Strassen oder Gebaeudefussboeden") {
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        game::MapPlan plan;
        game::AuthoredMapData data;
        CHECK(mmtest::copyMap(game::MapId(i), plan, data));
        CHECK(data.loaded && data.terrain != nullptr);
        if (!data.loaded || !data.terrain) continue;
        int floorClips = 0;
        for (const mm::AuthoredBuilding& b : data.scene.buildings) {
            if (b.outline.size() < 3) continue;
            Vec2 c{0.0f, 0.0f};
            for (const Vec2& p : b.outline) c = c + p;
            c = c * (1.0f / float(b.outline.size()));
            float ty = 0.0f;
            if (data.terrain->height(c.x, c.y, ty) && ty > b.baseY - 0.05f) ++floorClips;
            for (const mm::AuthoredDoor& dr : b.doors) {
                if (dr.floor != 0) continue;
                if (data.terrain->height(dr.inside.x, dr.inside.z, ty) && ty > dr.inside.y - 0.02f) ++floorClips;
            }
        }
        CHECK_EQ(floorClips, 0);
        int streetClips = 0;
        for (const mm::AuthoredNavNode& n : data.scene.navNodes) {
            if (n.kind != 0 && n.kind != 3) continue;
            float ty = 0.0f;
            if (data.terrain->height(n.pos.x, n.pos.z, ty) && ty > n.pos.y + 0.12f) ++streetClips;
        }
        CHECK_EQ(streetClips, 0);
    }
}

TEST("Karten: Gebaeude durch Haustueren begehbar ohne Feststecken und ohne unsichtbare Waende") {
    game::MapPlan plan;
    game::AuthoredMapData data;
    CHECK(mmtest::copyMap(game::MapId::Innenstadt, plan, data));
    CHECK(data.loaded);
    game::WorldSim sim(plan.hf, 1337, [](float, float, float, std::vector<Collider>&) {});
    sim.setMap(&plan);
    sim.setAuthoredCollision(&data.collision);
    int entered = 0;
    for (size_t bi = 0; bi < data.scene.buildings.size() && entered < 5; ++bi) {
        const mm::AuthoredBuilding& b = data.scene.buildings[bi];
        if (b.doors.empty()) continue;
        const mm::AuthoredDoor& dr = b.doors[0];
        const Vec2 dir = normalize(Vec2{dr.inside.x - dr.outside.x, dr.inside.z - dr.outside.z});
        const Vec2 start = Vec2{dr.outside.x, dr.outside.z} - dir * 0.4f;
        sim.spawnPlayer("P", start, game::ClassId::Klinge, game::Sex::Female);
        sim.player().anim.pos = {start.x, dr.outside.y, start.y};
        bool inside = false;
        for (int step = 0; step < 120; ++step) {
            game::PlayerInput in;
            in.move = dir;
            sim.update(1.0f / 60.0f, in);
            if (b.containsXZ(sim.player().anim.pos.x, sim.player().anim.pos.z)) {
                inside = true;
                break;
            }
        }
        if (inside) ++entered;
    }
    CHECK(entered >= 5);

    game::MapPlan atPlan;
    game::AuthoredMapData atData;
    CHECK(mmtest::copyMap(game::MapId::Atoxic, atPlan, atData));
    CHECK(atData.loaded);
    game::WorldSim atSim(atPlan.hf, 1337, [](float, float, float, std::vector<Collider>&) {});
    atSim.setMap(&atPlan);
    atSim.setAuthoredCollision(&atData.collision);
    atSim.spawnPlayer("P", {atData.scene.playerSpawn.x, atData.scene.playerSpawn.z}, game::ClassId::Klinge, game::Sex::Female);
    const Vec3 p0 = atSim.player().anim.pos;
    for (int step = 0; step < 60; ++step) {
        game::PlayerInput in;
        in.move = {0.0f, 1.0f};
        atSim.update(1.0f / 60.0f, in);
    }
    CHECK(length(Vec2{atSim.player().anim.pos.x - p0.x, atSim.player().anim.pos.z - p0.z}) > 2.0f);
}

TEST("Karten: Dampfflug im Erdgeschoss stoesst am naechsten Stockwerk an") {
    constexpr float HEAD_HEIGHT = 1.8f;
    constexpr float MAX_STOREY_RISE = 6.0f;
    constexpr int BUILDINGS_TO_PROBE = 4;
    game::MapPlan plan;
    game::AuthoredMapData data;
    CHECK(mmtest::copyMap(game::MapId::Innenstadt, plan, data));
    CHECK(data.loaded);
    if (!data.loaded) return;
    game::WorldSim sim(plan.hf, 1337, [](float, float, float, std::vector<Collider>&) {});
    sim.enemyGroupsTarget = 0;
    sim.setMap(&plan);
    sim.setAuthoredCollision(&data.collision);
    int probed = 0;
    for (const mm::AuthoredBuilding& b : data.scene.buildings) {
        if (probed >= BUILDINGS_TO_PROBE) break;
        for (const mm::AuthoredDoor& dr : b.doors) {
            if (dr.floor != 0) continue;
            sim.spawnPlayer("P", {dr.inside.x, dr.inside.z}, game::ClassId::Klinge, game::Sex::Female);
            const auto p = [&]() -> game::Actor& { return sim.player(); };
            p().anim.pos = {dr.inside.x, dr.inside.y, dr.inside.z};
            p().anim.airborne = false;
            game::PlayerInput idle;
            for (int f = 0; f < 10; ++f) sim.update(1.0f / 60.0f, idle);
            const Vec3 feet = p().anim.pos;
            float hitT = 0.0f;
            if (!data.collision.raycast({feet.x, feet.y + HEAD_HEIGHT, feet.z}, {0, 1, 0}, MAX_STOREY_RISE, hitT)) continue;
            game::PlayerInput in;
            in.jump = true;
            in.jumpHeld = true;
            float highest = feet.y;
            sim.update(1.0f / 60.0f, in);
            in.jump = false;
            for (int f = 0; f < 240; ++f) {
                sim.update(1.0f / 60.0f, in);
                highest = std::max(highest, p().anim.pos.y);
            }
            CHECK(highest + HEAD_HEIGHT <= feet.y + HEAD_HEIGHT + hitT + 0.02f);
            ++probed;
            break;
        }
    }
    CHECK(probed >= 2);
}

TEST("Innenraeume: Kamera erkennt Gebaeude und MMP2-Stockwerk-Tags fuer Dach-Ausblendung") {
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        mm::AuthoredScene sc;
        const std::string path = game::resolveAssetPath(std::string("maps/") + game::authoredMapKey(game::MapId(i)) + "/scene.json");
        CHECK(mm::loadAuthoredScene(path, sc));
        int taggedBuildingProps = 0, taggedRoofProps = 0;
        for (const mm::AuthoredProp& p : sc.props) {
            if (p.building >= 0) ++taggedBuildingProps;
            if (p.building >= 0 && p.storey == mm::STOREY_ROOF) ++taggedRoofProps;
        }
        CHECK(taggedBuildingProps > 100);
        CHECK(taggedRoofProps >= int(sc.buildings.size()));
        int detected = 0;
        for (size_t bi = 0; bi < sc.buildings.size(); ++bi) {
            const mm::AuthoredBuilding& b = sc.buildings[bi];
            if (b.doors.empty()) continue;
            const mm::AuthoredDoor& dr = b.doors[0];
            int st = -1;
            float fy = 0.0f, cy = 0.0f;
            const int hit = sc.buildingContaining(dr.inside + Vec3{0.0f, 0.2f, 0.0f}, st, fy, cy);
            if (hit == int(bi) && st == dr.floor && cy > fy + 2.5f) ++detected;
        }
        CHECK_EQ(detected, int(sc.buildings.size()));
    }
}

TEST("Assets: CC0-Fotoscans und echte 3D-Kit-Modelle vollstaendig ladbar") {
    struct ScanExpect {
        const char* prefix;
        int layers;
    };
    const ScanExpect scans[] = {
        {"scan_terrain", game::TERRAIN_LAYERS},
        {"scan_vegetation", game::VEGETATION_LAYERS},
        {"scan_character", game::CHARACTER_LAYERS},
        {"scan_city", game::CITY_LAYERS},
        {"scan_undercity", game::UNDERCITY_LAYERS},
    };
    for (const ScanExpect& s : scans) {
        for (const char* part : {"albedo", "normal", "aux"}) {
            mm::tex::DdsTexture dds;
            std::string err;
            const std::string p = std::string(MM_SCAN_DIR) + "/" + s.prefix + "_" + part + ".dds";
            CHECK(mm::tex::readDdsHeader(p, dds, err));
            CHECK_EQ(dds.layers, s.layers);
            CHECK(dds.width >= 512 && dds.height >= 512);
        }
    }
    const char* kitAssets[] = {
        "models/env/kit/any/prop_lamp_post.glb",    "models/env/kit/any/prop_bench.glb",
        "models/env/kit/any/prop_barrels.glb",      "models/env/kit/any/prop_crates.glb",
        "models/env/kit/any/prop_statue.glb",       "models/env/kit/any/prop_bush_wild.glb",
        "models/env/kit/any/prop_bush_moss.glb",    "models/env/kit/any/prop_planter_iron.glb",
        "models/env/kit/any/prop_planter_baroque.glb", "models/env/kit/furniture/bench.glb",
        "models/env/kit/furniture/barrel.glb",      "models/env/kit/furniture/crate.glb",
        "models/env/kit/furniture/crate_stack.glb", "models/env/kit/furniture/stove.glb",
        "models/env/kit/furniture/lamp.glb",        "models/env/kit/furniture/bookcase.glb",
        "models/env/kit/furniture/shelf.glb",       "models/env/kit/furniture/table.glb",
        "models/env/kit/furniture/counter.glb",     "models/env/kit/furniture/lab_bench.glb",
        "models/env/kit/furniture/workbench.glb",   "models/env/kit/furniture/bed.glb",
        "models/env/kit/furniture/chair.glb",       "models/env/kit/furniture/desk.glb",
        "models/env/kit/furniture/sacks.glb",
    };
    for (const char* rel : kitAssets) {
        mm::GlbAsset asset;
        std::string err;
        const std::string full = game::resolveAssetPath(rel);
        CHECK(!full.empty());
        CHECK(mm::loadGlbAsset(full, asset, &err));
        CHECK(!asset.primitives.empty());
        CHECK(!asset.images.empty());
    }
}

TEST("Bewuchs: Gras steht auf der Wiese, nie auf Pflaster, unter Dielen oder im Wasser") {
    game::MapPlan plan;
    game::AuthoredMapData data;
    CHECK(mmtest::copyMap(game::MapId::Innenstadt, plan, data));
    const game::GroundCover cover(data.terrain, data.scene.terrain.materials, data.collision, plan.water, game::MapId::Innenstadt);
    int grown = 0, buried = 0, drowned = 0;
    for (float x = -700.0f; x <= -420.0f; x += 1.7f)
        for (float z = -520.0f; z <= -320.0f; z += 1.7f) {
            const mm::PlantSpot spot = cover.at(x, z);
            if (spot.plant < 0.5f) continue;
            ++grown;
            float ground = 0.0f, floor = 0.0f;
            CHECK(data.terrain->height(x, z, ground));
            CHECK_NEAR(spot.height, ground, 1e-3f);
            buried += data.collision.groundHeight(x, z, ground, 0.8f, floor) && floor > ground + 0.1f;
            drowned += plan.water.covers({x, z}, spot.height);
        }
    CHECK(grown > 4000);
    CHECK_EQ(buried, 0);
    CHECK_EQ(drowned, 0);
    CHECK_EQ(cover.at(-43.0f, 112.0f).plant, 0.0f);
}

TEST("Bewuchs: jeder offene Boden hat seine Pflanzen, Fels und Pflaster bleiben kahl") {
    using game::GroundPlant;
    CHECK(game::plantOn("grass", game::MapId::Innenstadt) == GroundPlant::Lawn);
    CHECK(game::plantOn("field", game::MapId::Aussenbezirk) == GroundPlant::Field);
    CHECK(game::plantOn("rock_dark", game::MapId::Atoxic) == GroundPlant::Glow);
    CHECK(game::plantOn("rock_dark", game::MapId::Innenstadt) == GroundPlant::None);
    CHECK(game::plantOn("flagstone", game::MapId::Innenstadt) == GroundPlant::None);
    const std::vector<mm::PlantLook> looks = game::plantLooks();
    CHECK_EQ(int(looks.size()), int(GroundPlant::Count));
    CHECK(int(looks.size()) <= mm::MOST_PLANT_LOOKS);
    for (size_t k = 1; k < looks.size(); ++k) CHECK(looks[k].density > 0.0f && looks[k].density <= 1.0f && looks[k].height < 1.0f);
}

TEST("Karten: im Industriebezirk fuehrt ein begehbarer Lift in die Unterstadt und wieder zurueck") {
    game::MapPlan plan;
    game::AuthoredMapData data;
    CHECK(mmtest::copyMap(game::MapId::Industriebezirk, plan, data));
    const int index = plan.undercityLift();
    CHECK(index >= 0);
    if (index < 0) return;
    for (int i = 0; i < index; ++i) CHECK(plan.elevators[size_t(i)].kind == game::ElevatorSite::Kind::MapLift);
    const game::ElevatorSite& lift = plan.elevators[size_t(index)];
    game::DungeonLayout works = game::planUndercity(cachedMap(game::MapId::Industriebezirk), 1337);
    game::anchorUndercity(works, lift);

    game::WorldSim sim(plan.hf, 1, [](float, float, float, std::vector<mm::Collider>&) {});
    sim.enemyGroupsTarget = 0;
    sim.setMap(&plan);
    sim.setAuthoredCollision(&data.collision);
    sim.setDungeon(&works);
    sim.spawnPlayer("Test", lift.arrival);
    sim.fillParty();
    sim.player().anim.pos = {lift.arrival.x, lift.floorY, lift.arrival.y};
    CHECK(sim.nearPortal());
    game::PlayerInput use;
    use.interact = true;
    sim.update(1.0f / 60.0f, use);
    CHECK(sim.run().active);
    CHECK_NEAR(sim.player().anim.pos.y, works.floorY, 0.1);
    sim.leaveInstance();
    for (int i = 0; i < 30; ++i) sim.update(1.0f / 60.0f, {});
    CHECK(!sim.run().active);
    CHECK_NEAR(sim.player().anim.pos.y, lift.floorY, 0.4);
}
