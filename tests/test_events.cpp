#include <algorithm>
#include <memory>

#include "game/content/asset_paths.hpp"
#include "game/content/authored_map.hpp"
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

    explicit Town(game::MapId id, const game::EventCatalog& events = shippedEvents()) {
        CHECK(game::loadAuthoredMap(id, 1337, plan, data));
        sim = std::make_unique<game::WorldSim>(plan.hf, 7, [](float, float, float, std::vector<Collider>&) {});
        sim->setMap(&plan);
        sim->setAuthoredCollision(&data.collision);
        sim->setEnemies(&foes());
        sim->setEvents(&events);
        sim->spawnPlayer("Held", sim->findSpawn(plan.spawn.x, plan.spawn.y), game::ClassId::Klinge);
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

TEST("Ereignisse: Angreifer erreichen an jedem Ort der Karte ihre Ziele") {
    for (const game::MapId id : {game::MapId::Innenstadt, game::MapId::Aussenbezirk}) {
        Town town(id);
        for (size_t d = 0; d < shippedEvents().events.size(); ++d) {
            const game::EventDef& def = shippedEvents().events[d];
            if (def.map != town.plan.info().key) continue;
            for (size_t s = 0; s < def.sites.size(); ++s) {
                const game::EventSite& site = def.sites[s];
                town.sim->setEvents(&shippedEvents());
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
                town.run(22.0f);
                const std::vector<int> ids = town.raiders(event);
                CHECK(!ids.empty());
                int arrived = 0;
                for (const int actor : ids) {
                    const game::Actor* a = town.sim->find(actor);
                    const bool there = length(Vec2{a->anim.pos.x, a->anim.pos.z} - a->enemy.objective) < 6.0f;
                    arrived += there || a->enemy.mode == game::EnemyMode::Fight ? 1 : 0;
                }
                if (arrived == 0) std::cout << "        " << def.id << " Ort " << s << "\n";
                CHECK(arrived > 0);
                for (const int actor : ids) town.sim->removeActor(actor);
            }
        }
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
