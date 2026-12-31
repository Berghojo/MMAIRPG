#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>

#include "game/content/prop_body.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/authored_map.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/titan_figure.hpp"
#include "game/content/titan_legs.hpp"
#include "game/sim/combat_net.hpp"
#include "game/sim/district_world.hpp"
#include "game/sim/ground_marks.hpp"
#include "engine/core/jobs.hpp"
#include "game/content/npc_wardrobe.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/open_way.hpp"
#include "game/sim/sector_collision.hpp"
#include "game/sim/objective_guide.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/shared_map.hpp"
#include "tests/test.hpp"

using namespace mm;
using game::DistrictPhase;
using game::EncounterOutcome;
using game::MapId;
using game::StructureState;

namespace {

constexpr float TICK = 1.0f / 60.0f;
constexpr float HOUR = 3600.0f;
constexpr float SHOVED_OFF = 4.0f;
constexpr MapId HERE = MapId::Innenstadt;

const game::DistrictCatalog& shippedDistricts() {
    static const game::DistrictCatalog catalog = [] {
        std::vector<std::string> problems;
        game::DistrictCatalog loaded = game::loadDistrictCatalog(game::resolveAssetDir("districts"), game::enemyCatalog(), problems);
        for (const std::string& p : problems) std::cout << "        " << p << "\n";
        CHECK(problems.empty());
        return loaded;
    }();
    return catalog;
}

bool advanceUntil(game::DistrictWorld& world, MapId map, DistrictPhase phase, float limit) {
    for (float t = 0; t < limit; t += 1.0f) {
        if (world.status(map).phase == phase) return true;
        world.advance(1.0f);
    }
    return world.status(map).phase == phase;
}

struct Arena {
    game::MapPlan plan;
    game::AuthoredMapData data;
    game::DistrictWorld world;
    game::SectorCollision sectors;
    std::unique_ptr<game::WorldSim> sim;
    std::vector<game::RewardNotice> notices;
    bool sturdy = true;
    Vec2 post;  // where the hero was last put

    explicit Arena(MapId id = HERE, int party = 1, const game::DistrictCatalog& catalog = shippedDistricts()) : world(catalog, 5) {
        CHECK(mmtest::copyMap(id, plan, data));
        sim = std::make_unique<game::WorldSim>(plan.hf, 7, [](float, float, float, std::vector<Collider>&) {});
        sim->setMap(&plan);
        sim->setAuthoredCollision(&data.collision);
        sim->setEnemies(&game::enemyCatalog());
        sim->setEvents(&game::eventCatalog(), 3);
        sim->setDistricts(&world);
        sim->spawnPlayer("Held", sim->findSpawn(plan.spawn.x, plan.spawn.y), game::ClassId::Klinge);
        sim->fillParty(party);
    }
    const game::DistrictStatus& status() const { return world.status(plan.id); }
    const game::DistrictDef& def() const { return *world.def(plan.id); }
    void step(const game::PlayerInput& input = {}) {
        if (sturdy)
            for (game::Actor& a : sim->actors())
                if (a.slot >= 0) a.hp = a.maxHp;
        world.advance(TICK);
        if (sectors.refresh(data.collision, data.scene, world, plan.id, plan.spawnY) && sectors.freshRubble()) sim->climbOnto(*sectors.freshRubble());
        sim->update(TICK, input);
        for (const auto& n : sim->notices()) notices.push_back(n);
    }
    void run(float seconds) {
        for (int i = 0; i < int(seconds / TICK); ++i) step();
    }
    /** Runs on while the hero walks back whenever a blow shoves them off: the fight rests once nobody is near. */
    void holdGround(float seconds) {
        for (int i = 0; i < int(seconds / TICK); ++i) {
            const Vec3 at = sim->player().anim.pos;
            if (length(Vec2{at.x, at.z} - post) > SHOVED_OFF) stand(post);
            step();
        }
    }
    void stand(Vec2 at) {
        game::Actor& p = sim->player();
        const Vec2 spot = sim->findSpawn(at.x, at.y);
        p.anim.pos = {spot.x, sim->floorAt(spot), spot.y};
        p.anim.velocity = {0, 0};
        post = spot;
    }
    void startEncounter() {
        world.enterPhase(plan.id, DistrictPhase::Encounter);
        stand(node(def().colossus.route.start).field);
        run(game::COLOSSAL_RISE_SECONDS + 1.0f);
    }
    const game::BossRouteNode& node(int index) const { return def().colossus.route.nodes[size_t(index)]; }
    void placeColossus(int at, float halt) {
        game::RouteProgress& route = world.encounter(plan.id).route;
        route = {};
        route.visited = {at};
        route.halt = halt;
        sim->changeMap(&plan, nullptr, plan.spawn, 0, plan.spawnY);
        stand(node(at).field);
        run(5.0f);
    }
    void fell(int actor) {
        game::Actor* a = sim->find(actor);
        if (!a) return;
        a->hp = std::min(a->hp, 0.01f);
        a->fx.bleedTime = 1.0f, a->fx.bleed = 5.0f, a->fx.bleedTick = 0.0f, a->fx.bleedBy = sim->player().id;
    }
    bool noticed(game::RewardNotice::Kind kind) const {
        return std::any_of(notices.begin(), notices.end(), [&](const auto& n) { return n.kind == kind; });
    }
};

}  // namespace

TEST("Bezirke: Definitionen laden fehlerfrei und jede Karte hat eine") {
    for (int m = 0; m < game::MAP_COUNT; ++m) {
        const game::DistrictDef* def = shippedDistricts().of(MapId(m));
        if (!def) std::cout << "        " << game::mapInfo(MapId(m)).key << " fehlt\n";
        CHECK(def != nullptr);
        if (!def) continue;
        CHECK(def->structures.size() >= 4);
        CHECK(def->colossus.stages.size() >= 3);
        CHECK(def->colossus.attacks.size() >= 5);
        CHECK(!def->colossus.influences.empty());
    }
}

TEST("Bezirke: Phasendauern liegen in den vorgesehenen Grenzen") {
    const float limits[game::DISTRICT_PHASES][2] = {{180, 360}, {5, 10}, {15, 40}, {3, 6}, {12, 20}, {15, 30}};
    for (const game::DistrictDef& def : shippedDistricts().districts)
        for (int p = 0; p < game::DISTRICT_PHASES; ++p) {
            CHECK(def.phases[size_t(p)].minutes.min >= limits[p][0]);
            CHECK(def.phases[size_t(p)].minutes.max <= limits[p][1]);
        }
}

TEST("Bezirke: fehlerhafte Definitionen werden ganz abgelehnt") {
    game::DistrictCatalog catalog;
    std::vector<std::string> problems;
    CHECK(!game::addDistrictDefinition("{\"map\": \"nirgendwo\"}", game::enemyCatalog(), catalog, problems));
    CHECK(!problems.empty());
    CHECK(catalog.districts.empty());
}

TEST("Bezirke: der Zyklus laeuft auch ohne Spieler durch alle sechs Phasen") {
    game::DistrictWorld world(shippedDistricts(), 11);
    const DistrictPhase order[] = {DistrictPhase::Escalation, DistrictPhase::Encounter, DistrictPhase::Aftermath,
                                   DistrictPhase::Reconstruction, DistrictPhase::Restored, DistrictPhase::Normal};
    for (const DistrictPhase phase : order) {
        CHECK(advanceUntil(world, HERE, phase, 7 * HOUR));
        if (phase == DistrictPhase::Aftermath) {
            CHECK(world.status(HERE).outcome == EncounterOutcome::Abandoned);
            const auto& structures = world.status(HERE).structures;
            CHECK(std::count_if(structures.begin(), structures.end(), [](const auto& s) { return s.state() != StructureState::Intact; }) >= 20);
        }
        if (phase == DistrictPhase::Restored)
            for (const game::StructureStatus& s : world.status(HERE).structures) CHECK(s.integrity >= 1.0f && !s.rebuilding);
    }
    CHECK(world.status(HERE).cycle == 2);
    CHECK(world.status(HERE).flags.empty());
    for (const game::StructureStatus& s : world.status(HERE).structures) CHECK(s.state() == StructureState::Intact);
}

TEST("Bezirke: jeder Bezirk hat seinen eigenen Takt") {
    game::DistrictWorld world(shippedDistricts(), 11);
    std::set<int> remaining;
    for (const game::DistrictDef& def : shippedDistricts().districts) remaining.insert(int(world.status(def.map).remaining()));
    CHECK(remaining.size() == shippedDistricts().districts.size());
}

TEST("Bezirke: grosse Zeitspruenge fuehren zum selben Zustand wie kleine Schritte") {
    game::DistrictWorld coarse(shippedDistricts(), 11), fine(shippedDistricts(), 11);
    coarse.advance(5 * HOUR);
    for (int i = 0; i < 5 * 3600; ++i) fine.advance(1.0f);
    for (const game::DistrictDef& def : shippedDistricts().districts) {
        CHECK(coarse.status(def.map).phase == fine.status(def.map).phase);
        CHECK_NEAR(coarse.status(def.map).remaining(), fine.status(def.map).remaining(), 120.0f);
    }
}

TEST("Bezirke: Folgen verschieben die Eskalation, aber nie ueber die laengste Dauer hinaus") {
    game::DistrictWorld world(shippedDistricts(), 11);
    game::Consequence calm;
    calm.progress = -0.5f;
    float hours = 0;
    while (world.status(HERE).phase == DistrictPhase::Normal && hours < 10) {
        world.apply(HERE, calm);
        world.advance(60.0f);
        hours += 1.0f / 60.0f;
    }
    CHECK(hours <= shippedDistricts().of(HERE)->phase(DistrictPhase::Normal).minutes.max / 60.0f + 0.1f);
    CHECK(world.status(HERE).phase == DistrictPhase::Escalation);
}

TEST("Bezirke: Bauwerke verfallen und erstehen in sichtbaren Stufen") {
    game::DistrictWorld world(shippedDistricts(), 11);
    const float whole = shippedDistricts().of(HERE)->structures[0].integrity;
    std::vector<StructureState> seen;
    for (int i = 0; i < 10; ++i) {
        world.strike(HERE, 0, whole * 0.1f);
        const StructureState now = world.status(HERE).structures[0].state();
        if (seen.empty() || seen.back() != now) seen.push_back(now);
    }
    CHECK((seen == std::vector<StructureState>{StructureState::Intact, StructureState::Damaged, StructureState::Heavy, StructureState::Destroyed}));
    CHECK(!world.strike(HERE, 0, 1000));
    CHECK(world.repair(HERE, 0, 0.5f));
    CHECK(world.status(HERE).structures[0].state() == StructureState::Destroyed);
    CHECK(world.status(HERE).structures[0].repair <= 0.5f);
    world.enterPhase(HERE, DistrictPhase::Reconstruction);
    std::set<int> stages;
    CHECK(world.status(HERE).structures[0].buildStage() > 0);
    while (world.status(HERE).structures[0].rebuilding) {
        stages.insert(world.status(HERE).structures[0].buildStage());
        world.repair(HERE, 0, 0.05f);
    }
    CHECK(stages.size() >= 2);
    CHECK(world.status(HERE).structures[0].state() == StructureState::Restored);
}

TEST("Bezirke: Mithilfe verkuerzt den Wiederaufbau") {
    game::DistrictWorld idle(shippedDistricts(), 11), helped(shippedDistricts(), 11);
    game::Consequence delivery;
    delivery.repair = {{"*", 0.3f}};
    float seconds[2] = {0, 0};
    int k = 0;
    for (game::DistrictWorld* world : {&idle, &helped}) {
        for (size_t i = 0; i < world->status(HERE).structures.size(); ++i) world->strike(HERE, int(i), 100000);
        world->enterPhase(HERE, DistrictPhase::Reconstruction);
        while (world->status(HERE).phase == DistrictPhase::Reconstruction) {
            if (world == &helped && int(seconds[k]) % 150 == 75) world->apply(HERE, delivery);
            world->advance(1.0f);
            seconds[k] += 1;
        }
        ++k;
    }
    CHECK(seconds[0] >= 12 * 60 - 5);
    CHECK(seconds[1] < seconds[0] * 0.6f);
}

namespace {
void breakEverything(game::DistrictWorld& world) {
    for (size_t i = 0; i < world.status(HERE).structures.size(); ++i) world.strike(HERE, int(i), 100000);
}

int scaffoldsStanding(const game::DistrictWorld& world) {
    const auto& all = world.status(HERE).structures;
    return int(std::count_if(all.begin(), all.end(), [](const game::StructureStatus& s) { return s.rebuilding && s.buildStage() > 0; }));
}
}

TEST("Bezirke: gebaut wird an wenigen Haeusern zugleich, und am Ende stehen alle") {
    constexpr int MOST_SCAFFOLDS = 10;
    game::DistrictWorld world(shippedDistricts(), 11);
    breakEverything(world);
    world.enterPhase(HERE, DistrictPhase::Reconstruction);
    int most = 0;
    while (world.status(HERE).phase == DistrictPhase::Reconstruction) {
        world.advance(1.0f);
        most = std::max(most, scaffoldsStanding(world));
    }
    CHECK(most > 0);
    CHECK(most <= MOST_SCAFFOLDS);
    for (const game::StructureStatus& s : world.status(HERE).structures) CHECK(s.state() == StructureState::Restored);
}

