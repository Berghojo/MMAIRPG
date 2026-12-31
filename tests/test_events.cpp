#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>

#include "game/content/event_props.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/authored_map.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/event_defs.hpp"
#include "game/sim/world_sim.hpp"
#include "game/sim/objective_guide.hpp"
#include "tests/shared_map.hpp"
#include "tests/test.hpp"

using namespace mm;

namespace {

constexpr float TICK = 1.0f / 60.0f;

const game::EnemyCatalog& foes() {
    static const game::EnemyCatalog catalog = [] {
        std::vector<std::string> problems;
        return game::loadEnemyCatalog(game::resolveAssetDir("enemies"), problems);
    }();
    return catalog;
}

const game::EventCatalog& shippedEvents() {
    static const game::EventCatalog catalog = [] {
        std::vector<std::string> problems;
        game::EventCatalog loaded = game::loadEventCatalog(game::resolveAssetDir("events"), foes(), problems);
        for (const std::string& p : problems) std::cout << "        " << p << "\n";
        CHECK(problems.empty());
        return loaded;
    }();
    return catalog;
}

struct Town {
    game::MapPlan plan;
    game::AuthoredMapData data;
    std::unique_ptr<game::WorldSim> sim;
    std::vector<game::RewardNotice> notices;
    std::unique_ptr<game::DistrictWorld> world;

    explicit Town(game::MapId id, const game::EventCatalog& events = shippedEvents()) {
        CHECK(mmtest::copyMap(id, plan, data));
        sim = std::make_unique<game::WorldSim>(plan.hf, 7, [](float, float, float, std::vector<Collider>&) {});
        sim->setMap(&plan);
        sim->setAuthoredCollision(&data.collision);
        sim->setEnemies(&foes());
        sim->setEvents(&events);
        sim->spawnPlayer("Held", sim->findSpawn(plan.spawn.x, plan.spawn.y), game::ClassId::Klinge);
    }
    void holdColossus(const game::EventDef& def, const std::string& place) {
        if (def.zone == game::EncounterZone::Count) return;
        const game::BossRouteGraph& graph = world->def(plan.id)->colossus.route;
        const int node = graph.node(place);
        game::RouteProgress& route = world->encounter(plan.id).route;
        route = {};
        route.visited = {graph.start};
        route.halt = 1e5f;
        if (def.zone == game::EncounterZone::Active && node >= 0) route.visited = {node};
        if (def.zone != game::EncounterZone::Front) return;
        for (const game::BossRouteEdge& e : graph.edges)
            if (e.to == node && length(graph.nodes[size_t(e.from)].at - graph.nodes[size_t(node)].at) > game::FRONT_ZONE_CLEARANCE) route.visited = {e.from};
    }
    void prepareFor(const game::EventDef& def) {
        for (const float ruined : {0.0f, 1.0f, 0.75f, 0.4f}) {
            if (!def.ruins.empty() && ruined <= 0) continue;
            enterPhaseOf(def, ruined);
            if (world->allows(plan.id, def.needs)) break;
        }
        CHECK(world->allows(plan.id, def.needs));
        sim->setDistricts(world.get());
    }
    void enterPhaseOf(const game::EventDef& def, float ruined) {
        world = std::make_unique<game::DistrictWorld>(game::districtCatalog(), 3);
        const auto& structures = world->def(plan.id)->structures;
        for (size_t i = 0; i < structures.size(); ++i) world->strike(plan.id, int(i), ruined * structures[i].integrity);
        for (int p = int(game::DistrictPhase::Count) - 1; p >= 0; --p)
            if (def.phases & game::phaseBit(game::DistrictPhase(p)) && (p != int(game::DistrictPhase::Encounter) || world->status(plan.id).phase == game::DistrictPhase::Normal)) world->enterPhase(plan.id, game::DistrictPhase(p));
        game::Consequence required;
        for (const game::DistrictNeed& need : def.needs)
            if (!need.flag.empty()) required.flags.push_back({need.flag, std::max(need.min, 0)});
        world->apply(plan.id, required);
    }
    void step() {
        sim->player().hp = sim->player().maxHp;
        sim->update(TICK, {});
        for (const auto& n : sim->notices()) notices.push_back(n);
    }
    void run(float seconds) {
        for (int i = 0; i < int(seconds / TICK); ++i) step();
    }
    void stand(Vec2 at) {
        game::Actor& p = sim->player();
        const Vec2 spot = sim->findSpawn(at.x, at.y);
        p.anim.pos = {spot.x, sim->floorAt(spot), spot.y};
    }
    const game::WorldEvent* find(int id) const {
        for (const game::WorldEvent& e : sim->worldEvents())
            if (e.id == id) return &e;
        return nullptr;
    }
    bool noticed(game::RewardNotice::Kind kind) const {
        return std::any_of(notices.begin(), notices.end(), [&](const auto& n) { return n.kind == kind; });
    }
    std::vector<int> raiders(int event) const {
        std::vector<int> ids;
        for (const game::Actor& a : sim->actors())
            if (a.enemy.event == event && a.alive()) ids.push_back(a.id);
        return ids;
    }
    int arrivedRaiders(int event) const {
        int arrived = 0;
        for (const int id : raiders(event)) {
            const game::Actor* a = sim->find(id);
            const bool there = length(Vec2{a->anim.pos.x, a->anim.pos.z} - a->enemy.objective) < 6.0f;
            arrived += there || a->enemy.mode == game::EnemyMode::Fight || a->enemy.waypoint > 0 ? 1 : 0;
        }
        return arrived;
    }
    void slayRaiders(int event) {
        for (const int id : raiders(event)) {
            game::Actor* a = sim->find(id);
            a->hp = 0.01f, a->enemy.barrier = 0;
            a->threat.add(sim->player().id, 500.0f);
            a->fx.bleedTime = 1.0f, a->fx.bleed = 5.0f, a->fx.bleedTick = 0.0f, a->fx.bleedBy = sim->player().id;
        }
    }
};

}  // namespace

TEST("Ereignisse: Definitionen laden fehlerfrei") {
    const game::EventCatalog& c = shippedEvents();
    CHECK(c.index("marktueberfall") >= 0);
    CHECK(c.index("rohrbruch") >= 0);
    CHECK(c.index("versorgungswagen") >= 0);
}

TEST("Ereignisse: fehlerhafte Dateien werden ganz abgelehnt") {
    game::EventCatalog catalog;
    std::vector<std::string> problems;
    CHECK(!game::addEventDefinitions(R"({"events":[{"id":"x","name":"X","map":"innenstadt","announce":"!",
        "sites":[{"at":[0,0],"entries":[[1,1]]}],
        "stages":[{"id":"a","text":"t","goal":"defend","waves":[{"enemies":[{"enemy":"niemand"}]}]}]}]})",
                                     foes(), catalog, problems));
    CHECK(!problems.empty());
    CHECK(catalog.events.empty());
}

TEST("Ereignisse: der Direktor startet Ereignisse auch mitten in der Stadt") {
    Town town(game::MapId::Innenstadt);
    town.run(30.0f);
    CHECK(!town.sim->worldEvents().empty());
    CHECK(town.noticed(game::RewardNotice::EventStarted));
}

