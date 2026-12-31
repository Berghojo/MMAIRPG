// NPC navigation, avoidance, schedule, reactions, determinism and cost (game/sim/nav.*, npc.*).
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>

#include "engine/core/jobs.hpp"
#include "engine/render/glb_loader.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/custom_character.hpp"
#include "game/content/humanbody.hpp"
#include "game/sim/doors.hpp"
#include "game/content/items.hpp"
#include "game/content/maps.hpp"
#include "game/content/model_cache.hpp"
#include "game/content/npc_wardrobe.hpp"
#include "game/content/sculpt.hpp"
#include "game/sim/nav.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/stuck_probe.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/shared_map.hpp"
#include "tests/test.hpp"

using namespace mm;
using game::NpcActivity;
using game::NpcRole;

namespace {
JobSystem& jobs() {
    static JobSystem j;
    return j;
}

float segDist(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab = b - a;
    const float t = std::clamp(dot(p - a, ab) / std::max(dot(ab, ab), 1e-9f), 0.0f, 1.0f);
    return length(p - (a + ab * t));
}

/** Heightfield + world sim with a player standing in a synthetic town. */
struct Town {
    Heightfield hf;
    std::unique_ptr<game::WorldSim> world;
    game::CityNav nav;
    std::unique_ptr<game::NpcSim> npcs;
    Vec2 spawn;
    explicit Town(int blocks = 3, uint32_t seed = 7, Vec2 shift = {0, 0}) {
        hf.seed = 1;
        world = std::make_unique<game::WorldSim>(hf, 1, [](float, float, float, std::vector<Collider>&) {});
        world->enemyGroupsTarget = 0;
        spawn = world->findSpawn(0, 0);
        world->spawnPlayer("P", spawn);
        const float size = float(blocks) * 33.0f;
        nav = game::makeTestTown(spawn - Vec2{size * 0.5f, size * 0.5f} + shift, blocks, blocks);
        const Heightfield* h = &hf;
        game::NpcWorld w;
        w.height = [h](float x, float z) { return h->height(x, z); };
        npcs = std::make_unique<game::NpcSim>(nav, seed, w);
    }
    void step(float hour, int ticks, JobSystem* j = nullptr) {
        for (int i = 0; i < ticks; ++i) {
            world->update(1.0f / 60, {});
            npcs->update(1.0f / 60, hour, world.get(), j);
        }
    }
    int addDraugr(Vec2 at) {
        game::Actor e;
        e.id = 9000 + int(world->actors().size());
        e.faction = game::Faction::Draugr;
        e.name = "Draugr";
        e.hp = e.maxHp = 60;
        e.home = at;
        e.anim.pos = {at.x, hf.height(at.x, at.y), at.y};
        world->actors().push_back(e);
        return e.id;
    }
};
}  // namespace

TEST("NPC-Navigation: A* findet den kuerzesten Weg, getrennter Graph scheitert sauber") {
    game::CityNav n;
    n.nodes = {{{0, 0}}, {{10, 0}}, {{10, 10}}, {{0, 10}}, {{5, 5}}, {{60, 60}}};
    n.edges = {{0, 1, 2}, {1, 2, 2}, {2, 3, 2}, {3, 0, 2}, {0, 4, 2}, {4, 2, 2}};
    game::NavGraph g(n);
    std::vector<int> r;
    CHECK(g.route(0, 2, r));
    CHECK_EQ(r.size(), size_t(3));
    CHECK_EQ(r[1], 4);
    CHECK_NEAR(g.routeLength(r), std::sqrt(200.0f), 1e-3);
    CHECK(g.route(0, 2, r));  // second time from the cache, same answer
    CHECK_EQ(r[1], 4);
    CHECK(g.stats.cacheHits >= 1);
    CHECK(!g.route(0, 5, r));  // node 5 has no edges
    CHECK(r.empty());
    std::vector<Vec2> path;
    CHECK(!g.findPath({1, 1}, 5, {60, 60}, 0.3f, 0, path));
    CHECK(!g.route(0, 99, r));
    // streets are avoided when a sidewalk detour is not much longer
    game::CityNav s;
    s.nodes = {{{0, 0}}, {{20, 0}}, {{0, 4}}, {{20, 4}}};
    s.edges = {{0, 1, 5, game::CityNav::EdgeKind::Street}, {0, 2, 2}, {2, 3, 2}, {3, 1, 2}};
    game::NavGraph gs(s);
    CHECK(gs.route(0, 1, r));
    CHECK_EQ(r.size(), size_t(4));
}

TEST("NPC-Navigation: geglaetteter Pfad bleibt in den Spuren") {
    const game::CityNav town = game::makeTestTown({0, 0}, 3, 3);
    game::NavGraph g(town);
    int checked = 0;
    for (int a = 0; a < g.nodeCount(); a += 5)
        for (int b = 1; b < g.nodeCount(); b += 7) {
            std::vector<int> nodes;
            if (!g.route(a, b, nodes)) continue;
            std::vector<Vec2> path;
            CHECK(g.findPath(g.nodePos(a), b, g.nodePos(b), 0.3f, 0.4f, path));
            CHECK(path.size() <= nodes.size() + 1);
            // every point of the polyline lies inside some lane of the route (half width + small tolerance)
            Vec2 prev = g.nodePos(a);
            for (const Vec2& q : path) {
                for (int k = 0; k <= 20; ++k) {
                    const Vec2 x = prev + (q - prev) * (float(k) / 20.0f);
                    float best = 1e9f;
                    for (size_t i = 0; i + 1 < nodes.size(); ++i) {
                        const float w = g.edgeWidth(nodes[i], nodes[i + 1]);
                        best = std::min(best, segDist(x, g.nodePos(nodes[i]), g.nodePos(nodes[i + 1])) - w * 0.5f);
                    }
                    if (nodes.size() == 1) best = length(x - g.nodePos(nodes[0]));
                    CHECK(best < 0.05f);
                }
                prev = q;
            }
            ++checked;
        }
    CHECK(checked > 20);
}

TEST("NPC-Ausweichen (ORCA): zwei Agenten frontal ohne Ueberlappung") {
    Vec2 p[2] = {{-6, 0.02f}, {6, 0}}, v[2] = {{0, 0}, {0, 0}};
    const Vec2 goal[2] = {{6, 0}, {-6, 0}};
    const float r = 0.32f, dt = 1.0f / 60;
    float closest = 1e9f;
    for (int t = 0; t < 900; ++t) {
        Vec2 nv[2];
        for (int i = 0; i < 2; ++i) {
            const Vec2 d = goal[i] - p[i];
            const Vec2 pref = length(d) > 0.05f ? d * (1.4f / std::max(length(d), 1.0f)) : Vec2{0, 0};
            const game::OrcaAgent other{p[1 - i], v[1 - i], r, 0.5f, 2.0f};
            nv[i] = game::orcaVelocity(p[i], v[i], r, pref, 1.5f, &other, 1, dt);
        }
        for (int i = 0; i < 2; ++i) v[i] = nv[i], p[i] = p[i] + v[i] * dt;
        closest = std::min(closest, length(p[0] - p[1]));
    }
    CHECK(closest >= 2 * r - 0.02f);
    CHECK(p[0].x > 5.0f);  // both got past each other
    CHECK(p[1].x < -5.0f);
}