TEST("Bezirke: beschaedigte Haeuser brauchen kein Geruest, nur eingestuerzte") {
    game::DistrictWorld world(shippedDistricts(), 11);
    const auto& defs = shippedDistricts().of(HERE)->structures;
    for (size_t i = 0; i < defs.size(); ++i) world.strike(HERE, int(i), defs[i].integrity * 0.5f);
    world.enterPhase(HERE, DistrictPhase::Reconstruction);
    for (size_t i = 0; i < defs.size(); ++i) CHECK(!defs[i].house() || world.status(HERE).structures[i].state() == StructureState::Restored);
}

TEST("Bezirke: kein Geruest bleibt stehen, wenn der Titan mitten im Wiederaufbau erwacht") {
    game::DistrictWorld world(shippedDistricts(), 11);
    breakEverything(world);
    world.enterPhase(HERE, DistrictPhase::Reconstruction);
    world.advance(200);
    CHECK(scaffoldsStanding(world) > 0);
    world.enterPhase(HERE, DistrictPhase::Encounter);
    for (const game::StructureStatus& s : world.status(HERE).structures) CHECK(!s.rebuilding);
}

TEST("Bezirke: ein alter Spielstand voller Geruester wird beim Laden wieder heil") {
    game::DistrictWorld world(shippedDistricts(), 11);
    breakEverything(world);
    world.enterPhase(HERE, DistrictPhase::Reconstruction);
    world.advance(200);
    std::string text = world.write();
    const std::string from = "\"reconstruction\"", to = "\"aftermath\"";
    for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at)) text.replace(at, from.size(), to);
    JsonVal json;
    std::vector<std::string> problems;
    CHECK(parseJson(text, json));
    game::DistrictWorld loaded(shippedDistricts(), 1);
    CHECK(loaded.read(json, problems));
    CHECK(loaded.status(HERE).phase == DistrictPhase::Aftermath);
    CHECK_EQ(scaffoldsStanding(loaded), 0);
    for (const game::StructureStatus& s : loaded.status(HERE).structures) CHECK(!s.rebuilding);
}

TEST("Bezirke: ein eingeruestetes Haus hat feste Waende und ein festes Geruest") {
    Arena arena;
    arena.step();
    const auto& structures = arena.def().structures;
    const auto house = std::find_if(structures.begin(), structures.end(), [](const game::StructureDef& s) { return s.house() && !s.scaffold.empty() && s.roof - s.base > 6.0f; });
    CHECK(house != structures.end());
    const int index = int(house - structures.begin());
    arena.world.strike(HERE, index, 100000);
    arena.world.enterPhase(HERE, DistrictPhase::Reconstruction);
    while (arena.world.status(HERE).structures[size_t(index)].buildStage() == 0) arena.world.repair(HERE, index, 0.02f);
    arena.step();
    CHECK(game::standingLevel(*house, arena.world.status(HERE).structures[size_t(index)]) >= house->base + 4.0f);
    const mm::Vec2 bay = game::structurePoint(*house, house->scaffold[0].at);
    float hit = 0;
    CHECK(arena.data.collision.raycast({bay.x, house->base + 6.5f, bay.y}, {0, -1, 0}, 6.0f, hit));
    CHECK(hit < 3.5f);
}

TEST("Karten: Laternen, Baeume, Kuebel und Kisten lassen niemanden hindurch") {
    for (const MapId map : {MapId::Innenstadt, MapId::Atoxic}) {
        Arena arena(map);
        int probed = 0, open = 0;
        for (const mm::AuthoredProp& prop : arena.data.scene.props) {
            const auto body = game::bodyOfDecoration(prop);
            if (!body || prop.building >= 0 || prop.glb.find("lantern_arch") != std::string::npos || prop.glb.find("steam_grate") != std::string::npos || prop.glb.find("mushroom_giant") != std::string::npos) continue;
            const Vec3 beside = prop.pos + Vec3{0.05f, 0, 0.03f};
            ++probed;
            open += length(arena.data.collision.resolveCapsule(beside, 0.35f, 1.8f) - beside) < 0.03f ? 1 : 0;
        }
        std::cout << "        " << game::mapInfo(map).key << ": " << open << " von " << probed << " offen\n";
        CHECK(probed > 500);
        CHECK(open < probed / 20);
    }
}

TEST("Karten: was auf den Daechern steht, laesst niemanden hindurch") {
    for (const MapId map : {MapId::Wissenschaftsbezirk, MapId::Atoxic}) {
        Arena arena(map);
        const std::map<std::string, Vec3> standing{{"chimney", {0.45f, 0, 0.03f}}, {"roofprop_garden", {1.5f, 0, -0.6f}}, {"roofprop_vents", {1.4f, 0, -1.2f}}, {"roofprop_laundry", {1.5f, 0, -1.05f}},
            {"roofprop_pigeons", {1.5f, 0, -0.85f}}, {"roofprop_shed", {2.55f, 0, -1.5f}}, {"roofprop_tank", {0.6f, 0, -1.5f}}, {"roofprop_skylight", {1.5f, 0, -0.65f}}};
        std::map<std::string, std::pair<int, int>> kinds;
        for (const mm::AuthoredProp& prop : arena.data.scene.props) {
            const std::string file = std::filesystem::path(prop.glb).stem().string();
            const auto place = standing.find(file);
            if (prop.lod == mm::LOD_SHELL || place == standing.end()) continue;
            const Vec3 middle = prop.pos + mm::Quat::euler(0, prop.rotEuler.y, 0).rotate(place->second);
            auto& [probed, open] = kinds[file];
            ++probed;
            open += length(arena.data.collision.resolveCapsule(middle, 0.35f, 1.8f) - middle) < 0.03f ? 1 : 0;
        }
        CHECK_EQ(kinds.size(), standing.size());
        for (const auto& [kind, count] : kinds) {
            std::cout << "        " << game::mapInfo(map).key << " " << kind << ": " << count.second << " von " << count.first << " offen\n";
            CHECK(count.second <= count.first / 20);
        }
    }
}

TEST("Bezirke: der Weltzustand uebersteht Speichern und Laden mitten im Kampf") {
    game::DistrictWorld world(shippedDistricts(), 11);
    world.enterPhase(HERE, DistrictPhase::Encounter);
    world.advance(100);
    world.strike(HERE, 1, 60);
    world.encounter(HERE).health = 0.42f;
    world.encounter(HERE).pressure = 0.3f;
    world.encounter(HERE).stage = 1;
    world.encounter(HERE).parts[0] = {0, 21};
    world.credit(HERE, "Held", game::ContributionKind::Damage, 80);
    game::Consequence c;
    c.flags = {{"probe", 2}};
    world.apply(HERE, c);
    JsonVal json;
    CHECK(parseJson(world.write(), json));
    game::DistrictWorld loaded(shippedDistricts(), 99);
    std::vector<std::string> problems;
    CHECK(loaded.read(json, problems));
    CHECK(problems.empty());
    CHECK_EQ(loaded.write(), world.write());
    CHECK(loaded.status(HERE).encounter.active);
    CHECK_NEAR(loaded.status(HERE).encounter.health, 0.42f, 1e-3f);
}

TEST("Bezirke: Belohnung gibt es je Zyklus genau einmal und nur fuer Beteiligte") {
    game::DistrictWorld world(shippedDistricts(), 11);
    world.credit(HERE, "Held", game::ContributionKind::Objective, 500);
    CHECK(world.status(HERE).contributions.empty());
    world.enterPhase(HERE, DistrictPhase::Encounter);
    world.credit(HERE, "Held", game::ContributionKind::Damage, 200);
    world.credit(HERE, "Zaungast", game::ContributionKind::Presence, 2);
    CHECK(!world.claim(HERE, "Held"));
    world.concludeEncounter(HERE, EncounterOutcome::Won);
    const auto reward = world.claim(HERE, "Held");
    CHECK(reward.has_value());
    CHECK(reward->rank == game::ContributionRank::Gold);
    CHECK_EQ(reward->coins, shippedDistricts().of(HERE)->victory.coins);
    CHECK(!world.claim(HERE, "Held"));
    CHECK(!world.claim(HERE, "Zaungast"));
    CHECK(!world.claim(HERE, "Niemand"));
    world.credit(HERE, "Zaungast", game::ContributionKind::Repair, 500);
    CHECK(!world.claim(HERE, "Zaungast"));
    game::DistrictWorld loaded(shippedDistricts(), 1);
    JsonVal json;
    std::vector<std::string> problems;
    CHECK(parseJson(world.write(), json) && loaded.read(json, problems));
    CHECK(!loaded.claim(HERE, "Held"));
}

TEST("Bezirke: zerstoerte Bauwerke geben den Weg frei, heile versperren ihn") {
    Arena arena;
    arena.step();
    const game::StructureDef& def = arena.def().structures[0];
    const float floor = arena.sectors.floors()[0];
    auto pushed = [&] {
        const float front = def.solid[0][0].half.y + 0.1f;
        const Vec3 at{def.at.x + std::sin(def.yaw) * front, floor, def.at.y + std::cos(def.yaw) * front};
        return length(arena.data.collision.resolveCapsule(at, 0.4f, 1.8f) - at) > 0.05f;
    };
    CHECK(pushed());
    CHECK(!arena.sectors.obstacles().empty());
    CHECK_NEAR(arena.data.collision.resolveCapsule({def.at.x + 30, floor, def.at.y}, 0.4f, 1.8f).x, def.at.x + 30, 3.0f);
    float hit = 0;
    CHECK(arena.data.collision.raycast({def.at.x, floor + 20, def.at.y}, {0, -1, 0}, 40, hit));
    CHECK(hit < 19.95f);
}

TEST("Bezirke: die Umgebung der Bauwerke ist frei und eben, auf jeder Karte") {
    int misplaced = 0;
    for (const game::DistrictDef& district : shippedDistricts().districts) {
        Arena arena(district.map);
        const float heart = arena.sim->floorAt(district.heart);
        for (const game::StructureDef& s : district.structures) {
            if (s.house()) continue;
            const Vec3 foot{s.at.x, arena.sim->floorAt(s.at), s.at.y};
            const bool level = std::abs(foot.y - heart) < 1.6f;
            const bool open = length(arena.data.collision.resolveCapsule(foot, 1.0f, 1.8f) - foot) < 0.3f;
            if (!level || !open) std::cout << "        " << game::mapInfo(district.map).key << "/" << s.id << (level ? "" : " Hoehe") << (open ? "" : " verbaut") << "\n";
            misplaced += level && open ? 0 : 1;
        }
        for (const game::BossRouteNode& node : district.colossus.route.nodes) {
            const float field = arena.sim->floorAt(node.field);
            for (const Vec2& p : node.parts) {
                const bool reachable = length(arena.sim->findSpawn(p.x, p.y) - p) <= 3.0f && std::abs(arena.sim->floorAt(p) - field) < 4.5f;
                if (!reachable) std::cout << "        " << game::mapInfo(district.map).key << "/" << node.id << " Bauteil bei " << p.x << "," << p.y << "\n";
                misplaced += reachable ? 0 : 1;
            }
        }
    }
    CHECK_EQ(misplaced, 0);
}

TEST("Bezirke: Stadthaeuser stuerzen wirklich ein und stehen nach dem Aufbau wieder") {
    for (const game::DistrictDef& district : shippedDistricts().districts) {
        Arena arena(district.map);
        arena.step();
        auto top = [&](const game::StructureDef& s) {
            float hit = 0;
            const float above = s.roof + 5.0f;
            return arena.data.collision.raycast({s.at.x, above, s.at.y}, {0, -1, 0}, above - s.base + 30.0f, hit) ? above - hit : -1e9f;
        };
        for (size_t i = 0; i < district.structures.size(); ++i) {
            const game::StructureDef& s = district.structures[i];
            if (!s.house()) continue;
            if (arena.sectors.buildings()[i] < 0) std::cout << "        " << s.building << " fehlt\n";
            CHECK(arena.sectors.buildings()[i] >= 0);
            CHECK(top(s) > s.base + 4.0f);
            arena.world.strike(district.map, int(i), s.integrity);
        }
        arena.step();
        for (const game::StructureDef& s : district.structures) {
            if (s.house() && top(s) > s.base + 2.0f) std::cout << "        " << s.building << " ragt noch " << top(s) - s.base << " m auf\n";
            CHECK(!s.house() || top(s) <= s.base + 2.0f);
        }
        arena.world.enterPhase(district.map, DistrictPhase::Reconstruction);
        arena.world.enterPhase(district.map, DistrictPhase::Restored);
        arena.step();
        for (const game::StructureDef& s : district.structures) CHECK(!s.house() || top(s) > s.base + 4.0f);
    }
}

TEST("Bezirke: Ereignisse passen zur Phase und ihre Folgen kommen an") {
    std::set<std::string> consumed;
    for (const game::DistrictDef& def : shippedDistricts().districts)
        for (const game::InfluenceDef& i : def.colossus.influences) consumed.insert(i.flag);
    for (const game::DistrictDef& def : shippedDistricts().districts) {
        const std::string key = game::mapInfo(def.map).key;
        std::set<std::string> produced;
        int perPhase[game::DISTRICT_PHASES] = {};
        for (const game::EventDef& e : game::eventCatalog().events) {
            if (e.map != key) continue;
            for (int p = 0; p < game::DISTRICT_PHASES; ++p) perPhase[p] += (e.phases >> p) & 1;
            for (const game::Consequence* c : {&e.success, &e.partial, &e.failure, &e.timeout}) {
                for (const auto& f : c->flags) produced.insert(f.first);
                for (const auto& [id, share] : c->repair) CHECK(id == "*" || id == game::THIS_PLACE || def.structure(id) >= 0);
                for (const auto& [id, amount] : c->damage) CHECK(id == "*" || id == game::THIS_PLACE || def.structure(id) >= 0);
            }
            for (const game::DistrictNeed& n : e.needs) CHECK(n.structure.empty() || def.structure(n.structure) >= 0);
        }
        for (const game::EventDef& e : game::eventCatalog().events)
            if (e.map == key && !e.easedBy.empty()) CHECK(produced.count(e.easedBy) == 1);
        for (const game::InfluenceDef& i : def.colossus.influences) {
            if (!produced.count(i.flag)) std::cout << "        " << key << ": " << i.flag << " setzt niemand\n";
            CHECK(produced.count(i.flag) == 1);
        }
        CHECK(perPhase[int(DistrictPhase::Normal)] >= 6);
        CHECK(perPhase[int(DistrictPhase::Escalation)] >= 4);
        CHECK(perPhase[int(DistrictPhase::Encounter)] >= 12);
        CHECK(perPhase[int(DistrictPhase::Aftermath)] >= 4);
        CHECK(perPhase[int(DistrictPhase::Reconstruction)] >= 4);
        CHECK(perPhase[int(DistrictPhase::Restored)] >= 3);
    }
}

