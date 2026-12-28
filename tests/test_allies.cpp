#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <memory>
#include <string>

#include "game/content/ally_defs.hpp"
#include "game/content/ally_gear.hpp"
#include "game/content/ally_looks.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/authored_map.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/event_defs.hpp"
#include "game/content/model_asset.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/shared_map.hpp"
#include "tests/test.hpp"

using namespace mm;
using namespace game;

namespace {

constexpr float TICK = 1.0f / 60.0f;

const AllyCatalog& shippedAllies() {
    static const AllyCatalog catalog = [] {
        std::vector<std::string> problems;
        AllyCatalog loaded = loadAllyCatalog(resolveAssetDir("allies"), problems);
        for (const std::string& p : problems) std::cout << "        " << p << "\n";
        CHECK(problems.empty());
        return loaded;
    }();
    return catalog;
}

Vec2 flat(const Actor& a) { return {a.anim.pos.x, a.anim.pos.z}; }

struct Post {
    MapPlan plan;
    AuthoredMapData data;
    std::unique_ptr<DistrictWorld> world;
    std::unique_ptr<WorldSim> sim;
    int barks = 0, casts = 0;

    explicit Post(MapId id, int readiness = USUAL_READINESS) {
        CHECK(mmtest::copyMap(id, plan, data));
        world = std::make_unique<DistrictWorld>(districtCatalog(), 3);
        world->changeReadiness(id, readiness - USUAL_READINESS);
        sim = std::make_unique<WorldSim>(plan.hf, 7, [](float, float, float, std::vector<Collider>&) {});
        sim->setMap(&plan);
        sim->setAuthoredCollision(&data.collision);
        sim->setEnemies(&enemyCatalog());
        sim->setEvents(&eventCatalog());
        sim->setDistricts(world.get());
        sim->setAllies(&shippedAllies());
        sim->setCriticalHits(false);
        sim->enemyGroupsTarget = 0;
        sim->spawnPlayer("Held", sim->findSpawn(plan.spawn.x, plan.spawn.y), ClassId::Klinge);
    }
    Actor& hero() { return sim->player(); }
    void step(bool safe = true) {
        if (safe) hero().hp = hero().maxHp;
        sim->update(TICK, {});
        for (const AllyCue& c : sim->allyCues()) barks += c.kind == AllyCue::Bark, casts += c.kind == AllyCue::Release;
    }
    void run(float seconds) {
        for (int i = 0; i < int(seconds / TICK); ++i) step();
    }
    std::vector<int> allies() const {
        std::vector<int> ids;
        for (const Actor& a : sim->actors())
            if (a.ally.active()) ids.push_back(a.id);
        return ids;
    }
    int count(AllyRole role) const {
        int n = 0;
        for (const Actor& a : sim->actors()) n += a.ally.active() && sim->allyUnit(a)->role == role;
        return n;
    }
    int warbandEvent() const {
        for (size_t d = 0; d < eventCatalog().events.size(); ++d) {
            const EventDef& def = eventCatalog().events[d];
            if (def.map == mapInfo(plan.id).key && !def.stages.front().waves.empty() && def.stages.front().goal == EventGoal::Defend && !def.sites.empty()) return int(d);
        }
        return -1;
    }
    int startBattle() {
        const int def = warbandEvent();
        CHECK(def >= 0);
        const Vec2 at = sim->findSpawn(eventCatalog().events[size_t(def)].sites.front().at.x, eventCatalog().events[size_t(def)].sites.front().at.y);
        hero().anim.pos = {at.x, sim->floorAt(at), at.y};
        return sim->startEvent(def, 0);
    }
    int foe(const std::string& id, Vec2 at) { return sim->spawnEnemy(enemyCatalog().enemyIndex(id), at); }
    float strikeShare() {
        const auto& squads = sim->allySquads();
        if (squads.empty()) return 0;
        const AllyLedger& l = squads.front().ledger;
        return l.hero > 0 ? std::max(0.0f, l.allied - l.startup) / (l.hero + std::max(0.0f, l.allied - l.startup)) : 0;
    }
};

}  // namespace

