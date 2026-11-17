#include <memory>
#include "engine/core/jobs.hpp"
#include "engine/net/interpolation.hpp"
#include "game/content/appearance.hpp"
#include "game/content/characters.hpp"
#include "game/content/meshes.hpp"
#include "game/content/world_rules.hpp"
#include "game/sim/world_sim.hpp"
#include "game/sim/dungeon.hpp"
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
                              game::makeRock(0, 3), game::makeBox(), game::makeObelisk()}) {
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

// ---------------------------------------------------------------------------- dungeon / instances

namespace {
struct DungeonFixture {
    Heightfield hf;
    game::DungeonLayout layout;
    std::unique_ptr<game::WorldSim> sim;
    DungeonFixture() {
        hf.seed = 1337;
        sim = std::make_unique<game::WorldSim>(hf, 1, [](float, float, float, std::vector<Collider>&) {});
        sim->enemyGroupsTarget = 0;
        const Vec2 spawn = sim->findSpawn(0, 0);
        layout = game::generateDungeon(hf, spawn, 7);
        sim->setDungeon(&layout);
        sim->spawnPlayer("Test", sim->findSpawn(0, 0));
    }
    void step(float seconds, game::PlayerInput in = {}) {
        for (int i = 0; i < int(seconds * 60); ++i) sim->update(1.0f / 60.0f, in);
    }
    game::Actor* boss() { return sim->find(sim->run().bossId); }
};
}  // namespace

TEST("Dungeon: deterministisch, zusammenhaengend, ueber dem Gelaende") {
    Heightfield hf;
    hf.seed = 1337;
    const game::DungeonLayout a = game::generateDungeon(hf, {0, 0}, 7), b = game::generateDungeon(hf, {0, 0}, 7);
    CHECK_EQ(a.rooms.size(), b.rooms.size());
    CHECK_EQ(a.props.size(), b.props.size());
    CHECK(a.rooms.back().kind == game::RoomKind::BossArena && a.rooms.front().kind == game::RoomKind::Entrance);
    // flood fill over touching rooms reaches the boss arena from the entrance
    std::vector<bool> seen(a.rooms.size(), false);
    std::vector<size_t> open{0};
    seen[0] = true;
    while (!open.empty()) {
        const size_t i = open.back();
        open.pop_back();
        for (size_t j = 0; j < a.rooms.size(); ++j)
            if (!seen[j] && a.rooms[i].r.overlaps(a.rooms[j].r, 0.02f)) seen[j] = true, open.push_back(j);
    }
    CHECK(seen.back());
    // rooms never overlap except where they touch at a doorway
    for (size_t i = 0; i < a.rooms.size(); ++i)
        for (size_t j = i + 1; j < a.rooms.size(); ++j) CHECK(!a.rooms[i].r.overlaps(a.rooms[j].r, -0.05f));
    // the floor is above the terrain everywhere, entrance/packs/boss are walkable, the portal is outside
    for (const game::Room& r : a.rooms)
        for (float z = r.r.z0; z <= r.r.z1; z += 2)
            for (float x = r.r.x0; x <= r.r.x1; x += 2) CHECK(hf.height(x, z) < a.floorY);
    CHECK(a.walkable(a.entrance.x, a.entrance.y, 0.4f));
    CHECK(a.walkable(a.bossPos.x, a.bossPos.y, 0.4f));
    for (const game::PackSpawn& p : a.packs) CHECK(a.walkable(p.pos.x, p.pos.y, 0.4f));
    CHECK(!a.walkable(a.portal.x, a.portal.y) && !a.onPlatform(a.portal.x, a.portal.y));
    CHECK(a.seal.width() > 0.5f && a.seal.depth() > 0.5f);
}

TEST("Instanz: Portal startet den Lauf mit Gruppe, Meuten und Boss") {
    DungeonFixture f;
    f.sim->player().anim.pos = {f.layout.portal.x, f.hf.height(f.layout.portal.x, f.layout.portal.y), f.layout.portal.y};
    CHECK(f.sim->nearPortal());
    game::PlayerInput e;
    e.interact = true;
    f.sim->update(1.0f / 60.0f, e);
    const game::InstanceRun& run = f.sim->run();
    CHECK(run.active && run.sealed && !run.bossEngaged);
    int companions = 0, enemies = 0;
    for (const game::Actor& a : f.sim->actors()) {
        if (a.faction == game::Faction::Player && a.role != game::Role::Hero) ++companions;
        if (a.faction == game::Faction::Draugr) ++enemies;
    }
    CHECK_EQ(companions, 3);
    CHECK(enemies > 6 && f.boss() != nullptr);
    CHECK(run.trashRequired > 0 && run.trashRequired <= run.trashTotal);
    CHECK_NEAR(f.sim->player().anim.pos.y, f.layout.floorY, 1e-3);
}

TEST("Instanz: Waende halten die Gruppe auf dem Plateau, Begleiter folgen") {
    DungeonFixture f;
    f.sim->enterInstance();
    game::PlayerInput in;
    in.move = {0, -1};  // straight into the entrance's back wall
    f.step(4.0f, in);
    const Vec3 p = f.sim->player().anim.pos;
    CHECK(f.layout.walkable(p.x, p.z));
    CHECK_NEAR(p.y, f.layout.floorY, 1e-3);
    in.move = {1, 0};
    f.step(3.0f, in);
    for (const game::Actor& a : f.sim->actors())
        if (a.faction == game::Faction::Player) {
            CHECK(f.layout.walkable(a.anim.pos.x, a.anim.pos.z));
            CHECK(length(Vec2{a.anim.pos.x - f.sim->player().anim.pos.x, a.anim.pos.z - f.sim->player().anim.pos.z}) < 8.0f);
        }
}

TEST("Telegraph: trifft nur innerhalb, Ausweichrolle schuetzt") {
    game::Telegraph cone;
    cone.shape = game::Telegraph::Cone;
    cone.center = {0, 0};
    cone.yaw = 0;  // +z
    cone.radius = 5;
    cone.halfAngle = 0.5f;
    CHECK(cone.contains({0, 3}) && !cone.contains({0, -3}) && !cone.contains({4, 1}) && !cone.contains({0, 6}));
    game::Telegraph ring;
    ring.shape = game::Telegraph::Ring;
    ring.inner = 4;
    ring.radius = 10;
    CHECK(!ring.contains({1, 1}) && ring.contains({6, 0}) && !ring.contains({11, 0}));

    // the boss's eruptions under every party member: whoever rolls at the right moment takes nothing
    DungeonFixture f;
    f.sim->enterInstance();
    game::InstanceRun& run = f.sim->run();
    run.sealed = false;
    game::Actor& p = f.sim->player();
    p.anim.pos = {f.layout.bossPos.x, f.layout.floorY, f.layout.bossPos.y - 9.0f};
    f.step(0.2f);
    CHECK(run.bossEngaged);
    const float hpBefore = p.hp;
    // wait until a telegraph covers the hero, then roll just before it resolves
    bool rolled = false;
    for (int i = 0; i < 60 * 20 && !rolled; ++i) {
        game::PlayerInput in;
        for (const game::Telegraph& t : f.sim->telegraphs())
            if (!t.heal && t.contains({f.sim->player().anim.pos.x, f.sim->player().anim.pos.z}) && t.windup - t.time < 0.1f) in.dodge = rolled = true;
        f.sim->player().hp = f.sim->player().maxHp;  // isolate the roll from melee damage
        f.sim->update(1.0f / 60.0f, in);
    }
    CHECK(rolled);
    f.step(0.15f);
    CHECK(f.sim->player().hp >= std::min(hpBefore, f.sim->player().maxHp) - 30.0f);  // the telegraph (38+) did not land
}

TEST("Instanz: Trash oeffnet das Siegel, Boss Phase 2, Truhe und Schluesselstufe") {
    DungeonFixture f;
    f.sim->enterInstance();
    const int key = f.sim->run().keyLevel;
    // clear the trash
    for (game::Actor& a : f.sim->actors())
        if (a.faction == game::Faction::Draugr && a.kind != game::EnemyKind::Boss) a.hp = 1;
    for (game::Actor& a : f.sim->actors())
        if (a.faction == game::Faction::Draugr && a.kind != game::EnemyKind::Boss) {
            a.engaged = true;
            a.anim.pos = f.sim->player().anim.pos + Vec3{1, 0, 0};
        }
    // swing until everything near is dead (hero attacks, companions help)
    game::PlayerInput atk;
    for (int i = 0; i < 60 * 30 && f.sim->run().sealed; ++i) {
        for (game::Actor& a : f.sim->actors())
            if (a.faction == game::Faction::Draugr && a.kind != game::EnemyKind::Boss && a.alive()) a.hp = std::min(a.hp, 1.0f);
        atk.attack = i % 20 == 0;
        f.sim->update(1.0f / 60.0f, atk);
    }
    CHECK(!f.sim->run().sealed);
    CHECK(f.sim->run().trash >= f.sim->run().trashRequired);
    // engage the boss, drop her below half: two adds once
    f.sim->player().anim.pos = {f.layout.bossPos.x, f.layout.floorY, f.layout.bossPos.y - 6.0f};
    f.step(0.1f);
    CHECK(f.sim->run().bossEngaged);
    f.boss()->hp = f.boss()->maxHp * 0.45f;
    f.step(0.1f);
    CHECK_EQ(f.boss()->phase, 2);
    int adds = 0;
    for (const game::Actor& a : f.sim->actors()) adds += a.pack == -2 ? 1 : 0;
    CHECK_EQ(adds, 2);
    f.step(0.1f);
    adds = 0;
    for (const game::Actor& a : f.sim->actors()) adds += a.pack == -2 ? 1 : 0;
    CHECK_EQ(adds, 2);  // only once
    // kill her: completion in time upgrades the key, the chest drops loot and better gear
    f.boss()->hp = 1;
    for (int i = 0; i < 60 * 10 && !f.sim->run().completed; ++i) {
        f.boss()->hp = std::min(f.boss()->hp, 1.0f);
        f.sim->player().hp = f.sim->player().maxHp;
        f.sim->player().anim.pos = f.boss()->anim.pos + Vec3{0, 0, -1.5f};
        f.sim->player().anim.yaw = 0;
        atk.attack = i % 20 == 0;
        f.sim->update(1.0f / 60.0f, atk);
    }
    CHECK(f.sim->run().completed && f.sim->run().inTime);
    CHECK(f.sim->run().keyLevel > key);
    const float gear = f.sim->gearScore();
    f.sim->player().anim.pos = {f.layout.bossPos.x, f.layout.floorY, f.layout.bossPos.y + 1.0f};
    CHECK(f.sim->nearChest());
    game::PlayerInput e;
    e.interact = true;
    f.sim->update(1.0f / 60.0f, e);
    CHECK(f.sim->run().chestOpened && !f.sim->run().loot.empty());
    CHECK(f.sim->gearScore() > gear);
    f.sim->update(1.0f / 60.0f, e);  // second press leaves the instance
    CHECK(!f.sim->run().active);
    for (const game::Actor& a : f.sim->actors()) CHECK(!a.instance);
}

TEST("Instanz: Wipe setzt Gruppe an den Eingang und den Boss zurueck") {
    DungeonFixture f;
    f.sim->enterInstance();
    f.sim->run().sealed = false;
    f.sim->player().anim.pos = {f.layout.bossPos.x, f.layout.floorY, f.layout.bossPos.y - 6.0f};
    f.step(0.1f);
    CHECK(f.sim->run().bossEngaged);
    f.boss()->hp = f.boss()->maxHp * 0.7f;
    for (game::Actor& a : f.sim->actors())
        if (a.faction == game::Faction::Player) a.hp = 0, a.anim.action = game::Action::Death;
    f.step(5.0f);
    CHECK(!f.sim->run().bossEngaged);
    CHECK_NEAR(f.boss()->hp, f.boss()->maxHp, 1.0);
    const Vec3 p = f.sim->player().anim.pos;
    CHECK(f.sim->player().alive() && length(Vec2{p.x - f.layout.entrance.x, p.z - f.layout.entrance.y}) < 3.0f);
    // (deaths are counted in the damage path; this test kills the party directly)
}

namespace {
mm::JobSystem& testJobs() {
    static mm::JobSystem jobs;
    return jobs;
}
const std::vector<game::CharacterModel>& allCharacters() {
    static const std::vector<game::CharacterModel> models = [] {
        std::vector<game::CharacterModel> v;
        for (int a = 0; a < int(game::Archetype::Count); ++a) v.push_back(game::buildCharacter(game::Archetype(a), {game::CharacterModel::LODS, &testJobs()}));
        return v;
    }();
    return models;
}
void checkSkinned(const game::CharacterLod& lod) {
    const size_t bones = game::humanoidRig().skel.size();
    for (const MeshData& md : lod.slots) {
        CHECK_EQ(md.skin.size(), md.vertices.size());
        for (uint32_t i : md.indices) CHECK(i < md.vertices.size());
        for (const SkinInfluence& s : md.skin) {
            int sum = 0;
            for (int k = 0; k < 4; ++k) {
                sum += s.weight[k];
                CHECK(s.bone[k] < bones);
            }
            CHECK_EQ(sum, 255);
        }
    }
}
}  // namespace

TEST("Figuren: Haut-Gewichte gueltig, Knochen im Rig, Budget je LOD") {
    for (int a = 0; a < int(game::Archetype::Count); ++a) {
        const game::CharacterModel& m = allCharacters()[size_t(a)];
        CHECK(m.lods[0].slots[game::SKIN].vertices.size() > 500);  // every character shows a face
        CHECK(m.lods[0].triangles() < 70000);
        CHECK(m.lods[1].triangles() < m.lods[0].triangles() / 3);
        CHECK(m.lods[2].triangles() < m.lods[1].triangles() / 2);
        CHECK(m.lods[2].triangles() > 500);  // still a figure, not a few blobs
        CHECK(!m.rigid.empty());                                    // and carries a weapon
        for (const game::CharacterLod& lod : m.lods) checkSkinned(lod);
    }
}

TEST("Figuren: Kopf folgt dem Kopfknochen, Haende der Hand") {
    const game::HumanoidRig& r = game::humanoidRig();
    const game::CharacterModel& m = allCharacters()[size_t(game::Archetype::Scrapper)];
    std::vector<Mat4> bind;  // the model's own bind pose (MakeHuman bodies refit the skeleton)
    for (const Mat4& inv : m.inverseBind) bind.push_back(inv.inverse());
    const game::CharacterLod& lod = m.lods[0];
    // forehead, crown and fist (whichever layer is outermost there) must follow their bone alone
    const Vec3 crown = bind[size_t(r.head)].transformPoint({0, 0.17f, 0.02f});
    const Vec3 fist = bind[size_t(r.hand[1])].transformPoint({0, -0.075f, 0.006f});  // fist centre, 7.5 cm from the wrist
    int checkedHead = 0, checkedHand = 0;
    for (const MeshData& md : lod.slots)
        for (size_t i = 0; i < md.vertices.size(); ++i) {
            const Vec3 p{md.vertices[i].px, md.vertices[i].py, md.vertices[i].pz};
            const SkinInfluence& s = md.skin[i];
            if (length(p - crown) < 0.06f) {
                CHECK_EQ(int(s.bone[0]), r.head);
                CHECK(s.weight[0] > 200);
                ++checkedHead;
            }
            if (length(p - fist) < 0.05f) {
                CHECK_EQ(int(s.bone[0]), r.hand[1]);
                ++checkedHand;
            }
        }
    CHECK(checkedHead > 50);
    CHECK(checkedHand > 10);
}

TEST("Figuren: Bindepose-Skinning ist die Identitaet, Generierung deterministisch") {
    const auto& bind = game::characterBindPose();
    const auto& inv = game::characterInverseBind();
    for (size_t i = 0; i < bind.size(); ++i) {
        const Vec3 p = (bind[i] * inv[i]).transformPoint({0.3f, 1.2f, -0.4f});
        CHECK_NEAR(p.x, 0.3, 1e-4);
        CHECK_NEAR(p.y, 1.2, 1e-4);
        CHECK_NEAR(p.z, -0.4, 1e-4);
    }
    const game::CharacterModel again = game::buildCharacter(game::Archetype::Hero);  // single-threaded: same result
    const game::CharacterModel& first = allCharacters()[size_t(game::Archetype::Hero)];
    for (int s = 0; s < game::SLOT_COUNT; ++s) {
        CHECK_EQ(again.lods[0].slots[size_t(s)].vertices.size(), first.lods[0].slots[size_t(s)].vertices.size());
        CHECK(again.lods[0].slots[size_t(s)].indices == first.lods[0].slots[size_t(s)].indices);
    }
}

TEST("Aussehen: Kodierung verlustfrei, Hex, Hash stabil") {
    for (int sp = 0; sp < int(game::Species::Count); ++sp)
        for (uint32_t seed = 1; seed < 6; ++seed) {
            const game::Appearance a = game::randomAppearance(game::Species(sp), seed);
            game::Appearance b;
            CHECK(game::Appearance::decode(a.encode(), b));
            CHECK(a == b);
            game::Appearance c;
            CHECK(game::Appearance::fromHex(a.toHex(), c));
            CHECK(a == c);
            CHECK_EQ(a.hash(), c.hash());
            CHECK(a.encode().size() < 90);
        }
    game::Appearance x;
    CHECK(!game::Appearance::decode({}, x));
    CHECK(!game::Appearance::fromHex("zz", x));
    CHECK(game::randomAppearance(game::Species::Ratfolk, 3) == game::randomAppearance(game::Species::Ratfolk, 3));
    CHECK(!(game::randomAppearance(game::Species::Ratfolk, 3) == game::randomAppearance(game::Species::Ratfolk, 4)));
}

TEST("Aussehen: sanitize begrenzt jedes Feld, Automaten ohne Haare") {
    game::Appearance a;
    a.species = game::Species::Automaton;
    a.colours.fill(255);
    a.styles.fill(255);
    a.prosthetics.fill(255);
    a.sanitize();
    for (int c = 0; c < game::C_COUNT; ++c) CHECK(a.colours[size_t(c)] < game::paletteSize(game::ColourSlot(c), a.species));
    for (int k = 0; k < int(game::StyleCategory::Count); ++k) CHECK(a.styles[size_t(k)] < game::styleOptions(game::StyleCategory(k)));
    for (int p = 0; p < game::P_COUNT; ++p) CHECK(a.prosthetics[size_t(p)] < game::prostheticModels(game::ProstheticSlot(p)));
    CHECK(a.hair() == game::Hair::Bald);
    CHECK(a.facialHair() == game::FacialHair::None);
    for (int sp = 0; sp < int(game::Species::Count); ++sp)
        for (int i = 0; i < game::presetCount(game::Species(sp)); ++i) {
            const game::Appearance p = game::presetAppearance(game::Species(sp), i);
            game::Appearance q = p;
            q.sanitize();
            CHECK(p == q);  // presets are valid as they are
            CHECK(!game::augmentStats(p).overloaded());
        }
}

TEST("Prothesen: Werte, Druck und Ueberlast") {
    game::Appearance a;  // natural human
    const game::AugmentStats base = game::augmentStats(a);
    CHECK_EQ(base.pressure, 0);
    CHECK_NEAR(base.damage, 1.0, 1e-6);
    a.prosthetics[game::P_ARM_R] = 2;  // piston arm: more damage
    const game::AugmentStats piston = game::augmentStats(a);
    CHECK(piston.damage > base.damage);
    CHECK(piston.pressure > 0);
    a.prosthetics[game::P_ARM_L] = 3;
    a.prosthetics[game::P_SPINE] = 1;
    a.prosthetics[game::P_LEG_L] = 2;
    a.prosthetics[game::P_LEG_R] = 2;
    const game::AugmentStats heavy = game::augmentStats(a);
    CHECK(heavy.overloaded());
    CHECK(heavy.staminaRegen < base.staminaRegen);  // overload costs stamina regeneration
    a.prosthetics[game::P_CORE] = 1;                // boiler heart adds capacity
    CHECK(game::augmentStats(a).capacity > heavy.capacity);
    game::Appearance bot;
    bot.species = game::Species::Automaton;
    CHECK(game::augmentStats(bot).capacity > base.capacity);
}

TEST("Figuren: jede Spezies und Zufallsfiguren bauen gueltige Modelle") {
    for (int sp = 0; sp < int(game::Species::Count); ++sp)
        for (uint32_t seed : {11u, 12u}) {
            const game::Appearance a = game::randomAppearance(game::Species(sp), seed);
            const game::CharacterModel m = game::buildCharacter(a, {1, &testJobs()});
            CHECK_EQ(m.lodCount, 1);
            CHECK(m.lods[0].triangles() > 5000);
            CHECK(m.lods[0].triangles() < 90000);
            CHECK(m.lods[1].triangles() == 0);
            checkSkinned(m.lods[0]);
        }
    // prosthetic limbs replace the natural ones: less skin, more metal
    game::Appearance a = game::presetAppearance(game::Species::Human, 0);  // rolled-up sleeves: bare forearms
    a.prosthetics[game::P_ARM_R] = 0;
    a.styles[size_t(game::StyleCategory::Handwear)] = 0;
    const game::CharacterModel natural = game::buildCharacter(a, {1, &testJobs()});
    a.prosthetics[game::P_ARM_L] = 2;
    a.prosthetics[game::P_ARM_R] = 2;
    const game::CharacterModel mech = game::buildCharacter(a, {1, &testJobs()});
    CHECK(mech.lods[0].slots[game::METAL].indices.size() > natural.lods[0].slots[game::METAL].indices.size());
    CHECK(mech.lods[0].slots[game::SKIN].indices.size() < natural.lods[0].slots[game::SKIN].indices.size());
}

// ------------------------------------------------------------------ steam city
#include "game/content/city.hpp"

namespace {
const game::CityPlan& testCity() {
    static const game::CityPlan p = [] {
        Heightfield hf;
        hf.seed = 1337;
        return game::planCity(hf, 1337);
    }();
    return p;
}
}  // namespace

TEST("Stadt: Plan ist deterministisch") {
    Heightfield hf;
    hf.seed = 1337;
    const game::CityPlan a = game::planCity(hf, 1337), &b = testCity();
    CHECK_EQ(a.buildings.size(), b.buildings.size());
    CHECK_EQ(a.props.size(), b.props.size());
    CHECK_EQ(a.lights.size(), b.lights.size());
    CHECK(a.buildings.size() > 150);
    for (size_t i = 0; i < a.buildings.size(); ++i) {
        CHECK_EQ(a.buildings[i].r.x0, b.buildings[i].r.x0);
        CHECK_EQ(a.buildings[i].storeys, b.buildings[i].storeys);
        CHECK(a.buildings[i].storeys >= 1 && a.buildings[i].storeys <= 10);
    }
    CHECK_EQ(a.spawn.x, b.spawn.x);
    CHECK(!a.lights.empty() && !a.steam.empty());
}

TEST("Stadt: Grundstuecke ueberlappen weder Strassen noch einander") {
    const game::CityPlan& p = testCity();
    for (size_t i = 0; i < p.buildings.size(); ++i) {
        const game::Rect& r = p.buildings[i].r;
        CHECK(p.inner.contains(r.x0, r.z0) && p.inner.contains(r.x1, r.z1));
        for (const game::CityStreet& s : p.streets) CHECK(!s.r.overlaps(r, -0.01f));
        CHECK(!p.plaza.overlaps(r, -0.01f));
        CHECK(!p.dungeonSite.area.overlaps(r, -0.01f));
        for (size_t j = i + 1; j < p.buildings.size(); ++j) CHECK(!p.buildings[j].r.overlaps(r, -0.01f));
    }
}

TEST("Stadt: Spawn auf der Strasse, nicht im Gebaeude; Waende blockieren") {
    const game::CityPlan& p = testCity();
    CHECK(p.onStreet(p.spawn.x, p.spawn.y));
    CHECK(!p.blocked(p.spawn.x, p.spawn.y, 0.5f));
    std::vector<Collider> cs;
    p.colliders(p.spawn.x, p.spawn.y, 2.0f, cs);
    for (const Collider& c : cs) CHECK(length(Vec2{c.x - p.spawn.x, c.z - p.spawn.y}) > c.radius + 0.4f);
    size_t bi = 0;  // a tenement whose -z side is a street front with free sidewalk in front of its middle
    for (size_t i = 0; i < p.buildings.size(); ++i) {
        const game::CityBuilding& o = p.buildings[i];
        const Vec2 m{o.r.center().x, o.r.z0 - 1.5f};
        std::vector<Collider> near;
        p.colliders(m.x, m.y, 2.5f, near);
        if ((o.street & 1) && o.kind == game::BuildingKind::Tenement && near.empty() && !p.blocked(m.x, m.y, 0.5f)) {
            bi = i;
            break;
        }
    }
    const game::CityBuilding& b = p.buildings[bi];
    const Vec2 c = b.r.center();
    CHECK(p.blocked(c.x, c.y));
    CHECK_EQ(p.buildingAt(c.x, c.y), int(bi));
    // the sim stops a walker at the facade
    Heightfield hf;
    hf.seed = 1337;
    hf.plateau = p.plateau;
    game::WorldSim sim(hf, 1337, [](float, float, float, std::vector<Collider>&) {});
    sim.setCity(&p);
    sim.enemyGroupsTarget = 0;
    const Vec2 start{c.x, b.r.z0 - 2.0f};
    sim.spawnPlayer("Test", start);
    game::PlayerInput in;
    in.move = {0, 1};
    for (int i = 0; i < 180; ++i) sim.update(1.0f / 60.0f, in);
    CHECK(sim.player().anim.pos.z < b.r.z0);
    CHECK(sim.player().anim.pos.z > b.r.z0 - 1.0f);
}

TEST("Stadt: Gelaende im Bezirk flach auf Strassenniveau") {
    const game::CityPlan& p = testCity();
    Heightfield hf;
    hf.seed = 1337;
    hf.plateau = p.plateau;
    for (float z = p.bounds.z0; z <= p.bounds.z1; z += 7.3f)
        for (float x = p.bounds.x0; x <= p.bounds.x1; x += 7.3f) CHECK_EQ(hf.height(x, z), p.groundY);
    CHECK(p.groundY > Heightfield::SEA_LEVEL + 3.0f);
}

TEST("Stadt: Wegenetz zusammenhaengend, jeder POI erreichbar") {
    const game::CityPlan& p = testCity();
    const game::CityNav nav = game::cityNav(p);
    CHECK(nav.nodes.size() > 100);
    CHECK(nav.pois.size() > 50);
    std::vector<std::vector<int>> adj(nav.nodes.size());
    for (const auto& e : nav.edges) {
        CHECK(e.a >= 0 && e.b >= 0 && size_t(e.a) < nav.nodes.size() && size_t(e.b) < nav.nodes.size());
        adj[size_t(e.a)].push_back(e.b);
        adj[size_t(e.b)].push_back(e.a);
    }
    std::vector<char> seen(nav.nodes.size(), 0);
    std::vector<int> stack{0};
    seen[0] = 1;
    while (!stack.empty()) {
        const int n = stack.back();
        stack.pop_back();
        for (int m : adj[size_t(n)])
            if (!seen[size_t(m)]) seen[size_t(m)] = 1, stack.push_back(m);
    }
    size_t reached = 0;
    for (char s : seen) reached += s ? 1 : 0;
    CHECK_EQ(reached, nav.nodes.size());
    for (const auto& n : nav.nodes) CHECK(!p.blocked(n.pos.x, n.pos.y));
    for (const auto& poi : nav.pois) {
        CHECK(poi.node >= 0);
        if (poi.node < 0) continue;
        CHECK(!p.blocked(poi.pos.x, poi.pos.y));
        CHECK(length(nav.nodes[size_t(poi.node)].pos - poi.pos) < 40.0f);
    }
    int kinds[8] = {};
    for (const auto& poi : nav.pois) kinds[int(poi.kind)]++;
    for (int k : kinds) CHECK(k > 0);  // every POI kind occurs
}

#include <cstring>

#include "game/content/buildings.hpp"
#include "game/content/materials.hpp"

TEST("Stadt: Baukasten hat gueltige Meshes in jeder LOD-Stufe") {
    const std::vector<game::KitPiece> kit = game::buildCityKit();
    CHECK_EQ(int(kit.size()), game::PIECE_COUNT);
    for (const game::KitPiece& k : kit) {
        CHECK(!k.lod[0].indices.empty());
        CHECK(k.lodDistance[0] <= k.lodDistance[1]);
        CHECK(k.lod[2].indices.empty());  // two LOD levels; the far one is already a handful of quads
        for (const mm::MeshData& m : k.lod) {
            CHECK_EQ(m.indices.size() % 3, size_t(0));
            for (uint32_t i : m.indices) CHECK(i < m.vertices.size());
            for (const mm::MeshVertex& v : m.vertices) CHECK(std::isfinite(v.px) && std::isfinite(v.py) && std::isfinite(v.pz));
        }
    }
}

TEST("Stadt: Instanzen nach Typ sortiert, jedes Gebaeude hat einen Koerper") {
    const game::CityPlan& p = testCity();
    const std::vector<mm::StaticInstance> inst = game::cityInstances(p);
    CHECK(inst.size() > p.buildings.size() * 10);
    CHECK(inst.size() < 120000);
    int bodies = 0;
    for (size_t i = 0; i < inst.size(); ++i) {
        if (i > 0) CHECK(inst[i - 1].params[0] <= inst[i].params[0]);
        for (float f : inst[i].m) CHECK(std::isfinite(f));
        if (int(inst[i].params[0]) == int(game::Piece::Box) && inst[i].params[3] == float(game::C_BRICK)) ++bodies;
    }
    CHECK_EQ(bodies, int(p.buildings.size()));
    // deterministic
    const std::vector<mm::StaticInstance> again = game::cityInstances(p);
    CHECK_EQ(again.size(), inst.size());
    CHECK(std::memcmp(again.data(), inst.data(), inst.size() * sizeof(mm::StaticInstance)) == 0);
}

TEST("Stadt: Seeds 1-20 - trockener Bauplatz, Spawns erreichbar, keine Gegner im Haus, Dungeon daneben") {
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        Heightfield hf;
        hf.seed = seed;
        const game::CityPlan p = game::planCity(hf, seed ^ 0xc17du);
        // dry site on moderate ground
        CHECK(p.groundY >= 4.5f && p.groundY <= 55.0f);
        int wet = 0, samples = 0;  // the search samples every 22 m; a finer grid may catch a pond's edge
        for (float z = p.inner.z0; z <= p.inner.z1; z += 10)
            for (float x = p.inner.x0; x <= p.inner.x1; x += 10) ++samples, wet += hf.naturalHeight(x, z, 6) < 3.0f ? 1 : 0;
        CHECK(wet * 100 <= samples);
        // the mask: spawn and plaza reachable, building interiors not, streets mostly
        CHECK(p.reachable(p.spawn.x, p.spawn.y));
        int plazaFree = 0, plazaCells = 0;  // most of the plaza (monument and stalls excepted)
        for (float z = p.plaza.z0 + 1; z < p.plaza.z1; z += 2)
            for (float x = p.plaza.x0 + 1; x < p.plaza.x1; x += 2) ++plazaCells, plazaFree += p.reachable(x, z) ? 1 : 0;
        CHECK(plazaFree * 10 >= plazaCells * 8);
        for (const game::CityBuilding& b : p.buildings) CHECK(!p.reachable(b.r.center().x, b.r.center().y));
        const game::CityNav nav = game::cityNav(p);
        int streetNodes = 0, reached = 0;
        for (const game::CityNav::Node& n : nav.nodes) {
            if (n.kind == game::CityNav::NodeKind::Door) continue;
            ++streetNodes;
            reached += p.reachable(n.pos.x, n.pos.y) ? 1 : 0;
        }
        CHECK(reached * 100 >= streetNodes * 95);
        // spawn, respawns and enemy groups
        hf.plateau = p.plateau;
        // the undercity is found next to the district on the first try
        const game::DungeonLayout dg = game::generateDungeon(hf, game::cityDungeonSite(p).pos, seed ^ 0x5eedu);
        CHECK(!dg.bounds.overlaps({p.bounds.x0 - 20, p.bounds.z0 - 20, p.bounds.x1 + 20, p.bounds.z1 + 20}));
        game::WorldSim sim(hf, seed, [](float, float, float, std::vector<Collider>&) {});
        sim.setCity(&p);
        sim.enemyGroupsTarget = 12;
        const Vec2 at = sim.findSpawn(p.spawn.x, p.spawn.y);
        CHECK(p.reachable(at.x, at.y) && !p.blocked(at.x, at.y, 1.0f));
        sim.spawnPlayer("Test", at);
        int enemies = 0;
        for (const game::Actor& a : sim.actors()) {
            if (a.faction != game::Faction::Draugr) continue;
            ++enemies;
            CHECK(!p.blocked(a.anim.pos.x, a.anim.pos.z, 0.38f));
            CHECK(p.reachable(a.anim.pos.x, a.anim.pos.z));
            // NPC: calm city - no group spawns in the district or within CITY_CALM_MARGIN of its wall
            CHECK(!p.bounds.contains(a.anim.pos.x, a.anim.pos.z, -game::WorldSim::CITY_CALM_MARGIN));
        }
        CHECK(enemies >= 12 * 2);
        for (int k = 0; k < 24; ++k) {  // respawn searches start 30 m off the corpse, anywhere in the district
            const float a = float(k) * 0.9f, r = 20.0f + float(k) * 6.0f;
            const Vec2 q = sim.findSpawn(p.spawn.x + std::cos(a) * r + 30, p.spawn.y + std::sin(a) * r + 30);
            CHECK(p.reachable(q.x, q.y) && !p.blocked(q.x, q.y, 1.0f));
        }
    }
}