TEST("NPC-Tagesplan: richtige Taetigkeit je Stunde") {
    const game::NpcNeeds nd;
    for (uint32_t noise : {1u, 77u, 12345u}) {
        auto at = [&](NpcRole r, float shift, float h) { return game::NpcSim::scheduleActivity(r, shift, h, nd, NpcActivity::Count, noise); };
        CHECK(at(NpcRole::Worker, 7, 9.0f) == NpcActivity::Work);
        CHECK(at(NpcRole::Worker, 7, 11.2f) == NpcActivity::Eat);  // lunch break
        CHECK(at(NpcRole::Worker, 7, 23.5f) == NpcActivity::Home);
        CHECK(at(NpcRole::Worker, 22, 1.0f) == NpcActivity::Work);  // night shift
        CHECK(at(NpcRole::Vendor, 7, 10.0f) == NpcActivity::Vend);
        CHECK(at(NpcRole::Vendor, 7, 1.0f) == NpcActivity::Home);
        CHECK(at(NpcRole::Lamplighter, 7, 18.5f) == NpcActivity::LightLamps);
        CHECK(at(NpcRole::Lamplighter, 7, 6.0f) == NpcActivity::LightLamps);  // dawn: put them out
        CHECK(at(NpcRole::Lamplighter, 7, 13.0f) != NpcActivity::LightLamps);
        CHECK(at(NpcRole::Urchin, 7, 22.0f) == NpcActivity::Home);
        CHECK(at(NpcRole::Urchin, 7, 10.0f) == NpcActivity::Play);
        CHECK(at(NpcRole::Porter, 7, 10.0f) == NpcActivity::Carry);
        CHECK(at(NpcRole::Beggar, 7, 2.0f) == NpcActivity::Sit);
        const NpcActivity g = at(NpcRole::Guard, 7, 3.0f);
        CHECK(g == NpcActivity::Patrol || g == NpcActivity::Post);
    }
    // hysteresis: a close second choice does not flip the current activity
    game::NpcNeeds bored;
    int kept = 0;
    for (uint32_t noise = 0; noise < 50; ++noise)
        kept += game::NpcSim::scheduleActivity(NpcRole::Guard, 7, 12, bored, NpcActivity::Post, noise) == NpcActivity::Post;
    CHECK(kept > 40);
}

TEST("NPC-Reaktion: Buerger fliehen vor Kampf, Wachen greifen an") {
    Town t;
    const int civ = t.npcs->spawn(NpcRole::Loiterer, t.spawn + Vec2{4, 2}, 12);
    const int guard = t.npcs->spawn(NpcRole::Guard, t.spawn + Vec2{-6, 0}, 12);
    t.step(12, 30);
    const Vec2 at = t.spawn + Vec2{9, 3};
    const int foe = t.addDraugr(at);
    float fled = 0;
    bool engaged = false, barked = false;
    for (int i = 0; i < 60 * 25; ++i) {
        t.step(12, 1);
        const game::Npc* c = t.npcs->find(civ);
        if (c->activity == NpcActivity::Flee) fled = std::max(fled, c->hidden ? 99.0f : length(c->pos - at));
        engaged = engaged || t.npcs->find(guard)->activity == NpcActivity::Engage;
        for (const game::NpcBark& b : t.npcs->barks()) barked = barked || (b.npc == civ && b.trigger == game::NpcTrigger::Flee);
    }
    CHECK(fled > 12.0f);  // ran away (or hid at home)
    CHECK(barked);
    CHECK(engaged);
    const game::Actor* e = t.world->find(foe);
    CHECK(!e || e->hp < e->maxHp);  // the guard hit it (or it is gone)
    // the civilian comes back to its routine once it has been quiet for a while
    if (e) e = nullptr, t.world->removeActor(foe);
    t.step(12, 60 * 40);
    CHECK(t.npcs->find(civ)->activity != NpcActivity::Flee);
    CHECK(t.npcs->find(guard)->activity != NpcActivity::Engage);
    CHECK_EQ(t.npcs->find(guard)->actorId, 0);
}

TEST("Schlacht: Einschlaege toeten Passanten, andere fliehen, spaeter kommen neue") {
    Town town(3);
    const int near = town.npcs->spawn(NpcRole::Worker, town.spawn + Vec2{2, 2}, 12), far = town.npcs->spawn(NpcRole::Worker, town.spawn + Vec2{16, 0}, 12);
    game::NpcSim::TownMood mood;
    mood.centre = town.spawn, mood.alarm = 60.0f;
    town.npcs->setMood(mood);
    town.world->strikeGround(town.spawn + Vec2{2, 2}, 4.0f);
    town.npcs->update(1.0f / 60, 12, town.world.get());
    CHECK(town.npcs->find(near)->fallen);
    CHECK(town.npcs->find(near)->posture == game::NpcPosture::Down);
    CHECK_EQ(town.npcs->casualties(), 1);
    town.step(12, 240);
    CHECK(town.npcs->find(far)->activity == NpcActivity::Flee);
    CHECK(town.npcs->find(near)->activity == NpcActivity::Down);
    for (int i = 0; i < 170 * 10; ++i) town.npcs->update(0.1f, 12, nullptr);
    CHECK(!town.npcs->find(near)->fallen);
}

TEST("Schlacht: Soldaten ruecken an, kaempfen, fallen und werden ersetzt") {
    Town town(6);
    for (int i = 0; i < 14; ++i) town.npcs->spawn(NpcRole::Guard, town.spawn + Vec2{-60.0f - float(i % 4) * 3, float(i) * 5 - 30}, 12);
    game::NpcSim::TownMood mood;
    mood.centre = mood.front = town.spawn + Vec2{20, 0}, mood.alarm = 40, mood.soldiers = 6;
    town.npcs->setMood(mood);
    const int foe = town.addDraugr(mood.front);
    int fought = 0;
    for (int second = 0; second < 40; ++second) {
        for (game::Actor& a : town.world->actors())
            if (a.id == foe) a.hp = a.maxHp;
        town.step(12, 60);
        fought = std::max(fought, int(std::count_if(town.npcs->npcs().begin(), town.npcs->npcs().end(), [](const game::Npc& n) { return n.activity == NpcActivity::Engage; })));
    }
    CHECK(town.npcs->soldiersFighting() >= 5);
    CHECK(fought >= 3);
    const int before = town.npcs->casualties();
    town.world->strikeGround(mood.front, 25.0f);
    town.npcs->update(1.0f / 60, 12, town.world.get());
    CHECK(town.npcs->casualties() > before);
    town.step(12, 60 * 20);
    CHECK(town.npcs->soldiersFighting() >= 5);
    mood.soldiers = 0;
    town.npcs->setMood(mood);
    town.step(12, 2);
    CHECK_EQ(town.npcs->soldiersFighting(), 0);
}

TEST("Schlacht: derselbe Verlauf ergibt denselben Zustand") {
    auto battle = [] {
        Town town(5, 11);
        town.npcs->populate(120, 12);
        game::NpcSim::TownMood mood;
        mood.centre = mood.front = town.spawn, mood.alarm = 50, mood.soldiers = 8;
        town.npcs->setMood(mood);
        for (int second = 0; second < 12; ++second) {
            town.step(12, 59);
            town.world->strikeGround(town.spawn + Vec2{float(second) * 3 - 18, 5}, 7);
            town.npcs->update(1.0f / 60, 12, town.world.get());
        }
        return std::pair{town.npcs->stateHash(), town.npcs->casualties()};
    };
    CHECK(battle() == battle());
}

