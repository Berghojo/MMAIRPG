// MAPS: the world as separate bounded maps linked by elevators (game/content/maps.*, WorldSim map support,
// the Travel state machine).
#include <array>
#include <memory>

#include "game/content/maps.hpp"
#include "game/content/world_rules.hpp"
#include "game/sim/travel.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;

namespace {
constexpr uint32_t SEED = 1337;

/** Every map planned once for the whole test run (planCity is not free). */
const game::MapPlan& plan(game::MapId id) {
    static std::array<std::unique_ptr<game::MapPlan>, game::MAP_COUNT> plans;
    auto& p = plans[size_t(id)];
    if (!p) p = std::make_unique<game::MapPlan>(game::planMap(id, SEED));
    return *p;
}

struct MapFixture {
    Heightfield hf;  // the live ground: the map's heightfield is copied in on every switch (like the client)
    std::unique_ptr<game::WorldSim> sim;
    game::DungeonLayout undercity;
    explicit MapFixture(game::MapId start) {
        undercity = game::planUndercity(plan(game::MapId::Industriebezirk), SEED);
        const game::MapPlan& m = plan(start);
        hf = m.hf;
        sim = std::make_unique<game::WorldSim>(hf, SEED, [](float, float, float, std::vector<Collider>&) {});
        sim->setMap(&m);
        sim->setDungeon(start == game::MapId::Industriebezirk ? &undercity : nullptr);
        sim->spawnPlayer("Test", m.spawn);
        sim->fillParty();
    }
    void go(game::MapId id, int elevator) {
        const game::MapPlan& m = plan(id);
        hf = m.hf;
        const game::ElevatorSite& e = m.elevators[size_t(elevator)];
        sim->changeMap(&m, id == game::MapId::Industriebezirk ? &undercity : nullptr, e.arrival, e.yaw);
    }
    void step(float seconds, game::PlayerInput in = {}) {
        for (int i = 0; i < int(seconds * 60); ++i) sim->update(1.0f / 60.0f, in);
    }
};

game::MapId mapAt(int i) { return game::MapId(i); }
}  // namespace

TEST("Karten: Register mit eindeutigen Schluesseln, Namen und Kurzformen") {
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        const game::MapInfo& a = game::mapInfo(mapAt(i));
        CHECK(a.id == mapAt(i));
        CHECK(std::string(a.name).size() > 3);
        game::MapId parsed = game::MapId::Count;
        CHECK(game::parseMapId(a.key, parsed) && parsed == a.id);
        for (int j = i + 1; j < game::MAP_COUNT; ++j) CHECK(std::string(a.key) != game::mapInfo(mapAt(j)).key);
    }
    game::MapId m = game::MapId::Count;
    CHECK(game::parseMapId("aussen", m) && m == game::MapId::Aussenbezirk);
    CHECK(game::parseMapId("industrie", m) && m == game::MapId::Industriebezirk);
    CHECK(!game::parseMapId("hafenviertel", m));
    CHECK(!game::parseMapId("", m));
    // districts are calm, the countryside has hostiles and no townsfolk
    CHECK_EQ(game::mapInfo(game::MapId::Innenstadt).hostileGroups, 0);
    CHECK(game::mapInfo(game::MapId::Aussenbezirk).hostileGroups > 0);
    CHECK(game::mapInfo(game::MapId::Aussenbezirk).townsfolk == 0.0f);
    CHECK(game::mapInfo(game::MapId::Aussenbezirk).kind == game::MapKind::Nature);
}

TEST("Karten: Aufzuege sind in beide Richtungen gepaart, jede Karte ist erreichbar") {
    int links = 0;
    std::array<bool, game::MAP_COUNT> reached{};
    reached[size_t(game::MapId::Innenstadt)] = true;
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        const game::MapPlan& m = plan(mapAt(i));
        CHECK(!m.elevators.empty());
        for (size_t k = 0; k < m.elevators.size(); ++k) {
            const game::ElevatorSite& e = m.elevators[k];
            if (e.kind != game::ElevatorSite::Kind::MapLift) continue;
            ++links;
            CHECK(e.to != m.id && e.to != game::MapId::Count);
            const game::MapPlan& o = plan(e.to);
            CHECK(e.toElevator >= 0 && e.toElevator < int(o.elevators.size()));
            const game::ElevatorSite& back = o.elevators[size_t(e.toElevator)];
            CHECK(back.kind == game::ElevatorSite::Kind::MapLift);
            CHECK(back.to == m.id);
            CHECK_EQ(back.toElevator, int(k));
            CHECK(e.label == game::mapInfo(e.to).name);
            reached[size_t(e.to)] = true;
        }
    }
    CHECK_EQ(links, int(game::mapLinks().size()) * 2);
    for (bool r : reached) CHECK(r);
    // only the Industriebezirk has the raid lift
    CHECK(plan(game::MapId::Industriebezirk).undercityLift() >= 0);
    CHECK_EQ(plan(game::MapId::Innenstadt).undercityLift(), -1);
    CHECK_EQ(plan(game::MapId::Aussenbezirk).undercityLift(), -1);
    const game::MapPlan& ind = plan(game::MapId::Industriebezirk);
    CHECK(ind.elevators[size_t(ind.undercityLift())].label == game::UNDERCITY_DESTINATION);
}