namespace {

constexpr float SECONDS_TO_ARRIVE = 60.0f;

void checkSites(game::MapId id, bool moving) {
    Town town(id);
    for (size_t d = 0; d < shippedEvents().events.size(); ++d) {
        const game::EventDef& def = shippedEvents().events[d];
        if (def.map != town.plan.info().key || (def.zone != game::EncounterZone::Count) != moving) continue;
        for (size_t s = 0; s < def.sites.size(); ++s) {
            const game::EventSite& site = def.sites[s];
            town.sim->setEvents(&shippedEvents());
            town.prepareFor(def);
            town.holdColossus(def, site.node);
            town.stand(site.at + site.entries[0] * -3.0f);
            const int event = town.sim->startEvent(int(d), int(s));
            town.run(1.0f);
            if (def.stages[0].goal == game::EventGoal::Escort) {
                for (size_t p = 0; p < site.path.size(); ++p) {
                    const Vec2 at = site.at + site.path[p];
                    const Vec2 spot = town.sim->findSpawn(at.x, at.y);
                    CHECK(length(spot - at) < 4.0f);
                }
                continue;
            }
            for (const Vec2& o : site.objectives) {
                const Vec2 at = site.at + o;
                const Vec2 spot = town.sim->findSpawn(at.x, at.y);
                if (length(spot - at) >= 3.0f) std::cout << "        " << def.id << " Ort " << s << ": Ziel " << at.x << "," << at.y << " verstellt\n";
                CHECK(length(spot - at) < 3.0f);
            }
            if (def.stages[0].waves.empty()) continue;
            town.run(def.stages[0].waves.front().delay);
            for (float waited = 0; waited < SECONDS_TO_ARRIVE && town.arrivedRaiders(event) == 0; waited += 1.0f) town.run(1.0f);
            const std::vector<int> ids = town.raiders(event);
            CHECK(!ids.empty());
            const int arrived = town.arrivedRaiders(event);
            if (arrived == 0) {
                std::cout << "        " << def.id << " Ort " << s;
                for (const int actor : ids) {
                    const game::Actor* a = town.sim->find(actor);
                    std::cout << " | " << a->name << " bei " << a->anim.pos.x << "," << a->anim.pos.z << " will nach " << a->enemy.objective.x << "," << a->enemy.objective.y;
                }
                std::cout << "\n";
            }
            CHECK(arrived > 0);
            for (const int actor : ids) town.sim->removeActor(actor);
        }
    }
}

}  // namespace

TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Innenstadt") { checkSites(game::MapId::Innenstadt, false); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Industriebezirk") { checkSites(game::MapId::Industriebezirk, false); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Hafenviertel") { checkSites(game::MapId::Hafenviertel, false); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Die Tiefe") { checkSites(game::MapId::DieTiefe, false); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Wissenschaftsbezirk") { checkSites(game::MapId::Wissenschaftsbezirk, false); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Aussenbezirk") { checkSites(game::MapId::Aussenbezirk, false); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Atoxic") { checkSites(game::MapId::Atoxic, false); }

TEST("Ereignisse: Angreifer erreichen ihre Ziele in jeder Kampfzone, Innenstadt") { checkSites(game::MapId::Innenstadt, true); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele in jeder Kampfzone, Industriebezirk") { checkSites(game::MapId::Industriebezirk, true); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele in jeder Kampfzone, Hafenviertel") { checkSites(game::MapId::Hafenviertel, true); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele in jeder Kampfzone, Die Tiefe") { checkSites(game::MapId::DieTiefe, true); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele in jeder Kampfzone, Wissenschaftsbezirk") { checkSites(game::MapId::Wissenschaftsbezirk, true); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele in jeder Kampfzone, Aussenbezirk") { checkSites(game::MapId::Aussenbezirk, true); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele in jeder Kampfzone, Atoxic") { checkSites(game::MapId::Atoxic, true); }

TEST("Ereignisse: jede Karte hat eigene Ereignisse, einen Koloss als Finale und ihre Heimatfraktion") {
    const std::pair<const char*, const char*> homes[] = {{"innenstadt", "blacksteam"},   {"industriebezirk", "ashcoil"}, {"hafenviertel", "skybrass"},
                                                         {"dietiefe", "rustjack"},       {"wissenschaftsbezirk", "chronophage"},
                                                         {"aussenbezirk", "mirebound"}, {"atoxic", "ashcoil"}};
    for (const auto& [map, home] : homes) {
        int events = 0, native = 0;
        for (const game::EventDef& def : shippedEvents().events) {
            if (def.map != map) continue;
            ++events;
            bool boss = false, local = false;
            for (const game::EventStage& stage : def.stages)
                for (const game::EventWave& wave : stage.waves)
                    for (const game::WaveMember& member : wave.members) {
                        const game::EnemyDef& foe = foes().enemies[size_t(member.enemy)];
                        boss |= foe.rank == game::EnemyRank::Boss;
                        local |= foes().factions[size_t(foe.faction)].id == home;
                    }
            native += local ? 1 : 0;
            CHECK(!boss);
        }
        CHECK(events >= 20);
        CHECK(native >= 6);
        const auto district = std::find_if(game::districtCatalog().districts.begin(), game::districtCatalog().districts.end(), [&, key = map](const game::DistrictDef& d) { return game::mapInfo(d.map).key == std::string(key); });
        CHECK(district != game::districtCatalog().districts.end());
        const int boss = district->colossus.enemy;
        CHECK(boss >= 0 ? foes().enemies[size_t(boss)].rank == game::EnemyRank::Boss : district->colossus.enemy < 0);
    }
}

TEST("Ereignisse: ein abgewehrter Ueberfall gibt Erfahrung und Kronen") {
    Town town(game::MapId::Innenstadt);
    const int def = shippedEvents().index("marktueberfall");
    const int event = town.sim->startEvent(def, 0);
    const Vec2 at = shippedEvents().events[size_t(def)].sites[0].at;
    town.stand(at);
    const int coins = town.sim->progress().coins;
    for (int second = 0; second < 120 && town.find(event); ++second) {
        town.run(1.0f);
        town.slayRaiders(event);
        town.stand(at);
    }
    CHECK(town.find(event) == nullptr);
    CHECK(town.noticed(game::RewardNotice::EventDone));
    CHECK(town.sim->progress().coins > coins);
}

TEST("Ereignisse: nur nahe werden verfolgt, laufende bis man sie verlaesst") {
    game::WorldEvent e;
    CHECK(game::eventTracked(e, game::EVENT_ENGAGE_RANGE - 1));
    CHECK(!game::eventTracked(e, game::EVENT_ENGAGE_RANGE + 1));
    e.engaged = true;
    CHECK(game::eventTracked(e, game::EVENT_ENGAGE_RANGE + 1));
    CHECK(!game::eventTracked(e, game::EVENT_LEAVE_RANGE + 1));
}

TEST("Ereignisse: unbeachtet scheitern sie") {
    Town town(game::MapId::Innenstadt);
    const int def = shippedEvents().index("marktueberfall");
    const int event = town.sim->startEvent(def, 2);
    town.run(shippedEvents().events[size_t(def)].patience + 1.0f);
    CHECK(town.find(event) == nullptr);
    CHECK(town.noticed(game::RewardNotice::EventFailed));
}

TEST("Ereignisse: ungeloest kostet jedes den Bezirk etwas") {
    for (const game::EventDef& def : shippedEvents().events)
        for (const game::Consequence* price : {&def.failure, &def.timeout}) {
            if (price->empty()) std::cout << "        " << def.id << " scheitert folgenlos\n";
            CHECK(!price->empty());
        }
}

TEST("Ereignisse: weggehen haelt die Uhr eines begonnenen Ereignisses nicht an") {
    Town town(game::MapId::Innenstadt);
    const int def = shippedEvents().index("marktueberfall");
    const int event = town.sim->startEvent(def, 0);
    const Vec2 at = shippedEvents().events[size_t(def)].sites[0].at;
    town.stand(at);
    town.run(3.0f);
    town.stand(at + Vec2{0, 260.0f});
    town.run(0.1f);
    CHECK(town.find(event) != nullptr);
    for (auto& e : const_cast<std::vector<game::WorldEvent>&>(town.sim->worldEvents()))
        if (e.id == event) e.stageTime = town.sim->eventTimeLimit(e) - 1.0f;
    town.run(0.5f);
    CHECK(town.find(event) != nullptr);
    town.run(1.0f);
    CHECK(town.find(event) == nullptr);
    CHECK(town.noticed(game::RewardNotice::EventFailed));
}

TEST("Ereignisse: wer die Karte wechselt, gibt ein begonnenes Ereignis verloren") {
    Town town(game::MapId::Innenstadt);
    const int index = shippedEvents().index("rettung_innenstadt");
    const game::EventDef& def = shippedEvents().events[size_t(index)];
    town.prepareFor(def);
    town.holdColossus(def, def.sites[0].node);
    town.sim->startEvent(index, 0);
    town.stand(def.sites[0].at);
    town.run(1.0f);
    game::MapPlan elsewhere = town.plan;
    town.sim->changeMap(&elsewhere, nullptr, town.plan.spawn, 0, town.plan.spawnY);
    const auto& tally = town.world->status(town.plan.id).tally;
    CHECK(tally.count(def.id) == 1 && tally.at(def.id).times[size_t(game::EventOutcome::Timeout)] == 1);
}

TEST("Ereignisse: im Wiederaufbau wirft ein ungeloestes die Baustellen zurueck, aber nicht endlos") {
    game::DistrictWorld world(game::districtCatalog(), 3);
    const game::MapId map = game::MapId::Innenstadt;
    const auto& structures = world.def(map)->structures;
    for (size_t i = 0; i < structures.size(); ++i) world.strike(map, int(i), structures[i].integrity);
    world.enterPhase(map, game::DistrictPhase::Reconstruction);
    world.advance(300.0f);
    const auto& sites = world.status(map).structures;
    const auto begun = std::find_if(sites.begin(), sites.end(), [](const game::StructureStatus& s) { return s.rebuilding && s.repair > 0.05f; });
    CHECK(begun != sites.end());
    const size_t site = size_t(begun - sites.begin());
    const float before = begun->repair;
    game::Consequence price;
    price.progress = -0.05f;
    world.apply(map, price);
    CHECK_NEAR(world.status(map).structures[site].repair, before - 0.05f, 1e-4);
    const float longest = world.def(map)->phase(game::DistrictPhase::Reconstruction).minutes.max * 60.0f;
    for (float t = 0; t < longest; t += 10.0f) {
        world.advance(10.0f);
        if (world.status(map).phase == game::DistrictPhase::Reconstruction) world.apply(map, price);
    }
    CHECK(world.status(map).phase != game::DistrictPhase::Reconstruction);
}

TEST("Ereignisse: gekaempft wird gegen viele verschiedene Gegner, nicht gegen eine Horde") {
    Town town(game::MapId::Innenstadt);
    const int def = shippedEvents().index("marktueberfall");
    const int event = town.sim->startEvent(def, 0);
    town.stand(shippedEvents().events[size_t(def)].sites[0].at);
    size_t most = 0;
    for (int i = 0; i < 1800; ++i) {
        town.step();
        most = std::max(most, town.raiders(event).size());
    }
    CHECK(most >= size_t(game::SMALLEST_WARBAND));
    CHECK(most <= size_t(game::MOST_RAIDERS_AT_ONCE));
    std::set<int> kinds;
    float mass = 0;
    for (const int id : town.raiders(event)) {
        const game::Actor* a = town.sim->find(id);
        kinds.insert(a->enemy.def);
        mass += a->enemy.mass;
    }
    std::cout << "        " << most << " Gegner zugleich, " << kinds.size() << " Arten, Gewicht " << mass << "\n";
    CHECK(kinds.size() >= 4);
    CHECK(mass < 10.0f);
    for (auto& e : const_cast<std::vector<game::WorldEvent>&>(town.sim->worldEvents()))
        if (e.id == event) e.reserves.clear(), e.wavesSpawned = int(shippedEvents().events[size_t(def)].stages[0].waves.size());
    town.slayRaiders(event);
    town.run(0.5f);
    CHECK(town.noticed(game::RewardNotice::EventDone));
}

TEST("Ereignisse: ist die Aufgabe geschafft, brechen die uebrigen Gegner zusammen") {
    Town town(game::MapId::Innenstadt);
    const int def = shippedEvents().index("rohrbruch");
    const int event = town.sim->startEvent(def, 0);
    town.stand(shippedEvents().events[size_t(def)].sites[0].at);
    town.run(4.0f);
    const std::vector<int> band = town.raiders(event);
    for (auto& e : const_cast<std::vector<game::WorldEvent>&>(town.sim->worldEvents()))
        if (e.id == event) std::fill(e.turned.begin(), e.turned.end(), uint8_t(1));
    town.step();
    CHECK(town.find(event) == nullptr);
    for (const int id : band) {
        const game::Actor* a = town.sim->find(id);
        CHECK(!a || !a->enemy.lesser() || !a->alive());
    }
}

TEST("Ereignisse: drei Ventile schliessen den Rohrbruch") {
    Town town(game::MapId::Innenstadt);
    const int def = shippedEvents().index("rohrbruch");
    const int event = town.sim->startEvent(def, 0);
    const game::EventSite& site = shippedEvents().events[size_t(def)].sites[0];
    for (const Vec2& o : site.objectives) {
        const Vec2 at = site.at + o;
        const auto p = [&]() -> game::Actor& { return town.sim->player(); };
        p().anim.pos = {at.x, town.sim->floorAt(at), at.y};
        p().anim.action = game::Action::None;
        town.step();
        game::PlayerInput press;
        press.interact = true;
        p().anim.pos = {at.x, town.sim->floorAt(at), at.y};
        town.sim->update(TICK, press);
        for (const auto& n : town.sim->notices()) town.notices.push_back(n);
    }
    town.step();
    CHECK(town.find(event) == nullptr);
    CHECK(town.noticed(game::RewardNotice::EventDone));
}

namespace {
int beginEventWith(Town& town, game::EventGoal goal) {
    for (size_t d = 0; d < shippedEvents().events.size(); ++d) {
        const game::EventDef& def = shippedEvents().events[d];
        if (def.map != town.plan.info().key || def.sites.empty() || def.stages[0].goal != goal) continue;
        town.prepareFor(def);
        return town.sim->startEvent(int(d), 0);
    }
    return 0;
}
}

TEST("Ereignisse: im Kreis wird auch gearbeitet, waehrend Gegner darin stehen") {
    Town town(game::MapId::Innenstadt);
    const int event = beginEventWith(town, game::EventGoal::Work);
    town.stand(town.find(event)->items[0]);
    town.step();
    const float before = town.find(event)->work[0];
    for (int i = 0; i < 60; ++i) town.stand(town.find(event)->items[0]), town.step();
    CHECK(town.find(event)->work[0] > before + 0.45f);
}

TEST("Ereignisse: mit E packt man selbst an, die Arbeit springt voran") {
    Town town(game::MapId::Innenstadt);
    const int event = beginEventWith(town, game::EventGoal::Work);
    town.stand(town.find(event)->items[0]);
    town.step();
    CHECK(town.sim->nearbyHandle(town.sim->player().anim.pos).has_value());
    const float before = town.find(event)->work[0];
    game::PlayerInput press;
    press.interact = true;
    town.sim->update(TICK, press);
    CHECK_EQ(town.find(event)->handled, 1);
    CHECK(town.find(event)->work[0] > before + 1.4f);
    town.sim->update(TICK, press);
    CHECK_EQ(town.find(event)->handled, 1);
}

TEST("Ereignisse: eine Last hebt der Held erst mit E auf") {
    Town town(game::MapId::Innenstadt);
    const int event = beginEventWith(town, game::EventGoal::Deliver);
    town.stand(town.find(event)->items[0]);
    town.step();
    CHECK_EQ(town.find(event)->carriers[0], 0);
    game::PlayerInput press;
    press.interact = true;
    town.stand(town.find(event)->items[0]);
    town.sim->update(TICK, press);
    CHECK_EQ(town.find(event)->carriers[0], town.sim->player().id);
}

TEST("Ereignisdinge: jede Stufe zeigt etwas, und jedes Modell ist da") {
    std::vector<std::string> problems;
    const game::EventPropBook book = game::readEventProps(game::resolveAssetDir("effects") + "/event_props.json", problems);
    for (const std::string& problem : problems) std::cout << "        " << problem << "\n";
    CHECK(problems.empty());
    auto present = [](const std::string& model) {
        const bool there = std::filesystem::exists(game::resolveAssetDir("models") + "/" + model + ".glb");
        if (!there) std::cout << "        fehlt: " << model << "\n";
        return there;
    };
    CHECK(present(book.destination));
    for (const game::EventPropLook& look : book.looks) {
        for (int stage = 0; stage < look.stages && !look.model.empty(); ++stage) CHECK(present(look.stages > 1 ? look.model + "_" + std::to_string(stage) : look.model));
        for (const game::EventPropPart& part : look.parts) CHECK(present(part.model));
    }
    for (const game::EventDef& def : shippedEvents().events)
        for (const game::EventStage& stage : def.stages) {
            if (book.lookOf(def, stage)) continue;
            const std::string own = def.prop.find('/') == std::string::npos ? "env/kit/any/" + def.prop : def.prop;
            if (def.prop.empty()) std::cout << "        " << def.id << " zeigt nichts\n";
            CHECK(!def.prop.empty() && present(own));
        }
}

TEST("Ereignisdinge: die letzte Stufe kommt erst, wenn es geschafft ist") {
    game::EventPropLook look;
    look.model = "x", look.stages = 4;
    CHECK_EQ(look.stageAt(0, false), 0);
    CHECK_EQ(look.stageAt(0.5f, false), 1);
    CHECK_EQ(look.stageAt(1, false), 2);
    CHECK_EQ(look.stageAt(1, true), 3);
}

TEST("Ereignisse: ein verlorener Wagen fuehrt zur Jagd auf die Raeuber") {
    Town town(game::MapId::Aussenbezirk);
    const int def = shippedEvents().index("versorgungswagen");
    const int event = town.sim->startEvent(def, 0);
    town.stand(shippedEvents().events[size_t(def)].sites[0].at);
    town.run(1.0f);
    for (auto& e : const_cast<std::vector<game::WorldEvent>&>(town.sim->worldEvents()))
        if (e.id == event) e.integrity = 0;
    town.run(0.2f);
    CHECK(town.find(event) != nullptr);
    CHECK_EQ(town.find(event)->stage, 1);
}

TEST("Ereignisse: wer weggeht, nimmt die Gegner nicht mit") {
    Town town(game::MapId::Innenstadt);
    const int def = shippedEvents().index("marktueberfall");
    const int event = town.sim->startEvent(def, 0);
    const Vec2 at = shippedEvents().events[size_t(def)].sites[0].at;
    town.stand(at);
    for (float waited = 0; waited < 20.0f && town.raiders(event).empty(); waited += 0.5f) town.run(0.5f);
    CHECK(!town.raiders(event).empty());
    town.stand(at + Vec2{0, 260.0f});
    town.run(1.0f);
    CHECK(town.raiders(event).empty());
    CHECK(town.find(event) != nullptr);
    CHECK_EQ(town.find(event)->wavesCleared, 0);
}

namespace {

int startAndStand(Town& town, const char* id, int site = 0) {
    const int def = shippedEvents().index(id);
    const int event = town.sim->startEvent(def, site);
    town.stand(shippedEvents().events[size_t(def)].sites[size_t(site)].at);
    town.run(0.5f);
    return event;
}

void teleport(Town& town, Vec2 at) {
    town.sim->player().anim.pos = {at.x, town.sim->floorAt(at), at.y};
}

}  // namespace

TEST("Ereignisse: ausgebuexte Karren fliehen und lassen sich einfangen") {
    Town town(game::MapId::Innenstadt);
    const int event = startAndStand(town, "karrenflucht");
    const Vec2 first = town.find(event)->items[0];
    teleport(town, first + Vec2{-4.0f, 0});
    town.run(0.5f);
    CHECK(length(town.find(event)->items[0] - first) > 0.5f);
    for (size_t i = 0; town.find(event) && i < 8; ++i)
        for (size_t k = 0; town.find(event) && k < town.find(event)->items.size(); ++k) {
            if (town.find(event)->turned[k]) continue;
            teleport(town, town.find(event)->items[k]);
            town.step();
        }
    CHECK(town.find(event) == nullptr);
    CHECK(town.noticed(game::RewardNotice::EventDone));
}

TEST("Ereignisse: Huepfen neben dem Automaten zieht ihn auf") {
    Town town(game::MapId::Innenstadt);
    const int event = startAndStand(town, "automat");
    for (int i = 0; i < 2000 && town.find(event); ++i) {
        game::PlayerInput in;
        in.jump = !town.sim->player().anim.airborne;
        town.sim->player().hp = town.sim->player().maxHp;
        town.sim->update(TICK, in);
        for (const auto& n : town.sim->notices()) town.notices.push_back(n);
    }
    CHECK(town.find(event) == nullptr);
    CHECK(town.noticed(game::RewardNotice::EventDone));
}

TEST("Ereignisse: bewachte Posten zaehlen nur ohne Pluenderer in der Naehe") {
    Town town(game::MapId::Innenstadt);
    const int event = startAndStand(town, "suppe");
    town.run(2.0f);
    CHECK(town.find(event)->count > 1.0f);
    for (int second = 0; second < 120 && town.find(event); ++second) {
        town.slayRaiders(event);
        town.run(1.0f);
    }
    CHECK(town.noticed(game::RewardNotice::EventDone));
}

TEST("Ereignisse: der Dieb rennt weg statt zu kaempfen und entkommt ohne Verfolger") {
    Town town(game::MapId::Innenstadt);
    const int event = startAndStand(town, "suppendieb");
    town.run(3.0f);
    const std::vector<int> ids = town.raiders(event);
    CHECK_EQ(int(ids.size()), 1);
    const game::Actor* thief = town.sim->find(ids[0]);
    CHECK(thief->name == "Suppendieb");
    const Vec3 before = thief->anim.pos;
    town.run(3.0f);
    CHECK(length(town.sim->find(ids[0])->anim.pos - before) > 5.0f);
    town.run(120.0f);
    CHECK(town.find(event) == nullptr);
    CHECK(town.noticed(game::RewardNotice::EventFailed));
}

TEST("Ereignisse: die Torte vertraegt kein Rennen") {
    Town town(game::MapId::Aussenbezirk);
    const int event = startAndStand(town, "hochzeitstorte");
    const float whole = town.find(event)->integrity;
    for (int i = 0; i < 60 && town.find(event); ++i) {
        town.sim->player().anim.velocity = {8.2f, 0};
        game::PlayerInput run;
        run.move = {1, 0};
        run.sprint = true;
        town.sim->update(TICK, run);
    }
    CHECK(town.find(event)->integrity < whole);
}

TEST("Ereignisse: jede Aufgabe sagt, was zu tun ist, und zeigt auf ein Ziel") {
    for (const game::EventDef& def : shippedEvents().events) {
        if (def.map != "innenstadt" || def.sites.empty()) continue;
        Town town(game::MapId::Innenstadt);
        town.prepareFor(def);
        const int event = town.sim->startEvent(shippedEvents().index(def.id), 0);
        town.stand(def.sites[0].at);
        town.step();
        const game::WorldEvent* e = town.find(event);
        if (!e) continue;
        const game::ObjectiveGuide guide = game::guideThroughEvent(*town.sim, *e, town.sim->player());
        if (guide.instruction.empty() || guide.target.empty()) std::cout << "        " << def.id << ": kein Hinweis\n";
        CHECK(!guide.instruction.empty());
        CHECK(!guide.target.empty());
        CHECK(length(guide.at - def.sites[0].at) < game::EVENT_LEAVE_RANGE);
    }
}

TEST("Ereignisse: der Hinweis folgt dem, was der Held gerade tut") {
    Town town(game::MapId::Innenstadt);
    const int event = startAndStand(town, "rohrbruch");
    const auto hint = [&](Vec2 at) {
        game::Actor hero = town.sim->player();
        hero.anim.pos = {at.x, town.sim->floorAt(at), at.y};
        return game::guideThroughEvent(*town.sim, *town.find(event), hero);
    };
    const Vec2 valve = town.sim->eventObjective(*town.find(event), 1);
    CHECK(hint(valve + Vec2{0, 12}).instruction.find("druecke dort E") != std::string::npos);
    CHECK(hint(valve).instruction.find("Druecke E") == 0);
    CHECK(length(hint(valve).at - valve) < 0.1f);
}

TEST("Ereignisse: verschiedene Sitzungen bringen verschiedene Reihenfolgen") {
    Town town(game::MapId::Innenstadt);
    std::set<std::string> firsts;
    for (uint32_t session = 1; session <= 12; ++session) {
        town.sim->setEvents(&shippedEvents(), session);
        town.run(8.5f);
        CHECK(!town.sim->worldEvents().empty());
        firsts.insert(shippedEvents().events[size_t(town.sim->worldEvents().front().def)].id);
    }
    CHECK(firsts.size() >= 4);
}

TEST("Ereignisse: die Weltlage der Buerger folgt den Ereignissen") {
    Town town(game::MapId::Innenstadt);
    town.step();
    CHECK(town.sim->worldPhase() == game::WorldPhase::Normal);
    const int def = shippedEvents().index("marktueberfall");
    const game::EventSite& site = shippedEvents().events[size_t(def)].sites[0];
    town.stand(site.at);
    town.sim->startEvent(def, 0);
    town.step();
    CHECK(town.sim->worldPhase() == game::WorldPhase::Awakening);
    town.sim->forceWorldPhase(game::WorldPhase::Reconstruction);
    CHECK(town.sim->worldPhase() == game::WorldPhase::Reconstruction);
    town.sim->forceWorldPhase(std::nullopt);
    town.sim->setEvents(&shippedEvents());
    CHECK(town.sim->worldPhase() == game::WorldPhase::Normal);
}

namespace {

void playStage(Town& town, int event) {
    const game::WorldEvent& e = *town.find(event);
    const game::EventDef& def = shippedEvents().events[size_t(e.def)];
    const game::EventSite& site = town.sim->eventSite(e);
    const game::EventGoal goal = def.stages[size_t(e.stage)].goal;
    const size_t open = size_t(std::find(e.turned.begin(), e.turned.end(), 0) - e.turned.begin());
    Vec2 post = town.sim->eventFocus(e);
    if (goal == game::EventGoal::Valves && open < e.turned.size()) post = site.at + site.objectives[open];
    if (goal == game::EventGoal::Work && open < e.items.size()) post = e.items[open];
    if (goal == game::EventGoal::Deliver && std::find(e.carriers.begin(), e.carriers.end(), town.sim->player().id) == e.carriers.end() && open < e.items.size()) post = e.items[open];
    if (goal == game::EventGoal::Collect && open < e.items.size()) post = e.items[open];
    teleport(town, post);
    town.sim->player().anim.velocity = {0, 0};
    town.sim->player().hp = town.sim->player().maxHp;
    game::PlayerInput input;
    input.interact = goal == game::EventGoal::Valves || goal == game::EventGoal::Deliver || goal == game::EventGoal::Collect;
    input.jump = goal == game::EventGoal::Jump;
    town.sim->update(TICK, input);
    for (const auto& n : town.sim->notices()) town.notices.push_back(n);
    town.slayRaiders(event);
}

int ruinedPlace(const Town& town, const game::EventDef& def) {
    const std::vector<game::StructureDef>& all = town.world->def(town.plan.id)->structures;
    for (size_t i = 0; i < all.size(); ++i)
        if (std::find(def.ruins.begin(), def.ruins.end(), all[i].kind) != def.ruins.end() && town.world->status(town.plan.id).structures[i].integrity <= 0) return int(i);
    return 0;
}

void checkWinnable(game::MapId id) {
    Town town(id);
    for (size_t d = 0; d < shippedEvents().events.size(); ++d) {
        const game::EventDef& def = shippedEvents().events[d];
        if (def.map != town.plan.info().key) continue;
        town.sim->setEvents(&shippedEvents());
        town.prepareFor(def);
        town.notices.clear();
        const bool ruin = def.sites.empty();
        if (!ruin) town.holdColossus(def, def.sites[0].node);
        const int event = town.sim->startEvent(int(d), ruin ? ruinedPlace(town, def) : 0);
        std::string last;
        for (int i = 0; i < 260 * 60 && town.find(event); ++i) {
            playStage(town, event);
            if (const game::WorldEvent* e = town.find(event)) last = " Stufe " + std::to_string(e->stage) + ", " + std::to_string(int(e->stageTime)) + " s, Stand " + std::to_string(int(e->count)) + ", Anwesenheit " + std::to_string(e->presence);
        }
        const bool won = town.noticed(game::RewardNotice::EventDone);
        if (!won) std::cout << "        " << def.id << last << "\n";
        CHECK(won);
    }
}

}  // namespace

TEST("Ereignisse: jedes laesst sich gewinnen, Innenstadt") { checkWinnable(game::MapId::Innenstadt); }
TEST("Ereignisse: jedes laesst sich gewinnen, Industriebezirk") { checkWinnable(game::MapId::Industriebezirk); }
TEST("Ereignisse: jedes laesst sich gewinnen, Hafenviertel") { checkWinnable(game::MapId::Hafenviertel); }
TEST("Ereignisse: jedes laesst sich gewinnen, Die Tiefe") { checkWinnable(game::MapId::DieTiefe); }
TEST("Ereignisse: jedes laesst sich gewinnen, Wissenschaftsbezirk") { checkWinnable(game::MapId::Wissenschaftsbezirk); }
TEST("Ereignisse: jedes laesst sich gewinnen, Aussenbezirk") { checkWinnable(game::MapId::Aussenbezirk); }
TEST("Ereignisse: jedes laesst sich gewinnen, Atoxic") { checkWinnable(game::MapId::Atoxic); }

TEST("Ereignisse: jede Klasse kann jede Art von Aufgabe erfuellen") {
    std::set<game::EventGoal> goals;
    for (int c = 0; c < int(game::ClassId::Count); ++c) {
        Town town(game::MapId::Innenstadt);
        town.sim->player().cls = game::ClassId(c);
        std::set<game::EventGoal> done;
        for (size_t d = 0; d < shippedEvents().events.size(); ++d) {
            const game::EventDef& def = shippedEvents().events[d];
            if (def.map != "innenstadt" || def.zone == game::EncounterZone::Count || def.sites.empty() || !done.insert(def.stages[0].goal).second) continue;
            town.sim->setEvents(&shippedEvents());
            town.prepareFor(def);
            town.holdColossus(def, def.sites[0].node);
            town.notices.clear();
            const int event = town.sim->startEvent(int(d), 0);
            for (int i = 0; i < 260 * 60 && town.find(event); ++i) playStage(town, event);
            if (!town.noticed(game::RewardNotice::EventDone)) std::cout << "        Klasse " << c << ": " << def.id << "\n";
            CHECK(town.noticed(game::RewardNotice::EventDone));
        }
        goals.insert(done.begin(), done.end());
    }
    CHECK(goals.size() >= 6);
}

TEST("Ereignisse: jede Karte bietet vor, bei und hinter dem Koloss eigene Aufgaben und einen Endkampf") {
    for (int m = 0; m < game::MAP_COUNT; ++m) {
        const std::string key = game::mapInfo(game::MapId(m)).key;
        int zones[int(game::EncounterZone::Count)] = {}, finals = 0, steering = 0;
        for (const game::EventDef& def : shippedEvents().events) {
            if (def.map != key || def.zone == game::EncounterZone::Count) continue;
            ++zones[int(def.zone)];
            finals += def.when.destination == game::Tristate::Yes ? 1 : 0;
            for (const auto& flag : def.success.flags) steering += flag.first.find(game::THIS_PLACE) != std::string::npos ? 1 : 0;
            CHECK(!def.success.empty());
            CHECK(def.scaling.amount > 0);
            CHECK(!def.followUps.empty() || finals > 0 || def.zone == game::EncounterZone::Active || !def.ruins.empty());
            for (const game::EventStage& stage : def.stages) CHECK(stage.time >= 160 && stage.time <= 450);
        }
        CHECK(zones[int(game::EncounterZone::Front)] >= 4);
        CHECK(zones[int(game::EncounterZone::Active)] >= 3);
        CHECK(zones[int(game::EncounterZone::Rear)] >= 3);
        CHECK(finals >= 1);
        CHECK(steering >= 2);
    }
}

TEST("Ereignisleitung: mehr Mitspieler heisst mehr Aufgaben in kuerzeren Abstaenden") {
    const game::ValueRange gap{45, 90};
    const game::EventScale alone{1}, group{5};
    CHECK(alone.gap(gap, 0.5f) > group.gap(gap, 0.5f));
    CHECK(group.gap(gap, 0.0f) >= 30.0f);
    CHECK(alone.gap(gap, 1.0f) <= 110.0f);
    CHECK(alone.most(6) < group.most(6));
    CHECK(game::EventScale{40}.most(6) == game::MOST_DISTRICT_EVENTS);
    game::EventDef event;
    event.scaling.amount = 0.2f;
    CHECK_NEAR(group.amount(event, 10), 18.0f, 1e-3f);
    CHECK_NEAR(alone.amount(event, 10), 10.0f, 1e-3f);
}

TEST("Ereignisleitung: Folgen haengen am Ausgang und am Ort") {
    game::EventCatalog catalog;
    catalog.events.resize(2);
    catalog.events[0].id = "evakuierung", catalog.events[1].id = "rettung";
    catalog.events[0].followUps.push_back({"rettung", game::outcomeBit(game::EventOutcome::Failure), 6});
    game::EventChainManager chain;
    chain.conclude(catalog, catalog.events[0], game::EventOutcome::Success, "markt", 10);
    CHECK_NEAR(chain.urge(1, "markt", 11), 1.0f, 1e-6f);
    chain.conclude(catalog, catalog.events[0], game::EventOutcome::Failure, "markt", 10);
    CHECK_NEAR(chain.urge(1, "markt", 11), 6.0f, 1e-6f);
    CHECK(chain.urge(1, "dom", 11) > 1.0f && chain.urge(1, "dom", 11) < 6.0f);
    CHECK_NEAR(chain.urge(1, "markt", 1000), 1.0f, 1e-6f);
}

TEST("Ereignisleitung: Bedingungen lesen den wirklichen Weltzustand") {
    game::EventDef event;
    event.when.health = {0.0f, 0.5f};
    event.when.destroyed = 2;
    game::EventScene scene;
    scene.encounter = true, scene.health = 0.9f, scene.destroyed = 3;
    CHECK(!game::EventTriggerEvaluator::ready(event, scene));
    scene.health = 0.4f;
    CHECK(game::EventTriggerEvaluator::ready(event, scene));
    scene.destroyed = 1;
    CHECK(!game::EventTriggerEvaluator::ready(event, scene));
    scene.destroyed = 5, event.when.destination = game::Tristate::Yes;
    CHECK(!game::EventTriggerEvaluator::ready(event, scene));
    scene.destination = true;
    CHECK(game::EventTriggerEvaluator::ready(event, scene));
}

TEST("Ereignisleitung: wer nur zusieht, bekommt nichts, wer mithilft, seinen Anteil") {
    game::SharedObjectiveTracker efforts;
    efforts.add(1, 30);
    efforts.add(2, 5);
    CHECK_NEAR(efforts.judge(1, true).share(), 1.0f, 1e-6f);
    CHECK(efforts.judge(2, false).share() > 0.4f && efforts.judge(2, false).share() < 1.0f);
    CHECK(!efforts.judge(3, false).rewarded());
    CHECK(efforts.judge(3, true).rewarded());
}

TEST("Ereignisse: kein Ziel liegt unter dem Fuss eines Titanen") {
    Town town(game::MapId::Industriebezirk);
    const int index = shippedEvents().index("notkuehlung");
    const game::EventDef& def = shippedEvents().events[size_t(index)];
    town.prepareFor(def);
    int beside = 0;
    for (size_t s = 0; s < def.sites.size(); ++s) {
        town.sim->setEvents(&shippedEvents());
        town.sim->setDistricts(town.world.get());
        town.holdColossus(def, def.sites[s].node);
        town.stand(def.sites[s].at);
        const int event = town.sim->startEvent(index, int(s));
        town.run(1.0f);
        for (const game::WorldEvent& e : town.sim->worldEvents()) {
            if (e.id != event) continue;
            for (size_t i = 0; i < def.sites[s].objectives.size(); ++i)
                for (const game::ColossalFoot& foot : town.sim->colossus().feet) {
                    const float gap = length(town.sim->eventObjective(e, i) - foot.at) - town.sim->find(foot.actor)->girth;
                    beside += gap < 5.0f ? 1 : 0;
                    CHECK(gap > 2.0f);
                }
        }
    }
    CHECK(beside > 0);
}

TEST("Ereignisse: vertan, halb geschafft und verstrichen haben eigene Folgen") {
    for (const float done : {0.0f, 0.7f, 1.0f}) {
        Town town(game::MapId::Innenstadt);
        const int index = shippedEvents().index("rettung_innenstadt");
        const game::EventDef& def = shippedEvents().events[size_t(index)];
        town.prepareFor(def);
        town.holdColossus(def, def.sites[0].node);
        const int event = town.sim->startEvent(index, 0);
        town.stand(def.sites[0].at);
        town.run(0.3f);
        for (auto& e : const_cast<std::vector<game::WorldEvent>&>(town.sim->worldEvents())) {
            if (e.id != event) continue;
            for (size_t i = 0; i < e.work.size(); ++i) e.work[i] = done * town.sim->eventAmount(e);
            e.stageTime = done < 1.0f ? 1e4f : 0.0f;
        }
        for (const Vec2& spot : def.sites[0].objectives) {
            town.stand(def.sites[0].at + spot);
            town.run(0.3f);
        }
        const auto told = town.world->status(town.plan.id).tally.find(def.id);
        CHECK(told != town.world->status(town.plan.id).tally.end());
        if (told == town.world->status(town.plan.id).tally.end()) continue;
        const game::EventOutcome expected = done < 0.5f ? game::EventOutcome::Timeout : done < 1.0f ? game::EventOutcome::Partial : game::EventOutcome::Success;
        CHECK_EQ(told->second.times[size_t(expected)], 1);
    }
}

namespace {

const game::EventCatalog& unthemedEvents() {
    static const game::EventCatalog catalog = [] {
        game::EventCatalog plain = shippedEvents();
        for (game::EventDef& event : plain.events) {
            event.theme = -1;
            for (game::EventStage& stage : event.stages)
                for (game::EventWave& wave : stage.waves) wave.theme = -1;
        }
        return plain;
    }();
    return catalog;
}

struct Siege {
    Town town;
    int event = 0;
    float harm = 0;
    Siege(game::MapId map, const char* name, const game::EventCatalog& events, int place = 0) : town(map, events) {
        const int def = events.index(name);
        CHECK(def >= 0);
        const game::EventDef& d = events.events[size_t(def)];
        town.prepareFor(d);
        const game::EventSite& site = d.sites[size_t(place)];
        town.holdColossus(d, site.node);
        town.stand(site.at);
        event = town.sim->startEvent(def, place);
        CHECK(event != 0);
    }
    void run(float seconds, float course = 0) {
        for (int i = 0; i < int(seconds / TICK); ++i) {
            game::Actor& hero = town.sim->player();
            hero.hp = hero.maxHp;
            game::PlayerInput in;
            const float t = float(i) * TICK;
            if (std::fmod(t, 2.0f) < 0.9f) in.move = {std::sin(t * 0.8f + course), std::cos(t * 0.8f + course)};
            town.sim->update(TICK, in);
            harm += std::max(0.0f, town.sim->player().maxHp - town.sim->player().hp);
        }
    }
    std::vector<std::pair<int, float>> raiders() const {
        std::vector<std::pair<int, float>> found;
        for (const int id : town.raiders(event)) found.push_back({town.sim->find(id)->enemy.def, town.sim->find(id)->maxHp});
        return found;
    }
    int themed() const {
        int count = 0;
        for (const int id : town.raiders(event)) count += town.sim->find(id)->enemy.theme >= 0 ? 1 : 0;
        return count;
    }
    bool carries(const char* ability) const {
        for (const int id : town.raiders(event))
            for (const game::EnemyAbility& a : town.sim->enemyDef(*town.sim->find(id))->abilities)
                if (a.id == ability) return true;
        return false;
    }
};

}  // namespace

TEST("Ereignisse: eine Welle mit Thema traegt die getauschten Faehigkeiten, ohne Thema bleibt alles beim Alten") {
    Siege themed(game::MapId::Aussenbezirk, "moor_kommt", shippedEvents());
    Siege plain(game::MapId::Aussenbezirk, "moor_kommt", unthemedEvents());
    themed.run(8.0f);
    plain.run(8.0f);
    CHECK(themed.themed() > 0);
    CHECK_EQ(plain.themed(), 0);
    CHECK(themed.carries("sporenwolke"));
    CHECK(!plain.carries("sporenwolke"));
    CHECK(plain.carries("sporenstoss"));
    CHECK(themed.raiders() == plain.raiders());
}

TEST("Ereignisse: eine unbekannte Themen-Kennung wird abgelehnt") {
    game::EventCatalog catalog;
    std::vector<std::string> problems;
    CHECK(!game::addEventDefinitions(R"({"events":[{"id":"x","name":"X","map":"innenstadt","announce":"!","theme":"gibtsnicht",
        "sites":[{"at":[0,0],"entries":[[1,1]],"objectives":[[1,0]]}],
        "stages":[{"id":"a","text":"A","goal":"valves"}]}]})",
                                     foes(), catalog, problems));
    CHECK(std::any_of(problems.begin(), problems.end(), [](const std::string& p) { return p.find("gibtsnicht") != std::string::npos; }));
}

