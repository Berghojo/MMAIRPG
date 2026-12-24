#include <algorithm>
#include <memory>
#include <set>
#include <string>
#include <utility>

#include "game/content/asset_paths.hpp"
#include "game/content/authored_map.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/event_defs.hpp"
#include "game/sim/world_sim.hpp"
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
        CHECK(game::loadAuthoredMap(id, 1337, plan, data));
        sim = std::make_unique<game::WorldSim>(plan.hf, 7, [](float, float, float, std::vector<Collider>&) {});
        sim->setMap(&plan);
        sim->setAuthoredCollision(&data.collision);
        sim->setEnemies(&foes());
        sim->setEvents(&events);
        sim->spawnPlayer("Held", sim->findSpawn(plan.spawn.x, plan.spawn.y), game::ClassId::Klinge);
    }
    void prepareFor(const game::EventDef& def) {
        for (const float ruined : {0.0f, 1.0f, 0.75f, 0.4f}) {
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
    void slayRaiders(int event) {
        for (const int id : raiders(event)) {
            game::Actor* a = sim->find(id);
            a->hp = 0.01f;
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

constexpr float SECONDS_TO_ARRIVE = 30.0f;

void checkSites(game::MapId id) {
    Town town(id);
    for (size_t d = 0; d < shippedEvents().events.size(); ++d) {
        const game::EventDef& def = shippedEvents().events[d];
        if (def.map != town.plan.info().key) continue;
        for (size_t s = 0; s < def.sites.size(); ++s) {
            const game::EventSite& site = def.sites[s];
            town.sim->setEvents(&shippedEvents());
            town.prepareFor(def);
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
                CHECK(length(spot - at) < 3.0f);
            }
            if (def.stages[0].waves.empty()) continue;
            town.run(def.stages[0].waves.front().delay + SECONDS_TO_ARRIVE);
            const std::vector<int> ids = town.raiders(event);
            CHECK(!ids.empty());
            int arrived = 0;
            for (const int actor : ids) {
                const game::Actor* a = town.sim->find(actor);
                const bool there = length(Vec2{a->anim.pos.x, a->anim.pos.z} - a->enemy.objective) < 6.0f;
                arrived += there || a->enemy.mode == game::EnemyMode::Fight || a->enemy.waypoint > 0 ? 1 : 0;
            }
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

TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Innenstadt") { checkSites(game::MapId::Innenstadt); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Industriebezirk") { checkSites(game::MapId::Industriebezirk); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Hafenviertel") { checkSites(game::MapId::Hafenviertel); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Die Tiefe") { checkSites(game::MapId::DieTiefe); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Wissenschaftsbezirk") { checkSites(game::MapId::Wissenschaftsbezirk); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Aussenbezirk") { checkSites(game::MapId::Aussenbezirk); }
TEST("Ereignisse: Angreifer erreichen ihre Ziele an jedem Ort, Atoxic") { checkSites(game::MapId::Atoxic); }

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
        CHECK(boss >= 0 ? foes().enemies[size_t(boss)].rank == game::EnemyRank::Boss : !district->colossus.model.empty());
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

TEST("Ereignisse: unbeachtet scheitern sie") {
    Town town(game::MapId::Innenstadt);
    const int def = shippedEvents().index("marktueberfall");
    const int event = town.sim->startEvent(def, 2);
    town.run(shippedEvents().events[size_t(def)].patience + 1.0f);
    CHECK(town.find(event) == nullptr);
    CHECK(town.noticed(game::RewardNotice::EventFailed));
}

TEST("Ereignisse: drei Ventile schliessen den Rohrbruch") {
    Town town(game::MapId::Innenstadt);
    const int def = shippedEvents().index("rohrbruch");
    const int event = town.sim->startEvent(def, 0);
    const game::EventSite& site = shippedEvents().events[size_t(def)].sites[0];
    for (const Vec2& o : site.objectives) {
        const Vec2 at = site.at + o;
        game::Actor& p = town.sim->player();
        p.anim.pos = {at.x, town.sim->floorAt(at), at.y};
        p.anim.action = game::Action::None;
        town.step();
        game::PlayerInput press;
        press.interact = true;
        p.anim.pos = {at.x, town.sim->floorAt(at), at.y};
        town.sim->update(TICK, press);
        for (const auto& n : town.sim->notices()) town.notices.push_back(n);
    }
    town.step();
    CHECK(town.find(event) == nullptr);
    CHECK(town.noticed(game::RewardNotice::EventDone));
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
    town.run(3.0f);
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
    town.run(80.0f);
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

namespace {

void playStage(Town& town, int event) {
    const game::WorldEvent& e = *town.find(event);
    const game::EventDef& def = shippedEvents().events[size_t(e.def)];
    const game::EventSite& site = def.sites[size_t(e.site)];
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
    input.interact = goal == game::EventGoal::Valves;
    input.jump = goal == game::EventGoal::Jump;
    town.sim->update(TICK, input);
    for (const auto& n : town.sim->notices()) town.notices.push_back(n);
    town.slayRaiders(event);
}

void checkWinnable(game::MapId id) {
    Town town(id);
    for (size_t d = 0; d < shippedEvents().events.size(); ++d) {
        const game::EventDef& def = shippedEvents().events[d];
        if (def.map != town.plan.info().key) continue;
        town.sim->setEvents(&shippedEvents());
        town.prepareFor(def);
        town.notices.clear();
        const int event = town.sim->startEvent(int(d), 0);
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
