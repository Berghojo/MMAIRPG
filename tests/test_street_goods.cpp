#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <set>

#include "game/content/asset_paths.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/npc_anim.hpp"
#include "game/sim/speech_floor.hpp"
#include "game/sim/street_goods.hpp"
#include "tests/shared_map.hpp"
#include "tests/test.hpp"

using namespace mm;

namespace {
constexpr float TICK = 1.0f / 60, FULL_CIRCLE = 3.2f;
const char* const BARREL = "models/env/kit/any/prop_barrels.glb";

game::StreetGood barrelAt(Vec3 at) {
    game::StreetGood good;
    good.at = at;
    return good;
}

struct RepairTown {
    Heightfield hf;
    std::unique_ptr<game::WorldSim> world;
    game::CityNav nav;
    std::unique_ptr<game::NpcSim> npcs;
    Vec2 spawn;
    std::set<std::string> said;
    std::set<game::NpcTrigger> moments;
    int finished = 0;

    explicit RepairTown(game::ClassId cls = game::ClassId::Klinge) {
        hf.seed = 1;
        world = std::make_unique<game::WorldSim>(hf, 1, [](float, float, float, std::vector<Collider>&) {});
        world->enemyGroupsTarget = 0;
        spawn = world->findSpawn(0, 0);
        world->spawnPlayer("P", spawn, cls);
        nav = game::makeTestTown(spawn - Vec2{50, 50}, 3, 3);
        game::NpcWorld w;
        w.height = [this](float x, float z) { return hf.height(x, z); };
        npcs = std::make_unique<game::NpcSim>(nav, 7, w);
    }
    void step(float seconds) {
        for (int i = 0; i < int(seconds / TICK); ++i) {
            world->update(TICK, {});
            npcs->update(TICK, 11, world.get(), nullptr);
            for (const game::NpcBark& b : npcs->barks()) said.insert(b.text), moments.insert(b.trigger);
            finished += int(npcs->repaired().size());
            if (!npcs->repaired().empty()) npcs->setRepairs({});
        }
    }
};
}

TEST("Strasseninventar: Schlaege zerbrechen nur, was in Reichweite und vor der Waffe steht") {
    game::StreetGoods goods;
    const int ahead = goods.add(barrelAt({0, 0, 2})), behind = goods.add(barrelAt({0, 0, -2})), far = goods.add(barrelAt({0, 0, 9})), above = goods.add(barrelAt({0, 6, 2}));
    for (int blow = 0; blow < 2; ++blow) {
        goods.strike({{0, 0, 0}, {0, 1}, 2.2f, 0.8f, 1});
        goods.update(0.4f);
    }
    CHECK(!goods.all()[size_t(ahead)].whole());
    for (const int spared : {behind, far, above}) CHECK(goods.all()[size_t(spared)].whole());
    CHECK_EQ(goods.broken().size(), size_t(1));
    CHECK_EQ(goods.hits().size(), size_t(2));
    CHECK(!goods.hits()[0].smashed && goods.hits()[1].smashed);
}

TEST("Strasseninventar: ein einzelner Treffer ist nach einer Weile vergessen") {
    game::StreetGoods goods;
    goods.add(barrelAt({0, 0, 1}));
    const game::Blow blow{{0, 0, 0}, {0, 1}, 2, FULL_CIRCLE, 1};
    goods.strike(blow);
    for (int i = 0; i < 60 * 15; ++i) goods.update(TICK);
    goods.strike(blow);
    CHECK(goods.all()[0].whole());
    goods.update(0.5f);
    goods.strike(blow);
    CHECK(!goods.all()[0].whole());
}

TEST("Strasseninventar: geflickte Stuecke stehen wieder und lassen sich neu zerschlagen") {
    game::StreetGoods goods;
    goods.add(barrelAt({0, 0, 1}));
    for (int round = 0; round < 2; ++round) {
        goods.strike({{0, 0, 0}, {0, 1}, 2, FULL_CIRCLE, 9});
        CHECK(!goods.all()[0].whole());
        goods.forgetNews();
        goods.work(0, 0.6f);
        CHECK(!goods.all()[0].whole());
        goods.work(0, 0.6f);
        CHECK(goods.all()[0].whole());
        CHECK_EQ(goods.mended().size(), size_t(1));
        CHECK(goods.broken().empty());
    }
}

TEST("Strasseninventar: ein Schwertstreich der Heldin trifft die Kiste erst, wenn die Klinge ankommt") {
    RepairTown t;
    game::Actor& hero = t.world->player();
    hero.anim.yaw = 0;
    game::StreetGoods goods;
    goods.add(barrelAt(hero.anim.pos + Vec3{0, 0, 1.6f}));
    game::StreetBlows blows;
    std::vector<game::Blow> landed;
    CHECK(game::breakableKind(BARREL) != nullptr);
    game::PlayerInput in;
    in.attack = true;
    in.aim = {0, 1};
    float first = -1;
    for (int i = 0; i < 60 * 6 && goods.broken().empty(); ++i) {
        t.world->update(TICK, in);
        landed.clear();
        blows.read(*t.world, TICK, landed);
        if (!landed.empty() && first < 0) first = float(i) * TICK;
        for (const game::Blow& b : landed) goods.strike(b);
        goods.update(TICK);
    }
    CHECK(first > 0.05f);
    CHECK_EQ(goods.broken().size(), size_t(1));
}