TEST("NPC-Dialog: Gruss, Gespraech und Absicht ueber NpcMind") {
    Town t;
    const int v = t.npcs->spawn(NpcRole::Vendor, t.spawn + Vec2{2.5f, 0}, 10);
    bool greetedOrCalled = false;
    for (int i = 0; i < 60 * 30 && !greetedOrCalled; ++i) {
        game::Npc* n = t.npcs->find(v);
        if (!n->hidden && n->activity != NpcActivity::Vend) n->pos = t.spawn + Vec2{2.5f, 0};  // keep it near the player
        t.step(10, 1);
        for (const game::NpcBark& b : t.npcs->barks()) greetedOrCalled = greetedOrCalled || (b.npc == v && !b.text.empty());
    }
    const int u = t.npcs->spawn(NpcRole::Urchin, t.spawn + Vec2{0, 2}, 10);
    CHECK(t.npcs->talk(u, t.world->player().id));
    CHECK(!t.npcs->barks().empty());
    CHECK(t.npcs->barks().back().trigger == game::NpcTrigger::Talk);
    // a custom mind replaces the rule-based lines and can change the intent
    struct Mind : game::NpcMind {
        bool respond(const game::NpcSituation& s, game::NpcReply& out) override {
            out.text = std::string("Ich bin ") + std::string(s.name);
            out.intent = NpcActivity::Sit;
            return true;
        }
    } mind;
    t.npcs->setMind(&mind);
    const int w = t.npcs->spawn(NpcRole::Loiterer, t.spawn + Vec2{1, 1}, 10);
    CHECK(t.npcs->talk(w, t.world->player().id));
    CHECK(t.npcs->barks().back().text.find("Ich bin") == 0);
    const NpcActivity a = t.npcs->find(w)->activity;
    CHECK(a == NpcActivity::Sit || a == NpcActivity::Stroll);  // Stroll when every bench is taken
    t.npcs->setMind(nullptr);
    (void)greetedOrCalled;
}

TEST("NPC-Simulation deterministisch (auch parallel auf dem Job-System)") {
    Town a(4, 99), b(4, 99);
    a.npcs->populate(160, 9.5f);
    b.npcs->populate(160, 9.5f);
    CHECK_EQ(a.npcs->stateHash(), b.npcs->stateHash());
    a.addDraugr(a.spawn + Vec2{15, 5});
    b.addDraugr(b.spawn + Vec2{15, 5});
    for (int i = 0; i < 600; ++i) {
        a.step(9.5f, 1, nullptr);
        b.step(9.5f, 1, &jobs());
    }
    CHECK_EQ(a.npcs->stateHash(), b.npcs->stateHash());
    int moved = 0;
    for (size_t i = 0; i < a.npcs->npcs().size(); ++i) moved += a.npcs->npcs()[i].speed > 0.1f;
    CHECK(moved > 20);
}

TEST("NPC-LOD: ferne NPCs erreichen ihr Ziel trotzdem") {
    const game::CityNav town = game::makeTestTown({0, 0}, 4, 4);
    game::NpcSim sim(town, 3);  // no players at all: everybody is in the far tier
    const int w = sim.spawn(NpcRole::Worker, {-1.25f, -1.25f}, 9.0f);
    const int s = sim.spawn(NpcRole::Lamplighter, {100, 100}, 18.5f);
    CHECK(sim.find(w)->activity == NpcActivity::Work);
    bool hiddenAtWork = false;
    for (int i = 0; i < 60 * 150 && !hiddenAtWork; ++i) {
        sim.update(1.0f / 60, 9.0f, nullptr);
        hiddenAtWork = sim.find(w)->hidden && sim.find(w)->activity == NpcActivity::Work;
    }
    CHECK(sim.find(w)->lod == 2);
    CHECK(hiddenAtWork);
    // the lamplighter lights lamps on its round
    for (int i = 0; i < 60 * 120; ++i) sim.update(1.0f / 60, 18.5f, nullptr);
    int lit = 0;
    for (size_t p = 0; p < town.pois.size(); ++p) lit += sim.lampLit(int(p));
    CHECK(lit >= 3);
    (void)s;
}

TEST("Laternen ohne Zuschauer gehen abends nacheinander an und morgens wieder aus") {
    Town t(4, 4);
    t.npcs->populate(1, 12.0f);
    const auto litAt = [&](float hour) {
        t.step(hour, 32, &jobs());
        int lit = 0;
        for (size_t p = 0; p < t.nav.pois.size(); ++p) lit += t.npcs->lampLit(int(p));
        return lit;
    };
    const int lamps = int(std::count_if(t.nav.pois.begin(), t.nav.pois.end(), [](const auto& p) { return p.kind == game::CityNav::PoiKind::LampPost; }));
    CHECK(lamps > 8);
    CHECK_EQ(litAt(17.5f), 0);
    const int early = litAt(18.8f);
    CHECK(early > 0);
    CHECK(early < lamps);
    CHECK_EQ(litAt(20.6f), lamps);
    CHECK_EQ(litAt(2.0f), lamps);
    CHECK_EQ(litAt(9.0f), 0);
}

TEST("NPC-Leistung: 300 Stadtbewohner, Zeit je Tick") {
    Town t(6, 5);
    t.npcs->populate(300, 10.0f);
    t.step(10, 30, &jobs());  // warm up (paths, caches)
    const int ticks = 600;
    double total = 0, worst = 0;
    game::NpcProfile sum;
    for (int i = 0; i < ticks; ++i) {
        t.world->update(1.0f / 60, {});
        const auto t0 = std::chrono::steady_clock::now();
        t.npcs->update(1.0f / 60, 10.0f, t.world.get(), &jobs());
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        const game::NpcProfile& p = t.npcs->profile();
        total += ms, worst = std::max(worst, ms);
        sum.thinkMs += p.thinkMs, sum.pathMs += p.pathMs, sum.moveMs += p.moveMs, sum.syncMs += p.syncMs;
        sum.near += p.near, sum.mid += p.mid, sum.far += p.far, sum.hidden += p.hidden, sum.paths += p.paths;
    }
    const double n = ticks;
    std::printf("    NPC-Tick (300 NPCs, %u Worker): %.3f ms im Mittel, %.3f ms max | denken %.3f, Pfade %.3f, bewegen %.3f, sync %.3f | "
                "nah %.0f, mittel %.0f, fern %.0f, drinnen %.0f, Pfade/Tick %.2f\n",
                jobs().workerCount(), total / n, worst, sum.thinkMs / n, sum.pathMs / n, sum.moveMs / n, sum.syncMs / n, sum.near / n,
                sum.mid / n, sum.far / n, sum.hidden / n, sum.paths / n);
    CHECK(total / n < 4.0);  // generous: shared CI machines; the budget is ~1 ms
    // one core: the same scene without the job system
    double serial = 0;
    for (int i = 0; i < 300; ++i) {
        t.world->update(1.0f / 60, {});
        const auto t0 = std::chrono::steady_clock::now();
        t.npcs->update(1.0f / 60, 10.0f, t.world.get(), nullptr);
        serial += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    }
    std::printf("    NPC-Tick auf einem Kern: %.3f ms im Mittel\n", serial / 300);
    CHECK(serial / 300 < 6.0);
}

// Regression for "NPCs bleiben haengen": the headless stuck probe (game/sim/stuck_probe.*) on the real
// generated city and Undercity. Before the unstick work, seed 1337 at the same threshold showed about 50 stuck
// townsfolk per town scenario, 3 hostiles pinned at the city wall and 16 in the works (342 episodes in all).
TEST("NPC-Festsitzen: Stadtvolk und Gegner bleiben nicht haengen (Sonde, 2 Welten)") {
    int npcEpisodes = 0, hostileEpisodes = 0, watched = 0;
    for (uint32_t seed : {1337u, 42u})
        for (int s = 0; s < int(game::StuckScenario::Count); ++s) {
            game::StuckProbeConfig cfg;
            cfg.scenario = game::StuckScenario(s);
            cfg.seed = seed;
            cfg.seconds = 120;
            cfg.threshold = 8;
            const game::StuckReport r = game::runStuckProbe(cfg, &jobs());
            watched += r.watched;
            npcEpisodes += r.npcEpisodes;
            hostileEpisodes += r.hostileEpisodes;
            for (const game::StuckCase& c : r.cases)
                std::printf("    %s %s #%d %s bei (%.1f, %.1f) %.1f s: %s\n", game::stuckScenarioName(cfg.scenario), c.npc ? "NPC" : "Gegner",
                            c.id, c.what.c_str(), double(c.pos.x), double(c.pos.y), double(c.seconds), game::stuckReasonName(c.reason));
        }
    CHECK(watched > 1000);  // the scenarios really ran (townsfolk + hostiles)
    CHECK(npcEpisodes <= 2);
    CHECK(hostileEpisodes <= 1);
}

