#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

#include "engine/core/json.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/content/titan_figure.hpp"
#include "game/content/titan_effects.hpp"
#include "game/content/titan_entrance.hpp"
#include "game/sim/district_world.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/shared_map.hpp"
#include "tests/test.hpp"

using namespace mm;
using game::ColossalPattern;

namespace {
constexpr float TICK = 1.0f / 60.0f;

const game::DistrictCatalog& districts() {
    static const game::DistrictCatalog catalog = [] {
        std::vector<std::string> problems;
        game::DistrictCatalog loaded = game::loadDistrictCatalog(game::resolveAssetDir("districts"), game::enemyCatalog(), problems);
        CHECK(problems.empty());
        return loaded;
    }();
    return catalog;
}

template <typename Visit>
void eachTitan(Visit&& visit) {
    int seen = 0;
    for (int m = 0; m < game::MAP_COUNT; ++m)
        if (const game::DistrictDef* def = districts().of(game::MapId(m))) visit(def->colossus), ++seen;
    CHECK_EQ(seen, 7);
}

void expectNone(const std::vector<std::string>& problems) {
    for (const std::string& problem : problems) std::printf("        %s\n", problem.c_str());
    CHECK(problems.empty());
}

bool lasts(const game::ColossalAttackDef& attack) { return attack.pattern == ColossalPattern::Zones || attack.pattern == ColossalPattern::Beams || (attack.pattern == ColossalPattern::Lanes && attack.seconds > 0); }

std::vector<EffectShape> shapesOf(const std::vector<game::EffectLayer>& layers, const game::TitanLook& look, const game::StrikeArea& area, float age) {
    std::vector<EffectShape> shapes;
    for (const game::EffectLayer& layer : layers) {
        std::vector<game::StrikeSpot> spots;
        const int items = game::itemsOf(layer, area);
        for (int i = 0; i < items; ++i) spots.push_back(game::spotOf(layer, area, i, items));
        game::LayerMoment now;
        now.age = age;
        game::appendLayer(layer, look, spots.data(), items, game::unitOf(layer, area), now, shapes);
    }
    return shapes;
}

game::TitanEntrance entranceFrom(const std::string& text, std::vector<std::string>& problems) {
    JsonVal root;
    CHECK(parseJson(text, root));
    return game::readTitanEntrance(root, "probe", districts().of(game::MapId::Innenstadt)->colossus, Element::Shadow, problems);
}
}

TEST("Titaneffekte: jeder Angriff jedes Titanen hat ein eigenes Bild, das zu seiner Art passt") {
    eachTitan([](const game::ColossalDef& titan) {
        std::vector<std::string> problems;
        const game::TitanLook look = game::loadTitanLook(game::resolveAssetDir("effects/titans"), titan, problems);
        expectNone(problems);
        for (const game::ColossalAttackDef& attack : titan.attacks) {
            const game::StrikeLook* strike = look.find(attack.id);
            if (!strike) std::printf("        %s.%s hat kein Bild\n", titan.id.c_str(), attack.id.c_str());
            CHECK(strike != nullptr);
            if (!strike) continue;
            if (attack.pattern == ColossalPattern::Summon) CHECK(!strike->gather.empty());
            else if (lasts(attack)) CHECK(!strike->standing.empty());
            else CHECK(!strike->impact.empty());
            if (!strike->carrier.model.empty()) CHECK(std::filesystem::exists(game::resolveAssetDir("models") + "/" + strike->carrier.model + ".glb"));
        }
    });
}

TEST("Titaneffekte: Einschlaege zeichnen etwas, bleiben endlich und vergehen") {
    eachTitan([](const game::ColossalDef& titan) {
        std::vector<std::string> problems;
        const game::TitanLook look = game::loadTitanLook(game::resolveAssetDir("effects/titans"), titan, problems);
        for (const game::StrikeLook& strike : look.strikes) {
            if (strike.impact.empty()) continue;
            game::StrikeArea area;
            area.radius = 9;
            size_t most = 0;
            const float last = game::lastingSeconds(strike.impact);
            for (float age = 0.02f; age < last; age += 0.1f) {
                const std::vector<EffectShape> shapes = shapesOf(strike.impact, look, area, age);
                most = std::max(most, shapes.size());
            }
            CHECK(most > 0);
            CHECK(most < 220);
            CHECK(last < 30.0f);
            CHECK(shapesOf(strike.impact, look, area, last + 0.1f).empty());
        }
    });
}