TEST("Ereignisse: jedes Thema passt zu mehreren Ereignissen, jede Karte hat welche, und jede Welle aendert sich wirklich") {
    const game::EventCatalog& events = shippedEvents();
    std::map<std::string, int> perMap;
    std::vector<int> uses(foes().themes.size(), 0);
    for (const game::EventDef& event : events.events) {
        bool themedEvent = false;
        for (const game::EventStage& stage : event.stages)
            for (const game::EventWave& wave : stage.waves) {
                if (wave.theme < 0) continue;
                themedEvent = true;
                const bool changes = std::any_of(wave.members.begin(), wave.members.end(), [&](const game::WaveMember& m) { return foes().overlaid(m.enemy, wave.theme); });
                if (!changes) std::cout << "        ohne Wirkung: " << event.id << "/" << stage.id << "\n";
                CHECK(changes);
            }
        if (event.theme >= 0) ++uses[size_t(event.theme)];
        if (themedEvent) ++perMap[event.map];
    }
    for (const int count : uses) CHECK(count >= 2);
    CHECK_EQ(perMap.size(), size_t(7));
    for (const auto& [map, count] : perMap) CHECK(count >= 3);
}

TEST("Ereignisse: Messprotokoll Themenstaerke") {
    if (!std::getenv("MM_THEME_PROBE")) return;
    const std::vector<std::pair<game::MapId, const char*>> cases{
        {game::MapId::Aussenbezirk, "moor_kommt"}, {game::MapId::Atoxic, "sporenbruch"},       {game::MapId::Industriebezirk, "funkenflug"},
        {game::MapId::Industriebezirk, "kesselueberdruck"}, {game::MapId::Innenstadt, "rohrbruch"}, {game::MapId::Innenstadt, "schwarze_kerzen"},
        {game::MapId::Innenstadt, "maskenball"},    {game::MapId::Wissenschaftsbezirk, "zeitriss"}, {game::MapId::Hafenviertel, "enterkommando_kai"},
        {game::MapId::DieTiefe, "schutzgeld"}};
    for (const auto& [map, name] : cases) {
        const int sites = int(shippedEvents().events[size_t(shippedEvents().index(name))].sites.size());
        float withTheme = 0, without = 0;
        for (int place = 0; place < sites; ++place) {
            for (const float course : {0.0f, 2.1f}) {
                Siege themed(map, name, shippedEvents(), place);
                Siege plain(map, name, unthemedEvents(), place);
                themed.run(60.0f, course);
                plain.run(60.0f, course);
                withTheme += themed.harm;
                without += plain.harm;
            }
        }
        std::cout << "        " << name << " (" << sites << " Orte): mit " << withTheme << ", ohne " << without << ", Verhaeltnis " << withTheme / std::max(1.0f, without) << "\n";
    }
}