// ------------------------------------------------------------------ crowd model disk cache
namespace {
/** Small synthetic model (sculpting a real one takes ~1 s): two skinned LODs, a rigid part, a 3-bone rig. */
game::CharacterModel cacheTestModel() {
    game::CharacterModel m;
    m.lodCount = 2;
    for (int l = 0; l < m.lodCount; ++l) {
        mm::MeshData& d = m.lods[size_t(l)].slots[0];
        for (int i = 0; i < 6; ++i) {
            d.vertex({float(i) * 0.1f, 1.0f + float(l), 0.2f}, {0, 1, 0}, 0.5f, float(i) / 6, uint8_t(l), 0, 0, 0.8f);
            mm::SkinInfluence s;
            s.bone[0] = uint8_t(i % 3), s.weight[0] = 255;
            d.skin.push_back(s);
        }
        d.indices = {0, 1, 2, 3, 4, 5, 0, 2, 4};
    }
    game::RigidPart r;
    r.bone = 2, r.slot = 1, r.local = mm::Mat4::translate({0, 0.3f, 0});
    r.lods[0].vertex({0, 0, 0}, {0, 0, 1}, 0, 0);
    r.lods[0].vertex({0.1f, 0, 0}, {0, 0, 1}, 1, 0);
    r.lods[0].vertex({0, 0.1f, 0}, {0, 0, 1}, 0, 1);
    r.lods[0].indices = {0, 1, 2};
    m.rigid.push_back(r);
    m.skel.add("root", -1, {0, 1, 0});
    m.skel.add("spine", 0, {0, 0.3f, 0});
    m.skel.add("hand_r", 1, {0.4f, 0.1f, 0});
    for (int i = 0; i < 3; ++i) m.inverseBind.push_back(mm::Mat4::translate({0, -float(i), 0}));
    return m;
}

template <class T>
bool sameBytes(const std::vector<T>& a, const std::vector<T>& b) {
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(T)) == 0);
}

bool sameMesh(const mm::MeshData& a, const mm::MeshData& b) {
    return sameBytes(a.vertices, b.vertices) && sameBytes(a.indices, b.indices) && sameBytes(a.skin, b.skin);
}

std::string cacheTestPath(const char* name) {
    const auto dir = std::filesystem::temp_directory_path() / "mmairpg-test-cache";
    std::filesystem::create_directories(dir);
    return (dir / name).string();
}
}  // namespace

TEST("Modell-Cache: Speichern und Laden ergibt dasselbe Modell") {
    const game::CharacterModel m = cacheTestModel();
    const std::string path = cacheTestPath("roundtrip.mmc");
    CHECK(game::saveModel(path, 0x1234, 0x5678, m));
    game::CharacterModel l;
    CHECK(game::loadModel(path, 0x1234, 0x5678, l));
    CHECK_EQ(l.lodCount, m.lodCount);
    for (int k = 0; k < m.lodCount; ++k)
        for (size_t s = 0; s < m.lods[0].slots.size(); ++s) CHECK(sameMesh(l.lods[size_t(k)].slots[s], m.lods[size_t(k)].slots[s]));
    CHECK_EQ(l.rigid.size(), m.rigid.size());
    CHECK_EQ(l.rigid[0].bone, 2);
    CHECK_EQ(l.rigid[0].slot, 1);
    CHECK(std::memcmp(&l.rigid[0].local, &m.rigid[0].local, sizeof(mm::Mat4)) == 0);
    for (size_t k = 0; k < l.rigid[0].lods.size(); ++k) CHECK(sameMesh(l.rigid[0].lods[k], m.rigid[0].lods[k]));
    CHECK_EQ(l.skel.size(), m.skel.size());
    for (size_t b = 0; b < m.skel.size(); ++b) {
        CHECK(l.skel.bones()[b].name == m.skel.bones()[b].name);
        CHECK_EQ(l.skel.bones()[b].parent, m.skel.bones()[b].parent);
        CHECK(std::memcmp(&l.skel.bones()[b].offset, &m.skel.bones()[b].offset, sizeof(mm::Vec3)) == 0);
    }
    CHECK(sameBytes(l.inverseBind, m.inverseBind));
    std::filesystem::remove(path);
}