TEST("Karten: Ankunftspunkte und Spawn liegen begehbar in den Grenzen, Aufzuege im Gelaende") {
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        const game::MapPlan& m = plan(mapAt(i));
        std::vector<Vec2> points{m.spawn};
        for (const game::ElevatorSite& e : m.elevators) {
            CHECK(m.inBounds(e.pos.x, e.pos.y, 1.0f));
            CHECK(!m.city.blocked(e.pos.x, e.pos.y, game::ELEVATOR_RADIUS - 0.5f));  // no house in the headframe
            CHECK(length(e.arrival - e.pos) > game::ELEVATOR_RADIUS + 0.5f && length(e.arrival - e.pos) < game::ELEVATOR_REACH);
            points.push_back(e.arrival);
        }
        for (Vec2 p : points) {
            CHECK(m.inBounds(p.x, p.y, 2.0f));
            CHECK(!m.city.blocked(p.x, p.y, 0.6f));
            CHECK(m.city.reachable(p.x, p.y));
            CHECK(m.hf.height(p.x, p.y) > 2.0f);  // dry
            CHECK(m.hf.normal(p.x, p.y, 1.0f, 6).y > 0.85f);
        }
        // the lifts are where the party can walk to: each arrival is reachable from the spawn's flood fill
        // (districts) and its headframe is free of the vegetation (clear rect)
        for (const game::ElevatorSite& e : m.elevators) {
            bool cleared = false;
            for (const game::Rect& r : m.vegetationClear) cleared = cleared || r.contains(e.pos.x, e.pos.y);
            CHECK(cleared);
        }
    }
}

TEST("Karten: Plaene sind deterministisch") {
    for (int i = 0; i < game::MAP_COUNT; ++i) {
        const game::MapPlan a = game::planMap(mapAt(i), SEED);
        const game::MapPlan& b = plan(mapAt(i));
        CHECK_EQ(a.hf.seed, b.hf.seed);
        CHECK_NEAR(a.hf.plateau.height, b.hf.plateau.height, 1e-6);
        CHECK_EQ(a.city.buildings.size(), b.city.buildings.size());
        CHECK_EQ(a.city.props.size(), b.city.props.size());
        CHECK_EQ(a.lights.size(), b.lights.size());
        CHECK_EQ(a.elevators.size(), b.elevators.size());
        for (size_t k = 0; k < a.elevators.size() && k < b.elevators.size(); ++k) {
            CHECK_NEAR(a.elevators[k].pos.x, b.elevators[k].pos.x, 1e-5);
            CHECK_NEAR(a.elevators[k].pos.y, b.elevators[k].pos.y, 1e-5);
        }
        CHECK_NEAR(a.bounds.x0, b.bounds.x0, 1e-5);
        CHECK_NEAR(a.bounds.z1, b.bounds.z1, 1e-5);
    }
    // another world seed gives other ground
    CHECK(game::planMap(game::MapId::Innenstadt, SEED + 1).hf.seed != plan(game::MapId::Innenstadt).hf.seed);
    // the districts differ: the Innenstadt has no factories, the Industriebezirk does
    auto factories = [](const game::MapPlan& m) {
        int n = 0;
        for (const game::CityBuilding& b : m.city.buildings) n += b.kind == game::BuildingKind::Factory;
        return n;
    };
    CHECK_EQ(factories(plan(game::MapId::Innenstadt)), 0);
    CHECK(factories(plan(game::MapId::Industriebezirk)) > 0);
}