TEST("Bezirke: der Direktor startet nur Ereignisse der laufenden Phase") {
    Arena arena;
    for (const DistrictPhase phase : {DistrictPhase::Escalation, DistrictPhase::Aftermath, DistrictPhase::Reconstruction, DistrictPhase::Restored}) {
        arena.world.enterPhase(HERE, phase);
        arena.run(25.0f);
        CHECK(arena.status().phase == phase || phase == DistrictPhase::Reconstruction);
        const std::vector<Vec2> troubled = arena.sim->troubledPlaces();
        for (const game::WorldEvent& e : arena.sim->worldEvents()) {
            const uint8_t phases = game::eventCatalog().events[size_t(e.def)].phases;
            const bool farAway = !troubled.empty() && std::all_of(troubled.begin(), troubled.end(), [&](Vec2 p) { return length(p - arena.sim->eventSite(e).at) > 300.0f; });
            const bool everyday = farAway && (phases & game::phaseBit(DistrictPhase::Normal)) != 0;
            if (!e.engaged && !everyday) CHECK((phases & game::phaseBit(arena.status().phase)) != 0);
        }
    }
}

TEST("Koloss: er erscheint mit seinen Bauteilen und ist hinter den Schilden kaum verwundbar") {
    Arena arena;
    arena.startEncounter();
    const game::ColossalFight& fight = arena.sim->colossus();
    const game::Actor* boss = arena.sim->find(fight.body);
    CHECK(boss != nullptr);
    CHECK(arena.sim->colossusGuarded());
    int alive = 0;
    for (const int id : fight.parts) alive += id && arena.sim->find(id) ? 1 : 0;
    CHECK(alive >= 2);
}

TEST("Koloss: gefallene Schilde oeffnen ein Zeitfenster und wachsen wieder nach") {
    Arena arena;
    arena.startEncounter();
    for (const int id : std::vector<int>(arena.sim->colossus().parts))
        if (id) arena.fell(id);
    arena.holdGround(1.5f);
    CHECK(!arena.sim->colossusGuarded());
    CHECK(!arena.sim->colossus().shards.empty());
    arena.holdGround(10.0f);
    CHECK(!arena.sim->colossusGuarded());
    CHECK(arena.sim->colossusOpen());
    float reform = 0;
    for (const auto& p : arena.def().colossus.parts)
        if (p.role == game::PartRole::Shield) reform = std::max(reform, p.reform);
    for (int s = 0; s < int(reform) + 5 && !arena.sim->colossusGuarded(); ++s) arena.holdGround(1.0f);
    CHECK(arena.sim->colossusGuarded());
}

namespace {

void breakShields(Arena& arena) {
    for (const int id : std::vector<int>(arena.sim->colossus().parts))
        if (id) arena.fell(id);
    arena.holdGround(1.0f);
}

void hurtColossus(Arena& arena, float share) {
    for (const game::ColossalFoot& foot : arena.sim->colossus().feet)
        if (game::Actor* leg = arena.sim->find(foot.actor)) {
            leg->hp -= leg->maxHp * share;
            break;
        }
    arena.step();
}

/** Puts the titan at the second stop of its way, where an event has to wound it. */
void bringToTrial(Arena& arena) {
    arena.startEncounter();
    game::EncounterStatus& e = arena.world.encounter(arena.plan.id);
    e.joined = true;
    e.route.halt = 0.1f;
    for (int s = 0; s < 240 && !arena.sim->colossusOnTrial(); ++s) {
        arena.stand(arena.sim->colossusMarches() ? arena.sim->colossus().at : arena.sim->colossalField());
        arena.run(1.0f);
    }
    CHECK(arena.sim->colossusOnTrial());
    arena.run(0.5f);
}

}  // namespace

TEST("Koloss: an einem Halt verliert er nur einen Teil seines Lebens, dann zieht er weiter") {
    Arena arena;
    arena.startEncounter();
    breakShields(arena);
    CHECK(arena.sim->colossusOpen());
    hurtColossus(arena, 0.9f);
    CHECK_NEAR(arena.status().encounter.health, 1.0f - arena.def().colossus.stationShare, 0.01f);
    arena.run(1.0f);
    CHECK(arena.sim->colossusMarches());
    CHECK(!arena.sim->colossusOpen());
}

TEST("Koloss: solange er kniet, bleibt er am Fleck und greift nicht an") {
    Arena arena;
    arena.startEncounter();
    breakShields(arena);
    const Vec2 at = arena.sim->colossus().at;
    const float yaw = arena.sim->colossus().yaw;
    const std::vector<game::ColossalFoot> feet = arena.sim->colossus().feet;
    const int body = arena.sim->colossus().body;
    for (float t = 0; t < arena.def().colossus.openSeconds - 3.0f; t += 0.5f) {
        arena.holdGround(0.5f);
        CHECK(arena.sim->colossusOpen());
        CHECK(std::none_of(arena.sim->telegraphs().begin(), arena.sim->telegraphs().end(), [&](const game::Telegraph& w) { return w.owner == body && w.attack >= 0; }));
    }
    CHECK_NEAR(length(arena.sim->colossus().at - at), 0.0f, 1e-3f);
    CHECK_NEAR(arena.sim->colossus().yaw, yaw, 1e-3f);
    for (size_t i = 0; i < feet.size(); ++i) CHECK(length(arena.sim->colossus().feet[i].at - feet[i].to) < 0.1f);
}

TEST("Koloss: am zweiten Halt verwundet ihn nur das Ereignis, auf jeder Karte") {
    for (const game::DistrictDef& def : shippedDistricts().districts) {
        Arena arena(def.map);
        bringToTrial(arena);
        const game::WorldEvent* trial = arena.sim->titanTrial();
        CHECK(trial != nullptr);
        if (!trial) continue;
        const float before = arena.status().encounter.health;
        hurtColossus(arena, 0.0f);
        CHECK(!arena.sim->colossusOpen());
        CHECK(!game::attackableTitanFoot(*arena.sim, arena.post).has_value());
        for (size_t i = 0; i < def.colossus.parts.size(); ++i) CHECK(!game::titanPartAttackable(*arena.sim, i));
        arena.sim->concludeTrial(true);
        arena.run(0.1f);
        CHECK_NEAR(arena.status().encounter.health, before - def.colossus.trialShare, 0.02f);
        for (int s = 0; s < 12 && !arena.sim->colossusMarches(); ++s) arena.run(1.0f);
        CHECK(arena.sim->colossusMarches());
    }
}

TEST("Koloss: ein gescheitertes Ereignis kostet ihn nichts, und er zieht staerker weiter") {
    Arena arena;
    bringToTrial(arena);
    const float before = arena.status().encounter.health, pressure = arena.status().encounter.pressure;
    arena.sim->concludeTrial(false);
    arena.run(1.0f);
    CHECK_NEAR(arena.status().encounter.health, before, 0.005f);
    CHECK(arena.status().encounter.pressure > pressure);
    CHECK(arena.sim->colossusMarches());
}

TEST("Koloss: ein Geraet unterbricht das Ritual und macht ihn verwundbar") {
    Arena arena;
    arena.startEncounter();
    const auto& parts = arena.def().colossus.parts;
    const auto device = std::find_if(parts.begin(), parts.end(), [](const auto& p) { return p.role == game::PartRole::Device; });
    CHECK(device != parts.end());
    for (int s = 0; s < 90 && arena.sim->colossus().channel <= 0; ++s) arena.holdGround(1.0f);
    CHECK(arena.sim->colossus().channel > 0);
    arena.stand(arena.sim->colossalPartAt(size_t(device - parts.begin())));
    game::PlayerInput use;
    use.interact = true;
    arena.step(use);
    CHECK(arena.sim->colossus().channel <= 0);
    CHECK(arena.sim->colossus().stagger > 0);
}

TEST("Koloss: ein unbehelligtes Ritual treibt die Verderbnis voran") {
    Arena arena;
    arena.startEncounter();
    arena.world.encounter(HERE).route.halt = 200.0f;
    arena.holdGround(75.0f);
    CHECK(arena.status().encounter.pressure > arena.def().colossus.ritual.pressure * 0.9f);
}

TEST("Koloss: Sieg fuehrt in die Nachwehen, zahlt aus und laesst den Bezirk weiterlaufen") {
    Arena arena;
    arena.startEncounter();
    const int coins = arena.sim->progress().coins;
    arena.world.credit(HERE, "Held", game::ContributionKind::Damage, 200);
    arena.fell(arena.sim->colossus().body);
    arena.run(1.2f);
    CHECK(arena.status().phase == DistrictPhase::Aftermath);
    CHECK(arena.status().outcome == EncounterOutcome::Repelled);
    CHECK(arena.noticed(game::RewardNotice::DistrictWon));
    CHECK(arena.sim->progress().coins >= coins + arena.def().victory.coins);
    CHECK(arena.sim->districtReward().has_value());
    arena.run(game::COLOSSAL_DEATH_SECONDS + 1.0f);
    CHECK(arena.sim->colossus().body == 0);
    for (const game::Actor& a : arena.sim->actors()) CHECK(a.colossal == game::NOT_COLOSSAL);
}

TEST("Koloss: volle Verderbnis heisst Niederlage, der Bezirk wird staerker zerstoert") {
    Arena arena;
    arena.startEncounter();
    arena.placeColossus(arena.def().colossus.route.goal, 0.0f);
    arena.world.credit(HERE, "Held", game::ContributionKind::Damage, 20);
    arena.world.encounter(HERE).pressure = 0.9999f;
    arena.run(3.0f);
    CHECK(arena.status().outcome == EncounterOutcome::Lost);
    CHECK(arena.status().phase == DistrictPhase::Aftermath);
    CHECK(arena.noticed(game::RewardNotice::DistrictLost));
    int near = 0;
    for (size_t i = 0; i < arena.status().structures.size(); ++i) {
        const bool struck = arena.status().structures[i].integrity < 1.0f;
        const float distance = length(arena.def().structures[i].at - arena.node(arena.def().colossus.route.goal).at);
        if (distance >= arena.def().colossus.blastRadius * 0.6f) continue;
        CHECK(struck);
        ++near;
    }
    CHECK(near >= 3);
}

TEST("Koloss: laeuft die Zeit ab, zieht er ab und der Bezirk bleibt beschaedigt") {
    Arena arena;
    arena.startEncounter();
    arena.world.credit(HERE, "Held", game::ContributionKind::Damage, 20);
    for (int second = 0; second < 40 * 60 && arena.status().phase == DistrictPhase::Encounter; ++second) {
        arena.world.attend(HERE);
        arena.world.advance(1.0f);
    }
    CHECK(arena.status().outcome == EncounterOutcome::Expired);
    arena.run(1.0f);
    CHECK(!arena.sim->colossusFights());
}

namespace {

void joinFight(Arena& arena) {
    arena.startEncounter();
    arena.fell(arena.sim->colossus().parts.front());
    arena.holdGround(1.5f);
    CHECK(arena.status().encounter.joined);
}

}  // namespace

TEST("Koloss: laufen alle Helden davon, ist der Kampf nach kurzer Frist verloren") {
    Arena arena;
    joinFight(arena);
    const Vec2 away = arena.node(arena.def().colossus.route.goal).field;
    arena.stand(away);
    arena.holdGround(game::DESERTION_SECONDS - 5.0f);
    CHECK(arena.sim->colossusFights());
    CHECK(arena.status().encounter.forsaken());
    arena.stand(arena.sim->colossalField());
    arena.holdGround(1.0f);
    CHECK(!arena.status().encounter.forsaken());
    arena.stand(away);
    arena.holdGround(game::DESERTION_SECONDS - 5.0f);
    CHECK(arena.sim->colossusFights());
    arena.holdGround(7.0f);
    CHECK(arena.status().outcome == EncounterOutcome::Lost);
    CHECK(arena.status().phase == DistrictPhase::Aftermath);
    CHECK(arena.noticed(game::RewardNotice::DistrictLost));
}

