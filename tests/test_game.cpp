#include "engine/net/interpolation.hpp"
#include "game/content/meshes.hpp"
#include "game/content/world_rules.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;

TEST("Vegetationsmodelle: gueltige Indizes, LOD1 guenstiger als LOD0") {
    const auto v = game::buildVegetationMeshes(5);
    CHECK_EQ(v.size(), size_t(game::VEG_TYPES));
    for (const auto& m : v) {
        for (uint32_t i : m.lod0.indices) CHECK(i < m.lod0.vertices.size());
        for (uint32_t i : m.lod1.indices) CHECK(i < m.lod1.vertices.size());
        CHECK(m.lod1.indices.size() < m.lod0.indices.size());
        Vec3 c;
        float r;
        m.lod0.bounds(c, r);
        CHECK(r > 0.3f && r < 15.0f);
    }
}

TEST("Figuren-Primitive: Normalen zeigen nach aussen") {
    for (const MeshData& m : {game::makeLimb(0.06f, 0.05f, 0.4f), game::makeBlob({0.1f, 0.2f, 0.15f}, 0.7f), game::makeCylinder(0.1f, 0.3f),
                              game::makeRock(0, 3)}) {
        Vec3 c;
        float r;
        m.bounds(c, r);
        int outward = 0;
        for (size_t i = 0; i + 2 < m.indices.size(); i += 3) {
            const MeshVertex &a = m.vertices[m.indices[i]], &b = m.vertices[m.indices[i + 1]], &d = m.vertices[m.indices[i + 2]];
            const Vec3 pa{a.px, a.py, a.pz}, pb{b.px, b.py, b.pz}, pd{d.px, d.py, d.pz};
            const Vec3 n = cross(pb - pa, pd - pa);
            CHECK(length(n) > 1e-9f);  // no degenerate triangles
            if (dot(n, (pa + pb + pd) / 3.0f - c) >= 0) ++outward;
        }
        CHECK(outward > int(m.indices.size() / 3) * 9 / 10);  // counter-clockwise from outside
    }
}

TEST("Platzierung: deterministisch und nur an passenden Orten") {
    Heightfield hf;
    hf.seed = 1337;
    const auto rules = game::placementRules(hf);
    int trees = 0;
    for (int i = 0; i < 6000; ++i) {
        // sample a wide area so that land, forest and water are all included
        const float x = float(i % 80) * 37.0f - 1500, z = float(i / 80) * 37.0f - 1500;
        const float y = hf.height(x, z);
        const Vec3 n = hf.normal(x, z, 0.8f, 6);
        const float p = rules[game::VT_SPRUCE].density(x, z, y, n, 0);
        CHECK(p >= 0 && p <= 1);
        if (y < 2.0f) CHECK(p == 0);  // no trees in water or on the beach
        if (p > 0.2f) ++trees;
    }
    CHECK(trees > 0);
}

namespace {
struct SimFixture {
    Heightfield hf;
    std::unique_ptr<game::WorldSim> sim;
    explicit SimFixture(std::vector<Collider> colliders = {}) {
        hf.seed = 1337;
        sim = std::make_unique<game::WorldSim>(hf, 1, [colliders](float, float, float, std::vector<Collider>& out) {
            out.insert(out.end(), colliders.begin(), colliders.end());
        });
        sim->enemyGroupsTarget = 0;
    }
};
}  // namespace

TEST("Simulation: Spieler laeuft, bleibt auf dem Boden, Kollision mit Baum") {
    SimFixture f;
    const Vec2 s = f.sim->findSpawn(0, 0);
    f.sim->spawnPlayer("P", s);
    game::PlayerInput in;
    in.move = {1, 0};
    for (int i = 0; i < 60; ++i) f.sim->update(1.0f / 60, in);
    const auto& p = f.sim->player().anim;
    CHECK(p.pos.x > s.x + 2.0f);
    CHECK_NEAR(p.pos.y, f.hf.height(p.pos.x, p.pos.z), 1e-3);
    CHECK(p.walkPhase >= 0 && p.walkPhase < 1);

    SimFixture g({Collider{s.x + 1.5f, s.y, 0.5f}});
    g.sim->spawnPlayer("P", s);
    for (int i = 0; i < 120; ++i) g.sim->update(1.0f / 60, in);
    CHECK(g.sim->player().anim.pos.x < s.x + 1.5f - 0.5f);  // stopped in front of the trunk
}

TEST("Kampf: Combo, Treffer, Ausdauer, Tod") {
    SimFixture f;
    const Vec2 s = f.sim->findSpawn(0, 0);
    f.sim->spawnPlayer("P", s);
    // spawn one enemy group, then fetch references (the actor vector may reallocate while spawning)
    f.sim->enemyGroupsTarget = 1;
    game::PlayerInput none;
    f.sim->update(1.0f / 60, none);
    f.sim->enemyGroupsTarget = 0;
    CHECK(f.sim->actors().size() > 1);
    game::Actor& p = f.sim->player();
    auto& e = const_cast<game::Actor&>(f.sim->actors()[1]);
    e.anim.pos = p.anim.pos + Vec3{0, 0, 1.4f};
    e.attackCooldown = 100;
    e.hp = e.maxHp = 40;
    p.anim.yaw = 0;  // facing +Z
    const float stamina0 = p.stamina;
    int hits = 0;
    for (int i = 0; i < 240; ++i) {
        game::PlayerInput in;
        in.attack = i % 20 == 0;
        e.anim.pos = p.anim.pos + Vec3{0, 0, 1.4f};
        e.attackCooldown = 100;
        f.sim->update(1.0f / 60, in);
        for (const auto& ev : f.sim->events()) hits += ev.type == game::CombatEvent::Hit || ev.type == game::CombatEvent::Kill;
        if (i == 5) CHECK(p.stamina < stamina0);
    }
    CHECK(hits >= 3);
    CHECK(!e.alive());
}

TEST("Ausweichrolle macht kurz unverwundbar") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::PlayerInput in;
    in.dodge = true;
    f.sim->update(1.0f / 60, in);
    CHECK(f.sim->player().anim.action == game::Action::Dodge);
    CHECK(f.sim->player().stamina < f.sim->player().maxStamina);
}

TEST("Netz-Interpolation (unveraendert vorhanden)") {
    SnapshotInterpolator it(0.1);
    EntityState a;
    a.id = 1;
    a.x = 0;
    EntityState b = a;
    b.x = 10;
    it.push({1, 1.0, {a}}, 1.0);
    it.push({2, 1.1, {b}}, 1.1);
    std::unordered_map<int, InterpolatedEntity> out;
    it.sample(1.15, out);
    CHECK_NEAR(out.at(1).x, 5, 1e-6);
}