TEST("Karten: Bezirke sind ummauert, die Stadtmauer schliesst die Tore") {
    for (game::MapId id : {game::MapId::Innenstadt, game::MapId::Industriebezirk}) {
        const game::MapPlan& m = plan(id);
        for (const game::CityGate& g : m.city.gates) CHECK(m.city.blocked(g.pos.x, g.pos.y));
        CHECK(m.bounds.x0 >= m.city.bounds.x0 && m.bounds.x1 <= m.city.bounds.x1);
    }
    // the countryside ends in a dense forest belt: spruce density near 1 beyond the edge, as in the open before
    const game::MapPlan& n = plan(game::MapId::Aussenbezirk);
    Heightfield hf = n.hf;
    const auto rules = game::mapPlacementRules(n, hf);
    const Vec2 out{n.bounds.x1 + 10.0f, n.bounds.center().y};
    for (const PlacementRule& r : rules)
        if (r.type == game::VT_SPRUCE) {
            const float y = std::max(hf.height(out.x, out.y), 10.0f);
            CHECK(r.density(out.x, out.y, y, {0, 1, 0}, 1) > 0.5f);
        }
}

TEST("Karten: Die Grenze haelt die Gruppe auf der Karte") {
    MapFixture f(game::MapId::Aussenbezirk);
    const game::MapPlan& m = plan(game::MapId::Aussenbezirk);
    game::Actor& p = f.sim->player();
    // walk east towards the edge for a long while: the player stops at the bound
    p.anim.pos = {m.bounds.x1 - 6.0f, 0, m.spawn.y};
    p.anim.pos.y = f.hf.height(p.anim.pos.x, p.anim.pos.z);
    game::PlayerInput in;
    in.move = {1, 0};
    f.step(4.0f, in);
    CHECK(m.inBounds(p.anim.pos.x, p.anim.pos.z));
    // nobody spawns outside
    for (const game::Actor& a : f.sim->actors()) CHECK(m.inBounds(a.anim.pos.x, a.anim.pos.z));
}

TEST("Karten: Wechsel behaelt die Gruppe und entfernt die Akteure der alten Karte") {
    MapFixture f(game::MapId::Aussenbezirk);
    std::vector<int> party;
    int hostiles = 0;
    for (const game::Actor& a : f.sim->actors()) {
        if (a.slot >= 0 && a.faction == game::Faction::Player) party.push_back(a.id);
        hostiles += a.faction == game::Faction::Hostile;
    }
    CHECK_EQ(int(party.size()), game::PARTY_SIZE);
    CHECK(hostiles > 0);  // the countryside has roaming groups
    const int guard = f.sim->addExternal("Waechter", plan(game::MapId::Aussenbezirk).spawn, 100, 1);
    // ride the farmstead lift into the Innenstadt
    const game::ElevatorSite& lift = plan(game::MapId::Aussenbezirk).elevators[0];
    f.go(lift.to, lift.toElevator);
    const game::MapPlan& inn = plan(game::MapId::Innenstadt);
    CHECK(f.sim->map() == &inn);
    CHECK(f.sim->find(guard) == nullptr);
    CHECK_EQ(f.sim->actors().size(), party.size());
    for (int id : party) {
        const game::Actor* a = f.sim->find(id);
        CHECK(a != nullptr);
        if (!a) continue;
        CHECK(inn.inBounds(a->anim.pos.x, a->anim.pos.z));
        CHECK(length(Vec2{a->anim.pos.x, a->anim.pos.z} - inn.elevators[size_t(lift.toElevator)].arrival) < 5.0f);
    }
    CHECK_EQ(f.sim->party().members(), int(party.size()));
    CHECK(f.sim->telegraphs().empty() && f.sim->projectiles().empty());
    // calm district: nobody hostile arrives later either, the party can walk
    const Vec3 before = f.sim->player().anim.pos;
    game::PlayerInput in;
    const float yaw = inn.elevators[size_t(lift.toElevator)].yaw;
    in.move = {std::sin(yaw), std::cos(yaw)};
    f.step(1.0f, in);
    CHECK(length(Vec2{f.sim->player().anim.pos.x - before.x, f.sim->player().anim.pos.z - before.z}) > 2.0f);
    f.step(30.0f);
    for (const game::Actor& a : f.sim->actors()) CHECK(a.faction != game::Faction::Hostile);
    // and back out: the countryside's groups spawn again around the arrival
    f.go(game::MapId::Aussenbezirk, 0);
    int back = 0;
    for (const game::Actor& a : f.sim->actors()) back += a.faction == game::Faction::Hostile;
    CHECK(back > 0);
}