TEST("Ereignisse: ein Dieb mit Thema wirft Rauch, waehrend er flieht") {
    Siege chase(game::MapId::Aussenbezirk, "gurkendieb", shippedEvents());
    bool threwWhileFleeing = false;
    for (int i = 0; i < int(30.0f / TICK) && !threwWhileFleeing; ++i) {
        for (const int id : chase.town.raiders(chase.event)) {
            const game::Actor* thief = chase.town.sim->find(id);
            if (!thief->enemy.fleeing) continue;
            if (thief->enemy.ability < 0) chase.town.stand({thief->anim.pos.x + 5.0f, thief->anim.pos.z});
            else threwWhileFleeing |= chase.town.sim->enemyDef(*thief)->abilities[size_t(thief->enemy.ability)].whileFleeing;
        }
        chase.town.step();
    }
    CHECK(threwWhileFleeing);
}

TEST("Ereignisse: keines steht auf einem Dach") {
    constexpr float STOREY = 2.5f;
    for (int m = 0; m < int(game::MapId::Count); ++m) {
        Town town(game::MapId{uint8_t(m)});
        auto onRoof = [&](Vec2 at) {
            const float floor = town.sim->floorAt(at);
            float below = 0;
            return town.data.collision.groundHeight(at.x, at.y, floor - STOREY, 0.0f, below) && floor - below > STOREY;
        };
        for (const game::EventDef& def : shippedEvents().events) {
            if (def.map != town.plan.info().key) continue;
            for (const game::EventSite& site : def.sites) {
                const bool roofed = onRoof(site.at) || std::any_of(site.objectives.begin(), site.objectives.end(), [&](Vec2 o) { return onRoof(site.at + o); });
                if (roofed) std::cout << "        " << def.id << " bei " << site.at.x << "/" << site.at.y << "\n";
                CHECK(!roofed);
            }
        }
    }
}