TEST("Koloss: wer sich zu ihm zurueckkaempft, verliert den Kampf nicht, blosses Umherstreifen rettet ihn nicht") {
    Arena arena;
    joinFight(arena);
    const auto put = [&](Vec2 at) {
        game::CharacterState& hero = arena.sim->player().anim;
        hero.pos = {at.x, arena.sim->floorAt(at), at.y};
        hero.velocity = {0, 0};
    };
    const auto towardsColossus = [&] {
        const Vec3 at = arena.sim->player().anim.pos;
        return arena.sim->colossus().at - Vec2{at.x, at.z};
    };
    put(arena.sim->colossus().at + Vec2{260, 0});
    for (int stride = 0; stride < 11 && length(towardsColossus()) > 105.0f; ++stride) {
        const Vec3 at = arena.sim->player().anim.pos;
        put(Vec2{at.x, at.z} + normalize(towardsColossus()) * 15.0f);
        arena.run(game::DESERTION_SECONDS * 0.4f);
        CHECK(arena.sim->colossusFights());
    }
    const Vec2 lair = arena.sim->colossus().at;
    const Vec2 outskirts = arena.node(arena.def().colossus.route.goal).field;
    const Vec2 outward = normalize(outskirts - lair);
    for (int s = 0; s < int(game::DESERTION_SECONDS) + 12 && arena.sim->colossusFights(); ++s) {
        put(outskirts + outward * (s % 2 ? 40.0f : 0.0f));
        arena.run(1.0f);
    }
    CHECK(arena.status().outcome == EncounterOutcome::Lost);
}

TEST("Koloss: gefallene Helden halten den Kampf nicht auf") {
    Arena arena;
    joinFight(arena);
    arena.sturdy = false;
    for (int s = 0; s < int(game::DESERTION_SECONDS) + 3 && arena.sim->colossusFights(); ++s) {
        arena.sim->player().hp = 0, arena.sim->player().deadTime = 0;
        arena.run(1.0f);
    }
    CHECK(arena.status().outcome == EncounterOutcome::Lost);
}

TEST("Koloss: wer den Bezirk mitten im Kampf verlaesst, verliert ihn, auch ueber Speichern und Laden") {
    Arena arena;
    joinFight(arena);
    arena.world.advance(game::DESERTION_SECONDS * 0.5f);
    JsonVal stored;
    CHECK(parseJson(arena.world.write(), stored));
    game::DistrictWorld later(shippedDistricts(), 5);
    std::vector<std::string> problems;
    CHECK(later.read(stored, problems));
    CHECK(later.status(HERE).phase == DistrictPhase::Encounter);
    later.advance(game::DESERTION_SECONDS * 0.6f);
    CHECK(later.status(HERE).outcome == EncounterOutcome::Lost);
}

TEST("Koloss: hat ihn noch niemand getroffen, zieht er ohne Helden weiter") {
    Arena arena;
    arena.startEncounter();
    CHECK(!arena.status().encounter.joined);
    arena.stand(arena.node(arena.def().colossus.route.goal).field);
    const Vec2 start = arena.sim->colossus().at;
    arena.holdGround(game::DESERTION_SECONDS * 1.5f);
    CHECK(arena.sim->colossusFights());
    CHECK(length(arena.sim->colossus().at - start) > 20.0f);
}

TEST("Koloss: Vorarbeit in der Eskalation schwaecht ihn") {
    Arena plain, prepared;
    game::Consequence c;
    for (const auto& i : prepared.def().colossus.influences)
        if (i.per < 0) c.flags.emplace_back(i.flag, 1);
    prepared.world.apply(HERE, c);
    float weaker = 0;
    for (const game::InfluenceOn on : {game::InfluenceOn::Health, game::InfluenceOn::Parts, game::InfluenceOn::Damage, game::InfluenceOn::Summons, game::InfluenceOn::Pressure})
        weaker += plain.world.influence(HERE, on) - prepared.world.influence(HERE, on);
    CHECK(weaker > 0.2f);
}

TEST("Koloss: seine Schlaege beschaedigen Bauwerke") {
    Arena arena;
    arena.startEncounter();
    const int before = arena.status().structureRevision;
    arena.run(60.0f);
    CHECK(arena.status().structureRevision > before);
}

TEST("Koloss: die Schneise eines Schlags laeuft vom Einschlag vom Titanen weg bis an die Reichweite") {
    game::ColossalAttackDef attack;
    attack.reach = 85, attack.wake = 22, attack.destruction = 130;
    const game::Telegraph wake = game::wakeBeyond(attack, {0, 0}, {0, 30}, 18);
    CHECK(wake.contains({0, 80}));
    CHECK(wake.contains({20, 60}));
    CHECK(!wake.contains({0, 10}));
    CHECK(!wake.contains({30, 60}));
    CHECK(!wake.contains({0, 90}));
    attack.wake = 0;
    CHECK_EQ(game::wakeBeyond(attack, {0, 0}, {0, 30}, 18).radius, 0.0f);
}

TEST("Koloss: jeder Titan kann alles einreissen, was seine Angriffe erreichen") {
    for (const game::DistrictDef& def : shippedDistricts().districts) {
        float farthest = 0;
        bool ploughs = false, levels = false;
        for (const game::ColossalAttackDef& a : def.colossus.attacks) {
            if (a.pattern != game::ColossalPattern::Summon) CHECK(a.destruction > 0);
            farthest = std::max(farthest, a.reach);
            ploughs |= a.wake > 0, levels |= a.destruction >= 100;
        }
        CHECK(farthest >= 85.0f);
        CHECK(ploughs);
        CHECK(levels);
    }
}

TEST("Koloss: der Zustand bleibt beim Verlassen und Wiederkommen erhalten") {
    Arena arena;
    arena.startEncounter();
    arena.sim->find(arena.sim->colossus().body)->hp *= 0.8f;
    arena.run(0.1f);
    const float health = arena.status().encounter.health;
    arena.sim->changeMap(&arena.plan, nullptr, arena.plan.spawn, 0, arena.plan.spawnY);
    CHECK(arena.sim->colossus().body == 0);
    arena.stand(arena.sim->colossalField());
    arena.run(0.2f);
    const game::Actor* boss = arena.sim->find(arena.sim->colossus().body);
    CHECK(boss != nullptr);
    CHECK_NEAR(boss->hp / boss->maxHp, health, 0.02f);
}

TEST("Koloss: wer mitten im Kampf dazukommt, kennt sofort den ganzen Weltzustand") {
    Arena host;
    host.world.strike(HERE, 1, 60.0f);
    host.world.credit(HERE, "Fremder", game::ContributionKind::Damage, 40);
    host.startEncounter();
    host.run(5.0f);
    game::CombatServer server(*host.sim);
    server.tick();
    const game::CombatSnapshot first = server.snapshot();
    CHECK(first.district.has_value());
    CHECK_EQ(first.district->others.size(), size_t(game::MAP_COUNT - 1));
    CHECK_EQ(first.district->here.contributions.count("Fremder"), size_t(0));
    CHECK(!first.telegraphs.empty() || host.sim->telegraphs().empty());

    Arena guest;
    game::CombatClient client(*guest.sim, &guest.world);
    client.receive(first);
    CHECK(guest.status().phase == DistrictPhase::Encounter);
    CHECK_NEAR(guest.status().structures[1].integrity, host.status().structures[1].integrity, 1e-6);
    CHECK_NEAR(guest.status().encounter.health, host.status().encounter.health, 1e-6);
    CHECK_EQ(guest.sim->colossus().parts.size(), host.sim->colossus().parts.size());
    for (const game::DistrictDef& def : shippedDistricts().districts) CHECK(guest.world.status(def.map).phase == host.world.status(def.map).phase);
    guest.sectors.refresh(guest.data.collision, guest.data.scene, guest.world, HERE, guest.plan.spawnY);
    CHECK_EQ(guest.sectors.obstacles().size(), host.sectors.obstacles().size());
    server.tick();
    CHECK(!server.snapshot().district.has_value());
    for (int i = 0; i < 12; ++i) server.tick();
    CHECK(server.snapshot().district.has_value());
}

namespace {

std::string routeOf(const game::DistrictDef& def, const game::DistrictStatus& status) {
    std::string route;
    for (const int n : status.encounter.route.visited) route += def.colossus.route.nodes[size_t(n)].id + " ";
    return route;
}

struct Journey {
    game::DistrictWorld world;
    const game::DistrictDef& def;
    bool arrived = false;
    float seconds = 0;
    std::vector<int> visited;
    std::vector<bool> trials;

    Journey(const game::DistrictDef& district, uint32_t seed, const std::vector<std::pair<std::string, int>>& flags = {}) : world(shippedDistricts(), seed), def(district) {
        world.enterPhase(def.map, DistrictPhase::Encounter);
        game::Consequence prepared;
        prepared.flags = flags;
        world.apply(def.map, prepared);
        for (; seconds < 1800 && world.status(def.map).phase == DistrictPhase::Encounter && !arrived; seconds += 0.5f) {
            world.advance(0.5f);
            const game::RouteProgress& route = world.status(def.map).encounter.route;
            if (route.visited.size() > visited.size()) {
                visited = route.visited;
                trials.push_back(world.status(def.map).encounter.trial);
            }
            arrived = world.atDestination(def.map);
        }
    }
    bool passes(int node) const { return std::find(visited.begin(), visited.end(), node) != visited.end(); }
};

int journeysThrough(const game::DistrictDef& def, int node, const std::vector<std::pair<std::string, int>>& flags) {
    int through = 0;
    for (uint32_t seed = 0; seed < 40; ++seed) through += Journey(def, seed * 131 + 3, flags).passes(node) ? 1 : 0;
    return through;
}

}  // namespace

TEST("Koloss: Schaden und Ereignis wechseln sich ab, und der letzte Halt ist immer ein Kampf") {
    for (const game::DistrictDef& def : shippedDistricts().districts) {
        const Journey journey(def, 21);
        CHECK(!journey.trials.empty());
        CHECK(!journey.trials.front());
        CHECK(!journey.trials.back());
        for (size_t i = 1; i < journey.trials.size(); ++i) CHECK(!(journey.trials[i] && journey.trials[i - 1]));
        CHECK(std::count(journey.trials.begin(), journey.trials.end(), true) >= 1);
    }
}

TEST("Wegenetz: jeder Koloss erreicht sein Ziel ohne Umkehr und nimmt verschiedene Wege") {
    for (const game::DistrictDef& def : shippedDistricts().districts) {
        std::set<std::string> routes;
        for (uint32_t seed = 0; seed < 40; ++seed) {
            const Journey journey(def, seed * 77 + 5);
            CHECK(journey.arrived);
            CHECK_EQ(std::set<int>(journey.visited.begin(), journey.visited.end()).size(), journey.visited.size());
            CHECK(journey.world.status(def.map).encounter.route.forced || int(journey.visited.size()) >= 2 + def.colossus.route.leastSectors);
            routes.insert(routeOf(def, journey.world.status(def.map)));
        }
        std::cout << "        " << game::mapInfo(def.map).key << ": " << routes.size() << " Wege\n";
        CHECK(routes.size() >= 4);
    }
}

TEST("Wegenetz: sind alle Wege gesperrt, bricht er auf dem Notweg durch") {
    for (const game::DistrictDef& def : shippedDistricts().districts) {
        std::vector<std::pair<std::string, int>> flags;
        for (const game::BossRouteNode& node : def.colossus.route.nodes) flags.emplace_back("sperre_" + node.id, 1), flags.emplace_back("barrikade_" + node.id, 1);
        const Journey blocked(def, 9, flags);
        CHECK(blocked.arrived);
        CHECK(blocked.world.status(def.map).encounter.route.forced);
    }
}

TEST("Wegenetz: Sperren, Barrikaden und Koeder der Spieler lenken ihn um") {
    for (const game::DistrictDef& def : shippedDistricts().districts) {
        const game::BossRouteGraph& graph = def.colossus.route;
        const int first = graph.edges[size_t(graph.leaving(graph.start).front())].to;
        const std::string& id = graph.nodes[size_t(first)].id;
        const int usual = journeysThrough(def, first, {}), lured = journeysThrough(def, first, {{"lockung_" + id, 1}});
        const int barred = journeysThrough(def, first, {{"sperre_" + id, 1}}), delayed = journeysThrough(def, first, {{"barrikade_" + id, 1}});
        std::cout << "        " << id << ": sonst " << usual << ", Koeder " << lured << ", Barrikade " << delayed << ", Sperre " << barred << " von 40\n";
        CHECK(lured > usual);
        CHECK(delayed <= usual);
        CHECK(barred < usual);
    }
}

TEST("Wegenetz: eine Barrikade kostet ihn Zeit") {
    const game::DistrictDef& def = *shippedDistricts().of(HERE);
    std::vector<std::pair<std::string, int>> flags;
    for (const game::BossRouteNode& node : def.colossus.route.nodes) flags.emplace_back("barrikade_" + node.id, 1);
    float usual = 0, delayed = 0;
    for (uint32_t seed = 0; seed < 12; ++seed) usual += Journey(def, seed).seconds, delayed += Journey(def, seed, flags).seconds;
    CHECK(delayed > usual + 12 * 30.0f);
}

constexpr float SIDE_STEP = 6.0f;

TEST("Wegenetz: zerstoert wird, was am tatsaechlichen Weg steht") {
    for (const game::DistrictDef& def : shippedDistricts().districts) {
        int ruins = 0, elsewhere = 0;
        const Journey journey(def, 21);
        std::vector<Vec2> walked;
        const game::BossRouteGraph& graph = def.colossus.route;
        for (size_t i = 0; i + 1 < journey.visited.size(); ++i)
            for (const int k : graph.leaving(journey.visited[i]))
                if (graph.edges[size_t(k)].to == journey.visited[i + 1])
                    for (float at = 0; at <= graph.edges[size_t(k)].length; at += 2.0f) walked.push_back(game::alongPolyline(graph.line(k), at));
        for (size_t i = 0; i < def.structures.size(); ++i) {
            if (journey.world.status(def.map).structures[i].integrity > 0) continue;
            float nearest = 1e9f;
            for (const Vec2& p : walked) nearest = std::min(nearest, def.structures[i].house() ? def.structures[i].distanceToHouse(p) : length(def.structures[i].at - p));
            ++ruins;
            elsewhere += nearest > def.colossus.reachAt(def.structures[i].house() ? def.structures[i].roof - def.structures[i].base : 0.0f) + SIDE_STEP ? 1 : 0;
        }
        std::cout << "        " << game::mapInfo(def.map).key << ": " << ruins << " Ruinen am Weg, " << elsewhere << " abseits\n";
        CHECK(ruins >= 8);
        CHECK(elsewhere * 10 <= ruins);
        CHECK(ruins < int(def.structures.size()) * 9 / 10);
    }
}

