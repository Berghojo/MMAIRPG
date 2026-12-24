#include <algorithm>
#include <memory>
#include <set>
#include <string>

#include "game/content/asset_paths.hpp"
#include "game/content/authored_map.hpp"
#include "game/content/district_defs.hpp"
#include "game/sim/combat_net.hpp"
#include "game/sim/district_world.hpp"
#include "game/sim/sector_collision.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;
using game::DistrictPhase;
using game::EncounterOutcome;
using game::MapId;
using game::StructureState;

namespace {

constexpr float TICK = 1.0f / 60.0f;
constexpr float HOUR = 3600.0f;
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

    explicit Arena(MapId id = HERE, int party = 1) : world(shippedDistricts(), 5) {
        CHECK(game::loadAuthoredMap(id, 1337, plan, data));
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
        sectors.refresh(data.collision, data.scene, world, plan.id, plan.spawnY);
        sim->update(TICK, input);
        for (const auto& n : sim->notices()) notices.push_back(n);
    }
    void run(float seconds) {
        for (int i = 0; i < int(seconds / TICK); ++i) step();
    }
    void stand(Vec2 at) {
        game::Actor& p = sim->player();
        const Vec2 spot = sim->findSpawn(at.x, at.y);
        p.anim.pos = {spot.x, sim->floorAt(spot), spot.y};
        p.anim.velocity = {0, 0};
    }
    void startEncounter() {
        world.enterPhase(plan.id, DistrictPhase::Encounter);
        stand(def().heart);
        run(4.0f);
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
    const float limits[game::DISTRICT_PHASES][2] = {{180, 360}, {5, 10}, {15, 25}, {15, 30}, {45, 90}, {15, 30}};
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
            for (const game::StructureStatus& s : world.status(HERE).structures) CHECK(s.state() != StructureState::Intact);
        }
        if (phase == DistrictPhase::Restored)
            for (const game::StructureStatus& s : world.status(HERE).structures) CHECK(s.state() == StructureState::Restored);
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
        CHECK_NEAR(coarse.status(def.map).remaining(), fine.status(def.map).remaining(), 90.0f);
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
    CHECK(!world.repair(HERE, 0, 0.5f));
    world.enterPhase(HERE, DistrictPhase::Reconstruction);
    std::set<int> stages;
    while (world.status(HERE).structures[0].rebuilding) {
        stages.insert(world.status(HERE).structures[0].buildStage());
        world.repair(HERE, 0, 0.05f);
    }
    CHECK(stages.size() == 3);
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
            if (world == &helped && int(seconds[k]) % 600 == 300) world->apply(HERE, delivery);
            world->advance(1.0f);
            seconds[k] += 1;
        }
        ++k;
    }
    CHECK(seconds[0] >= 45 * 60 - 5);
    CHECK(seconds[1] < seconds[0] * 0.6f);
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
        for (const game::ColossalPartDef& p : district.colossus.parts) {
            const Vec2 spot = arena.sim->findSpawn(p.at.x, p.at.y);
            const bool reachable = length(spot - p.at) <= 1.5f && std::abs(arena.sim->floorAt(p.at) - heart) < 1.6f;
            if (!reachable) std::cout << "        " << game::mapInfo(district.map).key << "/" << p.id << "\n";
            misplaced += reachable ? 0 : 1;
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
            for (const game::Consequence* c : {&e.success, &e.failure}) {
                for (const auto& f : c->flags) produced.insert(f.first);
                for (const auto& [id, share] : c->repair) CHECK(id == "*" || def.structure(id) >= 0);
                for (const auto& [id, amount] : c->damage) CHECK(id == "*" || def.structure(id) >= 0);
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
        for (const game::WorldEvent& e : arena.sim->worldEvents())
            if (!e.engaged) CHECK((game::eventCatalog().events[size_t(e.def)].phases & game::phaseBit(arena.status().phase)) != 0);
    }
}

TEST("Koloss: er erscheint mit seinen Bauteilen und ist hinter den Schilden kaum verwundbar") {
    Arena arena;
    arena.startEncounter();
    const game::ColossalFight& fight = arena.sim->colossus();
    const game::Actor* boss = arena.sim->find(fight.body);
    CHECK(boss != nullptr);
    CHECK(boss->anim.scale >= 8.0f);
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
    arena.run(1.5f);
    CHECK(!arena.sim->colossusGuarded());
    CHECK(!arena.sim->colossus().shards.empty());
    arena.run(15.0f);
    CHECK(!arena.sim->colossusGuarded());
    float reform = 0;
    for (const auto& p : arena.def().colossus.parts)
        if (p.role == game::PartRole::Shield) reform = std::max(reform, p.reform);
    for (int s = 0; s < int(reform) + 5 && !arena.sim->colossusGuarded(); ++s) arena.run(1.0f);
    CHECK(arena.sim->colossusGuarded());
}

TEST("Koloss: ein Geraet unterbricht das Ritual und macht ihn verwundbar") {
    Arena arena;
    arena.startEncounter();
    const auto& parts = arena.def().colossus.parts;
    const auto device = std::find_if(parts.begin(), parts.end(), [](const auto& p) { return p.role == game::PartRole::Device; });
    CHECK(device != parts.end());
    for (int s = 0; s < 90 && arena.sim->colossus().channel <= 0; ++s) arena.run(1.0f);
    CHECK(arena.sim->colossus().channel > 0);
    arena.stand(device->at);
    game::PlayerInput use;
    use.interact = true;
    arena.step(use);
    CHECK(arena.sim->colossus().channel <= 0);
    CHECK(arena.sim->colossus().stagger > 0);
}