namespace {

struct Aftermath {
    Town town{game::MapId::Innenstadt};
    int def = shippedEvents().index("marktueberfall");
    Vec2 at = shippedEvents().events[size_t(def)].sites[0].at;

    explicit Aftermath(game::TraceKind kind) {
        town.sim->enemyGroupsTarget = 0;
        town.stand(at + Vec2{0, 30});
        town.sim->layTrace(def, kind, at);
    }
    const game::EventTrace* trace() const { return town.sim->eventTraces().empty() ? nullptr : &town.sim->eventTraces().front(); }
};

}  // namespace

TEST("Ereignisspuren: jedes Ereignis veraendert die Welt, ob gewonnen, halb geschafft oder verloren") {
    for (const game::EventDef& def : shippedEvents().events) {
        const game::EnemyTheme* theme = foes().theme(def.theme);
        const std::string themed = theme ? theme->id : std::string();
        for (const game::EventOutcome outcome : {game::EventOutcome::Success, game::EventOutcome::Partial, game::EventOutcome::Failure, game::EventOutcome::Timeout}) {
            const game::TraceKind kind = game::traceOf(def, themed, outcome);
            const bool lost = outcome == game::EventOutcome::Failure || outcome == game::EventOutcome::Timeout;
            if (kind == game::TraceKind::None) std::cout << "        " << def.id << " hinterlaesst nichts\n";
            CHECK(kind != game::TraceKind::None);
            CHECK_EQ(game::traceHarms(kind), lost);
        }
    }
}