TEST("Modell-Cache: beschaedigte, gekuerzte oder fremde Dateien werden verworfen") {
    const std::string path = cacheTestPath("corrupt.mmc");
    CHECK(game::saveModel(path, 7, 9, cacheTestModel()));
    std::vector<char> bytes;
    {
        std::ifstream f(path, std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    }
    CHECK(bytes.size() > 64);
    auto write = [&](const std::vector<char>& b) {
        std::ofstream f(path, std::ios::binary | std::ios::trunc);
        f.write(b.data(), std::streamsize(b.size()));
    };
    game::CharacterModel out;
    CHECK(game::loadModel(path, 7, 9, out));
    CHECK(!game::loadModel(path, 8, 9, out));                          // other mesh key
    CHECK(!game::loadModel(path, 7, 10, out));                         // other executable / body asset
    CHECK(!game::loadModel(cacheTestPath("missing.mmc"), 7, 9, out));  // no file
    std::vector<char> b = bytes;
    b[0] = 'X';  // magic
    write(b);
    CHECK(!game::loadModel(path, 7, 9, out));
    b = bytes;
    b[4] = char(game::MODEL_FILE_VERSION + 1);  // format version
    write(b);
    CHECK(!game::loadModel(path, 7, 9, out));
    for (size_t cut : {size_t(3), size_t(30), bytes.size() / 2, bytes.size() - 1}) {  // truncated
        write(std::vector<char>(bytes.begin(), bytes.begin() + std::ptrdiff_t(cut)));
        CHECK(!game::loadModel(path, 7, 9, out));
    }
    b = bytes;
    b.push_back(0);  // trailing garbage
    write(b);
    CHECK(!game::loadModel(path, 7, 9, out));
    b = bytes;
    const uint32_t huge = 0xfffffff0u;  // absurd vertex count of LOD 0 slot 0 (after magic, version, key, stamp, lodCount)
    std::memcpy(b.data() + 4 + 4 + 8 + 8 + 4, &huge, 4);
    write(b);
    CHECK(!game::loadModel(path, 7, 9, out));
    b = bytes;
    const float inf = 1e30f;  // out-of-bounds position of the first vertex
    std::memcpy(b.data() + 4 + 4 + 8 + 8 + 4 + 4, &inf, 4);
    write(b);
    CHECK(!game::loadModel(path, 7, 9, out));
    std::filesystem::remove(path);
}

TEST("NPC: bewegte Hindernisse (Laeuferfuesse) schieben Passanten heraus") {
    Town t;
    t.npcs->populate(160, 9.5f);
    t.step(9.5f, 120);
    const Vec2 victim = t.npcs->npcs()[3].pos;
    const Collider foot{victim.x, victim.y, 1.05f};
    t.npcs->setMovingObstacles({foot});
    t.step(9.5f, 1);
    for (const auto& n : t.npcs->npcs()) {
        if (n.hidden) continue;
        CHECK(length(n.pos - Vec2{foot.x, foot.z}) >= foot.radius + 0.3f);
    }
    for (int i = 0; i < 180; ++i) t.step(9.5f, 1);
    for (const auto& n : t.npcs->npcs()) {
        if (n.hidden) continue;
        CHECK(length(n.pos - Vec2{foot.x, foot.z}) >= foot.radius + 0.3f);
    }
}

TEST("NPC: ein Fuss neben der Wand schiebt Passanten nie in die Wand") {
    Heightfield hf;
    hf.seed = 1;
    const game::CityNav nav = game::makeTestTown({0, 0}, 3, 3);
    auto wallX = std::make_shared<float>(1e9f);
    game::NpcWorld w;
    w.height = [&hf](float x, float z) { return hf.height(x, z); };
    w.blocked = [wallX](float x, float) { return x > *wallX; };
    game::NpcSim npcs(nav, 7, w);
    npcs.populate(160, 9.5f);
    for (int i = 0; i < 120; ++i) npcs.update(1.0f / 60, 9.5f, nullptr);
    const Vec2 victim = npcs.npcs()[3].pos;
    *wallX = victim.x + 1.0f;
    std::vector<size_t> free;
    for (size_t i = 0; i < npcs.npcs().size(); ++i)
        if (!npcs.npcs()[i].hidden && npcs.npcs()[i].pos.x <= *wallX) free.push_back(i);
    CHECK(!free.empty());
    npcs.setMovingObstacles({Collider{victim.x, victim.y, 1.05f}});
    for (int i = 0; i < 120; ++i) {
        npcs.update(1.0f / 60, 9.5f, nullptr);
        for (size_t k : free) CHECK(npcs.npcs()[k].pos.x <= *wallX);
    }
}

namespace {
constexpr int ROLE_COUNT = int(NpcRole::Count);
constexpr int CIVILIAN_ARMOUR_LIMIT = 14;

bool oneOf(int id, std::initializer_list<int> options) {
    for (int o : options)
        if (o == id) return true;
    return false;
}

int popcount(uint32_t bits) {
    int n = 0;
    for (; bits; bits &= bits - 1) ++n;
    return n;
}

bool wearsConflictingBits(const game::Appearance& a) {
    const uint32_t top = game::equippedItem(a, game::EQ_TOP).variant;
    if ((top & game::TV_GLOVES) && (top & game::TV_GAUNTLETS)) return true;
    if ((top & game::TV_BARE_MIDRIFF) && !(top & game::TV_SHORT) && game::equippedItem(a, game::EQ_TOP).piece == uint8_t(game::Torso::Plated)) return true;
    if (popcount(game::equippedItem(a, game::EQ_SHOULDERS).variant) > 1) return true;
    const uint32_t feet = game::equippedItem(a, game::EQ_SHOES).variant;
    return (feet & game::FV_KNEE) && !(feet & game::FV_SHIN);
}

int armourOf(const game::Appearance& a) { return game::equipmentStats(a).armor; }
}  // namespace

TEST("Garderobe: Zusammenstellung deterministisch und jede Rolle hat Varianten") {
    for (int r = 0; r < ROLE_COUNT; ++r) {
        const NpcRole role = NpcRole(r);
        CHECK(game::npcLookVariants(role) >= 1);
        for (int v = 0; v < game::npcLookVariants(role); ++v) {
            CHECK(game::composeNpcLook(role, v) == game::composeNpcLook(role, v));
            CHECK(game::composeNpcLook(role, v) == game::npcVariantLook(role, v));
        }
    }
}

TEST("Garderobe: jeder Look ist gueltig, Teile im richtigen Platz, Regler im Bereich, keine Variantenkonflikte") {
    for (int r = 0; r < ROLE_COUNT; ++r)
        for (int v = 0; v < game::npcLookVariants(NpcRole(r)); ++v) {
            const game::Appearance a = game::composeNpcLook(NpcRole(r), v);
            for (int e = 0; e < game::EQ_COUNT; ++e) CHECK(game::canEquip(a.species, a.equipment[size_t(e)], game::EquipSlot(e)));
            for (uint8_t c : a.colours) CHECK_EQ(int(c), 0);
            for (const auto& pc : a.pieceColours)
                for (uint8_t c : pc) CHECK_EQ(int(c), 0);
            CHECK(!game::augmentStats(a).overloaded());
            CHECK(!wearsConflictingBits(a));
            game::Appearance clamped = a;
            clamped.sanitize();
            CHECK(clamped == a);
            const bool feminine = game::isFeminineBuild(a);
            for (int e = 0; e < game::EQ_COUNT; ++e)
                for (const game::WardrobeChoice& c : game::npcWardrobe(NpcRole(r)).items[size_t(e)])
                    if (c.id == a.equipment[size_t(e)] && c.id != game::ITEM_NONE && c.build != game::BuildFilter::Any)
                        CHECK_EQ(c.build == game::BuildFilter::Feminine, feminine);
        }
}

TEST("Garderobe: Varianten einer Rolle unterscheiden sich paarweise im Netz") {
    for (int r = 0; r < ROLE_COUNT; ++r) {
        const int n = game::npcLookVariants(NpcRole(r));
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j) CHECK(game::meshKey(game::composeNpcLook(NpcRole(r), i)) != game::meshKey(game::composeNpcLook(NpcRole(r), j)));
    }
}

TEST("Garderobe: Rollenidentitaet bleibt in allen Varianten erhalten") {
    for (int r = 0; r < ROLE_COUNT; ++r)
        for (int v = 0; v < game::npcLookVariants(NpcRole(r)); ++v) {
            const NpcRole role = NpcRole(r);
            const game::Appearance a = game::composeNpcLook(role, v);
            const bool armed = a.item(game::EQ_WEAPON) != game::ITEM_NONE;
            switch (role) {
                case NpcRole::Guard:
                    CHECK(a.species == game::Species::Human);
                    CHECK(oneOf(a.item(game::EQ_TOP), {game::IT_PLATED, game::IT_PLATED_HORN}));
                    CHECK(oneOf(a.item(game::EQ_HEAD), {game::IT_IRON_HELM, game::IT_DOME_HELM}));
                    CHECK(a.item(game::EQ_SHOULDERS) != game::ITEM_NONE);
                    CHECK_EQ(a.item(game::EQ_WEAPON), int(game::IT_SABRE));
                    CHECK(armourOf(a) >= 25);
                    break;
                case NpcRole::Lamplighter:
                    CHECK_EQ(a.item(game::EQ_WEAPON), int(game::IT_LANTERN_STAFF));
                    CHECK_EQ(a.item(game::EQ_HEAD), int(game::IT_TOP_HAT));
                    CHECK_EQ(a.item(game::EQ_TOP), int(game::IT_GREATCOAT));
                    break;
                case NpcRole::Porter:
                    CHECK(a.species == game::Species::Automaton);
                    for (game::EquipSlot s : {game::EQ_TOP, game::EQ_TROUSERS, game::EQ_SHOES, game::EQ_SHOULDERS}) CHECK_EQ(a.item(s), int(game::ITEM_NONE));
                    CHECK(!armed);
                    break;
                default:
                    CHECK(!armed);
                    CHECK_EQ(a.item(game::EQ_OFFHAND), int(game::ITEM_NONE));
                    CHECK(armourOf(a) <= CIVILIAN_ARMOUR_LIMIT);
                    CHECK(a.item(game::EQ_TOP) != game::ITEM_NONE || a.species == game::Species::Automaton);
                    break;
            }
            if (role == NpcRole::Urchin) CHECK_EQ(int(a.facialHair()), int(game::FacialHair::None));
            if (role == NpcRole::Beggar) CHECK(oneOf(a.item(game::EQ_HEAD), {game::ITEM_NONE, game::IT_HOOD, game::IT_FLAT_CAP}));
            if (role == NpcRole::Worker || role == NpcRole::Vendor || role == NpcRole::Loiterer) CHECK(a.item(game::EQ_TROUSERS) != game::ITEM_NONE);
        }
}