TEST("Koloss: ein unbehelligtes Ritual treibt die Verderbnis voran") {
    Arena arena;
    arena.startEncounter();
    arena.run(75.0f);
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
    CHECK(arena.status().outcome == EncounterOutcome::Won);
    CHECK(arena.noticed(game::RewardNotice::DistrictWon));
    CHECK(arena.sim->progress().coins >= coins + arena.def().victory.coins);
    CHECK(arena.sim->districtReward().has_value());
    arena.run(9.0f);
    CHECK(arena.sim->colossus().body == 0);
    for (const game::Actor& a : arena.sim->actors()) CHECK(a.colossal == game::NOT_COLOSSAL);
}

TEST("Koloss: volle Verderbnis heisst Niederlage, der Bezirk wird staerker zerstoert") {
    Arena arena;
    arena.startEncounter();
    arena.world.credit(HERE, "Held", game::ContributionKind::Damage, 20);
    arena.world.encounter(HERE).pressure = 0.9999f;
    arena.run(3.0f);
    CHECK(arena.status().outcome == EncounterOutcome::Lost);
    CHECK(arena.status().phase == DistrictPhase::Aftermath);
    CHECK(arena.noticed(game::RewardNotice::DistrictLost));
    for (const game::StructureStatus& s : arena.status().structures) CHECK(s.integrity < 1.0f);
}

TEST("Koloss: laeuft die Zeit ab, gilt der Kampf als verloren") {
    Arena arena;
    arena.startEncounter();
    arena.world.credit(HERE, "Held", game::ContributionKind::Damage, 20);
    arena.world.advance(26 * 60);
    CHECK(arena.status().outcome == EncounterOutcome::Lost);
    arena.run(1.0f);
    CHECK(!arena.sim->colossusFights());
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

TEST("Koloss: der Zustand bleibt beim Verlassen und Wiederkommen erhalten") {
    Arena arena;
    arena.startEncounter();
    arena.sim->find(arena.sim->colossus().body)->hp *= 0.8f;
    arena.run(0.1f);
    const float health = arena.status().encounter.health;
    arena.sim->changeMap(&arena.plan, nullptr, arena.plan.spawn, 0, arena.plan.spawnY);
    CHECK(arena.sim->colossus().body == 0);
    arena.stand(arena.def().heart);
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

TEST("Koloss: ein Titan ueberragt die Stadt und walzt auf seinem Weg die Haeuser nieder") {
    constexpr float TALLEST_HERO = 2.0f, MODEL_HEIGHT = 1.7f;
    for (const game::DistrictDef& district : shippedDistricts().districts) {
        if (district.colossus.enemy < 0) continue;
        CHECK(district.colossus.scale * MODEL_HEIGHT - district.colossus.sink > 15.0f * TALLEST_HERO);
        if (district.colossus.anchors.size() < 2) continue;
        Arena arena(district.map);
        arena.startEncounter();
        auto ruins = [&] {
            const auto& all = arena.status().structures;
            int fallen = 0;
            for (size_t i = 0; i < all.size(); ++i) fallen += district.structures[i].house() && all[i].integrity <= 0 ? 1 : 0;
            return fallen;
        };
        const int before = ruins();
        for (const float share : {0.6f, 0.2f}) {
            game::Actor* boss = arena.sim->find(arena.sim->colossus().body);
            boss->hp = boss->maxHp * share;
            arena.run(1.0f);
            for (int i = 0; i < 60 && arena.sim->colossusWades(); ++i) arena.run(1.0f);
            CHECK(!arena.sim->colossusWades());
        }
        std::cout << "        " << game::mapInfo(district.map).key << ": " << before << " beim Aufstieg, " << ruins() << " danach\n";
        CHECK(length(arena.sim->colossus().at - district.colossus.anchors.back()) < 0.1f);
        CHECK(district.map == MapId::Aussenbezirk || ruins() >= 1);
    }
}

void partyFellsColossus(MapId map) {
    Arena arena(map, 5);
    arena.startEncounter();
    float fought = 0;
    while (arena.sim->colossusFights() && fought < 25 * 60) {
        arena.step(arena.sim->botIntent(arena.sim->player(), TICK));
        fought += TICK;
    }
    std::cout << "        " << game::mapInfo(map).key << ": " << int(fought) << " s, Leben " << arena.status().encounter.health << ", " << arena.def().colossus.meter << " " << arena.status().encounter.pressure << "\n";
    CHECK(arena.status().outcome == EncounterOutcome::Won);
    CHECK(fought > 240);
}

TEST("Koloss: eine volle Gruppe besiegt ihn in der Innenstadt") { partyFellsColossus(MapId::Innenstadt); }
TEST("Koloss: eine volle Gruppe besiegt ihn im Industriebezirk") { partyFellsColossus(MapId::Industriebezirk); }
TEST("Koloss: eine volle Gruppe besiegt ihn im Hafenviertel") { partyFellsColossus(MapId::Hafenviertel); }
TEST("Koloss: eine volle Gruppe besiegt ihn in der Tiefe") { partyFellsColossus(MapId::DieTiefe); }
TEST("Koloss: eine volle Gruppe besiegt ihn im Wissenschaftsbezirk") { partyFellsColossus(MapId::Wissenschaftsbezirk); }
TEST("Koloss: eine volle Gruppe besiegt ihn im Aussenbezirk") { partyFellsColossus(MapId::Aussenbezirk); }
TEST("Koloss: eine volle Gruppe besiegt ihn in Atoxic") { partyFellsColossus(MapId::Atoxic); }