TEST("Verbuendete: jeder Bezirk hat vier Rollen und die Dateien laden fehlerfrei") {
    const AllyCatalog& c = shippedAllies();
    CHECK_EQ(int(c.forces.size()), 7);
    CHECK_EQ(int(c.units.size()), 28);
    for (const AllyForce& f : c.forces)
        for (int r = 0; r < ALLY_ROLES; ++r) CHECK(int(c.unit(f.unit(AllyRole(r)))->role) == r);
    for (const AllyUnit& u : c.units) {
        const float low = u.role == AllyRole::Line ? 1.2f : u.role == AllyRole::Specialist ? 0.9f : u.role == AllyRole::Support ? 0.8f : 1.8f;
        const float high = u.role == AllyRole::Line ? 1.4f : u.role == AllyRole::Specialist ? 1.1f : u.role == AllyRole::Support ? 1.0f : 2.2f;
        CHECK(u.health >= low - 1e-3f && u.health <= high + 1e-3f);
    }
}

TEST("Verbuendete: fehlerhafte Dateien werden ganz abgelehnt") {
    AllyCatalog catalog;
    std::vector<std::string> problems;
    CHECK(!addAllyForce(R"({"id":"x","name":"X","motto":"!","map":"innenstadt","palette":{},"units":[]})", catalog, problems));
    CHECK(!problems.empty());
    CHECK(catalog.forces.empty() && catalog.units.empty());
}

TEST("Verbuendete: Aufgebot folgt der Bereitschaft und bleibt unter zwoelf") {
    CHECK_EQ(allyRoster(0, AllyCall::Event, true, 0).total(), 2);
    CHECK_EQ(allyRoster(1, AllyCall::Event, true, 0).total(), 4);
    CHECK_EQ(allyRoster(2, AllyCall::Event, true, 0).total(), 6);
    CHECK(!allyRoster(2, AllyCall::Titan, true, 0).champion);
    const AllyRoster titan = allyRoster(3, AllyCall::Titan, true, 5);
    CHECK(titan.champion);
    CHECK_EQ(titan.line, 4);
    CHECK_EQ(titan.specialist, 2);
    CHECK(!allyRoster(3, AllyCall::Titan, false, 5).champion);
    for (int r = 0; r <= 3; ++r)
        for (uint32_t lot = 0; lot < 8; ++lot) CHECK(allyRoster(r, AllyCall::Titan, true, lot).total() <= MOST_ALLIES);
}

TEST("Verbuendete: ein Ereignis ruft in jedem Bezirk ein Aufgebot, das ankommt und kaempft") {
    for (const AllyForce& force : shippedAllies().forces) {
        Post post(force.map);
        post.startBattle();
        post.run(2.0f);
        CHECK_EQ(int(post.allies().size()), 6);
        CHECK_EQ(post.count(AllyRole::Line), 4);
        post.run(14.0f);
        int posted = 0;
        for (const int id : post.allies()) posted += length(flat(*post.sim->find(id)) - post.sim->allySquads().front().focus) < 14.0f;
        std::cout << "        " << force.id << ": " << posted << " auf Posten, " << post.casts << " Handlungen, " << post.barks << " Rufe\n";
        CHECK(posted >= 4);
        CHECK(post.casts > 0);
        CHECK(post.barks > 0);
    }
}

TEST("Verbuendete: nie mehr als zwoelf auf einer Karte") {
    Post post(MapId::Innenstadt, 3);
    const Vec2 at = flat(post.hero());
    AllyRoster many;
    many.line = 5, many.specialist = 2, many.support = 1;
    for (int k = 0; k < 4; ++k) post.sim->callAlliesTo(at, many);
    CHECK_EQ(post.sim->alliesOnMap(), MOST_ALLIES);
}