TEST("Wegenetz: Weg, Ort und Schaden ueberstehen Speichern und Laden") {
    const game::DistrictDef& def = *shippedDistricts().of(HERE);
    game::DistrictWorld before(shippedDistricts(), 4), after(shippedDistricts(), 99);
    before.enterPhase(HERE, DistrictPhase::Encounter);
    for (int i = 0; i < 2000 && !(before.status(HERE).encounter.route.travelling() && before.status(HERE).encounter.route.visited.size() >= 2); ++i) before.advance(0.5f);
    before.encounter(HERE).health = 0.6f;
    JsonVal stored;
    CHECK(parseJson(before.write(), stored));
    std::vector<std::string> problems;
    CHECK(after.read(stored, problems));
    const game::RouteProgress &a = before.status(HERE).encounter.route, &b = after.status(HERE).encounter.route;
    CHECK(a.visited == b.visited);
    CHECK_EQ(a.edge, b.edge);
    CHECK_NEAR(a.along, b.along, 0.1f);
    CHECK_NEAR(after.status(HERE).encounter.health, 0.6f, 1e-3f);
    CHECK(routeOf(def, before.status(HERE)) == routeOf(def, after.status(HERE)));
}

namespace {

void marchThroughTown(MapId map) {
    Arena arena(map);
    arena.startEncounter();
    const game::ColossalDef& c = arena.def().colossus;
    CHECK(c.height > 30.0f * 1.8f);
    size_t stops = 0;
    int fightingOnTheMove = 0, crushed = 0;
    float longestStandstill = 0, standstill = 0;
    Vec2 last = arena.sim->colossus().at;
    float seconds = 0;
    for (; seconds < 16 * 60 && !arena.world.atDestination(map) && arena.sim->colossusFights(); seconds += 1.0f) {
        arena.world.encounter(map).pressure = std::min(arena.status().encounter.pressure, 0.3f);
        arena.stand(arena.sim->colossusMarches() ? arena.sim->colossus().at : arena.sim->colossalField());
        arena.run(1.0f);
        const bool moved = length(arena.sim->colossus().at - last) > 0.5f;
        last = arena.sim->colossus().at;
        standstill = moved ? 0.0f : standstill + 1.0f;
        longestStandstill = std::max(longestStandstill, standstill);
        stops = arena.status().encounter.route.visited.size();
        fightingOnTheMove += arena.sim->colossusMarches() && !arena.sim->telegraphs().empty() ? 1 : 0;
    }
    for (const game::StructureStatus& s : arena.status().structures) crushed += s.integrity <= 0 ? 1 : 0;
    std::cout << "        " << game::mapInfo(map).key << ": Ziel nach " << int(seconds) << " s ueber " << routeOf(arena.def(), arena.status()) << "| " << crushed << " Ruinen, " << fightingOnTheMove
              << " s Angriffe im Gehen, laengster Halt " << int(longestStandstill) << " s\n";
    CHECK(arena.world.atDestination(map));
    CHECK(arena.status().encounter.route.forced || stops >= 2 + size_t(c.route.leastSectors));
    CHECK(longestStandstill < 300.0f);
    CHECK(fightingOnTheMove >= 10);
    CHECK(crushed >= 10);
}

}  // namespace

TEST("Koloss: nichts, was er auf seinem Weg beruehrt, bleibt stehen") {
    for (const game::DistrictDef& def : shippedDistricts().districts) {
        CHECK(!def.colossus.outline.empty());
        const Journey journey(def, 21);
        int standing = 0;
        for (size_t leg = 0; leg + 1 < journey.visited.size(); ++leg)
            for (const int k : def.colossus.route.leaving(journey.visited[leg])) {
                if (def.colossus.route.edges[size_t(k)].to != journey.visited[leg + 1] || def.colossus.route.edges[size_t(k)].via == game::Locomotion::Portal) continue;
                for (float at = 0; at <= def.colossus.route.edges[size_t(k)].length; at += 2.0f) {
                    const Vec2 there = game::alongPolyline(def.colossus.route.line(k), at);
                    for (size_t i = 0; i < def.structures.size(); ++i) {
                        const game::StructureDef& s = def.structures[i];
                        if (s.house() && journey.world.status(def.map).structures[i].integrity > 0 && s.distanceToHouse(there) + SIDE_STEP < def.colossus.reachAt(s.roof - s.base - 4.0f)) ++standing;
                    }
                }
            }
        CHECK_EQ(standing, 0);
    }
}

TEST("Koloss: Zug durch die Innenstadt") { marchThroughTown(MapId::Innenstadt); }
TEST("Koloss: Zug durch den Industriebezirk") { marchThroughTown(MapId::Industriebezirk); }
TEST("Koloss: Zug durch das Hafenviertel") { marchThroughTown(MapId::Hafenviertel); }
TEST("Koloss: Zug durch die Tiefe") { marchThroughTown(MapId::DieTiefe); }
TEST("Koloss: Zug durch den Wissenschaftsbezirk") { marchThroughTown(MapId::Wissenschaftsbezirk); }
TEST("Koloss: Zug durch den Aussenbezirk") { marchThroughTown(MapId::Aussenbezirk); }
TEST("Koloss: Zug durch Atoxic") { marchThroughTown(MapId::Atoxic); }

TEST("Koloss: Schaden und zerbrochene Bauteile wandern mit ihm in den naechsten Abschnitt") {
    Arena arena;
    arena.startEncounter();
    for (const int id : std::vector<int>(arena.sim->colossus().parts))
        if (id) arena.fell(id);
    arena.sim->find(arena.sim->colossus().body)->hp *= 0.7f;
    arena.run(1.0f);
    arena.world.encounter(HERE).route.halt = 0.1f;
    for (int s = 0; s < 40 && !arena.sim->colossusMarches(); ++s) arena.run(1.0f);
    CHECK(arena.sim->colossusMarches());
    CHECK_NEAR(arena.status().encounter.health, 0.7f, 0.03f);
    int broken = 0;
    for (const game::PartStatus& p : arena.status().encounter.parts) broken += p.health <= 0 ? 1 : 0;
    CHECK(broken >= 2);
}

namespace {

void setMarching(Arena& arena) {
    arena.world.encounter(HERE).route.halt = 0.1f;
    for (int s = 0; s < 40 && !arena.sim->colossusMarches(); ++s) arena.run(1.0f);
    CHECK(arena.sim->colossusMarches());
}

}  // namespace

TEST("Koloss: seine Bauteile wandern nicht mit, sie versinken und wachsen am naechsten Halt neu") {
    Arena arena;
    arena.startEncounter();
    const std::vector<Vec2> old = arena.sim->colossalStop().parts;
    setMarching(arena);
    const std::vector<Vec2> next = arena.sim->colossalStop().parts;
    CHECK(length(old[0] - next[0]) > 20.0f);
    for (int tick = 0; tick < int(3.0f / TICK); ++tick) {
        arena.step();
        for (size_t i = 0; i < next.size(); ++i) {
            const Vec2 at = arena.sim->colossalPartAt(i);
            CHECK(length(at - old[i]) < 0.5f || length(at - next[i]) < 0.5f);
        }
    }
    for (size_t i = 0; i < next.size(); ++i) {
        CHECK(length(arena.sim->colossalPartAt(i) - next[i]) < 0.5f);
        CHECK_NEAR(arena.sim->colossalPartGrown(i), 1.0f, 1e-3f);
    }
}

TEST("Koloss: vorauslaufen und am naechsten Halt die Schilde brechen gilt nicht als Flucht") {
    Arena arena;
    arena.startEncounter();
    arena.world.encounter(HERE).joined = true;
    setMarching(arena);
    arena.run(3.0f);
    arena.stand(arena.sim->colossalStop().field);
    const game::ObjectiveGuide guide = game::guideThroughTitanFight(*arena.sim, arena.sim->player());
    CHECK(guide.instruction.starts_with("Lauf voraus"));
    CHECK(guide.instruction.find(arena.sim->colossalStop().name) != std::string::npos);
    arena.holdGround(2.0f);
    CHECK_NEAR(arena.status().encounter.deserted, 0.0f, 1e-3f);
    for (size_t i = 0; i < arena.def().colossus.parts.size(); ++i)
        if (arena.def().colossus.parts[i].role == game::PartRole::Shield) arena.fell(arena.sim->colossus().parts[i]);
    arena.holdGround(1.0f);
    CHECK(!arena.sim->colossusGuarded());
}

TEST("Koloss: der Hinweis nennt Schilde, dann den Titanen, beim Ritual das Geraet") {
    Arena arena;
    arena.startEncounter();
    const auto hint = [&] { return game::guideThroughTitanFight(*arena.sim, arena.sim->player()).instruction; };
    CHECK(hint().find("Zerstoere zuerst: Seelenschrein (noch 3)") != std::string::npos);
    for (const int id : std::vector<int>(arena.sim->colossus().parts))
        if (id) arena.fell(id);
    arena.holdGround(1.0f);
    CHECK(hint().starts_with("Er kniet"));
    for (int s = 0; s < 90 && arena.sim->colossus().channel <= 0; ++s) {
        arena.world.encounter(HERE).route.halt = 60.0f;
        arena.holdGround(1.0f);
    }
    CHECK(arena.sim->colossus().channel > 0);
    CHECK(hint().starts_with("Unterbrich das Ritual") || hint().starts_with("Druecke E"));
}

TEST("Koloss: markiert ist nur, was sich gerade angreifen laesst") {
    Arena arena;
    arena.startEncounter();
    const size_t parts = arena.def().colossus.parts.size();
    const auto marked = [&] {
        size_t count = 0;
        for (size_t i = 0; i < parts; ++i) count += game::titanPartAttackable(*arena.sim, i) ? 1 : 0;
        return count;
    };
    const auto footMarked = [&] { return game::attackableTitanFoot(*arena.sim, arena.post).has_value(); };
    const auto rings = [&] {
        std::vector<game::GroundMark> marks;
        game::appendTargetRings(*arena.sim, nullptr, marks);
        return marks.size();
    };
    CHECK_EQ(marked(), size_t(3));
    CHECK_EQ(rings(), size_t(3));
    CHECK(!footMarked());
    for (const int id : std::vector<int>(arena.sim->colossus().parts))
        if (id) arena.fell(id);
    arena.holdGround(1.0f);
    CHECK_EQ(marked(), size_t(0));
    CHECK(footMarked());
    CHECK_EQ(rings(), size_t(1));
}

TEST("Koloss: am Ziel besiegt zaehlt anders als unterwegs, und das Ziel hat seinen eigenen Endkampf") {
    Arena arena;
    arena.startEncounter();
    arena.placeColossus(arena.def().colossus.route.goal, 0.0f);
    CHECK(arena.sim->colossusAtGoal());
    const float before = arena.status().encounter.pressure;
    arena.run(20.0f);
    CHECK(arena.status().encounter.pressure > before);
    arena.world.credit(HERE, "Held", game::ContributionKind::Damage, 200);
    arena.fell(arena.sim->colossus().body);
    arena.run(1.5f);
    CHECK(arena.status().outcome == EncounterOutcome::Won);
}

namespace {

float walkRest(const Arena& arena, Vec2 from, Vec2 to) {
    game::OpenWayLimits limits;
    limits.margin = 40.0f;
    const std::vector<Vec2> way = game::findOpenWay(arena.data.collision, {from.x, arena.sim->floorAt(from), from.y}, to, limits);
    return length((way.empty() ? from : way.back()) - to);
}

int abyssesUnderRuins(MapId map) {
    Arena arena(map);
    std::vector<Vec3> floors;
    for (const game::StructureDef& s : arena.def().structures) {
        if (!s.house()) continue;
        for (int i = -3; i <= 3; ++i)
            for (int j = -3; j <= 3; ++j) {
                const Vec2 at = game::structurePoint(s, {float(i) * 4.0f, float(j) * 4.0f});
                float floor = 0;
                if (arena.data.collision.groundHeight(at.x, at.y, s.base + 0.5f, 1.35f, floor)) floors.push_back({at.x, floor, at.y});
            }
    }
    for (size_t i = 0; i < arena.def().structures.size(); ++i) arena.world.strike(map, int(i), 1e6f);
    arena.sectors.refresh(arena.data.collision, arena.data.scene, arena.world, map, arena.plan.spawnY);
    int abysses = 0;
    for (const Vec3 at : floors) {
        float floor = 0;
        if (!arena.data.collision.groundHeight(at.x, at.z, at.y, 1.35f, floor)) ++abysses;
    }
    CHECK(floors.size() > 100);
    return abysses;
}

bool walksOutOf(const Arena& arena, const game::StructureDef& s, Vec3 from) {
    game::OpenWayLimits limits;
    limits.margin = 12.0f;
    limits.mostCells = 5000;
    for (const Vec2 side : {Vec2{1, 0}, Vec2{-1, 0}, Vec2{0, 1}, Vec2{0, -1}}) {
        const Vec2 out = game::structurePoint(s, {side.x * (s.half.x + 5.0f), side.y * (s.half.y + 5.0f)});
        const std::vector<Vec2> way = game::findOpenWay(arena.data.collision, from, out, limits);
        if (!way.empty() && length(way.back() - out) < 4.0f) return true;
    }
    return false;
}

}  // namespace

