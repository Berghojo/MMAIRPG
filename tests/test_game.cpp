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

// ---------------------------------------------------------------------------- controls: jump, dodge

TEST("Sprung: etwa 1 m hoch, landet in unter 1 s wieder auf dem Boden") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::Actor& p = f.sim->player();
    const float stamina0 = p.stamina;
    game::PlayerInput in;
    in.jump = true;
    f.sim->update(1.0f / 60, in);
    CHECK(p.anim.airborne);
    CHECK(p.stamina < stamina0);  // costs a little stamina
    in.jump = false;
    float apex = 0;
    int landed = -1;
    for (int i = 1; i < 90 && landed < 0; ++i) {
        f.sim->update(1.0f / 60, in);
        apex = std::max(apex, p.anim.pos.y - f.sim->ground().height(p.anim.pos.x, p.anim.pos.z));
        if (!p.anim.airborne) landed = i;
    }
    CHECK(apex > 0.95f && apex < 1.25f);
    CHECK(landed > 20 && landed <= 60);
    CHECK_NEAR(p.anim.pos.y, f.sim->ground().height(p.anim.pos.x, p.anim.pos.z), 1e-4);
}

TEST("Sprung: Schwung bleibt in der Luft, Lenken nur schwach") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::Actor& p = f.sim->player();
    game::PlayerInput in;
    in.move = {0, 1};
    for (int i = 0; i < 60; ++i) f.sim->update(1.0f / 60, in);  // run up
    const float runSpeed = length(p.anim.velocity);
    in.jump = true;
    f.sim->update(1.0f / 60, in);
    in.jump = false;
    in.move = {0, 0};  // let go of W in the air
    for (int i = 0; i < 20; ++i) f.sim->update(1.0f / 60, in);
    CHECK(p.anim.airborne);
    CHECK(length(p.anim.velocity) > runSpeed * 0.5f);  // on the ground it would have stopped by now
}

TEST("Sprung: nicht waehrend Ausweichrolle, Angriff oder Trefferreaktion") {
    for (int k = 0; k < 3; ++k) {
        SimFixture f;
        f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
        game::PlayerInput in;
        in.dodge = k == 0;
        in.attack = k == 1;
        for (int i = 0; i < 6; ++i) f.sim->update(1.0f / 60, in);
        if (k == 2) f.sim->player().anim.action = game::Action::Hit, f.sim->player().anim.actionTime = 0;
        in.jump = true;
        f.sim->update(1.0f / 60, in);
        CHECK(!f.sim->player().anim.airborne);
    }
    // and no roll or swing while airborne
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::PlayerInput in;
    in.jump = true;
    f.sim->update(1.0f / 60, in);
    in = {};
    in.dodge = in.attack = true;
    f.sim->update(1.0f / 60, in);
    CHECK(f.sim->player().anim.action == game::Action::None);
}

TEST("Ausweichrolle: Unverwundbarkeit gegen einen Schwertschlag") {
    for (int dodge = 0; dodge < 2; ++dodge) {
        SimFixture f;
        f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
        f.sim->enemyGroupsTarget = 1;
        f.sim->update(1.0f / 60, {});
        f.sim->enemyGroupsTarget = 0;
        CHECK(f.sim->actors().size() > 1);
        game::Actor& p = f.sim->player();
        auto& e = f.sim->actors()[1];
        const float hp0 = p.hp;
        game::PlayerInput in;
        in.dodge = dodge == 1;
        f.sim->update(1.0f / 60, in);
        in.dodge = false;
        for (int i = 0; i < 14; ++i) {
            // the enemy stands in front of the player, its swing is in the damage window
            e.anim.pos = p.anim.pos + Vec3{std::sin(p.anim.yaw), 0, std::cos(p.anim.yaw)} * 1.2f;
            e.anim.yaw = p.anim.yaw + PI;
            if (i == 3) {
                e.anim.action = game::Action::Attack1;
                e.anim.actionTime = 0.19f;
                e.hitThisSwing.clear();
                e.heavySwing = false;
            }
            f.sim->update(1.0f / 60, in);
        }
        if (dodge) CHECK_EQ(p.hp, hp0);
        else CHECK(p.hp < hp0);
    }
}