TEST("Ereignisspuren: jede Fraktion und die Stadt haben eigene Zeichen") {
    std::vector<std::string> owners{"city"};
    for (const game::EnemyFaction& faction : foes().factions) owners.push_back(faction.id);
    for (const std::string& owner : owners)
        for (const char* piece : game::FACTION_SIGNS) CHECK(std::filesystem::exists(game::resolveAssetDir("models") + "/" + game::factionSign(owner, piece)));
}

TEST("Ereignisspuren: ein ungeloester Ueberfall laesst eine Besatzung zurueck") {
    Town town(game::MapId::Innenstadt);
    const int def = shippedEvents().index("marktueberfall");
    town.sim->startEvent(def, 2);
    town.run(shippedEvents().events[size_t(def)].patience + 1.0f);
    const auto& traces = town.sim->eventTraces();
    const auto left = std::find_if(traces.begin(), traces.end(), [&](const game::EventTrace& t) { return t.def == def; });
    CHECK(left != traces.end());
    if (left == traces.end()) return;
    CHECK(left->held());
    CHECK(!left->posts.empty());
}

TEST("Ereignisspuren: Besatzer greifen niemanden an, bis man einen von ihnen angreift") {
    Aftermath scene(game::TraceKind::Camp);
    Town& town = scene.town;
    town.run(3.0f);
    CHECK(scene.trace() && scene.trace()->actors.size() >= 4);
    if (!scene.trace()) return;
    const std::vector<int> band = scene.trace()->actors;
    town.stand(scene.at);
    town.run(12.0f);
    for (const int id : band) CHECK(town.sim->find(id) && town.sim->find(id)->enemy.peaceful());
    town.sim->find(band[0])->threat.add(town.sim->player().id, 50.0f);
    town.run(1.0f);
    int roused = 0;
    for (const int id : band) roused += town.sim->find(id) && !town.sim->find(id)->enemy.peaceful() ? 1 : 0;
    CHECK_EQ(roused, int(band.size()));
}