TEST("Koloss: jedes Bauteil ist vom Kampfplatz aus zu Fuss erreichbar") {
    for (const game::DistrictDef& def : shippedDistricts().districts) {
        const Arena arena(def.map);
        for (const game::BossRouteNode& node : def.colossus.route.nodes)
            for (size_t part = 0; part < def.colossus.parts.size(); ++part) {
                const float rest = walkRest(arena, node.field, node.parts[part]);
                if (rest > 3.0f) std::cout << "        " << game::mapInfo(def.map).key << " " << node.id << " " << def.colossus.parts[part].id << ": es fehlen " << rest << " m\n";
                CHECK(rest <= 3.0f);
            }
    }
}

namespace {

struct Blocked {
    Vec2 from, to;
    float missing = 0;
};

/** Lets the titan pass along `edge` and looks where a hero cannot walk on behind it. */
std::vector<Blocked> gapsBehindTitan(Arena& arena, size_t edge, int& asked) {
    constexpr float PACE = 1.5f, STRETCH = 10.0f, REACHED = 3.0f, HIGHEST_CLIMB = 7.0f;
    const MapId map = arena.plan.id;
    const game::BossRouteGraph& graph = arena.def().colossus.route;
    arena.world.enterPhase(map, DistrictPhase::Encounter);
    const std::vector<Vec2> line = graph.line(int(edge));
    const float whole = game::polylineLength(line), aside = 0.6f * arena.def().colossus.girth;
    for (float along = 0; along < whole; along += PACE) arena.world.trample(map, game::alongPolyline(line, along), arena.sim->floorAt(game::alongPolyline(line, along)));
    arena.world.encounter(map).route.visited = {graph.edges[edge].from, graph.edges[edge].to};
    arena.sectors.refresh(arena.data.collision, arena.data.scene, arena.world, map, arena.plan.spawnY);
    game::OpenWayLimits limits;
    limits.margin = 7.0f;
    std::vector<Blocked> gaps;
    std::array<float, 3> floors;
    floors.fill(arena.sim->floorAt(line.front()));
    for (float along = 0; along + STRETCH < whole; along += STRETCH) {
        const Vec2 here = game::alongPolyline(line, along), next = game::alongPolyline(line, along + STRETCH), way = normalize(next - here), side{way.y, -way.x};
        for (size_t lane = 0; lane < floors.size(); ++lane) {
            const float off = (float(lane) - 1.0f) * aside;
            const Vec2 from = here + side * off, to = next + side * off;
            if (!arena.data.collision.groundHeight(from.x, from.y, floors[lane], HIGHEST_CLIMB, floors[lane])) floors[lane] = arena.sim->floorAt(from);
            const std::vector<Vec2> found = game::findOpenWay(arena.data.collision, {from.x, floors[lane], from.y}, to, limits);
            const float missing = length((found.empty() ? from : found.back()) - to);
            ++asked;
            if (missing > REACHED) gaps.push_back({from, to, missing});
        }
    }
    return gaps;
}

}  // namespace

namespace {

void swathIsWalkable(MapId map) {
    constexpr float MOST_BLOCKED = 0.02f;
    Arena arena(map);
    int asked = 0, blocked = 0;
    const std::vector<game::BossRouteEdge>& edges = arena.def().colossus.route.edges;
    for (size_t edge = 0; edge < edges.size(); ++edge) {
        if (edges[edge].via == game::Locomotion::Portal) continue;
        for (const Blocked& gap : gapsBehindTitan(arena, edge, asked)) {
            ++blocked;
            std::cout << "        " << game::mapInfo(map).key << " Weg " << edge << ": " << gap.from.x << "," << gap.from.y << " -> " << gap.to.x << "," << gap.to.y << " fehlen " << gap.missing << "\n";
        }
    }
    std::cout << "        " << game::mapInfo(map).key << ": " << blocked << " von " << asked << " Stuecken versperrt\n";
    CHECK(float(blocked) <= MOST_BLOCKED * float(asked));
}

}  // namespace

TEST("Schneise: hinter dem Titanen laeuft man frei, Innenstadt") { swathIsWalkable(MapId::Innenstadt); }
TEST("Schneise: hinter dem Titanen laeuft man frei, Industriebezirk") { swathIsWalkable(MapId::Industriebezirk); }
TEST("Schneise: hinter dem Titanen laeuft man frei, Hafenviertel") { swathIsWalkable(MapId::Hafenviertel); }
TEST("Schneise: hinter dem Titanen laeuft man frei, Die Tiefe") { swathIsWalkable(MapId::DieTiefe); }
TEST("Schneise: hinter dem Titanen laeuft man frei, Wissenschaftsbezirk") { swathIsWalkable(MapId::Wissenschaftsbezirk); }
TEST("Schneise: hinter dem Titanen laeuft man frei, Aussenbezirk") { swathIsWalkable(MapId::Aussenbezirk); }
TEST("Schneise: hinter dem Titanen laeuft man frei, Atoxic") { swathIsWalkable(MapId::Atoxic); }

TEST("Schneise: der Schutt liegt erst hinter dem Titanen, hebt den Helden an und geht mit dem Wiederaufbau") {
    Arena arena(MapId::Innenstadt);
    arena.world.enterPhase(MapId::Innenstadt, DistrictPhase::Encounter);
    arena.sectors.refresh(arena.data.collision, arena.data.scene, arena.world, MapId::Innenstadt, arena.plan.spawnY);
    const auto lying = [&] {
        size_t count = 0;
        for (size_t i = 0; i < arena.sectors.swath().size(); ++i) count += arena.sectors.lies(i) ? 1 : 0;
        return count;
    };
    CHECK(!arena.sectors.swath().empty());
    CHECK_EQ(lying(), size_t(0));
    const game::SwathPiece piece = arena.sectors.swath().front();
    const game::BossRouteEdge& edge = arena.def().colossus.route.edges[size_t(piece.edge)];
    const mm::MeshVertex top = *std::max_element(piece.mesh.vertices.begin(), piece.mesh.vertices.end(), [](const auto& a, const auto& b) { return a.py < b.py; });
    const Vec3 buried = piece.middle + Vec3{top.px, top.py - 1.0f, top.pz};
    arena.sim->player().anim.pos = buried;
    arena.world.encounter(MapId::Innenstadt).route.visited = {edge.from, edge.to};
    CHECK(arena.sectors.refresh(arena.data.collision, arena.data.scene, arena.world, MapId::Innenstadt, arena.plan.spawnY));
    CHECK(lying() > 0);
    CHECK(arena.sectors.freshRubble() != nullptr);
    if (arena.sectors.freshRubble()) arena.sim->climbOnto(*arena.sectors.freshRubble());
    CHECK(arena.sim->player().anim.pos.y > buried.y + 0.5f);
    arena.world.enterPhase(MapId::Innenstadt, DistrictPhase::Reconstruction);
    arena.sectors.refresh(arena.data.collision, arena.data.scene, arena.world, MapId::Innenstadt, arena.plan.spawnY);
    CHECK_EQ(lying(), size_t(0));
}

TEST("Zerstoerung: eingestuerzte Haeuser lassen keinen Abgrund zurueck") {
    for (const MapId map : {MapId::Innenstadt, MapId::Hafenviertel, MapId::Atoxic}) CHECK(abyssesUnderRuins(map) <= 1);
}

namespace {

void nobodyTrappedInRuins(MapId map) {
    Arena arena(map);
    const std::vector<game::StructureDef>& structures = arena.def().structures;
    for (size_t i = 0; i < structures.size(); ++i)
        if (structures[i].house()) arena.world.strike(map, int(i), structures[i].integrity);
    arena.step();
    for (const game::StructureDef& s : structures) {
        float floor = 0;
        if (!s.house() || !arena.data.collision.groundHeight(s.at.x, s.at.y, s.base + 1.5f, 1.0f, floor)) continue;
        const bool free = walksOutOf(arena, s, {s.at.x, floor, s.at.y});
        if (!free) std::cout << "        " << game::mapInfo(map).key << "/" << s.id << " bei " << s.at.x << "," << s.at.y << "\n";
        CHECK(free);
    }
}

}  // namespace

TEST("Zerstoerung: niemand sitzt in einer Ruine fest, Innenstadt") { nobodyTrappedInRuins(MapId::Innenstadt); }
TEST("Zerstoerung: niemand sitzt in einer Ruine fest, Industriebezirk") { nobodyTrappedInRuins(MapId::Industriebezirk); }
TEST("Zerstoerung: niemand sitzt in einer Ruine fest, Hafenviertel") { nobodyTrappedInRuins(MapId::Hafenviertel); }
TEST("Zerstoerung: niemand sitzt in einer Ruine fest, Die Tiefe") { nobodyTrappedInRuins(MapId::DieTiefe); }
TEST("Zerstoerung: niemand sitzt in einer Ruine fest, Wissenschaftsbezirk") { nobodyTrappedInRuins(MapId::Wissenschaftsbezirk); }
TEST("Zerstoerung: niemand sitzt in einer Ruine fest, Aussenbezirk") { nobodyTrappedInRuins(MapId::Aussenbezirk); }
TEST("Zerstoerung: niemand sitzt in einer Ruine fest, Atoxic") { nobodyTrappedInRuins(MapId::Atoxic); }

constexpr float FAREWELL_OVER = 15.0f;

TEST("Bezirke: Entwickler wecken den Titanen und springen reihum durch die Phasen") {
    Arena arena(HERE);
    arena.world.enterPhase(HERE, DistrictPhase::Encounter);
    arena.run(2.0f);
    CHECK(arena.sim->colossusFights());
    std::set<DistrictPhase> seen;
    while (seen.insert(arena.status().phase).second) {
        arena.world.skipPhase(HERE);
        arena.run(FAREWELL_OVER);
        const bool fights = arena.status().phase == DistrictPhase::Encounter;
        CHECK_EQ(arena.sim->colossusFights(), fights);
        const auto& actors = arena.sim->actors();
        CHECK_EQ(std::any_of(actors.begin(), actors.end(), [](const game::Actor& a) { return a.alive() && a.colossal != game::NOT_COLOSSAL; }), fights);
    }
    CHECK(seen.size() >= size_t(game::DISTRICT_PHASES) - 1);
}

TEST("Gefaehrten: sie springen aus einem Kanal heraus, dessen Wand sie nicht hinaufgehen koennen") {
    Arena arena(MapId::DieTiefe);
    arena.startEncounter();
    arena.placeColossus(arena.def().colossus.route.goal, 1000.0f);
    const auto hero = [&]() -> game::Actor& { return arena.sim->player(); };
    hero().anim.pos = {-27.0f, -2.6f, -75.0f};
    float highest = hero().anim.pos.y;
    for (int i = 0; i < int(25 / TICK); ++i) {
        arena.step(arena.sim->botIntent(arena.sim->player(), TICK));
        if (!arena.sim->player().anim.airborne) highest = std::max(highest, arena.sim->player().anim.pos.y);
    }
    CHECK(highest > -1.0f);
}

TEST("Gefaehrten: wer abgehaengt wird, schliesst auf der Hoehe des Anfuehrers wieder auf") {
    Arena arena(HERE, 5);
    arena.run(1.0f);
    arena.stand(arena.node(arena.def().colossus.route.goal).field);
    arena.run(2.0f);
    const Vec3 leader = arena.sim->player().anim.pos;
    for (const game::Actor& a : arena.sim->actors()) {
        if (a.slot <= 0) continue;
        CHECK(length(Vec2{a.anim.pos.x - leader.x, a.anim.pos.z - leader.z}) < 45.0f);
        CHECK(std::abs(a.anim.pos.y - leader.y) < 8.0f);
    }
}

TEST("Kampfzonen: wer sie im Bezirk zulaesst, bekommt vor, bei und hinter dem Koloss Ereignisse, hoechstens acht") {
    game::DistrictCatalog lively = shippedDistricts();
    for (game::DistrictDef& def : lively.districts) def.phases[size_t(DistrictPhase::Encounter)].events = 6;
    for (const MapId map : {MapId::Innenstadt, MapId::Hafenviertel}) {
        Arena arena(map, 1, lively);
        arena.startEncounter();
        std::set<game::EncounterZone> seen;
        size_t most = 0;
        for (int second = 0; second < 330 && arena.sim->colossusFights(); ++second) {
            arena.world.encounter(map).pressure = 0.1f;
            arena.stand(arena.sim->colossalField() + Vec2{60, 0});
            arena.run(1.0f);
            for (const game::WorldEvent& e : arena.sim->worldEvents()) {
                const bool fresh = seen.insert(e.zone).second;
                if (fresh) std::cout << "        " << game::mapInfo(map).key << " nach " << second << " s: " << game::eventCatalog().events[size_t(e.def)].name << "\n";
            }
            most = std::max(most, arena.sim->worldEvents().size());
        }
        CHECK(seen.count(game::EncounterZone::Front) == 1);
        CHECK(seen.count(game::EncounterZone::Active) == 1);
        CHECK(seen.count(game::EncounterZone::Rear) == 1);
        CHECK(most >= 3);
        CHECK(most <= size_t(game::MOST_DISTRICT_EVENTS));
    }
}