TEST("Garderobe: Netzbudget der Stadtbewohner eingehalten, Looks pro Seed stabil") {
    int total = 0;
    for (int r = 0; r < ROLE_COUNT; ++r) total += game::npcLookVariants(NpcRole(r));
    CHECK(total <= game::NPC_MESH_BUDGET);
    CHECK(total >= 24);
    for (uint32_t seed = 1; seed <= 100; ++seed)
        for (int r = 0; r < ROLE_COUNT; ++r) {
            const int v = game::npcVariantOf(NpcRole(r), seed);
            CHECK(v >= 0 && v < game::npcLookVariants(NpcRole(r)));
            CHECK(game::meshKey(game::npcLook(NpcRole(r), seed)) == game::meshKey(game::composeNpcLook(NpcRole(r), v)));
        }
}

TEST("Kleidungsmodelle: Klassenkleidung ersetzt die Ruestung, Untergewand liegt darunter, sonst Ruestung") {
    using game::ClassId;
    using game::Sex;
    for (Sex sex : {Sex::Male, Sex::Female}) {
        auto glbs = [&](int item, ClassId cls) { return game::resolveEquipmentGlbs(game::ItemId(item), cls, sex); };
        const auto duster = glbs(game::IT_DUSTER, ClassId::Schuetze);
        CHECK_EQ(int(duster.size()), 1);
        CHECK(!duster.empty() && duster[0].relPath.find("models/outfits/duster_") == 0);
        const auto coat = glbs(game::IT_FIELD_COAT, ClassId::Feldscher);
        CHECK(!coat.empty() && coat[0].relPath.find("models/outfits/field_coat_") == 0);
        const auto leathers = glbs(game::IT_LEATHER_ARMOUR, ClassId::Klinge);
        CHECK(!leathers.empty() && leathers[0].relPath.find("models/outfits/leathers_") == 0);
        const auto plate = glbs(game::IT_PLATED, ClassId::Bollwerk);
        CHECK(!plate.empty() && plate[0].relPath.find("models/outfits/undersuit_") == 0);
        const auto shirt = glbs(game::IT_SHIRT, ClassId::Klinge);
        CHECK(!shirt.empty() && shirt[0].relPath.find("models/outfits/shirt_") == 0);
        std::string path;
        bool under = false;
        CHECK(!game::resolveGarmentGlb(game::IT_FIELD_COAT, ClassId::Klinge, sex, path, under));
        CHECK(!game::resolveGarmentGlb(game::IT_GREAVES, ClassId::Bollwerk, sex, path, under));
    }
}

TEST("Kleidungsmodelle: jedes Modell laedt, gehaeutet auf das Koerperskelett, texturiert, im Dreiecksbudget") {
    mm::GlbAsset body;
    const std::string bodyPath = game::resolveAssetPath("models/bodies/human_m.glb");
    CHECK(!bodyPath.empty() && mm::loadGlbAsset(bodyPath, body));
    if (body.skins.empty()) return;
    const std::vector<std::string>& joints = body.skins[0].jointNames;
    const std::vector<std::string> paths = game::customGarmentGlbPaths();
    CHECK(paths.size() >= 20);
    for (const std::string& rel : paths) {
        mm::GlbAsset g;
        const std::string full = game::resolveAssetPath(rel);
        CHECK(!full.empty());
        if (full.empty() || !mm::loadGlbAsset(full, g)) {
            CHECK(false);
            continue;
        }
        CHECK(!g.skins.empty());
        for (const mm::GlbSkin& skin : g.skins)
            for (const std::string& j : skin.jointNames) CHECK(std::find(joints.begin(), joints.end(), j) != joints.end());
        size_t triangles = 0;
        for (const mm::GlbPrimitive& p : g.primitives) {
            triangles += p.mesh.indices.size() / 3;
            CHECK_EQ(p.mesh.skin.size(), p.mesh.vertices.size());
            for (const mm::SkinInfluence& s : p.mesh.skin) {
                const int sum = s.weight[0] + s.weight[1] + s.weight[2] + s.weight[3];
                CHECK(sum >= 250 && sum <= 260);
            }
        }
        CHECK(triangles > 1000 && triangles <= 40000);
        for (const mm::GlbMaterial& mat : g.materials) CHECK(mat.baseColorTex >= 0 && mat.normalTex >= 0 && mat.ormTex >= 0);
    }
}

TEST("Koerperfeld: jede Stadtrolle ist nur am Koerper innen, der Gitterrand bleibt aussen") {
    for (int role = 0; role < int(game::NpcRole::Count); ++role)
        for (int v = 0; v < game::npcLookVariants(game::NpcRole(role)); ++v) {
            const game::sculpt::Sculptor S(game::npcVariantLook(game::NpcRole(role), v));
            if (!S.mh) continue;
            const game::BodyField& f = S.mh->field;
            size_t inside = 0;
            for (int k = 0; k < f.nz; ++k)
                for (int j = 0; j < f.ny; ++j)
                    for (int i = 0; i < f.nx; ++i) {
                        if (i != 0 && j != 0 && k != 0 && i != f.nx - 1 && j != f.ny - 1 && k != f.nz - 1) continue;
                        inside += f.dist[(size_t(k) * size_t(f.ny) + size_t(j)) * size_t(f.nx) + size_t(i)] < 0;
                    }
            CHECK_EQ(inside, size_t(0));
            CHECK(f.sample({0, 1.25f, f.lo.z + float(f.nz - 3) * f.cell}, 0xffffffffu, 0.1f) > 0);
        }
}

TEST("Bezirke: NpcSim::populate richtet Rollenanteile nach dem NpcRoleMix des Bezirks aus") {
    const game::CityNav nav = game::makeTestTown({0, 0});
    auto countRole = [&](const game::NpcRoleMix& mix, game::NpcRole role) {
        game::NpcSim sim(nav, 42u);
        sim.populate(200, 11.0f, mix);
        int n = 0;
        for (const game::Npc& npc : sim.npcs()) n += npc.role == role;
        return n;
    };
    const game::NpcRoleMix& innen = game::districtRoleMix(game::MapId::Innenstadt);
    const game::NpcRoleMix& industrie = game::districtRoleMix(game::MapId::Industriebezirk);
    const game::NpcRoleMix& tiefe = game::districtRoleMix(game::MapId::DieTiefe);
    CHECK(countRole(innen, game::NpcRole::Loiterer) > countRole(industrie, game::NpcRole::Loiterer));
    CHECK(countRole(industrie, game::NpcRole::Worker) > countRole(innen, game::NpcRole::Worker));
    CHECK(countRole(tiefe, game::NpcRole::Beggar) > countRole(innen, game::NpcRole::Beggar));
}