TEST("Strasseninventar: ein Stadtbewohner kommt, schimpft und flickt") {
    RepairTown t;
    const int worker = t.npcs->spawn(game::NpcRole::Worker, t.spawn + Vec2{9, 2}, 11);
    t.step(1);
    const Vec2 site = t.spawn + Vec2{3, 1};
    t.npcs->witnessSmash(site, 0.7f, 11);
    t.step(1);
    CHECK(t.moments.count(game::NpcTrigger::Smashed) == 1);
    t.npcs->setRepairs({{5, site, 0.7f, false}});
    bool hammered = false, close = false;
    for (int i = 0; i < 60 && t.finished == 0; ++i) {
        t.step(1);
        const game::Npc& n = *t.npcs->find(worker);
        hammered |= n.posture == game::NpcPosture::Hammer;
        close |= n.posture == game::NpcPosture::Hammer && length(n.pos - site) < 2.2f;
    }
    CHECK(hammered && close);
    CHECK_EQ(t.finished, 1);
    t.step(6);
    CHECK(t.moments.count(game::NpcTrigger::Mend) == 1);
    CHECK(t.moments.count(game::NpcTrigger::Mended) == 1);
    CHECK(t.npcs->find(worker)->activity != game::NpcActivity::Repair);
}

TEST("Strasseninventar: wer im Weg steht, wird weggeschimpft, gearbeitet wird erst danach") {
    RepairTown t;
    t.npcs->spawn(game::NpcRole::Worker, t.spawn + Vec2{6, 0}, 11);
    const Vec2 site = t.spawn + Vec2{3, 1};
    t.npcs->setRepairs({{2, site, 0.7f, true}});
    t.step(30);
    CHECK_EQ(t.finished, 0);
    CHECK_NEAR(t.npcs->repairShare(2), 0.0f, 1e-4f);
    CHECK(t.moments.count(game::NpcTrigger::InTheWay) == 1);
    t.npcs->setRepairs({{2, site, 0.7f, false}});
    t.step(20);
    CHECK_EQ(t.finished, 1);
}

TEST("Strasseninventar: Wachen und Fliehende flicken nicht") {
    RepairTown t;
    t.npcs->spawn(game::NpcRole::Guard, t.spawn + Vec2{4, 0}, 11);
    t.npcs->setRepairs({{1, t.spawn + Vec2{3, 1}, 0.7f, false}});
    t.step(20);
    CHECK_EQ(t.finished, 0);
}

TEST("Strasseninventar: auf jeder Karte steht Zerbrechliches, und es gibt den Weg frei") {
    for (const game::MapId id : {game::MapId::Innenstadt, game::MapId::Hafenviertel}) {
        game::MapPlan plan;
        game::AuthoredMapData map;
        CHECK(mmtest::copyMap(id, plan, map));
        game::StreetGoods goods;
        goods.addFrom(map.scene);
        CHECK(goods.all().size() > 200);
        int blocked = 0, freed = 0;
        for (const game::StreetGood& good : goods.all()) {
            if (good.height > 2 || !map.scene.props[size_t(good.prop)].collides) continue;
            const Vec3 above = good.at + Vec3{0, good.height + 0.5f, 0};
            float before = 0, after = 0, again = 0;
            if (!map.collision.raycast(above, {0, -1, 0}, good.height + 0.3f, before)) continue;
            ++blocked;
            map.collision.setPresent(good.prop, false);
            freed += !map.collision.raycast(above, {0, -1, 0}, good.height + 0.3f, after) || after > before + 0.05f;
            if (std::getenv("MM_GOODS_PROBE") && map.collision.raycast(above, {0, -1, 0}, good.height + 0.3f, after) && after <= before + 0.05f)
                std::printf("%s at %.1f %.1f %.1f: %.2f -> %.2f\n", map.scene.props[size_t(good.prop)].glb.c_str(), double(good.at.x), double(good.at.y), double(good.at.z), double(before), double(after));
            map.collision.setPresent(good.prop, true);
            CHECK(map.collision.raycast(above, {0, -1, 0}, good.height + 0.3f, again));
            CHECK_NEAR(again, before, 1e-4f);
            if (blocked >= 150) break;
        }
        CHECK(blocked > 20);
        CHECK(freed * 10 >= blocked * 9);
    }
}

TEST("Strasseninventar: Schimpfen wartet nicht auf die Plauderpause, nur auf Helden und andere Stimmen") {
    game::SpeechFloor floor;
    CHECK(floor.claim(game::Urgency::Chatter, 1));
    CHECK(!floor.claim(game::Urgency::Scolding, 1));
    floor.update(1.1f);
    CHECK(!floor.claim(game::Urgency::Chatter, 1));
    CHECK(floor.claim(game::Urgency::Scolding, 1));
    floor.update(5);
    CHECK(floor.claim(game::Urgency::Shout, 1));
    CHECK(!floor.claim(game::Urgency::Scolding, 1));
}