TEST("Kampfzonen: erhebt sich der Koloss, scheitern alle anderen Ereignisse und es kommen keine neuen") {
    for (const MapId map : {MapId::Innenstadt, MapId::Hafenviertel}) {
        Arena arena(map);
        arena.world.enterPhase(map, DistrictPhase::Escalation);
        arena.run(40.0f);
        CHECK(!arena.sim->worldEvents().empty());
        const game::WorldEvent joined = arena.sim->worldEvents().front();
        arena.stand(arena.sim->eventFocus(joined));
        arena.run(1.0f);
        CHECK(arena.sim->worldEvents().front().engaged);
        arena.startEncounter();
        CHECK(arena.sim->worldEvents().empty());
        CHECK(arena.noticed(game::RewardNotice::EventFailed));
        const std::string& lost = game::eventCatalog().events[size_t(joined.def)].id;
        CHECK(arena.world.status(map).tally.at(lost).times[size_t(game::EventOutcome::Timeout)] == 1);
        for (int second = 0; second < 90 && arena.sim->colossusFights(); ++second) {
            arena.stand(arena.sim->colossalField() + Vec2{60, 0});
            arena.run(1.0f);
            CHECK(arena.sim->worldEvents().empty());
        }
    }
}

TEST("Kampfzonen: weit weg vom Koloss geht das Stadtleben mit seinen Ereignissen weiter") {
    for (const MapId map : {MapId::Innenstadt, MapId::Hafenviertel}) {
        Arena arena(map);
        arena.startEncounter();
        const auto distance = [&](Vec2 at) {
            float nearest = 1e9f;
            for (const Vec2 place : arena.sim->troubledPlaces()) nearest = std::min(nearest, length(place - at));
            return nearest;
        };
        Vec2 remote = arena.sim->colossalField();
        for (const game::EventDef& def : game::eventCatalog().events)
            if (def.map == game::mapInfo(map).key && (def.phases & game::phaseBit(DistrictPhase::Normal)) != 0)
                for (const game::EventSite& site : def.sites)
                    if (distance(site.at) > distance(remote)) remote = site.at;
        CHECK(distance(remote) > 500.0f);
        size_t most = 0;
        for (int second = 0; second < 60; ++second) {
            arena.stand(remote + Vec2{40, 0});
            arena.run(1.0f);
            most = std::max(most, arena.sim->worldEvents().size());
        }
        CHECK(arena.world.status(map).phase == DistrictPhase::Encounter);
        CHECK(most > 0);
        for (const game::WorldEvent& e : arena.sim->worldEvents()) CHECK(distance(arena.sim->eventFocus(e)) > 250.0f);
    }
}

TEST("Wiederaufbau: Baustellen entstehen nur dort, wo wirklich etwas zerstoert wurde") {
    Arena arena;
    std::vector<int> houses;
    for (size_t i = 0; i < arena.def().structures.size(); ++i)
        if (arena.def().structures[i].house() && houses.size() < 3) houses.push_back(int(i));
    for (const int h : houses) arena.world.strike(HERE, h, 1000.0f);
    arena.world.enterPhase(HERE, DistrictPhase::Aftermath);
    int offered = 0;
    for (int round = 0; round < 6; ++round) {
        arena.run(30.0f);
        for (const game::WorldEvent& e : arena.sim->worldEvents()) {
            if (e.structure < 0) continue;
            ++offered;
            CHECK(std::find(houses.begin(), houses.end(), e.structure) != houses.end());
        }
    }
    CHECK(offered > 0);
}

TEST("Kampfzonen: laufende Ereignisse ueberstehen einen Neustart") {
    Arena before, after;
    before.world.enterPhase(HERE, DistrictPhase::Escalation);
    before.run(20.0f);
    CHECK(!before.sim->worldEvents().empty());
    after.world.enterPhase(HERE, DistrictPhase::Escalation);
    JsonVal stored;
    CHECK(parseJson(before.sim->writeEvents(), stored));
    CHECK(after.sim->readEvents(stored));
    CHECK_EQ(after.sim->worldEvents().size(), before.sim->worldEvents().size());
    for (size_t i = 0; i < after.sim->worldEvents().size() && i < before.sim->worldEvents().size(); ++i) {
        CHECK_EQ(after.sim->worldEvents()[i].def, before.sim->worldEvents()[i].def);
        CHECK_EQ(after.sim->worldEvents()[i].stage, before.sim->worldEvents()[i].stage);
        CHECK_EQ(after.sim->worldEvents()[i].site, before.sim->worldEvents()[i].site);
    }
}

namespace {

struct LostLeader {
    static constexpr float GAINED = 5.0f, NEAR = 45.0f, SWEPT_AWAY = 30.0f, PATIENCE = 20.0f;
    float closest = 1e9f, since = 0;
    int rescued = 0;

    void watch(Arena& arena, float now) {
        const Vec3 at = arena.sim->player().anim.pos;
        const Vec2 field = arena.sim->colossalField();
        const float distance = length(field - Vec2{at.x, at.z});
        if (distance < closest - GAINED || distance < NEAR) closest = distance, since = now;
        else if (distance > closest + SWEPT_AWAY) closest = distance;
        const bool warned = arena.status().encounter.deserted > PATIENCE;  // a player sees the countdown and turns back
        if (now - since < PATIENCE && !warned) return;
        arena.stand(field);
        *this = {1e9f, now, rescued + 1};
    }
};

void partyFellsColossus(MapId map) {
    Arena arena(map, 5);
    arena.startEncounter();
    float fought = 0;
    LostLeader leader;
    float onTrial = 0;
    std::string course;
    while (arena.sim->colossusFights() && fought < 30 * 60) {
        const bool trial = arena.sim->titanTrial() != nullptr;
        const size_t stops = arena.status().encounter.route.visited.size();
        arena.step(arena.sim->botIntent(arena.sim->player(), TICK));
        fought += TICK;
        leader.watch(arena, fought);
        onTrial += trial ? TICK : 0.0f;
        const bool moved = arena.status().encounter.route.visited.size() > stops, judged = trial && !arena.sim->colossusOnTrial();
        if (!moved && !judged) continue;
        course += (judged ? " Ereignis@" : " Halt@") + std::to_string(int(fought)) + ":" + std::to_string(int(100 * arena.status().encounter.health));
    }
    std::cout << "        " << game::mapInfo(map).key << ": " << int(fought) << " s (" << int(onTrial) << " s Ereignisse," << course << ") ueber " << routeOf(arena.def(), arena.status()) << "| Leben " << arena.status().encounter.health << ", " << arena.def().colossus.meter << " "
              << arena.status().encounter.pressure << ", " << leader.rescued << " mal verlaufen\n";
    CHECK(leader.rescued <= 4);
    CHECK(game::titanFell(arena.status().outcome));
    CHECK(fought > 240);
}

}  // namespace

TEST("Bezirke: kein Held gelangt durch die Mauern des Senats") {
    Arena arena(MapId::Innenstadt);
    const auto hero = [&]() -> game::Actor& { return arena.sim->player(); };
    float deepest = 0;
    for (int i = 0; i < int(20 / TICK); ++i) {
        game::PlayerInput in;
        in.move = {1, i % 240 < 120 ? 0.3f : -0.3f};
        in.dodge = i % 45 == 0;
        in.jump = i % 100 == 20;
        in.jumpHeld = i % 100 < 60;
        in.skill = i % 30 == 0 ? (i / 30) % game::SKILL_SLOTS : -1;
        hero().energy = hero().maxEnergy;
        hero().steam = hero().maxSteam;
        if (i % 120 == 0) hero().anim.pos = {53.6f, 5.48f, 478};
        arena.step(in);
        const Vec3 at = hero().anim.pos;
        const bool besideTheHall = at.z > 471.5f && at.z < 486.5f && at.y < 12.0f;
        if (besideTheHall) deepest = std::max(deepest, at.x);
    }
    CHECK(deepest > 53.5f);
    CHECK(deepest < 54.6f);
}

TEST("Bezirke: wer unter das Wasser des Kanals geraet, wird ans Ufer gespuelt") {
    Arena arena(MapId::DieTiefe);
    arena.stand({-38, -78});
    arena.run(0.5f);
    const float quay = arena.sim->player().anim.pos.y;
    const auto hero = [&]() -> game::Actor& { return arena.sim->player(); };
    hero().anim.pos = {-25, -2.6f, -84};
    arena.run(0.5f);
    CHECK(hero().anim.pos.y < -2.0f);
    arena.run(2.0f);
    CHECK_NEAR(hero().anim.pos.y, quay, 1.0f);
}

TEST("Wegsuche: in Haeppchen gesucht kommt derselbe Weg heraus wie am Stueck") {
    Arena arena(MapId::Innenstadt);
    arena.step();
    const Vec3 from{54.93f, 6.38f, 486.155f};
    const Vec2 to{59.4f, 472.0f};
    const std::vector<Vec2> whole = game::findOpenWay(arena.data.collision, from, to);
    game::OpenWaySearch search(from, to, {});
    int ticks = 1;
    while (!search.advance(arena.data.collision, 10)) ++ticks;
    CHECK(ticks > 1);
    CHECK(!whole.empty());
    CHECK_EQ(search.way().size(), whole.size());
    CHECK(length(search.way().back().at - whole.back()) < 0.01f);
}

TEST("Bezirke: ein Weg findet sich auch, wenn der Held an einer Wand klebt") {
    Arena arena(MapId::Innenstadt);
    arena.step();
    const std::vector<Vec2> way = game::findOpenWay(arena.data.collision, {54.93f, 6.38f, 486.155f}, {59.4f, 472.0f});
    CHECK(way.size() > 8);
    CHECK(!way.empty() && length(way.back() - Vec2{59.4f, 472.0f}) < 3.0f);
}

TEST("Wegsuche: aus dem Graben hinter den Haeusern der Tiefe hilft nur der Dampfsprung") {
    Arena arena(MapId::DieTiefe);
    arena.step();
    const Vec2 field{-120, -138};
    for (const Vec3 trap : {Vec3{-222.7f, 35.1f, -100.8f}, Vec3{-23.7f, 13.7f, -197}, Vec3{-63.7f, 0.4f, -199.5f}}) {
        game::OpenWayLimits limits;
        game::OpenWaySearch onFoot(trap, field, limits);
        onFoot.advance(arena.data.collision, limits.mostCells);
        CHECK(!onFoot.arrived());
        limits.highestLeap = 4.6f;
        limits.deepestDrop = 30.0f;
        limits.margin = 90.0f;
        game::OpenWaySearch leaping(trap, field, limits);
        leaping.advance(arena.data.collision, limits.mostCells);
        CHECK(leaping.arrived());
        const std::vector<game::WayPoint> way = leaping.way();
        CHECK(std::any_of(way.begin(), way.end(), [](const game::WayPoint& p) { return p.leap; }));
    }
}

TEST("Bezirke: Risse und Pfade weisen den Verfolgern den Weg") {
    Arena arena(MapId::Wissenschaftsbezirk, 5);
    arena.startEncounter();
    const float FAR = 150.0f, IN_SIGHT = 90.0f;
    bool throughRift = false;
    for (float t = 0; arena.sim->colossusFights() && !throughRift && t < 400; t += TICK) {
        const Vec3 before = arena.sim->player().anim.pos;
        arena.step(arena.sim->botIntent(arena.sim->player(), TICK));
        const Vec3 after = arena.sim->player().anim.pos;
        for (const auto& [here, there] : arena.sim->colossalRifts())
            throughRift |= length(here - there) > FAR && length(Vec2{before.x, before.z} - here) < IN_SIGHT && length(Vec2{after.x, after.z} - there) < IN_SIGHT && length(after - before) > FAR;
    }
    CHECK(throughRift);
}

TEST("Koloss: eine volle Gruppe besiegt ihn in der Innenstadt") { partyFellsColossus(MapId::Innenstadt); }
TEST("Koloss: eine volle Gruppe besiegt ihn im Industriebezirk") { partyFellsColossus(MapId::Industriebezirk); }
TEST("Koloss: eine volle Gruppe besiegt ihn im Hafenviertel") { partyFellsColossus(MapId::Hafenviertel); }
TEST("Koloss: eine volle Gruppe besiegt ihn in der Tiefe") { partyFellsColossus(MapId::DieTiefe); }
TEST("Koloss: eine volle Gruppe besiegt ihn im Wissenschaftsbezirk") { partyFellsColossus(MapId::Wissenschaftsbezirk); }
TEST("Koloss: eine volle Gruppe besiegt ihn im Aussenbezirk") { partyFellsColossus(MapId::Aussenbezirk); }
TEST("Koloss: eine volle Gruppe besiegt ihn in Atoxic") { partyFellsColossus(MapId::Atoxic); }

namespace {

struct Descent {
    float height = 0, seconds = 0, fastest = 0, touchdown = 0;
};

Descent fallToGround(Arena& arena, const game::PlayerInput& input = {}) {
    Descent d;
    const auto hero = [&]() -> const game::CharacterState& { return arena.sim->player().anim; };
    d.height = hero().pos.y - arena.sim->floorAt({hero().pos.x, hero().pos.z});
    while (hero().airborne && d.seconds < 40.0f) {
        d.touchdown = -hero().vertVel;
        d.fastest = std::max(d.fastest, d.touchdown);
        arena.step(input);
        d.seconds += TICK;
    }
    return d;
}

void everyDropLandsSoftly(MapId map) {
    Arena arena(map);
    CHECK(arena.def().airDrops.size() >= 5);
    for (const game::AirDrop& drop : arena.def().airDrops) {
        arena.sim->airDrop(arena.sim->player(), drop);
        const Descent d = fallToGround(arena);
        const Vec3 at = arena.sim->player().anim.pos;
        const float off = length(Vec2{at.x, at.z} - drop.at), step = std::abs(at.y - arena.sim->floorAt(drop.at));
        std::cout << "        " << game::mapInfo(map).key << "/" << drop.id << ": aus " << d.height << " m in " << d.seconds << " s, Aufsetzen mit " << d.touchdown << " m/s, " << off << " m daneben\n";
        CHECK(!arena.sim->player().anim.airborne);
        CHECK(!arena.sim->player().anim.diving);
        CHECK(off < 6.0f);
        CHECK(step < 1.5f);
        CHECK(d.touchdown < 8.0f);
        CHECK(d.seconds < 14.0f);
    }
}

}  // namespace

