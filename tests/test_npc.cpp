// NPC navigation, avoidance, schedule, reactions, determinism and cost (game/sim/nav.*, npc.*).
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>

#include "engine/core/jobs.hpp"
#include "game/content/items.hpp"
#include "game/content/model_cache.hpp"
#include "game/content/npc_wardrobe.hpp"
#include "game/sim/nav.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/stuck_probe.hpp"
#include "game/sim/world_sim.hpp"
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
    explicit Town(int blocks = 3, uint32_t seed = 7) {
        hf.seed = 1;
        world = std::make_unique<game::WorldSim>(hf, 1, [](float, float, float, std::vector<Collider>&) {});
        world->enemyGroupsTarget = 0;
        spawn = world->findSpawn(0, 0);
        world->spawnPlayer("P", spawn);
        const float size = float(blocks) * 33.0f;
        nav = game::makeTestTown(spawn - Vec2{size * 0.5f, size * 0.5f}, blocks, blocks);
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