TEST("Verbuendete: gleicher Ablauf bei gleichem Startwert") {
    const auto play = [] {
        Post post(MapId::Innenstadt, 3);
        post.startBattle();
        post.run(20.0f);
        float sum = float(post.casts) * 1000.0f;
        for (const Actor& a : post.sim->actors()) sum += a.anim.pos.x * 3.0f + a.anim.pos.z * 7.0f + a.hp;
        return sum;
    };
    CHECK_EQ(play(), play());
}

TEST("Verbuendete: ihr Schaden bleibt ein kleiner Teil des Kampfes") {
    Post post(MapId::Innenstadt);
    post.startBattle();
    float dealt = 0;
    for (int i = 0; i < int(45.0f / TICK); ++i) {
        if (i % 30 == 0)
            for (Actor& a : post.sim->actors())
                if (a.enemy.event != 0 && a.alive() && length(flat(a) - flat(post.hero())) < 20.0f) {
                    a.fx.bleedTime = 1.0f, a.fx.bleed = 12.0f, a.fx.bleedTick = 0, a.fx.bleedBy = post.hero().id;
                    break;
                }
        post.step();
        if (!post.sim->allySquads().empty()) dealt = post.sim->allySquads().front().ledger.allied;
    }
    std::cout << "        Anteil " << post.strikeShare() * 100.0f << " %, " << dealt << " Schaden\n";
    CHECK(dealt > 0);
    CHECK(post.strikeShare() <= 0.20f);
}

TEST("Verbuendete: ohne stehenden Helden greifen sie nicht an und ziehen sich zurueck") {
    Post post(MapId::Innenstadt);
    post.startBattle();
    post.run(12.0f);
    CHECK(!post.sim->allySquads().empty());
    const Vec2 focus = post.sim->allySquads().front().focus;
    post.hero().anim.pos.x = focus.x + 90.0f;
    const float before = post.sim->allySquads().front().ledger.allied;
    int retreating = 0;
    for (int i = 0; i < int(8.0f / TICK); ++i) {
        post.hero().anim.pos.x = focus.x + 90.0f;
        post.step();
    }
    for (const Actor& a : post.sim->actors()) retreating += a.ally.active() && a.ally.mode == AllyMode::Retreat;
    CHECK_NEAR(post.sim->allySquads().front().ledger.allied, before, 1e-3f);
    CHECK(retreating > 0);
}

TEST("Verbuendete: Bereitschaft steigt mit Erfolgen, faellt mit Misserfolgen und wird gespeichert") {
    DistrictWorld world(districtCatalog(), 3);
    CHECK_EQ(world.status(MapId::Innenstadt).readiness, 2);
    for (int k = 0; k < 5; ++k) world.changeReadiness(MapId::Innenstadt, 1);
    CHECK_EQ(world.status(MapId::Innenstadt).readiness, 3);
    world.restChampion(MapId::Innenstadt);
    world.changeReadiness(MapId::Hafenviertel, -1);
    DistrictWorld again(districtCatalog(), 3);
    JsonVal stored;
    std::vector<std::string> problems;
    CHECK(parseJson(world.write(), stored));
    CHECK(again.read(stored, problems));
    CHECK_EQ(again.status(MapId::Innenstadt).readiness, 3);
    CHECK_EQ(again.status(MapId::Hafenviertel).readiness, 1);
    CHECK_NEAR(again.status(MapId::Innenstadt).championRest, CHAMPION_REST_SECONDS, 1.0f);
}

TEST("Verbuendete: ein verlorenes Ereignis kostet genau eine Stufe") {
    Post post(MapId::Innenstadt);
    const int id = post.startBattle();
    post.run(3.0f);
    CHECK(id != 0);
    CHECK_EQ(post.world->status(MapId::Innenstadt).readiness, 2);
    const Vec3 outOfTheFight = post.hero().anim.pos + Vec3{-120, 0, 0};
    for (int i = 0; i < 60 * 400 && !post.sim->worldEvents().empty() && post.sim->worldEvents().front().id == id; ++i) {
        post.hero().anim.pos = outOfTheFight;
        post.step();
    }
    CHECK_EQ(post.world->status(MapId::Innenstadt).readiness, 1);
}