namespace {
constexpr int DENSITY_BLOCKS = 30;
constexpr int DENSITY_COUNT = 420;
constexpr float DENSITY_DT = 0.1f;
constexpr float DENSITY_HOUR = 11.0f;
constexpr float DENSITY_SAMPLE_EVERY = 60.0f;
constexpr Vec2 DENSITY_SHIFT = {180.0f, 130.0f};

struct DensityReport {
    float r30 = 0, r60 = 0, r120 = 0, r80min = 1e9f;
    double msPerTick = 0;
    uint64_t hash = 0;
};

DensityReport measureDensity(int bubble, float seconds, bool print = false) {
    Town t(DENSITY_BLOCKS, 7, DENSITY_SHIFT);
    t.npcs->bubbleTarget = bubble;
    t.npcs->bubbleNearTarget = bubble > 0 ? game::NPC_BUBBLE_NEAR_TARGET : 0;
    t.npcs->populate(DENSITY_COUNT, DENSITY_HOUR, {});
    const Vec2 at = t.spawn;
    DensityReport rep;
    int samples = 0;
    double ms = 0;
    const int ticks = int(seconds / DENSITY_DT);
    const int every = int(DENSITY_SAMPLE_EVERY / DENSITY_DT);
    for (int i = 1; i <= ticks; ++i) {
        t.world->update(DENSITY_DT, {});
        t.npcs->update(DENSITY_DT, DENSITY_HOUR, t.world.get(), &jobs());
        ms += t.npcs->profile().totalMs;
        if (i % every != 0) continue;
        int c30 = 0, c60 = 0, c80 = 0, c120 = 0;
        for (const game::Npc& n : t.npcs->npcs()) {
            if (n.hidden || n.indoors) continue;
            const float d = length(n.pos - at);
            c30 += d < 30, c60 += d < 60, c80 += d < 80, c120 += d < 120;
        }
        rep.r30 += float(c30), rep.r60 += float(c60), rep.r120 += float(c120);
        rep.r80min = std::min(rep.r80min, float(c80));
        ++samples;
    }
    rep.r30 /= float(samples), rep.r60 /= float(samples), rep.r120 /= float(samples);
    rep.msPerTick = ms / double(ticks);
    rep.hash = t.npcs->stateHash();
    if (print)
        std::printf("[NPC-Dichte] bubble=%d: mean within 30 m %.1f, 60 m %.1f, 120 m %.1f, min within 80 m %.0f, %.3f ms/tick\n", bubble, rep.r30,
                    rep.r60, rep.r120, rep.r80min, rep.msPerTick);
    return rep;
}
}  // namespace

TEST("NPC-Dichte: um den Spieler sind genug Stadtbewohner") {
    const DensityReport off = measureDensity(0, 900.0f, true);
    const DensityReport on = measureDensity(game::NPC_BUBBLE_TARGET, 900.0f, true);
    CHECK(on.r30 >= float(game::NPC_BUBBLE_NEAR_TARGET) * 0.4f);
    CHECK(on.r60 > off.r60 * 1.5f);
    CHECK(on.r120 > off.r120);
    CHECK(on.r80min >= float(game::NPC_BUBBLE_TARGET) * 0.6f);
}

TEST("NPC-Dichte: Stadtbewohner bleiben deterministisch beim Nachruecken") {
    const DensityReport a = measureDensity(game::NPC_BUBBLE_TARGET, 240.0f);
    const DensityReport b = measureDensity(game::NPC_BUBBLE_TARGET, 240.0f);
    CHECK_EQ(a.hash, b.hash);
    CHECK_EQ(a.r60, b.r60);
}

TEST("NPC-Dichte: nachgerueckte Stadtbewohner erscheinen ausserhalb der Nahzone und nie im Nichts") {
    Town t(DENSITY_BLOCKS, 7, DENSITY_SHIFT);
    t.npcs->bubbleTarget = game::NPC_BUBBLE_TARGET;
    t.npcs->bubbleNearTarget = game::NPC_BUBBLE_NEAR_TARGET;
    t.npcs->populate(DENSITY_COUNT, DENSITY_HOUR, {});
    std::vector<Vec2> before;
    for (const game::Npc& n : t.npcs->npcs()) before.push_back(n.pos);
    t.world->update(0.5f, {});
    t.npcs->update(0.5f, DENSITY_HOUR, t.world.get(), &jobs());
    int moved = 0;
    for (size_t i = 0; i < before.size(); ++i) {
        const game::Npc& n = t.npcs->npcs()[i];
        if (length(n.pos - before[i]) < 20.0f) continue;
        ++moved;
        const float d = length(n.pos - t.spawn);
        CHECK(d >= game::NPC_BUBBLE_SPAWN_MIN_HIDDEN - 1.0f);
        CHECK(d <= game::NPC_BUBBLE_RADIUS + 1.0f);
        CHECK(!n.hidden && !n.indoors);
        CHECK(t.npcs->nav().nearestNode(n.pos) >= 0);
        CHECK(n.role != NpcRole::Guard && n.role != NpcRole::Vendor && n.role != NpcRole::Lamplighter);
    }
    CHECK(moved > 0);
    CHECK(moved <= game::NPC_BUBBLE_PER_PASS);
}

TEST("NPC-Dichte: Strassenbewohner spawnen auf Strassenknoten und nie auf Innenknoten") {
    game::CityNav nav;
    nav.nodes.push_back({{0.0f, 0.0f}, game::CityNav::NodeKind::Street});
    nav.nodes.push_back({{20.0f, 0.0f}, game::CityNav::NodeKind::Street});
    nav.edges.push_back({0, 1, 8.0f, game::CityNav::EdgeKind::Street});
    for (int i = 0; i < 40; ++i) {
        nav.nodes.push_back({{500.0f + float(i) * 4.0f, 500.0f}, game::CityNav::NodeKind::Indoor});
    }
    game::NpcWorld nw;
    game::NpcSim sim(nav, 42u, nw);
    sim.populate(24, 10.0f, {});
    CHECK_EQ(int(sim.npcs().size()), 24);
    for (const game::Npc& n : sim.npcs()) {
        CHECK(n.pos.x < 100.0f);
        CHECK(n.pos.y < 100.0f);
    }
}


TEST("Tueren: geschlossene Tuer blockiert, E oeffnet, Nachbar oeffnet sie kurz") {
    mm::AuthoredScene sc;
    mm::AuthoredBuilding b;
    b.use = "house";
    mm::AuthoredDoor dr;
    dr.outside = {0.0f, 0.0f, 1.4f};
    dr.inside = {0.0f, 0.0f, -1.5f};
    b.doors.push_back(dr);
    sc.buildings.push_back(b);
    game::DoorSystem doors;
    doors.build(sc);
    CHECK_EQ(int(doors.count()), 1);
    const game::WorldDoor& d = doors.doors()[0];
    CHECK(std::abs(d.center.x) < 1e-4f);
    CHECK(d.outward.y > 0.99f);
    CHECK(doors.blocksSegment({0.0f, 0.5f, 2.0f}, {0.0f, 0.5f, -2.0f}));
    mm::Vec3 pos{0.0f, 0.0f, d.center.z + 0.05f};
    mm::Vec2 vel{0.0f, -3.0f};
    CHECK(doors.resolveCollision(pos, vel, 0.4f, 1.8f));
    CHECK(pos.z > d.center.z + 0.5f);
    CHECK(vel.y > -1e-4f);
    const int near = doors.nearestDoor({0.3f, 0.0f, 2.0f});
    CHECK_EQ(near, 0);
    CHECK(!doors.doors()[0].open);
    CHECK(doors.toggle(near));
    for (int i = 0; i < 30; ++i) doors.update(0.05f);
    CHECK(doors.doors()[0].openFrac > 0.99f);
    CHECK(!doors.blocksSegment({0.0f, 0.5f, 2.0f}, {0.0f, 0.5f, -2.0f}));
    mm::Vec3 pass{0.0f, 0.0f, d.center.z + 0.05f};
    mm::Vec2 passVel{0.0f, -3.0f};
    CHECK(!doors.resolveCollision(pass, passVel, 0.4f, 1.8f));
    CHECK(!doors.toggle(near));
    for (int i = 0; i < 30; ++i) doors.update(0.05f);
    CHECK(doors.doors()[0].openFrac < 0.01f);
    doors.openTemporarily(near, 1.0f);
    for (int i = 0; i < 10; ++i) doors.update(0.05f);
    CHECK(doors.doors()[0].open);
    for (int i = 0; i < 60; ++i) doors.update(0.05f);
    CHECK(!doors.doors()[0].open);
    CHECK(doors.doors()[0].openFrac < 0.01f);
}