TEST("Kein Blocken: ein frontaler Treffer auf den Spieler wird nie geblockt") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    f.sim->enemyGroupsTarget = 1;
    f.sim->update(1.0f / 60, {});
    f.sim->enemyGroupsTarget = 0;
    CHECK(f.sim->actors().size() > 1);
    game::Actor& p = f.sim->player();
    auto& e = f.sim->actors()[1];
    p.anim.blocking = 1;  // even a leftover guard value must not absorb anything
    const float hp0 = p.hp;
    int blocked = 0;
    for (int i = 0; i < 20; ++i) {
        e.anim.pos = p.anim.pos + Vec3{std::sin(p.anim.yaw), 0, std::cos(p.anim.yaw)} * 1.2f;  // straight in front
        e.anim.yaw = p.anim.yaw + PI;
        if (i == 1) {
            e.anim.action = game::Action::Attack1;
            e.anim.actionTime = 0.19f;
            e.hitThisSwing.clear();
            e.heavySwing = false;
        }
        f.sim->update(1.0f / 60, {});
        for (const auto& ev : f.sim->events()) blocked += ev.type == game::CombatEvent::Blocked;
    }
    CHECK_EQ(blocked, 0);
    CHECK(p.hp < hp0 - 5);  // full damage, not the 15 % that a block lets through
}

// ---------------------------------------------------------------------------- fluid combat (player)

namespace {
/** Player at a flat spot plus one enemy that never swings by itself; returns the enemy's index. */
size_t combatFixture(SimFixture& f) {
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    f.sim->enemyGroupsTarget = 1;
    f.sim->update(1.0f / 60, {});
    f.sim->enemyGroupsTarget = 0;
    return 1;
}
}  // namespace

TEST("Kampf: Angriff im Laufen, mindestens 2 m pro Schlag (mit Shift 2.5 m)") {
    for (int sprint = 0; sprint < 2; ++sprint) {
        SimFixture f;
        f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
        game::Actor& p = f.sim->player();
        game::PlayerInput in;
        in.move = {0, 1};
        in.sprint = sprint == 1;
        for (int i = 0; i < 40; ++i) f.sim->update(1.0f / 60, in);  // run up
        const Vec3 start = p.anim.pos;
        in.attack = true;
        f.sim->update(1.0f / 60, in);
        in.attack = false;
        CHECK(p.anim.action == game::Action::Attack1);
        float minSpeed = 99;
        while (p.anim.action == game::Action::Attack1) {
            f.sim->update(1.0f / 60, in);
            minSpeed = std::min(minSpeed, length(p.anim.velocity));
        }
        const float covered = length(Vec2{p.anim.pos.x - start.x, p.anim.pos.z - start.z});
        CHECK(covered > (sprint ? 2.5f : 2.0f));
        CHECK(minSpeed > 3.0f);  // no stop when the swing starts
    }
}

TEST("Kampf: Combo laeuft in der Bewegung weiter") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::Actor& p = f.sim->player();
    game::PlayerInput in;
    in.move = {1, 0};
    for (int i = 0; i < 30; ++i) f.sim->update(1.0f / 60, in);
    bool second = false, third = false;
    for (int i = 0; i < 150; ++i) {
        in.attack = i % 25 == 0;  // keeps pressing inside each combo window
        f.sim->update(1.0f / 60, in);
        second |= p.anim.action == game::Action::Attack2;
        third |= p.anim.action == game::Action::Attack3;
        if (p.anim.action != game::Action::None) CHECK(length(p.anim.velocity) > 2.5f);
    }
    CHECK(second);
    CHECK(third);
}