TEST("Luftabwurf: jeder Punkt fuehrt sanft auf festen Boden, Innenstadt") { everyDropLandsSoftly(MapId::Innenstadt); }
TEST("Luftabwurf: jeder Punkt fuehrt sanft auf festen Boden, Industriebezirk") { everyDropLandsSoftly(MapId::Industriebezirk); }
TEST("Luftabwurf: jeder Punkt fuehrt sanft auf festen Boden, Hafenviertel") { everyDropLandsSoftly(MapId::Hafenviertel); }
TEST("Luftabwurf: jeder Punkt fuehrt sanft auf festen Boden, Die Tiefe") { everyDropLandsSoftly(MapId::DieTiefe); }
TEST("Luftabwurf: jeder Punkt fuehrt sanft auf festen Boden, Wissenschaftsbezirk") { everyDropLandsSoftly(MapId::Wissenschaftsbezirk); }
TEST("Luftabwurf: jeder Punkt fuehrt sanft auf festen Boden, Aussenbezirk") { everyDropLandsSoftly(MapId::Aussenbezirk); }
TEST("Luftabwurf: jeder Punkt fuehrt sanft auf festen Boden, Atoxic") { everyDropLandsSoftly(MapId::Atoxic); }

TEST("Luftabwurf: ein gefallener Held kommt mit vollem Leben an einem festen Punkt vom Himmel") {
    Arena arena;
    arena.sturdy = false;
    const auto hero = [&]() -> game::Actor& { return arena.sim->player(); };  // spawning enemies moves the actors
    const game::AirDrop* drop = arena.sim->airDropFor({hero().anim.pos.x, hero().anim.pos.z});
    CHECK(drop != nullptr);
    hero().hp = 0, hero().deadTime = 0;
    arena.run(game::RESPAWN_SECONDS - 0.5f);
    CHECK(!hero().alive());
    arena.run(1.0f);
    CHECK(hero().alive());
    CHECK(hero().anim.diving);
    CHECK_NEAR(hero().hp, hero().maxHp, 0.5f);
    CHECK(length(Vec2{hero().anim.pos.x, hero().anim.pos.z} - drop->at) < 6.0f);
    CHECK(hero().anim.pos.y > arena.sim->floorAt(drop->at) + 100.0f);
}

TEST("Luftabwurf: im Titanenkampf liegt der Punkt ausserhalb seiner Reichweite") {
    Arena arena;
    arena.startEncounter();
    for (const game::BossRouteNode& node : arena.def().colossus.route.nodes) {
        const game::AirDrop* drop = arena.sim->airDropFor(node.field);
        CHECK(drop != nullptr);
        CHECK(length(drop->at - arena.sim->colossus().at) >= game::AIR_DROP_CLEARANCE);
    }
}

TEST("Luftabwurf: der Schub faengt den Sturz in unter einer Sekunde ab und traegt wieder nach oben") {
    Arena arena;
    const auto hero = [&]() -> game::Actor& { return arena.sim->player(); };  // spawning enemies moves the actors
    arena.sim->airDrop(hero(), arena.def().airDrops.front());
    arena.run(2.5f);
    CHECK(hero().anim.diving);
    CHECK(hero().anim.vertVel < -25.0f);
    game::PlayerInput thrust;
    thrust.jumpHeld = true;
    float seconds = 0;
    for (; seconds < 3.0f && hero().anim.vertVel < 0; seconds += TICK) arena.step(thrust);
    CHECK(seconds < 1.0f);
    CHECK(!hero().anim.diving);
    CHECK(hero().steamBoosting);
    for (int i = 0; i < 30; ++i) arena.step(thrust);
    CHECK(hero().anim.vertVel > 8.0f);
}

TEST("Luftabwurf: im freien Fall laesst sich der Landeplatz steuern") {
    Arena arena;
    const auto hero = [&]() -> game::Actor& { return arena.sim->player(); };  // spawning enemies moves the actors
    arena.sim->airDrop(hero(), arena.def().airDrops.front());
    const Vec3 from = hero().anim.pos;
    game::PlayerInput steer;
    steer.move = {1, 0};
    for (int i = 0; i < int(2.5f / TICK); ++i) arena.step(steer);
    CHECK(hero().anim.diving);
    CHECK(hero().anim.pos.x - from.x > 20.0f);
}

TEST("Luftabwurf: Sturzflug liegt baeuchlings und richtet sich beim Zuenden ohne Sprung auf") {
    mm::Heightfield hf;
    game::Ground ground{&hf};
    const game::HumanoidRig& rig = game::humanoidRig();
    game::CharacterState s;
    s.pos = {0, 200, 0};
    s.airborne = s.diving = true;
    s.vertVel = -30.0f;
    auto upright = [&] {
        mm::Pose pose;
        Mat4 root;
        game::HumanoidAnimator().evaluate(s, ground, pose, root);
        std::vector<Mat4> world;
        computeWorld(rig.skel, pose, root, world);
        const auto at = [&](int bone) { return Vec3{world[size_t(bone)].m[12], world[size_t(bone)].m[13], world[size_t(bone)].m[14]}; };
        return normalize(at(rig.head) - at(rig.pelvis)).y;
    };
    for (int i = 0; i < 90; ++i) game::stepAnimation(s, 1.0f / 60.0f, &ground);
    CHECK(upright() < 0.6f);
    s.diving = false;
    s.boosting = true;
    float before = upright(), jolt = 0;
    for (int i = 0; i < 90; ++i) {
        s.vertVel = std::min(-2.0f, s.vertVel + 1.05f);
        game::stepAnimation(s, 1.0f / 60.0f, &ground);
        const float now = upright();
        jolt = std::max(jolt, std::abs(now - before));
        before = now;
    }
    CHECK(before > 0.85f);
    CHECK(jolt < 0.12f);
}

TEST("Titanenfigur: Teile haengen aneinander, der Hieb holt aus und schlaegt durch") {
    std::vector<game::FigurePiece> figure(2);
    figure[0].id = "rumpf", figure[0].at = {0, 10, 0};
    figure[1].id = "arm", figure[1].parent = 0, figure[1].at = {5, 20, 0}, figure[1].axis = {1, 0, 0}, figure[1].motion = game::FigureMotion::Strike, figure[1].amount = -1.0f;
    game::FigurePose pose;
    const auto still = game::poseFigure(figure, Mat4::translate({100, 0, 0}), pose);
    CHECK(length(still[1].transformPoint({0, 0, 0}) - Vec3{105, 30, 0}) < 1e-3f);
    pose.windup = 0.8f;
    const Vec3 raised = game::poseFigure(figure, Mat4::translate({100, 0, 0}), pose)[1].transformPoint({0, -10, 0});
    CHECK(raised.z > 4.0f);
    CHECK(game::strikeSwing(1.0f) < 0 && game::strikeSwing(0.8f) > 0.99f && game::strikeSwing(-1.0f) == 0);
}

TEST("Titanenfigur: jeder Koloss hat seine Figur und eine eigene Fortbewegung") {
    std::set<std::string> gaits;
    for (const game::DistrictDef& def : shippedDistricts().districts) {
        const game::ColossalDef& c = def.colossus;
        CHECK(c.figure.size() >= 5);
        bool strikes = false, moves = false;
        for (const game::FigurePiece& piece : c.figure) {
            const bool there = std::filesystem::exists(game::resolveAssetDir("models") + "/" + piece.model + ".glb");
            if (!there) std::cout << "        " << piece.model << " fehlt\n";
            CHECK(there);
            strikes |= piece.motion == game::FigureMotion::Strike;
            moves |= piece.motion != game::FigureMotion::Still;
        }
        CHECK(strikes);
        CHECK(moves);
        CHECK(c.wake >= 0);
        CHECK(c.bombardGap > 0);
        const bool portals = std::any_of(c.route.edges.begin(), c.route.edges.end(), [](const auto& e) { return e.via == game::Locomotion::Portal; });
        gaits.insert((c.legs.glides ? "schwebt " : "geht ") + std::to_string(c.legs.stance.size()) + (portals ? " Portale" : "") + " " + std::to_string(c.legs.speed));
        if (c.legs.glides) continue;
        for (size_t i = 0; i < c.legs.stance.size(); ++i) {
            game::TitanLegStance stance;
            stance.hip = {c.legs.mounts[i].x, c.legs.hip, c.legs.mounts[i].y};
            stance.ground = {c.legs.stance[i].x, 0, c.legs.stance[i].y};
            stance.thigh = c.legs.thigh, stance.shin = c.legs.shin, stance.ankle = c.legs.ankle;
            const game::TitanLeg leg = game::bendTitanLeg(stance);
            CHECK_NEAR(length(leg.knee - leg.hip), c.legs.thigh, 0.5f);
            CHECK_NEAR(length(leg.ankle - leg.knee), c.legs.shin, 0.5f);
            CHECK_NEAR(leg.ankle.y, c.legs.ankle, 0.5f);
        }
    }
    CHECK_EQ(gaits.size(), size_t(game::MAP_COUNT));
}

namespace {
struct StreetLife {
    int seen = 0, standing = 0, samples = 0;
    std::array<int, size_t(game::NpcActivity::Count)> idlers{};
    float standingShare() const { return float(standing) / float(std::max(seen, 1)); }
    float around() const { return float(seen) / float(std::max(samples, 1)); }
};

StreetLife watchStreet(game::MapId id, float hour, game::DistrictPhase phase) {
    constexpr float STEP = 0.1f;
    constexpr int SETTLING_TICKS = 900, TICKS = 2400, SAMPLE_EVERY = 50;
    const mmtest::LoadedMap& map = mmtest::loadedMap(id);
    const game::DistrictDef* def = shippedDistricts().of(id);
    CHECK(def != nullptr);
    Heightfield hf;
    game::WorldSim world(hf, 1, [](float, float, float, std::vector<Collider>&) {});
    world.enemyGroupsTarget = 0;
    world.spawnPlayer("P", def->heart);
    game::NpcWorld nw;
    nw.blocked = [&](float x, float z) {
        float y = 0;
        return !map.data.collision.groundHeight(x, z, game::NO_HEIGHT, 0.0f, y);
    };
    game::NpcSim npcs(map.data.cityNav, 1337u, std::move(nw));
    const float residents = def->phase(phase).townsfolk, folk = game::mapInfo(id).townsfolk;
    game::NpcSim::TownMood mood;
    mood.centre = def->heart;
    mood.gathering = def->phase(phase).gathering;
    mood.residents = std::min(1.0f, residents);
    npcs.setMood(mood);
    npcs.bubbleTarget = int(std::lround(float(game::NPC_BUBBLE_TARGET) * folk * residents));
    npcs.bubbleNearTarget = int(std::lround(float(game::NPC_BUBBLE_NEAR_TARGET) * folk * residents));
    npcs.populate(int(std::lround(float(game::NPC_DEFAULT_COUNT) * folk)), hour, game::districtRoleMix(id));
    static JobSystem jobs(3);
    StreetLife life;
    for (int tick = 1; tick <= TICKS; ++tick) {
        world.update(STEP, {});
        npcs.update(STEP, hour, &world, &jobs);
        if (tick < SETTLING_TICKS || tick % SAMPLE_EVERY != 0) continue;
        ++life.samples;
        const Vec3 hero = world.actors().front().anim.pos;
        for (const game::Npc& n : npcs.npcs()) {
            if (n.hidden || n.indoors || length(n.pos - Vec2{hero.x, hero.z}) > game::NPC_BUBBLE_RADIUS) continue;
            ++life.seen;
            if (length(n.vel) > 0.2f) continue;
            ++life.standing;
            ++life.idlers[size_t(n.activity)];
        }
    }
    return life;
}
}

TEST("Strassenleben: die meisten Buerger sind unterwegs statt herumzustehen") {
    for (int m = 0; m < int(game::MAP_COUNT); ++m)
        for (const float hour : {9.5f, 19.0f}) {
            const StreetLife life = watchStreet(MapId(m), hour, DistrictPhase::Normal);
            std::printf("        %s, %.1f Uhr: %.0f um den Helden, %.0f %% stehen;", game::mapInfo(MapId(m)).key, hour, life.around(), 100 * life.standingShare());
            for (size_t a = 0; a < life.idlers.size(); ++a)
                if (life.idlers[a] >= life.samples) std::printf(" %s %d", game::npcActivityName(game::NpcActivity(a)), life.idlers[a] / life.samples);
            std::printf("\n");
            CHECK(life.around() >= 15);
            CHECK(life.around() <= 110);
            CHECK(life.standingShare() < 0.2f);
        }
}

TEST("Strassenleben: ein zerstoerter Bezirk ist fast menschenleer") {
    for (int m = 0; m < int(game::MAP_COUNT); ++m)
        for (const DistrictPhase phase : {DistrictPhase::Encounter, DistrictPhase::Aftermath}) {
            const StreetLife life = watchStreet(MapId(m), 11.0f, phase);
            std::printf("        %s, Phase %d: %.0f um den Helden, %.0f %% stehen\n", game::mapInfo(MapId(m)).key, int(phase), life.around(), 100 * life.standingShare());
            CHECK(life.around() <= 25);
        }
}