TEST("Gegnereffekte: jede Fraktion hat Bilder fuer Kreis, Ring und Kegel, die vergehen") {
    const std::vector<std::string> factions{"ashcoil", "blacksteam", "chronophage", "mirebound", "rustjack", "skybrass"};
    for (const std::string& faction : factions) {
        std::vector<std::string> problems;
        const game::TitanLook look = game::loadFoeLook(game::resolveAssetDir("effects/enemies"), faction, problems);
        expectNone(problems);
        for (const char* shape : game::FOE_STRIKES) {
            const game::StrikeLook* strike = look.find(shape);
            CHECK(strike != nullptr);
            if (!strike) continue;
            CHECK(!strike->gather.empty());
            game::StrikeArea area;
            area.radius = 3;
            CHECK(!shapesOf(strike->impact, look, area, 0.2f).empty());
            CHECK(shapesOf(strike->impact, look, area, game::lastingSeconds(strike->impact) + 0.1f).empty());
        }
    }
}

TEST("Titaneffekte: brennender Rauch treibt nach aussen") {
    game::EffectLayer cloud;
    cloud.kind = EffectKind::Smoke, cloud.place = game::LayerPlace::Circle, cloud.count = 6, cloud.heat = 0.8f, cloud.drift = 0.5f;
    cloud.size = {0.3f, 0.6f};
    game::StrikeArea area;
    const std::vector<EffectShape> early = shapesOf({cloud}, {}, area, 0.1f), late = shapesOf({cloud}, {}, area, 0.9f);
    CHECK_EQ(early.size(), late.size());
    for (size_t k = 0; k < std::min(early.size(), late.size()); ++k) {
        CHECK_NEAR(early[k].span, -0.8f, 1e-4f);
        CHECK(length(Vec2{late[k].pos.x, late[k].pos.z}) > length(Vec2{early[k].pos.x, early[k].pos.z}) + 0.5f);
    }
}

TEST("Titaneffekte: ein Geschoss kommt genau im Augenblick des Einschlags an") {
    const Vec3 from{10, 60, -20}, to{-14, 2, 31};
    for (const game::CarrierWay way : {game::CarrierWay::Falls, game::CarrierWay::Thrown}) {
        game::StrikeCarrier carrier;
        carrier.way = way;
        CHECK(length(game::carrierAt(carrier, from, to, 0.0f) - to) < 0.01f);
        CHECK(length(game::carrierAt(carrier, from, to, carrier.lead) - to) > 30.0f);
    }
}

TEST("Titaneffekte: ein Luftschiff steht beim Einschlag ueber dem Ziel und fliegt weiter") {
    const Vec3 to{-14, 2, 31};
    game::StrikeCarrier ship;
    ship.way = game::CarrierWay::Passes, ship.height = 44, ship.lead = 3, ship.speed = 30;
    CHECK(length(game::carrierAt(ship, {}, to, 0.0f) - (to + Vec3{0, 44, 0})) < 0.01f);
    CHECK_NEAR(length(game::carrierAt(ship, {}, to, 2.0f) - game::carrierAt(ship, {}, to, -2.0f)), 120.0f, 0.1f);
    CHECK_NEAR(game::shownShare(ship, 0.0f), 1.0f, 1e-4f);
    CHECK_NEAR(game::shownShare(ship, ship.lead), 0.0f, 1e-4f);
    CHECK_NEAR(game::shownShare(ship, -game::lingersFor(ship)), 0.0f, 1e-4f);
}

TEST("Titaneffekte: ein Doppelgaenger steht am Ziel und verblasst nach seinem Schlag") {
    const Vec3 to{5, 1, 9};
    game::StrikeCarrier twin;
    twin.way = game::CarrierWay::Doubles, twin.lead = 2;
    CHECK(length(game::carrierAt(twin, {90, 90, 90}, to, 1.0f) - to) < 0.01f);
    CHECK(game::shownShare(twin, 1.0f) > 0.9f);
    CHECK(game::shownShare(twin, -0.6f) > game::shownShare(twin, -1.0f));
    CHECK_NEAR(game::shownShare(twin, -game::DOUBLE_LINGERS), 0.0f, 1e-4f);
}