TEST("Kampf: Ausweichrolle und Sprung brechen die Erholung ab, Angriff aus der Rolle") {
    for (int jump = 0; jump < 2; ++jump) {
        SimFixture f;
        f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
        game::Actor& p = f.sim->player();
        game::PlayerInput in;
        in.attack = true;
        f.sim->update(1.0f / 60, in);
        in = {};
        for (int i = 0; i < 10; ++i) f.sim->update(1.0f / 60, in);  // t ~ 0.3: still winding up / striking
        (jump ? in.jump : in.dodge) = true;
        f.sim->update(1.0f / 60, in);
        CHECK(p.anim.action == game::Action::Attack1);
        CHECK(!p.anim.airborne);
        in = {};
        for (int i = 0; i < 10; ++i) f.sim->update(1.0f / 60, in);  // t ~ 0.55: recovery
        (jump ? in.jump : in.dodge) = true;
        f.sim->update(1.0f / 60, in);
        if (jump) CHECK(p.anim.airborne && p.anim.action == game::Action::None);
        else CHECK(p.anim.action == game::Action::Dodge);
    }
    // a swing can start in the last quarter of a roll, not earlier
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::Actor& p = f.sim->player();
    game::PlayerInput in;
    in.dodge = true;
    f.sim->update(1.0f / 60, in);
    in = {};
    in.attack = true;
    f.sim->update(1.0f / 60, in);
    CHECK(p.anim.action == game::Action::Dodge);
    in = {};
    for (int i = 0; i < 28; ++i) f.sim->update(1.0f / 60, in);  // 0.48 s of 0.62 s
    in.attack = true;
    f.sim->update(1.0f / 60, in);
    CHECK(p.anim.action == game::Action::Attack1);
}

TEST("Kampf: weiches Ziel dreht zum Gegner im Kegel, ignoriert Gegner ausserhalb") {
    for (int outside = 0; outside < 2; ++outside) {
        SimFixture f;
        const size_t ei = combatFixture(f);
        CHECK(f.sim->actors().size() > ei);
        game::Actor& p = f.sim->player();
        auto& e = f.sim->actors()[ei];
        p.anim.yaw = 0;
        const float ang = outside ? 1.5f : 0.7f;  // 40 degrees is inside the +-60 degree cone, 86 is not
        game::PlayerInput in;
        in.aim = {0, 1};  // camera looks along +Z, the player stands still
        in.attack = true;
        for (int i = 0; i < 18; ++i) {
            e.anim.pos = p.anim.pos + Vec3{std::sin(ang), 0, std::cos(ang)} * 2.5f;
            e.attackCooldown = 100;
            f.sim->update(1.0f / 60, in);
            in.attack = false;
        }
        CHECK(p.anim.action == game::Action::Attack1);
        if (outside) CHECK(std::abs(p.anim.yaw) < 0.1f);
        else CHECK_NEAR(p.anim.yaw, ang, 0.1);
    }
}

// ---------------------------------------------------------------------------- weapon stance, animation dynamics

TEST("Waffe: Angriff aus dem Holster zieht und schlaegt in einem Fluss") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::Actor& p = f.sim->player();
    f.sim->update(1.0f / 60, {});
    CHECK(!game::weaponInHand(p.anim));  // nobody around: stowed
    game::PlayerInput in;
    in.attack = true;
    f.sim->update(1.0f / 60, in);
    CHECK(p.anim.action == game::Action::Attack1);  // no separate draw action
    in = {};
    int frames = 0;
    while (!game::weaponInHand(p.anim) && frames < 60) f.sim->update(1.0f / 60, in), ++frames;
    CHECK(p.anim.action == game::Action::Attack1);
    // in the hand before the damage window opens (t = 0.3 of 0.62 s)
    CHECK(p.anim.actionTime < 0.3f * game::actionDuration(game::Action::Attack1));
}

TEST("Waffe: nach 6 s ohne Kampf weggesteckt, Z zieht und steckt von Hand") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::Actor& p = f.sim->player();
    game::PlayerInput in;
    in.attack = true;
    f.sim->update(1.0f / 60, in);
    in = {};
    for (int i = 0; i < 60 * 5; ++i) f.sim->update(1.0f / 60, in);  // 5 s
    CHECK_EQ(p.anim.weaponDrawn, 1.0f);
    for (int i = 0; i < 60 * 3; ++i) f.sim->update(1.0f / 60, in);  // 8 s: past the timeout and the stow motion
    CHECK_EQ(p.anim.weaponDrawn, 0.0f);
    in.toggleWeapon = true;
    f.sim->update(1.0f / 60, in);
    in = {};
    for (int i = 0; i < 40; ++i) f.sim->update(1.0f / 60, in);
    CHECK_EQ(p.anim.weaponDrawn, 1.0f);
    in.toggleWeapon = true;
    f.sim->update(1.0f / 60, in);
    in = {};
    for (int i = 0; i < 40; ++i) f.sim->update(1.0f / 60, in);
    CHECK_EQ(p.anim.weaponDrawn, 0.0f);
}