TEST("Verbuendete: jede Klasse loest ein Zeichen mit gewoehnlichen Treffern aus") {
    for (int cls = 0; cls < int(ClassId::Count); ++cls) {
        Post post(MapId::Innenstadt);
        post.sim->swapPlayerClass(ClassId(cls));
        const Vec2 at = flat(post.hero());
        const int id = post.foe("ash_crawler", post.sim->findSpawn(at.x, at.y + 1.8f));
        Actor* foe = post.sim->find(id);
        CHECK(foe != nullptr);
        foe->hp = foe->maxHp = 5000;
        const AllyForce* force = shippedAllies().of(MapId::Wissenschaftsbezirk);
        const int unit = force->unit(AllyRole::Line);
        int ability = 0;
        while (!shippedAllies().unit(unit)->abilities[size_t(ability)].mark) ++ability;
        foe->mark = {unit, ability, 8.0f, 1};
        bool used = false;
        for (int i = 0; i < 60 * 6 && !used; ++i) {
            PlayerInput in;
            const Actor* now = post.sim->find(id);
            const Vec2 toward = flat(*now) - flat(post.hero());
            in.aim = toward * (1.0f / std::max(0.1f, length(toward)));
            in.attack = i % 10 == 0;
            in.target = id;
            if (length(toward) > 1.6f) in.move = in.aim;
            post.hero().hp = post.hero().maxHp;
            post.sim->update(TICK, in);
            used = post.sim->find(id)->mark.hits == 0;
        }
        if (!used) std::cout << "        " << classDef(ClassId(cls)).name << " loest das Zeichen nicht aus\n";
        CHECK(used);
    }
}

TEST("Verbuendete: sie versperren dem Helden nicht den Weg") {
    Post post(MapId::Innenstadt);
    AllyRoster one;
    one.line = 1;
    post.sim->callAlliesTo(flat(post.hero()), one);
    Actor* ally = post.sim->find(post.allies().front());
    ally->anim.pos = post.hero().anim.pos;
    const Vec3 before = post.hero().anim.pos;
    post.step();
    CHECK_NEAR(length(post.hero().anim.pos - before), 0.0f, 0.02f);
}

TEST("Verbuendete: der Titan bekommt nur an seinen Haltepunkten Gegner aus dem Bezirk") {
    const auto fightAt = [](MapId map, bool farAlong, int seconds) {
        auto post = std::make_unique<Post>(map, 3);
        post->world->enterPhase(map, DistrictPhase::Encounter);
        const BossRouteGraph& graph = post->world->def(map)->colossus.route;
        RouteProgress& route = post->world->encounter(map).route;
        route = {};
        route.visited = {graph.start};
        if (farAlong) route.visited.push_back(graph.goal), route.travelled = 1000.0f;
        route.halt = 1e5f;
        post->step();
        for (int i = 0; i < 60 * seconds; ++i) {
            const Vec2 field = post->sim->colossalField();
            post->hero().anim.pos = {field.x, post->sim->floorAt(field), field.y};
            post->step();
        }
        return post;
    };
    for (const AllyForce& force : shippedAllies().forces) {
        CHECK_EQ(fightAt(force.map, false, 10)->sim->alliesOnMap(), 0);
        const std::unique_ptr<Post> post = fightAt(force.map, true, 30);
        const int came = post->sim->alliesOnMap();
        std::cout << "        " << force.id << ": " << came << " am Titanen, " << post->casts << " Handlungen\n";
        CHECK(came >= 6);
        CHECK(came <= MOST_ALLIES);
        CHECK(post->casts > 0);
        CHECK_EQ(post->count(AllyRole::Champion), 1);
    }
}