TEST("Titanflaechen: eine gewundene Bahn trifft genau auf ihrem Lauf") {
    game::Telegraph lane;
    lane.shape = game::Telegraph::Lane;
    lane.radius = 50, lane.inner = 6, lane.width = 4, lane.bend = 6, lane.yaw = 0.6f;
    const Vec2 axis{std::sin(lane.yaw), std::cos(lane.yaw)}, side{axis.y, -axis.x};
    const auto at = [&](float along, float beside) { return axis * along + side * (laneSway(along, lane.inner, lane.bend) + beside); };
    for (float along = 7; along < 49; along += 3) {
        CHECK(lane.contains(at(along, 0)));
        CHECK(lane.contains(at(along, 3.9f)));
        CHECK(!lane.contains(at(along, 4.1f)));
        CHECK(!lane.contains(at(along, -4.1f)));
    }
    CHECK(!lane.contains(at(5.5f, 0)));
    CHECK(!lane.contains(at(50.5f, 0)));
}

TEST("Titanflaechen: das Rad laesst in jeder Runde Luecken, die zweite Runde trifft genau sie") {
    const auto card = [](int round, int k) {
        game::Telegraph t;
        t.shape = game::Telegraph::Cone;
        t.radius = 46, t.inner = 8, t.halfAngle = 0.25f * 2 * PI / 8;
        t.yaw = 2 * PI / 8 * (float(k) + 0.5f * float(round));
        return t;
    };
    for (int step = 0; step < 64; ++step) {
        const float angle = (float(step) + 0.5f) / 64.0f * 2 * PI;
        const Vec2 at{std::sin(angle) * 25, std::cos(angle) * 25};
        int hits[2] = {0, 0};
        for (int round = 0; round < 2; ++round)
            for (int k = 0; k < 8; ++k) hits[round] += card(round, k).contains(at) ? 1 : 0;
        CHECK_EQ(hits[0] + hits[1], 1);
    }
}

TEST("Titaneffekte: Wurzeln brechen schnell hervor und sinken wieder ein") {
    CHECK_NEAR(game::grownShare(0.0f, 4.0f), 0.0f, 1e-4f);
    CHECK_NEAR(game::grownShare(1.0f, 4.0f), 1.0f, 1e-4f);
    CHECK_NEAR(game::grownShare(4.0f, 4.0f), 0.0f, 1e-4f);
}

TEST("Titanfigur: ein Doppelgaenger zeigt nur, was an seinem Koerperteil haengt") {
    std::vector<game::FigurePiece> figure(4);
    figure[0].id = "sockel", figure[1].id = "leib", figure[2].id = "kopf", figure[3].id = "ring";
    figure[1].parent = 0, figure[2].parent = 1, figure[3].parent = 0;
    CHECK(game::hangsOn(figure, 1, "leib"));
    CHECK(game::hangsOn(figure, 2, "leib"));
    CHECK(!game::hangsOn(figure, 0, "leib"));
    CHECK(!game::hangsOn(figure, 3, "leib"));
}

TEST("Titanfigur: freie Saeume bleiben hinter der Bewegung zurueck und kommen wieder zur Ruhe") {
    game::HemTrail hem;
    Vec3 at;
    for (int k = 0; k < 30; ++k) hem.follow(at, 1.0f / 60.0f);
    CHECK(length(hem.drift()) < 1e-3f);
    for (int k = 0; k < 40; ++k) at.x += 0.25f, hem.follow(at, 1.0f / 60.0f);
    CHECK(hem.drift().x < -0.02f);
    for (int k = 0; k < 600; ++k) hem.follow(at, 1.0f / 60.0f);
    CHECK(length(hem.drift()) < 1e-2f);
}

TEST("Titaneffekte: jeder Einschlag wird einmal gemeldet, abgebrochene und bleibende Flaechen nie") {
    game::StrikeArea hit, stopped, lasting;
    hit.attack = 1, hit.left = 0.01f;
    stopped.attack = 2, stopped.centre = {40, 0}, stopped.left = 1.2f;
    lasting.attack = 3, lasting.centre = {0, 40}, lasting.left = 0.01f, lasting.arming = 1.0f;
    game::StrikeWatch watch;
    CHECK(watch.landed({hit, stopped, lasting}).empty());
    const std::vector<game::StrikeArea> landed = watch.landed({});
    CHECK_EQ(landed.size(), size_t(1));
    if (!landed.empty()) CHECK_EQ(landed.front().attack, 1);
    CHECK(watch.landed({}).empty());
}