TEST("Ereignisspuren: Besatzer gehen von einer Arbeitsstelle zur naechsten") {
    Aftermath scene(game::TraceKind::Camp);
    Town& town = scene.town;
    town.run(3.0f);
    std::set<size_t> watched;
    for (int second = 0; second < 80; ++second) {
        town.run(1.0f);
        for (const int id : scene.trace()->actors)
            for (size_t k = 0; k < scene.trace()->posts.size(); ++k) {
                const Vec3 pos = town.sim->find(id)->anim.pos;
                if (length(Vec2{pos.x, pos.z} - scene.trace()->posts[k]) < 4.2f) watched.insert(k);
            }
    }
    for (size_t k = 0; k < scene.trace()->posts.size(); ++k)
        if (!watched.contains(k)) std::cout << "        niemand an " << scene.trace()->posts[k].x << "/" << scene.trace()->posts[k].y << " (Platz " << scene.at.x << "/" << scene.at.y << ")\n";
    CHECK_EQ(watched.size(), scene.trace()->posts.size());
}

TEST("Ereignisspuren: wer die Besatzer schlaegt, befreit den Platz und bekommt Kronen") {
    Aftermath scene(game::TraceKind::Camp);
    Town& town = scene.town;
    town.run(3.0f);
    const int coins = town.sim->progress().coins;
    for (const int id : std::vector<int>(scene.trace()->actors)) {
        game::Actor* a = town.sim->find(id);
        a->hp = 0.0f;
    }
    town.run(0.5f);
    CHECK(scene.trace() && scene.trace()->freed);
    CHECK(town.sim->progress().coins > coins);
    town.run(5.0f);
    CHECK(scene.trace() == nullptr);
}

TEST("Ereignisspuren: Feuer schadet, toetet aber nicht, ein Fest heilt") {
    Aftermath fire(game::TraceKind::Fire);
    const Vec2 flame = fire.trace()->spots.front();
    auto burnt = [&]() -> game::Actor& { return fire.town.sim->player(); };
    fire.town.stand(flame);
    for (int i = 0; i < 60 * 60; ++i) {
        burnt().anim.pos = {flame.x, burnt().anim.pos.y, flame.y};
        fire.town.sim->update(TICK, {});
        if (i == 120) CHECK(burnt().hp < burnt().maxHp);
    }
    CHECK(burnt().alive());
    Aftermath feast(game::TraceKind::Feast);
    auto guest = [&]() -> game::Actor& { return feast.town.sim->player(); };
    feast.town.stand(feast.at);
    guest().hp = 0.3f * guest().maxHp;
    for (int i = 0; i < 60 * 10; ++i) feast.town.sim->update(TICK, {});
    CHECK(guest().hp > 0.45f * guest().maxHp);
}