TEST("Verbuendete: sie koennen weder Titan noch Bauteil erledigen") {
    Post post(MapId::Innenstadt, 3);
    post.world->enterPhase(MapId::Innenstadt, DistrictPhase::Encounter);
    const BossRouteGraph& graph = post.world->def(MapId::Innenstadt)->colossus.route;
    RouteProgress& route = post.world->encounter(MapId::Innenstadt).route;
    route.visited = {graph.start, graph.goal};
    route.travelled = 1000.0f;
    route.halt = 1e5f;
    post.step();
    for (int i = 0; i < 60 * 40; ++i) {
        const Vec2 field = post.sim->colossalField();
        post.hero().anim.pos = {field.x, post.sim->floorAt(field), field.y};
        post.step();
        for (const int id : post.sim->colossus().parts)
            if (Actor* part = id ? post.sim->find(id) : nullptr) part->hp = std::min(part->hp, 3.0f);
    }
    for (const int id : post.sim->colossus().parts)
        if (const Actor* part = id ? post.sim->find(id) : nullptr) CHECK(part->hp >= 1.0f);
    CHECK(post.sim->colossusFights());
}

TEST("Verbuendete: jedes Ausruestungsteil liegt vor, wird in der Ferne billiger und bleibt im Rahmen") {
    constexpr int UNIT_TRIANGLES = 160000;
    for (const AllyUnit& unit : shippedAllies().units) {
        int nearest = 0;
        for (const AllyGear& gear : unit.gear) {
            const std::string file = "allies/" + gear.model + ".mmm";
            const std::optional<ModelAsset>& asset = cachedModelAsset(file);
            CHECK(asset.has_value());
            if (!asset) continue;
            std::vector<size_t> triangles(size_t(asset->lodCount), 0);
            for (const ModelAssetPart& part : asset->parts)
                for (size_t lod = 0; lod < triangles.size(); ++lod) triangles[lod] += part.lods[lod].idx.size() / 3;
            for (size_t lod = 1; lod < triangles.size(); ++lod) CHECK(triangles[lod] < triangles[lod - 1]);
            nearest += int(triangles[0]);
        }
        if (nearest > UNIT_TRIANGLES) std::cout << "        " << unit.id << ": " << nearest << " Dreiecke\n";
        CHECK(nearest <= UNIT_TRIANGLES);
    }
}

TEST("Verbuendete: Stoffteile bewegen sich mit Koerper und Kleidung") {
    const AllyUnit& unit = shippedAllies().units.front();
    const CivilianLook look = allyLook(unit, 1);
    const CivilShapeModel shape = buildCivilShape(civilCatalog(), look.identity.species, look.identity.sex);
    const GearFitting fitting(shape, look);
    CHECK(!fitting.empty());
    MeshData cloth;
    for (int k = 0; k < 9; ++k) cloth.vertex({-0.2f + 0.05f * float(k), 0.7f, 0.2f}, {0, 0, 1}, 0, 0);
    fitting.fit(cloth, 0.24f, 0.07f);
    CHECK_EQ(cloth.skin.size(), cloth.vertices.size());
    for (const SkinInfluence& s : cloth.skin) {
        CHECK_EQ(int(s.weight[0]) + s.weight[1] + s.weight[2] + s.weight[3], 255);
        for (int i = 0; i < 4; ++i) CHECK(s.bone[i] < shape.skel.bones().size());
    }
}

TEST("Verbuendete: sie handeln auch im Gedraenge von 84 Gegnern") {
    Post post(MapId::Innenstadt, 3);
    const Vec2 at = flat(post.hero());
    post.sim->callAlliesTo(at, allyRoster(3, AllyCall::Titan, true, 0));
    for (int k = 0; k < 84; ++k) {
        const float angle = float(k) * 2.399963f, reach = 6.0f + 0.12f * float(k);
        post.foe("junk_snatcher", {at.x + std::cos(angle) * reach, at.y + std::sin(angle) * reach});
    }
    const auto start = std::chrono::steady_clock::now();
    post.run(5.0f);
    std::cout << "        " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / (5.0 / TICK) << " ms je Schritt\n";
    CHECK(post.sim->alliesOnMap() >= 8);
    CHECK(post.casts > 0);
}