namespace {
struct LivelyTown {
    game::MapPlan plan;
    game::AuthoredMapData data;
    std::unique_ptr<game::WorldSim> world;
    std::unique_ptr<game::NpcSim> npcs;

    explicit LivelyTown(game::MapId id) {
        CHECK(mmtest::copyMap(id, plan, data));
        world = std::make_unique<game::WorldSim>(plan.hf, 7, [](float, float, float, std::vector<Collider>&) {});
        world->setMap(&plan);
        world->setAuthoredCollision(&data.collision);
        world->enemyGroupsTarget = 0;
        world->spawnPlayer("Held", world->findSpawn(plan.spawn.x, plan.spawn.y));
        game::NpcWorld surroundings;
        surroundings.colliders = [](float, float, float, std::vector<Collider>&) {};
        surroundings.blocked = [this](float x, float z) {
            float y = 0;
            return !data.collision.groundHeight(x, z, game::NO_HEIGHT, 0.0f, y);
        };
        surroundings.reachable = [](float, float) { return true; };
        surroundings.height = [this](float x, float z) {
            float y = data.scene.groundY;
            data.collision.groundHeight(x, z, game::NO_HEIGHT, 0.0f, y);
            return y;
        };
        surroundings.city = plan.city.interiors.empty() ? nullptr : &plan.city;
        npcs = std::make_unique<game::NpcSim>(data.cityNav, 11, std::move(surroundings));
        npcs->populate(game::NPC_DEFAULT_COUNT, 12.0f, game::districtRoleMix(id));
        npcs->bubbleTarget = game::NPC_BUBBLE_TARGET;
        npcs->bubbleNearTarget = game::NPC_BUBBLE_NEAR_TARGET;
    }
    void visit(Vec2 at, float seconds) {
        constexpr float TICK = 1.0f / 30.0f;
        game::Actor& hero = world->player();
        hero.anim.pos = {at.x, data.scene.groundY, at.y};
        npcs->bubbleTarget = int(float(game::NPC_BUBBLE_TARGET) * npcs->residentsAt(at));
        npcs->bubbleNearTarget = int(float(game::NPC_BUBBLE_NEAR_TARGET) * npcs->residentsAt(at));
        for (float t = 0; t < seconds; t += TICK) npcs->update(TICK, 12.0f, world.get());
    }
    int outdoorsWithin(Vec2 at, float radius) const {
        return int(std::count_if(npcs->npcs().begin(), npcs->npcs().end(), [&](const game::Npc& n) { return !n.hidden && !n.indoors && length(n.pos - at) < radius; }));
    }
    std::vector<Vec2> placesAcrossTheMap() const {
        constexpr float APART = 380.0f;
        std::vector<Vec2> places{plan.spawn};
        for (const auto& node : data.cityNav.nodes) {
            if (node.kind != game::CityNav::NodeKind::Sidewalk && node.kind != game::CityNav::NodeKind::Street) continue;
            if (std::all_of(places.begin(), places.end(), [&](Vec2 p) { return length(p - node.pos) > APART; })) places.push_back(node.pos);
        }
        return places;
    }
    int streetNodesNear(Vec2 at) const {
        return int(std::count_if(data.cityNav.nodes.begin(), data.cityNav.nodes.end(), [&](const auto& node) {
            return node.kind != game::CityNav::NodeKind::Indoor && node.kind != game::CityNav::NodeKind::Door && length(node.pos - at) < game::NPC_BUBBLE_RADIUS;
        }));
    }
};
}  // namespace

TEST("Stadtleben: auch weit weg vom Startplatz sind Leute auf der Strasse") {
    for (const game::MapId id : {game::MapId::Innenstadt, game::MapId::Hafenviertel}) {
        LivelyTown town(id);
        for (const Vec2 place : town.placesAcrossTheMap()) {
            town.visit(place, 12.0f);
            const int around = town.outdoorsWithin(place, game::NPC_BUBBLE_RADIUS), close = town.outdoorsWithin(place, 40.0f);
            const int nodes = town.streetNodesNear(place);
            if (around <= 40) std::printf("    %5.0f m vom Start: %3d Leute in 80 m, %3d in 40 m, %d Wegpunkte\n", double(length(place - town.plan.spawn)), around, close, nodes);
            CHECK(around > std::min(40, nodes / 3));
        }
    }
}

TEST("Stadtleben: der Titan leert nur die Strassen um sich herum") {
    LivelyTown town(game::MapId::Innenstadt);
    const Vec2 titan = town.plan.spawn;
    game::NpcSim::TownMood mood;
    mood.residents = 0.15f;
    mood.troubled = {titan};
    town.npcs->setMood(mood);
    const std::vector<Vec2> places = town.placesAcrossTheMap();
    const Vec2 far = *std::max_element(places.begin(), places.end(), [&](Vec2 a, Vec2 b) { return length(a - titan) < length(b - titan); });
    town.visit(titan, 20.0f);
    const int near = town.outdoorsWithin(titan, game::NPC_BUBBLE_RADIUS);
    town.visit(far, 20.0f);
    const int afar = town.outdoorsWithin(far, game::NPC_BUBBLE_RADIUS);
    std::printf("    beim Titanen %d Leute, weit weg %d\n", near, afar);
    CHECK(near < 40);
    CHECK(afar > 60);
}

TEST("Besatzung: Bewohner muessen arbeiten, ducken sich vor Aufsehern und jubeln, wenn sie frei sind") {
    Town town(9);
    for (int i = 0; i < 8; ++i) town.npcs->spawn(NpcRole::Worker, town.spawn + Vec2{float(i % 4) * 3, 6.0f + float(i / 4) * 3}, 12);
    const game::LabourPost post{1, town.spawn, 1.6f, false};
    town.npcs->setLabour({post});
    town.step(12, 60 * 25);
    CHECK_EQ(town.npcs->toilersAtWork(), game::NpcSim::TOILERS_PER_POST);
    auto toilers = [&](game::NpcPosture posture) {
        return std::count_if(town.npcs->npcs().begin(), town.npcs->npcs().end(), [&](const game::Npc& n) { return n.activity == NpcActivity::Toil && n.posture == posture; });
    };
    CHECK_EQ(toilers(game::NpcPosture::Cower), 0);
    const int overseer = town.addDraugr(town.spawn + Vec2{0, 2.6f});
    for (int tick = 0; tick < 60; ++tick) {
        town.world->find(overseer)->enemy.garrison = 1;
        town.world->find(overseer)->enemy.mode = game::EnemyMode::Calm;
        town.world->find(overseer)->anim.pos = {town.spawn.x, 0, town.spawn.y + 2.6f};
        town.npcs->update(1.0f / 60, 12, town.world.get());
    }
    CHECK_EQ(toilers(game::NpcPosture::Cower), game::NpcSim::TOILERS_PER_POST);
    town.world->removeActor(overseer);
    game::LabourPost freed = post;
    freed.freed = true;
    town.npcs->setLabour({freed});
    town.npcs->update(1.0f / 60, 12, nullptr);
    CHECK_EQ(toilers(game::NpcPosture::Wave), game::NpcSim::TOILERS_PER_POST);
    town.npcs->setLabour({});
    town.step(12, 60 * 10);
    CHECK_EQ(town.npcs->toilersAtWork(), 0);
}

TEST("Besatzung: vor friedlichen Besatzern flieht niemand") {
    Town town(9);
    const int walker = town.npcs->spawn(NpcRole::Worker, town.spawn, 12);
    const int overseer = town.addDraugr(town.spawn + Vec2{0, 3});
    for (int tick = 0; tick < 120; ++tick) {
        town.world->find(overseer)->enemy.garrison = 1;
        town.npcs->update(1.0f / 60, 12, town.world.get());
        CHECK(town.npcs->find(walker)->activity != NpcActivity::Flee);
    }
}