TEST("Karten: Die Lifte stehen im Weg, der Aufzug ist nur nahe dem Tor nutzbar") {
    MapFixture f(game::MapId::Innenstadt);
    const game::MapPlan& m = plan(game::MapId::Innenstadt);
    const game::ElevatorSite& e = m.elevators[0];
    game::Actor& p = f.sim->player();
    p.anim.pos = {e.arrival.x, f.hf.height(e.arrival.x, e.arrival.y), e.arrival.y};
    CHECK_EQ(f.sim->nearElevator(), 0);
    // walking into the headframe: blocked by the lift
    game::PlayerInput in;
    in.move = normalize(e.pos - e.arrival);
    f.step(2.0f, in);
    CHECK(length(Vec2{p.anim.pos.x, p.anim.pos.z} - e.pos) > game::ELEVATOR_RADIUS);
    // far away: no lift
    p.anim.pos = {m.spawn.x, f.hf.height(m.spawn.x, m.spawn.y), m.spawn.y};
    CHECK_EQ(f.sim->nearElevator(), -1);
    CHECK(!f.sim->nearPortal());  // no Undercity below the Innenstadt
}

TEST("Karten: Der Raid startet am Lift im Industriebezirk") {
    const game::MapPlan& ind = plan(game::MapId::Industriebezirk);
    const game::DungeonLayout d = game::planUndercity(ind, SEED);
    const game::ElevatorSite& lift = ind.elevators[size_t(ind.undercityLift())];
    CHECK_NEAR(d.portal.x, lift.pos.x, 1e-4);
    CHECK_NEAR(d.portal.y, lift.pos.y, 1e-4);
    // the same works as before the maps existed (the original city plan's pumping-station yard)
    Heightfield hf;
    hf.seed = SEED;
    const game::CitySite old = game::cityDungeonSite(game::planCity(hf, SEED ^ 0xc17du));
    CHECK_NEAR(old.pos.x, lift.pos.x, 1e-4);
    CHECK_NEAR(old.pos.y, lift.pos.y, 1e-4);

    // arrive in the Industriebezirk by lift from the Innenstadt, walk to the raid lift and press E
    MapFixture f(game::MapId::Innenstadt);
    const game::ElevatorSite& north = plan(game::MapId::Innenstadt).elevators[0];
    CHECK(north.to == game::MapId::Industriebezirk);
    f.go(north.to, north.toElevator);
    CHECK(!f.sim->run().active);
    game::Actor& p = f.sim->player();
    p.anim.pos = {lift.arrival.x, f.hf.height(lift.arrival.x, lift.arrival.y), lift.arrival.y};
    CHECK(f.sim->nearPortal());
    CHECK_EQ(f.sim->nearElevator(), -1);  // the raid lift is the dungeon entrance, not a map lift
    game::PlayerInput in;
    in.interact = true;
    f.sim->update(1.0f / 60.0f, in);
    CHECK(f.sim->run().active);
    CHECK(f.sim->ground().dungeon == f.sim->dungeon());
    // leaving the run puts the party back at the lift in the Industriebezirk
    f.sim->leaveInstance();
    CHECK(!f.sim->run().active);
    CHECK(length(Vec2{p.anim.pos.x, p.anim.pos.z} - lift.pos) < game::ELEVATOR_REACH + 1.0f);
}

TEST("Karten: Aufzugsfahrt - Tor zu, Abblende, ein Ladeschritt, Ankunft, Tor auf") {
    game::Travel t;
    CHECK(!t.active());
    CHECK(t.start(game::MapId::Innenstadt, 0, game::MapId::Industriebezirk, 0));
    CHECK(!t.start(game::MapId::Innenstadt, 1, game::MapId::Aussenbezirk, 0));  // one ride at a time
    CHECK(t.phase() == game::Travel::Phase::Closing);
    CHECK_NEAR(t.fade(), 0.0, 1e-6);
    int swaps = 0;
    float maxFade = 0, minCage = 0;
    for (int i = 0; i < 600 && t.active(); ++i) {
        t.update(1.0f / 60.0f);
        maxFade = std::max(maxFade, t.fade());
        minCage = std::min(minCage, t.cageOffset());
        if (t.swapNow()) {
            ++swaps;
            CHECK_NEAR(t.fade(), 1.0, 1e-6);  // the switch happens behind full black
            CHECK_NEAR(t.gate(), 1.0, 1e-6);
            CHECK_EQ(t.elevator(), 0);
            t.loaded();
        }
    }
    CHECK(!t.active());
    CHECK_EQ(swaps, 1);
    CHECK_NEAR(maxFade, 1.0, 1e-6);
    CHECK(minCage < -1.0f);
    CHECK_NEAR(t.gate(), 0.0, 1e-6);
    CHECK_NEAR(t.inCage(), 0.0, 1e-6);
    // the ride takes a few seconds, not more
    const float total = game::Travel::CLOSE_TIME + game::Travel::DESCEND_TIME + game::Travel::ARRIVE_TIME + game::Travel::OPEN_TIME;
    CHECK(total > 2.5f && total < 6.0f);
}