TEST("Titanauftritt: jeder Titan hat einen, der die ganze Zeit gefilmt ist und auf dem Boden endet") {
    eachTitan([](const game::ColossalDef& titan) {
        std::vector<std::string> problems;
        const game::TitanEntrance entrance = game::loadTitanEntrance(game::resolveAssetDir("entrances"), titan, Element::Shadow, problems);
        expectNone(problems);
        CHECK(entrance.loaded());
        if (!entrance.loaded()) return;
        CHECK_NEAR(entrance.shots.front().time.from, 0.0f, 1e-4f);
        CHECK_NEAR(entrance.shots.back().time.to, game::COLOSSAL_RISE_SECONDS, 1e-4f);
        CHECK_NEAR(entrance.heightAt(game::COLOSSAL_RISE_SECONDS), 0.0f, 1e-4f);
        CHECK(std::abs(entrance.heightAt(0)) > 20.0f);
        CHECK(entrance.titleShown(entrance.title.from - 0.1f) <= 0);
        CHECK_NEAR(entrance.titleShown(0.5f * (entrance.title.from + entrance.title.to)), 1.0f, 1e-4f);
        CHECK(entrance.title.to <= game::COLOSSAL_RISE_SECONDS);
        CHECK(entrance.moments.size() >= 5);
        for (size_t i = 0; i < entrance.moments.size(); ++i) {
            CHECK(entrance.moments[i].at < game::COLOSSAL_RISE_SECONDS);
            CHECK(entrance.moments[i].sound.has_value());
            if (i > 0) CHECK(entrance.moments[i].at >= entrance.moments[i - 1].at);
        }
    });
}

TEST("Titanauftritt: Hoehe und Kamera laufen innerhalb einer Einstellung ohne Sprung") {
    constexpr float STEP = 1.0f / 60.0f, FASTEST_FALL = 3.6f, FASTEST_CAMERA = 2.0f;
    eachTitan([](const game::ColossalDef& titan) {
        std::vector<std::string> problems;
        const game::TitanEntrance entrance = game::loadTitanEntrance(game::resolveAssetDir("entrances"), titan, Element::Shadow, problems);
        if (!entrance.loaded()) return;
        for (float t = 0; t + STEP < game::COLOSSAL_RISE_SECONDS; t += STEP) {
            CHECK(std::abs(entrance.heightAt(t + STEP) - entrance.heightAt(t)) < FASTEST_FALL);
            const game::EntranceShot &now = entrance.shotAt(t), &next = entrance.shotAt(t + STEP);
            if (&now != &next) continue;
            const game::EntranceView a = game::viewOf(now, t, {}, 0.7f, nullptr), b = game::viewOf(next, t + STEP, {}, 0.7f, nullptr);
            CHECK(length(b.eye - a.eye) < FASTEST_CAMERA);
            CHECK(length(b.target - a.target) < FASTEST_CAMERA);
        }
    });
}

TEST("Titanauftritt: die Kamera sucht sich einen Platz, von dem der Titan zu sehen ist") {
    game::EntranceShot shot;
    shot.time = {0, 4}, shot.angle = {0, 10}, shot.distance = {100, 90}, shot.height = {10, 12}, shot.look = {30, 30}, shot.field = {45, 45};
    const auto open = [](Vec3, Vec3) { return false; };
    const game::EntranceFraming free = game::clearFraming(shot, {}, 0, nullptr, 10, open);
    CHECK_NEAR(free.turn, 0.0f, 1e-5f);
    CHECK_NEAR(free.lift, 0.0f, 1e-5f);
    CHECK_NEAR(free.closeness, 1.0f, 1e-5f);
    const auto houseInFront = [](Vec3 eye, Vec3) { return eye.z > 60.0f && eye.y < 90.0f; };
    const game::EntranceFraming around = game::clearFraming(shot, {}, 0, nullptr, 10, houseInFront);
    for (float t = 0; t <= 4.0f; t += 0.5f) CHECK(!houseInFront(game::viewOf(shot, t, {}, 0, nullptr, around).eye, {}));
}