TEST("Waffe: Gegner in der Naehe ziehen, Treffer ziehen trotz Holster") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    f.sim->enemyGroupsTarget = 1;
    f.sim->update(1.0f / 60, {});
    f.sim->enemyGroupsTarget = 0;
    CHECK(f.sim->actors().size() > 1);
    game::Actor& p = f.sim->player();
    auto& e = f.sim->actors()[1];
    for (int i = 0; i < 40; ++i) {
        e.anim.pos = p.anim.pos + Vec3{0, 0, 6.0f};  // chases the player: aggro within 15 m
        e.attackCooldown = 100;
        f.sim->update(1.0f / 60, {});
    }
    CHECK(game::weaponInHand(p.anim));
    CHECK(game::weaponInHand(e.anim));
}

TEST("Waffe: Holster-Sockel je Waffentyp, ausserhalb der Koerpermitte") {
    for (int sp = 0; sp < int(game::Species::Count); ++sp)
        for (int w = 1; w < int(game::Weapon::Count); ++w) {
            game::Appearance a = game::presetAppearance(game::Species(sp), 0);
            a.styles[size_t(game::StyleCategory::Weapon)] = uint8_t(w);
            a.styles[size_t(game::StyleCategory::Offhand)] = uint8_t(w == 1 ? int(game::Offhand::RiotShield) : 0);
            const game::CharacterModel m = game::buildCharacter(a, {1, &testJobs()});
            const auto& rig = game::humanoidRig();
            const Vec3 pelvis = m.inverseBind[size_t(rig.pelvis)].inverse().transformPoint({0, 0, 0});
            const Vec3 chest = m.inverseBind[size_t(rig.chest)].inverse().transformPoint({0, 0, 0});
            int weapons = 0;
            for (const game::RigidPart& part : m.rigid) {
                if (part.bone != rig.hand[1] && part.bone != rig.foreArm[0] && part.bone != rig.hand[0]) continue;
                CHECK(part.stowBone >= 0);  // every weapon part has a holster
                if (part.stowBone < 0) continue;
                ++weapons;
                Vec3 c{0, 0, 0};
                for (const MeshVertex& v : part.mesh.vertices) c += Vec3{v.px, v.py, v.pz};
                c = c / float(std::max<size_t>(1, part.mesh.vertices.size()));
                const Vec3 at = (m.inverseBind[size_t(part.stowBone)].inverse() * part.stowLocal).transformPoint(c);
                switch (part.reach) {
                    case game::StowReach::Hip: CHECK(at.x > pelvis.x + 0.1f); break;  // left hip, outside the leg
                    case game::StowReach::Back: CHECK(at.z < chest.z - 0.06f); break;
                    case game::StowReach::LowBack: CHECK(at.z < pelvis.z - 0.04f); break;
                    default: CHECK(false);
                }
                CHECK(at.y > pelvis.y - 0.6f && at.y < chest.y + 0.9f);
            }
            CHECK(weapons > 0);
        }
}

TEST("Animation: Federn deterministisch, Landung staucht, Vorlage beim Anlaufen") {
    auto run = [] {
        SimFixture f;
        f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
        game::Actor& p = f.sim->player();
        game::PlayerInput in;
        in.move = {0, 1};
        float lean = 0, land = 0;
        for (int i = 0; i < 12; ++i) f.sim->update(1.0f / 60, in), lean = std::max(lean, p.anim.dyn.lean.y);
        in.jump = true;
        f.sim->update(1.0f / 60, in);
        in.jump = false;
        for (int i = 0; i < 60; ++i) f.sim->update(1.0f / 60, in), land = std::min(land, p.anim.dyn.land);
        return std::array<float, 3>{lean, land, p.anim.dyn.pose[3]};
    };
    const auto a = run(), b = run();
    CHECK(a[0] > 0.05f);   // leans forward into the acceleration
    CHECK(a[1] < -0.05f);  // pelvis drops on landing
    CHECK_EQ(a[0], b[0]);
    CHECK_EQ(a[1], b[1]);
    CHECK_EQ(a[2], b[2]);
}