TEST("Titanauftritt: fehlerhafte Dateien werden mit Fundstelle abgelehnt") {
    const std::string shot = R"({"zeit": [0, 12], "winkel": [0, 0], "abstand": [60, 50], "hoehe": [4, 4], "blick": [30, 30], "bild": [45, 40]})";
    const std::string moment = R"({"zeit": 1, "weite": 20, "klang": "titan_roar"})";
    const auto fileOf = [](const std::string& climb, const std::string& shots, const std::string& moments) {
        return "{\"steigt\": " + climb + ", \"titel\": [9, 12], \"kamera\": [" + shots + "], \"ereignisse\": [" + moments + "]}";
    };
    const auto complaints = [](const std::string& text) {
        std::vector<std::string> problems;
        entranceFrom(text, problems);
        return problems.size();
    };
    CHECK_EQ(complaints(fileOf("[[0, -50], [12, 0]]", shot, moment)), size_t(0));
    CHECK(complaints(fileOf("[[0, -50], [12, 5]]", shot, moment)) > 0);
    CHECK(complaints(fileOf("[[3, -50], [1, 0]]", shot, moment)) > 0);
    CHECK(complaints(fileOf("[[0, -50], [12, 0]]", "", moment)) > 0);
    CHECK(complaints(fileOf("[[0, -50], [12, 0]]", shot, R"({"zeit": 1, "klang": "gibt_es_nicht"})")) > 0);
    CHECK(complaints(fileOf("[[0, -50], [12, 0]]", shot, R"({"zeit": 1, "teil": "gibt_es_nicht"})")) > 0);
}

TEST("Titanauftritt: jeder Titan steht am Ende auf dem Boden, auf dem er erschienen ist") {
    constexpr float UNEVEN = 6.0f;
    for (int m = 0; m < game::MAP_COUNT; ++m) {
        const auto id = game::MapId(m);
        if (!districts().of(id)) continue;
        game::MapPlan plan;
        game::AuthoredMapData data;
        CHECK(mmtest::copyMap(id, plan, data));
        game::DistrictWorld world(districts(), 5);
        game::WorldSim sim(plan.hf, 7, [](float, float, float, std::vector<Collider>&) {});
        sim.setMap(&plan);
        sim.setAuthoredCollision(&data.collision);
        sim.setEnemies(&game::enemyCatalog());
        sim.setDistricts(&world);
        const auto& route = world.def(id)->colossus.route;
        const Vec2 field = route.nodes[size_t(route.start)].field;
        sim.spawnPlayer("Held", sim.findSpawn(field.x, field.y), game::ClassId::Klinge);
        world.enterPhase(id, game::DistrictPhase::Encounter);
        for (float t = 0; t < 6.0f; t += TICK) world.advance(TICK), sim.update(TICK, {});
        const float gap = sim.colossus().footing - sim.floorAt(sim.colossus().at);
        if (std::abs(gap) >= UNEVEN) std::printf("        %s: %.1f m\n", game::mapInfo(id).key, double(gap));
        CHECK(std::abs(gap) < UNEVEN);
    }
}

TEST("Titanauftritt: solange der Titan erscheint, greift er nicht an und ist nicht verwundbar") {
    game::MapPlan plan;
    game::AuthoredMapData data;
    CHECK(mmtest::copyMap(game::MapId::Innenstadt, plan, data));
    game::DistrictWorld world(districts(), 5);
    game::WorldSim sim(plan.hf, 7, [](float, float, float, std::vector<Collider>&) {});
    sim.setMap(&plan);
    sim.setAuthoredCollision(&data.collision);
    sim.setEnemies(&game::enemyCatalog());
    sim.setDistricts(&world);
    const Vec2 field = world.def(plan.id)->colossus.route.nodes[size_t(world.def(plan.id)->colossus.route.start)].field;
    sim.spawnPlayer("Held", sim.findSpawn(field.x, field.y), game::ClassId::Klinge);
    world.enterPhase(plan.id, game::DistrictPhase::Encounter);
    const float health = sim.player().hp;
    float seconds = 0;
    do {
        world.advance(TICK);
        sim.update(TICK, {});
        CHECK(std::none_of(sim.telegraphs().begin(), sim.telegraphs().end(), [](const game::Telegraph& t) { return t.attack >= 0; }));
    } while ((seconds += TICK) < 60.0f && sim.colossus().rising > 0);
    CHECK_NEAR(seconds, game::COLOSSAL_RISE_SECONDS, 0.1f);
    CHECK(sim.player().hp >= health - 0.01f);
    bool attacks = false;
    for (float waited = 0; waited < 20.0f && !attacks; waited += TICK) {
        world.advance(TICK);
        sim.player().hp = sim.player().maxHp;
        sim.update(TICK, {});
        attacks = std::any_of(sim.telegraphs().begin(), sim.telegraphs().end(), [](const game::Telegraph& t) { return t.attack >= 0; });
    }
    CHECK(attacks);
}
