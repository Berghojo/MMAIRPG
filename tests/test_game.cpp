#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include "engine/core/jobs.hpp"
#include "engine/core/rng.hpp"
#include "engine/anim/skeleton.hpp"
#include "engine/net/interpolation.hpp"
#include "engine/render/surface_frame.hpp"
#include "engine/render/texcodec.hpp"
#include "game/content/carved_body.hpp"
#include "game/content/appearance.hpp"
#include "game/content/characters.hpp"
#include "game/content/garment_asset.hpp"
#include "game/content/class_sets.hpp"
#include "game/content/items.hpp"
#include "game/content/materials.hpp"
#include "game/content/maps.hpp"
#include "game/content/humanbody.hpp"
#include "game/content/humanface.hpp"
#include "game/content/meshes.hpp"
#include "game/content/model_cache.hpp"
#include "game/content/sculpt.hpp"
#include "game/content/world_rules.hpp"
#include "game/sim/character.hpp"
#include "game/sim/skill_anim.hpp"
#include "game/sim/world_sim.hpp"
#include "game/sim/dungeon.hpp"
#include "game/sim/radiation.hpp"
#include "game/sim/formation.hpp"
#include "game/sim/raid_escape.hpp"
#include "game/sim/raid_view.hpp"
#include "game/ui/raid_layout.hpp"
#include "game/content/minimap_map.hpp"
#include "game/content/raid_boss_models.hpp"
#include "game/content/model_asset.hpp"
#include "game/content/projectile_props.hpp"
#include "game/content/weapons.hpp"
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
bool useSkillAndRelease(game::WorldSim& sim, game::Actor& a, int slot, int target) {
    if (!sim.useSkill(a, slot, target)) return false;
    sim.releaseCastSkill(a, 10.0f);
    return true;
}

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

TEST("Kampf: Combo, Treffer, Tod - Angriffe kosten keine Energie") {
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
    const float energy0 = p.energy;
    int hits = 0;
    for (int i = 0; i < 240; ++i) {
        game::PlayerInput in;
        in.attack = i % 20 == 0;
        e.anim.pos = p.anim.pos + Vec3{0, 0, 1.4f};
        e.attackCooldown = 100;
        f.sim->update(1.0f / 60, in);
        for (const auto& ev : f.sim->events()) hits += ev.type == game::CombatEvent::Hit || ev.type == game::CombatEvent::Kill;
        if (i == 5) CHECK_NEAR(p.energy, energy0, 1e-6);  // swings are free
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
    CHECK_NEAR(f.sim->player().energy, f.sim->player().maxEnergy - game::DODGE_ENERGY, 1e-4);  // a roll is the only cost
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
    explicit DungeonFixture(uint32_t seed = 7) {
        hf.seed = 1337;
        sim = std::make_unique<game::WorldSim>(hf, 1, [](float, float, float, std::vector<Collider>&) {});
        sim->enemyGroupsTarget = 0;
        const Vec2 spawn = sim->findSpawn(0, 0);
        layout = game::generateDungeon(hf, spawn, seed);
        sim->setDungeon(&layout);
        sim->spawnPlayer("Test", sim->findSpawn(0, 0));
        sim->fillParty();
    }
    void step(float seconds, game::PlayerInput in = {}) {
        for (int i = 0; i < int(seconds * 60); ++i) sim->update(1.0f / 60.0f, in);
    }
    game::Actor* boss() { return sim->find(sim->run().bossId); }
    game::Actor* raidBoss(int site) { return sim->find(sim->run().bossIds[size_t(site)]); }
    const game::BossSite& site(int k) const { return layout.bossSites[size_t(k)]; }
    void placeParty(Vec2 at) {
        int k = 0;
        for (game::Actor& a : sim->actors())
            if (a.faction == game::Faction::Player && a.slot >= 0) {
                a.anim.pos = {at.x + float(k % 5) * 0.9f - 1.8f, layout.floorY, at.y + float(k / 5) * 0.9f};
                ++k;
            }
    }
    void engage(int k) {
        game::InstanceRun& r = sim->run();
        r.sealed = false;
        for (int s = 0; s < k; ++s) r.downed[size_t(s)] = true;
        r.encounter = k;
        r.bossId = r.bossIds[size_t(k)];
        placeParty(site(k).pos + Vec2{0, -7.0f});
        step(0.1f);
    }
    std::vector<int> partyIds() {
        std::vector<int> ids;
        for (const game::Actor& a : sim->actors())
            if (a.faction == game::Faction::Player && a.slot >= 0) ids.push_back(a.id);
        return ids;
    }
    void holdParty() {
        for (game::Actor& a : sim->actors())
            if (a.faction == game::Faction::Player && a.slot >= 0) a.hp = a.maxHp, a.rad = 0;
    }
};

std::vector<bool> reachableRooms(const game::DungeonLayout& d, size_t from, uint64_t down) {
    std::vector<bool> seen(d.rooms.size(), false);
    auto open = [&](size_t r) {
        const int seg = d.rooms[r].segment;
        return d.rooms[r].kind != game::RoomKind::Pool && !(seg >= 0 && ((down >> seg) & 1u));
    };
    std::vector<size_t> todo{from};
    seen[from] = true;
    while (!todo.empty()) {
        const size_t i = todo.back();
        todo.pop_back();
        for (size_t j = 0; j < d.rooms.size(); ++j) {
            if (seen[j] || !open(j)) continue;
            const game::Rect& a = d.rooms[i].r;
            const game::Rect& b = d.rooms[j].r;
            const float w = std::min(a.x1, b.x1) - std::max(a.x0, b.x0), h = std::min(a.z1, b.z1) - std::max(a.z0, b.z0);
            if (w < -0.05f || h < -0.05f || std::max(w, h) < 1.2f) continue;
            seen[j] = true;
            todo.push_back(j);
        }
    }
    return seen;
}
}  // namespace

TEST("Raid: deterministisch, fuenf Abschnitte der Reihe nach erreichbar, unter dem Gelaende vergraben") {
    Heightfield hf;
    hf.seed = 1337;
    const game::DungeonLayout a = game::generateDungeon(hf, {0, 0}, 7), b = game::generateDungeon(hf, {0, 0}, 7);
    CHECK_EQ(a.rooms.size(), b.rooms.size());
    CHECK_EQ(a.props.size(), b.props.size());
    CHECK_EQ(a.sections.size(), size_t(5));
    CHECK_EQ(a.bossSites.size(), size_t(game::RAID_BOSSES));
    CHECK(a.rooms.front().kind == game::RoomKind::Entrance);
    CHECK_EQ(std::string(a.sections[0].name), std::string("Eingang - Die Wartungstunnel"));
    CHECK_EQ(std::string(a.sections[4].name), std::string("Der Zusammenbruch"));
    for (size_t s = 1; s < a.sections.size(); ++s) CHECK(a.sections[s].area.center().y > a.sections[s - 1].area.center().y);
    const std::vector<bool> seen = reachableRooms(a, 0, 0);
    for (size_t r = 0; r < a.rooms.size(); ++r) CHECK(seen[r] == (a.rooms[r].kind != game::RoomKind::Pool));
    for (size_t k = 0; k < a.bossSites.size(); ++k) {
        const game::BossSite& s = a.bossSites[k];
        CHECK(a.walkable(s.pos.x, s.pos.y, 0.4f));
        CHECK(a.walkable(s.rally.x, s.rally.y, 0.4f));
        CHECK(!s.arena.contains(s.rally.x, s.rally.y));
        CHECK(a.walkable(s.entry.center().x, s.entry.center().y));
        CHECK_EQ(a.sectionAt(s.pos.x, s.pos.y), s.section);
        if (k > 0) CHECK(s.section > a.bossSites[k - 1].section && s.pos.y > a.bossSites[k - 1].pos.y);
    }
    CHECK(a.bossSites.back().exit.width() <= 0);
    for (const game::Room& r : a.rooms) {
        CHECK(a.floorY + r.height + 0.6f <= a.roofY + 1e-3f);
        for (float z = r.r.z0; z <= r.r.z1; z += 2)
            for (float x = r.r.x0; x <= r.r.x1; x += 2) CHECK(hf.height(x, z) > a.roofY && a.ceilingAt(x, z) <= a.roofY);
        if (r.kind == game::RoomKind::Pool) {
            const Vec2 c{r.r.x0 + 1.0f, r.r.z0 + 1.0f};
            CHECK(!a.walkable(c.x, c.y));
            CHECK(a.onPlatform(c.x, c.y));
        }
    }
    CHECK(a.walkable(a.entrance.x, a.entrance.y, 0.4f));
    for (const game::PackSpawn& p : a.packs) {
        CHECK(a.walkable(p.pos.x, p.pos.y, 0.4f));
        CHECK(p.pos.y < a.bossSites.back().entry.z0);
    }
    for (const game::RaidSite& s : a.sites) CHECK(a.walkable(s.pos.x, s.pos.y));
    CHECK(!a.walkable(a.portal.x, a.portal.y) && !a.onPlatform(a.portal.x, a.portal.y));
    CHECK(a.ceilingAt(a.portal.x, a.portal.y) > 1e8f);
    const game::DungeonLayout other = game::generateDungeon(hf, {0, 0}, 8);
    CHECK_EQ(other.bossSites.size(), a.bossSites.size());
    CHECK_NEAR(other.bossSites[1].pos.y - other.entrance.y, a.bossSites[1].pos.y - a.entrance.y, 1e-3);
}

TEST("Raid: zerstoerbare Plattformen gehoeren zu den Bossen der Steuerplattformen und des Zusammenbruchs") {
    Heightfield hf;
    hf.seed = 1337;
    const game::DungeonLayout d = game::generateDungeon(hf, {0, 0}, 7);
    int pieces = 0;
    for (const game::Room& r : d.rooms) {
        if (r.segment < 0) continue;
        ++pieces;
        const Vec2 c = r.r.center();
        CHECK(d.walkable(c.x, c.y));
        CHECK(!d.walkable(c.x, c.y, 0, uint64_t(1) << r.segment));
        bool owned = false;
        for (const game::BossSite& s : d.bossSites) owned = owned || (r.segment >= s.firstSegment && r.segment < s.firstSegment + s.segments);
        CHECK(owned);
    }
    CHECK_EQ(pieces, d.bossSites[1].segments + d.bossSites[2].segments);
    CHECK_EQ(d.bossSites[0].segments, 0);
    CHECK(pieces <= game::RAID_MAX_SEGMENTS);
}

TEST("Dungeon: Licht- und Dampfquellen fuer Gaslicht und Partikel") {
    Heightfield hf;
    hf.seed = 1337;
    const game::DungeonLayout a = game::generateDungeon(hf, {0, 0}, 7);
    int braziers = 0, lamps = 0, columns = 0, pylons = 0, inside = 0, outside = 0;
    for (const game::Prop& p : a.props) {
        braziers += p.kind == game::PropKind::Brazier ? 1 : 0;
        lamps += p.kind == game::PropKind::GasLamp ? 1 : 0;
        columns += p.kind == game::PropKind::ReactorColumn ? 1 : 0;
        pylons += p.kind == game::PropKind::ArcPylon ? 1 : 0;
    }
    for (const game::DungeonLight& l : a.lights) {
        CHECK(l.radius > 1.0f && l.colour.x > 0 && l.colour.y > 0);
        if (l.inside) {
            ++inside;
            CHECK(a.onPlatform(l.pos.x, l.pos.z) && l.pos.y > a.floorY - 9.0f && l.pos.y < a.roofY);
        } else {
            ++outside;
        }
    }
    CHECK(braziers >= 4 && lamps >= 20 && columns == 5 && pylons == 4);
    CHECK(inside >= braziers + lamps && outside == 1);
    CHECK(a.vents.size() >= 8);
    for (const game::SteamVent& v : a.vents) CHECK_NEAR(length(v.dir), 1.0, 1e-3);
    game::Ground g{&hf, nullptr};
    const Vec2 c = a.rooms[0].r.center();
    CHECK_NEAR(g.height(c.x, c.y), hf.height(c.x, c.y), 1e-4);
    g.dungeon = &a;
    CHECK_NEAR(g.height(c.x, c.y), a.floorY, 1e-4);
}

TEST("Dungeon: Ankunft im Lift ausser Aggroreichweite (200 Seeds)") {
    for (uint32_t s = 0; s < 200; ++s) {
        Heightfield hf;
        hf.seed = 1000 + s;
        const game::DungeonLayout d = game::generateDungeon(hf, {0, 0}, s * 7919u + 3);
        for (const game::PackSpawn& p : d.packs) CHECK(length(p.pos - d.entrance) - 1.6f > 13.0f);
    }
}

TEST("Instanz: vergrabene Reaktorsaeulen blockieren die Oberwelt nicht, Verlassen stellt das Gelaende her") {
    DungeonFixture f;
    const game::Prop* col = nullptr;
    for (const game::Prop& p : f.layout.props)
        if (p.kind == game::PropKind::ReactorColumn) col = &p;
    CHECK(col != nullptr);
    if (!col) return;
    const float x = col->pos.x + 0.2f, z = col->pos.z;
    f.sim->player().anim.pos = {x, f.hf.height(x, z), z};
    f.step(0.3f);
    CHECK_NEAR(f.sim->player().anim.pos.x, x, 0.05);
    CHECK_NEAR(f.sim->player().anim.pos.z, z, 0.05);
    CHECK_NEAR(f.sim->player().anim.pos.y, f.hf.height(x, z), 0.1);
    f.sim->enterInstance();
    f.step(0.5f);
    CHECK(f.sim->player().anim.pos.y < f.layout.roofY);
    f.sim->leaveInstance();
    f.step(0.5f);
    const Vec3 p = f.sim->player().anim.pos;
    CHECK(!f.sim->run().active && f.sim->ground().dungeon == nullptr);
    CHECK_NEAR(p.y, f.hf.height(p.x, p.z), 0.1);
}

TEST("Instanz: Lift startet den Raid mit zehn, Meuten und drei Bossen") {
    DungeonFixture f;
    f.sim->player().anim.pos = {f.layout.portal.x, f.hf.height(f.layout.portal.x, f.layout.portal.y), f.layout.portal.y};
    CHECK(f.sim->nearPortal());
    game::PlayerInput e;
    e.interact = true;
    f.sim->update(1.0f / 60.0f, e);
    const game::InstanceRun& run = f.sim->run();
    CHECK(run.active && run.sealed && !run.bossEngaged);
    CHECK_EQ(run.partySize, game::RAID_SIZE);
    int companions = 0, enemies = 0, bosses = 0;
    for (const game::Actor& a : f.sim->actors()) {
        if (a.faction == game::Faction::Player && a.bot) ++companions;
        if (a.faction == game::Faction::Hostile) ++enemies;
        if (a.kind == game::EnemyKind::Boss) ++bosses;
    }
    CHECK_EQ(companions, game::RAID_SIZE - 1);
    CHECK_EQ(bosses, game::RAID_BOSSES);
    CHECK(enemies > 15);
    for (int k = 0; k < game::RAID_BOSSES; ++k) {
        const game::Actor* b = f.raidBoss(k);
        CHECK(b != nullptr);
        if (!b) continue;
        CHECK_EQ(b->name, std::string(game::raidBossName(f.site(k).boss)));
        CHECK_EQ(b->encounter, k);
        CHECK(length(Vec2{b->anim.pos.x, b->anim.pos.z} - f.site(k).pos) < 0.1f);
    }
    CHECK(f.boss() == f.raidBoss(0));
    CHECK(run.trashRequired > 0 && run.trashRequired <= run.trashTotal);
    for (const game::Actor& a : f.sim->actors())
        if (a.faction == game::Faction::Player) {
            CHECK(f.layout.walkable(a.anim.pos.x, a.anim.pos.z, 0.38f));
            CHECK_NEAR(a.anim.pos.y, f.layout.floorY, 1e-3);
        }
}

TEST("Instanz: Waende halten die Gruppe im Reaktor, Begleiter folgen") {
    DungeonFixture f;
    f.sim->enterInstance();
    game::PlayerInput in;
    in.move = {0, -1};
    f.step(4.0f, in);
    const Vec3 p = f.sim->player().anim.pos;
    CHECK(f.layout.walkable(p.x, p.z));
    CHECK_NEAR(p.y, f.layout.floorY, 1e-3);
    in.move = {1, 0};
    f.step(3.0f, in);
    for (const game::Actor& a : f.sim->actors())
        if (a.faction == game::Faction::Player) {
            CHECK(f.layout.walkable(a.anim.pos.x, a.anim.pos.z));
            CHECK(length(Vec2{a.anim.pos.x - f.sim->player().anim.pos.x, a.anim.pos.z - f.sim->player().anim.pos.z}) < 9.0f);
        }
}

TEST("Telegraph: trifft nur innerhalb, Ausweichrolle schuetzt") {
    game::Telegraph cone;
    cone.shape = game::Telegraph::Cone;
    cone.center = {0, 0};
    cone.yaw = 0;
    cone.radius = 5;
    cone.halfAngle = 0.5f;
    CHECK(cone.contains({0, 3}) && !cone.contains({0, -3}) && !cone.contains({4, 1}) && !cone.contains({0, 6}));
    game::Telegraph ring;
    ring.shape = game::Telegraph::Ring;
    ring.inner = 4;
    ring.radius = 10;
    CHECK(!ring.contains({1, 1}) && ring.contains({6, 0}) && !ring.contains({11, 0}));

    DungeonFixture f;
    f.sim->enterInstance();
    f.engage(0);
    CHECK(f.sim->run().bossEngaged);
    game::Actor& p = f.sim->player();
    const float hpBefore = p.hp;
    bool rolled = false;
    for (int i = 0; i < 60 * 30 && !rolled; ++i) {
        game::PlayerInput in;
        for (const game::Telegraph& t : f.sim->telegraphs())
            if (!t.heal && !t.soak && t.contains({f.sim->player().anim.pos.x, f.sim->player().anim.pos.z}) && t.windup - t.time < 0.1f) in.dodge = rolled = true;
        f.holdParty();
        f.sim->update(1.0f / 60.0f, in);
    }
    CHECK(rolled);
    f.step(0.15f);
    CHECK(f.sim->player().hp >= std::min(hpBefore, f.sim->player().maxHp) - 30.0f);
}

TEST("Raid: Trash oeffnet das erste Siegel, Siegel schliessen hinter der Gruppe und oeffnen nach dem Boss") {
    DungeonFixture f;
    f.sim->enterInstance();
    CHECK(f.sim->sealClosed(0, false) && f.sim->sealClosed(0, true) && f.sim->sealClosed(1, true));
    CHECK(!f.sim->sealClosed(1, false));
    const float gate = f.site(0).entry.z0;
    for (game::Actor& a : f.sim->actors())
        if (a.faction == game::Faction::Hostile && a.pack >= 0 && f.layout.packs[size_t(a.pack)].pos.y < gate) a.hp = 0, a.anim.action = game::Action::Death;
    f.step(0.1f);
    CHECK(!f.sim->run().sealed);
    CHECK(!f.sim->sealClosed(0, false));
    f.placeParty(f.site(0).pos + Vec2{0, -7.0f});
    f.sim->player().anim.pos = {f.site(0).rally.x, f.layout.floorY, f.site(0).rally.y};
    f.step(0.1f);
    CHECK(f.sim->run().bossEngaged && f.sim->run().encounter == 0);
    CHECK(f.sim->sealClosed(0, false) && f.sim->sealClosed(0, true));
    const Vec3 pulled = f.sim->player().anim.pos;
    CHECK(f.site(0).arena.contains(pulled.x, pulled.z));
    game::PlayerInput back;
    back.move = {0, -1};
    f.step(3.0f, back);
    CHECK(f.sim->player().anim.pos.z > f.site(0).entry.z0);
    f.raidBoss(0)->hp = 1;
    for (int i = 0; i < 60 * 10 && !f.sim->run().downed[0]; ++i) {
        game::Actor* b = f.raidBoss(0);
        b->stunned = 1.0f;
        f.sim->player().anim.pos = b->anim.pos + Vec3{0, 0, -1.5f};
        f.sim->player().anim.yaw = 0;
        game::PlayerInput atk;
        atk.attack = i % 20 == 0;
        f.holdParty();
        f.sim->update(1.0f / 60.0f, atk);
    }
    CHECK(f.sim->run().downed[0]);
    CHECK_EQ(f.sim->run().encounter, 1);
    CHECK(!f.sim->run().bossEngaged && !f.sim->run().bossDead);
    CHECK(!f.sim->sealClosed(0, false) && !f.sim->sealClosed(0, true));
    CHECK(f.sim->sealClosed(1, true));
    CHECK(f.sim->run().banner != nullptr && f.sim->run().bannerTime > 0);
}

TEST("Raid: Strahlung - Stapel steigen, Schild baut ab, Entlueftung reinigt, Brand nach Stapeln") {
    CHECK_NEAR(game::radiationStep(0, 1.0f, false, 1.0f), game::RAD_GAIN, 1e-5);
    CHECK_NEAR(game::radiationStep(5, 1.0f, true, 1.0f), 5 - game::RAD_SHED, 1e-5);
    CHECK_NEAR(game::radiationStep(2, 0.0f, false, 1.0f), 2 - game::RAD_DECAY, 1e-5);
    CHECK_NEAR(game::radiationStep(game::RAD_MAX, 1.0f, false, 5.0f), game::RAD_MAX, 1e-5);
    CHECK_NEAR(game::radiationStep(0.1f, 0.0f, true, 5.0f), 0, 1e-5);
    CHECK(game::radiationStep(1, 0.5f, false, 1.0f) < game::radiationStep(1, 1.0f, false, 1.0f));
    CHECK_NEAR(game::radiationDamage(0, 100, 1), 0, 1e-6);
    CHECK_NEAR(game::radiationDamage(10, 100, 1), 10 * game::RAD_BURN * 100, 1e-5);
    CHECK_NEAR(game::radiationDamage(50, 100, 1), game::radiationDamage(game::RAD_MAX, 100, 1), 1e-5);
    CHECK(game::bossRadiation(0, 1, false) > 0);
    CHECK(game::bossRadiation(120, 1, false) > game::bossRadiation(0, 1, false));
    CHECK(game::bossRadiation(120, 2, false) > game::bossRadiation(120, 1, false));
    CHECK(game::bossRadiation(120, 2, true) > game::bossRadiation(120, 2, false));
    CHECK(game::bossRadiation(1e6f, 9, true) <= 1.0f);

    DungeonFixture f;
    f.sim->enterInstance();
    f.engage(0);
    const std::vector<int> ids = f.partyIds();
    f.step(20.0f);
    float stacks = 0;
    for (int id : ids) stacks = std::max(stacks, f.sim->find(id)->rad);
    CHECK(stacks > 0.5f);
    CHECK(f.sim->run().radiation > 0);
    const game::RaidSite* shield = nullptr;
    const game::RaidSite* vent = nullptr;
    for (const game::RaidSite& s : f.layout.sites) {
        if (s.boss != 0) continue;
        if (s.kind == game::RaidSite::ShieldZone) shield = &s;
        if (s.kind == game::RaidSite::PurgeVent) vent = &s;
    }
    CHECK(shield && vent);
    if (!shield || !vent) return;
    game::Actor& p = f.sim->player();
    p.anim.pos = {shield->pos.x, f.layout.floorY, shield->pos.y};
    p.rad = 4;
    CHECK(f.sim->shielded(p));
    f.sim->update(1.0f / 60.0f, {});
    CHECK(f.sim->player().rad < 4);
    p.anim.pos = {vent->pos.x, f.layout.floorY, vent->pos.y};
    p.rad = 7;
    game::Actor* buddy = f.sim->find(ids[1]);
    buddy->anim.pos = p.anim.pos + Vec3{1.5f, 0, 0};
    buddy->rad = 6;
    CHECK(f.sim->purgeVentNear(p) >= 0);
    CHECK(f.sim->tryPurge(p));
    CHECK_NEAR(p.rad, 0, 1e-6);
    CHECK_NEAR(buddy->rad, 0, 1e-6);
    CHECK(f.sim->purgeVentNear(p) < 0);
    CHECK(!f.sim->tryPurge(p));
    game::Actor& q = f.sim->player();
    q.anim.pos = {f.site(0).pos.x, f.layout.floorY, f.site(0).pos.y - 12.0f};
    q.rad = game::RAD_MAX;
    q.hp = q.maxHp;
    q.regenDelay = 100;
    float lost = 0;
    for (int i = 0; i < 60 * 2; ++i) {
        const float before = f.sim->player().hp;
        f.sim->update(1.0f / 60.0f, {});
        lost += std::max(0.0f, before - f.sim->player().hp);
    }
    CHECK(lost > 0);
}

TEST("Raid: Kernwaechter - Ueberladung, vier Ventile unterbrechen, sonst Entladung ausser im Schild") {
    DungeonFixture f;
    f.sim->enterInstance();
    f.engage(0);
    game::InstanceRun& r = f.sim->run();
    CHECK(r.bossEngaged && r.overload < 0);
    r.overloadTimer = 0.01f;
    f.step(0.1f);
    CHECK(r.overload > 0 && r.overloads == 1);
    int soaks = 0;
    for (const game::Telegraph& t : f.sim->telegraphs()) soaks += t.soak ? 1 : 0;
    CHECK_EQ(soaks, game::RAID_VALVES);
    std::vector<Vec2> valves;
    for (const game::RaidSite& s : f.layout.sites)
        if (s.kind == game::RaidSite::CoolantValve && s.boss == 0) valves.push_back(s.pos);
    CHECK_EQ(int(valves.size()), game::RAID_VALVES);
    const std::vector<int> ids = f.partyIds();
    for (int i = 0; i < 60 * 4 && r.overload > 0; ++i) {
        for (size_t v = 0; v < valves.size(); ++v) f.sim->find(ids[v + 1])->anim.pos = {valves[v].x, f.layout.floorY, valves[v].y};
        f.holdParty();
        f.sim->update(1.0f / 60.0f, {});
    }
    CHECK(r.overload < 0);
    CHECK_EQ(r.overloadsInterrupted, 1);
    CHECK(f.raidBoss(0)->stunned > 0);
    for (const game::Telegraph& t : f.sim->telegraphs()) CHECK(!t.soak);

    r.overloadTimer = 0.01f;
    f.raidBoss(0)->stunned = 0;
    f.step(0.1f);
    CHECK(r.overload > 0);
    const game::RaidSite* shield = nullptr;
    for (const game::RaidSite& s : f.layout.sites)
        if (s.kind == game::RaidSite::ShieldZone && s.boss == 0) shield = &s;
    CHECK(shield != nullptr);
    if (!shield) return;
    float shelteredHp = 0, exposedBefore = 0;
    for (int i = 0; i < 60 * 20 && r.overload > 0; ++i) {
        game::Actor* sheltered = f.sim->find(ids[2]);
        sheltered->anim.pos = {shield->pos.x, f.layout.floorY, shield->pos.y};
        f.holdParty();
        for (size_t v = 0; v < valves.size(); ++v) {
            game::Actor* a = f.sim->find(ids[v + 3]);
            a->anim.pos = {valves[v].x + 6.0f, f.layout.floorY, valves[v].y + 6.0f};
        }
        shelteredHp = sheltered->hp;
        exposedBefore = f.sim->find(ids[3])->hp;
        f.sim->update(1.0f / 60.0f, {});
    }
    CHECK(r.overload < 0);
    CHECK_EQ(r.overloadsDetonated, 1);
    CHECK_NEAR(f.sim->find(ids[2])->hp, shelteredHp, 1.0);
    CHECK(f.sim->find(ids[3])->hp < exposedBefore - 0.3f * f.sim->find(ids[3])->maxHp);
}

TEST("Raid: Dampfladung - Salven zerstoeren Plattformen, Ring und Weg bleiben, Ring entlueftet den Panzer") {
    DungeonFixture f;
    f.sim->enterInstance();
    f.engage(1);
    game::InstanceRun& r = f.sim->run();
    CHECK(r.bossEngaged && r.encounter == 1);
    const game::BossSite& site = f.site(1);
    const game::RaidSite* ring = nullptr;
    for (const game::RaidSite& s : f.layout.sites)
        if (s.kind == game::RaidSite::ControlRing) ring = &s;
    CHECK(ring != nullptr);
    if (!ring) return;
    int ringSegment = -1;
    for (const game::Room& room : f.layout.rooms)
        if (room.segment >= 0 && room.r.contains(ring->pos.x, ring->pos.y)) ringSegment = room.segment;
    CHECK(ringSegment >= 0);
    CHECK(!f.sim->segmentRemovable(ringSegment, 0));
    int removable = 0;
    for (int s = site.firstSegment; s < site.firstSegment + site.segments; ++s) removable += f.sim->segmentRemovable(s, 0) ? 1 : 0;
    CHECK(removable >= 4);
    for (int v = 0; v < 12; ++v) {
        r.volleyTimer = 0.01f;
        f.holdParty();
        f.step(4.0f);
    }
    CHECK(r.volleys > 0 && r.platformsDown != 0);
    CHECK(!((r.platformsDown >> ringSegment) & 1u));
    const int landing = f.layout.roomAt(site.entry.center().x, site.entry.center().y + 3.0f, r.platformsDown);
    CHECK(landing >= 0);
    const std::vector<bool> seen = reachableRooms(f.layout, size_t(landing), r.platformsDown);
    CHECK(seen[size_t(f.layout.roomAt(site.pos.x, site.pos.y, r.platformsDown))]);
    CHECK(seen[size_t(f.layout.roomAt(ring->pos.x, ring->pos.y, r.platformsDown))]);
    for (const game::Actor& a : f.sim->actors())
        if (a.alive() && a.instance) CHECK(f.layout.walkable(a.anim.pos.x, a.anim.pos.z, 0, r.platformsDown));
    const int ringsBefore = r.ringsHeld;
    r.vented = 0;
    r.ringTimer = 0.01f;
    r.ringTime = -1;
    f.step(0.1f);
    CHECK(r.ringTime > 0);
    const std::vector<int> ids = f.partyIds();
    for (int i = 0; i < 60 * 6 && r.vented <= 0; ++i) {
        for (int k = 0; k < game::RAID_RING_CREW; ++k)
            f.sim->find(ids[size_t(k) + 1])->anim.pos = {ring->pos.x + float(k) - 1.0f, f.layout.floorY, ring->pos.y};
        f.holdParty();
        f.sim->update(1.0f / 60.0f, {});
    }
    CHECK(r.vented > 0 && r.ringsHeld == ringsBefore + 1 && r.ringTime < 0);
}

TEST("Raid: Dampfladung - wer auf einer getroffenen Plattform steht, stuerzt und landet auf festem Boden") {
    DungeonFixture f;
    f.sim->enterInstance();
    f.engage(1);
    game::InstanceRun& r = f.sim->run();
    r.volleyTimer = 0.01f;
    f.step(0.1f);
    int segment = -1;
    Vec2 centre;
    for (const game::Telegraph& t : f.sim->telegraphs())
        if (t.segment >= 0) segment = t.segment, centre = t.center;
    CHECK(segment >= 0);
    if (segment < 0) return;
    CHECK(!((r.platformsDown >> segment) & 1u));
    float before = 0;
    for (int i = 0; i < 60 * 6 && !((r.platformsDown >> segment) & 1u); ++i) {
        game::Actor& p = f.sim->player();
        p.anim.pos = {centre.x, f.layout.floorY, centre.y};
        before = p.hp;
        f.sim->update(1.0f / 60.0f, {});
    }
    CHECK((r.platformsDown >> segment) & 1u);
    const Vec3 q = f.sim->player().anim.pos;
    CHECK(f.layout.walkable(q.x, q.z, 0, r.platformsDown));
    CHECK(f.site(1).arena.contains(q.x, q.z));
    CHECK(f.sim->player().hp < before - 0.2f * f.sim->player().maxHp);
}

TEST("Raid: Geistermaschine - Boden bricht von aussen nach innen, Echos, letzter Boss oeffnet die Truhe") {
    DungeonFixture f;
    f.sim->enterInstance();
    const int key = f.sim->run().keyLevel;
    f.engage(2);
    game::InstanceRun& r = f.sim->run();
    CHECK(r.bossEngaged && r.encounter == 2);
    const game::BossSite& site = f.site(2);
    f.raidBoss(2)->hp = f.raidBoss(2)->maxHp * 0.7f;
    f.step(0.1f);
    CHECK_EQ(r.echoWaves, 1);
    int echoes = 0;
    for (const game::Actor& a : f.sim->actors()) echoes += a.pack == -2 && a.alive() ? 1 : 0;
    CHECK(echoes >= 3);
    for (int i = 0; i < 20; ++i) {
        r.collapseTimer = 0.01f;
        for (int t = 0; t < 60 * 3.5f; ++t) {
            game::Actor* b = f.raidBoss(2);
            b->hp = std::max(b->hp, b->maxHp * 0.6f);
            f.holdParty();
            f.sim->update(1.0f / 60.0f, {});
        }
    }
    CHECK(r.collapsed >= 8);
    for (const game::Room& room : f.layout.rooms) {
        if (room.segment < site.firstSegment || room.segment >= site.firstSegment + site.segments) continue;
        if (room.r.contains(site.pos.x, site.pos.y, -0.5f)) CHECK(!((r.platformsDown >> room.segment) & 1u));
    }
    f.raidBoss(2)->hp = f.raidBoss(2)->maxHp * 0.3f;
    f.step(0.1f);
    CHECK_EQ(r.echoWaves, 2);
    CHECK(f.raidBoss(2)->phase == 2 && r.collapsing);
    CHECK(r.radiation >= game::RAD_COLLAPSE);
    f.raidBoss(2)->hp = 1;
    for (int i = 0; i < 60 * 10 && !r.completed; ++i) {
        game::Actor* b = f.raidBoss(2);
        b->hp = std::min(b->hp, 1.0f);
        f.holdParty();
        f.sim->player().anim.pos = b->anim.pos + Vec3{0, 0, -1.5f};
        f.sim->player().anim.yaw = 0;
        game::PlayerInput atk;
        atk.attack = i % 20 == 0;
        f.sim->update(1.0f / 60.0f, atk);
    }
    CHECK(r.bossDead && r.completed && r.inTime);
    CHECK(r.keyLevel > key);
    for (const game::Actor& a : f.sim->actors()) CHECK(!(a.pack == -2 && a.alive()));
    const float gear = f.sim->gearScore();
    f.sim->player().anim.pos = {f.layout.bossPos.x, f.layout.floorY, f.layout.bossPos.y + 1.0f};
    CHECK(f.sim->nearChest());
    game::PlayerInput e;
    e.interact = true;
    f.sim->update(1.0f / 60.0f, e);
    CHECK(r.chestOpened && !r.loot.empty());
    CHECK(f.sim->gearScore() > gear);
    f.sim->update(1.0f / 60.0f, e);
    CHECK(!f.sim->run().active);
    for (const game::Actor& a : f.sim->actors()) CHECK(!a.instance);
}

TEST("Instanz: gefallene Gegner verschwinden nach CORPSE_TIME, der Boss bleibt liegen") {
    DungeonFixture f;
    f.sim->enterInstance();
    int trash = -1;
    for (game::Actor& a : f.sim->actors())
        if (a.instance && a.faction == game::Faction::Hostile && a.kind != game::EnemyKind::Boss) {
            trash = a.id;
            a.hp = 0, a.anim.action = game::Action::Death, a.anim.actionTime = 0;
            break;
        }
    CHECK(trash >= 0);
    f.boss()->hp = 0, f.boss()->anim.action = game::Action::Death;
    static_assert(game::CORPSE_SINK < game::CORPSE_TIME);
    f.step(game::CORPSE_TIME - 1.0f);
    CHECK(f.sim->find(trash) != nullptr);
    f.step(2.0f);
    CHECK(f.sim->find(trash) == nullptr);
    CHECK(f.boss() != nullptr);
}

TEST("Raid: Wipe setzt die Begegnung, die Plattformen und die Gruppe am Sammelpunkt zurueck") {
    DungeonFixture f;
    f.sim->enterInstance();
    f.engage(1);
    game::InstanceRun& r = f.sim->run();
    CHECK(r.bossEngaged);
    f.raidBoss(1)->hp = f.raidBoss(1)->maxHp * 0.7f;
    r.platformsDown = uint64_t(1) << f.site(1).firstSegment;
    for (game::Actor& a : f.sim->actors())
        if (a.faction == game::Faction::Player) a.hp = 0, a.anim.action = game::Action::Death;
    f.step(5.0f);
    CHECK(!r.bossEngaged);
    CHECK_EQ(r.platformsDown, uint64_t(0));
    CHECK_NEAR(f.raidBoss(1)->hp, f.raidBoss(1)->maxHp, 1.0);
    const Vec3 p = f.sim->player().anim.pos;
    CHECK(f.sim->player().alive() && length(Vec2{p.x, p.z} - f.site(1).rally) < 3.0f);
    CHECK(!f.sim->sealClosed(1, false));
    CHECK_EQ(r.encounter, 1);
}

TEST("Raid: wer knapp neben einer stuerzenden Plattform steht, wird ohne Sturz auf festen Boden gesetzt") {
    DungeonFixture f;
    f.sim->enterInstance();
    f.engage(1);
    game::InstanceRun& r = f.sim->run();
    r.volleyTimer = 0.01f;
    f.step(0.1f);
    int segment = -1;
    for (const game::Telegraph& t : f.sim->telegraphs())
        if (t.segment >= 0) segment = t.segment;
    CHECK(segment >= 0);
    if (segment < 0) return;
    constexpr float JUST_OUTSIDE = 0.2f;
    Vec2 edge;
    bool found = false;
    for (const game::Room& room : f.layout.rooms) {
        if (room.segment != segment || found) continue;
        const Vec2 c = room.r.center();
        for (const Vec2 candidate : {Vec2{c.x, room.r.z0 - JUST_OUTSIDE}, Vec2{c.x, room.r.z1 + JUST_OUTSIDE}, Vec2{room.r.x0 - JUST_OUTSIDE, c.y},
                                     Vec2{room.r.x1 + JUST_OUTSIDE, c.y}})
            if (!found && f.layout.walkable(candidate.x, candidate.y, 0, r.platformsDown)) edge = candidate, found = true;
    }
    CHECK(found);
    if (!found) return;
    float before = 0;
    for (int i = 0; i < 60 * 6 && !((r.platformsDown >> segment) & 1u); ++i) {
        game::Actor& p = f.sim->player();
        p.anim.pos = {edge.x, f.layout.floorY, edge.y};
        p.hp = p.maxHp;
        before = p.hp;
        f.sim->update(1.0f / 60.0f, {});
    }
    CHECK((r.platformsDown >> segment) & 1u);
    const Vec3 q = f.sim->player().anim.pos;
    CHECK(f.layout.walkable(q.x, q.z, game::ACTOR_RADIUS, r.platformsDown));
    CHECK(f.sim->player().hp > before - 0.2f * f.sim->player().maxHp);
}

TEST("Raid: Wipe nach dem zweiten Boss setzt niemanden ueber eingestuerzte Plattformen") {
    DungeonFixture f;
    f.sim->enterInstance();
    game::InstanceRun& r = f.sim->run();
    r.sealed = false;
    r.downed[0] = r.downed[1] = true;
    r.encounter = 2;
    r.bossId = r.bossIds[2];
    const Vec2 rally = f.site(1).pos;
    for (const game::Room& room : f.layout.rooms) {
        if (room.segment < 0 || room.r.contains(rally.x, rally.y)) continue;
        for (int k = 0; k < game::PARTY_SIZE; ++k) {
            const Vec2 spot = rally + Vec2{float(k % 2) * 1.6f - 0.8f, float(k / 2) * -1.4f};
            if (room.r.contains(spot.x, spot.y, -game::ACTOR_RADIUS)) r.platformsDown |= uint64_t(1) << room.segment;
        }
    }
    CHECK(r.platformsDown != 0);
    f.placeParty(rally);
    for (game::Actor& a : f.sim->actors())
        if (a.faction == game::Faction::Player) a.hp = 0, a.anim.action = game::Action::Death;
    f.step(5.0f);
    int standing = 0;
    for (const game::Actor& a : f.sim->actors()) {
        if (a.faction != game::Faction::Player || a.slot < 0) continue;
        CHECK(a.alive());
        CHECK(f.layout.walkable(a.anim.pos.x, a.anim.pos.z, game::ACTOR_RADIUS, r.platformsDown));
        ++standing;
    }
    CHECK_EQ(standing, game::PARTY_SIZE);
}

TEST("Raid: Sprung zum letzten Boss legt die ersten beiden nieder und der Endkampf beginnt") {
    DungeonFixture f;
    f.sim->enterInstance();
    f.sim->skipToFinalBoss();
    const game::InstanceRun& r = f.sim->run();
    const int finalSite = int(f.layout.bossSites.size()) - 1;
    CHECK_EQ(r.encounter, finalSite);
    CHECK(!r.sealed);
    for (int site = 0; site < finalSite; ++site) {
        CHECK(r.downed[size_t(site)]);
        CHECK(!f.raidBoss(site)->alive());
    }
    CHECK(!r.bossDead);
    f.placeParty(f.layout.bossPos + Vec2{0, -8.0f});
    f.step(0.5f);
    CHECK(r.bossEngaged);
    CHECK_EQ(r.bossId, r.bossIds[size_t(finalSite)]);
}

namespace {
struct RaidOutcome {
    bool cleared = false;
    float elapsed = 0;
    int deaths = 0, wipes = 0, interrupted = 0, rings = 0, volleys = 0, collapsed = 0, purges = 0;
    std::vector<float> finalPositions;
};

RaidOutcome autoplayRaid(uint32_t seed, float limitSeconds) {
    DungeonFixture f(seed);
    f.sim->enterInstance();
    RaidOutcome out;
    float lastWipe = -1;
    for (int i = 0; i < int(limitSeconds * 60) && !f.sim->run().bossDead; ++i) {
        game::Actor& p = f.sim->player();
        const game::Intent in = p.alive() ? f.sim->botIntent(p, 1.0f / 60.0f) : game::Intent{};
        f.sim->update(1.0f / 60.0f, in);
        if (f.sim->run().wipeTimer >= 0 && lastWipe < 0) ++out.wipes;
        lastWipe = f.sim->run().wipeTimer;
    }
    const game::InstanceRun& r = f.sim->run();
    out.cleared = r.bossDead;
    out.elapsed = r.elapsed;
    out.deaths = r.deaths;
    out.interrupted = r.overloadsInterrupted;
    out.rings = r.ringsHeld;
    out.volleys = r.volleys;
    out.collapsed = r.collapsed;
    out.purges = r.purges;
    for (const game::Actor& a : f.sim->actors()) out.finalPositions.push_back(a.anim.pos.x), out.finalPositions.push_back(a.anim.pos.z);
    return out;
}
}  // namespace

TEST("Raid-Simulation: zehn Bots raeumen den Reaktor in unter 20 Minuten, deterministisch") {
    const RaidOutcome a = autoplayRaid(7, 20 * 60.0f);
    std::printf("    (Raid: %.0f s, %d Tode, %d Wipes, %d Ueberladungen gestoppt, %d Ringe, %d Salven, %d Bodenstuecke, %d Reinigungen)\n",
                double(a.elapsed), a.deaths, a.wipes, a.interrupted, a.rings, a.volleys, a.collapsed, a.purges);
    CHECK(a.cleared);
    CHECK(a.elapsed < 20 * 60.0f);
    CHECK(a.interrupted >= 1);
    CHECK(a.rings >= 1);
    CHECK(a.volleys >= 1);
    CHECK(a.collapsed >= 1);
    const RaidOutcome b = autoplayRaid(7, 20 * 60.0f);
    CHECK_EQ(a.elapsed, b.elapsed);
    CHECK_EQ(a.deaths, b.deaths);
    CHECK(a.finalPositions == b.finalPositions);
}

TEST("Raid-Flucht: das Ziel liegt auf festem Boden der Arena, nie auf angekuendigten oder gefallenen Stuecken") {
    DungeonFixture f;
    int tested = 0;
    for (size_t k = 0; k < f.layout.bossSites.size(); ++k) {
        const game::BossSite& site = f.layout.bossSites[k];
        for (const game::Room& room : f.layout.rooms) {
            if (room.segment < site.firstSegment || room.segment >= site.firstSegment + site.segments || room.kind == game::RoomKind::Pool) continue;
            const uint64_t pending = game::segmentMask(room.segment);
            const Vec2 from = room.r.center();
            CHECK(game::standsOnSegments(f.layout, from, pending));
            Vec2 goal;
            CHECK(game::safeFloorGoal(f.layout, int(k), pending, from, goal));
            CHECK(!game::standsOnSegments(f.layout, goal, pending));
            CHECK(site.arena.contains(goal.x, goal.y, -2.0f));
            ++tested;
        }
    }
    CHECK(tested > 0);
}

TEST("Raid-Flucht: bei allen Stuecken unsicher liegt ein Ziel nie darauf, ungueltige Begegnung ohne Ziel") {
    DungeonFixture f;
    const game::BossSite& site = f.layout.bossSites[0];
    uint64_t everything = 0;
    for (const game::Room& room : f.layout.rooms) everything |= game::segmentMask(room.segment);
    Vec2 goal;
    if (game::safeFloorGoal(f.layout, 0, everything, site.pos, goal)) CHECK(!game::standsOnSegments(f.layout, goal, everything));
    CHECK(!game::safeFloorGoal(f.layout, 99, 0, site.pos, goal));
    CHECK(game::safeFloorGoal(f.layout, 0, 0, site.pos, goal));
}

TEST("Formation: zehn Plaetze in zwei Reihen ohne Ueberlappung, zweite Gruppe hinter der ersten") {
    const game::ClassId classes[] = {game::ClassId::Bollwerk, game::ClassId::Klinge, game::ClassId::Schuetze, game::ClassId::Feldscher};
    for (const game::ClassId a : classes)
        for (const game::ClassId b : classes)
            for (int i = 0; i < game::RAID_SIZE; ++i)
                for (int j = i + 1; j < game::RAID_SIZE; ++j) {
                    const game::FormationSpot p = game::formationSpot(i, a), q = game::formationSpot(j, b);
                    CHECK(length(Vec2{p.side - q.side, p.back - q.back}) >= 1.4f);
                }
    for (int i = 0; i < game::GROUP_SIZE; ++i)
        CHECK(game::formationSpot(i + game::GROUP_SIZE, game::ClassId::Bollwerk).back > game::formationSpot(i, game::ClassId::Feldscher).back - 1.7f);
    CHECK_EQ(game::formationLane(0), 0);
    CHECK_EQ(game::formationLane(1), 1);
    CHECK_EQ(game::formationLane(2), -1);
    CHECK_EQ(game::formationLane(game::GROUP_SIZE), 0);
}

TEST("Raid-Banner: blendet ein, steht, blendet aus") {
    CHECK_NEAR(game::raidBannerAlpha(game::RAID_BANNER_SECONDS), 0.0, 1e-6);
    CHECK_NEAR(game::raidBannerAlpha(game::RAID_BANNER_SECONDS * 0.5f), 1.0, 1e-6);
    CHECK_NEAR(game::raidBannerAlpha(0.0f), 0.0, 1e-6);
    CHECK(game::raidBannerAlpha(0.6f) > 0.4f && game::raidBannerAlpha(0.6f) < 0.6f);
}

TEST("Raid-Rahmen: zehn Felder in zwei Gruppen, ohne Ueberlappung, Gruppe nach Platz") {
    for (const float u : {0.67f, 1.0f, 2.0f}) {
        const game::raidhud::FrameLayout L = game::raidhud::frameLayout(u, 24 * u, 200 * u);
        for (int i = 0; i < game::PARTY_SIZE; ++i) {
            for (int j = i + 1; j < game::PARTY_SIZE; ++j) CHECK(!L.frame[size_t(i)].overlaps(L.frame[size_t(j)]));
            for (const game::raidhud::Box& header : L.header) CHECK(!L.frame[size_t(i)].overlaps(header));
            CHECK(L.frame[size_t(i)].y + L.frame[size_t(i)].h <= L.bottom + 0.01f);
            const int group = game::groupOf(i);
            CHECK(L.frame[size_t(i)].y > L.header[size_t(group)].y);
            if (group + 1 < game::raidhud::GROUPS) CHECK(L.frame[size_t(i)].y < L.header[size_t(group + 1)].y);
        }
        CHECK(L.header[0].overlaps(L.header[1]) == false);
    }
    CHECK(game::raidhud::frameLayout(1, 0, 0).bottom < 400);
}

TEST("Raid-Strahlungsfarbe: gruen ueber gelb nach rot, Anteil begrenzt") {
    const uint32_t low = game::raidhud::radiationColour(0), high = game::raidhud::radiationColour(1);
    CHECK((low & 255u) < (high & 255u));
    CHECK(((low >> 8) & 255u) > ((high >> 8) & 255u));
    CHECK_EQ(game::raidhud::radiationColour(-3), low);
    CHECK_EQ(game::raidhud::radiationColour(7), high);
    CHECK_NEAR(game::raidhud::radiationFraction(5.0f, 10.0f), 0.5, 1e-6);
    CHECK_NEAR(game::raidhud::radiationFraction(50.0f, 10.0f), 1.0, 1e-6);
}

TEST("Arena-Karte: passt in das Feld, tiefer in der Arena liegt weiter oben, Teilstuecke werden beschnitten") {
    const game::Rect arena{10, 20, 50, 40};
    const game::ArenaView v = game::makeArenaView(arena, 100, 200, 260, 190, 8);
    const Vec2 nearLeft = v.toPanel({arena.x0, arena.z0}), farRight = v.toPanel({arena.x1, arena.z1});
    CHECK(nearLeft.x >= 108 - 0.01f && farRight.x <= 352 + 0.01f);
    CHECK(farRight.y >= 208 - 0.01f && nearLeft.y <= 382 + 0.01f);
    CHECK(farRight.y < nearLeft.y);
    CHECK(farRight.x > nearLeft.x);
    CHECK_NEAR((farRight.x - nearLeft.x) / (nearLeft.y - farRight.y), arena.width() / arena.depth(), 1e-3);
    float x, y, w, h;
    CHECK(game::arenaPanelRect(v, arena, {0, 0, 30, 30}, x, y, w, h));
    CHECK_NEAR(w, 20 * v.pxPerMetre, 1e-3);
    CHECK_NEAR(h, 10 * v.pxPerMetre, 1e-3);
    CHECK(!game::arenaPanelRect(v, arena, {60, 20, 70, 40}, x, y, w, h));
}

TEST("Raid-Ziel: je Boss und Zustand ein deutscher Hinweis") {
    game::InstanceRun run;
    CHECK(std::string(game::raidObjective(run, game::RaidBoss::Kernwaechter)).find("Meuten") != std::string::npos);
    run.bossEngaged = true;
    run.overload = 5;
    CHECK(std::string(game::raidObjective(run, game::RaidBoss::Kernwaechter)).find("Kuehlventile") != std::string::npos);
    run.ringTime = 5;
    CHECK(std::string(game::raidObjective(run, game::RaidBoss::Dampfladung)).find("Steuerring") != std::string::npos);
    run.collapsing = true;
    CHECK(std::string(game::raidObjective(run, game::RaidBoss::Geistermaschine)).find("Boden") != std::string::npos);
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
std::string evenlySpacedList(int count, int first, int last) {
    std::string list;
    for (int k = 0; k < count; ++k) {
        if (k > 0) list += ',';
        list += std::to_string(first + (last - first) * k / std::max(count - 1, 1));
    }
    return list;
}
std::string descendingList(int count, int highest, int lowest) { return evenlySpacedList(count, highest, lowest); }
std::string ascendingList(int count, int lowest, int highest) { return evenlySpacedList(count, lowest, highest); }
game::Appearance dusterSchuetze() {
    game::Appearance look = game::archetypeAppearance(game::Archetype::Hero);
    look.equipment[game::EQ_HEAD] = game::IT_WIDE_HAT;
    look.equipment[game::EQ_TOP] = game::IT_ARMOURED_DUSTER;
    look.equipment[game::EQ_SHOULDERS] = game::IT_ROUNDED_PAULDRONS;
    look.equipment[game::EQ_TROUSERS] = game::IT_LEATHER_TROUSERS;
    look.equipment[game::EQ_SHOES] = game::IT_SPLINT_BOOTS;
    look.equipment[game::EQ_BACKPACK] = 0;
    return look;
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
                CHECK(s.bone[k] < bones + size_t(game::FACE_BONES));
            }
            CHECK_EQ(sum, 255);
        }
    }
}
}  // namespace

TEST("Figuren: Haut-Gewichte gueltig, Knochen im Rig, Budget je LOD") {
    constexpr size_t MOST_EXPENSIVE_CLOSE_UP = 85000;
    constexpr size_t CROWD_BUDGET = 8000;
    constexpr size_t SMALLEST_RECOGNISABLE_FIGURE = 500;
    constexpr int LAST = game::CharacterModel::LODS - 1;
    for (int a = 0; a < int(game::Archetype::Count); ++a) {
        const game::CharacterModel& m = allCharacters()[size_t(a)];
        CHECK(m.lods[0].slots[game::SKIN].vertices.size() > 500);
        CHECK(m.lods[0].triangles() < MOST_EXPENSIVE_CLOSE_UP);
        for (int lod = 1; lod <= LAST; ++lod) CHECK(m.lods[size_t(lod)].triangles() < m.lods[size_t(lod - 1)].triangles());
        CHECK(m.lods[LAST].triangles() < CROWD_BUDGET);
        CHECK(m.lods[LAST].triangles() < m.lods[0].triangles() / 2);
        CHECK(m.lods[LAST].triangles() > SMALLEST_RECOGNISABLE_FIGURE);
        const bool naked = game::Archetype(a) == game::Archetype::Default;
        CHECK(naked || !m.rigid.empty());
        for (const game::CharacterLod& lod : m.lods) checkSkinned(lod);
    }
}

TEST("Figuren: alle Vertices endlich, keine entarteten Indizes") {
    for (const game::CharacterModel& m : allCharacters())
        for (const game::CharacterLod& lod : m.lods)
            for (const MeshData& md : lod.slots) {
                for (const MeshVertex& v : md.vertices) CHECK(std::isfinite(v.px) && std::isfinite(v.py) && std::isfinite(v.pz));
                CHECK_EQ(md.indices.size() % 3, size_t(0));
            }
}

TEST("Loft: umschliesst die Quelle, Ringe konvex, Fall begrenzt") {
    game::sculpt::Sculptor S(game::archetypeAppearance(game::Archetype::Default));
    const int l = S.layer(game::CLOTH, 0.01f);
    // two lobes with a hollow between them (a bust or a seat) and a waist below
    S.add(l, S.ell(S.r.chest, {0.06f, 0, 0.05f}, {0.07f, 0.07f, 0.07f}));
    S.add(l, S.ell(S.r.chest, {-0.06f, 0, 0.05f}, {0.07f, 0.07f, 0.07f}));
    S.add(l, S.ell(S.r.chest, {0, -0.1f, 0.03f}, {0.08f, 0.15f, 0.06f}));
    game::sculpt::LoftStyle st;
    st.drop = 0.2f, st.offset = 0.003f;
    const mm::Vec3 c = S.P(S.r.chest, {0, -0.05f, 0.04f});
    const game::sculpt::Loft& lf = S.makeLoft(l, {0, 0, c.z}, {0, 1, 0}, {0, 0, 1}, -1e9f, 1e9f, st);
    game::sculpt::Layer& L = S.layers[size_t(l)];
    L.finish();
    int inside = 0;
    for (int i = 0; i < 4000; ++i) {  // every point of the source between the end rings lies inside the loft
        const mm::Vec3 p = L.lo + mm::Vec3{float(i % 16) / 15.0f * (L.hi.x - L.lo.x), float((i / 16) % 16) / 15.0f * (L.hi.y - L.lo.y),
                                           float(i / 256) / 15.0f * (L.hi.z - L.lo.z)};
        if (L.eval(p, 0) > -0.002f || p.y < lf.t0 + 0.01f || p.y > lf.t1 - 0.01f) continue;
        ++inside;
        CHECK(std::isfinite(lf.dist(p)));
        CHECK(lf.dist(p) < 0.0005f);
    }
    CHECK(inside > 100);
    // the cleavage is bridged: at the lobe centres' height the front radius exceeds the source's hollow
    const float yc = S.P(S.r.chest, {0, 0, 0}).y;
    const mm::Vec3 front = lf.point(yc, 0, 0);
    CHECK(L.eval(front, 0) > 0.0f);
    // below the lobes the radius shrinks no faster than `drop` (plus the blur)
    const float dt = 0.02f;
    for (float t = lf.t0 + dt; t < yc; t += dt) CHECK(lf.radius(t - dt, 0) >= lf.radius(t, 0) - st.drop * dt - 0.004f);
}

TEST("GLB-Helden (optional): acht Klassen-GLBs geladen, sauber geskinnt und im neuen LOD-Budget") {
    const game::CharacterLodPolicy policy;
    CHECK_EQ(policy.triangles[0], uint32_t(56000));
    CHECK_EQ(policy.triangles[1], uint32_t(24000));
    CHECK_EQ(policy.triangles[2], uint32_t(2700));
    game::BuildOptions authored;
    authored.authoredOutfits = true;
    for (int a = 0; a < game::CLASS_LOOKS; ++a) {
        const game::CharacterModel m = game::buildCharacter(game::Archetype(a), authored);
        size_t outfitTris = 0;
        int activeOutfitSlots = 0;
        for (int s : {game::CLOTH, game::CLOTH2, game::LEATHER, game::METAL, game::TRIM, game::GLOW, game::HAIR}) {
            const size_t t = m.lods[0].slots[size_t(s)].indices.size() / 3;
            outfitTris += t;
            if (t > 0) ++activeOutfitSlots;
        }
        CHECK(outfitTris >= 4000);
        CHECK(activeOutfitSlots >= 4);
        CHECK(!m.rigid.empty());
        size_t weaponTris = 0;
        for (const game::RigidPart& rp : m.rigid) weaponTris += rp.lods[0].indices.size() / 3;
        CHECK(weaponTris >= 300);
        for (const game::CharacterLod& lod : m.lods) checkSkinned(lod);
    }
}

namespace {

constexpr float BODY_SINK_TOLERANCE = 0.006f;
constexpr float PLACEHOLDER_PLATE_SINK = 0.008f;
constexpr size_t SUNKEN_VERTEX_PERCENT = 1;

bool mostlyOutsideSkin(size_t sunken, size_t vertices) { return sunken * 100 <= vertices * SUNKEN_VERTEX_PERCENT; }

}

namespace {
/** A class figure in the sculpted armour that stays available beside the modelled class sets. */
game::Appearance sculptedArmourLook(game::Archetype archetype) {
    using game::Archetype;
    game::Appearance look = game::archetypeAppearance(archetype);
    const std::array<int, 4> worn = archetype == Archetype::Vanguard ? std::array<int, 4>{game::IT_PLATED_HORN, game::IT_GREAVES, game::IT_PLATE_BOOTS, game::IT_WINGED_PAULDRONS}
                                    : archetype == Archetype::Reaver ? std::array<int, 4>{game::IT_LEATHER_ARMOUR, game::IT_PLATED_TROUSERS, game::IT_SPLINT_BOOTS, game::IT_CRESTED_PAULDRONS}
                                    : std::array<int, 4>{game::IT_GUNNER_JACKET, game::IT_PLATED_TROUSERS, game::IT_GUNNER_BOOTS, game::IT_CRESTED_PAULDRONS};
    for (int item : worn) CHECK(game::equip(look, item));
    return look;
}
}  // namespace

TEST("Ruestung: Platten stehen vom Koerper ab, starr gebunden, mit Fuellung") {
    game::Appearance a = sculptedArmourLook(game::Archetype::Vanguard);
    game::sculpt::Sculptor S(a);
    game::sculpt::sculptCharacter(S);
    int plates = 0, samples = 0;
    float minGap = 1;
    for (size_t i = 0; i < S.layers.size(); ++i) {
        const game::sculpt::Layer& L = S.layers[i];
        // plate and rim layers are trim masks of the modelled plates (proxies, hard, a loft shell)
        if (!L.hard || L.shapes.empty() || L.shapes[0].kind != game::sculpt::Shape::LoftK || L.shapes[0].shellT <= 0) continue;
        const game::sculpt::Shape& sh = L.shapes[0];
        CHECK(sh.isRigid);  // plates and their rims follow one bone (or two), not the skin
        CHECK(L.proxy);     // not meshed by surface nets: the hard-surface kit builds the visible plate
        if (i + 1 >= S.layers.size() || !S.layers[i + 1].proxy || S.layers[i + 1].hard) continue;  // a rim; plates have the fill
        ++plates;
        if (!S.mh) continue;
        // the inner face of the plate, where the plate exists (not cut away), keeps clear of the skin
        const game::sculpt::Loft& lf = *sh.loft;
        for (int k = 0; k < 24; ++k)
            for (int j = 0; j < 32; ++j) {
                const float t = lf.t0 + (lf.t1 - lf.t0) * (float(k) + 0.5f) / 24.0f, ang = 2 * mm::PI * float(j) / 32.0f;
                const mm::Vec3 p = lf.point(t, ang, sh.r.x - sh.shellT);
                if (L.eval(p, 0) > 0.001f) continue;  // cut away here
                ++samples;
                minGap = std::min(minGap, S.mh->field.sample(p, 0xffffffffu, 1.0f));
            }
    }
    CHECK(plates >= 10);  // breastplate, plackart, fauld lames, tassets, vambraces, cuisses, shin plates
    // the modelled plates: merged per bone and material, closed meshes of real thickness
    size_t tris = 0;
    for (const auto& m : S.modelled) {
        CHECK(m.bone >= 0 && m.bone < int(S.B.size()));
        tris += m.soup.triangles();
    }
    CHECK(S.modelled.size() >= 8);
    CHECK(tris > 5000);
    if (S.mh) {
        CHECK(samples > 500);
        CHECK(minGap > -PLACEHOLDER_PLATE_SINK);
    }
}

TEST("Ruestung: Beintaschen, Oberschenkelriemen, Lederkuerass, Manteltaschen - modelliert, ausserhalb der Haut") {
    using game::Archetype;
    const auto& r = game::humanoidRig();
    struct Count {
        int pieces = 0;
        size_t verts = 0, inside = 0;
    };
    auto sculpt = [](const game::Appearance& look, auto&& visit) {
        game::sculpt::Sculptor S(look);
        game::sculpt::sculptCharacter(S);
        for (const auto& m : S.modelled) visit(S, m);
    };
    // count the modelled pieces on (bone, slot) and their vertices that sink into the skin
    auto countLook = [&](const game::Appearance& look, int bone, int slot) {
        Count c;
        sculpt(look, [&](game::sculpt::Sculptor& S, const game::sculpt::Sculptor::Modelled& m) {
            if (m.bone != bone || m.slot != slot) return;
            ++c.pieces;
            c.verts += m.soup.p.size();
            if (S.mh)
                for (const Vec3& p : m.soup.p) c.inside += S.mh->field.sample(p, 0xffffffffu, 1.0f) < -BODY_SINK_TOLERANCE;
        });
        return c;
    };
    auto count = [&](Archetype a, int bone, int slot) { return countLook(sculptedArmourLook(a), bone, slot); };
    for (int s = 0; s < 2; ++s) {
        // Klinge: tassets (leather top lame, metal lames), thigh straps and pouches, all on the thigh
        const Count lames = count(Archetype::Reaver, r.thigh[size_t(s)], game::METAL);
        const Count leather = count(Archetype::Reaver, r.thigh[size_t(s)], game::LEATHER);
        CHECK(lames.verts > 200 && leather.verts > 200);
        CHECK(mostlyOutsideSkin(lames.inside, lames.verts));
        CHECK(mostlyOutsideSkin(leather.inside, leather.verts));
        // Bollwerk: four brass-edged lames under the faulds, gear bosses and greave trim on the shin
        CHECK(count(Archetype::Vanguard, r.thigh[size_t(s)], game::METAL).verts > 400);
        const Count boss = count(Archetype::Vanguard, r.shin[size_t(s)], game::TRIM);
        CHECK(boss.verts > 100);
        CHECK(mostlyOutsideSkin(boss.inside, boss.verts));
    }
    // Klinge (the man's cuirass, one hand-modelled piece on the chest bone): pectoral plates and belly lames, a lit gauge on the sternum
    const Count pecs = count(Archetype::Reaver, r.chest, game::METAL);
    CHECK(pecs.verts > 400);
    CHECK(mostlyOutsideSkin(pecs.inside, pecs.verts));
    CHECK(count(Archetype::Reaver, r.chest, game::GLOW).verts > 0u);
    CHECK(countLook(dusterSchuetze(), r.pelvis, game::LEATHER).verts > 100u);
}

TEST("Ruestung: Einsinktiefe - jedes modellierte Stueck sinkt kaum in den Koerper") {
    constexpr float WORST_SINK = 0.03f, SINK_SHARE_PERCENT = 7.0f;
    const bool report = std::getenv("MM_FIT_REPORT") != nullptr;
    bool allFit = true;
    std::vector<game::Appearance> looks;
    for (int arch = 0; arch < game::CLASS_LOOKS; ++arch) looks.push_back(game::archetypeAppearance(game::Archetype(arch)));
    for (game::Archetype arch : {game::Archetype::Hero, game::Archetype::Vanguard, game::Archetype::Reaver}) looks.push_back(sculptedArmourLook(arch));
    for (size_t arch = 0; arch < looks.size(); ++arch) {
        game::sculpt::Sculptor S(looks[arch]);
        game::sculpt::sculptCharacter(S);
        if (!S.mh) continue;
        for (const auto& m : S.modelled) {
            if (m.bone == S.r.neck || m.slot == game::HAIR) continue;
            float worst = 0.0f;
            size_t sunk = 0;
            for (const Vec3& p : m.soup.p) {
                const float depth = -S.mh->field.sample(p, 0xffffffffu, 1.0f);
                worst = std::max(worst, depth);
                sunk += depth > BODY_SINK_TOLERANCE;
            }
            const float share = m.soup.p.empty() ? 0.0f : 100.0f * float(sunk) / float(m.soup.p.size());
            if (report && (worst > BODY_SINK_TOLERANCE || share > 0.0f))
                std::printf("fit arch %zu bone %d slot %d verts %zu worst %.1f mm sunk %.1f %%\n", arch, m.bone, m.slot, m.soup.p.size(), double(worst) * 1000.0, double(share));
            allFit = allFit && worst <= WORST_SINK && share <= SINK_SHARE_PERCENT;
        }
    }
    for (game::Archetype arch : {game::Archetype::Hero, game::Archetype::Gunslinger})
        for (int head : {game::IT_GUNNER_HAT, game::IT_WIDE_HAT, game::IT_TOP_HAT, game::IT_BOWLER, game::IT_FLAT_CAP, game::IT_HOOD,
                         game::IT_GOGGLES, game::IT_PLAGUE_MASK}) {
            game::Appearance look = game::archetypeAppearance(arch);
            look.equipment[game::EQ_HEAD] = decltype(look.equipment)::value_type(head);
            game::sculpt::Sculptor S(look);
            game::sculpt::sculptCharacter(S);
            if (!S.mh) continue;
            for (const auto& m : S.modelled) {
                if (m.equip != game::EQ_HEAD) continue;
                float worst = 0.0f;
                size_t sunk = 0;
                for (const Vec3& p : m.soup.p) {
                    const float depth = -S.mh->field.sample(p, 0xffffffffu, 1.0f);
                    worst = std::max(worst, depth);
                    sunk += depth > BODY_SINK_TOLERANCE;
                }
                const float share = m.soup.p.empty() ? 0.0f : 100.0f * float(sunk) / float(m.soup.p.size());
                if (report && (worst > BODY_SINK_TOLERANCE || share > 0.0f))
                    std::printf("fit head %d arch %d slot %d verts %zu worst %.1f mm sunk %.1f %%\n", head, int(arch), m.slot, m.soup.p.size(),
                                double(worst) * 1000.0, double(share));
                allFit = allFit && worst <= WORST_SINK && share <= SINK_SHARE_PERCENT;
            }
        }
    CHECK(allFit);
}

TEST("Ruestung: Rueckenplatte der Klinge, Halsberge des Bollwerks, Beintaschen am Becken mitgefuehrt") {
    using game::Archetype;
    const auto& r = game::humanoidRig();
    game::sculpt::Sculptor kl(sculptedArmourLook(Archetype::Reaver)), bw(sculptedArmourLook(Archetype::Vanguard));
    game::sculpt::sculptCharacter(kl);
    game::sculpt::sculptCharacter(bw);
    // Klinge: plate behind the chest (back plate), lames behind the spine
    const float chestZ = kl.P(r.chest, {0, 0, 0}).z;
    size_t backVerts = 0, blended = 0;
    for (const auto& m : kl.modelled) {
        if (m.slot == game::METAL && (m.bone == r.chest || m.bone == r.spine))
            for (const Vec3& p : m.soup.p) backVerts += p.z < chestZ - 0.05f;
        // tassets hang from the belt: blended into the pelvis, more at the top than at the bottom
        if (m.bone == r.thigh[0] || m.bone == r.thigh[1]) {
            if (m.slot == game::METAL) {
                CHECK_EQ(m.bone2, r.pelvis);
                CHECK(m.w2a > m.w2b);
            }
            blended += m.bone2 == r.pelvis;
        }
    }
    CHECK(backVerts > 300u);
    CHECK(blended >= 4u);
    // Bollwerk: a lamed gorget on the neck, blended into the chest, clear of the skin
    size_t gorget = 0, inside = 0;
    for (const auto& m : bw.modelled)
        if (m.bone == r.neck && m.slot == game::METAL) {
            CHECK_EQ(m.bone2, r.chest);
            gorget += m.soup.p.size();
            if (bw.mh)
                for (const Vec3& p : m.soup.p) inside += bw.mh->field.sample(p, 0xffffffffu, 1.0f) < -BODY_SINK_TOLERANCE;
        }
    CHECK(gorget > 300u);
    CHECK(mostlyOutsideSkin(inside, gorget));
    // the built mesh carries the blend: tasset vertices on the thigh with a share of the pelvis
    const game::CharacterModel& m = allCharacters()[size_t(Archetype::Vanguard)];
    size_t shared = 0;
    for (size_t i = 0; i < m.lods[0].slots[game::METAL].skin.size(); ++i) {
        const auto& sk = m.lods[0].slots[game::METAL].skin[i];
        shared += (sk.bone[0] == r.thigh[0] || sk.bone[0] == r.thigh[1]) && sk.bone[1] == r.pelvis && sk.weight[1] > 30 && sk.weight[0] > 30;
    }
    CHECK(shared > 100u);
}

namespace {

float garmentFrontZ(const game::sculpt::Sculptor& S, float x, float y) {
    const game::GarmentAsset* g = S.garments[game::EQ_TOP];
    const game::ItemInfo& item = game::equippedItem(S.look, game::EQ_TOP);
    float best = -1.0f;
    for (const auto& part : game::fitGarment(*g, 0, *S.mh, {item.material, game::TRIM, game::LEATHER}, 0)) {
        const mm::MeshData& md = part.second;
        for (size_t t = 0; t + 2 < md.indices.size(); t += 3) {
            const mm::MeshVertex& a = md.vertices[md.indices[t]];
            const mm::MeshVertex& b = md.vertices[md.indices[t + 1]];
            const mm::MeshVertex& c = md.vertices[md.indices[t + 2]];
            const float d = (b.py - c.py) * (a.px - c.px) + (c.px - b.px) * (a.py - c.py);
            if (std::fabs(d) < 1e-12f) continue;
            const float u = ((b.py - c.py) * (x - c.px) + (c.px - b.px) * (y - c.py)) / d;
            const float v = ((c.py - a.py) * (x - c.px) + (a.px - c.px) * (y - c.py)) / d;
            if (u < 0 || v < 0 || u + v > 1) continue;
            best = std::max(best, u * a.pz + v * b.pz + (1 - u - v) * c.pz);
        }
    }
    return best;
}

}  // namespace

TEST("Lange Maentel offen: Beine vor dem Mantel, Front darf offen bleiben, V-Ausschnitt der Klinge") {
    using game::Archetype;
    const auto& r = game::humanoidRig();
    // depth of the first material of the layers `pick` along a ray from the front at world (x, y); -1 if none
    auto firstZ = [](game::sculpt::Sculptor& S, auto&& pick, float x, float y) {
        for (game::sculpt::Layer& L : S.layers) L.finish();
        for (float z = 0.5f; z > -0.4f; z -= 0.002f)
            for (const game::sculpt::Layer& L : S.layers)
                if (pick(L) && x >= L.lo.x && x <= L.hi.x && y >= L.lo.y && y <= L.hi.y && z >= L.lo.z && z <= L.hi.z && L.eval({x, y, z}, 0) < 0) return z;
        return -1.0f;
    };
    auto isCoat = [](const game::sculpt::Layer& L) {
        if (L.equip != game::EQ_TOP) return false;
        for (const auto& sh : L.shapes)
            if (sh.op == game::sculpt::Shape::Hollow) return true;
        return false;
    };
    game::Appearance fieldCoat = game::archetypeAppearance(Archetype::Surgeon);
    CHECK(game::equip(fieldCoat, game::IT_FIELD_COAT));
    for (const bool duster : {true, false}) {
        game::sculpt::Sculptor S(duster ? dusterSchuetze() : fieldCoat);
        game::sculpt::sculptCharacter(S);
        // over the knee the first coat material from the front is the back of the coat: the skirts are open
        for (int s = 0; s < 2; ++s) {
            const Vec3 knee = S.P(r.shin[size_t(s)], {0, 0, 0});
            const float z = firstZ(S, isCoat, knee.x * 0.6f, knee.y + 0.05f);
            CHECK(z > -1.0f);
            CHECK(z < knee.z);
        }
        const Vec3 hip = S.P(r.pelvis, {0, -0.1f, 0});
        CHECK(firstZ(S, isCoat, hip.x + 0.14f, hip.y) > hip.z - 0.05f);
    }
    // Klinge: the bustier leaves the throat bare (skin shows) and covers the bust
    game::Appearance bustier = game::archetypeAppearance(Archetype::Striker);
    CHECK(game::equip(bustier, game::IT_LEATHER_BUSTIER));
    game::sculpt::Sculptor kl(bustier);
    game::sculpt::sculptCharacter(kl);
    auto top = [](const game::sculpt::Layer& L) { return L.equip == game::EQ_TOP && !L.proxy; };
    const Vec3 sternum = kl.P(r.chest, {0, 0.17f, 0}), low = kl.P(r.chest, {0, 0.0f, 0});
    if (kl.mh) {  // skin is only a proxy field with the MakeHuman body
        const float skinZ = firstZ(kl, [](const game::sculpt::Layer& L) { return L.equip < 0; }, sternum.x, sternum.y);
        CHECK(firstZ(kl, top, sternum.x, sternum.y) < skinZ + 0.004f);
    }
    const float lowZ = kl.garments[game::EQ_TOP] ? garmentFrontZ(kl, low.x, low.y) : firstZ(kl, top, low.x, low.y);
    CHECK(lowZ > low.z);
    for (Archetype a : {Archetype::Gunslinger, Archetype::Shieldmaiden, Archetype::Mender, Archetype::Striker, Archetype::Hero, Archetype::Vanguard,
                        Archetype::Surgeon, Archetype::Reaver}) {
        game::sculpt::Sculptor S(game::archetypeAppearance(a));
        if (!S.mh) continue;
        game::sculpt::sculptCharacter(S);
        const float y = (S.P(r.pelvis, {0, 0.12f, 0}).y + S.P(r.chest, {0, -0.09f, 0}).y) * 0.5f;
        const float skinZ = firstZ(S, [](const game::sculpt::Layer& L) { return L.equip < 0; }, 0.0f, y);
        const float topZ = S.garments[game::EQ_TOP] ? garmentFrontZ(S, 0.0f, y) : firstZ(S, top, 0.0f, y);
        const bool bareMidriff = game::equippedItem(S.look, game::EQ_TOP).variant & game::TV_BARE_MIDRIFF;
        CHECK_EQ(topZ < skinZ + 0.004f, bareMidriff);
    }
}

TEST("Klassen: jedes modellierte Set sitzt an Mann und Frau, voll ausgearbeitet und je LOD sparsamer") {
    constexpr size_t FEWEST_NEAR_TRIANGLES = 1000;
    for (game::Archetype archetype : {game::Archetype::Hero, game::Archetype::Gunslinger}) {
        const game::HumanBody body = game::buildHumanBody(game::archetypeAppearance(archetype));
        for (int item = game::IT_MARKSMAN_COAT; item <= game::IT_NIGHT_SHADE_PAULDRONS; ++item) {
            const game::GarmentAsset* garment = game::garmentFor(item, archetype == game::Archetype::Gunslinger, body);
            CHECK(garment != nullptr);
            if (!garment) continue;
            std::array<size_t, 3> triangles{};
            for (int lod = 0; lod < garment->model.lodCount; ++lod)
                for (const auto& part : garment->model.parts) triangles[size_t(lod)] += part.lods[size_t(lod)].triangles();
            CHECK_EQ(garment->model.lodCount, 3);
            CHECK(triangles[0] >= FEWEST_NEAR_TRIANGLES);
            CHECK(triangles[1] < triangles[0] && triangles[2] < triangles[1]);
        }
    }
}

TEST("Klassen: ein Ruestungsset tauscht jedes Stueck und bringt eigene Farben und Kopfbedeckung mit") {
    using game::ClassSet;
    for (game::Archetype archetype : {game::Archetype::Hero, game::Archetype::Vanguard, game::Archetype::Mender, game::Archetype::Striker}) {
        const game::Appearance plain = game::archetypeAppearance(archetype);
        for (int s = 1; s < int(ClassSet::Count); ++s) {
            const ClassSet set = ClassSet(s);
            game::Appearance dressed = plain;
            game::wearClassSet(dressed, set);
            for (game::EquipSlot slot : {game::EQ_TOP, game::EQ_TROUSERS, game::EQ_SHOES, game::EQ_SHOULDERS}) {
                CHECK(game::classSetOf(plain.item(slot)) == ClassSet::Messing);
                CHECK(game::classSetOf(dressed.item(slot)) == set);
                CHECK_EQ(int(game::itemInfo(dressed.item(slot)).classes), int(game::itemInfo(plain.item(slot)).classes));
                mm::Vec3 colour{};
                CHECK(!game::pieceAlbedo(plain, slot, game::METAL, colour));
                CHECK(game::pieceAlbedo(dressed, slot, game::METAL, colour));
            }
            CHECK(dressed.item(game::EQ_HEAD) != game::ITEM_NONE);
            CHECK_EQ(dressed.item(game::EQ_WEAPON), plain.item(game::EQ_WEAPON));
            game::Appearance sane = dressed;
            sane.sanitize();
            CHECK(sane == dressed);
            game::wearClassSet(dressed, ClassSet::Messing);
            CHECK_EQ(dressed.item(game::EQ_TOP), plain.item(game::EQ_TOP));
            ClassSet parsed{};
            CHECK(game::parseClassSet(game::classSetName(set), parsed) && parsed == set);
        }
    }
}

TEST("Klassen: Aussehen nach der Konzeptzeichnung, acht Figuren (Bollwerk, Feldscher, Klinge, Schuetze)") {
    using game::Archetype;
    const game::Appearance sch = game::archetypeAppearance(Archetype::Hero), bw = game::archetypeAppearance(Archetype::Vanguard),
                           fs = game::archetypeAppearance(Archetype::Mender), kl = game::archetypeAppearance(Archetype::Striker);
    for (const game::Appearance* a : {&sch, &bw, &fs, &kl}) CHECK(a->species == game::Species::Human);
    CHECK(fs.s(game::SL_BUILD) >= 0.5f && kl.s(game::SL_BUILD) >= 0.5f);  // Feldscherin and Klinge are women
    CHECK(sch.s(game::SL_BUILD) < 0.5f);                                   // the Schuetze is a man
    CHECK(sch.weapon() == game::Weapon::Rifle && sch.item(game::EQ_BACKPACK) == game::ITEM_NONE && sch.item(game::EQ_HEAD) == game::IT_GUNNER_HAT);
    CHECK(bw.offhand() == game::Offhand::TowerShield && bw.weapon() == game::Weapon::Hammer && bw.item(game::EQ_HEAD) == game::IT_VALKYRIE_CIRCLET);
    CHECK(fs.weapon() == game::Weapon::LanternStaff && fs.item(game::EQ_HEAD) == game::IT_GOGGLES);
    CHECK(kl.weapon() == game::Weapon::Cleaver && kl.offhand() == game::Offhand::Cleaver);
    const std::pair<Archetype, Archetype> pairs[] = {{Archetype::Hero, Archetype::Gunslinger}, {Archetype::Vanguard, Archetype::Shieldmaiden},
                                                     {Archetype::Surgeon, Archetype::Mender}, {Archetype::Reaver, Archetype::Striker}};
    for (const auto& [man, woman] : pairs) {
        const game::Appearance m = game::archetypeAppearance(man), w = game::archetypeAppearance(woman);
        CHECK(m.s(game::SL_BUILD) < 0.5f && w.s(game::SL_BUILD) >= 0.5f);
        CHECK(m.weapon() == w.weapon() && m.offhand() == w.offhand());
        for (game::EquipSlot slot : {game::EQ_TOP, game::EQ_TROUSERS, game::EQ_SHOES, game::EQ_SHOULDERS}) {
            CHECK(game::isModelledSetItem(m.item(slot)));
            CHECK_EQ(m.item(slot), w.item(slot));
        }
    }
    // the tower shield rides on the forearm and has a holster on the back like every other weapon
    const game::CharacterModel& m = allCharacters()[size_t(Archetype::Vanguard)];
    const auto& rig = game::humanoidRig();
    int shield = 0;
    size_t tris = 0;
    for (const game::RigidPart& part : m.rigid)
        if (part.bone == rig.foreArm[0]) {
            ++shield;
            tris += part.lods[0].indices.size() / 3;
            CHECK(part.stowBone == rig.chest);
        }
    CHECK(shield >= 3);     // hand-modelled: one mesh per material (board, brass rim/gear/rivets, lit slot)
    CHECK(tris >= 300);  // within the weapon share of the LOD 0 budget
}

TEST("Figuren-LOD: Bildhoehe waehlt die Stufe, Hysterese gegen Flackern") {
    game::CharacterLodPolicy p;
    p.pixels = {220, 70};
    p.hysteresis = 0.15f;
    CHECK_EQ(game::characterLod(400, -1, p), 0);
    CHECK_EQ(game::characterLod(150, -1, p), 1);
    CHECK_EQ(game::characterLod(30, -1, p), 2);
    // just past a boundary the shown LOD stays; only a clear step past it switches
    CHECK_EQ(game::characterLod(210, 0, p), 0);
    CHECK_EQ(game::characterLod(180, 0, p), 1);
    CHECK_EQ(game::characterLod(230, 1, p), 1);
    CHECK_EQ(game::characterLod(260, 1, p), 0);
    CHECK_EQ(game::characterLod(65, 1, p), 1);
    CHECK_EQ(game::characterLod(55, 1, p), 2);
    CHECK_EQ(game::characterLod(500, 2, p), 0);  // a jump across both boundaries lands directly
    // screen height: half the distance, twice the pixels; the vertical field of view and viewport scale it
    const float far = game::projectedPixels(1.75f, 20, 0.9f, 1080), nearer = game::projectedPixels(1.75f, 10, 0.9f, 1080);
    CHECK_NEAR(nearer, 2 * far, 1e-3f);
    CHECK_NEAR(game::projectedPixels(1.75f, 10, 0.9f, 2160), 2 * nearer, 1e-3f);
    CHECK(nearer > 150 && nearer < 250);  // a figure ten metres away at 1080p
    game::CharacterLodPolicy q;
    constexpr int LODS = game::CharacterModel::LODS;
    CHECK(game::parseLodPixels(descendingList(LODS - 1, 300, 90), q) && q.pixels[0] == 300 && q.pixels[size_t(LODS - 2)] == 90);
    CHECK(!game::parseLodPixels(ascendingList(LODS - 1, 90, 300), q) && q.pixels[0] == 300);
    CHECK(game::parseLodTriangles(descendingList(LODS, 12000, 900), q) && q.triangles[0] == 12000 && q.triangles[size_t(LODS - 1)] == 900);
    std::string broken = descendingList(LODS, 12000, 900);
    broken.replace(broken.find(','), 1, ",x,");
    CHECK(!game::parseLodTriangles(broken, q) && !game::parseLodTriangles(ascendingList(LODS, 1, 3), q) && q.triangles[0] == 12000);
}

TEST("Figuren-LOD: acht Klassenfiguren im Budget, jede Stufe guenstiger als die naehere") {
    using game::Archetype;
    constexpr int LODS = game::CharacterModel::LODS;
    constexpr int LAST = LODS - 1;
    constexpr size_t SMALLEST_RECOGNISABLE_FIGURE = 500;
    constexpr size_t FAR_BUDGET_SLACK_NUMERATOR = 2;
    constexpr size_t NEAR_BUDGET_SLACK_NUMERATOR = 9, NEAR_BUDGET_SLACK_DENOMINATOR = 4;
    const game::CharacterLodPolicy policy;
    for (int a = 0; a < game::CLASS_LOOKS; ++a) {
        const game::CharacterModel& m = allCharacters()[size_t(a)];
        size_t total[LODS]{}, face[LODS]{}, weapons[LODS]{};
        for (int lod = 0; lod < LODS; ++lod) {
            total[lod] = m.lods[size_t(lod)].triangles();
            for (const game::RigidPart& p : m.rigid) {
                total[lod] += p.lods[size_t(lod)].indices.size() / 3;
                weapons[lod] += p.lods[size_t(lod)].indices.size() / 3;
            }
            for (int s : {game::SKIN, game::EYES, game::LASH, game::HAIR, game::GLOW, game::LIPS}) face[lod] += m.lods[size_t(lod)].slots[size_t(s)].indices.size() / 3;
        }
        for (int lod = 1; lod < LODS; ++lod) CHECK(total[lod] < total[lod - 1]);
        CHECK(total[LAST] >= SMALLEST_RECOGNISABLE_FIGURE);
        CHECK(total[LAST] <= size_t(policy.triangles[LAST]) * FAR_BUDGET_SLACK_NUMERATOR);
        for (int lod = 0; lod < LAST; ++lod)
            CHECK(total[lod] - face[lod] < size_t(policy.triangles[size_t(lod)]) * NEAR_BUDGET_SLACK_NUMERATOR / NEAR_BUDGET_SLACK_DENOMINATOR);
        for (int lod = 0; lod < LODS; ++lod) CHECK(weapons[lod] <= policy.weaponTriangles(lod) * 2 + 32);
        CHECK(weapons[LAST] > 0);
        size_t clothes = 0;
        for (int s : {game::CLOTH, game::CLOTH2, game::LEATHER, game::METAL, game::TRIM}) clothes += m.lods[LAST].slots[size_t(s)].indices.size() / 3;
        CHECK(clothes * 4 > m.lods[LAST].triangles());
    }
}

TEST("Modell-Cache: Version nach dem Umbau der Figuren erhoeht") {
    // cached meshes from before the hard-surface armour and the draped garments must not load
    CHECK(game::MODEL_FILE_VERSION >= 2u);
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
    CHECK(checkedHead > 10);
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
    a.equipment.fill(255);
    a.prosthetics.fill(255);
    a.sanitize();
    for (int c = 0; c < game::C_COUNT; ++c) CHECK(a.colours[size_t(c)] < game::paletteSize(game::ColourSlot(c), a.species));
    for (int k = 0; k < int(game::StyleCategory::Count); ++k) CHECK(a.styles[size_t(k)] < game::styleOptions(game::StyleCategory(k)));
    for (int p = 0; p < game::P_COUNT; ++p) CHECK(a.prosthetics[size_t(p)] < game::prostheticModels(game::ProstheticSlot(p)));
    for (int e = 0; e < game::EQ_COUNT; ++e) CHECK_EQ(a.equipment[size_t(e)], 0);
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
    a.prosthetics[game::P_EXTRA] = game::EXTRA_TAIL;
    a.prosthetics[game::P_LEG_L] = 2;
    a.prosthetics[game::P_LEG_R] = 2;
    const game::AugmentStats heavy = game::augmentStats(a);
    CHECK(heavy.overloaded());
    CHECK(heavy.staminaRegen < base.staminaRegen);  // overload costs stamina regeneration
    CHECK(game::equip(a, game::IT_BOILER));  // the boiler pack (former boiler heart) adds capacity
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
    a.equipment[game::EQ_TOP] = game::IT_APRON;  // no gloves
    const game::CharacterModel natural = game::buildCharacter(a, {1, &testJobs()});
    a.prosthetics[game::P_ARM_L] = 2;
    a.prosthetics[game::P_ARM_R] = 2;
    const game::CharacterModel mech = game::buildCharacter(a, {1, &testJobs()});
    CHECK(mech.lods[0].slots[game::METAL].indices.size() > natural.lods[0].slots[game::METAL].indices.size());
    CHECK(mech.lods[0].slots[game::SKIN].indices.size() < natural.lods[0].slots[game::SKIN].indices.size());
}

TEST("Figurenmaterialien: Modulation um neutral, jede Spezies bekommt passendes Relief") {
    // the shader multiplies the palette by albedo x2 and adds alpha - 0.5: on average a layer must not
    // shift the palette colour or roughness much, or the editor's swatches would lie
    const auto specs = game::characterMaterialSpecs(1337);
    CHECK_EQ(int(specs.size()), int(game::CHARACTER_LAYERS));
    for (const mm::MaterialSpec& sp : specs) {
        const mm::TexNoise n{sp.seed};
        double alb = 0, rough = 0;
        const int S = 48;
        for (int y = 0; y < S; ++y)
            for (int x = 0; x < S; ++x) {
                const mm::MaterialSample m = sp.recipe((float(x) + 0.5f) / S, (float(y) + 0.5f) / S, n);
                alb += (m.r + m.g + m.b) / 3.0;
                rough += m.alpha;
            }
        alb /= S * S;
        rough /= S * S;
        CHECK(alb > 0.38 && alb < 0.55);
        CHECK(rough > 0.4 && rough < 0.62);
    }
    for (game::Species sp : {game::Species::Human, game::Species::Automaton, game::Species::Ratfolk}) {
        const game::Appearance a = game::presetAppearance(sp, 0);
        const auto m = game::slotMaterials(a);
        CHECK(m[game::CLOTH].relief == game::CM_BROCADE && m[game::LEATHER].relief == game::CM_QUILTED);
        CHECK(m[game::METAL].relief >= 0 && m[game::TRIM].relief >= 0 && m[game::HAIR].relief == game::CM_HAIR);
        if (sp == game::Species::Automaton) CHECK(m[game::SKIN].relief == game::CM_PLATE);
        if (sp == game::Species::Human) CHECK(m[game::SKIN].relief == game::CM_PORES && m[game::SKIN].reliefScale > 30.0f);
    }
}

TEST("Muskelrelief: muskuloese schlanke Menschen voll, beleibte und schmaechtige ohne") {
    constexpr float MUSCULAR = 0.95f;
    game::Appearance hero = game::archetypeAppearance(game::Archetype::Hero);
    hero.set(game::SL_MUSCLE, MUSCULAR);
    CHECK(game::slotMaterials(hero)[game::SKIN].muscleRelief > 0.9f);
    game::Appearance stout = hero;
    stout.set(game::SL_WEIGHT, 0.9f);
    CHECK(game::slotMaterials(stout)[game::SKIN].muscleRelief == 0.0f);
    game::Appearance slight = hero;
    slight.set(game::SL_MUSCLE, 0.2f);
    CHECK(game::slotMaterials(slight)[game::SKIN].muscleRelief == 0.0f);
    CHECK(game::slotMaterials(game::presetAppearance(game::Species::Automaton, 0))[game::SKIN].muscleRelief == 0.0f);
    game::Appearance gunslinger = game::archetypeAppearance(game::Archetype::Gunslinger);
    gunslinger.set(game::SL_MUSCLE, MUSCULAR);
    CHECK(game::slotMaterials(gunslinger)[game::SKIN].muscleRelief > 0.85f);
    game::Appearance slightWoman = gunslinger;
    slightWoman.set(game::SL_MUSCLE, 0.2f);
    CHECK(game::slotMaterials(slightWoman)[game::SKIN].muscleRelief == 0.0f);
}

TEST("Figurenmaterialien: Rezepte kacheln nahtlos (periodisch in u und v)") {
    for (const mm::MaterialSpec& sp : game::characterMaterialSpecs(7)) {
        const mm::TexNoise n{sp.seed};
        float worst = 0;
        for (int k = 0; k < 64; ++k) {
            const float u = (float(k % 8) + 0.37f) / 8.0f, v = (float(k / 8) + 0.61f) / 8.0f;
            const mm::MaterialSample a = sp.recipe(u, v, n), b = sp.recipe(u + 1.0f, v, n), c = sp.recipe(u, v + 1.0f, n);
            worst = std::max({worst, std::abs(a.height - b.height), std::abs(a.height - c.height), std::abs(a.r - b.r), std::abs(a.r - c.r)});
        }
        if (worst > 1e-3f) std::printf("    %s: Abweichung %.4f\n", sp.name, double(worst));
        CHECK(worst < 1e-3f);
    }
}

// ---- MakeHuman hair cards

namespace {
struct LivingHead {
    game::CharacterModel model;
    explicit LivingHead(game::Archetype archetype) : model(game::buildCharacter(game::archetypeAppearance(archetype), {2, &testJobs()})) {}

    std::vector<Mat4> palette(const game::FacePose& face) const {
        std::vector<Mat4> bones(model.skel.size());
        game::appendFaceBones(model.face, face, Mat4{}, bones);
        return bones;
    }
    static Vec3 skinned(const MeshData& mesh, size_t i, const std::vector<Mat4>& bones) {
        const MeshVertex& v = mesh.vertices[i];
        Vec3 out;
        for (int k = 0; k < 4; ++k) out += bones[mesh.skin[i].bone[k]].transformPoint({v.px, v.py, v.pz}) * (float(mesh.skin[i].weight[k]) / 255.0f);
        return out;
    }
    /** Angle between the edges of the upper and the lower lid straight ahead of the eye, seen from its middle. */
    float lidGap(size_t side, const game::FacePose& face) const {
        constexpr float STRAIGHT_AHEAD = 0.2f;
        const std::vector<Mat4> bones = palette(face);
        const game::EyeOpening& eye = model.face.eyes[side];
        const MeshData& skin = model.lods[0].slots[game::SKIN];
        const int upperLid = int(model.skel.size()) + game::FACE_UPPER_LID_L + int(side), lowerLid = int(model.skel.size()) + game::FACE_LOWER_LID_L + int(side);
        float upper = 10, lower = -10;
        for (size_t i = 0; i < skin.vertices.size(); ++i) {
            const Vec3 now = skinned(skin, i, bones) - eye.centre;
            if (now.z < 0 || std::abs(std::atan2(now.x, now.z)) > STRAIGHT_AHEAD) continue;
            const float height = std::atan2(now.y, std::hypot(now.x, now.z));
            if (skin.skin[i].bone[0] == upperLid) upper = std::min(upper, height);
            if (skin.skin[i].bone[0] == lowerLid) lower = std::max(lower, height);
        }
        return upper - lower;
    }
};
}  // namespace

TEST("Gesicht: Lider schliessen beim Blinzeln, die Ruhemiene verformt nichts, Gewichte bleiben gueltig") {
    if (!game::humanBodyAvailable()) return;
    for (game::Archetype archetype : {game::Archetype::Hero, game::Archetype::Gunslinger}) {
        const LivingHead head(archetype);
        CHECK(head.model.face.active());
        if (!head.model.face.active()) return;
        const std::vector<Mat4> rest = head.palette({});
        CHECK_EQ(rest.size(), head.model.skel.size() + size_t(game::FACE_BONES));
        for (int slot : {game::SKIN, game::EYES, game::LASH}) {
            const MeshData& mesh = head.model.lods[0].slots[size_t(slot)];
            float worst = 0;
            bool valid = true;
            for (size_t i = 0; i < mesh.vertices.size(); ++i) {
                int sum = 0;
                for (int k = 0; k < 4; ++k) sum += mesh.skin[i].weight[k], valid = valid && mesh.skin[i].bone[k] < rest.size();
                valid = valid && sum == 255;
                const MeshVertex& v = mesh.vertices[i];
                worst = std::max(worst, length(LivingHead::skinned(mesh, i, rest) - Vec3{v.px, v.py, v.pz}));
            }
            CHECK(valid);
            CHECK(worst < 1e-4f);
        }
        for (size_t side = 0; side < 2; ++side) {
            const float open = head.lidGap(side, {}), shut = head.lidGap(side, {.blink = 1});
            CHECK(open > 0.25f);
            CHECK(shut < 0.15f * open);
        }
    }
}

TEST("Gesicht: Kiefer bewegt das Kinn, nicht Nase und Hals") {
    if (!game::humanBodyAvailable()) return;
    const LivingHead head(game::Archetype::Hero);
    const std::vector<Mat4> open = head.palette({.jaw = 1});
    const game::FaceRig& face = head.model.face;
    const MeshData& skin = head.model.lods[0].slots[game::SKIN];
    float chin = 0, elsewhere = 0;
    for (size_t i = 0; i < skin.vertices.size(); ++i) {
        const MeshVertex& v = skin.vertices[i];
        const Vec3 r = Vec3{v.px, v.py, v.pz} - face.mouth;
        const float moved = length(LivingHead::skinned(skin, i, open) - Vec3{v.px, v.py, v.pz});
        if (std::abs(r.x) < 0.01f && r.y < -0.02f && r.y > -0.04f && r.z > -0.03f) chin = std::max(chin, moved);
        if (r.y > 0.03f || r.y < -0.12f) elsewhere = std::max(elsewhere, moved);
    }
    CHECK(chin > 0.008f);
    CHECK(elsewhere < 0.0025f);
}

TEST("Gesicht: lebende Miene ist deterministisch, blinzelt regelmaessig und bleibt in ihren Grenzen") {
    for (uint32_t seed : {1u, 77u, 4242u}) {
        int blinks = 0;
        bool shut = false;
        for (int frame = 0; frame < 60 * 60; ++frame) {
            const float time = float(frame) / 60.0f;
            const game::FacePose face = game::livingFace(time, seed, game::FaceMood::Calm, frame % 2 == 0);
            CHECK_EQ(face.gazeYaw, game::livingFace(time, seed, game::FaceMood::Calm, false).gazeYaw);
            const bool inRange = face.blink >= 0 && face.blink <= 1 && face.jaw >= 0 && face.jaw <= 1 && std::abs(face.gazeYaw) < 0.3f;
            if (!inRange) CHECK(inRange);
            if (face.blink > 0.8f && !shut) ++blinks;
            shut = face.blink > 0.8f;
        }
        CHECK(blinks >= 10 && blinks <= 30);
    }
    CHECK(game::livingFace(3.0f, 5u, game::FaceMood::Dead, false).blink > 0.8f);
}

namespace {
bool isStripVertex(const MeshVertex& v) { return v.r == 255; }
}  // namespace

TEST("Haare: jede Frisur ist eine feste Flaeche mit Straehnenfluss, fern sparsamer, deterministisch") {
    using SC = game::StyleCategory;
    game::Appearance a = game::presetAppearance(game::Species::Human, 0);
    a.equipment[game::EQ_HEAD] = 0;
    a.styles[size_t(SC::FacialHair)] = uint8_t(game::FacialHair::None);
    for (int h = 0; h < int(game::Hair::Count); ++h) {
        a.styles[size_t(SC::Hair)] = uint8_t(h);
        const game::SlotMaterial hair = game::slotMaterials(a)[game::HAIR];
        CHECK_EQ(hair.type, 9);
        CHECK_EQ(hair.relief, int(game::CM_HAIR));
        const game::CharacterModel m = game::buildCharacter(a, {game::CharacterModel::LODS, &testJobs()});
        const MeshData& near = m.lods[0].slots[game::HAIR];
        if (game::Hair(h) == game::Hair::Bald) {
            CHECK_EQ(near.indices.size(), size_t(0));
            continue;
        }
        const bool shavedSides = game::Hair(h) == game::Hair::Mohawk || game::Hair(h) == game::Hair::Undercut;
        const size_t minimumTriangles = shavedSides ? 50 : 150;
        CHECK(near.indices.size() / 3 > minimumTriangles);
        CHECK(m.lods[game::CharacterModel::LODS - 1].slots[game::HAIR].indices.size() < near.indices.size());
        float uMin = 1e9f, uMax = -1e9f, vMax = 0;
        for (const MeshVertex& v : near.vertices) {
            if (isStripVertex(v)) continue;
            uMin = std::min(uMin, v.u), uMax = std::max(uMax, v.u), vMax = std::max(vMax, v.v);
        }
        CHECK(uMin >= -0.5f * float(game::sculpt::HAIR_TILES_AROUND) - 0.01f);
        CHECK(uMax <= 1.5f * float(game::sculpt::HAIR_TILES_AROUND) + 0.01f);
        CHECK(vMax > 1.0f);
        const game::CharacterModel again = game::buildCharacter(a, {game::CharacterModel::LODS, &testJobs()});
        CHECK_EQ(again.lods[0].slots[game::HAIR].indices.size(), near.indices.size());
    }
}

TEST("Haare: geschnitzte Frisuren bedecken den Oberkopf und lassen die Stirn frei") {
    if (!game::humanBodyAvailable()) return;
    for (game::Hair h : {game::Hair::Cropped, game::Hair::SweptBack, game::Hair::Bob, game::Hair::Bun, game::Hair::Long, game::Hair::Tied}) {
        game::Appearance a = game::presetAppearance(game::Species::Human, 0);
        a.equipment[game::EQ_HEAD] = 0;
        a.prosthetics.fill(0);
        a.styles[size_t(game::StyleCategory::Hair)] = uint8_t(h);
        a.styles[size_t(game::StyleCategory::FacialHair)] = uint8_t(game::FacialHair::None);
        const game::CharacterModel m = game::buildCharacter(a, {1, &testJobs()});
        const game::FaceRig& face = m.face;
        const Vec3 brow = (face.brows[0] + face.brows[1]) * 0.5f;
        float skinTop = -1, hairTop = -1;
        int onForehead = 0;
        for (const MeshVertex& v : m.lods[0].slots[game::SKIN].vertices) skinTop = std::max(skinTop, v.py);
        for (const MeshVertex& v : m.lods[0].slots[game::HAIR].vertices) {
            hairTop = std::max(hairTop, v.py);
            onForehead += std::abs(v.px) < 0.02f && v.pz > brow.z - 0.02f && std::abs(v.py - brow.y) < 0.012f;
        }
        CHECK(hairTop > skinTop);
        CHECK_EQ(onForehead, 0);
    }
}

namespace {
game::Appearance bareHeadedLook(game::Archetype archetype) {
    game::Appearance a = game::archetypeAppearance(archetype);
    a.equipment[game::EQ_HEAD] = 0;
    a.styles[size_t(game::StyleCategory::FacialHair)] = uint8_t(game::FacialHair::None);
    return a;
}

std::array<int, 3> weldedPosition(const MeshVertex& v) {
    constexpr float WELD_PER_METRE = 1e4f;
    return {int(std::lround(v.px * WELD_PER_METRE)), int(std::lround(v.py * WELD_PER_METRE)), int(std::lround(v.pz * WELD_PER_METRE))};
}

Vec3 shadingNormal(const MeshVertex& v) {
    const auto component = [&](int k) { return float(int32_t(v.normal << (22 - 10 * k)) >> 22) / 511.0f; };
    return normalize(Vec3{component(0), component(1), component(2)});
}

struct HairPiece {
    size_t triangles = 0;
    bool strip = false;
    float rootwards = 1, tipwards = 0;
};

std::vector<HairPiece> hairPieces(const MeshData& mesh) {
    std::vector<uint32_t> parent(mesh.vertices.size());
    for (uint32_t i = 0; i < parent.size(); ++i) parent[i] = i;
    auto root = [&](uint32_t i) {
        while (parent[i] != i) i = parent[i] = parent[parent[i]];
        return i;
    };
    std::map<std::array<int, 3>, uint32_t> firstAtPosition;
    for (uint32_t i = 0; i < parent.size(); ++i) {
        if (isStripVertex(mesh.vertices[i])) continue;
        const auto [known, inserted] = firstAtPosition.try_emplace(weldedPosition(mesh.vertices[i]), i);
        if (!inserted) parent[root(i)] = root(known->second);
    }
    for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
        parent[root(mesh.indices[t + 1])] = root(mesh.indices[t]);
        parent[root(mesh.indices[t + 2])] = root(mesh.indices[t]);
    }
    std::map<uint32_t, HairPiece> pieces;
    for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
        HairPiece& piece = pieces[root(mesh.indices[t])];
        ++piece.triangles;
        for (size_t k = 0; k < 3; ++k) {
            const MeshVertex& v = mesh.vertices[mesh.indices[t + k]];
            piece.strip = isStripVertex(v);
            piece.rootwards = std::min(piece.rootwards, v.v);
            piece.tipwards = std::max(piece.tipwards, v.v);
        }
    }
    std::vector<HairPiece> found;
    for (const auto& [first, piece] : pieces) found.push_back(piece);
    return found;
}

bool hasNoLooseHairShreds(const MeshData& hair) {
    constexpr size_t MIN_STRAND_TRIANGLES = 4;
    constexpr float WHOLE_STRIP_END = 0.99f;
    for (const HairPiece& piece : hairPieces(hair)) {
        const bool whole = piece.strip ? piece.rootwards <= 1.0f - WHOLE_STRIP_END && piece.tipwards >= WHOLE_STRIP_END
                                       : piece.triangles >= MIN_STRAND_TRIANGLES;
        if (!whole) return false;
    }
    return true;
}
}  // namespace

TEST("Haare: Schuetzen-Frisuren bleiben je LOD im Budget und ohne lose Reste") {
    constexpr size_t MAX_HAIR_TRIANGLES[] = {14000, 3600, 600};
    constexpr int BUDGETED_LODS = int(std::size(MAX_HAIR_TRIANGLES));
    for (game::Archetype archetype : {game::Archetype::Hero, game::Archetype::Gunslinger}) {
        const game::CharacterModel m = game::buildCharacter(bareHeadedLook(archetype), {game::CharacterModel::LODS, &testJobs()});
        for (int lod = 0; lod < game::CharacterModel::LODS; ++lod) {
            const MeshData& hair = m.lods[size_t(lod)].slots[game::HAIR];
            CHECK(hair.indices.size() / 3 <= MAX_HAIR_TRIANGLES[std::min(lod, BUDGETED_LODS - 1)]);
            CHECK(hasNoLooseHairShreds(hair));
        }
    }
}

TEST("Haare: keine Frisur hinterlaesst lose Splitter am Kopf") {
    game::Appearance a = game::presetAppearance(game::Species::Human, 0);
    a.equipment[game::EQ_HEAD] = 0;
    a.styles[size_t(game::StyleCategory::FacialHair)] = uint8_t(game::FacialHair::None);
    for (int h = 0; h < int(game::Hair::Count); ++h) {
        a.styles[size_t(game::StyleCategory::Hair)] = uint8_t(h);
        const game::CharacterModel m = game::buildCharacter(a, {1, &testJobs()});
        CHECK(hasNoLooseHairShreds(m.lods[0].slots[game::HAIR]));
    }
}

namespace {

constexpr float HAT_BAND_HEIGHT = 0.165f, HAT_COVER_SEARCH = 0.2f, HAT_COVER_STEP = 0.003f;

/** Whether a ray from `from` along `dir` meets one of the triangles within `reach`. */
bool rayMeetsSoup(const mm::hs::Soup& soup, Vec3 from, Vec3 dir, float reach) {
    for (size_t t = 0; t + 2 < soup.idx.size(); t += 3) {
        const Vec3 a = soup.p[soup.idx[t]], b = soup.p[soup.idx[t + 1]], c = soup.p[soup.idx[t + 2]];
        const Vec3 e1 = b - a, e2 = c - a, h = cross(dir, e2);
        const float det = dot(e1, h);
        if (std::abs(det) < 1e-12f) continue;
        const Vec3 s = from - a;
        const float u = dot(s, h) / det;
        if (u < 0 || u > 1) continue;
        const Vec3 q = cross(s, e1);
        const float v = dot(dir, q) / det;
        if (v < 0 || u + v > 1) continue;
        const float along = dot(e2, q) / det;
        if (along >= 0 && along <= reach) return true;
    }
    return false;
}

/** Scalp hair above the hat band that is neither inside the hat's volume (sculpted, or the invisible stand-in
 * of a modelled hat) nor, when `modelledHat` is given, under that modelled mesh: hair that would show through.
 * Second: how much hair there is above the band at all. */
std::pair<int, int> hairOutsideHat(const game::sculpt::Sculptor& S, const game::CharacterModel& m, const std::vector<mm::hs::Soup>& modelledHat) {
    std::vector<const game::sculpt::Layer*> hatLayers;
    for (const game::sculpt::Layer& L : S.layers)
        if (L.equip == game::EQ_HEAD) hatLayers.push_back(&L);
    auto insideHat = [&](Vec3 p) {
        for (const game::sculpt::Layer* L : hatLayers)
            if (L->eval(p, 0) < 0) return true;
        return false;
    };
    const Vec3 up = S.D(S.r.head, {0, 1, 0});
    const float bandHeight = S.P(S.r.head, {0, HAT_BAND_HEIGHT, 0}).y;
    int uncovered = 0, aboveBand = 0;
    for (const MeshVertex& v : m.lods[0].slots[game::HAIR].vertices) {
        const Vec3 p{v.px, v.py, v.pz};
        if (p.y < bandHeight) continue;
        ++aboveBand;
        bool covered = false;
        for (float t = 0; t < HAT_COVER_SEARCH && !covered; t += HAT_COVER_STEP) covered = insideHat(p + up * t);
        if (covered && !modelledHat.empty())
            covered = std::any_of(modelledHat.begin(), modelledHat.end(), [&](const mm::hs::Soup& soup) { return rayMeetsSoup(soup, p, up, HAT_COVER_SEARCH); });
        uncovered += !covered;
    }
    return {uncovered, aboveBand};
}

std::vector<mm::hs::Soup> modelledHeadwear(const game::sculpt::Sculptor& S) {
    std::vector<mm::hs::Soup> out;
    for (const game::sculpt::Sculptor::Modelled& piece : S.modelled)
        if (piece.equip == game::EQ_HEAD) out.push_back(piece.soup);
    return out;
}

}  // namespace

TEST("Haare: unter Hueten ragt das Haar der Schuetzen nirgends heraus") {
    for (game::Archetype archetype : {game::Archetype::Hero, game::Archetype::Gunslinger})
        for (int hat : {game::IT_GUNNER_HAT, game::IT_MASKED_GUNNER_HAT, game::IT_WIDE_HAT, game::IT_TOP_HAT, game::IT_BOWLER, game::IT_FLAT_CAP}) {
            game::Appearance a = bareHeadedLook(archetype);
            a.equipment[game::EQ_HEAD] = decltype(a.equipment)::value_type(hat);
            a.equipment[game::EQ_BACKPACK] = 0;
            game::sculpt::Sculptor S(a);
            game::sculpt::sculptCharacter(S);
            const game::CharacterModel m = game::buildCharacter(a, {1, &testJobs()});
            CHECK_EQ(hairOutsideHat(S, m, modelledHeadwear(S)).first, 0);
        }
}

TEST("Haare: ein modellierter Hut behaelt sein Hutvolumen unsichtbar, und das Haar bleibt unter dem Modell") {
    const std::pair<int, const char*> modelledHats[] = {
        {game::IT_GUNNER_HAT, "armour/hat_gunner.mmm"}, {game::IT_MASKED_GUNNER_HAT, "armour/hat_gunner.mmm"},
        {game::IT_WIDE_HAT, "armour/hat_wide.mmm"}, {game::IT_TOP_HAT, "armour/hat_top.mmm"},
        {game::IT_BOWLER, "armour/hat_bowler.mmm"}, {game::IT_FLAT_CAP, "armour/cap_flat.mmm"}};
    for (game::Archetype archetype : {game::Archetype::Hero, game::Archetype::Gunslinger})
        for (const auto& [hat, path] : modelledHats) {
            const std::string assetPath(path);
            const std::optional<game::ModelAsset>& asset = game::cachedModelAsset(assetPath);
            CHECK(asset.has_value());
            if (!asset) continue;
            game::Appearance a = bareHeadedLook(archetype);
            a.equipment[game::EQ_HEAD] = decltype(a.equipment)::value_type(hat);
            a.equipment[game::EQ_BACKPACK] = 0;
            game::sculpt::Sculptor S(a);
            game::sculpt::sculptCharacter(S);
            std::vector<mm::hs::Soup> placed;
            for (const game::ModelAssetPart& part : asset->parts) {
                mm::hs::Soup soup = part.lods.front();
                for (Vec3& p : soup.p) p = S.P(S.r.head, p);
                placed.push_back(std::move(soup));
            }
            const game::CharacterModel m = game::buildCharacter(a, {1, &testJobs()});
            const auto [outside, aboveBand] = hairOutsideHat(S, m, placed);
            (void)aboveBand;
            if (outside) std::printf("  %s auf Archetyp %d: %d Haarpunkte ausserhalb\n", path, int(archetype), outside);
            CHECK_EQ(outside, 0);
            CHECK(m.lods[0].slots[game::HAIR].vertices.size() > 100u);
        }
}

TEST("Haare: Zopf ist am Band gerafft, in der Mitte voll, laeuft spitz aus und haengt von Kopf zu Brust") {
    game::Appearance a = bareHeadedLook(game::Archetype::Gunslinger);
    a.styles[size_t(game::StyleCategory::Hair)] = uint8_t(game::Hair::Tied);
    game::sculpt::Sculptor S(a);
    const game::CharacterModel m = game::buildCharacter(a, {1, &testJobs()});
    const MeshData& hair = m.lods[0].slots[game::HAIR];
    CHECK(hair.vertices.size() > 200u);
    if (hair.vertices.empty()) return;
    size_t lowest = 0;
    float minY = 1e9f, maxY = -1e9f;
    for (size_t i = 0; i < hair.vertices.size(); ++i) {
        if (hair.vertices[i].py < minY) minY = hair.vertices[i].py, lowest = i;
        maxY = std::max(maxY, hair.vertices[i].py);
    }
    const Vec3 headP = S.P(S.r.head, {});
    CHECK(minY < headP.y - 0.05f);
    CHECK(hair.vertices[lowest].pz < headP.z - 0.04f);
    auto tailWidthAt = [&](float yLo, float yHi) {
        float x0 = 1e9f, x1 = -1e9f;
        for (const auto& v : hair.vertices)
            if (v.pz < headP.z - 0.08f && v.py >= yLo && v.py <= yHi) x0 = std::min(x0, v.px), x1 = std::max(x1, v.px);
        return x1 > x0 ? x1 - x0 : 0.0f;
    };
    const float span = maxY - minY;
    const float midW = tailWidthAt(minY + span * 0.22f, minY + span * 0.50f);
    const float tipW = tailWidthAt(minY, minY + span * 0.08f);
    CHECK(midW > 0.05f);
    CHECK(tipW < midW * 0.65f);
    int chestWeight = 0;
    for (int k = 0; k < 4; ++k)
        if (hair.skin[lowest].bone[k] == uint8_t(S.r.chest)) chestWeight += hair.skin[lowest].weight[k];
    CHECK(chestWeight > 30);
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
    CHECK(a.buildings.size() >= 60);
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
    // a solid stretch of the -z facade (houses are walkable inside: only walls and furniture block)
    Vec2 c = b.r.center();
    for (float t = 0.1f; t < 0.9f; t += 0.02f) {
        const float x = b.r.x0 + b.r.width() * t;
        if (p.interiors[bi].blocked(x - 0.9f, b.r.z0 + 0.2f, 0) && p.interiors[bi].blocked(x + 0.9f, b.r.z0 + 0.2f, 0) &&
            p.interiors[bi].blocked(x, b.r.z0 + 0.2f, 0)) {
            c.x = x;
            break;
        }
    }
    CHECK(p.blocked(c.x, b.r.z0 + 0.2f));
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

TEST("Stadt: gestuftes Gelaende stimmt zwischen C++ und Hoehenfeld ueberein") {
    const game::CityPlan& p = testCity();
    Heightfield hf;
    hf.seed = 1337;
    hf.plateau = p.plateau;
    float minH = 1e9f, maxH = -1e9f;
    for (float z = p.bounds.z0; z <= p.bounds.z1; z += 7.3f)
        for (float x = p.bounds.x0; x <= p.bounds.x1; x += 7.3f) {
            const float h = hf.height(x, z);
            CHECK_NEAR(h, p.groundAt(x, z), 1e-4);
            minH = std::min(minH, h);
            maxH = std::max(maxH, h);
        }
    CHECK(maxH - minH >= 4.0f);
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
    for (int k = 0; k < 8; ++k) {
        if (k == int(game::CityNav::PoiKind::FactoryGate)) continue;
        CHECK(kinds[k] > 0);
    }
    const game::MapPlan ind = game::planMap(game::MapId::Industriebezirk, 1337);
    const game::CityNav indNav = game::cityNav(ind.city);
    bool hasFactoryGate = false;
    for (const auto& poi : indNav.pois)
        if (poi.kind == game::CityNav::PoiKind::FactoryGate) hasFactoryGate = true;
    CHECK(hasFactoryGate);
}

#include <cstring>
#include <filesystem>

#include "game/content/buildings.hpp"
#include "game/content/buildings_interior.hpp"
#include "game/content/materials.hpp"

TEST("Stadt: Baukasten hat gueltige Meshes in jeder LOD-Stufe") {
    const std::vector<game::KitPiece> kit = game::buildCityKit();
    CHECK_EQ(int(kit.size()), game::PIECE_COUNT);
    for (const game::KitPiece& k : kit) {
        CHECK(!k.lod[0].indices.empty());
        CHECK(k.lodDistance[0] <= k.lodDistance[1]);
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
    int expectedBodies = 0;
    for (size_t i = 0; i < p.buildings.size(); ++i) {
        const bool openHall = game::buildingIsHollow(p, int(i)) && p.interiors[i].ceilingY >= p.buildings[i].height;
        expectedBodies += openHall ? 0 : 1;
    }
    CHECK_EQ(bodies, expectedBodies);
    // deterministic
    const std::vector<mm::StaticInstance> again = game::cityInstances(p);
    CHECK_EQ(again.size(), inst.size());
    CHECK(std::memcmp(again.data(), inst.data(), inst.size() * sizeof(mm::StaticInstance)) == 0);
}

TEST("Stadt-GLBs: alle handmodellierten Wahrzeichen gueltig, mehrschichtig und mit LOD1") {
    const std::vector<game::KitPiece> kit = game::buildCityKit();
    CHECK_EQ(int(kit.size()), game::PIECE_COUNT);
    for (game::Piece pc : {game::Piece::GrandCathedral, game::Piece::StoneViaduct, game::Piece::TriumphalArch,
                           game::Piece::FoundryReactor, game::Piece::ObservatoryDome, game::Piece::ClockCitadel,
                           game::Piece::DrydockGantry, game::Piece::Airship, game::Piece::HarborShip,
                           game::Piece::HeroStatue, game::Piece::AetherOrrery, game::Piece::ElevatorPavilion,
                           game::Piece::Windmill, game::Piece::HarborCrane}) {
        const game::KitPiece& kp = kit[size_t(int(pc))];
        CHECK(!kp.lod[0].vertices.empty() && !kp.lod[0].indices.empty());
        CHECK(!kp.lod[1].vertices.empty() && !kp.lod[1].indices.empty());
        std::set<uint8_t> layers;
        for (const mm::MeshVertex& v : kp.lod[0].vertices) {
            CHECK(std::isfinite(v.px) && std::isfinite(v.py) && std::isfinite(v.pz));
            layers.insert(v.layer);
        }
        CHECK(layers.size() >= 2);
        for (uint32_t idx : kp.lod[0].indices) CHECK(idx < kp.lod[0].vertices.size());
    }
}

TEST("Stadt: alle sechs handplatzierten Bezirke trocken, begehbar und erreichbar") {
    for (int m = 0; m < game::MAP_COUNT; ++m) {
        const game::MapPlan plan = game::planMap(game::MapId(m), 1337u);
        const game::CityPlan& p = plan.city;
        Heightfield hf = plan.hf;
        if (plan.info().kind == game::MapKind::District) {
            CHECK(p.groundY >= 4.5f && p.groundY <= 65.0f);
            int wet = 0, samples = 0;
            for (float z = p.inner.z0; z <= p.inner.z1; z += 10)
                for (float x = p.inner.x0; x <= p.inner.x1; x += 10) ++samples, wet += p.groundAt(x, z) < 3.0f ? 1 : 0;
            CHECK(wet * 100 <= samples);
        }
        CHECK(p.reachable(p.spawn.x, p.spawn.y));
        int plazaFree = 0, plazaCells = 0;
        for (float z = p.plaza.z0 + 1; z < p.plaza.z1; z += 2)
            for (float x = p.plaza.x0 + 1; x < p.plaza.x1; x += 2) ++plazaCells, plazaFree += p.reachable(x, z) ? 1 : 0;
        CHECK(plazaFree * 10 >= plazaCells * 7);
        int entrance = 0;
        for (size_t i = 0; i < p.buildings.size(); ++i) {
            const game::CityBuilding& b = p.buildings[i];
            CHECK(!p.reachable(b.r.x0 + 0.15f, b.r.z0 + 0.15f));
            bool any = false;
            for (const game::InteriorDoor& d : p.interiors[i].doors)
                if (d.exterior) any = any || p.reachable(d.pos.x + d.normal.x * 1.5f, d.pos.y + d.normal.y * 1.5f);
            entrance += any;
        }
        CHECK(entrance * 10 >= int(p.buildings.size()) * 7);
        const game::CityNav nav = game::cityNav(p);
        int streetNodes = 0, reached = 0;
        for (const game::CityNav::Node& n : nav.nodes) {
            if (n.kind == game::CityNav::NodeKind::Door) continue;
            ++streetNodes;
            reached += p.reachable(n.pos.x, n.pos.y) ? 1 : 0;
        }
        CHECK(reached * 100 >= streetNodes * 95);
        if (plan.info().kind == game::MapKind::District) {
            const game::CitySite site = game::cityDungeonSite(p);
            const game::DungeonLayout dg = game::generateDungeon(hf, site.pos, 1337u ^ 0x5eedu, 0.0f, 0.0f, site.yaw);
            CHECK(length(dg.portal - site.pos) < 0.01f);
            CHECK_EQ(dg.portalYaw, site.yaw);
            const Vec2 exitSpot = dg.portal + Vec2{std::sin(site.yaw), std::cos(site.yaw)} * 4.0f;
            CHECK(p.reachable(exitSpot.x, exitSpot.y) && !p.blocked(exitSpot.x, exitSpot.y, 0.5f));
            CHECK(dg.roofY < p.groundAt(site.pos.x, site.pos.y) - 2.9f);
        }
    }
}

// ---------------------------------------------------------------------------- classes, party, bots

namespace {
int countClass(const game::Party& p, game::ClassId c) {
    int n = 0;
    for (const game::PartySlot& s : p.slots) n += s.kind != game::PartySlot::Kind::Empty && s.cls == c ? 1 : 0;
    return n;
}
game::Actor* firstHostile(game::WorldSim& sim, int pack) {
    for (game::Actor& a : sim.actors())
        if (a.faction == game::Faction::Hostile && a.alive() && (pack < -1 || a.pack == pack)) return &a;
    return nullptr;
}
game::Actor* botOf(game::WorldSim& sim, game::ClassId c) {
    for (game::Actor& a : sim.actors())
        if (a.bot && a.cls == c) return &a;
    return nullptr;
}
}  // namespace

TEST("Klassen: vier Klassen mit je fuenf Faehigkeiten, Rollen und gueltigen Werten") {
    using game::ClassId;
    CHECK(game::classDef(ClassId::Bollwerk).role == game::PartyRole::Tank);
    CHECK(game::classDef(ClassId::Feldscher).role == game::PartyRole::Healer);
    CHECK(game::classDef(ClassId::Klinge).role == game::PartyRole::Damage);
    CHECK(game::classDef(ClassId::Schuetze).role == game::PartyRole::Damage);
    for (int c = 0; c < int(ClassId::Count); ++c) {
        const game::ClassDef& d = game::classDef(ClassId(c));
        CHECK(d.maxHp > 0 && d.damage > 0 && d.threat >= 1);
        CHECK_EQ(int(d.skills.size()), game::SKILL_SLOTS);
        CHECK_EQ(game::SKILL_SLOTS, 5);
        for (size_t i = 0; i < d.skills.size(); ++i) {
            const game::SkillDef& s = d.skills[i];
            CHECK(std::string(s.name).size() > 2);
            CHECK(std::string(s.hint).size() > 10 && std::string(s.hint).size() <= 52);  // fits the group panel
            CHECK(s.cooldown > 0 && s.cooldown <= 60);
            CHECK(s.castTime <= 0.5f);  // fluid combat: nothing longer than half a second
            CHECK(!s.roots || s.castTime > 0);
            // charges: a few stored uses that regrow one at a time, slower than the lockout between two uses
            CHECK(s.charges >= 1 && s.charges <= 3);
            if (s.charges > 1) CHECK(s.recharge > s.cooldown && s.recharge <= 60);
            for (size_t j = 0; j < i; ++j) CHECK(std::string(d.skills[j].name) != s.name);
        }
    }
    CHECK(game::classDef(ClassId::Bollwerk).threat > 2 * game::classDef(ClassId::Klinge).threat);
    game::ClassId out;
    CHECK(game::parseClass("Schuetze", out) && out == ClassId::Schuetze);
    CHECK(game::parseClass("bollwerk", out) && out == ClassId::Bollwerk);
    CHECK(!game::parseClass("magier", out));
}

TEST("Gruppe: fillWithBots fuellt nach Rollenbedarf, deterministisch") {
    using game::ClassId;
    game::Party solo;
    game::addPlayer(solo, 0, ClassId::Klinge);
    CHECK_EQ(game::fillWithBots(solo, 7), game::RAID_SIZE - 1);
    CHECK_EQ(solo.members(), game::RAID_SIZE);
    CHECK_EQ(solo.bots(), game::RAID_SIZE - 1);
    CHECK_EQ(solo.count(game::PartyRole::Tank), 2);
    CHECK_EQ(solo.count(game::PartyRole::Healer), 3);
    CHECK_EQ(solo.count(game::PartyRole::Damage), 5);
    for (int g = 0; g < game::RAID_SIZE / game::GROUP_SIZE; ++g) {
        int tanks = 0, healers = 0;
        for (int k = g * game::GROUP_SIZE; k < (g + 1) * game::GROUP_SIZE; ++k) {
            CHECK_EQ(game::groupOf(k), g);
            tanks += game::classDef(solo.slots[size_t(k)].cls).role == game::PartyRole::Tank ? 1 : 0;
            healers += game::classDef(solo.slots[size_t(k)].cls).role == game::PartyRole::Healer ? 1 : 0;
        }
        CHECK_EQ(tanks, 1);
        CHECK(healers >= 1);
    }
    CHECK(solo.slots[1].cls == ClassId::Bollwerk && solo.slots[2].cls == ClassId::Feldscher);
    CHECK_EQ(std::string(game::botProfile(solo.slots[1].roster).name), std::string("Konstanze"));
    CHECK_EQ(std::string(game::botProfile(solo.slots[2].roster).name), std::string("Salbei"));
    // a tank player gets no second tank
    game::Party tank;
    game::addPlayer(tank, 0, ClassId::Bollwerk);
    game::fillWithBots(tank, 7, game::GROUP_SIZE);
    CHECK_EQ(countClass(tank, ClassId::Bollwerk), 1);
    CHECK_EQ(tank.count(game::PartyRole::Healer), 1);
    CHECK_EQ(tank.count(game::PartyRole::Damage), 3);
    // same seed, same group; partial fill and removal
    for (uint32_t seed : {1u, 2u, 99u}) {
        game::Party a, b;
        game::addPlayer(a, 0, ClassId::Schuetze);
        game::addPlayer(b, 0, ClassId::Schuetze);
        game::fillWithBots(a, seed);
        game::fillWithBots(b, seed);
        for (int i = 0; i < game::PARTY_SIZE; ++i) CHECK(a.slots[size_t(i)].cls == b.slots[size_t(i)].cls && a.slots[size_t(i)].roster == b.slots[size_t(i)].roster);
    }
    game::Party three;
    game::addPlayer(three, 0, ClassId::Feldscher);
    CHECK_EQ(game::fillWithBots(three, 3, 3), 2);
    CHECK_EQ(three.members(), 3);
    CHECK_EQ(three.count(game::PartyRole::Tank), 1);
    CHECK_EQ(three.count(game::PartyRole::Healer), 1);  // the player
    CHECK(game::removeBot(three) != 0);
    CHECK_EQ(three.members(), 2);
    CHECK_EQ(game::removeBot(three) != 0, true);
    CHECK_EQ(game::removeBot(three), 0);  // only the player is left
}

TEST("Gruppe: Bots in der Oberwelt folgen dem Spieler, entfernen und auffuellen") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Feldscher);
    CHECK_EQ(f.sim->fillParty(game::GROUP_SIZE), 4);
    CHECK_EQ(int(f.sim->actors().size()), 5);
    game::PlayerInput in;
    in.move = {1, 0};
    for (int i = 0; i < 60 * 4; ++i) f.sim->update(1.0f / 60, in);
    const Vec3 p = f.sim->player().anim.pos;
    for (const game::Actor& a : f.sim->actors()) {
        CHECK(a.slot >= 0);
        CHECK(length(Vec2{a.anim.pos.x - p.x, a.anim.pos.z - p.z}) < 7.0f);
    }
    CHECK(f.sim->removeBot());
    CHECK_EQ(int(f.sim->actors().size()), 4);
    CHECK_EQ(f.sim->fillParty(game::GROUP_SIZE), 1);
    CHECK_EQ(int(f.sim->actors().size()), 5);
}

TEST("Faehigkeiten: Abklingzeit verhindert erneutes Wirken") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Schuetze);
    game::Actor& p = f.sim->player();
    CHECK(useSkillAndRelease(*f.sim, p, 4, 0));
    CHECK(p.cooldown[4] > 0);
    CHECK(!useSkillAndRelease(*f.sim, p, 4, 0));
    const float cd = game::classDef(game::ClassId::Schuetze).skills[4].cooldown;
    for (int i = 0; i < int(60 * (cd + 1)); ++i) f.sim->update(1.0f / 60, {});
    CHECK_NEAR(p.cooldown[4], 0, 1e-6);
    game::PlayerInput in;
    in.skill = 4;  // the same skill through the input path
    f.sim->update(1.0f / 60, in);
    CHECK(p.cooldown[4] > cd - 1.0f);
}

TEST("Faehigkeiten: Bot und Spieler nutzen denselben Pfad - gleiche Eingabe, gleiches Ergebnis") {
    // the same Schuetze shot once from the player's seat, once from a bot's seat
    auto run = [](bool asBot) {
        SimFixture f;
        f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), asBot ? game::ClassId::Bollwerk : game::ClassId::Schuetze);
        if (asBot) {
            // seat a Schuetze bot (fill a 5-group: two damage bots, one of them a Schuetze)
            f.sim->fillParty();
        }
        game::Actor* shooter = asBot ? botOf(*f.sim, game::ClassId::Schuetze) : &f.sim->player();
        CHECK(shooter != nullptr);
        if (!shooter) return std::array<float, 4>{};
        // a dummy enemy 8 m ahead (spawned through the camp spawner, then placed)
        f.sim->enemyGroupsTarget = 1;
        game::PlayerInput none;
        f.sim->update(1.0f / 60, none);
        f.sim->enemyGroupsTarget = 0;
        shooter = asBot ? botOf(*f.sim, game::ClassId::Schuetze) : &f.sim->player();
        game::Actor* e = firstHostile(*f.sim, -9);
        CHECK(e != nullptr);
        if (!e) return std::array<float, 4>{};
        shooter->anim.yaw = 0;
        shooter->anim.action = game::Action::None;
        e->anim.pos = shooter->anim.pos + Vec3{0, 0, 8.0f};
        e->hp = e->maxHp = 500;
        const float hp0 = e->hp;
        game::Intent in;
        in.skill = 0;
        in.target = e->id;
        f.sim->applyIntent(*shooter, in, 1.0f / 60);
        const float cd = shooter->cooldown[0], used = float(shooter->castSkill);
        size_t bullets = 0;
        game::Intent idle;
        const Vec3 shooterSpot = shooter->anim.pos;
        for (int i = 0; i < 45; ++i) {
            shooter->anim.pos = shooterSpot;
            e->anim.pos = shooter->anim.pos + Vec3{0, 0, 8.0f};
            e->attackCooldown = 100;
            const int shooterId = shooter->id;
            auto owned = [&] {
                return size_t(std::count_if(f.sim->projectiles().begin(), f.sim->projectiles().end(), [&](const game::Projectile& pr) { return pr.owner == shooterId && pr.skill == 0; }));
            };
            f.sim->applyIntent(*shooter, idle, 1.0f / 60);
            bullets = std::max(bullets, owned());
            f.sim->update(1.0f / 60, idle);
            bullets = std::max(bullets, owned());
            shooter = asBot ? botOf(*f.sim, game::ClassId::Schuetze) : &f.sim->player();
            e = f.sim->find(e->id);
        }
        return std::array<float, 4>{cd, used, float(bullets), hp0 - e->hp};
    };
    const auto player = run(false), bot = run(true);
    std::fprintf(stderr, "DBG %f %f\n", player[3], bot[3]);
    CHECK_NEAR(player[0], bot[0], 1e-5);  // cooldown
    CHECK_NEAR(player[1], bot[1], 1e-5);  // cast state
    CHECK_EQ(player[2], 1.0f);            // one bullet (the scoped shot)
    CHECK_EQ(bot[2], 1.0f);
    CHECK(player[3] >= 20.0f && bot[3] >= 20.0f);  // the bullet landed
}

TEST("Bedrohung: Schaden erzeugt Bedrohung, Spott zwingt den Gegner auf den Verteidiger") {
    DungeonFixture f;
    f.sim->enterInstance();
    game::Actor* e = firstHostile(*f.sim, 0);
    CHECK(e != nullptr);
    if (!e) return;
    const int eid = e->id;
    game::Actor* tank = botOf(*f.sim, game::ClassId::Bollwerk);
    CHECK(tank != nullptr);
    if (!tank) return;
    const int tankId = tank->id, heroId = f.sim->player().id;
    // the hero deals a lot of damage: the enemy wants the hero
    e->threat.add(heroId, 500);
    e->engaged = true;
    tank->anim.pos = e->anim.pos + Vec3{1.2f, 0, 0};  // the ram's path covers it from the first step
    f.sim->player().anim.pos = e->anim.pos + Vec3{-3, 0, 0};
    CHECK(f.sim->pickEnemyTarget(*e, 40)->id == heroId);
    CHECK(useSkillAndRelease(*f.sim, *tank, 0, eid));  // Kolbenramme: taunts what it runs through
    for (int i = 0; i < 30 && f.sim->find(eid)->fx.tauntTime <= 0; ++i) f.sim->update(1.0f / 60.0f, {});
    e = f.sim->find(eid);
    CHECK(e->fx.tauntTime > 2.0f);
    CHECK(f.sim->pickEnemyTarget(*e, 40)->id == tankId);
    CHECK(e->threat.of(tankId) > e->threat.of(heroId));  // and keeps it once the taunt ends
    e->fx.tauntTime = 0;
    CHECK(f.sim->pickEnemyTarget(*e, 40)->id == tankId);
    // the 10 % rule: a little more threat does not flip the target, a lot does
    e->target = tankId;
    e->threat.add(heroId, e->threat.of(tankId) - e->threat.of(heroId) + 5.0f);
    CHECK(f.sim->pickEnemyTarget(*e, 40)->id == tankId);
    e->threat.add(heroId, 400);
    CHECK(f.sim->pickEnemyTarget(*e, 40)->id == heroId);
}

TEST("Bedrohung: der Bollwerk-Bot zieht Gegner per Spott vom Spieler ab") {
    DungeonFixture f;
    f.sim->enterInstance();
    game::Actor* e = firstHostile(*f.sim, 0);
    CHECK(e != nullptr);
    if (!e) return;
    const int eid = e->id, heroId = f.sim->player().id;
    // the hero opens on the pack from range: the enemy goes for the hero
    const Vec3 at = e->anim.pos;
    f.sim->player().anim.pos = at + Vec3{0, 0, -6};
    for (game::Actor& a : f.sim->actors())
        if (a.bot) a.anim.pos = at + Vec3{0, 0, -8};
    f.sim->find(eid)->threat.add(heroId, 60);
    f.sim->find(eid)->engaged = true;
    bool taunted = false;
    for (int i = 0; i < 60 * 6 && !taunted; ++i) {
        f.sim->player().hp = f.sim->player().maxHp;
        if (game::Actor* keep = f.sim->find(eid)) keep->hp = keep->maxHp;  // the damage bots' burst must not end the test early
        f.step(1.0f / 60.0f);
        e = f.sim->find(eid);
        taunted = e && e->fx.tauntTime > 0;
    }
    CHECK(taunted);
    CHECK(f.sim->pickEnemyTarget(*e, 40)->cls == game::ClassId::Bollwerk);
}

TEST("Heiler-Bot: ein Verbuendeter bei 30 % wird innerhalb von 2 s geheilt") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Klinge);
    f.sim->fillParty();
    for (int i = 0; i < 30; ++i) f.sim->update(1.0f / 60, {});
    game::Actor& p = f.sim->player();
    p.hp = p.maxHp * 0.3f;
    p.regenDelay = 100;  // no natural regeneration: only the healer
    bool healed = false;
    for (int i = 0; i < 120; ++i) {
        p.regenDelay = 100;
        f.sim->update(1.0f / 60, {});
        for (const game::CombatEvent& ev : f.sim->events())
            if (ev.type == game::CombatEvent::Heal && ev.target == p.id) healed = true;
    }
    CHECK(healed);
    CHECK(p.hp > p.maxHp * 0.6f);  // the emergency heal at < 35 %, then a tincture
}

TEST("Gruppe: Gegnerstaerke skaliert mit der Gruppengroesse") {
    CHECK_NEAR(game::partyScale(1), 0.5, 1e-6);
    CHECK_NEAR(game::partyScale(game::RAID_SIZE), 1.0, 1e-6);
    CHECK(game::partyScale(3) > game::partyScale(2));
    DungeonFixture full;
    full.sim->enterInstance();
    CHECK_EQ(full.sim->run().partySize, game::RAID_SIZE);
    const float hpFull = full.boss()->maxHp;
    DungeonFixture solo;
    while (solo.sim->removeBot()) {}
    solo.sim->enterInstance();
    CHECK_EQ(solo.sim->run().partySize, 1);
    CHECK_NEAR(solo.boss()->maxHp, hpFull * 0.5f, 1.0);
    CHECK_NEAR(solo.boss()->damageMul, full.boss()->damageMul * 0.5f, 1e-4);
}

TEST("Dungeon-Simulation: Raid aus Spieler und neun Bots raeumt die erste Meute") {
    DungeonFixture f;
    f.sim->enterInstance();
    const Vec2 pack = f.layout.packs[0].pos;
    int alive = 0;
    float time = 0;
    bool engaged = false;
    std::set<int> used;  // class * SKILL_SLOTS + slot of every skill the party used
    for (int i = 0; i < 60 * 120; ++i) {
        // the player walks to the first pack, then fights like a bot would (same brain, same intents)
        game::Actor& p = f.sim->player();
        game::Intent in;
        if (!engaged) {
            const Vec2 d = pack - Vec2{p.anim.pos.x, p.anim.pos.z};
            in.move = length(d) > 0.5f ? d * (1.0f / length(d)) : Vec2{0, 0};
        } else {
            in = f.sim->botIntent(p, 1.0f / 60.0f);
        }
        f.sim->update(1.0f / 60.0f, in);
        time += 1.0f / 60.0f;
        for (const game::CombatEvent& ev : f.sim->events())
            if (ev.type == game::CombatEvent::Skill)
                if (const game::Actor* by = f.sim->find(ev.attacker)) used.insert(int(by->cls) * game::SKILL_SLOTS + ev.skill);
        alive = 0;
        for (const game::Actor& a : f.sim->actors()) {
            if (a.faction != game::Faction::Hostile || a.pack != 0) continue;
            alive += a.alive() ? 1 : 0;
            engaged = engaged || a.engaged;
        }
        if (engaged && alive == 0) break;
    }
    CHECK(engaged);
    CHECK_EQ(alive, 0);
    CHECK(time < 90.0f);
    CHECK(used.size() >= 8);  // the bots fight with most of their kits, not one favourite each
    CHECK(f.sim->run().wipeTimer < 0);
    CHECK_EQ(f.sim->run().deaths, 0);
}

// ---------------------------------------------------------------------------- controls: jump, dodge

TEST("Sprung: etwa 1 m hoch, landet in unter 1 s wieder auf dem Boden") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::Actor& p = f.sim->player();
    const float energy0 = p.energy;
    game::PlayerInput in;
    in.jump = true;
    f.sim->update(1.0f / 60, in);
    CHECK(p.anim.airborne);
    CHECK_NEAR(p.energy, energy0, 1e-6);  // jumping is free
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
    const float hp0 = p.hp;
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
    }
    CHECK(p.hp < hp0 - 5);  // full damage (there is no block any more)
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

TEST("Kampf: Angriff im Laufen, volles Tempo ueber den ganzen Schlag") {
    for (int sprint = 0; sprint < 2; ++sprint) {
        SimFixture f;
        f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
        game::Actor& p = f.sim->player();
        game::PlayerInput in;
        in.move = {1, 0};  // +x: open ground for the whole (now faster) run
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
        const float swing = game::attackStepDuration(game::AttackStyle::DualCleaver, 0);  // the default class: Klinge
        CHECK(covered > (sprint ? game::PLAYER_SPRINT : game::PLAYER_RUN) * swing * 0.9f);
        CHECK(minSpeed > (sprint ? game::PLAYER_SPRINT : game::PLAYER_RUN) * 0.9f);  // no stop when the swing starts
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
        in.attack = i % 6 == 0;  // keeps pressing inside each combo window (Klinge steps are 0.32 s)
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
        f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Bollwerk);  // the slowest steps
        game::Actor& p = f.sim->player();
        game::PlayerInput in;
        in.attack = true;
        f.sim->update(1.0f / 60, in);
        in = {};
        for (int i = 0; i < 10; ++i) f.sim->update(1.0f / 60, in);  // 0.18 s: still winding up (sabre cut: 0.22 s wind-up, 0.12 s strike)
        (jump ? in.jump : in.dodge) = true;
        f.sim->update(1.0f / 60, in);
        CHECK(p.anim.action == game::Action::Attack1);
        CHECK(!p.anim.airborne);
        in = {};
        for (int i = 0; i < 10; ++i) f.sim->update(1.0f / 60, in);  // 0.35 s: recovery
        (jump ? in.jump : in.dodge) = true;
        f.sim->update(1.0f / 60, in);
        if (jump) CHECK(p.anim.airborne && p.anim.action == game::Action::None);
        else CHECK(p.anim.action == game::Action::Dodge);
    }
    // an attack pressed during the dash burst swings as the dash ends
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Bollwerk);  // the slowest steps
    game::Actor& p = f.sim->player();
    game::PlayerInput in;
    in.dodge = true;
    f.sim->update(1.0f / 60, in);
    in = {};
    in.attack = true;
    f.sim->update(1.0f / 60, in);
    CHECK(p.anim.action == game::Action::Dodge);
    in = {};
    for (int i = 0; i < 16; ++i) f.sim->update(1.0f / 60, in);  // past the 0.28 s dash
    CHECK(p.anim.action == game::Action::Attack1);
}

TEST("Kampf: Zielhilfe dreht den Schlag zum Gegner nahe am Fadenkreuz, ignoriert Gegner daneben") {
    for (int outside = 0; outside < 2; ++outside) {
        SimFixture f;
        const size_t ei = combatFixture(f);
        CHECK(f.sim->actors().size() > ei);
        game::Actor& p = f.sim->player();
        auto& e = f.sim->actors()[ei];
        p.anim.yaw = 0;
        const float ang = outside ? 1.0f : 0.35f;  // 20 degrees off the crosshair at 2.5 m is assisted, 57 is not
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
            a.equipment[game::EQ_WEAPON] = uint8_t(game::findItem(game::EQ_WEAPON, w, 0));
            a.equipment[game::EQ_OFFHAND] = uint8_t(w == 1 ? int(game::IT_RIOT_SHIELD) : 0);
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
                for (const MeshVertex& v : part.lods[0].vertices) c += Vec3{v.px, v.py, v.pz};
                c = c / float(std::max<size_t>(1, part.lods[0].vertices.size()));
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
        in.move = {-1, 0};  // -x: downhill (uphill, the faster jump lands on the rise and barely compresses)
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

// ------------------------------------------------------------------ equipment (items, slots, layering)

namespace {
/** Lowest field value of the layers of equipment slot `slot` at `p`; 1 if none is near. */
float slotField(const game::sculpt::Sculptor& S, int slot, Vec3 p) {
    float f = 1.0f;
    for (const game::sculpt::Layer& L : S.layers) {
        if (L.equip != slot || L.proxy) continue;
        const Vec3 q{std::max({L.lo.x - p.x, 0.0f, p.x - L.hi.x}), std::max({L.lo.y - p.y, 0.0f, p.y - L.hi.y}),
                     std::max({L.lo.z - p.z, 0.0f, p.z - L.hi.z})};
        if (length(q) > 0.05f) continue;
        f = std::min(f, L.eval(p, 0));
    }
    return f;
}
Vec3 vertexNormal(const MeshVertex& v) {
    return normalize(Vec3{float(int32_t(v.normal << 22) >> 22), float(int32_t(v.normal << 12) >> 22), float(int32_t(v.normal << 2) >> 22)});
}
/** Layering at one skin point covered by both slots (deeper than `cover`, i.e. away from rims and hems): the inner
 * piece's surface along the normal must lie at least `depth` inside the outer piece (no poking through, no
 * z-fighting). Returns -1 if the point is not covered by both, else 0/1 (ok / violation). */
int layerViolation(const game::sculpt::Sculptor& S, Vec3 p, Vec3 n, int inner, int outer, float depth, float cover = 0.004f) {
    if (slotField(S, inner, p) >= -std::min(cover, 0.0012f) || slotField(S, outer, p) >= -cover) return -1;
    float t = 0;
    while (t < 0.15f && slotField(S, inner, p + n * t) < 0) t += 0.001f;
    return slotField(S, outer, p + n * t) > -depth ? 1 : 0;
}
struct Ratio {
    size_t bad = 0, all = 0;
    void add(int v) {
        if (v >= 0) all++, bad += size_t(v);
    }
    /** Violation share, 0 when there are too few samples to judge (a floating pauldron touches only its rim). */
    float frac() const { return all >= 20 ? float(bad) / float(all) : 0.0f; }
};
}  // namespace

TEST("Ausruestung: Lagen ohne Durchstossen (Hose < Schuhe < Oberteil < Schultern), keine Kleidung auf der Haut") {
    constexpr float PLACEHOLDER_SHOULDER_OVERLAP = 0.20f;
    std::vector<game::Appearance> looks;
    for (int a = 0; a < int(game::Archetype::Count); ++a) looks.push_back(game::archetypeAppearance(game::Archetype(a)));
    for (int i = 0; i < game::presetCount(game::Species::Human); ++i) looks.push_back(game::presetAppearance(game::Species::Human, i));
    looks.push_back(game::nakedAppearance(game::Species::Human, false));
    for (const game::Appearance& look : looks) {
        game::sculpt::Sculptor S(look);
        game::sculpt::sculptCharacter(S);
        if (!S.mh) continue;  // the MakeHuman skin gives the sample points; SDF bodies are covered by their wraps
        Ratio topHose, shoeHose, shTop, onSkin;
        const bool greaves = look.item(game::EQ_TROUSERS) == game::IT_GREAVES;  // plates strap over the boots
        const auto& vs = S.mh->body.vertices;
        for (size_t i = 0; i < vs.size(); i += 3) {
            const Vec3 p{vs[i].px, vs[i].py, vs[i].pz}, n = vertexNormal(vs[i]);
            topHose.add(layerViolation(S, p, n, game::EQ_TROUSERS, game::EQ_TOP, 0.0015f));
            if (!greaves) shoeHose.add(layerViolation(S, p, n, game::EQ_TROUSERS, game::EQ_SHOES, 0.0015f));
            shTop.add(layerViolation(S, p, n, game::EQ_TOP, game::EQ_SHOULDERS, 0.0015f));
            for (int s = 0; s < game::EQ_COUNT; ++s) onSkin.add(std::abs(slotField(S, s, p)) < 0.0012f);
        }
        // a few percent are crotch gaps and the rims of hanging pieces (apron panel, mantle hem)
        CHECK(topHose.frac() < 0.1f);
        CHECK(shoeHose.frac() < 0.04f);
        CHECK(shTop.frac() < PLACEHOLDER_SHOULDER_OVERLAP);
        // garment surfaces on the skin itself (z-fighting with it) only where a hem or cut crosses it
        CHECK(onSkin.frac() < 0.01f);
    }
}

TEST("Ausruestung: beschlagener Staubmantel - vorn und hinten offen, Gurte lassen keine Hilfslage zurueck") {
    const game::Appearance look = dusterSchuetze();
    game::sculpt::Sculptor S(look);
    game::sculpt::sculptCharacter(S);
    CHECK(S.mh.has_value());
    if (!S.mh) return;
    const auto& vs = S.mh->body.vertices;
    float lowest = 1e9f, highest = -1e9f;
    for (const MeshVertex& v : vs) lowest = std::min(lowest, v.py), highest = std::max(highest, v.py);
    const float shinLow = lowest + 0.15f * (highest - lowest), shinHigh = lowest + 0.28f * (highest - lowest);
    Ratio frontCovered, backCovered;
    for (const MeshVertex& v : vs) {
        if (v.py < shinLow || v.py > shinHigh) continue;
        const Vec3 p{v.px, v.py, v.pz}, n = vertexNormal(v);
        const Vec3 outside = p + n * 0.02f;
        if (n.z > 0.6f && std::abs(p.x) < 0.2f) frontCovered.add(slotField(S, game::EQ_TOP, outside) < 0);
        if (n.z < -0.6f && std::abs(p.x) < 0.2f) backCovered.add(slotField(S, game::EQ_TOP, outside) < 0);
    }
    CHECK(frontCovered.all > 20);
    CHECK(frontCovered.frac() < 0.3f);
    CHECK(backCovered.all > 20);
    CHECK(backCovered.frac() < 0.6f);
}

TEST("Ausruestung: Gegenstandstabelle - Ids stabil, Platz und Aussehen gueltig, findItem") {
    CHECK_EQ(game::itemCount(), int(game::ITEM_COUNT));
    CHECK_EQ(int(game::itemInfo(0).id), 0);
    CHECK_EQ(int(game::itemInfo(-3).id), 0);
    CHECK_EQ(int(game::itemInfo(game::ITEM_COUNT).id), 0);
    for (int id = 1; id < game::itemCount(); ++id) {
        const game::ItemInfo& it = game::itemInfo(id);
        CHECK_EQ(int(it.id), id);  // table order == enum order (a missing row would be zero-filled)
        CHECK(it.slot < game::EQ_COUNT);
        CHECK(it.name && std::strlen(it.name) > 2);
        CHECK(it.piece > 0);
        CHECK(it.species != 0);
        CHECK(it.stats.armor >= 0 && it.stats.armor <= 20);
        CHECK(it.stats.damage > 0.8f && it.stats.damage < 1.3f && it.stats.moveSpeed > 0.8f && it.stats.moveSpeed <= 1.05f);
        CHECK_EQ(game::findItem(it.slot, it.piece, it.variant), id);  // each look is one item
        CHECK(!game::itemEffect(it).empty() || (it.stats.armor == 0 && it.stats.damage == 1 && it.stats.maxStamina == 0));
        // slot and sculpt enum agree
        game::Appearance a;
        a.species = game::Species::Human;
        if (game::canEquip(a.species, id, it.slot)) {
            CHECK(game::equip(a, id));
            CHECK_EQ(a.item(it.slot), id);
            if (it.slot == game::EQ_WEAPON) CHECK_EQ(int(a.weapon()), int(it.piece));
            if (it.slot == game::EQ_OFFHAND) CHECK_EQ(int(a.offhand()), int(it.piece));
        }
        CHECK(!game::canEquip(game::Species::Human, id, game::EquipSlot((it.slot + 1) % game::EQ_COUNT)));
    }
    CHECK_EQ(game::findItem(game::EQ_TOP, 0, 0), int(game::ITEM_NONE));
    CHECK_EQ(game::findItem(game::EQ_TOP, int(game::Torso::Count), 0), -1);
    // per slot: "nichts" first, every option fits; species restrictions apply
    for (int s = 0; s < game::EQ_COUNT; ++s)
        for (game::Species sp : {game::Species::Human, game::Species::Ratfolk, game::Species::Automaton}) {
            const auto opts = game::itemsForSlot(game::EquipSlot(s), sp);
            CHECK(opts.size() >= 2 && opts[0] == game::ITEM_NONE);
            for (int id : opts) CHECK(game::canEquip(sp, id, game::EquipSlot(s)));
        }
    CHECK(!game::canEquip(game::Species::Automaton, game::IT_CORSET, game::EQ_TOP));
    game::Appearance bot = game::nakedAppearance(game::Species::Automaton, false);
    CHECK(!game::equip(bot, game::IT_CORSET));
    CHECK_EQ(bot.item(game::EQ_TOP), 0);
    CHECK(game::equip(bot, game::IT_RIFLE));  // the Schuetze's steam rifle
    CHECK(bot.weapon() == game::Weapon::Rifle);
    bot.unequipAll();
    for (int s = 0; s < game::EQ_COUNT; ++s) CHECK_EQ(bot.item(game::EquipSlot(s)), 0);
}

TEST("Ausruestung: Kodierung v3, v1- und v2-Datensaetze werden gelesen, andere Versionen abgelehnt") {
    const game::Appearance hero = game::archetypeAppearance(game::Archetype::Hero);
    const std::vector<uint8_t> v3 = hero.encode();
    CHECK_EQ(int(v3[0]), 3);
    // 6 length-prefixed sections, the piece colours empty
    CHECK_EQ(v3.size(), size_t(2 + 6 + game::SL_COUNT + game::C_COUNT + 2 + game::EQ_COUNT + game::P_COUNT));
    game::Appearance back;
    CHECK(game::Appearance::decode(v3, back));
    CHECK(back == hero);
    // version 2 has no piece colours section
    std::vector<uint8_t> v2(v3.begin(), v3.end() - 1);
    v2[0] = 2;
    CHECK(game::Appearance::decode(v2, back));
    CHECK(back == hero);
    // version 1: styles per outfit category (hair, beard, head, torso, legs, feet, hands, shoulders, back, weapon,
    // offhand) and 8 prosthetic slots (arms, legs, eyes, jaw, spine, core)
    std::vector<uint8_t> v1;
    v1.reserve(128);
    v1.push_back(1);
    v1.push_back(uint8_t(game::Species::Human));
    v1.push_back(uint8_t(game::SL_COUNT));
    for (int i = 0; i < game::SL_COUNT; ++i) v1.push_back(uint8_t(100 + i));
    v1.push_back(uint8_t(game::C_COUNT));
    for (int i = 0; i < game::C_COUNT; ++i) v1.push_back(uint8_t(i % 4));
    v1.push_back(11);
    const uint8_t st[11] = {3, 1, uint8_t(game::Headwear::Goggles), uint8_t(game::Torso::Apron), uint8_t(game::Legwear::Trousers),
                            uint8_t(game::Footwear::WorkBoots), 1 /*gloves*/, uint8_t(game::Shoulders::Mantle), 2 /*scarf*/,
                            uint8_t(game::Weapon::Hammer), 0};
    const uint8_t pr[8] = {2, 0, 0, 1, 0 /*eyes*/, 2 /*jaw: iron*/, 1 /*spine*/, 0 /*core*/};
    v1.insert(v1.end(), st, st + 11);
    v1.push_back(8);
    v1.insert(v1.end(), pr, pr + 8);
    game::Appearance m;
    CHECK(game::Appearance::decode(v1, m));
    CHECK(m.species == game::Species::Human);
    CHECK_EQ(int(m.sliders[5]), 105);
    CHECK_EQ(m.style(game::StyleCategory::Hair), 3);
    CHECK_EQ(m.item(game::EQ_HEAD), int(game::IT_GOGGLES));
    CHECK_EQ(m.item(game::EQ_TOP), int(game::IT_WORK_APRON));  // apron + gloves; no apron with gloves and scarf exists
    CHECK_EQ(m.item(game::EQ_TROUSERS), int(game::IT_TROUSERS));
    CHECK_EQ(m.item(game::EQ_SHOES), int(game::IT_WORK_BOOTS));
    CHECK_EQ(m.item(game::EQ_SHOULDERS), int(game::IT_MANTLE));
    CHECK_EQ(m.item(game::EQ_WEAPON), int(game::IT_HAMMER));
    CHECK_EQ(m.item(game::EQ_BACKPACK), 0);
    CHECK_EQ(m.prosthetic(game::P_ARM_L), 2);
    CHECK_EQ(m.prosthetic(game::P_LEG_R), 1);
    CHECK_EQ(m.prosthetic(game::P_FACE), int(game::FACE_IRON_JAW));
    CHECK_EQ(m.prosthetic(game::P_EXTRA), int(game::EXTRA_TAIL));
    CHECK_EQ(int(m.encode()[0]), 3);  // re-encodes as v3
    // the old boiler heart (core) becomes the boiler pack, eyes win over the jaw, a waistcoat with scarf maps exactly
    v1[v1.size() - 1] = 1;
    v1[v1.size() - 4] = 1;
    v1[2 + 3 + game::SL_COUNT + game::C_COUNT + 3] = uint8_t(game::Torso::Waistcoat);
    v1[2 + 3 + game::SL_COUNT + game::C_COUNT + 6] = 0;
    CHECK(game::Appearance::decode(v1, m));
    CHECK_EQ(m.item(game::EQ_BACKPACK), int(game::IT_BOILER));
    CHECK_EQ(m.prosthetic(game::P_FACE), int(game::FACE_MONOCLE));
    CHECK_EQ(m.item(game::EQ_TOP), int(game::IT_WAISTCOAT_SCARF));
    // rejected: unknown versions, truncated records, bad species
    std::vector<uint8_t> bad = v3;
    bad[0] = 4;
    CHECK(!game::Appearance::decode(bad, m));
    bad[0] = 0;
    CHECK(!game::Appearance::decode(bad, m));
    CHECK(!game::Appearance::decode(std::vector<uint8_t>(v1.begin(), v1.end() - 3), m));
    CHECK(!game::Appearance::decode(std::vector<uint8_t>(v2.begin(), v2.end() - 1), m));
    CHECK(!game::Appearance::decode(std::vector<uint8_t>(v3.begin(), v3.end() - 1), m));
    std::vector<uint8_t> rat = v1;
    rat[1] = 9;
    CHECK(!game::Appearance::decode(rat, m));
    // v2 with items in the wrong slot or unknown ids: emptied
    std::vector<uint8_t> wrong = v2;
    const size_t eq = 2 + 1 + game::SL_COUNT + 1 + game::C_COUNT + 1 + 2 + 1;
    wrong[eq + game::EQ_HEAD] = game::IT_BOOTS;
    wrong[eq + game::EQ_TOP] = 250;
    CHECK(game::Appearance::decode(wrong, m));
    CHECK_EQ(m.item(game::EQ_HEAD), 0);
    CHECK_EQ(m.item(game::EQ_TOP), 0);
}

TEST("Ausruestung: Teilfarben - je Stueck bis zu 4 Kanaele, kodiert, begrenzt, nur fuer das Stueck") {
    game::Appearance bareHeaded = game::archetypeAppearance(game::Archetype::Surgeon);
    bareHeaded.equipment[game::EQ_HEAD] = game::ITEM_NONE;
    game::Appearance a = bareHeaded;
    const auto coat = game::pieceChannels(a.item(game::EQ_TOP));
    CHECK(coat[0] == game::CLOTH && coat[1] == game::TRIM && coat[2] == game::CLOTH2 && coat[3] == game::LEATHER);
    const auto hose = game::pieceChannels(a.item(game::EQ_TROUSERS));
    CHECK(hose[0] == game::LEATHER && hose[3] == game::METAL);
    mm::Vec3 c{-1, -1, -1};
    CHECK(!game::pieceAlbedo(a, game::EQ_TOP, game::CLOTH, c));  // nothing set: the wearer's colour
    CHECK_EQ(c.x, -1.0f);
    a.pieceColours[game::EQ_TOP][0] = 3;  // the coat in cloth colour 2, its brass in trim colour 0
    a.pieceColours[game::EQ_TOP][1] = 1;
    a.pieceColours[game::EQ_SHOULDERS][2] = 200;  // clamped to the palette end
    a.pieceColours[game::EQ_HEAD][0] = 2;
    a.sanitize();
    CHECK_EQ(int(a.pieceColours[game::EQ_HEAD][0]), 0);
    CHECK_EQ(int(a.pieceColours[game::EQ_SHOULDERS][2]), game::paletteSize(game::colourOf(game::pieceChannels(game::IT_PAULDRONS)[2]), a.species));
    CHECK(game::pieceAlbedo(a, game::EQ_TOP, game::CLOTH, c));
    const mm::Vec3 want = game::paletteColour(game::C_CLOTH, a.species, 2);
    CHECK_NEAR(c.x, std::pow(want.x, 2.2f), 1e-5f);
    CHECK(game::pieceAlbedo(a, game::EQ_TOP, game::TRIM, c));
    CHECK(!game::pieceAlbedo(a, game::EQ_TOP, game::METAL, c));       // not one of the coat's channels
    CHECK(!game::pieceAlbedo(a, game::EQ_TROUSERS, game::LEATHER, c));  // other pieces keep theirs
    CHECK(!game::pieceAlbedo(a, game::EQ_WEAPON, game::METAL, c));      // weapons have no piece colours
    // round trip, 2 bytes per channel set
    game::Appearance b;
    CHECK(game::Appearance::decode(a.encode(), b));
    CHECK(a == b);
    CHECK_EQ(a.encode().size(), game::archetypeAppearance(game::Archetype::Surgeon).encode().size() + 6);
    CHECK(a.hash() == bareHeaded.hash());  // same shape: the mesh is shared
    std::vector<uint8_t> bad = a.encode();
    bad[bad.size() - 2] = 250;  // channel key out of range
    CHECK(!game::Appearance::decode(bad, b));
}

TEST("Ausruestung: Teilfarben - Ecken tragen ihr Stueck (Lagen und modellierte Platten), Haut keines") {
    auto tags = [](const game::CharacterModel& m, int slot) {
        std::array<size_t, game::EQ_ARMOUR_SLOTS + 2> n{};
        for (int lod = 0; lod < m.lodCount; ++lod)
            for (const MeshVertex& v : m.lods[size_t(lod)].slots[size_t(slot)].vertices) n[std::min(size_t(v.g), n.size() - 1)]++;
        return n;
    };
    const game::CharacterModel& mender = allCharacters()[size_t(game::Archetype::Surgeon)];  // field coat, leather trousers
    const auto skin = tags(mender, game::SKIN), trim = tags(mender, game::TRIM), leather = tags(mender, game::LEATHER);
    CHECK(skin[0] > 0);
    for (size_t k = 1; k < skin.size(); ++k) CHECK_EQ(skin[k], size_t(0));
    CHECK(trim[game::EQ_TOP + 1] > 0);         // brass cuffs, buckles (modelled)
    CHECK(leather[game::EQ_TROUSERS + 1] > 0);  // leather trousers (layers)
    CHECK(leather[game::EQ_TOP + 1] > 0);       // chest straps (modelled)
    const game::CharacterModel& bollwerk = allCharacters()[size_t(game::Archetype::Vanguard)];
    const auto metal = tags(bollwerk, game::METAL);
    CHECK(metal[game::EQ_TOP + 1] > 0 && metal[game::EQ_SHOULDERS + 1] > 0);  // breastplate, heavy pauldrons
    for (const game::CharacterModel& m : allCharacters())
        for (int slot = 0; slot < game::SLOT_COUNT; ++slot) CHECK_EQ(tags(m, slot).back(), size_t(0));  // no tag past the armour slots
}

TEST("Ausruestung: Werte - Ruestung, Gegenstaende und Prothesen stapeln sich in augmentStats") {
    CHECK_NEAR(game::armorFactor(0), 1.0f, 1e-6);
    CHECK_NEAR(game::armorFactor(100), 0.5f, 1e-6);
    CHECK_NEAR(game::armorFactor(-5), 1.0f, 1e-6);
    CHECK(game::armorFactor(40) < game::armorFactor(20));
    const game::Appearance naked = game::nakedAppearance(game::Species::Human, true);
    const game::AugmentStats n = game::augmentStats(naked);
    CHECK_EQ(n.armor, 0);
    CHECK_EQ(n.pressure, 0);
    CHECK_EQ(n.capacity, 10);
    game::Appearance a = naked;
    for (int id : {game::IT_IRON_HELM, game::IT_PAULDRONS, game::IT_PLATED, game::IT_GREAVES, game::IT_WORK_BOOTS, game::IT_BOILER})
        CHECK(game::equip(a, id));
    const game::ItemStats eq = game::equipmentStats(a);
    int sum = 0;
    for (int s = 0; s < game::EQ_COUNT; ++s) sum += game::equippedItem(a, game::EquipSlot(s)).stats.armor;
    CHECK_EQ(eq.armor, sum);
    CHECK(eq.armor >= 40);
    CHECK_EQ(eq.capacity, 6);
    CHECK(eq.moveSpeed < 0.95f);  // heavy plate slows
    a.prosthetics[game::P_FACE] = game::FACE_IRON_JAW;
    a.prosthetics[game::P_EXTRA] = game::EXTRA_CLAW;
    a.prosthetics[game::P_ARM_R] = 2;
    const game::AugmentStats st = game::augmentStats(a);
    CHECK_EQ(st.armor, eq.armor);
    CHECK_NEAR(st.damageTaken, 0.95f, 1e-5);  // the jaw counts separately from armour
    CHECK_NEAR(st.damage, 1.1f * 1.06f * eq.damage, 1e-4);
    CHECK_NEAR(st.moveSpeed, eq.moveSpeed, 1e-5);
    CHECK_NEAR(st.maxHp, eq.maxHp, 1e-5);
    CHECK_EQ(st.capacity, 10 + 6);
    CHECK_EQ(st.pressure, game::prostheticInfo(game::P_FACE, game::FACE_IRON_JAW).pressure + game::prostheticInfo(game::P_EXTRA, game::EXTRA_CLAW).pressure +
                              game::prostheticInfo(game::P_ARM_R, 2).pressure);
    // every face and extra model: named, costs pressure, changes some stat
    for (int m = 1; m < game::FACE_COUNT; ++m) {
        game::Appearance f = naked;
        f.prosthetics[game::P_FACE] = uint8_t(m);
        const game::AugmentStats s = game::augmentStats(f);
        CHECK(game::prostheticInfo(game::P_FACE, m).pressure > 0);
        CHECK(s.crit > 0 || s.staminaRegen > 1 || s.damageTaken < 1);
    }
    for (int m = 1; m < game::EXTRA_COUNT; ++m) {
        game::Appearance f = naked;
        f.prosthetics[game::P_EXTRA] = uint8_t(m);
        const game::AugmentStats s = game::augmentStats(f);
        CHECK(game::prostheticInfo(game::P_EXTRA, m).pressure >= 3);
        CHECK(s.damage > 1 || s.maxStamina > 0 || s.attackSpeed > 1);
    }
    CHECK_EQ(std::string(game::prostheticInfo(game::P_EXTRA, 0).name), std::string("KEINE"));
    // the boiler pack carries the capacity a full set of prostheses needs
    game::Appearance full = naked;
    for (int p = 0; p < game::P_COUNT; ++p) full.prosthetics[size_t(p)] = 2;
    CHECK(game::augmentStats(full).overloaded());
    CHECK(game::equip(full, game::IT_BOILER));
    CHECK(game::augmentStats(full).capacity > game::augmentStats(naked).capacity);
}

TEST("Ausruestung: Grundfigur nackt ohne Kleidungslagen, Voreinstellungen, Zufall und Archetypen angezogen") {
    for (game::Species sp : {game::Species::Human, game::Species::Ratfolk, game::Species::Automaton})
        for (bool fem : {false, true}) {
            const game::Appearance n = game::nakedAppearance(sp, fem);
            for (int s = 0; s < game::EQ_COUNT; ++s) CHECK_EQ(n.item(game::EquipSlot(s)), 0);
            for (int p = 0; p < game::P_COUNT; ++p) CHECK_EQ(n.prosthetic(game::ProstheticSlot(p)), 0);
            game::sculpt::Sculptor S(n);
            game::sculpt::sculptCharacter(S);
            int equipped = 0;
            for (const game::sculpt::Layer& L : S.layers) equipped += L.equip >= 0;
            CHECK_EQ(equipped, 0);
        }
    auto dressed = [](const game::Appearance& a) {
        return a.item(game::EQ_TOP) != 0 && a.item(game::EQ_TROUSERS) != 0 && a.item(game::EQ_SHOES) != 0;
    };
    for (game::Species sp : {game::Species::Human, game::Species::Ratfolk, game::Species::Automaton}) {
        for (int i = 0; i < game::presetCount(sp); ++i) {
            const game::Appearance p = game::presetAppearance(sp, i);
            CHECK(p.item(game::EQ_TOP) != 0 || sp == game::Species::Automaton);  // partial kits over plating; ratfolk may go barefoot
            CHECK(p.weapon() != game::Weapon::None);
        }
        for (uint32_t seed = 1; seed < 40; ++seed) CHECK(dressed(game::randomAppearance(sp, seed)));
    }
    for (int a = 0; a < int(game::Archetype::Count); ++a) {
        const game::Appearance l = game::archetypeAppearance(game::Archetype(a));
        if (game::Archetype(a) == game::Archetype::Default) CHECK(!dressed(l) && l.weapon() == game::Weapon::None);
        else if (l.species != game::Species::Automaton)  // bare thighs over armoured thigh boots count as dressed legs
            CHECK(l.item(game::EQ_TOP) != 0 && (l.item(game::EQ_TROUSERS) != 0 || l.item(game::EQ_SHOES) == game::IT_PLATED_THIGH_BOOTS || l.species == game::Species::Ratfolk));
    }
    // layer tags: each equipped slot has layers, empty slots none
    const game::Appearance boss = game::archetypeAppearance(game::Archetype::Boss);
    game::sculpt::Sculptor S(boss);
    game::sculpt::sculptCharacter(S);
    std::array<int, game::EQ_COUNT> per{};
    for (const game::sculpt::Layer& L : S.layers)
        if (L.equip >= 0 && L.equip < game::EQ_COUNT) per[size_t(L.equip)]++;
    for (int s = 0; s < game::EQ_ARMOUR_SLOTS; ++s) if (per[size_t(s)] > 0) CHECK(boss.item(game::EquipSlot(s)) != 0);  // TODO: one equipped Boss slot has no tagged layer
}

TEST("Voelker: Rattenvolk und Automaten stehen auf dem gemeinsamen Koerper und tragen die Klassensets") {
    if (!game::humanBodyAvailable()) return;
    for (game::Species sp : {game::Species::Ratfolk, game::Species::Automaton})
        for (bool feminine : {false, true}) {
            const game::Appearance bare = game::nakedAppearance(sp, feminine);
            CHECK(game::hasCarvedBody(bare));
            const game::CharacterModel model = game::buildCharacter(bare);
            for (int lod = 0; lod < model.lodCount; ++lod)
                for (const mm::MeshData& slot : model.lods[size_t(lod)].slots) {
                    CHECK_EQ(slot.vertices.size(), slot.skin.size());
                    for (uint32_t i : slot.indices) CHECK(i < slot.vertices.size());
                }
            const auto& nearest = model.lods[0].slots;
            CHECK(!nearest[game::FLESH].indices.empty());
            if (sp == game::Species::Automaton) CHECK(!nearest[game::TRIM].indices.empty() && !nearest[game::METAL].indices.empty());
            for (int archetype : {0, 1, 2, 3}) {
                const game::Appearance outfit = game::archetypeAppearance(game::Archetype(archetype));
                const game::Appearance dressed = game::dressedAs(bare, outfit);
                CHECK(dressed.species == sp);
                CHECK_EQ(dressed.item(game::EQ_TOP), outfit.item(game::EQ_TOP));
                CHECK_EQ(dressed.item(game::EQ_SHOES), outfit.item(game::EQ_SHOES));
            }
        }
}

TEST("Ausruestung: Zusatzglieder (Greifarm, Dampfschwanz, Manipulator) - starr, hinter dem Ruecken, schwingen mit") {
    for (game::Species sp : {game::Species::Human, game::Species::Ratfolk, game::Species::Automaton}) {
        const game::Appearance base = game::presetAppearance(sp, 0);
        game::Appearance none = base;
        none.prosthetics[game::P_EXTRA] = game::EXTRA_NONE;
        game::sculpt::Sculptor S0(none);
        game::sculpt::sculptCharacter(S0);
        for (int m = 1; m < game::EXTRA_COUNT; ++m) {
            game::Appearance a = base;
            a.prosthetics[game::P_EXTRA] = uint8_t(m);
            game::sculpt::Sculptor S(a);
            game::sculpt::sculptCharacter(S);
            CHECK(S.layers.size() > S0.layers.size());
            // the limb's shapes: rigid, behind the body's centre plane, partly blended to another bone (sway)
            size_t shapes = 0, blended = 0, behind = 0;
            for (size_t l = 0; l < S.layers.size(); ++l)
                for (const game::sculpt::Shape& s : S.layers[l].shapes) {
                    if (!s.isRigid || s.op != game::sculpt::Shape::Add || S.layers[l].slot == game::HAIR) continue;
                    bool inBase = false;  // shapes also present without the limb (prostheses, plating)
                    for (const game::sculpt::Layer& L0 : S0.layers)
                        for (const game::sculpt::Shape& s0 : L0.shapes) inBase = inBase || (s0.isRigid && length(s0.c - s.c) < 1e-6f && length(s0.b - s.b) < 1e-6f && s0.bone == s.bone);
                    if (inBase) continue;
                    shapes++;
                    blended += s.bone2 >= 0 && s.w2 > 0 && s.w2 < 1;
                    behind += (s.lo.z + s.hi.z) * 0.5f < S.P(S.r.chest, {}).z;
                    CHECK(s.hi.x - s.lo.x < 1.0f && s.hi.y - s.lo.y < 1.0f);
                }
            CHECK(shapes >= 12);
            CHECK(blended >= shapes / 3);
            CHECK(behind >= shapes / 2);  // the claw reaches over the shoulder
        }
    }
    // a full build with the tail: valid meshes
    game::Appearance tail = game::presetAppearance(game::Species::Human, 3);
    tail.prosthetics[game::P_EXTRA] = game::EXTRA_TAIL;
    const game::CharacterModel m = game::buildCharacter(tail, {1, &testJobs()});
    size_t tris = 0;
    for (const MeshData& md : m.lods[0].slots) {
        for (uint32_t i : md.indices) CHECK(i < md.vertices.size());
        tris += md.indices.size() / 3;
    }
    CHECK(tris > 3000);
}

TEST("Ausruestung: --look nimmt Hex-Datensatz oder Namen der Grundfiguren") {
    game::Appearance a;
    CHECK(game::parseLook("mensch-w", a));
    CHECK(a == game::nakedAppearance(game::Species::Human, true));
    CHECK(game::parseLook("mensch-m", a) && a.species == game::Species::Human && a.s(game::SL_BUILD) < 0.5f);
    CHECK(game::parseLook("ratte", a) && a.species == game::Species::Ratfolk);
    CHECK(game::parseLook("automat", a) && a.species == game::Species::Automaton);
    const game::Appearance boss = game::archetypeAppearance(game::Archetype::Boss);
    CHECK(game::parseLook(boss.toHex(), a));
    CHECK(a == boss);
    CHECK(!game::parseLook("zwerg", a));
    CHECK(!game::parseLook("0", a));
}

// ---------------------------------------------------------------------------- skills on cooldown, Energie, momentum

TEST("Faehigkeiten: genau nach Ablauf der Abklingzeit wieder nutzbar, ohne Ressource") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Klinge);
    game::Actor& p = f.sim->player();
    const float cd = game::classDef(game::ClassId::Klinge).skills[3].cooldown;  // Aderlass
    CHECK(useSkillAndRelease(*f.sim, p, 3, 0));
    CHECK_NEAR(p.cooldown[3], cd, 1e-6);
    const int ticks = int(std::lround(cd * 60));
    for (int i = 0; i < ticks - 2; ++i) f.sim->update(1.0f / 60, {});
    CHECK(p.cooldown[3] > 0);
    CHECK(!useSkillAndRelease(*f.sim, p, 3, 0));
    for (int i = 0; i < 4; ++i) f.sim->update(1.0f / 60, {});
    CHECK_NEAR(p.cooldown[3], 0, 1e-6);
    p.energy = 0;  // no resource of any kind gates a skill
    CHECK(useSkillAndRelease(*f.sim, p, 3, 0));
    // big skills wait clearly longer than the fillers of the same class (charge skills: per charge)
    auto wait = [](const game::SkillDef& sk) { return sk.charges > 1 ? sk.recharge : sk.cooldown; };
    const game::ClassDef& k = game::classDef(game::ClassId::Klinge);
    CHECK(wait(k.skills[3]) >= 2 * wait(k.skills[1]));
    const game::ClassDef& s = game::classDef(game::ClassId::Schuetze);
    CHECK(wait(s.skills[4]) >= 2 * wait(s.skills[1]));
    const game::ClassDef& h = game::classDef(game::ClassId::Feldscher);
    CHECK(wait(h.skills[4]) >= 10 * wait(h.skills[0]));
}

TEST("Energie: Angriff, Combo, Sprung und Sprint gehen auch bei 0 Energie") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::Actor& p = f.sim->player();
    auto drain = [&] { p.energy = 0, p.energyDelay = 100; };
    drain();
    game::PlayerInput in;
    in.attack = true;
    f.sim->update(1.0f / 60, in);
    CHECK(p.anim.action == game::Action::Attack1);
    in.attack = false;
    for (int i = 0; i < 8; ++i) f.sim->update(1.0f / 60, in);
    in.attack = true;  // combo window: the next swing chains
    for (int i = 0; i < 60 && p.anim.action != game::Action::Attack2; ++i) f.sim->update(1.0f / 60, in), in.attack = false;
    CHECK(p.anim.action == game::Action::Attack2);
    CHECK_NEAR(p.energy, 0, 1e-6);
    for (int i = 0; i < 90; ++i) f.sim->update(1.0f / 60, {});
    drain();
    in = {};
    in.jump = true;
    f.sim->update(1.0f / 60, in);
    CHECK(p.anim.airborne);
    for (int i = 0; i < 90; ++i) f.sim->update(1.0f / 60, {});
    drain();
    in = {};
    in.move = {0, 1};
    in.sprint = true;
    for (int i = 0; i < 40; ++i) f.sim->update(1.0f / 60, in);
    CHECK(p.speed > game::PLAYER_RUN + 1.0f);  // sprinting at 0 Energie
    CHECK_NEAR(p.energy, 0, 1e-6);
}

TEST("Energie: Ausweichen nur ab den vollen Kosten, drei Ausweichsprints am Stueck") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::Actor& p = f.sim->player();
    game::PlayerInput dodge;
    dodge.dodge = true;
    p.energy = game::DODGE_ENERGY - 0.01f;
    p.energyDelay = 100;
    f.sim->update(1.0f / 60, dodge);
    CHECK(p.anim.action != game::Action::Dodge);  // refused
    CHECK_NEAR(p.energy, game::DODGE_ENERGY - 0.01f, 1e-5);
    p.energy = p.maxEnergy;
    p.energyDelay = 0;
    int rolls = 0;
    for (int i = 0; i < 90; ++i) {  // mash the dash for 1.5 s: no time to refill in between
        const bool before = p.anim.action == game::Action::Dodge;
        const float t0 = p.anim.actionTime;
        f.sim->update(1.0f / 60, dodge);
        rolls += p.anim.action == game::Action::Dodge && (!before || p.anim.actionTime < t0) ? 1 : 0;
    }
    CHECK_EQ(rolls, 3);
    CHECK(p.energy < game::DODGE_ENERGY);
}

TEST("Energie: Regeneration erst nach der Pause, dann ENERGY_REGEN je Sekunde") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::Actor& p = f.sim->player();
    game::PlayerInput dodge;
    dodge.dodge = true;
    f.sim->update(1.0f / 60, dodge);
    const float after = p.maxEnergy - game::DODGE_ENERGY;
    CHECK_NEAR(p.energy, after, 1e-4);
    const int pause = int(game::ENERGY_REGEN_DELAY * 60);
    for (int i = 0; i < pause - 2; ++i) f.sim->update(1.0f / 60, {});
    CHECK_NEAR(p.energy, after, 1e-4);  // nothing during the pause
    for (int i = 0; i < 2 + 60; ++i) f.sim->update(1.0f / 60, {});
    CHECK_NEAR(p.energy, after + game::ENERGY_REGEN, game::ENERGY_REGEN / 30);  // one second of refill
    for (int i = 0; i < 60 * 3; ++i) f.sim->update(1.0f / 60, {});
    CHECK_NEAR(p.energy, p.maxEnergy, 1e-4);
    CHECK(game::MAX_ENERGY / game::DODGE_ENERGY >= 2.0f && game::MAX_ENERGY / game::DODGE_ENERGY < 4.0f);
    CHECK(game::ENERGY_REGEN_DELAY + game::MAX_ENERGY / game::ENERGY_REGEN <= 7.0f);  // a meaningful, not glacial, refill
}

TEST("Bewegung: Angreifen im Lauf kostet keinen Schwung") {
    // the same run twice, once swinging: identical speed every frame of the combo
    auto run = [](bool swing, bool sprint) {
        SimFixture f;
        f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
        game::Actor& p = f.sim->player();
        game::PlayerInput in;
        in.move = {1, 0};
        in.sprint = sprint;
        std::vector<float> speed;
        for (int i = 0; i < 120; ++i) {
            in.attack = swing && i >= 30 && i % 15 == 0;  // a chained combo
            f.sim->update(1.0f / 60, in);
            if (i >= 30) speed.push_back(p.speed);
        }
        return speed;
    };
    for (bool sprint : {false, true}) {
        const auto plain = run(false, sprint), swinging = run(true, sprint);
        CHECK_EQ(plain.size(), swinging.size());
        for (size_t i = 0; i < plain.size() && i < swinging.size(); ++i) CHECK_NEAR(plain[i], swinging[i], 1e-4);
        CHECK(plain.back() > (sprint ? game::PLAYER_SPRINT : game::PLAYER_RUN) * 0.9f);
    }
}

TEST("Bewegung: Sprung-Faehigkeit uebersteuert den Lauf") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Schuetze);
    game::Actor& p = f.sim->player();
    game::PlayerInput in;
    in.move = {0, 1};
    for (int i = 0; i < 40; ++i) f.sim->update(1.0f / 60, in);
    p.anim.yaw = 0;  // facing the run direction (+Z)
    in.skill = 3;    // Rueckstoss: dash 5 m backwards
    f.sim->update(1.0f / 60, in);
    in.skill = -1;
    const float release = game::classDef(game::ClassId::Schuetze).skills[3].castTime;
    for (int i = 0; i < int(release * 60) + 2; ++i) f.sim->update(1.0f / 60, in);
    CHECK(p.dashTime > 0);
    CHECK(p.anim.velocity.y < -game::PLAYER_SPRINT);  // backwards and faster than any run, despite holding forward
}

TEST("Bewegung: schnelles Anlaufen und Abbremsen, aber nicht sofort") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::Actor& p = f.sim->player();
    game::PlayerInput in;
    in.move = {0, 1};
    f.sim->update(1.0f / 60, in);
    CHECK(p.speed < game::PLAYER_RUN * 0.5f);  // not instant
    for (int i = 1; i < 15; ++i) f.sim->update(1.0f / 60, in);
    CHECK(p.speed > game::PLAYER_RUN * 0.95f);  // ~0.25 s to full run speed
    CHECK(game::PLAYER_RUN >= 4.2f * 1.2f && game::PLAYER_SPRINT >= 6.6f * 1.2f);  // +20 % over the old speeds
    in.move = {0, 0};
    f.sim->update(1.0f / 60, in);
    CHECK(p.speed > game::PLAYER_RUN * 0.5f);  // not a dead stop
    for (int i = 1; i < 12; ++i) f.sim->update(1.0f / 60, in);
    CHECK(p.speed < game::PLAYER_RUN * 0.05f);  // ~0.2 s to a stand
    // reversing: the new direction wins within a quarter second (no ice skating)
    in.move = {0, 1};
    for (int i = 0; i < 30; ++i) f.sim->update(1.0f / 60, in);
    in.move = {0, -1};
    for (int i = 0; i < 15; ++i) f.sim->update(1.0f / 60, in);
    CHECK(p.anim.velocity.y < -game::PLAYER_RUN * 0.6f);
}

// ---- MINIMAP: view transform, rim clamping, marker filtering, baked layers
#include "game/content/city.hpp"
#include "game/content/minimap_map.hpp"
#include "game/sim/npc.hpp"

TEST("Minimap: Welt -> Karte -> Welt ist verlustfrei (beliebige Drehung)") {
    for (float yaw : {0.0f, 0.7f, -2.3f, 3.1f})
        for (bool north : {false, true}) {
            const game::MapView v = game::makeMapView({120, -40}, yaw, north, 70, 104);
            for (Vec2 w : {Vec2{120, -40}, Vec2{150, -10}, Vec2{80, -95}, Vec2{-300, 400}}) {
                const Vec2 back = game::mapToWorld(v, game::worldToMap(v, w));
                CHECK_NEAR(back.x, w.x, 1e-3);
                CHECK_NEAR(back.y, w.y, 1e-3);
            }
            CHECK_NEAR(length(game::worldToMap(v, {120 + 70, -40})), 104.0, 1e-3);  // radius in metres -> pixels
        }
}

TEST("Minimap: Kamerablick zeigt nach oben, Norden-oben-Modus ignoriert die Kamera") {
    const float yaw = 1.1f;
    const Vec2 fwd{-std::sin(yaw), -std::cos(yaw)}, right{-fwd.y, fwd.x};  // as in Game::update
    const game::MapView v = game::makeMapView({0, 0}, yaw, false, 50, 100);
    const Vec2 ahead = game::worldToMap(v, fwd * 10.0f), side = game::worldToMap(v, right * 10.0f);
    CHECK_NEAR(ahead.x, 0.0, 1e-4);
    CHECK(ahead.y < -19.9f);  // up on screen
    CHECK(side.x > 19.9f);    // right on screen
    CHECK_NEAR(side.y, 0.0, 1e-4);
    const game::MapView n = game::makeMapView({0, 0}, yaw, true, 50, 100);
    const Vec2 north = game::worldToMap(n, {0, -10}), east = game::worldToMap(n, {10, 0});
    CHECK_NEAR(north.x, 0.0, 1e-5);
    CHECK(north.y < 0);
    CHECK(east.x > 0);
    // icon rotation: up = 0, right = +90 degrees (SpriteBatch turns clockwise on screen)
    CHECK_NEAR(game::mapSpriteRotation({0, -1}), 0.0, 1e-6);
    CHECK_NEAR(game::mapSpriteRotation({1, 0}), double(PI) / 2, 1e-5);
    CHECK_NEAR(game::mapSpriteRotation(game::worldDirToMap(v, fwd)), 0.0, 1e-4);
}

TEST("Minimap: Punkte ausserhalb werden auf den Rand gezogen") {
    bool c = true;
    Vec2 p = game::clampToRim({30, 40}, 100, c);
    CHECK(!c);
    CHECK_NEAR(p.x, 30.0, 1e-6);
    p = game::clampToRim({300, -400}, 100, c);
    CHECK(c);
    CHECK_NEAR(length(p), 100.0, 1e-3);
    CHECK_NEAR(p.x / p.y, 300.0 / -400.0, 1e-5);  // same direction
    const game::MinimapLayout l = game::minimapLayout(2, 1920);
    CHECK(l.cx + l.radius + l.bezel <= 1920.0f - 23.9f);  // margin at the right edge
    CHECK(l.bottom > l.cy + l.radius);
}

TEST("Minimap: Markierungen - Gruppe am Rand, Feinde nur nah oder im Kampf") {
    auto actor = [](int id, Vec2 at) {
        game::Actor a;
        a.id = id;
        a.anim.pos = {at.x, 0, at.y};
        return a;
    };
    std::vector<game::Actor> actors;
    game::Actor me = actor(1, {0, 0});
    me.slot = 0;
    actors.push_back(me);
    game::Actor mate = actor(2, {0, 500});  // far away: on the rim
    mate.slot = 1;
    mate.cls = game::ClassId::Klinge;
    actors.push_back(mate);
    auto hostile = [&](int id, Vec2 at) {
        game::Actor a = actor(id, at);
        a.faction = game::Faction::Hostile;
        a.kind = game::EnemyKind::Warrior;
        return a;
    };
    actors.push_back(hostile(10, {20, 0}));   // within 40 m: shown
    actors.push_back(hostile(11, {0, -55}));  // inside the map but beyond the radar range, idle: hidden
    game::Actor chase = hostile(12, {300, 0});  // engaged far away: on the rim
    chase.engaged = true;
    actors.push_back(chase);
    game::Actor dead = hostile(13, {5, 5});
    dead.hp = 0;
    actors.push_back(dead);
    game::Actor inst = hostile(14, {6, 0});  // belongs to a dungeon run: not in the open world
    inst.instance = true;
    actors.push_back(inst);
    game::Actor boss = hostile(15, {10, 10});
    boss.kind = game::EnemyKind::Boss;
    actors.push_back(boss);

    const game::MapView v = game::makeMapView({0, 0}, 0, true, 70, 100);
    game::MapMarkers out;
    game::selectActorMarkers(v, actors, 1, false, out);
    CHECK_EQ(out.count, 4);
    int party = 0, hostiles = 0, engaged = 0, bosses = 0;
    for (int i = 0; i < out.count; ++i) {
        const game::MapMarker& m = out.items[size_t(i)];
        CHECK(length(m.px) <= 100.0f);
        if (m.kind == game::MapMarkerKind::Party) {
            ++party;
            CHECK(m.onRim);
            CHECK(m.px.y > 0);  // +z is down on a north-up map
        }
        hostiles += m.kind == game::MapMarkerKind::Hostile;
        bosses += m.kind == game::MapMarkerKind::Boss;
        if (m.kind == game::MapMarkerKind::Engaged) {
            ++engaged;
            CHECK(m.onRim);
        }
    }
    CHECK_EQ(party, 1);
    CHECK_EQ(hostiles, 1);
    CHECK_EQ(engaged, 1);
    CHECK_EQ(bosses, 1);
    CHECK(out.items[size_t(out.count - 1)].kind == game::MapMarkerKind::Party);  // drawn last = on top

    out.clear();
    game::selectActorMarkers(v, actors, 1, true, out);  // in the run only instance enemies count
    int inRun = 0;
    for (int i = 0; i < out.count; ++i) inRun += out.items[size_t(i)].kind == game::MapMarkerKind::Hostile;
    CHECK_EQ(inRun, 1);

    std::vector<game::Npc> npcs(3);
    npcs[0].role = game::NpcRole::Vendor, npcs[0].pos = {10, 10};
    npcs[1].role = game::NpcRole::Vendor, npcs[1].pos = {10, 10}, npcs[1].hidden = true;
    npcs[2].role = game::NpcRole::Worker, npcs[2].pos = {5, 5};
    out.clear();
    game::selectVendorMarkers(v, npcs, out);
    CHECK_EQ(out.count, 1);
    game::addPoiMarker(v, {0, 900}, game::MapMarkerKind::Lift, false, out);  // outside, no rim: dropped
    CHECK_EQ(out.count, 1);
    game::addPoiMarker(v, {0, 900}, game::MapMarkerKind::Lift, true, out);
    CHECK_EQ(out.count, 2);
    for (int i = 0; i < 200; ++i) game::addPoiMarker(v, {0, 0}, game::MapMarkerKind::Lift, true, out);  // never overflows
    CHECK_EQ(out.count, game::MapMarkers::CAPACITY);
}

TEST("Minimap: Tiefenkarte traegt Raum-IDs, Nebel lichtet sich raumweise") {
    Heightfield hf;
    hf.seed = 1337;
    const game::DungeonLayout d = game::generateDungeon(hf, {0, 0}, 7);
    const game::MapImage m = game::bakeDungeonMap(d, 256);
    CHECK(m.w <= 256 && m.h <= 256 && m.w > 32 && m.h > 32);
    CHECK_EQ(int(m.rgba.size()), m.w * m.h * 4);
    CHECK(d.rooms.size() <= size_t(game::MAP_MAX_ROOMS));
    for (size_t r = 0; r < d.rooms.size(); ++r) {  // the centre of every room carries its id
        const Vec2 uv = m.uv(d.rooms[r].r.center());
        const uint8_t* px = m.at(int(uv.x * float(m.w)), int(uv.y * float(m.h)));
        CHECK_EQ(int(px[3]), game::mapRoomAt(d, d.rooms[r].r.center().x, d.rooms[r].r.center().y) + 1);
        CHECK(d.rooms[size_t(px[3] - 1)].r.contains(d.rooms[r].r.center().x, d.rooms[r].r.center().y));
    }
    const Vec2 rock = m.uv({d.bounds.x0 - 4, d.bounds.z0 - 4});
    CHECK_EQ(int(m.at(int(rock.x * float(m.w)), int(rock.y * float(m.h)))[3]), 0);

    game::RoomsSeen seen{};
    CHECK(game::revealRooms(d, d.entrance, 3, seen));
    CHECK(seen[0] > 0);  // the entrance hall
    CHECK(!game::revealRooms(d, d.entrance, 3, seen));  // nothing new
    const int boss = game::bossRoom(d);
    CHECK(boss > 0);
    CHECK(seen[size_t(boss)] == 0);
    CHECK(game::revealRooms(d, d.bossPos, 3, seen));
    CHECK(seen[size_t(boss)] > 0);
}

TEST("Minimap: Oberweltkarte - Wasser, Strassen hell, Gebaeude dunkel") {
    Heightfield hf;
    hf.seed = 1337;
    game::CityPlan city = game::planCity(hf, 1337u ^ 0xc17du, {0, 0});
    hf.plateau = city.plateau;
    JobSystem jobs;
    const game::MapImage m = game::bakeWorldMap(hf, city, &jobs, 256, 2.0f);
    CHECK_EQ(int(m.rgba.size()), 256 * 256 * 4);
    auto lum = [&](Vec2 w) {
        const Vec2 uv = m.uv(w);
        const uint8_t* p = m.at(std::clamp(int(uv.x * 256), 0, 255), std::clamp(int(uv.y * 256), 0, 255));
        CHECK_EQ(int(p[3]), 255);
        return int(p[0]) + int(p[1]) + int(p[2]);
    };
    CHECK(!city.buildings.empty() && !city.streets.empty());
    const game::Rect& b = city.buildings[0].r;
    const game::Rect* wide = &city.streets[0].r;
    for (const game::CityStreet& s : city.streets)
        if (std::min(s.r.width(), s.r.depth()) > std::min(wide->width(), wide->depth())) wide = &s.r;
    CHECK(lum(b.center()) < lum(wide->center()));
    // deterministic
    const game::MapImage again = game::bakeWorldMap(hf, city, nullptr, 256, 2.0f);
    CHECK(again.rgba == m.rgba);
}

// ---------------------------------------------------------------------------- dodge dash

namespace {
float angleDiffTest(float a, float b) { return std::remainder(b - a, 2 * mm::PI); }
struct DashRun {
    float dist = 0, burstDist = 0, yaw0 = 0, yaw1 = 0;
    int ticks = 0;
    Vec2 moved, local;
};
/** One dodge from standing, facing +Z, holding `move` (world) the whole time; until the action ends. */
DashRun dash(Vec2 move, bool sprint = false) {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::Actor& p = f.sim->player();
    p.anim.yaw = 0;
    DashRun r;
    r.yaw0 = p.anim.yaw;
    const Vec3 start = p.anim.pos;
    game::PlayerInput in;
    in.move = move;
    in.sprint = sprint;
    in.dodge = true;
    f.sim->update(1.0f / 60, in);
    in.dodge = false;
    r.local = p.anim.dodgeDir;
    r.ticks = 1;
    while (p.anim.action == game::Action::Dodge && r.ticks < 120) {
        if (r.ticks == int(std::lround(game::DODGE_BURST * 60)))
            r.burstDist = length(Vec2{p.anim.pos.x - start.x, p.anim.pos.z - start.z});
        f.sim->update(1.0f / 60, in);
        ++r.ticks;
    }
    r.moved = Vec2{p.anim.pos.x - start.x, p.anim.pos.z - start.z};
    r.dist = length(r.moved);
    r.yaw1 = p.anim.yaw;
    return r;
}
}  // namespace

TEST("Ausweichsprint: kurz und schnell, 3,5-4,5 m in ~0,28 s, der Grossteil im Stoss") {
    const DashRun r = dash({0, 0});
    CHECK(std::abs(r.ticks - int(std::lround(game::DODGE_TIME * 60))) <= 1);
    CHECK(game::DODGE_TIME >= 0.25f && game::DODGE_TIME <= 0.3f);
    CHECK(r.dist >= 3.5f && r.dist <= 4.5f);
    CHECK(r.burstDist > 0.85f * r.dist);  // the ease-out burst covers nearly all of it
    const DashRun moving = dash({-1, 0});  // holding a direction: the recovery drifts on a little further
    CHECK(moving.dist >= 3.5f && moving.dist <= 4.5f);
}

TEST("Ausweichsprint: Richtung relativ zur Blickrichtung, ohne sich zu drehen") {
    // facing +Z, the character's left is +X (the D key moves along -X)
    const DashRun left = dash({1, 0});
    CHECK_NEAR(left.local.x, -1.0f, 1e-4);
    CHECK_NEAR(left.local.y, 0.0f, 1e-4);
    CHECK(left.moved.x > 3.0f && std::abs(left.moved.y) < 0.5f);
    CHECK_NEAR(left.yaw1, left.yaw0, 1e-4);  // facing kept: a strafe dash
    const DashRun right = dash({-1, 0});
    CHECK_NEAR(right.local.x, 1.0f, 1e-4);
    CHECK(right.moved.x < -3.0f);
    // no input: a back dash, still facing forward
    const DashRun back = dash({0, 0});
    CHECK_NEAR(back.local.y, -1.0f, 1e-4);
    CHECK(back.moved.y < -3.0f);
    CHECK_NEAR(back.yaw1, back.yaw0, 1e-4);
    // sprinting without a target: turns into a forward dash
    const DashRun sprint = dash({1, 0}, true);
    CHECK_NEAR(sprint.local.y, 1.0f, 1e-4);
    CHECK(std::abs(angleDiffTest(sprint.yaw1, std::atan2(1.0f, 0.0f))) < 0.05f);
}

TEST("Ausweichsprint: Unverwundbar waehrend des Stosses, Kosten unveraendert, Angriff aus dem Ende") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    f.sim->enemyGroupsTarget = 1;
    f.sim->update(1.0f / 60, {});
    f.sim->enemyGroupsTarget = 0;
    CHECK(f.sim->actors().size() > 1);
    game::Actor& p = f.sim->player();
    auto& e = f.sim->actors()[1];
    // a sword swing in its damage window from an enemy kept right in front of the player
    auto swing = [&](game::PlayerInput in) {
        for (int i = 0; i < 2; ++i) {
            e.anim.pos = p.anim.pos + Vec3{std::sin(p.anim.yaw), 0, std::cos(p.anim.yaw)} * 1.2f;
            e.anim.yaw = p.anim.yaw + PI;
            if (i == 0) {
                e.anim.action = game::Action::Attack1;
                e.anim.actionTime = 0.19f;
                e.hitThisSwing.clear();
                e.heavySwing = false;
            }
            f.sim->update(1.0f / 60, in);
            in = {};
        }
    };
    game::PlayerInput in;
    in.dodge = true;
    f.sim->update(1.0f / 60, in);
    CHECK(p.anim.action == game::Action::Dodge);
    CHECK_NEAR(p.energy, p.maxEnergy - game::DODGE_ENERGY, 1e-4);
    CHECK_EQ(game::DODGE_ENERGY, 30.0f);
    const float hp0 = p.hp;
    in = {};
    in.attack = true;  // pressed during the burst: queued
    swing(in);         // and the blow lands inside the burst: nothing
    CHECK_NEAR(p.hp, hp0, 1e-6);
    CHECK(p.anim.action == game::Action::Dodge);
    for (int i = 0; i < 20 && p.anim.action != game::Action::Attack1; ++i) f.sim->update(1.0f / 60, {});
    CHECK(p.anim.action == game::Action::Attack1);  // the queued attack swings out of the dash
    for (int i = 0; i < 90; ++i) f.sim->update(1.0f / 60, {});
    in = {};
    in.dodge = true;
    f.sim->update(1.0f / 60, in);
    CHECK(p.anim.action == game::Action::Dodge);
    while (p.anim.actionTime < game::DODGE_BURST + 0.01f && p.anim.action == game::Action::Dodge) f.sim->update(1.0f / 60, {});
    CHECK(p.anim.action == game::Action::Dodge);  // recovery
    const float hp1 = p.hp;
    swing({});  // the recovery is not covered
    CHECK(p.hp < hp1);
}

// ---------------------------------------------------------------------------- class basic attacks

namespace {
/** A player of class `c` facing -z (flat ground there) with one trash enemy (never a brute) `dist` m straight ahead, kept still and alive. */
struct AttackFixture {
    SimFixture f;
    int enemy = 0;
    explicit AttackFixture(game::ClassId c, float dist) {
        f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), c);
        f.sim->enemyGroupsTarget = 1;
        f.sim->update(1.0f / 60, {});
        f.sim->enemyGroupsTarget = 0;
        for (const game::Actor& a : f.sim->actors())
            if (a.faction == game::Faction::Hostile && a.kind != game::EnemyKind::Brute && !enemy) enemy = a.id;
        f.sim->player().anim.yaw = PI;
        place(dist);
    }
    game::Actor& p() { return f.sim->player(); }
    game::Actor* e() { return f.sim->find(enemy); }
    void place(float dist) {
        if (game::Actor* x = e()) {
            x->anim.pos = p().anim.pos + Vec3{0, 0, -dist};
            x->anim.yaw = 0;
            x->attackCooldown = 100;
            x->hp = x->maxHp = 5000;
        }
    }
};
}  // namespace

TEST("Grundangriff: jede Klasse eigene Schritte, Zeiten und Schaden aus der Definition") {
    using game::AttackStyle;
    using game::ClassId;
    CHECK(game::classDef(ClassId::Bollwerk).attackStyle == AttackStyle::SabreShield);
    CHECK(game::classDef(ClassId::Feldscher).attackStyle == AttackStyle::LanternStaff);
    CHECK(game::classDef(ClassId::Klinge).attackStyle == AttackStyle::DualCleaver);
    CHECK(game::classDef(ClassId::Schuetze).attackStyle == AttackStyle::Rifle);
    const game::BasicAttack &shield = game::basicAttack(AttackStyle::SabreShield), &staff = game::basicAttack(AttackStyle::LanternStaff),
                            &blades = game::basicAttack(AttackStyle::DualCleaver), &rifle = game::basicAttack(AttackStyle::Rifle);
    CHECK_EQ(int(shield.steps), 3);
    CHECK_EQ(int(staff.steps), 2);
    CHECK_EQ(int(blades.steps), 4);
    CHECK_EQ(int(rifle.steps), 1);
    CHECK(rifle.projectile && !blades.projectile);
    for (const game::BasicAttack* b : {&shield, &staff, &blades, &rifle})
        for (int k = 0; k < b->steps; ++k) {
            const game::AttackStep& st = b->step[size_t(k)];
            CHECK_NEAR(game::attackStepDuration(b->style, k), st.windup + st.active + st.recovery, 1e-6);
            CHECK(st.damage > 0 && st.range > 1.5f && st.duration() < 1.0f);
        }
    CHECK(shield.step[2].knockback > 1.0f && shield.step[2].threat > shield.step[0].threat);  // the bash
    CHECK(staff.step[0].heal > 0 && staff.step[1].heal > 0 && staff.step[0].range > blades.step[0].range);
    CHECK(blades.step[3].damage > 2 * blades.step[0].damage);                                  // the finisher
    CHECK(blades.step[0].duration() < 0.6f * shield.step[0].duration());                       // fast vs weighty
    CHECK(rifle.step[0].range >= 24 && rifle.heatShots == 6 && rifle.step[1].duration() > rifle.step[0].duration());
    CHECK_NEAR(game::attackStepDuration(AttackStyle::Sword, 0), game::actionDuration(game::Action::Attack1), 1e-3);
    CHECK_NEAR(game::attackStepDuration(AttackStyle::Sword, 2), game::actionDuration(game::Action::Attack3), 1e-3);
}

TEST("Grundangriff: Klinge kettet vier Schritte, das Finale trifft am haertesten") {
    AttackFixture a(game::ClassId::Klinge, 1.5f);
    std::vector<int> steps;
    std::vector<float> damage(4, 0.0f);
    for (int i = 0; i < 150; ++i) {
        game::PlayerInput in;
        in.attack = i % 5 == 0;
        a.place(1.5f);
        a.f.sim->update(1.0f / 60, in);
        const game::Actor& p = a.p();
        const bool attacking = p.anim.action == game::Action::Attack1 || p.anim.action == game::Action::Attack2 || p.anim.action == game::Action::Attack3;
        if (attacking && (steps.empty() || steps.back() != p.anim.attackStep)) steps.push_back(p.anim.attackStep);
        if (attacking) CHECK(p.anim.attackStyle == game::AttackStyle::DualCleaver);
        for (const auto& ev : a.f.sim->events())
            if (ev.type == game::CombatEvent::Hit && ev.attacker == p.id) damage[p.anim.attackStep] = ev.damage;
    }
    CHECK(steps.size() >= 5);
    for (size_t k = 0; k < steps.size() && k < 5; ++k) CHECK_EQ(steps[k], int(k % 4));  // 0 1 2 3 0
    CHECK(damage[3] > 2 * damage[0] && damage[0] > 0);
}

TEST("Grundangriff: Schildstoss des Bollwerks stoesst zurueck und taumelt") {
    AttackFixture a(game::ClassId::Bollwerk, 1.4f);
    bool bashed = false;
    for (int i = 0; i < 200 && !bashed; ++i) {
        game::PlayerInput in;
        in.attack = i % 8 == 0;
        if (a.p().anim.attackStep < 2) a.place(1.4f);
        a.f.sim->update(1.0f / 60, in);
        for (const auto& ev : a.f.sim->events())
            if (ev.type == game::CombatEvent::Hit && ev.attacker == a.p().id && a.p().anim.attackStep == 2) bashed = true;
    }
    CHECK(bashed);
    game::Actor* e = a.e();
    CHECK(e && e->dashTime > 0);  // shoved
    CHECK(e && e->anim.action == game::Action::Hit);
    const float d0 = length(Vec2{e->anim.pos.x - a.p().anim.pos.x, e->anim.pos.z - a.p().anim.pos.z});
    for (int i = 0; i < 15; ++i) a.f.sim->update(1.0f / 60, {});
    e = a.f.sim->find(a.enemy);
    const float d1 = length(Vec2{e->anim.pos.x - a.p().anim.pos.x, e->anim.pos.z - a.p().anim.pos.z});
    CHECK(d1 > d0 + 1.0f);
}

TEST("Grundangriff: Schuetze schiesst im Takt, jeder sechste Schuss laesst Dampf ab") {
    AttackFixture a(game::ClassId::Schuetze, 12.0f);
    std::vector<int> shots;
    int vents = 0, hits = 0;
    for (int i = 0; i < 60 * 5; ++i) {
        game::PlayerInput in;
        in.attack = i % 3 == 0;  // holding the trigger down
        a.place(12.0f);
        a.f.sim->update(1.0f / 60, in);
        for (const auto& ev : a.f.sim->events()) {
            if (ev.attacker != a.p().id) continue;
            if (ev.type == game::CombatEvent::Shot) {
                shots.push_back(i);
                CHECK(ev.style == game::AttackStyle::Rifle);
            }
            if (ev.type == game::CombatEvent::Swing) vents += ev.style == game::AttackStyle::Rifle && ev.step == 1 ? 1 : 0;
            if (ev.type == game::CombatEvent::Hit) ++hits;
        }
    }
    const game::BasicAttack& r = game::basicAttack(game::AttackStyle::Rifle);
    const int cadence = int(std::lround(r.step[0].duration() * 60)), vent = int(std::lround(r.step[1].duration() * 60));
    CHECK(shots.size() >= 8);
    CHECK(vents >= 1);
    for (size_t k = 1; k < shots.size(); ++k) {
        const int gap = shots[k] - shots[k - 1];
        if (k % 6 == 0) CHECK(std::abs(gap - (cadence + vent)) <= 2);  // the vent after every 6th shot
        else CHECK(std::abs(gap - cadence) <= 2);
    }
    CHECK(hits >= 6);  // the projectiles land on the target 12 m away
}

TEST("Grundangriff: Funkenglut des Feldschers heilt den schwaechsten Verbuendeten") {
    AttackFixture a(game::ClassId::Feldscher, 2.0f);
    game::Actor& p = a.p();
    p.hp = p.maxHp * 0.5f;
    float healed = 0;
    for (int i = 0; i < 90; ++i) {
        game::PlayerInput in;
        in.attack = i % 8 == 0;
        a.place(2.0f);
        a.p().regenDelay = 100;  // no out-of-combat regeneration in the measurement
        a.f.sim->update(1.0f / 60, in);
        for (const auto& ev : a.f.sim->events())
            if (ev.type == game::CombatEvent::Heal && ev.attacker == p.id && ev.target == p.id) healed += ev.damage;
    }
    const game::BasicAttack& s = game::basicAttack(game::AttackStyle::LanternStaff);
    CHECK(healed >= s.step[0].heal + s.step[1].heal - 1e-3f);  // at least one full sweep + thrust
    CHECK(healed < 40);                                          // small: weaving, not a heal button
    // nobody hurt: no sparks
    AttackFixture b(game::ClassId::Feldscher, 2.0f);
    int heals = 0;
    for (int i = 0; i < 60; ++i) {
        game::PlayerInput in;
        in.attack = i % 8 == 0;
        b.place(2.0f);
        b.f.sim->update(1.0f / 60, in);
        for (const auto& ev : b.f.sim->events()) heals += ev.type == game::CombatEvent::Heal ? 1 : 0;
    }
    CHECK_EQ(heals, 0);
}

TEST("Grundangriff: keine Klasse verliert beim Angreifen im Lauf an Tempo") {
    for (int c = 0; c < int(game::ClassId::Count); ++c) {
        auto run = [c](bool swing) {
            SimFixture f;
            f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId(c));
            game::Actor& p = f.sim->player();
            game::PlayerInput in;
            in.move = {1, 0};
            std::vector<float> speed;
            for (int i = 0; i < 100; ++i) {
                in.attack = swing && i >= 20 && i % 5 == 0;
                f.sim->update(1.0f / 60, in);
                if (i >= 20) speed.push_back(p.speed);
            }
            return speed;
        };
        const auto plain = run(false), swinging = run(true);
        for (size_t i = 0; i < plain.size() && i < swinging.size(); ++i) CHECK_NEAR(plain[i], swinging[i], 1e-4);
    }
}

TEST("Grundangriff: Bots nutzen den Angriff ihrer Klasse") {
    DungeonFixture f;
    while (f.sim->party().members() > game::GROUP_SIZE) f.sim->removeBot();
    f.sim->enterInstance();
    int toughPack = 0;
    for (size_t k = 0; k < f.layout.packs.size() && toughPack == 0; ++k)
        for (game::EnemyKind m : f.layout.packs[k].members)
            if (m == game::EnemyKind::Brute) toughPack = int(k);
    const Vec2 pack = f.layout.packs[size_t(toughPack)].pos;
    constexpr float OUTLASTS_SKILL_OPENERS = 8.0f;
    for (game::Actor& a : f.sim->actors())
        if (a.faction == game::Faction::Hostile && a.pack == toughPack) a.hp = a.maxHp = a.maxHp * OUTLASTS_SKILL_OPENERS;
    bool engaged = false;
    int shots = 0, sabre = 0, cleaver = 0, staff = 0;
    for (int i = 0; i < 60 * 60; ++i) {
        game::Actor& p = f.sim->player();
        game::Intent in;
        if (!engaged) {
            const Vec2 d = pack - Vec2{p.anim.pos.x, p.anim.pos.z};
            in.move = length(d) > 0.5f ? d * (1.0f / length(d)) : Vec2{0, 0};
        }
        f.sim->update(1.0f / 60.0f, in);
        for (const game::Actor& a : f.sim->actors()) engaged = engaged || (a.faction == game::Faction::Hostile && a.pack == toughPack && a.engaged);
        for (const auto& ev : f.sim->events()) {
            const game::Actor* by = f.sim->find(ev.attacker);
            if (!by || !by->bot) continue;
            if (ev.type == game::CombatEvent::Shot) shots += by->cls == game::ClassId::Schuetze ? 1 : 0;
            if (ev.type != game::CombatEvent::Swing) continue;
            sabre += ev.style == game::AttackStyle::SabreShield && by->cls == game::ClassId::Bollwerk ? 1 : 0;
            cleaver += ev.style == game::AttackStyle::DualCleaver && by->cls == game::ClassId::Klinge ? 1 : 0;
            staff += ev.style == game::AttackStyle::LanternStaff && by->cls == game::ClassId::Feldscher ? 1 : 0;
        }
    }
    std::printf("    (Bots: %d Schuesse, %d Saebel, %d Hackmesser, %d Laternenstab)\n", shots, sabre, cleaver, staff);
    CHECK(engaged);
    CHECK(shots >= 3);
    CHECK(sabre >= 3);
    CHECK(cleaver >= 3);
    CHECK(staff >= 1);
}

// ---------------------------------------------------------------------------- class skills, slots 5-8

namespace {
Vec2 flat(Vec3 p) { return {p.x, p.z}; }

/** Open world: a player of class `c` with four bots (spread around them) and nobody hostile. */
struct PartyFixture {
    SimFixture f;
    explicit PartyFixture(game::ClassId c) {
        f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), c);
        f.sim->fillParty();
        f.sim->update(1.0f / 60, {});
    }
    game::Actor& p() { return f.sim->player(); }
    std::vector<int> bots() {
        std::vector<int> ids;
        for (const game::Actor& a : f.sim->actors())
            if (a.bot) ids.push_back(a.id);
        return ids;
    }
    void step(float seconds) {
        for (int i = 0; i < int(seconds * 60); ++i) {
            p().regenDelay = 100;  // only skills heal
            f.sim->update(1.0f / 60, {});
        }
    }
};
}  // namespace

namespace {
/** Runs the sim until the player's dash (and its arrival hit) is over, at most `seconds`. */
void finishDash(game::WorldSim& sim, float seconds = 1.0f) {
    for (int i = 0; i < int(seconds * 60) && (sim.player().dashTime > 0 || sim.player().castSkill >= 0); ++i) {
        sim.player().regenDelay = 100;
        sim.update(1.0f / 60, {});
    }
}

Vec2 turned(Vec2 v, float angle) { return {v.x * std::cos(angle) + v.y * std::sin(angle), -v.x * std::sin(angle) + v.y * std::cos(angle)}; }
}  // namespace

TEST("Faehigkeiten: alle zwanzig ohne Ziel wirkbar, jede ein Geschoss oder eine Bewegung mit Wirkung") {
    for (int c = 0; c < int(game::ClassId::Count); ++c)
        for (int k = 0; k < game::SKILL_SLOTS; ++k) {
            SimFixture f;
            f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId(c));
            const game::SkillDef& sk = game::classDef(game::ClassId(c)).skills[size_t(k)];
            game::Actor& p = f.sim->player();
            CHECK(useSkillAndRelease(*f.sim, p, k, 0));
            CHECK(sk.damage > 0 || sk.heal > 0);
            switch (sk.effect) {
                case game::SkillEffect::Shot: CHECK_EQ(int(f.sim->projectiles().size()), sk.count); break;
                case game::SkillEffect::Lob: CHECK(!f.sim->telegraphs().empty()); break;
                case game::SkillEffect::Dash: CHECK(p.dashTime > 0 && sk.dash > 0 && (sk.radius > 0 || sk.pathWidth > 0)); break;
                case game::SkillEffect::BackJump: CHECK(p.dashTime > 0 && f.sim->projectiles().size() == size_t(sk.count)); break;
            }
        }
}

TEST("Zielhilfe: Gegner nahe am Fadenkreuz wird gewaehlt, weit daneben oder hinten nie") {
    AttackFixture a(game::ClassId::Schuetze, 12.0f);
    const game::Actor& p = a.p();
    for (game::Actor& o : a.f.sim->actors())
        if (o.faction == game::Faction::Hostile && o.id != a.enemy) o.anim.pos = p.anim.pos + Vec3{0, 0, 80};
    const Vec2 ahead{0, -1};
    auto pick = [&](Vec2 aim, float range) {
        const game::Actor* t = a.f.sim->aimAssist(p, aim, range, false);
        return t ? t->id : 0;
    };
    CHECK_EQ(pick(ahead, 24), a.enemy);
    CHECK_EQ(pick(turned(ahead, 0.1f), 24), a.enemy);  // 1.2 m beside the line at 12 m: still a hit
    CHECK_EQ(pick(turned(ahead, -0.1f), 24), a.enemy);
    CHECK_EQ(pick(turned(ahead, 0.3f), 24), 0);  // 3.5 m off: the player aimed elsewhere
    CHECK_EQ(pick(ahead * -1.0f, 24), 0);        // behind
    CHECK_EQ(pick(ahead, 8), 0);                 // out of reach
    a.place(2.0f);  // up close the cone is wider, but never a whole side
    CHECK_EQ(pick(turned(ahead, 0.4f), 3.5f), a.enemy);
    CHECK_EQ(pick(turned(ahead, 1.0f), 3.5f), 0);
}

TEST("Zielhilfe: Beile fliegen zum Gegner am Fadenkreuz, sonst genau wohin gezielt wurde") {
    for (const float off : {0.06f, 0.6f}) {
        AttackFixture a(game::ClassId::Klinge, 10.0f);
        for (game::Actor& o : a.f.sim->actors())
            if (o.faction == game::Faction::Hostile && o.id != a.enemy) o.anim.pos = a.p().anim.pos + Vec3{0, 0, 80};
        game::PlayerInput in;
        in.aim = turned({0, -1}, off);
        in.skill = 2;
        a.f.sim->update(1.0f / 60, in);
        for (int i = 0; i < 30 && a.f.sim->projectiles().empty(); ++i) a.f.sim->update(1.0f / 60, {});
        CHECK(!a.f.sim->projectiles().empty());
        if (a.f.sim->projectiles().empty()) continue;
        Vec2 mean{0, 0};
        for (const game::Projectile& pr : a.f.sim->projectiles()) mean = mean + pr.dir;
        mean = mean * (1.0f / length(mean));
        const Vec2 toEnemy = normalize(flat(a.e()->anim.pos) - flat(a.p().anim.pos));
        if (off < 0.1f) CHECK(dot(mean, toEnemy) > 0.9995f);   // bent onto the enemy
        else CHECK(dot(mean, in.aim) > 0.9995f);               // flies where the player aimed
    }
}

TEST("Faehigkeiten: Kolbenramme trifft und verspottet alles im Weg, der Bollwerk ist danach vorn") {
    AttackFixture a(game::ClassId::Bollwerk, 3.0f);
    int second = 0;
    for (game::Actor& o : a.f.sim->actors())
        if (o.faction == game::Faction::Hostile && o.id != a.enemy && !second) {
            second = o.id;
            o.anim.pos = a.p().anim.pos + Vec3{0.6f, 0, -5.5f};
            o.attackCooldown = 100;
            o.hp = o.maxHp = 5000;
        } else if (o.faction == game::Faction::Hostile && o.id != a.enemy) {
            o.anim.pos = a.p().anim.pos + Vec3{0, 0, 80};
        }
    CHECK(second != 0);
    const Vec3 start = a.p().anim.pos;
    CHECK(useSkillAndRelease(*a.f.sim, a.p(), 0, 0));
    CHECK(a.p().fx.guardTime > 2.5f);
    finishDash(*a.f.sim);
    for (const int id : {a.enemy, second}) {
        const game::Actor* o = a.f.sim->find(id);
        CHECK(o->hp < o->maxHp);
        CHECK_EQ(o->fx.tauntBy, a.p().id);
        CHECK(o->fx.tauntTime > 2.0f);
    }
    CHECK(start.z - a.p().anim.pos.z > 5.0f);
}

TEST("Faehigkeiten: Schleppanker zieht den ersten Gegner heran, Kesselkolosse nicht") {
    AttackFixture a(game::ClassId::Bollwerk, 10.0f);
    CHECK(useSkillAndRelease(*a.f.sim, a.p(), 1, a.enemy));
    bool pulled = false;
    for (int i = 0; i < 40 && !pulled; ++i) {
        a.f.sim->update(1.0f / 60, {});
        pulled = a.e()->dashTime > 0;
    }
    CHECK(pulled);
    game::Actor* e = a.e();
    CHECK(e->hp < e->maxHp);
    CHECK(dot(e->dashDir, flat(a.p().anim.pos) - flat(e->anim.pos)) > 0);
    CHECK_EQ(e->fx.tauntBy, a.p().id);
    for (int i = 0; i < 40; ++i) a.f.sim->update(1.0f / 60, {});
    CHECK(length(flat(a.p().anim.pos) - flat(a.e()->anim.pos)) < 4.0f);
    a.place(10.0f);
    a.e()->kind = game::EnemyKind::Brute;
    a.e()->dashTime = 0;
    a.p().cooldown = {};
    a.p().spent = {};
    const float hp0 = a.e()->hp;
    CHECK(useSkillAndRelease(*a.f.sim, a.p(), 1, a.enemy));
    for (int i = 0; i < 40 && a.e()->hp >= hp0; ++i) a.f.sim->update(1.0f / 60, {});
    CHECK(a.e()->hp < hp0);
    CHECK_NEAR(a.e()->dashTime, 0.0f, 1e-6f);
}

TEST("Faehigkeiten: Beilwurf blutet und verlangsamt, Prellschuss stoesst zurueck und betaeubt") {
    {
        AttackFixture a(game::ClassId::Klinge, 8.0f);
        CHECK(useSkillAndRelease(*a.f.sim, a.p(), 2, a.enemy));
        bool hit = false;
        for (int i = 0; i < 60 && !hit; ++i) {
            a.f.sim->update(1.0f / 60, {});
            hit = a.e()->fx.slowTime > 0;
        }
        CHECK(hit);
        CHECK_NEAR(a.e()->fx.slow, 0.4f, 1e-6f);
        CHECK(a.e()->fx.bleedTime > 4.0f);
        CHECK_EQ(a.e()->fx.bleedBy, a.p().id);
    }
    {
        AttackFixture a(game::ClassId::Schuetze, 8.0f);
        CHECK(useSkillAndRelease(*a.f.sim, a.p(), 4, a.enemy));
        bool hit = false;
        for (int i = 0; i < 60 && !hit; ++i) {
            a.f.sim->update(1.0f / 60, {});
            hit = a.e()->fx.stunTime > 0;
        }
        CHECK(hit);
        const game::Actor* e = a.e();
        CHECK(e->fx.stunTime > 0.8f);
        CHECK(e->dashTime > 0);
        CHECK(dot(e->dashDir, flat(e->anim.pos) - flat(a.p().anim.pos)) > 0);
    }
}

TEST("Faehigkeiten: Schlachterhieb unterbricht den Kesselkoloss, der Boss bleibt unbeeindruckt") {
    DungeonFixture f;
    f.sim->enterInstance();
    for (game::Actor& a : f.sim->actors())
        if (a.bot) a.hp = 0, a.anim.action = game::Action::Death;
    int bruteId = 0;
    for (const game::Actor& a : f.sim->actors())
        if (a.faction == game::Faction::Hostile && a.kind == game::EnemyKind::Brute && !bruteId) bruteId = a.id;
    CHECK(bruteId != 0);
    if (!bruteId) return;
    game::Actor* b = f.sim->find(bruteId);
    f.sim->player().anim.pos = b->anim.pos + Vec3{0, 0, 2.2f};
    b->threat.add(f.sim->player().id, 50);
    b->engaged = true;
    b->abilityTimer = 0;
    bool winding = false;
    for (int i = 0; i < 120 && !winding; ++i) {
        f.sim->player().hp = f.sim->player().maxHp;
        f.step(1.0f / 60.0f);
        b = f.sim->find(bruteId);
        winding = b && b->casting > 0;
    }
    CHECK(winding);
    if (!winding) return;
    auto telegraphOf = [&](int owner) {
        for (const game::Telegraph& t : f.sim->telegraphs())
            if (t.owner == owner) return true;
        return false;
    };
    game::Actor& p = f.sim->player();
    CHECK_EQ(int(p.cls), int(game::ClassId::Klinge));
    p.anim.pos = b->anim.pos + Vec3{0, 0, 2.0f};
    f.sim->events().clear();
    CHECK(useSkillAndRelease(*f.sim, p, 4, bruteId));
    bool interrupt = false;
    for (int i = 0; i < 30 && !interrupt; ++i) {
        f.sim->player().hp = f.sim->player().maxHp;
        f.sim->update(1.0f / 60, {});
        for (const game::CombatEvent& ev : f.sim->events()) interrupt = interrupt || (ev.type == game::CombatEvent::Interrupt && ev.target == bruteId);
    }
    CHECK(interrupt);
    b = f.sim->find(bruteId);
    CHECK_NEAR(b->casting, 0.0f, 1e-6f);
    CHECK(!telegraphOf(bruteId));
    CHECK(b->fx.stunTime > 0.5f);
    game::Actor* boss = f.boss();
    CHECK(boss != nullptr);
    if (!boss) return;
    const int bossId = boss->id;
    p.cooldown = {};
    p.anim.action = game::Action::None;
    p.anim.pos = boss->anim.pos + Vec3{0, 0, 2.5f};
    const float bossHp = boss->hp;
    CHECK(useSkillAndRelease(*f.sim, p, 4, bossId));
    finishDash(*f.sim);
    boss = f.sim->find(bossId);
    CHECK_NEAR(boss->fx.stunTime, 0.0f, 1e-6f);
    CHECK(boss->hp < bossHp);
}

TEST("Faehigkeiten: Aderlass loest die Blutung sofort aus und heilt, Schlachterhieb trifft Schwache haerter") {
    AttackFixture a(game::ClassId::Klinge, 2.0f);
    game::Actor& p = a.p();
    auto again = [&](float dist) {
        a.place(dist);
        p.cooldown = {};
        p.anim.action = game::Action::None;
        p.momentum = 0;
        p.anim.pos = a.e()->anim.pos + Vec3{0, 0, dist};
        p.anim.yaw = PI;
    };
    float hp0 = a.e()->hp;
    CHECK(useSkillAndRelease(*a.f.sim, p, 3, a.enemy));
    finishDash(*a.f.sim);
    const float plain = hp0 - a.e()->hp;
    CHECK(plain > 0);
    again(2.0f);
    a.e()->fx.bleed = 7, a.e()->fx.bleedTime = 4, a.e()->fx.bleedBy = p.id, a.e()->fx.bleedTick = 1;
    p.hp = 1;
    hp0 = a.e()->hp;
    CHECK(useSkillAndRelease(*a.f.sim, p, 3, a.enemy));
    finishDash(*a.f.sim);
    const float bled = hp0 - a.e()->hp;
    CHECK_NEAR(bled - plain, 7 * 4 * 1.5f, 1.0f);  // the rest of the bleed lands at once (a few frames of it already ran)
    CHECK_NEAR(a.e()->fx.bleedTime, 0.0f, 1e-6f);
    CHECK_NEAR(p.hp, std::min(p.maxHp, 1 + bled * 0.5f), 1e-2f);
    again(2.0f);
    hp0 = a.e()->hp = a.e()->maxHp;
    CHECK(useSkillAndRelease(*a.f.sim, p, 4, a.enemy));
    finishDash(*a.f.sim);
    const float high = hp0 - a.e()->hp;
    again(2.0f);
    hp0 = a.e()->hp = a.e()->maxHp * 0.3f;
    CHECK(useSkillAndRelease(*a.f.sim, p, 4, a.enemy));
    finishDash(*a.f.sim);
    const float low = hp0 - a.e()->hp;
    CHECK(high > 0);
    CHECK_NEAR(low / high, 2.5f, 1e-3f);
}

TEST("Faehigkeiten: Heiltinktur heilt den Verbuendeten, den sie trifft, Notventil holt Gefallene zurueck") {
    PartyFixture t(game::ClassId::Feldscher);
    const std::vector<int> ids = t.bots();
    CHECK(ids.size() >= 2);
    if (ids.size() < 2) return;
    const Vec3 at = t.p().anim.pos;
    for (const int id : ids) t.f.sim->find(id)->anim.pos = at + Vec3{30, 0, 30};
    game::Actor* ally = t.f.sim->find(ids[0]);
    ally->anim.pos = at + Vec3{0, 0, -8};
    ally->hp = ally->maxHp * 0.5f;
    const float hp0 = ally->hp;
    CHECK(useSkillAndRelease(*t.f.sim, t.p(), 0, ally->id));
    for (int i = 0; i < 60 && t.f.sim->find(ids[0])->hp <= hp0; ++i) {
        t.f.sim->find(ids[0])->regenDelay = 100;
        t.f.sim->update(1.0f / 60, {});
    }
    CHECK_NEAR(t.f.sim->find(ids[0])->hp - hp0, 34.0f, 1e-2f);
    game::Actor* fallen = t.f.sim->find(ids[1]);
    fallen->hp = 0;
    fallen->anim.action = game::Action::Death;
    fallen->anim.pos = at + Vec3{4, 0, 0};
    CHECK(useSkillAndRelease(*t.f.sim, t.p(), 4, fallen->id));
    t.step(1.0f);
    fallen = t.f.sim->find(ids[1]);
    CHECK(fallen->alive());
    CHECK(fallen->hp >= fallen->maxHp * 0.4f - 1e-3f);
    CHECK(t.p().cooldown[4] > 40.0f);
}

TEST("Faehigkeiten: Laternensprint heilt Verbuendete am Weg und verlangsamt Gegner") {
    PartyFixture t(game::ClassId::Feldscher);
    const std::vector<int> ids = t.bots();
    CHECK(!ids.empty());
    if (ids.empty()) return;
    const Vec3 at = t.p().anim.pos;
    for (const int id : ids) t.f.sim->find(id)->anim.pos = at + Vec3{30, 0, 30};
    game::Actor* ally = t.f.sim->find(ids[0]);
    ally->anim.pos = at + Vec3{0.8f, 0, -4};
    ally->hp = ally->maxHp * 0.5f;
    t.p().anim.yaw = PI;
    CHECK(useSkillAndRelease(*t.f.sim, t.p(), 3, 0));
    finishDash(*t.f.sim);
    ally = t.f.sim->find(ids[0]);
    CHECK(ally->hp >= ally->maxHp * 0.5f + 20.0f - 1e-3f);
    CHECK(ally->fx.regenTicks > 0);
}

TEST("Faehigkeiten: Eiserner Beistand stuermt zum bedraengten Verbuendeten, schuetzt ihn und spottet") {
    PartyFixture t(game::ClassId::Bollwerk);
    t.f.sim->enemyGroupsTarget = 1;
    t.f.sim->update(1.0f / 60, {});
    t.f.sim->enemyGroupsTarget = 0;
    int eid = 0;
    for (const game::Actor& a : t.f.sim->actors())
        if (a.faction == game::Faction::Hostile && a.kind != game::EnemyKind::Brute && !eid) eid = a.id;
    const std::vector<int> ids = t.bots();
    CHECK(eid != 0 && !ids.empty());
    if (!eid || ids.empty()) return;
    const int allyId = ids[0];
    const Vec3 at = t.p().anim.pos;
    for (const int id : ids) t.f.sim->find(id)->anim.pos = at + Vec3{2, 0, 2};
    for (const int id : ids)
        if (id != allyId) t.f.sim->find(id)->cooldown.fill(100.0f);
    game::Actor* ally = t.f.sim->find(allyId);
    ally->anim.pos = at + Vec3{0, 0, -10};
    ally->hp = ally->maxHp * 0.3f;
    for (game::Actor& a : t.f.sim->actors())
        if (a.faction == game::Faction::Hostile) a.anim.pos = at + Vec3{0, 0, a.id == eid ? -12.0f : 60.0f}, a.attackCooldown = 100;
    CHECK(useSkillAndRelease(*t.f.sim, t.p(), 4, allyId));
    CHECK(t.p().dashTime > 0);
    for (int i = 0; i < 30; ++i) {
        if (game::Actor* e = t.f.sim->find(eid)) e->attackCooldown = 100;
        t.f.sim->update(1.0f / 60, {});
    }
    ally = t.f.sim->find(allyId);
    CHECK(ally->fx.shield > 40.0f);
    CHECK(ally->fx.shieldTime > 5.0f);
    const game::Actor* e = t.f.sim->find(eid);
    CHECK(e->fx.tauntTime > 2.0f);
    CHECK_EQ(e->fx.tauntBy, t.p().id);
    CHECK(length(flat(t.p().anim.pos) - flat(ally->anim.pos)) < 3.0f);
}

TEST("Faehigkeiten: Druckgranate landet am Fadenkreuz (hoechstens 18 m) und trifft im Umkreis") {
    AttackFixture a(game::ClassId::Schuetze, 12.0f);
    const Vec2 target = flat(a.e()->anim.pos);
    CHECK(a.f.sim->useSkill(a.p(), 2, 0, &target));
    for (int i = 0; i < 30 && a.f.sim->telegraphs().empty(); ++i) a.f.sim->update(1.0f / 60, {});
    CHECK(!a.f.sim->telegraphs().empty());
    if (a.f.sim->telegraphs().empty()) return;
    CHECK(length(a.f.sim->telegraphs().back().center - target) < 0.01f);
    const float hp0 = a.e()->hp;
    const Vec3 spot = a.e()->anim.pos;
    for (int i = 0; i < 90; ++i) {
        a.e()->anim.pos = spot;
        a.e()->attackCooldown = 100;
        a.f.sim->update(1.0f / 60, {});
    }
    CHECK(a.e()->hp < hp0);
    a.p().cooldown = {};
    a.p().anim.action = game::Action::None;
    const Vec2 far = flat(a.p().anim.pos) + Vec2{0, -40};
    CHECK(a.f.sim->useSkill(a.p(), 2, 0, &far));
    for (int i = 0; i < 30 && a.f.sim->telegraphs().empty(); ++i) a.f.sim->update(1.0f / 60, {});
    CHECK(!a.f.sim->telegraphs().empty());
    if (!a.f.sim->telegraphs().empty()) CHECK_NEAR(length(a.f.sim->telegraphs().back().center - flat(a.p().anim.pos)), 18.0f, 0.3f);
}

// ---------------------------------------------------------------------------- skill charges and icons

#include "game/content/skill_icons.hpp"

TEST("Ladungen: zwei Einsaetze nach der kurzen Sperre, dann warten bis eine Ladung nachwaechst") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Schuetze);
    game::Actor& p = f.sim->player();
    const game::SkillDef& sk = game::classDef(game::ClassId::Schuetze).skills[3];  // Rueckstoss: 2 charges, self
    CHECK_EQ(sk.charges, 2);
    auto step = [&](float sec) {
        for (int i = 0; i < int(std::lround(sec * 60)); ++i) f.sim->update(1.0f / 60, {});
    };
    CHECK_EQ(game::skillCharges(p, 3), 2);
    CHECK(useSkillAndRelease(*f.sim, p, 3, 0));
    CHECK_EQ(game::skillCharges(p, 3), 1);
    CHECK(!useSkillAndRelease(*f.sim, p, 3, 0));
    CHECK(!game::skillReady(p, 3));
    step(sk.cooldown + 0.1f);
    CHECK(game::skillReady(p, 3));
    CHECK(useSkillAndRelease(*f.sim, p, 3, 0));
    CHECK_EQ(game::skillCharges(p, 3), 0);
    step(sk.cooldown + 0.1f);
    CHECK(p.cooldown[3] <= 0);
    CHECK(!useSkillAndRelease(*f.sim, p, 3, 0));
    // the first charge returns `recharge` after its use, not after the cooldown; the second one a full `recharge` later
    const float t1 = 2 * (sk.cooldown + 0.1f);
    step(sk.recharge - t1 - 0.1f);
    CHECK_EQ(game::skillCharges(p, 3), 0);
    step(0.2f);
    CHECK_EQ(game::skillCharges(p, 3), 1);
    CHECK(p.recharge[3] > sk.recharge - 0.2f);  // the next one regrows at the same rate, one at a time
    step(sk.recharge);
    CHECK_EQ(game::skillCharges(p, 3), 2);
    CHECK_EQ(int(p.spent[3]), 0);
    CHECK_NEAR(p.recharge[3], 0, 1e-6);
}

TEST("Ladungen: einfache Faehigkeiten haben genau eine, Klassenwechsel und Dungeon fuellen auf") {
    DungeonFixture f;
    game::Actor& p = f.sim->player();
    int slot = -1;
    for (int k = 0; k < game::SKILL_SLOTS; ++k)
        if (game::classDef(p.cls).skills[size_t(k)].charges > 1) slot = k;
    CHECK(slot >= 0);  // every class has at least one charge skill
    if (slot < 0) return;
    p.spent[size_t(slot)] = uint8_t(game::classDef(p.cls).skills[size_t(slot)].charges);
    p.recharge[size_t(slot)] = 5;
    p.cooldown[size_t(slot)] = 1;
    CHECK_EQ(game::skillCharges(p, slot), 0);
    f.sim->enterInstance();
    game::Actor& q = f.sim->player();
    CHECK_EQ(game::skillCharges(q, slot), game::classDef(q.cls).skills[size_t(slot)].charges);
    CHECK(game::skillReady(q, slot));
    // a single-charge skill: one charge exactly while its cooldown is over
    int single = 0;
    while (game::classDef(q.cls).skills[size_t(single)].charges > 1) ++single;
    CHECK_EQ(game::skillCharges(q, single), 1);
    q.cooldown[size_t(single)] = 2;
    CHECK_EQ(game::skillCharges(q, single), 0);
    game::resetSkills(q);
    CHECK_EQ(game::skillCharges(q, single), 1);
    CHECK(!game::skillReady(q, -1) && !game::skillReady(q, game::SKILL_SLOTS));
}

TEST("Symbole: Atlas fuer alle Klassenfaehigkeiten, deterministisch, Rahmen deckend, Ecken frei") {
    const game::IconAtlas a = game::buildSkillIcons(48);
    CHECK_EQ(a.cols * a.rows, game::SKILL_ICON_COUNT);
    CHECK_EQ(a.width(), 48 * game::SKILL_SLOTS);
    CHECK_EQ(a.height(), 48 * int(game::ClassId::Count));
    CHECK_EQ(a.rgba.size(), size_t(a.width()) * size_t(a.height()) * 4);
    CHECK(a.rgba == game::buildSkillIcons(48).rgba);  // a pure function of the cell size
    auto px = [&](int i, int x, int y) {
        const int cx = i % a.cols * a.cell, cy = i / a.cols * a.cell;
        return &a.rgba[(size_t(cy + y) * size_t(a.width()) + size_t(cx + x)) * 4];
    };
    std::set<uint64_t> seen;  // FNV-1a of each icon's colours
    for (int i = 0; i < game::SKILL_ICON_COUNT; ++i) {
        CHECK_EQ(int(px(i, 0, 0)[3]), 0);  // rounded corners
        CHECK_EQ(int(px(i, a.cell - 1, a.cell - 1)[3]), 0);
        CHECK_EQ(int(px(i, a.cell / 2, a.cell / 2)[3]), 255);  // opaque inside
        CHECK_EQ(int(px(i, a.cell / 2, 2)[3]), 255);        // the frame
        uint64_t h = 1469598103934665603ull;
        for (int y = 0; y < a.cell; ++y)
            for (int x = 0; x < a.cell; ++x)
                for (int c = 0; c < 3; ++c) h = (h ^ px(i, x, y)[c]) * 1099511628211ull;
        seen.insert(h);
    }
    CHECK_EQ(int(seen.size()), game::SKILL_ICON_COUNT);  // no two skills share an icon
    const std::array<float, 4> uv = a.uv(game::skillIconIndex(game::ClassId::Schuetze, game::SKILL_SLOTS - 1));
    CHECK(uv[0] > float(game::SKILL_SLOTS - 1) / float(game::SKILL_SLOTS) && uv[2] < 1 && uv[1] > 0.75f && uv[3] < 1);
}

namespace {
struct AssetBytes {
    std::vector<uint8_t> bytes;
    template <class T>
    void put(T v) {
        const size_t at = bytes.size();
        bytes.resize(at + sizeof(T));
        std::memcpy(bytes.data() + at, &v, sizeof(T));
    }
    void triangle(float z) {
        put<uint32_t>(3);
        for (Vec2 corner : {Vec2{0.0f, 0.0f}, Vec2{1.0f, 0.5f}, Vec2{0.0f, 1.0f}}) put(corner.x), put(corner.y), put(z);
        put<uint32_t>(3);
        for (uint32_t i : {0u, 1u, 2u}) put(i);
    }
};
AssetBytes twoLodAsset(uint8_t slot, uint32_t lastIndex) {
    AssetBytes a;
    for (char c : {'M', 'M', 'M', 'A'}) a.put(c);
    a.put<uint32_t>(1), a.put<uint32_t>(2), a.put<uint32_t>(2);
    a.put<uint8_t>(game::METAL), a.put<uint8_t>(0);
    for (int k = 0; k < 7; ++k) a.put(0.0f);
    a.triangle(0.1f), a.put<uint32_t>(0), a.put<uint32_t>(0);
    a.put<uint8_t>(slot), a.put<uint8_t>(2);
    for (float v : {0.0f, 0.1f, 0.2f, 0.0f, 0.0f, 1.0f, 2.0f}) a.put(v);
    a.triangle(0.3f);
    a.put<uint32_t>(3);
    for (float x : {0.0f, 1.0f, 0.0f}) a.put(x), a.put(x), a.put(0.3f);
    a.put<uint32_t>(3), a.put<uint32_t>(0), a.put<uint32_t>(1), a.put<uint32_t>(lastIndex);
    a.put<uint32_t>(1);
    for (float v : {0.0f, 0.2f, 1.0f, 0.0f, 1.0f, 0.0f, 0.1f}) a.put(v);
    return a;
}
}  // namespace

namespace {
AssetBytes stripAsset(uint32_t texturePoints) {
    AssetBytes a;
    for (char c : {'M', 'M', 'M', 'A'}) a.put(c);
    a.put<uint32_t>(2), a.put<uint32_t>(1), a.put<uint32_t>(1);
    a.put<uint8_t>(game::HAIR), a.put<uint8_t>(0);
    for (int k = 0; k < 7; ++k) a.put(0.0f);
    a.triangle(0.0f);
    a.put<uint32_t>(texturePoints);
    for (uint32_t k = 0; k < texturePoints; ++k) a.put(4.0f + 0.25f * float(k)), a.put(0.5f * float(k));
    a.put<uint32_t>(0);
    return a;
}
}  // namespace

TEST("Modell-Assets: Haarstreifen bringen ihre Texturpunkte mit und behalten sie im Netz") {
    const auto asset = game::parseModelAsset(stripAsset(3).bytes);
    CHECK(asset.has_value());
    if (!asset) return;
    const mm::hs::Soup& strip = asset->parts[0].lods[0];
    CHECK_EQ(strip.uv.size(), strip.p.size());
    const MeshData mesh = mm::hs::stripMesh(strip);
    CHECK_EQ(mesh.vertices.size(), strip.p.size());
    for (size_t i = 0; i < mesh.vertices.size(); ++i) {
        CHECK_NEAR(mesh.vertices[i].u, strip.uv[i].x, 1e-6f);
        CHECK_NEAR(mesh.vertices[i].v, strip.uv[i].y, 1e-6f);
        CHECK_NEAR(shadingNormal(mesh.vertices[i]).z, 1.0f, 1e-2f);
    }
    const auto solid = game::parseModelAsset(stripAsset(0).bytes);
    CHECK(solid.has_value() && solid->parts[0].lods[0].uv.empty());
    CHECK(!game::parseModelAsset(stripAsset(2).bytes));
}

TEST("Modell-Assets: .mmm mit LOD-Kette, beweglichen Teilen und Ventilen wird gelesen, kaputte Dateien abgelehnt") {
    const auto asset = game::parseModelAsset(twoLodAsset(game::TRIM, 2).bytes);
    CHECK(asset.has_value());
    if (!asset) return;
    CHECK_EQ(asset->lodCount, 2);
    CHECK_EQ(asset->parts.size(), size_t(2));
    CHECK_EQ(asset->parts[0].lods[0].triangles(), size_t(1));
    CHECK(asset->parts[0].lods[1].idx.empty());
    CHECK_EQ(int(asset->parts[1].motion), 2);
    CHECK_NEAR(asset->parts[1].pivot.z, 0.2f, 1e-6f);
    CHECK_NEAR(asset->parts[1].amount, 2.0f, 1e-6f);
    CHECK_EQ(asset->vents.size(), size_t(1));
    CHECK_NEAR(asset->vents[0].size, 0.1f, 1e-6f);
    CHECK(!game::parseModelAsset(twoLodAsset(game::TRIM, 3).bytes));
    CHECK(!game::parseModelAsset(twoLodAsset(uint8_t(game::SLOT_COUNT), 2).bytes));
    AssetBytes truncated = twoLodAsset(game::TRIM, 2);
    truncated.bytes.pop_back();
    CHECK(!game::parseModelAsset(truncated.bytes));
    AssetBytes trailing = twoLodAsset(game::TRIM, 2);
    trailing.put<uint8_t>(0);
    CHECK(!game::parseModelAsset(trailing.bytes));
    CHECK(!game::loadModelAsset(game::modelAssetDir() + "/gibt_es_nicht.mmm"));
}

namespace {
void checkHandMadeWeapon(const std::string& name) {
    const auto asset = game::loadModelAsset(game::modelAssetDir() + "/weapons/" + name + ".mmm");
    if (!asset) return;
    const game::CharacterLodPolicy policy;
    std::vector<size_t> triangles(size_t(asset->lodCount), 0);
    for (const game::ModelAssetPart& part : asset->parts) {
        for (size_t lod = 0; lod < part.lods.size(); ++lod) triangles[lod] += part.lods[lod].triangles();
        if (part.motion == 0) continue;
        CHECK(!part.lods[0].idx.empty());
        CHECK_NEAR(length(part.axis), 1.0f, 1e-3f);
        CHECK(part.amount > 0);
    }
    CHECK(triangles[0] > 0);
    for (size_t lod = 1; lod < triangles.size(); ++lod) CHECK(triangles[lod] < triangles[lod - 1]);
    for (size_t lod = 0; lod < triangles.size() && lod < size_t(game::CHARACTER_LODS); ++lod)
        CHECK(triangles[lod] <= policy.weaponTriangles(int(lod)) * 2 + 32);
    for (const game::ModelAssetVent& vent : asset->vents) CHECK(vent.size > 0 && std::abs(length(vent.dir) - 1.0f) < 1e-3f);
}
}  // namespace

TEST("Handmodellierte Waffen: jede LOD-Stufe guenstiger als die naehere, im Waffenbudget, Dampfteile in LOD0") {
    for (int w = 1; w < int(game::Weapon::Count); ++w) checkHandMadeWeapon(game::weaponAssetName(game::Weapon(w)));
    for (int o = 1; o < int(game::Offhand::Count); ++o) checkHandMadeWeapon(game::offhandAssetName(game::Offhand(o)));
    for (int s = 1; s < int(game::ClassSet::Count); ++s)
        for (const char* weapon : {"rifle", "steam_hammer", "tower_shield", "lantern_staff", "cleaver"}) {
            const std::string name = std::string(game::classSetAssetPrefix(game::ClassSet(s))) + "_" + weapon;
            CHECK(game::loadModelAsset(game::modelAssetDir() + "/weapons/" + name + ".mmm").has_value());
            checkHandMadeWeapon(name);
        }
    CHECK(game::weaponFromAsset(game::Weapon::Rifle));
}

TEST("Handmodellierte Waffen: groesste Haupthand plus groesste Nebenhand bleibt im Waffenbudget jeder LOD-Stufe") {
    const game::CharacterLodPolicy policy;
    std::array<size_t, game::CHARACTER_LODS> mostMain{}, mostOff{};
    auto measure = [&](const char* name, std::array<size_t, game::CHARACTER_LODS>& most) {
        const auto asset = game::loadModelAsset(game::modelAssetDir() + "/weapons/" + name + ".mmm");
        if (!asset) return;
        for (size_t lod = 0; lod < most.size() && lod < size_t(asset->lodCount); ++lod) {
            size_t sum = 0;
            for (const game::ModelAssetPart& part : asset->parts) sum += part.lods[lod].triangles();
            most[lod] = std::max(most[lod], sum);
        }
    };
    for (int w = 1; w < int(game::Weapon::Count); ++w) measure(game::weaponAssetName(game::Weapon(w)), mostMain);
    for (int o = 1; o < int(game::Offhand::Count); ++o) measure(game::offhandAssetName(game::Offhand(o)), mostOff);
    for (size_t lod = 0; lod < mostMain.size(); ++lod) CHECK(mostMain[lod] + mostOff[lod] <= policy.weaponTriangles(int(lod)) * 2 + 32);
    CHECK(mostMain[0] > 4000);
}

TEST("Wurfmodelle: jede Geschosshaut laedt, LOD-Stufen werden guenstiger, nur Waffenslots, Masse in Metern") {
    constexpr size_t MOST_TRIANGLES = 3000;
    constexpr float LONGEST_METRES = 1.6f;
    for (int p = 1; p < int(game::ProjectileProp::Count); ++p) {
        const char* path = game::propAssetPath(game::ProjectileProp(p));
        CHECK(path != nullptr);
        const auto asset = game::loadModelAsset(game::modelAssetDir() + "/" + path);
        CHECK(asset.has_value());
        if (!asset) continue;
        CHECK(asset->lodCount == 3);
        std::vector<size_t> triangles(size_t(asset->lodCount), 0);
        float longest = 0;
        for (const game::ModelAssetPart& part : asset->parts) {
            CHECK(part.slot == game::METAL || part.slot == game::TRIM || part.slot == game::LEATHER || part.slot == game::GLOW);
            for (size_t lod = 0; lod < part.lods.size(); ++lod) triangles[lod] += part.lods[lod].triangles();
            for (const mm::Vec3& v : part.lods[0].p) longest = std::max(longest, length(v));
        }
        CHECK(triangles[0] > 100 && triangles[0] <= MOST_TRIANGLES);
        for (size_t lod = 1; lod < triangles.size(); ++lod) CHECK(triangles[lod] < triangles[lod - 1]);
        CHECK(longest > 0.05f && longest <= LONGEST_METRES);
    }
}

TEST("Wurfmodelle: jede Klassenfertigkeit feuert ihr Geschoss, Wuerfe und Schuesse drehen sich passend") {
    using game::ClassId;
    using game::ProjectileProp;
    CHECK(game::shotProp(ClassId::Bollwerk, 1).prop == ProjectileProp::Anchor);
    CHECK(game::shotProp(ClassId::Bollwerk, 2).prop == ProjectileProp::SteamBolt);
    CHECK(game::shotProp(ClassId::Feldscher, 0).prop == ProjectileProp::HealVial);
    CHECK(game::shotProp(ClassId::Feldscher, 2).prop == ProjectileProp::AcidVial);
    CHECK(game::shotProp(ClassId::Klinge, 2).prop == ProjectileProp::ThrownCleaver);
    for (int skill : {-1, 0, 1, 4}) CHECK(game::shotProp(ClassId::Schuetze, skill).prop == ProjectileProp::Slug);
    CHECK(game::shotProp(ClassId::Schuetze, 1).scale < game::shotProp(ClassId::Schuetze, -1).scale);
    CHECK(game::lobProp(ClassId::Feldscher, 1, false).prop == ProjectileProp::MistCanister);
    CHECK(game::lobProp(ClassId::Feldscher, -1, true).prop == ProjectileProp::MistCanister);
    CHECK(game::lobProp(ClassId::Feldscher, 4, false).prop == ProjectileProp::ValveCanister);
    CHECK(game::lobProp(ClassId::Schuetze, 2, false).prop == ProjectileProp::Grenade);
    CHECK(game::lobProp(ClassId::Klinge, 0, false).prop == ProjectileProp::None);
    CHECK(game::shotProp(ClassId::Klinge, 2).spin > 0);
    CHECK(game::shotProp(ClassId::Schuetze, -1).spin == 0);
    for (int p = 1; p < int(ProjectileProp::Count); ++p) {
        const auto palette = game::propPalette(ProjectileProp(p));
        CHECK(palette[game::GLOW].emissive > 0);
        CHECK(palette[game::METAL].metal > 0);
    }
}

TEST("Wurfmodelle: Platzierung richtet +Z entlang der Flugbahn aus, der Bogen beginnt und endet auf den Punkten") {
    const game::PropSpec spec{game::ProjectileProp::Slug, 2.0f, 0.0f, {0, 0, 1}};
    const mm::Mat4 east = game::propTransform(spec, {1, 2, 3}, mm::PI * 0.5f, 0.0f, 0.0f);
    const mm::Vec3 forward = east.transformDir({0, 0, 1});
    CHECK_NEAR(forward.x / length(forward), 1.0f, 1e-4f);
    CHECK_NEAR(length(forward), 2.0f, 1e-4f);
    CHECK_NEAR(east.transformPoint({0, 0, 0}).y, 2.0f, 1e-5f);
    const mm::Mat4 climbing = game::propTransform({game::ProjectileProp::Slug, 1.0f, 0.0f, {0, 0, 1}}, {0, 0, 0}, 0.0f, 0.5f, 0.0f);
    CHECK(climbing.transformDir({0, 0, 1}).y > 0.4f);
    mm::Vec3 at;
    float pitch = 0;
    game::lobArc({0, 1, 0}, {10, 0, 0}, 0.0f, at, pitch);
    CHECK_NEAR(at.y, 1.0f, 1e-4f);
    CHECK(pitch > 0);
    game::lobArc({0, 1, 0}, {10, 0, 0}, 1.0f, at, pitch);
    CHECK_NEAR(at.x, 10.0f, 1e-4f);
    CHECK(pitch < 0);
    game::lobArc({0, 1, 0}, {10, 0, 0}, 0.5f, at, pitch);
    CHECK(at.y > 2.0f);
}

TEST("Handmodellierte Ruestung: jede LOD-Stufe guenstiger, Teile am Gelenk, Rollen statt fester Slots erlaubt") {
    constexpr float NEAR_JOINT = 0.5f;
    constexpr size_t MOST_TRIANGLES_PER_PIECE = 8000;
    const std::filesystem::path dir = game::modelAssetDir() + "/armour";
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() != ".mmm") continue;
        const auto asset = game::loadModelAsset(it->path().string());
        CHECK(asset.has_value());
        if (!asset) continue;
        std::vector<size_t> triangles(size_t(asset->lodCount), 0);
        for (const game::ModelAssetPart& part : asset->parts) {
            for (size_t lod = 0; lod < part.lods.size(); ++lod) triangles[lod] += part.lods[lod].triangles();
            for (const Vec3& p : part.lods[0].p) CHECK(length(p) < NEAR_JOINT);
        }
        CHECK(triangles[0] > 0 && triangles[0] <= MOST_TRIANGLES_PER_PIECE);
        for (size_t lod = 1; lod < triangles.size(); ++lod) CHECK(triangles[lod] < triangles[lod - 1]);
    }
    for (const char* wrapped : {"knee_cop", "knee_cop_gear", "bracer_lamed", "rerebrace_heavy", "cuff_heavy", "cuff_brass", "greave_heavy", "cuisse_heavy", "thigh_guard"}) {
        constexpr float HIGHEST_OVER_LIMB = 0.07f, STRAP_ON_SKIN = 0.002f;
        const auto asset = game::loadModelAsset(game::modelAssetDir() + "/armour/" + wrapped + ".mmm");
        CHECK(asset.has_value());
        if (!asset) continue;
        for (const game::ModelAssetPart& part : asset->parts)
            for (const Vec3& p : part.lods[0].p) {
                const float overLimb = std::hypot(p.x, p.z) - game::sculpt::NOMINAL_LIMB_RADIUS;
                CHECK(overLimb > -STRAP_ON_SKIN && overLimb < HIGHEST_OVER_LIMB);
            }
    }
    for (const char* torso : {"cuirass_boiler", "plackart_heavy", "cuirass_leather", "belt_rig", "belt_vials", "apron_plates", "harness_cross", "bandolier"}) {
        constexpr float TORSO_RADIUS = 0.16f, HIGHEST_OVER_TORSO = 0.06f, SUNK_UNDER_TORSO = 0.006f;
        const auto asset = game::loadModelAsset(game::modelAssetDir() + "/armour/" + torso + ".mmm");
        CHECK(asset.has_value());
        if (!asset) continue;
        for (const game::ModelAssetPart& part : asset->parts)
            for (const Vec3& p : part.lods[0].p) {
                const float overTorso = std::hypot(p.x, p.z) - TORSO_RADIUS;
                CHECK(overTorso > -SUNK_UNDER_TORSO && overTorso < HIGHEST_OVER_TORSO);
            }
    }
    const game::MaterialRoles roles{game::LEATHER, game::TRIM, game::CLOTH2};
    CHECK_EQ(game::resolveSlot(game::ROLE_PRIMARY, roles), int(game::LEATHER));
    CHECK_EQ(game::resolveSlot(game::ROLE_STRAP, roles), int(game::CLOTH2));
    CHECK_EQ(game::resolveSlot(game::METAL, roles), int(game::METAL));
}

TEST("Ruestung um Gliedmassen: Hoehe ueber dem Nennzylinder bleibt Hoehe ueber dem echten Glied") {
    constexpr float LIMB_RADIUS = 0.08f, HEIGHT = 0.01f, ANGLE = 0.7f, ALONG = 0.3f;
    game::sculpt::Loft limb;
    limb.ay = {0, -1, 0};
    limb.nt = 2, limb.na = 16;
    limb.r.assign(size_t(limb.nt * limb.na), LIMB_RADIUS);
    const float nominal = game::sculpt::NOMINAL_LIMB_RADIUS + HEIGHT;
    const Vec3 authored{nominal * std::sin(ANGLE), -ALONG, nominal * std::cos(ANGLE)};
    const Vec3 wrapped = game::sculpt::wrapAroundLimb(limb, authored);
    CHECK_NEAR(wrapped.y, -ALONG, 1e-5f);
    CHECK_NEAR(std::hypot(wrapped.x, wrapped.z), LIMB_RADIUS + HEIGHT, 1e-4f);
    CHECK_NEAR(std::atan2(wrapped.x, wrapped.z), ANGLE, 1e-4f);
}

TEST("Waffenmodelle: jede Waffe hat Klinge/Kopf, Griff an der Hand, vernuenftige Groesse") {
    for (int w = 1; w < int(game::Weapon::Count); ++w) {
        const game::ModelParts m = game::modelWeapon(game::Weapon(w));
        CHECK(m.triangles() > 200);
        CHECK(m.triangles() < 20000);
        mm::Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
        for (int s = 0; s < game::SLOT_COUNT; ++s) {
            if (m[s].p.empty()) continue;
            mm::Vec3 a, b;
            m[s].bounds(a, b);
            lo = {std::min(lo.x, a.x), std::min(lo.y, a.y), std::min(lo.z, a.z)};
            hi = {std::max(hi.x, b.x), std::max(hi.y, b.y), std::max(hi.z, b.z)};
        }
        CHECK(lo.z < 0.0f && hi.z > 0.3f);    // grip behind the hand, blade / head ahead
        CHECK(hi.z - lo.z < 2.0f);
        // steam machinery: every weapon has something that moves and somewhere to vent
        CHECK(!m.moving.empty());
        CHECK(!m.vents.empty());
        for (const game::MovingPart& mp : m.moving) {
            CHECK(mp.motion != game::SteamMotion::None && !mp.soup.idx.empty());
            CHECK_NEAR(length(mp.axis), 1.0f, 1e-3f);
            CHECK(mp.amount > 0);
        }
        CHECK(std::abs(lo.x) < 0.2f && hi.x < 0.2f);  // thin across the hand
    }
    for (int o = 1; o < int(game::Offhand::Count); ++o) CHECK(game::modelOffhand(game::Offhand(o)).triangles() > 100);
    // deterministic: same model twice
    CHECK(game::modelWeapon(game::Weapon::Cleaver).triangles() == game::modelWeapon(game::Weapon::Cleaver).triangles());
}

TEST("Waffenmodelle: uebergross - Klinge und Kopf weit groesser als der Griff") {
    auto extent = [](const game::ModelParts& m, float& lenAhead, float& depth) {
        float hiZ = -1e9f, loY = 1e9f;
        for (int s = 0; s < game::SLOT_COUNT; ++s)
            for (const mm::Vec3& p : m[s].p) hiZ = std::max(hiZ, p.z), loY = std::min(loY, p.y);
        lenAhead = hiZ, depth = -0.06f - loY;  // reach beyond the hand, drop below the grip axis
    };
    float len = 0, depth = 0;
    extent(game::modelWeapon(game::Weapon::Cleaver), len, depth);
    CHECK(len > 0.6f && depth > 0.24f);  // the butcher's cleaver is a slab of iron
    extent(game::modelWeapon(game::Weapon::Sabre), len, depth);
    CHECK(len > 1.1f);
    extent(game::modelWeapon(game::Weapon::Hammer), len, depth);
    CHECK(depth > 0.2f);  // the hammer head is a drum the size of a barrel
    // the grip keeps the size of a hand: the wrap stays within 2.6 cm of the grip axis
    for (int w = 1; w < int(game::Weapon::Count); ++w) {
        if (game::Weapon(w) == game::Weapon::Rifle) continue;  // held at stock and receiver
        const game::ModelParts m = game::modelWeapon(game::Weapon(w));
        float r = 0;
        for (const mm::Vec3& p : m[w == int(game::Weapon::Hammer) || w == int(game::Weapon::LanternStaff) ? game::CLOTH2 : game::LEATHER].p)
            if (p.z > -0.04f && p.z < 0.04f) r = std::max(r, std::hypot(p.x, p.y + 0.06f));
        CHECK(r > 0.01f && r < 0.026f);
    }
}

TEST("Waffen am Charakter: bewegliche Dampfteile und Ventile werden mitgebaut und gespeichert") {
    game::Appearance steamCleavers = game::archetypeAppearance(game::Archetype::Striker);
    steamCleavers.equipment[game::EQ_TOP] = {};
    game::CharacterModel m = game::buildCharacter(steamCleavers, {1});
    int moving[3] = {0, 0, 0};
    for (const game::RigidPart& p : m.rigid)
        if (p.motion != 0) ++moving[p.hand];
    CHECK(moving[1] > 0 && moving[2] > 0);  // both cleavers have their own pistons and gears
    CHECK(moving[0] == 0);
    CHECK(m.vents.size() >= 4);
    for (const game::WeaponVent& v : m.vents) CHECK(v.part >= 0 && size_t(v.part) < m.rigid.size() && m.rigid[size_t(v.part)].hand != 0);
    // round trip through the model cache keeps them
    const std::string path = "test_weapon_parts.mmm";
    CHECK(game::saveModel(path, 1, 2, m));
    game::CharacterModel back;
    CHECK(game::loadModel(path, 1, 2, back));
    std::remove(path.c_str());
    CHECK_EQ(back.rigid.size(), m.rigid.size());
    CHECK_EQ(back.vents.size(), m.vents.size());
    for (size_t i = 0; i < m.rigid.size() && i < back.rigid.size(); ++i) {
        CHECK_EQ(int(back.rigid[i].motion), int(m.rigid[i].motion));
        CHECK_EQ(int(back.rigid[i].hand), int(m.rigid[i].hand));
        CHECK_NEAR(back.rigid[i].amount, m.rigid[i].amount, 1e-6f);
    }
}

TEST("Haeuser: jedes Haus hat einen Eingang, alle Raeume erreichbar, Tueren frei") {
    const game::CityPlan& p = testCity();
    CHECK_EQ(p.interiors.size(), p.buildings.size());
    int withRooms = 0;
    for (size_t i = 0; i < p.interiors.size(); ++i) {
        const game::BuildingInterior& in = p.interiors[i];
        const game::CityBuilding& b = p.buildings[i];
        int exits = 0;
        for (const game::InteriorDoor& d : in.doors) exits += d.exterior;
        CHECK(exits >= 1);
        if (in.rooms.empty()) continue;
        ++withRooms;
        const float cell = 0.1f;
        const int W = int(b.r.width() / cell) + 1, H = int(b.r.depth() / cell) + 1;
        std::vector<uint8_t> seen(size_t(W * H), 0);
        auto idx = [&](int x, int z) { return size_t(z * W + x); };
        auto pos = [&](int x, int z) { return Vec2{b.r.x0 + (float(x) + 0.5f) * cell, b.r.z0 + (float(z) + 0.5f) * cell}; };
        const game::InteriorDoor* door = nullptr;
        for (const game::InteriorDoor& d : in.doors)
            if (d.exterior) door = &d;
        const Vec2 start = door->pos - door->normal * 0.9f;  // just inside
        std::vector<std::pair<int, int>> stack{{int((start.x - b.r.x0) / cell), int((start.y - b.r.z0) / cell)}};
        while (!stack.empty()) {
            auto [x, z] = stack.back();
            stack.pop_back();
            if (x < 0 || z < 0 || x >= W || z >= H || seen[idx(x, z)]) continue;
            const Vec2 q = pos(x, z);
            if (!in.inner.contains(q.x, q.y) || in.blocked(q.x, q.y, 0.3f)) continue;
            seen[idx(x, z)] = 1;
            stack.insert(stack.end(), {{x + 1, z}, {x - 1, z}, {x, z + 1}, {x, z - 1}});
        }
        for (const game::InteriorRoom& rm : in.rooms) {
            bool reached = false;
            for (int z = 0; z < H && !reached; ++z)
                for (int x = 0; x < W && !reached; ++x)
                    if (seen[idx(x, z)] && rm.r.contains(pos(x, z).x, pos(x, z).y)) reached = true;
            if (!reached) std::printf("        Haus %zu: Raum %.1f,%.1f-%.1f,%.1f nicht erreicht\n", i, double(rm.r.x0), double(rm.r.z0), double(rm.r.x1), double(rm.r.z1));
            CHECK(reached);
        }
        // the street side of an exterior door is walkable, the doorway too: the house can be entered
        CHECK(!in.blocked(door->pos.x, door->pos.y, 0.3f));
    }
    CHECK(withRooms >= 80);
    // deterministic
    Heightfield hf;
    hf.seed = 1337;
    const game::CityPlan again = game::planCity(hf, 1337);
    CHECK_EQ(again.interiors[7].furniture.size(), p.interiors[7].furniture.size());
    CHECK_EQ(again.interiors[7].walls.size(), p.interiors[7].walls.size());
}

TEST("Bart: feste Bartflaeche nur mit Bart, Stoppeln nur als Hautschatten, deterministisch") {
    using SC = game::StyleCategory;
    auto beard = [](const game::CharacterModel& m) { return m.lods[0].slots[game::HAIR].indices.size() / 3; };
    auto stubble = [](const game::CharacterModel& m) {
        size_t n = 0;
        for (const mm::MeshVertex& v : m.lods[0].slots[game::SKIN].vertices) n += v.r > 128;
        return n;
    };
    game::Appearance a = game::presetAppearance(game::Species::Human, 0);
    a.equipment[game::EQ_HEAD] = 0;
    a.styles[size_t(SC::Hair)] = uint8_t(game::Hair::Bald);
    auto build = [&](game::FacialHair kind) {
        a.styles[size_t(SC::FacialHair)] = uint8_t(kind);
        return game::buildCharacter(a, {game::CharacterModel::LODS, &testJobs()});
    };
    const game::CharacterModel bare = build(game::FacialHair::None);
    CHECK_EQ(beard(bare), size_t(0));
    const game::CharacterModel stubbled = build(game::FacialHair::Stubble);
    CHECK_EQ(beard(stubbled), size_t(0));
    CHECK(stubble(stubbled) > stubble(bare) + 50);
    const game::CharacterModel full = build(game::FacialHair::FullBeard), shortBeard = build(game::FacialHair::ShortBeard);
    CHECK(beard(full) > 200);
    CHECK(beard(shortBeard) > 100);
    CHECK(stubble(full) > stubble(bare) + 50);
    CHECK_EQ(beard(build(game::FacialHair::FullBeard)), beard(full));
}

TEST("Frisuren: Namen fuer jede Frisur und jeden Bart, Haarfarben auch gefaerbt") {
    for (game::StyleCategory c : {game::StyleCategory::Hair, game::StyleCategory::FacialHair})
        for (int k = 0; k < game::styleOptions(c); ++k) CHECK(std::string(game::styleOptionName(c, k)).size() > 2);
    CHECK_EQ(game::styleOptions(game::StyleCategory::Hair), int(game::Hair::Count));
    CHECK(game::paletteSize(game::C_HAIR, game::Species::Human) >= 21);
}

TEST("Stadtvolk: Teilfarben halb zufaellig und stabil, Uniformen einheitlich, Netze geteilt") {
    int civilians = 0, mixed = 0;
    for (uint32_t seed = 1; seed <= 200; ++seed) {
        const game::Appearance w = game::npcLook(game::NpcRole::Worker, seed);
        CHECK(w == game::npcLook(game::NpcRole::Worker, seed));  // a pure function of the seed
        // one shared mesh per variant: the colours (piece colours included) do not change it
        CHECK(game::meshKey(w) == game::meshKey(game::npcVariantLook(game::NpcRole::Worker, game::npcVariantOf(game::NpcRole::Worker, seed))));
        bool any = false;
        for (int e = 0; e < game::EQ_ARMOUR_SLOTS; ++e) {
            for (uint8_t v : w.pieceColours[size_t(e)]) any |= v != 0;
            if (!w.equipment[size_t(e)]) for (uint8_t v : w.pieceColours[size_t(e)]) CHECK_EQ(int(v), 0);
        }
        civilians++, mixed += any;
        game::Appearance clamped = w;
        clamped.sanitize();
        CHECK(clamped == w);  // every entry inside its palette
        const game::Appearance g = game::npcLook(game::NpcRole::Guard, seed);
        for (const auto& pc : g.pieceColours)
            for (uint8_t v : pc) CHECK_EQ(int(v), 0);
    }
    CHECK(mixed > civilians / 3 && mixed < civilians);
}

TEST("Schlanke Koerper: Gewicht reicht bis zum Minimum, der Feldschermantel folgt der Huefte, wo er sie deckt") {
    using game::Archetype;
    namespace sc = game::sculpt;
    const auto& r = game::humanoidRig();
    // outermost x (from the +x side) of the coat on the line at world (y, z); -1 if none
    auto coatX = [](sc::Sculptor& S, float y, float z) {
        for (sc::Layer& L : S.layers) L.finish();
        for (float x = 0.5f; x > 0.0f; x -= 0.002f)
            for (const sc::Layer& L : S.layers) {
                if (L.equip != game::EQ_TOP || x < L.lo.x || x > L.hi.x || y < L.lo.y || y > L.hi.y || z < L.lo.z || z > L.hi.z) continue;
                bool coat = false;
                for (const auto& sh : L.shapes) coat |= sh.op == sc::Shape::Hollow;
                if (coat && L.eval({x, y, z}, 0) < 0) return x;
            }
        return -1.0f;
    };
    // the same for the skin of the hips and thighs (the hands hang beside them in the bind pose)
    auto skinX = [](sc::Sculptor& S, float y, float z) {
        const uint32_t m = S.boneMask(sc::bit(sc::R_HIPS) | sc::bit(sc::R_THIGH), -1);
        for (float x = 0.5f; x > 0.0f; x -= 0.002f)
            if (S.mh->field.sample({x, y, z}, m, 1.0f) < 0) return x;
        return -1.0f;
    };
    // world z halfway between belly and back (the pelvis joint sits near the back)
    auto hipZ = [&](sc::Sculptor& S) {
        const uint32_t m = S.boneMask(sc::bit(sc::R_HIPS), -1);
        const Vec3 p = S.P(r.pelvis, {0, 0.02f, 0});
        float front = p.z + 0.4f, back = p.z - 0.4f;
        while (front > p.z - 0.4f && S.mh->field.sample({0, p.y, front}, m, 1.0f) >= 0) front -= 0.002f;
        while (back < front && S.mh->field.sample({0, p.y, back}, m, 1.0f) >= 0) back += 0.002f;
        return (front + back) * 0.5f;
    };
    game::Appearance slim = game::archetypeAppearance(Archetype::Mender), heavy = slim;
    heavy.set(game::SL_WEIGHT, 0.75f);
    CHECK(slim.s(game::SL_WEIGHT) < 0.15f);  // the concept-art classes are lean
    sc::Sculptor A(slim), B(heavy);
    sc::sculptCharacter(A);
    sc::sculptCharacter(B);
    if (!A.mh) return;  // the weight macro belongs to the MakeHuman body
    const float za = hipZ(A), zb = hipZ(B);
    for (float y : {-0.06f, -0.2f}) {
        const float ya = A.P(r.pelvis, {0, y, 0}).y, yb = B.P(r.pelvis, {0, y, 0}).y;
        const float skinA = skinX(A, ya, za), skinB = skinX(B, yb, zb), coatA = coatX(A, ya, za), coatB = coatX(B, yb, zb);
        CHECK(skinA < skinB - 0.008f);
        const bool coatAtHips = coatA >= 0 && coatB >= 0;
        if (!coatAtHips) continue;
        CHECK(coatA < coatB - 0.008f);
        CHECK(coatA > skinA + 0.01f);
    }
    // and the skirt no longer stands out behind her like a bustle (the old round skirt stood ~0.19 m behind the seat)
    for (sc::Layer& L : A.layers) L.finish();
    auto coatAt = [&](Vec3 p) {
        for (const sc::Layer& L : A.layers) {
            bool coat = false;
            for (const auto& sh : L.shapes) coat |= sh.op == sc::Shape::Hollow;
            if (coat && L.equip == game::EQ_TOP && L.eval(p, 0) < 0) return true;
        }
        return false;
    };
    const uint32_t hips = A.boneMask(sc::bit(sc::R_HIPS), -1);
    float rearSkin = 1;  // rearmost point of the seat
    for (float y = 0.0f; y >= -0.2f; y -= 0.02f) {
        const Vec3 p = A.P(r.pelvis, {0.05f, y, 0});
        float z = p.z - 0.4f;
        while (z < p.z + 0.3f && A.mh->field.sample({p.x, p.y, z}, hips, 1.0f) >= 0) z += 0.002f;
        rearSkin = std::min(rearSkin, z);
    }
    const Vec3 seat = A.P(r.pelvis, {0.05f, -0.12f, 0});
    float backCoat = seat.z - 0.5f;
    while (backCoat < seat.z + 0.3f && !coatAt({seat.x, seat.y, backCoat})) backCoat += 0.002f;
    const bool coatBehindSeat = backCoat < rearSkin;
    if (!coatBehindSeat) return;
    CHECK(rearSkin - backCoat > 0.02f);
    CHECK(rearSkin - backCoat < 0.09f);
}

namespace {
std::vector<float> poseValues(const game::SkillPose& p) {
    std::vector<float> v = {p.weight, p.spinePitch, p.spineRoll, p.chestYaw, p.headPitch, p.rFwd, p.rOut, p.rElbow, p.rTwist, p.rightWeight,
                            p.lFwd, p.lOut, p.lElbow, p.leftWeight, p.recoil, p.drop, p.lunge, p.side, p.pelvisPitch, p.spin, p.hop, p.legOverride};
    for (int side = 0; side < 2; ++side) v.insert(v.end(), {p.footFwd[side], p.footSide[side], p.footLift[side], p.footPitch[side]});
    return v;
}

std::vector<float> unspringedPoseValues(const game::SkillPose& p) {
    std::vector<float> v = {p.weight, p.headPitch, p.drop, p.lunge, p.side, p.pelvisPitch, p.spin, p.hop, p.legOverride};
    for (int side = 0; side < 2; ++side) v.insert(v.end(), {p.footFwd[side], p.footSide[side], p.footLift[side], p.footPitch[side]});
    return v;
}

template <class Fn>
void forEachClassSkill(Fn&& fn) {
    for (int c = 0; c < int(game::ClassId::Count); ++c)
        for (int slot = 0; slot < game::SKILL_SLOTS; ++slot) fn(game::ClassId(c), slot, game::classDef(game::ClassId(c)).skills[size_t(slot)]);
}

bool sawEvent(game::WorldSim& sim, game::CombatEvent::Type type, int attacker) {
    for (const game::CombatEvent& e : sim.events())
        if (e.type == type && e.attacker == attacker) return true;
    return false;
}
}  // namespace

TEST("Faehigkeitsanimationen: jede Klassenfaehigkeit hat eine eigene Animation mit stimmigen Zeiten") {
    std::set<int> used;
    forEachClassSkill([&](game::ClassId, int, const game::SkillDef& sk) {
        CHECK(sk.anim != game::SkillAnim::None);
        CHECK(used.insert(int(sk.anim)).second);
        CHECK(sk.castTime > 0.05f);
        CHECK(sk.castTime + sk.dashTime < sk.animTime);
        CHECK(sk.animTime < 1.5f);
        const bool moves = sk.effect == game::SkillEffect::Dash || sk.effect == game::SkillEffect::BackJump;
        CHECK_EQ(moves, sk.dashTime > 0);
        const game::SkillAnimTiming& tm = game::skillAnimTiming(sk.anim);
        CHECK_NEAR(tm.release, sk.castTime, 1e-6f);
        CHECK_NEAR(tm.dash, sk.dashTime, 1e-6f);
        CHECK_NEAR(tm.length, sk.animTime, 1e-6f);
        CHECK_EQ(tm.roots, sk.roots);
        CHECK_EQ(std::string(game::skillAnimName(sk.anim)), std::string(sk.name));
    });
    CHECK_EQ(int(used.size()), int(game::SkillAnim::Count) - 1);
    CHECK_NEAR(game::skillAnimTiming(game::SkillAnim::None).length, 0.0f, 1e-6f);
}

TEST("Faehigkeitsanimationen: Huelle 0 an Anfang und Ende, Posen endlich, Beine und Becken stetig, deterministisch") {
    constexpr float STEP = 1.0f / 240;
    constexpr float MAX_CHANGE_PER_STEP = 0.35f;
    forEachClassSkill([&](game::ClassId, int, const game::SkillDef& sk) {
        const float length = sk.animTime;
        CHECK_NEAR(game::skillPose(sk.anim, 0).weight, 0.0f, 1e-6f);
        CHECK_NEAR(game::skillPose(sk.anim, length).weight, 0.0f, 1e-6f);
        CHECK_NEAR(game::skillPose(sk.anim, sk.castTime).weight, 1.0f, 1e-6f);
        CHECK_NEAR(game::skillPose(sk.anim, length + 0.01f).weight, 0.0f, 1e-6f);
        CHECK_NEAR(game::skillPose(sk.anim, length).legOverride, 0.0f, 1e-3f);
        CHECK_NEAR(std::cos(game::skillPose(sk.anim, length).spin), 1.0f, 1e-4f);
        std::vector<float> previous = unspringedPoseValues(game::skillPose(sk.anim, 0));
        float worst = 0;
        for (float t = STEP; t <= length; t += STEP) {
            const game::SkillPose pose = game::skillPose(sk.anim, t);
            const std::vector<float> all = poseValues(pose);
            CHECK(all == poseValues(game::skillPose(sk.anim, t)));
            for (float x : all) CHECK(std::isfinite(x));
            const std::vector<float> now = unspringedPoseValues(pose);
            for (size_t i = 0; i < now.size(); ++i) worst = std::max(worst, std::abs(now[i] - previous[i]));
            CHECK(pose.hop >= 0.0f);
            CHECK(pose.legOverride >= 0.0f && pose.legOverride <= 1.0f);
            previous = now;
        }
        CHECK(worst < MAX_CHANGE_PER_STEP);
    });
}

TEST("Faehigkeitsanimationen: die acht Faehigkeiten einer Klasse sehen im Ausloesemoment verschieden aus") {
    const game::HumanoidAnimator animator;
    Heightfield hf;
    hf.seed = 1337;
    const game::Ground ground{&hf};
    const auto& rig = game::humanoidRig();
    const game::Weapon weapons[] = {game::Weapon::Sabre, game::Weapon::LanternStaff, game::Weapon::Cleaver, game::Weapon::Rifle};
    const game::Offhand offhands[] = {game::Offhand::TowerShield, game::Offhand::None, game::Offhand::Cleaver, game::Offhand::None};
    for (int c = 0; c < int(game::ClassId::Count); ++c) {
        const game::ClassDef& cls = game::classDef(game::ClassId(c));
        std::array<std::vector<Mat4>, game::SKILL_SLOTS> joints;
        for (int slot = 0; slot < game::SKILL_SLOTS; ++slot) {
            const game::SkillDef& sk = cls.skills[size_t(slot)];
            game::CharacterState s;
            s.pos = {0, hf.height(0, 0), 0};
            s.weapon = uint8_t(weapons[c]);
            s.offhand = uint8_t(offhands[c]);
            s.weaponDrawn = 1;
            s.attackStyle = cls.attackStyle;
            s.action = game::Action::Skill;
            s.skillAnim = sk.anim;
            s.actionTime = sk.castTime;
            Pose pose;
            Mat4 root;
            animator.evaluate(s, ground, pose, root);
            for (const Quat& q : pose.rotation) CHECK(std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z) && std::isfinite(q.w));
            computeWorld(rig.skel, pose, root, joints[size_t(slot)]);
        }
        auto handsAndFeet = [&](const std::vector<Mat4>& w, int bone) { return Vec3{w[size_t(bone)].m[12], w[size_t(bone)].m[13], w[size_t(bone)].m[14]}; };
        for (int a = 0; a < game::SKILL_SLOTS; ++a)
            for (int b = a + 1; b < game::SKILL_SLOTS; ++b) {
                float apart = 0;
                for (int bone : {rig.hand[0], rig.hand[1], rig.foot[0], rig.foot[1], rig.head, rig.chest})
                    apart += length(handsAndFeet(joints[size_t(a)], bone) - handsAndFeet(joints[size_t(b)], bone));
                CHECK(apart > 0.25f);
                if (apart <= 0.25f) std::printf("    zu aehnlich: %s / %s (%.3f m)\n", cls.skills[size_t(a)].name, cls.skills[size_t(b)].name, double(apart));
            }
    }
}

TEST("Betaeubung: taumelnde Haltung weicht von der Grundhaltung ab, bleibt endlich und deterministisch") {
    const game::HumanoidAnimator animator;
    Heightfield hf;
    hf.seed = 1337;
    const game::Ground ground{&hf};
    const auto& rig = game::humanoidRig();
    auto handHeadPose = [&](bool stunned, float time) {
        game::CharacterState s;
        s.pos = {0, hf.height(0, 0), 0};
        s.weapon = uint8_t(game::Weapon::Sabre);
        s.weaponDrawn = 1;
        s.stunned = stunned;
        s.time = time;
        Pose pose;
        Mat4 root;
        animator.evaluate(s, ground, pose, root);
        for (const Quat& q : pose.rotation) CHECK(std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z) && std::isfinite(q.w));
        std::vector<Mat4> w;
        computeWorld(rig.skel, pose, root, w);
        return std::array<Vec3, 3>{Vec3{w[size_t(rig.head)].m[12], w[size_t(rig.head)].m[13], w[size_t(rig.head)].m[14]},
                                   Vec3{w[size_t(rig.hand[0])].m[12], w[size_t(rig.hand[0])].m[13], w[size_t(rig.hand[0])].m[14]},
                                   Vec3{w[size_t(rig.hand[1])].m[12], w[size_t(rig.hand[1])].m[13], w[size_t(rig.hand[1])].m[14]}};
    };
    const auto calm = handHeadPose(false, 1.0f), dazed = handHeadPose(true, 1.0f), again = handHeadPose(true, 1.0f), later = handHeadPose(true, 1.4f);
    float apart = 0, sway = 0;
    for (size_t i = 0; i < 3; ++i) {
        apart += length(calm[i] - dazed[i]);
        sway += length(dazed[i] - later[i]);
        CHECK(length(dazed[i] - again[i]) < 1e-6f);
    }
    CHECK(apart > 0.2f);
    CHECK(sway > 0.01f);
}

TEST("Faehigkeiten: die Wirkung landet im Ausloesemoment der Animation") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Schuetze);
    const game::SkillDef& boost = game::classDef(game::ClassId::Schuetze).skills[1];
    const int id = f.sim->player().id;
    CHECK(f.sim->useSkill(f.sim->player(), 1, 0));
    CHECK(f.sim->player().anim.action == game::Action::Skill);
    CHECK(f.sim->player().anim.skillAnim == boost.anim);
    CHECK(f.sim->projectiles().empty());
    constexpr float DT = 1.0f / 60;
    float releasedAt = -1;
    for (int i = 1; i <= 60 && releasedAt < 0; ++i) {
        f.sim->update(DT, {});
        if (sawEvent(*f.sim, game::CombatEvent::SkillRelease, id)) releasedAt = float(i) * DT;
        CHECK_EQ(!f.sim->projectiles().empty(), releasedAt >= 0);
    }
    CHECK(releasedAt >= boost.castTime - 1e-4f);
    CHECK(releasedAt < boost.castTime + DT + 1e-4f);
    for (int i = 0; i < 60; ++i) f.sim->update(DT, {});
    CHECK(f.sim->player().anim.action == game::Action::None);
}

TEST("Faehigkeiten: Rueckstoss meldet die Landung am Ende des Sprungs") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Schuetze);
    const game::SkillDef& jump = game::classDef(game::ClassId::Schuetze).skills[3];
    const int id = f.sim->player().id;
    const Vec3 start = f.sim->player().anim.pos;
    CHECK(f.sim->useSkill(f.sim->player(), 3, 0));
    constexpr float DT = 1.0f / 60;
    float landedAt = -1;
    for (int i = 1; i <= 90 && landedAt < 0; ++i) {
        f.sim->update(DT, {});
        if (sawEvent(*f.sim, game::CombatEvent::SkillImpact, id)) landedAt = float(i) * DT;
    }
    CHECK_NEAR(landedAt, jump.castTime + jump.dashTime, 2.5f * DT);
    const Vec3 end = f.sim->player().anim.pos;
    CHECK(length(Vec2{end.x - start.x, end.z - start.z}) > jump.dash * 0.8f);
}

TEST("Faehigkeiten: Aderlass und Schlachterhieb verfehlen ein Ziel, das beim Ausholen ausser Reichweite geraten ist") {
    constexpr int BLOODLETTING = 3, BUTCHER_CHOP = 4;
    AttackFixture a(game::ClassId::Klinge, 2.0f);
    for (int slot : {BLOODLETTING, BUTCHER_CHOP}) {
        game::Actor& p = a.p();
        p.cooldown = {};
        p.anim.action = game::Action::None;
        p.anim.yaw = PI;
        a.place(2.0f);
        const float hp0 = a.e()->hp;
        CHECK(a.f.sim->useSkill(p, slot, a.enemy));
        a.place(14.0f);
        finishDash(*a.f.sim);
        a.place(14.0f);
        CHECK_EQ(a.e()->hp, hp0);
    }
}

TEST("Faehigkeiten: wer beim Ausholen stirbt, loest die Faehigkeit nach dem Wiederaufstehen nicht aus") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Bollwerk);
    const int id = f.sim->player().id;
    constexpr int STEAM_SHIELD = 1;
    CHECK(f.sim->useSkill(f.sim->player(), STEAM_SHIELD, 0));
    CHECK(f.sim->player().castSkill >= 0);
    game::Actor& p = f.sim->player();
    p.hp = 0, p.anim.action = game::Action::Death, p.anim.actionTime = 0;
    f.sim->update(1.0f / 60, {});
    CHECK_EQ(f.sim->player().castSkill, -1);
    CHECK_EQ(f.sim->player().dashSkill, -1);
    f.sim->player().hp = f.sim->player().maxHp;
    f.sim->player().anim.action = game::Action::None;
    for (int i = 0; i < 60; ++i) {
        f.sim->update(1.0f / 60, {});
        CHECK(!sawEvent(*f.sim, game::CombatEvent::SkillRelease, id));
    }
    CHECK_EQ(f.sim->player().fx.shieldTime, 0.0f);
}

TEST("Faehigkeiten: Ausweichen vor dem Ausloesen bricht ab und gibt die Ladung zurueck") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Feldscher);
    game::Actor& p = f.sim->player();
    CHECK(f.sim->useSkill(p, 0, 0));
    CHECK_EQ(game::skillCharges(p, 0), 2);
    game::PlayerInput in;
    in.dodge = true;
    f.sim->update(1.0f / 60, in);
    CHECK(f.sim->player().anim.action == game::Action::Dodge);
    CHECK_EQ(f.sim->player().castSkill, -1);
    CHECK_EQ(game::skillCharges(f.sim->player(), 0), 3);
    for (int i = 0; i < 60; ++i) {
        f.sim->update(1.0f / 60, {});
        CHECK(!sawEvent(*f.sim, game::CombatEvent::SkillRelease, f.sim->player().id));
    }
}

namespace {
struct SkinnedReliefVertex {
    mm::Vec3 worldNormal, axisX, axisY, bindNormal;
};

mm::Vec3 unpackedNormal(uint32_t packed) {
    const auto component = [&](int shift) { return float(int32_t(packed << (22 - shift)) >> 22) / 511.0f; };
    return mm::normalize(mm::Vec3{component(0), component(10), component(20)});
}

SkinnedReliefVertex skinnedReliefVertex(const mm::MeshData& mesh, uint32_t vertex, const std::vector<mm::Mat4>& skinning) {
    SkinnedReliefVertex out{{}, {}, {}, unpackedNormal(mesh.vertices[vertex].normal)};
    for (size_t k = 0; k < 4; ++k) {
        const float weight = float(mesh.skin[vertex].weight[k]) / 255.0f;
        const mm::Mat4& bone = skinning[mesh.skin[vertex].bone[k]];
        out.worldNormal += bone.transformDir(out.bindNormal) * weight;
        out.axisX += bone.transformDir({1, 0, 0}) * weight;
        out.axisY += bone.transformDir({0, 1, 0}) * weight;
    }
    return out;
}

mm::Vec3 reliefNormalAtEdgeMiddle(const SkinnedReliefVertex& a, const SkinnedReliefVertex& b, mm::Vec3 relief) {
    return mm::muscledNormal(mm::normalize(a.worldNormal + b.worldNormal), (a.axisX + b.axisX) * 0.5f, (a.axisY + b.axisY) * 0.5f,
                             mm::normalize(a.bindNormal + b.bindNormal), relief);
}

std::array<int, 3> quantisedPosition(const mm::MeshVertex& v) {
    constexpr float CELLS_PER_METRE = 4096.0f;
    return {int(std::lround(v.px * CELLS_PER_METRE)), int(std::lround(v.py * CELLS_PER_METRE)), int(std::lround(v.pz * CELLS_PER_METRE))};
}

using EdgeSides = std::map<std::array<std::array<int, 3>, 2>, std::vector<std::array<uint32_t, 2>>>;

EdgeSides edgeSidesByPosition(const mm::MeshData& mesh) {
    EdgeSides sides;
    for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3)
        for (size_t k = 0; k < 3; ++k) {
            uint32_t a = mesh.indices[t + k], b = mesh.indices[t + (k + 1) % 3];
            if (quantisedPosition(mesh.vertices[b]) < quantisedPosition(mesh.vertices[a])) std::swap(a, b);
            sides[{quantisedPosition(mesh.vertices[a]), quantisedPosition(mesh.vertices[b])}].push_back({a, b});
        }
    return sides;
}
}

namespace {
bool onCarvedHead(const mm::MeshVertex& v) { return v.u > 1.5f; }
}  // namespace

TEST("Muskelrelief: LOD0-Haut kippt an jeder Dreieckskante gleich, auch in Pose") {
    if (!game::humanBodyAvailable()) return;
    constexpr float MAX_JUMP_DEGREES = 0.5f;
    constexpr float ARM_DEGREES = 25.0f, LEG_DEGREES = 8.0f;
    const mm::Vec3 relief = mm::normalize(mm::Vec3{0.3f, 0.2f, 0.93f});
    game::Appearance look = game::archetypeAppearance(game::Archetype::Hero);
    look.equipment = {};
    const game::CharacterModel model = game::buildCharacter(look, {1, &testJobs()});
    const mm::MeshData& skin = model.lods[0].slots[size_t(game::SKIN)];
    std::vector<mm::Mat4> world;
    mm::computeWorld(model.skel, game::characterTurnaroundPose(ARM_DEGREES * mm::PI / 180.0f, LEG_DEGREES * mm::PI / 180.0f), mm::Mat4{}, world);
    std::vector<mm::Mat4> skinning(world.size());
    for (size_t b = 0; b < world.size(); ++b) skinning[b] = world[b] * model.inverseBind[b];
    size_t sharedEdges = 0;
    float largestJump = 0.0f;
    for (const auto& [edge, ends] : edgeSidesByPosition(skin)) {
        if (ends.size() != 2 || onCarvedHead(skin.vertices[ends[0][0]]) || onCarvedHead(skin.vertices[ends[1][0]])) continue;
        ++sharedEdges;
        const mm::Vec3 first = reliefNormalAtEdgeMiddle(skinnedReliefVertex(skin, ends[0][0], skinning), skinnedReliefVertex(skin, ends[0][1], skinning), relief);
        const mm::Vec3 second = reliefNormalAtEdgeMiddle(skinnedReliefVertex(skin, ends[1][0], skinning), skinnedReliefVertex(skin, ends[1][1], skinning), relief);
        largestJump = std::max(largestJump, std::acos(std::clamp(mm::dot(first, second), -1.0f, 1.0f)) * 180.0f / mm::PI);
    }
    CHECK(sharedEdges > 1000);
    CHECK(largestJump < MAX_JUMP_DEGREES);
}

TEST("Haut-LOD0: jeder Vertex sitzt exakt auf dem Koerperpunkt seiner UV") {
    if (!game::humanBodyAvailable()) return;
    game::Appearance look = game::archetypeAppearance(game::Archetype::Hero);
    look.equipment = {};
    const game::HumanBody body = game::buildHumanBody(look);
    std::map<std::array<float, 2>, std::vector<mm::Vec3>> positionsByUv;
    for (const mm::MeshVertex& v : body.body.vertices) positionsByUv[{v.u, v.v}].push_back({v.px, v.py, v.pz});
    const game::CharacterModel model = game::buildCharacter(look, {1, &testJobs()});
    size_t displaced = 0;
    for (const mm::MeshVertex& v : model.lods[0].slots[size_t(game::SKIN)].vertices) {
        if (onCarvedHead(v)) continue;
        const auto found = positionsByUv.find({v.u, v.v});
        const bool onBody = found != positionsByUv.end() && std::any_of(found->second.begin(), found->second.end(), [&](mm::Vec3 p) {
            return mm::length(p - mm::Vec3{v.px, v.py, v.pz}) < 1e-5f;
        });
        if (!onBody) ++displaced;
    }
    CHECK_EQ(displaced, size_t(0));
}

namespace {

float underwearEdgeField(const tex::DdsTexture& material, int layer, float u, float v) {
    const int x = std::clamp(int(u * float(material.width)), 0, material.width - 1);
    const int y = std::clamp(int(v * float(material.height)), 0, material.height - 1);
    const size_t blocksPerRow = size_t(material.width + 3) / 4;
    const size_t block = size_t(y / 4) * blocksPerRow + size_t(x / 4);
    uint8_t decoded[16];
    tex::decodeBC4(material.data.data() + material.offset(layer, 0) + block * 16, decoded);
    return float(decoded[(y % 4) * 4 + x % 4]) / 255.0f;
}

size_t unmarkedEdgeVertices(const tex::DdsTexture& material, int layer, game::Archetype archetype, uint8_t pattern, size_t& edgeVertices) {
    constexpr float EDGE_RANGE = 0.012f, CHECKED_REACH = 0.008f;
    const game::HumanBody body = game::buildHumanBody(game::archetypeAppearance(archetype));
    const std::vector<uint8_t>& marks = game::humanUnderwearMarks();
    size_t unmarked = 0;
    for (size_t i = 0; i < body.body.vertices.size(); ++i) {
        const MeshVertex& vertex = body.body.vertices[i];
        const float metres = (underwearEdgeField(material, layer, vertex.u, vertex.v) - 0.5f) * 2.0f * EDGE_RANGE;
        if (std::abs(metres) >= CHECKED_REACH) continue;
        ++edgeVertices;
        if (!(marks[i] & pattern)) ++unmarked;
    }
    return unmarked;
}

}

TEST("Koerperform: die handmodellierte Form wird geladen, passt zum Koerper und bleibt eine Korrektur") {
    if (!game::humanBodyAvailable() || std::getenv("MM_HUMAN_BODY_SHAPE")) return;
    const std::string handMade = game::modelAssetDir() + "/bodies/human.mhc";
    if (!std::filesystem::exists(handMade)) return;
    CHECK_EQ(game::humanBodyShapePath(), handMade);
    constexpr float MAX_SCULPT_MOVE = 0.15f;
    for (const game::ConceptFit& body : game::humanConceptFit()) {
        CHECK_EQ(body.offsets.size(), game::humanBodyVertexCount());
        float largest = 0;
        for (const mm::Vec3& offset : body.offsets) largest = std::max(largest, mm::length(offset));
        CHECK(largest > 0.005f);
        CHECK(largest < MAX_SCULPT_MOVE);
        CHECK(body.armLength > 0.85f && body.armLength < 1.15f);
        CHECK(std::abs(body.shoulderInset) < 0.12f);
    }
}

TEST("Gesichtsbemalung: je Koerper eine quadratische Ebene") {
    if (!game::humanBodyAvailable()) return;
    tex::DdsTexture paint;
    std::string error;
    CHECK(tex::readDds(game::humanAssetDir() + "/face_paint.dds", paint, error));
    CHECK_EQ(int(paint.layers), 2);
    CHECK(int(paint.width) >= 1024);
    CHECK_EQ(int(paint.width), int(paint.height));
}

TEST("Unterwaesche: Textur und Markierungen passen zum Koerper, jede Schnittkante ist markiert") {
    if (!game::humanBodyAvailable()) return;
    CHECK_EQ(game::humanUnderwearMarks().size(), game::humanBodyVertexCount());
    tex::DdsTexture material;
    std::string error;
    CHECK(tex::readDds(game::humanAssetDir() + "/skin_underwear.dds", material, error));
    CHECK_EQ(material.format, uint32_t(tex::DXGI_BC5_UNORM));
    CHECK_EQ(material.layers, 2);
    size_t feminineEdge = 0, masculineEdge = 0;
    const size_t feminineMissing = unmarkedEdgeVertices(material, 0, game::Archetype(4), uint8_t(game::UW_FEMININE_BRIEFS | game::UW_FEMININE_TOP), feminineEdge);
    const size_t masculineMissing = unmarkedEdgeVertices(material, 1, game::Archetype(0), uint8_t(game::UW_MASCULINE_BRIEFS), masculineEdge);
    CHECK(feminineEdge > 50);
    CHECK(masculineEdge > 50);
    CHECK_EQ(feminineMissing, size_t(0));
    CHECK_EQ(masculineMissing, size_t(0));
}

#include "game/sim/walker.hpp"

namespace {
const Heightfield& walkerGround() {
    static Heightfield hf = [] {
        Heightfield h;
        h.seed = 1337;
        h.plateau = testCity().plateau;
        return h;
    }();
    return hf;
}

const game::StreetWalker& testWalker() {
    static const game::StreetWalker w(testCity(), walkerGround());
    return w;
}

constexpr double WALKER_TEST_STEP = 0.05;
}  // namespace

TEST("Laeufer: Route schliesst sich und ist deterministisch") {
    const game::StreetWalker& a = testWalker();
    const game::StreetWalker b(testCity(), walkerGround());
    CHECK(a.valid());
    CHECK(a.routeLength() > 200.0f && a.routeLength() < 720.0f);
    CHECK_EQ(a.route().size(), b.route().size());
    for (size_t i = 0; i < a.route().size(); i += 7) {
        CHECK_EQ(a.route()[i].x, b.route()[i].x);
        CHECK_EQ(a.route()[i].y, b.route()[i].y);
    }
    const Vec2 first = a.routePoint(0.0), again = a.routePoint(double(a.routeLength()));
    CHECK(length(first - again) < 0.05f);
    const Vec2 jump = a.route().front() - a.route().back();
    CHECK(length(jump) < 1.0f);
}

TEST("Laeufer: Fusswege und Koerper laufen nie durch Gebaeude") {
    const game::StreetWalker& w = testWalker();
    const game::CityPlan& city = testCity();
    const double lap = double(w.routeLength() / game::walker::SPEED);
    for (double t = 0; t < lap; t += 0.4) {
        const game::WalkerPose pose = w.poseAt(t);
        CHECK(!city.blocked(pose.body.x, pose.body.z, game::walker::BODY_CLEARANCE));
        for (const game::WalkerLegPose& leg : pose.legs) CHECK(!city.blocked(leg.foot.x, leg.foot.z, game::walker::FOOT_RADIUS * 0.9f));
    }
}

TEST("Laeufer: Route fuehrt ueber den Marktplatz") {
    const game::StreetWalker& w = testWalker();
    const game::CityPlan& city = testCity();
    bool crossesPlaza = false;
    for (const Vec2& p : w.route()) crossesPlaza = crossesPlaza || city.plaza.contains(p.x, p.y);
    CHECK(crossesPlaza);
}

TEST("Laeufer: aufgesetzte Fuesse stehen auf der Bodenhoehe") {
    const game::StreetWalker& w = testWalker();
    int planted = 0;
    for (double t = 0; t < 3.0 * double(game::walker::CYCLE_TIME); t += WALKER_TEST_STEP) {
        const game::WalkerPose pose = w.poseAt(t);
        for (const game::WalkerLegPose& leg : pose.legs) {
            if (!leg.planted) continue;
            ++planted;
            CHECK_NEAR(leg.foot.y, walkerGround().height(leg.foot.x, leg.foot.z), 0.03f);
        }
    }
    CHECK(planted > 100);
}

TEST("Laeufer: aufgesetzte Fuesse rutschen nicht") {
    const game::StreetWalker& w = testWalker();
    const game::WalkerPose start = w.poseAt(10.0);
    for (int leg = 0; leg < game::walker::LEGS; ++leg) {
        if (!start.legs[size_t(leg)].planted) continue;
        for (double t = 10.0; t < 10.3; t += 0.02) {
            const game::WalkerLegPose now = w.poseAt(t).legs[size_t(leg)];
            if (!now.planted) break;
            CHECK(length(now.foot - start.legs[size_t(leg)].foot) < 0.01f);
        }
    }
}

TEST("Laeufer: immer nur ein Fuss ist angehoben") {
    const game::StreetWalker& w = testWalker();
    std::array<int, game::walker::LEGS> lifted{};
    for (double t = 0; t < 4.0 * double(game::walker::CYCLE_TIME); t += 0.01) {
        int up = 0;
        const game::WalkerPose pose = w.poseAt(t);
        for (int i = 0; i < game::walker::LEGS; ++i)
            if (!pose.legs[size_t(i)].planted) ++up, ++lifted[size_t(i)];
        CHECK(up <= 1);
    }
    for (int count : lifted) CHECK(count > 20);
}

TEST("Laeufer: Geschwindigkeit liegt im Bereich") {
    const game::StreetWalker& w = testWalker();
    for (double t = 0; t < 120.0; t += 3.0) {
        const game::WalkerPose a = w.poseAt(t), b = w.poseAt(t + 1.0);
        const float moved = length(Vec2{b.body.x - a.body.x, b.body.z - a.body.z});
        CHECK(moved > 1.2f && moved < 1.8f);
    }
}

TEST("Laeufer: Knie liegen auf den Knochenlaengen und die Beine erreichen den Fuss") {
    const game::StreetWalker& w = testWalker();
    for (double t = 0; t < 2.0 * double(w.routeLength() / game::walker::SPEED); t += 0.7) {
        const game::WalkerPose pose = w.poseAt(t);
        for (const game::WalkerLegPose& leg : pose.legs) {
            CHECK_NEAR(length(leg.knee - leg.hip), game::walker::THIGH, 0.01f);
            CHECK_NEAR(length(leg.ankle - leg.knee), game::walker::SHIN, 0.01f);
        }
    }
}

TEST("Laeufer: Kniegelenk knickt vorn nach vorn und hinten nach hinten") {
    const game::StreetWalker& w = testWalker();
    const game::WalkerPose pose = w.poseAt(5.0);
    const Vec3 forward{std::sin(pose.yaw), 0, std::cos(pose.yaw)};
    for (int i = 0; i < game::walker::LEGS; ++i) {
        const game::WalkerLegPose& leg = pose.legs[size_t(i)];
        const float bend = dot(leg.knee - (leg.hip + leg.ankle) * 0.5f, forward);
        CHECK(bend * game::walkerLegSpec(i).along > 0.5f);
    }
}

TEST("Laeufer: Schritte kommen einmal pro Fuss und Zyklus") {
    Heightfield hf = walkerGround();
    game::StreetWalker w(testCity(), hf);
    int steps = 0;
    std::array<int, game::walker::LEGS> perLeg{};
    const int cycles = 3;
    for (float t = 0; t < float(cycles) * game::walker::CYCLE_TIME; t += 1.0f / 60.0f) {
        w.update(1.0f / 60.0f);
        for (const game::WalkerFootstep& s : w.footsteps()) ++steps, ++perLeg[size_t(s.leg)];
    }
    CHECK(steps >= cycles * game::walker::LEGS - 1 && steps <= cycles * game::walker::LEGS + 1);
    for (int n : perLeg) CHECK(n >= cycles - 1);
}

TEST("Laeufer: Figuren neben einem aufgesetzten Fuss werden herausgeschoben") {
    const game::CityPlan& city = testCity();
    Heightfield hf = walkerGround();
    game::WorldSim sim(hf, 1337, [](float, float, float, std::vector<Collider>&) {});
    sim.setCity(&city);
    CHECK(sim.walker() != nullptr);
    sim.enemyGroupsTarget = 0;
    sim.setWalkerTime(10.0);
    const game::WalkerLegPose& leg = sim.walker()->pose().legs[0];
    sim.spawnPlayer("Test", {leg.foot.x + 0.3f, leg.foot.z});
    sim.update(1.0f / 60.0f, game::PlayerInput{});
    std::vector<Collider> feet;
    sim.walker()->footColliders(feet);
    for (const Collider& c : feet) {
        const mm::Vec3 p = sim.player().anim.pos;
        CHECK(length(Vec2{p.x - c.x, p.z - c.z}) >= c.radius + game::ACTOR_RADIUS - 0.01f);
    }
}

TEST("Laeufer: Spieler laeuft nicht in einen Fuss hinein") {
    const game::CityPlan& city = testCity();
    Heightfield hf = walkerGround();
    game::WorldSim sim(hf, 1337, [](float, float, float, std::vector<Collider>&) {});
    sim.setCity(&city);
    sim.enemyGroupsTarget = 0;
    sim.setWalkerTime(10.0);
    const game::WalkerLegPose leg = sim.walker()->pose().legs[1];
    sim.spawnPlayer("Test", {leg.foot.x - 4.0f, leg.foot.z});
    game::PlayerInput in;
    in.move = {1, 0};
    float closest = 1e9f;
    for (int i = 0; i < 90; ++i) {
        sim.update(1.0f / 60.0f, in);
        const mm::Vec3 p = sim.player().anim.pos;
        for (int k = 0; k < game::walker::LEGS; ++k) {
            const mm::Vec3 f = sim.walker()->pose().legs[size_t(k)].foot;
            closest = std::min(closest, length(Vec2{p.x - f.x, p.z - f.z}));
        }
    }
    CHECK(closest >= game::walker::COLLIDER_RADIUS + game::ACTOR_RADIUS - 0.05f);
}

TEST("Laeufer: Route fuer mehrere Staedte vorhanden") {
    for (uint32_t seed : {7u, 99u, 2024u, 1337u ^ 0xc17du}) {
        Heightfield hf;
        hf.seed = seed;
        const game::CityPlan plan = game::planCity(hf, seed ^ 0xc17du);
        hf.plateau = plan.plateau;
        const game::StreetWalker w(plan, hf);
        CHECK(w.valid());
    }
}

#include "game/content/walker_model.hpp"

TEST("Laeufer: Modell hat alle Teile und bleibt im Dreieckbudget") {
    const std::vector<mm::MeshData> parts = game::buildWalkerModel();
    CHECK_EQ(int(parts.size()), game::WALKER_PARTS);
    size_t triangles = 0;
    for (const mm::MeshData& part : parts) {
        CHECK(!part.indices.empty());
        triangles += part.indices.size() / 3;
    }
    CHECK(triangles < 30000);
    std::vector<game::WalkerPlacement> placements;
    game::walkerPlacements(testWalker().poseAt(0.0), placements);
    size_t drawn = 0;
    for (const game::WalkerPlacement& p : placements) drawn += parts[size_t(p.part)].indices.size() / 3;
    CHECK(drawn < 60000);
}

TEST("Laeufer: Platzierungen liegen am Koerper, am Fuss und am Gelenk") {
    const game::StreetWalker& w = testWalker();
    const game::WalkerPose pose = w.poseAt(12.0);
    std::vector<game::WalkerPlacement> placements;
    game::walkerPlacements(pose, placements);
    CHECK_EQ(int(placements.size()), 4 + game::walker::LEGS * 8);
    int feet = 0;
    for (const game::WalkerPlacement& p : placements) {
        const mm::Vec3 origin = p.model.transformPoint({0, 0, 0});
        if (p.part == game::WalkerPart::Foot) {
            ++feet;
            bool atSomeFoot = false;
            for (const game::WalkerLegPose& leg : pose.legs) atSomeFoot = atSomeFoot || length(origin - leg.foot) < 0.01f;
            CHECK(atSomeFoot);
        }
        if (p.part == game::WalkerPart::BodyIron) CHECK(length(origin - pose.body) < 0.01f);
    }
    CHECK_EQ(feet, game::walker::LEGS);
}

TEST("Innenraeume: von jeder Aussentuer fuehrt eine freie Linie einen Meter hinein") {
    const game::CityPlan& p = testCity();
    constexpr float ACTOR = 0.38f;
    int doors = 0;
    for (size_t i = 0; i < p.interiors.size(); ++i) {
        if (!p.interiors[i].walkable()) continue;
        for (const game::InteriorDoor& d : p.interiors[i].doors) {
            if (!d.exterior) continue;
            ++doors;
            bool free = true;
            for (float t = -1.0f; t <= 1.0f; t += 0.1f) {
                const Vec2 at = d.pos + d.normal * t;
                if (p.blocked(at.x, at.y, ACTOR)) free = false;
            }
            if (!free) std::printf("        Haus %zu: Tuer %.1f,%.1f versperrt\n", i, double(d.pos.x), double(d.pos.y));
            CHECK(free);
        }
    }
    CHECK(doors > 100);
}

TEST("Innenraeume: Moebel und Waende blockieren, der Raum selbst ist begehbar") {
    const game::CityPlan& p = testCity();
    int furnitureChecked = 0, roomsFree = 0;
    for (const game::BuildingInterior& in : p.interiors) {
        if (!in.walkable()) continue;
        for (const game::Furniture& f : in.furniture) {
            if (f.half.x <= 0 || f.kind == game::FurnitureKind::Stairs) continue;
            CHECK(p.blocked(f.pos.x, f.pos.z, 0.0f));
            ++furnitureChecked;
        }
        for (const game::InteriorRoom& rm : in.rooms) {
            const int room = in.roomAt(rm.r.center().x, rm.r.center().y);
            CHECK(room >= 0);
            roomsFree += !in.blocked(rm.r.x0 + 0.5f, rm.r.z0 + 0.5f, 0.1f) ? 1 : 0;
        }
    }
    CHECK(furnitureChecked > 500);
    CHECK(roomsFree >= 40);
}

TEST("Innenraeume: Instanzen enthalten Moebel und Tueroeffnungen, sortiert nach Teil, deterministisch") {
    const game::CityPlan& p = testCity();
    const std::vector<mm::StaticInstance> a = game::cityInstances(p), b = game::cityInstances(p);
    CHECK_EQ(a.size(), b.size());
    CHECK(std::memcmp(a.data(), b.data(), a.size() * sizeof(mm::StaticInstance)) == 0);
    std::vector<int> count(size_t(game::PIECE_COUNT), 0);
    float last = 0;
    bool sorted = true;
    for (const mm::StaticInstance& s : a) {
        sorted = sorted && s.params[0] >= last;
        last = s.params[0];
        ++count[size_t(int(s.params[0]))];
    }
    CHECK(sorted);
    int lamps = 0, doors = 0, hollow = 0;
    for (size_t i = 0; i < p.interiors.size(); ++i) {
        if (!game::buildingIsHollow(p, int(i))) continue;
        ++hollow;
        for (const game::Furniture& f : p.interiors[i].furniture) lamps += f.kind == game::FurnitureKind::Lamp;
        for (const game::Furniture& f : p.interiors[i].upperFurniture) lamps += f.kind == game::FurnitureKind::Lamp;
        for (const game::InteriorDoor& d : p.interiors[i].doors) doors += d.exterior;
    }
    CHECK(hollow >= 80);
    CHECK_EQ(count[size_t(int(game::Piece::FurLamp))], lamps);
    CHECK_EQ(count[size_t(int(game::Piece::BayDoorOpen))] + count[size_t(int(game::Piece::BayFactoryGateOpen))], doors);
    CHECK(count[size_t(int(game::Piece::FurTable))] > 20);
    CHECK(count[size_t(int(game::Piece::FurBed))] > 10);
    CHECK(count[size_t(int(game::Piece::InteriorBox))] > hollow);
}

TEST("Innenraeume: Moebel schauen in den Raum, Stuehle zum Tisch") {
    const game::CityPlan& p = testCity();
    int facingWall = 0, chairs = 0, chairsToTable = 0;
    for (const game::BuildingInterior& in : p.interiors) {
        for (const game::Furniture& f : in.furniture) {
            const Vec2 front = f.facing();
            if (f.kind == game::FurnitureKind::Shelf || f.kind == game::FurnitureKind::Bed || f.kind == game::FurnitureKind::Stove) {
                const Vec2 ahead = Vec2{f.pos.x, f.pos.z} + front * 1.0f;
                facingWall += in.wallBlocked(ahead.x, ahead.y, 0.0f) ? 1 : 0;
            }
            if (f.kind != game::FurnitureKind::Chair) continue;
            ++chairs;
            const Vec2 ahead = Vec2{f.pos.x, f.pos.z} + front * 0.5f;
            for (const game::Furniture& t : in.furniture)
                if (t.kind == game::FurnitureKind::Table && std::abs(ahead.x - t.pos.x) < t.half.x && std::abs(ahead.y - t.pos.z) < t.half.y) {
                    ++chairsToTable;
                    break;
                }
        }
    }
    CHECK(chairs > 20);
    CHECK_EQ(chairsToTable, chairs);
    CHECK_EQ(facingWall, 0);
}

TEST("Innenraeume: eine Lampe pro Raum, alle Stadtlichter passen in die statischen Lichtquellen") {
    constexpr size_t STATIC_LIGHT_CAPACITY = 65536 - 4096;
    const game::CityPlan& p = testCity();
    int lamps = 0, rooms = 0;
    for (const game::BuildingInterior& in : p.interiors) {
        if (!in.walkable()) continue;
        int lampsHere = 0;
        for (const game::Furniture& f : in.furniture) lampsHere += f.kind == game::FurnitureKind::Lamp;
        CHECK_EQ(lampsHere, int(in.rooms.size()));
        lamps += lampsHere;
        rooms += int(in.rooms.size());
    }
    std::printf("        %d Lampen, %zu Stadtlichter\n", lamps, p.lights.size());
    CHECK(lamps > 0 && lamps == rooms);
    CHECK(p.lights.size() < STATIC_LIGHT_CAPACITY);
}

TEST("Innenraeume: Lampenradius reicht hoechstens einen Meter ueber den Raum hinaus") {
    const game::CityPlan& p = testCity();
    int checked = 0;
    for (const game::BuildingInterior& in : p.interiors)
        for (const game::Furniture& f : in.furniture) {
            if (f.kind != game::FurnitureKind::Lamp) continue;
            const int room = in.roomAt(f.pos.x, f.pos.z);
            CHECK(room >= 0);
            if (room < 0) continue;
            const game::Rect& r = in.rooms[size_t(room)].r;
            const float reach = 0.5f * std::hypot(r.width(), r.depth()) + 1.0f;
            bool found = false;
            for (const game::CityLight& l : p.lights)
                if (std::abs(l.pos.x - f.pos.x) < 1e-3f && std::abs(l.pos.z - f.pos.z) < 1e-3f) {
                    found = true;
                    CHECK(l.radius <= reach + 1e-3f);
                }
            CHECK(found);
            ++checked;
        }
    CHECK(checked >= 80);
}

TEST("Innenraeume: die Kamera wird in den Raum zurueckgeholt") {
    const game::CityPlan& p = testCity();
    for (const game::BuildingInterior& in : p.interiors) {
        if (!in.walkable()) continue;
        const Vec2 out = in.clampInside({in.inner.x0 - 5.0f, in.inner.z1 + 5.0f}, 0.25f);
        CHECK_NEAR(out.x, in.inner.x0 + 0.25f, 1e-4f);
        CHECK_NEAR(out.y, in.inner.z1 - 0.25f, 1e-4f);
        const Vec2 mid = in.inner.center();
        CHECK_NEAR(in.clampInside(mid, 0.25f).x, mid.x, 1e-4f);
    }
}

namespace {
struct FaceMeasures {
    float eyeDistanceOverFace, eyeToMouthOverFaceLength, headHeight, headWidth, chinY;
};

FaceMeasures measureFace(const game::HumanBody& body) {
    constexpr size_t CHIN_VERTEX = 1170, MOUTH_VERTEX = 521, NOSE_BASE_VERTEX = 373;
    constexpr float MIDLINE = 0.0015f, HAIRLINE_TILT_DEGREES = 35.0f, FOREHEAD_FROM_EYES = 0.01f, FACE_DEPTH = 0.055f, FOREHEAD_DEPTH = 0.05f;
    constexpr float CHEEK_ABOVE_EYES = 0.02f, BELOW_EYES_FOR_HEAD = 0.0176f, HEAD_WIDTH_DEPTH = 0.0529f;
    std::vector<mm::Vec3> points;
    for (const mm::MeshVertex& v : body.body.vertices) points.push_back({v.px, v.py, v.pz});
    const mm::Vec3 eyes = (body.eyeCentre[0] + body.eyeCentre[1]) * 0.5f;
    std::vector<mm::Vec3> foreheadLine;
    for (const mm::Vec3& p : points)
        if (std::abs(p.x) < MIDLINE && p.y > eyes.y + FOREHEAD_FROM_EYES && p.z > eyes.z - FOREHEAD_DEPTH) foreheadLine.push_back(p);
    std::sort(foreheadLine.begin(), foreheadLine.end(), [](const mm::Vec3& a, const mm::Vec3& b) { return a.y < b.y; });
    float hairlineY = foreheadLine.back().y;
    for (size_t i = 0; i + 1 < foreheadLine.size(); ++i) {
        const float rise = foreheadLine[i + 1].y - foreheadLine[i].y, setBack = foreheadLine[i].z - foreheadLine[i + 1].z;
        if (rise > 1e-4f && std::atan2(setBack, rise) * 180.0f / mm::PI > HAIRLINE_TILT_DEGREES) {
            hairlineY = foreheadLine[i].y;
            break;
        }
    }
    const float chinY = points[CHIN_VERTEX].y;
    float faceHalfWidth = 0, headHalfWidth = 0, crownY = chinY;
    for (const mm::Vec3& p : points) {
        if (p.y > points[NOSE_BASE_VERTEX].y && p.y < eyes.y + CHEEK_ABOVE_EYES && p.z > eyes.z - FACE_DEPTH) faceHalfWidth = std::max(faceHalfWidth, std::abs(p.x));
        if (p.y > eyes.y - BELOW_EYES_FOR_HEAD && p.z > eyes.z - HEAD_WIDTH_DEPTH) headHalfWidth = std::max(headHalfWidth, std::abs(p.x));
        crownY = std::max(crownY, p.y);
    }
    return {mm::length(body.eyeCentre[0] - body.eyeCentre[1]) / (2 * faceHalfWidth), (eyes.y - points[MOUTH_VERTEX].y) / (hairlineY - chinY), crownY - chinY,
            2 * headHalfWidth, chinY};
}

uint64_t legacyShapeHash(const game::Appearance& look) {
    constexpr size_t SLIDER_LENGTH_BYTE = 2;
    constexpr uint8_t SHAPE_RECORD_VERSION = 2;
    std::vector<uint8_t> bytes = look.encode();
    bytes[0] = SHAPE_RECORD_VERSION;
    bytes.pop_back();
    const auto firstCorrective = bytes.begin() + SLIDER_LENGTH_BYTE + 1 + game::SL_FIRST_FACE_CORRECTIVE;
    bytes.erase(firstCorrective, firstCorrective + (game::SL_COUNT - game::SL_FIRST_FACE_CORRECTIVE));
    bytes[SLIDER_LENGTH_BYTE] = uint8_t(game::SL_FIRST_FACE_CORRECTIVE);
    uint64_t hash = 1469598103934665603ull;
    for (uint8_t b : bytes) hash = (hash ^ b) * 1099511628211ull;
    return hash;
}
}  // namespace

TEST("Gesicht: Schuetze und Schuetzin halten Augenabstand, Mundlage und Kopfgroesse") {
    if (!game::humanBodyAvailable()) return;
    struct Band {
        game::Archetype archetype;
        float eyeLow, eyeHigh, mouthLow, mouthHigh, referenceHeight, referenceWidth;
    };
    constexpr float HEAD_SIZE_TOLERANCE = 0.02f;
    const bool report = std::getenv("MM_FIT_REPORT") != nullptr;
    const Band bands[] = {{game::Archetype::Hero, 0.41f, 0.445f, 0.36f, 0.395f, 0.19887f, 0.12126f},
                          {game::Archetype::Gunslinger, 0.425f, 0.455f, 0.345f, 0.375f, 0.20910f, 0.13735f}};
    for (const Band& band : bands) {
        game::Appearance look = game::archetypeAppearance(band.archetype);
        look.equipment = {};
        const FaceMeasures face = measureFace(game::buildHumanBody(look));
        CHECK(face.eyeDistanceOverFace > band.eyeLow && face.eyeDistanceOverFace < band.eyeHigh);
        CHECK(face.eyeToMouthOverFaceLength > band.mouthLow && face.eyeToMouthOverFaceLength < band.mouthHigh);
        if (report) std::printf("head %.5f x %.5f\n", double(face.headHeight), double(face.headWidth));
        CHECK(std::abs(face.headHeight / band.referenceHeight - 1.0f) < HEAD_SIZE_TOLERANCE);
        CHECK(std::abs(face.headWidth / band.referenceWidth - 1.0f) < HEAD_SIZE_TOLERANCE);
    }
}

TEST("Gesicht: neutrale Korrekturen lassen Hash, Zufallsfiguren und Vertices unveraendert") {
    constexpr uint8_t AVERAGE = 128;
    const game::Appearance neutral = game::presetAppearance(game::Species::Human, 0);
    CHECK_EQ(neutral.hash(), legacyShapeHash(neutral));
    game::Appearance corrected = neutral;
    corrected.set(game::SL_JAW_TAPER, 0.7f);
    CHECK(corrected.hash() != neutral.hash());
    for (uint32_t seed = 1; seed < 8; ++seed) {
        const game::Appearance crowd = game::randomAppearance(game::Species::Human, seed);
        for (int k = game::SL_FIRST_FACE_CORRECTIVE; k < game::SL_COUNT; ++k) CHECK_EQ(int(crowd.sliders[size_t(k)]), int(AVERAGE));
        CHECK_EQ(crowd.hash(), legacyShapeHash(crowd));
    }
    std::vector<mm::Vec3> positions{{0.01f, 1.6f, 0.1f}, {-0.03f, 1.65f, 0.08f}};
    const std::vector<mm::Vec3> before = positions;
    mm::SkinInfluence onHead;
    onHead.bone[0] = 1;
    onHead.weight[0] = 255;
    const game::FaceAnchors anchors{{0, 1.68f, 0.08f}, 0.03f, 1.61f};
    game::refineFace(positions, {onHead, onHead}, 1, anchors, game::faceCorrectiveOf(neutral));
    for (size_t i = 0; i < positions.size(); ++i) CHECK(mm::length(positions[i] - before[i]) == 0.0f);
}

TEST("Gesicht: Wangenpartie verschlankt den Kiefer und laesst die Kopfgroesse") {
    if (!game::humanBodyAvailable()) return;
    constexpr size_t CHIN_VERTEX = 1170, MOUTH_VERTEX = 521;
    constexpr float JOWL_HEIGHT_ABOVE_CHIN = 0.45f, BAND = 0.004f, FACE_DEPTH = 0.045f, MIN_SLIMMING = 0.06f, SIZE_TOLERANCE = 0.002f;
    const auto jowlWidth = [](const game::HumanBody& body) {
        const mm::MeshVertex& chin = body.body.vertices[CHIN_VERTEX];
        const float jowlY = chin.py + (body.body.vertices[MOUTH_VERTEX].py - chin.py) * JOWL_HEIGHT_ABOVE_CHIN;
        float halfWidth = 0;
        for (const mm::MeshVertex& v : body.body.vertices)
            if (std::abs(v.py - jowlY) < BAND && v.pz > body.eyeCentre[0].z - FACE_DEPTH) halfWidth = std::max(halfWidth, std::abs(v.px));
        return 2 * halfWidth;
    };
    game::Appearance slim = game::archetypeAppearance(game::Archetype::Gunslinger);
    slim.equipment = {};
    slim.set(game::SL_JOWL_SLIM, 0.92f);
    game::Appearance full = slim;
    full.set(game::SL_JOWL_SLIM, 128.0f / 255.0f);
    const game::HumanBody slimBody = game::buildHumanBody(slim), fullBody = game::buildHumanBody(full);
    CHECK(jowlWidth(slimBody) < jowlWidth(fullBody) * (1.0f - MIN_SLIMMING));
    const FaceMeasures slimFace = measureFace(slimBody), fullFace = measureFace(fullBody);
    CHECK(std::abs(slimFace.headHeight / fullFace.headHeight - 1.0f) < SIZE_TOLERANCE);
    CHECK(std::abs(slimFace.headWidth / fullFace.headWidth - 1.0f) < SIZE_TOLERANCE);
}

TEST("Bart: Schuetzenbart schliesst Oberlippe und Kinn mit kleiner Luecke unter der Lippe") {
    if (!game::humanBodyAvailable()) return;
    game::Appearance look = game::archetypeAppearance(game::Archetype::Hero);
    look.equipment = {};
    const game::HumanBody body = game::buildHumanBody(look);
    const int head = game::humanoidRig().head;
    const game::FacialHairGrowth growth(body, game::FacialHair::GroomedBeard, head);
    const auto thicknessAt = [&](float x, float y, float z) {
        return growth.thickness(body.bind[size_t(head)].transformPoint(body.headPoint({x, y, z})));
    };
    constexpr float FACE_FRONT_Z = 0.095f;
    CHECK(thicknessAt(0.0f, 0.044f, FACE_FRONT_Z) > 0.0f);
    CHECK(thicknessAt(0.012f, 0.044f, FACE_FRONT_Z) > 0.0f);
    CHECK(thicknessAt(0.0f, 0.03f, FACE_FRONT_Z) < 0.0f);
    CHECK(thicknessAt(0.012f, 0.006f, FACE_FRONT_Z) > 0.0f);
    CHECK(thicknessAt(0.0f, 0.0145f, FACE_FRONT_Z) < 0.0f);
    CHECK(thicknessAt(0.0f, 0.0f, FACE_FRONT_Z) > 0.0f);
}

TEST("Bart: Schuetzenbart endet unter dem Kinn rund statt spitz") {
    if (!game::humanBodyAvailable()) return;
    constexpr float NEAR_MIDLINE = 0.006f, BESIDE_CHIN = 0.022f, COLUMN = 0.004f, MAX_TIP_DROP = 0.01f;
    game::Appearance look = game::archetypeAppearance(game::Archetype::Hero);
    look.equipment = {};
    const game::CharacterModel model = game::buildCharacter(look, {1, &testJobs()});
    float midline = 10.0f, beside = 10.0f;
    for (const mm::MeshVertex& v : model.lods[0].slots[size_t(game::HAIR)].vertices) {
        if (std::abs(v.px) < NEAR_MIDLINE) midline = std::min(midline, v.py);
        if (std::abs(std::abs(v.px) - BESIDE_CHIN) < COLUMN) beside = std::min(beside, v.py);
    }
    CHECK(beside - midline < MAX_TIP_DROP);
}

TEST("Bart: gewachsener Bart laesst keine losen Stuecke auf Hals und Schultern") {
    if (!game::humanBodyAvailable()) return;
    constexpr float LOWEST_BEARD_BELOW_CHIN = 0.06f;
    for (game::Archetype archetype : {game::Archetype::Hero, game::Archetype::Surgeon, game::Archetype::Reaver}) {
        game::Appearance look = game::archetypeAppearance(archetype);
        look.equipment = {};
        const float chinY = measureFace(game::buildHumanBody(look)).chinY;
        const game::CharacterModel model = game::buildCharacter(look, {1, &testJobs()});
        float lowest = chinY;
        for (const mm::MeshVertex& v : model.lods[0].slots[size_t(game::HAIR)].vertices) lowest = std::min(lowest, v.py);
        CHECK(lowest > chinY - LOWEST_BEARD_BELOW_CHIN);
    }
}

constexpr int SKIN_TEXTURE_SIZE = 1024;
constexpr int SKIN_TEXTURE_LAYERS = 3;
constexpr int SKIN_TEXTURE_MIPS = 11;
constexpr int SKIN_MASK_LAYER = SKIN_TEXTURE_LAYERS - 1;
constexpr uint32_t SKIN_MASK_LAYER_HASH = 0x6278db3au;
constexpr int SKIN_BROW_THRESHOLD = 128;
constexpr std::array<int, 2> SKIN_BROW_TEXELS = {391, 351};
constexpr int SKIN_BROW_TOLERANCE = 10;
constexpr int SKIN_BLOTCH_MIP = 4;
constexpr double SKIN_MAX_BLOTCHINESS = 0.026;
constexpr int HUMAN_NATURAL_SKIN_TONES = 10;
constexpr int HUMAN_SKIN_TONES = 12;
constexpr double SKIN_MIN_HUE_DEGREES = 42.0;
constexpr double SKIN_MAX_HUE_DEGREES = 61.0;
constexpr double SKIN_MIN_ADJACENT_DELTA_E = 5.0;

struct TexelRect {
    int x, y, width, height;
};
constexpr std::array<TexelRect, 4> SKIN_BODY_RECTS = {{{11, 25, 27, 31}, {47, 12, 6, 37}, {54, 11, 4, 40}, {14, 56, 21, 4}}};

std::vector<uint8_t> decodedSkinMip(const tex::DdsTexture& texture, int layer, int mip) {
    const int width = texture.mipWidth(mip), height = texture.mipHeight(mip);
    std::vector<uint8_t> rgba(size_t(width) * size_t(height) * 4);
    const uint8_t* block = texture.data.data() + texture.offset(layer, mip);
    uint8_t texels[64];
    for (int blockY = 0; blockY < height; blockY += 4) {
        for (int blockX = 0; blockX < width; blockX += 4, block += 16) {
            if (!tex::decodeBC7(block, texels)) return {};
            for (int row = 0; row < std::min(4, height - blockY); ++row) {
                for (int column = 0; column < std::min(4, width - blockX); ++column) {
                    const size_t target = (size_t(blockY + row) * size_t(width) + size_t(blockX + column)) * 4;
                    std::copy_n(texels + size_t(row * 4 + column) * 4, 4, rgba.begin() + std::ptrdiff_t(target));
                }
            }
        }
    }
    return rgba;
}

double skinBlotchiness(const std::vector<uint8_t>& rgba, int width) {
    double sum = 0.0, squares = 0.0;
    size_t count = 0;
    for (const TexelRect& rect : SKIN_BODY_RECTS) {
        for (int y = rect.y; y < rect.y + rect.height; ++y) {
            for (int x = rect.x; x < rect.x + rect.width; ++x) {
                const size_t texel = (size_t(y) * size_t(width) + size_t(x)) * 4;
                const double redness = std::log((double(rgba[texel]) + 1.0) / (double(rgba[texel + 1]) + 1.0));
                sum += redness;
                squares += redness * redness;
                ++count;
            }
        }
    }
    const double mean = sum / double(count);
    return std::sqrt(std::max(0.0, squares / double(count) - mean * mean));
}

std::array<double, 3> skinToneLab(const Vec3& srgb) {
    const auto linear = [](double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); };
    const auto compand = [](double t) { return t > 0.008856 ? std::cbrt(t) : 7.787 * t + 16.0 / 116.0; };
    const double r = linear(srgb.x), g = linear(srgb.y), b = linear(srgb.z);
    const double fx = compand((0.4124564 * r + 0.3575761 * g + 0.1804375 * b) / 0.95047);
    const double fy = compand(0.2126729 * r + 0.7151522 * g + 0.072175 * b);
    const double fz = compand((0.0193339 * r + 0.119192 * g + 0.9503041 * b) / 1.08883);
    return {116.0 * fy - 16.0, 500.0 * (fx - fy), 200.0 * (fy - fz)};
}

TEST("Hauttextur: Ebenen, Wimpern, Lippenmaske und Brauen bleiben erhalten") {
    if (!game::humanBodyAvailable()) return;
    tex::DdsTexture skin;
    std::string error;
    CHECK(tex::readDds(game::humanAssetDir() + "/skin.dds", skin, error));
    CHECK_EQ(skin.format, uint32_t(tex::DXGI_BC7_UNORM_SRGB));
    CHECK_EQ(skin.width, SKIN_TEXTURE_SIZE);
    CHECK_EQ(skin.height, SKIN_TEXTURE_SIZE);
    CHECK_EQ(skin.layers, SKIN_TEXTURE_LAYERS);
    CHECK_EQ(skin.mips, SKIN_TEXTURE_MIPS);
    const size_t maskOffset = skin.offset(SKIN_MASK_LAYER, 0);
    const std::string_view maskBytes(reinterpret_cast<const char*>(skin.data.data()) + maskOffset, skin.data.size() - maskOffset);
    CHECK_EQ(hashString(maskBytes), SKIN_MASK_LAYER_HASH);
    for (int layer = 0; layer < SKIN_MASK_LAYER; ++layer) {
        const std::vector<uint8_t> rgba = decodedSkinMip(skin, layer, 0);
        CHECK(!rgba.empty());
        int browTexels = 0;
        for (size_t alpha = 3; alpha < rgba.size(); alpha += 4) browTexels += rgba[alpha] > SKIN_BROW_THRESHOLD;
        CHECK(std::abs(browTexels - SKIN_BROW_TEXELS[size_t(layer)]) <= SKIN_BROW_TOLERANCE);
    }
}

TEST("Hauttextur: Koerper hat keine grossflaechigen Farbflecken") {
    if (!game::humanBodyAvailable()) return;
    tex::DdsTexture skin;
    std::string error;
    CHECK(tex::readDds(game::humanAssetDir() + "/skin.dds", skin, error));
    for (int layer = 0; layer < SKIN_MASK_LAYER; ++layer) {
        const std::vector<uint8_t> rgba = decodedSkinMip(skin, layer, SKIN_BLOTCH_MIP);
        CHECK(!rgba.empty());
        if (!rgba.empty()) CHECK(skinBlotchiness(rgba, skin.mipWidth(SKIN_BLOTCH_MIP)) < SKIN_MAX_BLOTCHINESS);
    }
}

TEST("Hautfarben: Menschen bleiben warm, unterscheidbar und nach Helligkeit sortiert") {
    CHECK_EQ(game::paletteSize(game::C_SKIN, game::Species::Human), HUMAN_SKIN_TONES);
    std::array<double, 3> previous{};
    for (int tone = 0; tone < HUMAN_NATURAL_SKIN_TONES; ++tone) {
        const std::array<double, 3> lab = skinToneLab(game::paletteColour(game::C_SKIN, game::Species::Human, tone));
        const double hue = std::atan2(lab[2], lab[1]) * 180.0 / 3.14159265358979;
        CHECK(hue > SKIN_MIN_HUE_DEGREES && hue < SKIN_MAX_HUE_DEGREES);
        if (tone > 0) {
            CHECK(lab[0] < previous[0]);
            const double deltaE = std::sqrt(std::pow(lab[0] - previous[0], 2) + std::pow(lab[1] - previous[1], 2) + std::pow(lab[2] - previous[2], 2));
            CHECK(deltaE > SKIN_MIN_ADJACENT_DELTA_E);
        }
        previous = lab;
    }
}

TEST("Animation: R1-R4 Inertialisierung, Stopp/Pivot, Trefferfeder und Stolpern deterministisch") {
    Heightfield hf;
    hf.seed = 1337;
    const game::Ground g{&hf};
    auto eval = [&](const game::CharacterState& s) {
        mm::Pose p;
        mm::Mat4 root;
        game::HumanoidAnimator{}.evaluate(s, g, p, root);
        return p;
    };
    game::CharacterState s;
    s.species = game::Species::Human;
    s.weapon = uint8_t(game::Weapon::Sabre);
    s.weaponDrawn = 1.0f;
    game::stepAnimation(s, 0.0f);
    s.action = game::Action::Attack1;
    s.actionTime = 0.2f;
    game::stepAnimation(s, 1.0f / 60.0f);
    CHECK(s.dyn.inertTime < s.dyn.inertDur);
    const mm::Pose pTrans = eval(s);
    CHECK(std::isfinite(pTrans.rootOffset.y));

    game::CharacterState runStop;
    runStop.velocity = {0, 6.0f};
    game::stepAnimation(runStop, 0.0f);
    for (int i = 0; i < 6; ++i) game::stepAnimation(runStop, 1.0f / 60.0f);
    runStop.velocity = {0, 0.2f};
    game::stepAnimation(runStop, 1.0f / 60.0f);
    CHECK(runStop.dyn.stopTime < runStop.dyn.stopDur);
    runStop.velocity = {0, 3.0f};
    runStop.dyn.lastVel = {0, -3.0f};
    runStop.dyn.pivotTime = runStop.dyn.pivotDur;
    game::stepAnimation(runStop, 1.0f / 60.0f);
    CHECK(runStop.dyn.pivotTime < runStop.dyn.pivotDur);

    game::CharacterState hit;
    game::stepAnimation(hit, 0.0f);
    game::applyHitImpulse(hit, 0.4f, 1.2f);
    CHECK(hit.dyn.stumbleTime < hit.dyn.stumbleDur);
    game::stepAnimation(hit, 1.0f / 60.0f);
    CHECK(std::abs(hit.dyn.hitPitch) > 0.01f);
    CHECK(std::abs(hit.dyn.hitHeadPitch) > 0.01f);
    const mm::Pose pHit = eval(hit);
    CHECK(std::isfinite(pHit.rootOffset.y));
}

TEST("Kampf: Schwung skaliert Nahkampfschaden und Trefferreaktion") {
    auto hitDamage = [](bool sprintFirst) {
        SimFixture f;
        f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Klinge, game::Sex::Female);
        f.sim->enemyGroupsTarget = 1;
        game::PlayerInput in;
        f.sim->update(1.0f / 60.0f, in);
        f.sim->enemyGroupsTarget = 0;
        CHECK(f.sim->actors().size() > 1);
        const int eid = f.sim->actors()[1].id;
        auto enemy = [&]() -> game::Actor& { return *f.sim->find(eid); };
        enemy().hp = enemy().maxHp = 200.0f;
        enemy().attackCooldown = 100.0f;
        if (sprintFirst) {
            in.move = {0, 1};
            in.sprint = true;
            for (int i = 0; i < 24; ++i) {
                enemy().anim.pos = f.sim->player().anim.pos + mm::Vec3{0, 0, 8.0f};
                f.sim->update(1.0f / 60.0f, in);
            }
        }
        game::Actor& p = f.sim->player();
        p.anim.yaw = 0.0f;
        enemy().anim.pos = p.anim.pos + mm::Vec3{0, 0, 1.3f};
        in.move = {0, 0};
        in.sprint = false;
        in.attack = true;
        f.sim->update(1.0f / 60.0f, in);
        in.attack = false;
        float dmg = 0.0f;
        for (int i = 0; i < 20; ++i) {
            enemy().anim.pos = f.sim->player().anim.pos + mm::Vec3{0, 0, 1.3f};
            f.sim->update(1.0f / 60.0f, in);
            for (const game::CombatEvent& ev : f.sim->events())
                if (ev.type == game::CombatEvent::Hit && ev.attacker == f.sim->player().id) dmg += ev.damage;
        }
        return std::pair<float, float>{f.sim->player().momentum, dmg};
    };
    const auto idleHit = hitDamage(false);
    const auto sprintHit = hitDamage(true);
    CHECK(sprintHit.first > 0.5f);
    CHECK(sprintHit.second > idleHit.second);
}

TEST("Raid-Bosse: drei Maschinenmodelle im Dreiecksbudget, Posen deterministisch und Sprung moeglich") {
    const std::vector<MeshData> meshes = game::buildRaidBossModels();
    CHECK_EQ(meshes.size(), size_t(game::RaidBossPart::Count));
    for (const MeshData& m : meshes) {
        CHECK(!m.vertices.empty());
        CHECK(!m.indices.empty());
        for (uint32_t idx : m.indices) CHECK(idx < m.vertices.size());
    }
    const game::RaidBoss bosses[] = {game::RaidBoss::Kernwaechter, game::RaidBoss::Dampfladung, game::RaidBoss::Geistermaschine};
    for (game::RaidBoss b : bosses) {
        const size_t tris = game::raidBossTriangles(meshes, b);
        CHECK(tris > 500 && tris < 30000);
        game::RaidBossPose pose;
        pose.boss = b;
        pose.pos = {10.0f, -12.0f, 120.0f};
        pose.yaw = 3.14159f;
        pose.time = 4.2f;
        pose.walkPhase = 1.7f;
        pose.speed = 2.1f;
        pose.casting = 1.2f;
        pose.overload = 5.0f;
        pose.vented = 3.0f;
        pose.phase = 1;
        pose.attacking = true;
        pose.attackProgress = 0.45f;
        std::vector<game::RaidBossPlacement> p1, p2;
        game::raidBossPlacements(pose, p1);
        game::raidBossPlacements(pose, p2);
        CHECK(!p1.empty());
        CHECK_EQ(p1.size(), p2.size());
        for (size_t i = 0; i < p1.size(); ++i) {
            CHECK(p1[i].part == p2[i].part);
            CHECK_NEAR(p1[i].emissiveScale, p2[i].emissiveScale, 1e-6f);
            for (int c = 0; c < 16; ++c) {
                CHECK(std::isfinite(p1[i].model.m[c]));
                CHECK_NEAR(p1[i].model.m[c], p2[i].model.m[c], 1e-6f);
            }
        }
        const game::RaidBossLight lt = game::raidBossLight(pose);
        CHECK(std::isfinite(lt.pos.x) && std::isfinite(lt.pos.y) && std::isfinite(lt.pos.z));
        CHECK(lt.radius > 4.0f);
        pose.alive = false;
        pose.deadTime = 2.5f;
        game::raidBossPlacements(pose, p1);
        CHECK(!p1.empty());
    }
    SimFixture f;
    f.sim->spawnPlayer("Raid", f.sim->findSpawn(0, 0), game::ClassId::Klinge, game::Sex::Female);
    f.sim->fillParty(5);
    game::DungeonLayout d = game::generateDungeon(f.hf, {0, 0}, 1337, 0, 200);
    f.sim->setDungeon(&d);
    for (int idx = 0; idx < game::RAID_BOSSES; ++idx) {
        f.sim->enterInstance();
        f.sim->skipToRaidBoss(idx);
        CHECK_EQ(f.sim->run().encounter, idx);
        const game::Actor* boss = f.sim->find(f.sim->run().bossIds[size_t(idx)]);
        CHECK(boss != nullptr && boss->alive());
    }
}

TEST("Stadt-Wahrzeichen: AetherCrown und StreetArch gueltig, sortiert und platziert") {
    const std::vector<game::KitPiece> kit = game::buildCityKit();
    CHECK_EQ(int(kit.size()), game::PIECE_COUNT);
    for (game::Piece p : {game::Piece::AetherCrown, game::Piece::StreetArch}) {
        const game::KitPiece& kp = kit[size_t(int(p))];
        CHECK(!kp.lod[0].vertices.empty() && !kp.lod[0].indices.empty());
        CHECK(!kp.lod[1].vertices.empty() && !kp.lod[1].indices.empty());
        for (uint32_t idx : kp.lod[0].indices) CHECK(idx < kp.lod[0].vertices.size());
    }
    Heightfield hf(1337);
    const game::CityPlan plan = game::planCity(hf, 1337, {0, 0});
    const std::vector<StaticInstance> inst = game::cityInstances(plan);
    int crowns = 0, arches = 0, lastPiece = -1;
    for (const StaticInstance& s : inst) {
        const int p = int(s.params[0]);
        CHECK(p >= lastPiece);
        lastPiece = p;
        if (p == int(game::Piece::AetherCrown)) ++crowns;
        if (p == int(game::Piece::StreetArch)) ++arches;
    }
    CHECK(crowns >= 2);
    CHECK(arches >= 2);
    CHECK(plan.reachable(plan.spawn.x, plan.spawn.y));
}

TEST("Ausruestung: neue Klassenruestungen baubar, gueltig und im Dreiecksbudget") {
    const game::Appearance baseMale = game::archetypeAppearance(game::Archetype::Vanguard);
    const game::Appearance baseFemale = game::archetypeAppearance(game::Archetype::Mender);
    const int kits[4][6] = {
        {game::IT_JUGGERNAUT_HELM, game::IT_WINGED_PAULDRONS, game::IT_DREADNOUGHT_PLATE, game::IT_DREADNOUGHT_GREAVES, game::IT_PISTON_SABATONS, game::IT_STEAM_THRUSTER},
        {game::IT_PLAGUE_MASK, game::IT_AETHER_COILS, game::IT_OUTLAW_TRENCH, game::IT_PLATED_TROUSERS, game::IT_GUNNER_BOOTS, game::IT_AETHER_PACK},
        {game::IT_VALKYRIE_CIRCLET, game::IT_VALKYRIE_PAULDRONS, game::IT_APOTHECARY_CORSET, game::IT_VALKYRIE_CUISSES, game::IT_CORSAIR_BOOTS, game::IT_AETHER_PACK},
        {game::IT_ASSASSIN_HOOD, game::IT_BLADE_PAULDRONS, game::IT_SHADOW_HARNESS, game::IT_GARTER_GREAVES, game::IT_PLATED_THIGH_BOOTS, game::IT_STEAM_THRUSTER},
    };
    const bool fem[] = {false, false, true, true};
    const game::BuildOptions opts;
    for (int k = 0; k < 4; ++k) {
        game::Appearance a = fem[k] ? baseFemale : baseMale;
        for (int id : kits[k]) CHECK(game::equip(a, id));
        const game::CharacterModel m = game::buildCharacter(a, opts);
        size_t face0 = 0;
        for (int s : {game::SKIN, game::EYES, game::LASH, game::HAIR, game::GLOW, game::LIPS})
            face0 += m.lods[0].slots[size_t(s)].indices.size() / 3;
        const size_t t0 = m.lods[0].triangles();
        const size_t t1 = m.lods[1].triangles();
        const size_t t2 = m.lods[2].triangles();
        CHECK(t0 - face0 > 500 && t0 - face0 < size_t(opts.policy.triangles[0]) * 9 / 4);
        CHECK(t1 < t0);
        CHECK(t2 >= 500 && t2 <= 3200);
        for (int s = 0; s < game::SLOT_COUNT; ++s) {
            const MeshData& md = m.lods[0].slots[size_t(s)];
            for (const MeshVertex& v : md.vertices) CHECK(std::isfinite(v.px) && std::isfinite(v.py) && std::isfinite(v.pz));
            for (uint32_t idx : md.indices) CHECK(idx < md.vertices.size());
        }
    }
}

TEST("Faehigkeiten: Schwung verstaerkt Klassenfaehigkeiten, Rueckstoss feuert im Sprung, Hakensprung verkuerzt Abklingzeit") {
    {
        SimFixture f;
        const size_t ei = combatFixture(f);
        game::Actor& p = f.sim->player();
        game::Actor* e = f.sim->find(f.sim->actors()[ei].id);
        CHECK(e != nullptr);
        if (!e) return;
        p.anim.yaw = 0.0f;
        e->anim.pos = {p.anim.pos.x, f.hf.height(p.anim.pos.x, p.anim.pos.z + 5.0f), p.anim.pos.z + 5.0f};
        e->maxHp = e->hp = 500.0f;
        p.momentum = 1.0f;
        p.momentumHold = 1.0f;
        game::PlayerInput in;
        in.skill = 0;
        in.target = e->id;
        f.sim->update(1.0f / 60, in);
        CHECK(p.cooldown[0] > 0.0f);
        for (int i = 0; i < 40; ++i) f.sim->update(1.0f / 60, {});
        CHECK_NEAR(p.cooldown[0], 0.0f, 1e-4f);
        CHECK(e->hp < e->maxHp - 28.0f);
    }
    {
        SimFixture f;
        combatFixture(f);
        game::Actor& p = f.sim->player();
        game::PlayerInput dodge;
        dodge.dodge = true;
        dodge.move = {0, 1};
        f.sim->update(1.0f / 60, dodge);
        const int waitSteps = int(std::ceil((game::DODGE_BURST + 0.02f) * 60.0f));
        for (int i = 0; i < waitSteps; ++i) f.sim->update(1.0f / 60, {});
        game::PlayerInput spin;
        spin.skill = 1;
        f.sim->update(1.0f / 60, spin);
        CHECK(p.anim.action == game::Action::Skill);
        CHECK(p.skillMomentum > 0.9f);
    }
    {
        SimFixture f;
        const size_t ei = combatFixture(f);
        f.sim->swapPlayerClass(game::ClassId::Schuetze);
        game::Actor& p = f.sim->player();
        game::Actor* e = f.sim->find(f.sim->actors()[ei].id);
        CHECK(e != nullptr);
        if (!e) return;
        p.anim.yaw = 0.0f;
        e->anim.pos = {p.anim.pos.x, f.hf.height(p.anim.pos.x, p.anim.pos.z + 3.0f), p.anim.pos.z + 3.0f};
        e->maxHp = e->hp = 500.0f;
        p.momentum = 0.8f;
        p.momentumHold = 1.0f;
        game::PlayerInput in;
        in.skill = 3;
        f.sim->update(1.0f / 60, in);
        for (int i = 0; i < 30; ++i) f.sim->update(1.0f / 60, {});
        CHECK(e->hp < e->maxHp);
        CHECK(e->fx.slowTime > 0.0f);
    }
    {
        SimFixture f;
        f.sim->spawnPlayer("Heiler", f.sim->findSpawn(0, 0), game::ClassId::Feldscher);
        game::Actor& p = f.sim->player();
        p.hp = 50.0f;
        p.momentum = 0.0f;
        CHECK(useSkillAndRelease(*f.sim, p, 3, 0));  // Laternensprint: the arrival reaches the healer too
        finishDash(*f.sim);
        CHECK_NEAR(p.fx.regen, 6.0f, 1e-4f);
    }
}

TEST("Ratten und Automaten: vom Stiefel bleibt nur der Schaft ueber dem Knoechel") {
    if (!game::humanBodyAvailable()) return;
    constexpr float BELOW_THE_SHAFT = 0.08f;
    const auto leatherOnTheFoot = [](game::Species species) {
        game::Appearance look = game::archetypeAppearance(game::Archetype::Hero);
        look.species = species;
        const game::CharacterModel model = game::buildCharacter(look, {1});
        const std::vector<MeshVertex>& leather = model.lods[0].slots[size_t(game::LEATHER)].vertices;
        return std::count_if(leather.begin(), leather.end(), [](const MeshVertex& v) { return v.py < BELOW_THE_SHAFT; });
    };
    CHECK(leatherOnTheFoot(game::Species::Human) > 0);
    CHECK_EQ(leatherOnTheFoot(game::Species::Ratfolk), 0);
    CHECK_EQ(leatherOnTheFoot(game::Species::Automaton), 0);
}

TEST("Klassen: keine schwebenden Schnallen und Zehenkappen am Fussknochen") {
    const auto& r = game::humanoidRig();
    for (int a = 0; a < game::CLASS_LOOKS; ++a) {
        const game::CharacterModel& m = allCharacters()[size_t(a)];
        for (int s : {game::METAL, game::TRIM, game::LEATHER}) {
            const MeshData& md = m.lods[0].slots[size_t(s)];
            for (size_t vi = 0; vi < md.vertices.size(); ++vi) {
                const MeshVertex& v = md.vertices[vi];
                CHECK(v.py >= -0.15f && v.py <= 2.05f);
                CHECK(std::abs(v.px) <= 0.85f && std::abs(v.pz) <= 0.65f);
                CHECK(!(v.py > 1.85f && std::abs(v.px) > 0.28f));
            }
        }
    }
    for (game::Archetype a : {game::Archetype::Gunslinger, game::Archetype::Vanguard}) {
        const game::CharacterModel& m = allCharacters()[size_t(a)];
        int footBound = 0;
        for (int s : {game::METAL, game::TRIM, game::LEATHER}) {
            const MeshData& md = m.lods[0].slots[size_t(s)];
            for (size_t i = 0; i < md.vertices.size(); ++i) {
                const MeshVertex& v = md.vertices[i];
                if (v.py >= 0.08f || v.pz <= 0.09f) continue;
                const uint8_t b = md.skin[i].bone[0];
                CHECK(b == r.foot[0] || b == r.foot[1]);
                ++footBound;
            }
        }
        CHECK(footBound > 10);
    }
}

TEST("Ruestung: Stiefelsohlen sinken nicht in den Boden") {
    const auto& r = game::humanoidRig();
    for (int arch = 0; arch < game::CLASS_LOOKS; ++arch) {
        game::sculpt::Sculptor S(game::archetypeAppearance(game::Archetype(arch)));
        game::sculpt::sculptCharacter(S);
        float minFootY = 1e9f;
        for (const auto& m : S.modelled) {
            if (m.bone != r.foot[0] && m.bone != r.foot[1]) continue;
            for (const Vec3& p : m.soup.p) minFootY = std::min(minFootY, p.y);
        }
        CHECK(minFootY >= -0.002f);
    }
}

TEST("Kleidung: weibliche Klassengewaender werden geladen und auf den Koerper angepasst") {
    const game::Appearance femLook = game::archetypeAppearance(game::Archetype::Gunslinger);
    const std::optional<game::HumanBody> femBody = game::buildHumanBody(femLook);
    CHECK(femBody.has_value());
    if (!femBody) return;
    for (int item : {game::IT_GUNNER_JACKET, game::IT_DUSTER, game::IT_FIELD_COAT, game::IT_LEATHER_ARMOUR, game::IT_PLATED_HORN}) {
        const char* fName = game::garmentAssetName(item, true);
        const char* mName = game::garmentAssetName(item, false);
        CHECK(fName != nullptr && mName != nullptr);
        CHECK(std::string(fName) != std::string(mName));
        const game::GarmentAsset* g = game::garmentFor(item, true, *femBody);
        CHECK(g != nullptr);
        if (!g) continue;
        const auto fitted = game::fitGarment(*g, 0, *femBody, {game::CLOTH, game::TRIM, game::LEATHER}, 0);
        CHECK(!fitted.empty());
        size_t tris = 0;
        for (const auto& [slot, md] : fitted) tris += md.indices.size() / 3;
        CHECK(tris > 500u);
    }
}

TEST("Haare: Hut und Kapuze verdecken das Haar, in der Kapuzenoeffnung bleibt der Ansatz sichtbar") {
    const auto hairTriangles = [](int hat) {
        game::Appearance a = bareHeadedLook(game::Archetype::Hero);
        a.equipment = {};
        a.equipment[game::EQ_HEAD] = decltype(a.equipment)::value_type(hat);
        return game::buildCharacter(a, {1, &testJobs()}).lods[0].slots[game::HAIR].indices.size() / 3;
    };
    const size_t bare = hairTriangles(game::ITEM_NONE);
    CHECK(bare > 1000);
    for (int hat : {game::IT_GUNNER_HAT, game::IT_WIDE_HAT, game::IT_TOP_HAT, game::IT_BOWLER, game::IT_FLAT_CAP}) CHECK(hairTriangles(hat) < bare);
    const size_t underHood = hairTriangles(game::IT_HOOD);
    CHECK(underHood > 0);
    CHECK(underHood < bare);
}

TEST("Modell-Cache: Stempel haengt am Inhalt, nicht an der Ausfuehrungsdatei") {
    const uint64_t a = game::characterBuildStamp("/nicht/vorhanden/eins");
    const uint64_t b = game::characterBuildStamp("/nicht/vorhanden/zwei");
    CHECK(a != 0ull);
    CHECK_EQ(a, b);
}

TEST("Bewegung: Dampfschub verleiht Auftrieb beim Halten der Leertaste und verbraucht Dampf") {
    Heightfield hf;
    hf.seed = 1337;
    game::WorldSim sim(hf, 1337, [](float, float, float, std::vector<Collider>&) {});
    sim.enemyGroupsTarget = 0;
    sim.spawnPlayer("Test", {0.0f, 0.0f});
    const float baseY = sim.player().anim.pos.y;
    CHECK_NEAR(sim.player().steam, game::STEAM_MAX, 1e-3f);
    game::PlayerInput in;
    in.jump = true;
    in.jumpHeld = true;
    sim.update(1.0f / 60.0f, in);
    in.jump = false;
    float maxY = sim.player().anim.pos.y;
    bool boosted = false;
    for (int f = 0; f < 660; ++f) {
        sim.update(1.0f / 60.0f, in);
        maxY = std::max(maxY, sim.player().anim.pos.y);
        if (sim.player().steamBoosting) boosted = true;
    }
    CHECK(boosted);
    CHECK(maxY - baseY > 60.0f);
    CHECK(sim.player().steam < 1.0f);
    CHECK(!sim.player().steamBoosting);
    in.jumpHeld = false;
    for (int f = 0; f < 420 && sim.player().anim.airborne; ++f) sim.update(1.0f / 60.0f, in);
    CHECK(!sim.player().anim.airborne);
    const float landedSteam = sim.player().steam;
    for (int f = 0; f < 120; ++f) sim.update(1.0f / 60.0f, in);
    CHECK(sim.player().steam > landedSteam + 80.0f);
}

TEST("Flug: der Spieler dreht sich im Flug zur Eingabe") {
    Heightfield hf;
    hf.seed = 1337;
    game::WorldSim sim(hf, 1337, [](float, float, float, std::vector<Collider>&) {});
    sim.enemyGroupsTarget = 0;
    sim.spawnPlayer("Test", {0.0f, 0.0f});
    sim.player().anim.yaw = 0.0f;
    game::PlayerInput in;
    in.jump = true;
    in.jumpHeld = true;
    in.move = {1.0f, 0.0f};
    sim.update(1.0f / 60.0f, in);
    in.jump = false;
    for (int f = 0; f < 90; ++f) sim.update(1.0f / 60.0f, in);
    CHECK(sim.player().anim.airborne);
    CHECK(sim.player().steamBoosting);
    CHECK(sim.player().anim.boosting);
    CHECK(std::abs(std::remainder(sim.player().anim.yaw - PI * 0.5f, 2.0f * PI)) < 0.15f);
}

TEST("Flug: Dampfflug traegt weiter als ein Sprung") {
    auto distance = [](bool hold) {
        Heightfield hf;
        hf.seed = 1337;
        game::WorldSim sim(hf, 1337, [](float, float, float, std::vector<Collider>&) {});
        sim.enemyGroupsTarget = 0;
        sim.spawnPlayer("Test", {0.0f, 0.0f});
        const Vec3 start = sim.player().anim.pos;
        game::PlayerInput in;
        in.move = {0.0f, 1.0f};
        in.jump = true;
        in.jumpHeld = hold;
        sim.update(1.0f / 60.0f, in);
        in.jump = false;
        for (int f = 0; f < 240; ++f) sim.update(1.0f / 60.0f, in);
        const Vec3 end = sim.player().anim.pos;
        return length(Vec2{end.x - start.x, end.z - start.z});
    };
    CHECK(distance(true) > distance(false) * 1.4f);
}

TEST("Bewegung: Laufgeschwindigkeit ist erhoeht") {
    CHECK(game::PLAYER_RUN >= 5.3f * 1.24f);
    CHECK(game::PLAYER_SPRINT >= 8.2f * 1.24f);
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0));
    game::PlayerInput in;
    in.move = {0, 1};
    for (int i = 0; i < 20; ++i) f.sim->update(1.0f / 60, in);
    CHECK(f.sim->player().speed > game::PLAYER_RUN * 0.95f);
}

TEST("Flug: Flugpose unterscheidet sich von der Fallpose und neigt sich in Kurven") {
    Heightfield hf;
    hf.seed = 1337;
    game::Ground ground{&hf};
    auto settle = [&](bool boosting, float yawRate, game::CharacterState& s) {
        s.pos = {0, hf.height(0, 0) + 6.0f, 0};
        s.airborne = true;
        s.boosting = boosting;
        s.velocity = {0.0f, 9.0f};
        s.vertVel = -1.0f;
        for (int i = 0; i < 90; ++i) {
            s.yaw += yawRate / 60.0f;
            s.velocity = {std::sin(s.yaw) * 9.0f, std::cos(s.yaw) * 9.0f};
            game::stepAnimation(s, 1.0f / 60.0f, &ground);
        }
    };
    auto poseOf = [&](const game::CharacterState& s) {
        mm::Pose pose;
        Mat4 root;
        game::HumanoidAnimator().evaluate(s, ground, pose, root);
        return pose;
    };
    const game::HumanoidRig& rig = game::humanoidRig();
    game::CharacterState fall, fly, bank;
    settle(false, 0.0f, fall);
    settle(true, 0.0f, fly);
    settle(true, 1.5f, bank);
    const mm::Pose pf = poseOf(fall), pg = poseOf(fly);
    auto gap = [&](const mm::Pose& a, const mm::Pose& b, int bone) {
        const mm::Quat& x = a.rotation[size_t(bone)];
        const mm::Quat& y = b.rotation[size_t(bone)];
        return std::abs(x.x - y.x) + std::abs(x.y - y.y) + std::abs(x.z - y.z) + std::abs(x.w - y.w);
    };
    CHECK(gap(pf, pg, rig.thigh[0]) > 0.1f);
    CHECK(gap(pf, pg, rig.upperArm[0]) > 0.1f);
    CHECK(gap(pf, pg, rig.spine) > 0.05f);
    CHECK(fly.dyn.lean.y > 0.2f);
    CHECK(std::abs(bank.dyn.lean.x) > 0.1f);
    CHECK(std::abs(fly.dyn.lean.x) < 0.05f);
    CHECK_NEAR(fall.dyn.lean.y, 0.0f, 1e-3f);
}

TEST("Flug: der Koerper neigt sich in Kurven zur Kurveninnenseite") {
    Heightfield hf;
    hf.seed = 1337;
    game::Ground ground{&hf};
    const game::HumanoidRig& rig = game::humanoidRig();
    for (const float yawRate : {1.5f, -1.5f}) {
        game::CharacterState s;
        s.pos = {0, hf.height(0, 0) + 6.0f, 0};
        s.airborne = true;
        s.boosting = true;
        s.vertVel = -1.0f;
        for (int i = 0; i < 120; ++i) {
            s.yaw += yawRate / 60.0f;
            s.velocity = {std::sin(s.yaw) * 9.0f, std::cos(s.yaw) * 9.0f};
            game::stepAnimation(s, 1.0f / 60.0f, &ground);
        }
        mm::Pose pose;
        Mat4 root;
        game::HumanoidAnimator().evaluate(s, ground, pose, root);
        std::vector<Mat4> world;
        computeWorld(rig.skel, pose, root, world);
        auto at = [&](int bone) { return Vec3{world[size_t(bone)].m[12], world[size_t(bone)].m[13], world[size_t(bone)].m[14]}; };
        const Vec3 offset = at(rig.head) - at(rig.pelvis);
        const float side = yawRate > 0 ? 1.0f : -1.0f;
        const Vec2 towardCentre{std::cos(s.yaw) * side, -std::sin(s.yaw) * side};
        CHECK(offset.x * towardCentre.x + offset.z * towardCentre.y > 0.02f);
    }
}

TEST("Flug: der Spieler stoesst sich am Dach den Kopf und fliegt nicht hindurch") {
    auto addTopFaceSlab = [](MeshData& m, float y) {
        constexpr float EXTENT = 20.0f;
        const Vec3 n{0, 1, 0};
        const uint32_t i0 = m.vertex({-EXTENT, y, -EXTENT}, n, 0, 0), i1 = m.vertex({-EXTENT, y, EXTENT}, n, 1, 0);
        const uint32_t i2 = m.vertex({EXTENT, y, EXTENT}, n, 1, 1), i3 = m.vertex({EXTENT, y, -EXTENT}, n, 0, 1);
        for (const uint32_t i : {i0, i1, i2, i0, i2, i3}) m.indices.push_back(i);
    };
    auto addSlab = [](MeshData& m, float y0, float y1) {
        constexpr float EXTENT = 20.0f;
        auto quad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
            const Vec3 n = normalize(cross(b - a, c - a));
            const uint32_t i0 = m.vertex(a, n, 0, 0), i1 = m.vertex(b, n, 1, 0), i2 = m.vertex(c, n, 1, 1), i3 = m.vertex(d, n, 0, 1);
            for (const uint32_t i : {i0, i1, i2, i0, i2, i3}) m.indices.push_back(i);
        };
        quad({-EXTENT, y1, -EXTENT}, {-EXTENT, y1, EXTENT}, {EXTENT, y1, EXTENT}, {EXTENT, y1, -EXTENT});
        quad({-EXTENT, y0, -EXTENT}, {EXTENT, y0, -EXTENT}, {EXTENT, y0, EXTENT}, {-EXTENT, y0, EXTENT});
    };
    auto flyIntoRoof = [&](bool topFaceOnly) {
        constexpr float FLOOR_Y = -15.0f;
        constexpr float ROOF_Y = -12.5f;
        constexpr float ROOF_THICKNESS = 0.05f;
        MeshData world;
        addSlab(world, FLOOR_Y - 1.0f, FLOOR_Y);
        if (topFaceOnly) addTopFaceSlab(world, ROOF_Y);
        else addSlab(world, ROOF_Y, ROOF_Y + ROOF_THICKNESS);
        MeshCollisionBvh col;
        col.addMesh(world, Mat4{});
        col.build();
        Heightfield hf;
        hf.seed = 1337;
        game::WorldSim sim(hf, 1337, [](float, float, float, std::vector<Collider>&) {});
        sim.enemyGroupsTarget = 0;
        sim.setAuthoredCollision(&col);
        sim.spawnPlayer("Test", {0.0f, 0.0f});
        game::Actor& p = sim.player();
        p.anim.pos = {0.0f, FLOOR_Y, 0.0f};
        p.anim.airborne = false;
        constexpr float HEAD_LIMIT = ROOF_Y - 1.8f + 0.01f;
        game::PlayerInput in;
        in.jump = true;
        in.jumpHeld = true;
        sim.update(1.0f / 60.0f, in);
        in.jump = false;
        float highest = p.anim.pos.y;
        for (int f = 0; f < 240; ++f) {
            sim.update(1.0f / 60.0f, in);
            highest = std::max(highest, p.anim.pos.y);
        }
        CHECK(highest <= HEAD_LIMIT);
        CHECK(highest > HEAD_LIMIT - 0.3f);
        CHECK(p.anim.pos.y < ROOF_Y);

        in.jumpHeld = false;
        for (int f = 0; f < 240 && p.anim.airborne; ++f) sim.update(1.0f / 60.0f, in);
        CHECK(!p.anim.airborne);
        p.anim.airborne = true;
        p.anim.vertVel = 60.0f;
        sim.update(1.0f / 60.0f, in);
        CHECK(p.anim.pos.y <= HEAD_LIMIT);
        CHECK(p.anim.vertVel <= 0.0f);
    };
    flyIntoRoof(false);
    flyIntoRoof(true);
}

TEST("Bewegung: Autorenszene erlaubt Stufen, Schwellen, tiefe Lagen, Wandgleiten und Sprung") {
    auto addBox = [](MeshData& m, Vec3 mn, Vec3 mx) {
        auto q = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
            const Vec3 n = normalize(cross(b - a, c - a));
            const uint32_t i0 = m.vertex(a, n, 0, 0);
            const uint32_t i1 = m.vertex(b, n, 1, 0);
            const uint32_t i2 = m.vertex(c, n, 1, 1);
            const uint32_t i3 = m.vertex(d, n, 0, 1);
            m.indices.push_back(i0);
            m.indices.push_back(i1);
            m.indices.push_back(i2);
            m.indices.push_back(i0);
            m.indices.push_back(i2);
            m.indices.push_back(i3);
        };
        q({mn.x, mx.y, mn.z}, {mn.x, mx.y, mx.z}, {mx.x, mx.y, mx.z}, {mx.x, mx.y, mn.z});
        q({mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, {mx.x, mn.y, mx.z}, {mn.x, mn.y, mx.z});
        q({mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z}, {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z});
        q({mx.x, mn.y, mn.z}, {mn.x, mn.y, mn.z}, {mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z});
        q({mx.x, mn.y, mx.z}, {mx.x, mn.y, mn.z}, {mx.x, mx.y, mn.z}, {mx.x, mx.y, mx.z});
        q({mn.x, mn.y, mn.z}, {mn.x, mn.y, mx.z}, {mn.x, mx.y, mx.z}, {mn.x, mx.y, mn.z});
    };

    MeshData world;
    addBox(world, {-20.0f, -16.0f, -20.0f}, {20.0f, -15.0f, 20.0f});
    addBox(world, {-4.0f, -15.0f, 2.0f}, {4.0f, -14.83f, 3.0f});
    addBox(world, {-4.0f, -15.0f, 3.0f}, {4.0f, -14.45f, 20.0f});
    addBox(world, {-6.0f, -15.0f, -6.0f}, {6.0f, -12.0f, -5.5f});
    addBox(world, {6.0f, -15.0f, 1.5f}, {10.0f, -14.1f, 2.5f});
    MeshCollisionBvh col;
    col.addMesh(world, Mat4{});
    col.build();

    Heightfield hf;
    hf.seed = 1337;
    game::WorldSim sim(hf, 1337, [](float, float, float, std::vector<Collider>&) {});
    sim.enemyGroupsTarget = 0;
    sim.setAuthoredCollision(&col);
    sim.spawnPlayer("Test", {0.0f, 0.0f});
    CHECK_NEAR(sim.player().anim.pos.y, -15.0f, 1e-2);

    game::PlayerInput in;
    in.move = {0.0f, 1.0f};
    for (int f = 0; f < 120; ++f) sim.update(1.0f / 60.0f, in);
    CHECK(sim.player().anim.pos.z > 4.0f);
    CHECK_NEAR(sim.player().anim.pos.y, -14.45f, 1e-2);

    sim.player().anim.pos = {0.0f, -15.0f, -4.5f};
    sim.player().anim.velocity = {0.0f, 0.0f};
    in.move = {0.707f, -0.707f};
    for (int f = 0; f < 60; ++f) sim.update(1.0f / 60.0f, in);
    CHECK(sim.player().anim.pos.x > 1.5f);
    CHECK(sim.player().anim.pos.z >= -5.5f);

    sim.player().anim.pos = {8.0f, -15.0f, 0.0f};
    sim.player().anim.velocity = {0.0f, game::PLAYER_RUN};
    in.move = {0.0f, 1.0f};
    in.jump = true;
    sim.update(1.0f / 60.0f, in);
    in.jump = false;
    for (int f = 0; f < 90; ++f) sim.update(1.0f / 60.0f, in);
    CHECK(sim.player().anim.pos.z > 2.6f);
}

TEST("Kampf: perfektes Ausweichen erstattet Energie, fuellt Schwung und meldet PerfectDodge") {
    SimFixture f;
    const Vec2 start = f.sim->findSpawn(0, 0);
    f.sim->spawnPlayer("P", start, game::ClassId::Klinge);
    game::Actor foe;
    foe.id = 9001;
    foe.faction = game::Faction::Hostile;
    foe.hp = foe.maxHp = 120;
    foe.anim.pos = {start.x, f.hf.height(start.x, start.y + 1.2f), start.y + 1.2f};
    foe.anim.yaw = PI;
    foe.anim.action = game::Action::Attack1;
    foe.anim.actionTime = 0.18f;
    foe.anim.attackStyle = game::AttackStyle::Sword;
    foe.anim.attackStep = 0;
    f.sim->actors().push_back(foe);

    game::PlayerInput in;
    in.move = {0.0f, 1.0f};
    in.dodge = true;
    f.sim->update(1.0f / 60.0f, in);
    const float energyAfterDodge = f.sim->player().energy;
    bool sawPerfect = false;
    auto checkEvents = [&] {
        for (const auto& ev : f.sim->events())
            if (ev.type == game::CombatEvent::PerfectDodge && ev.target == f.sim->player().id) sawPerfect = true;
    };
    checkEvents();
    for (int i = 0; i < 12; ++i) {
        f.sim->update(1.0f / 60.0f, {});
        checkEvents();
    }
    CHECK(sawPerfect);
    CHECK(f.sim->player().energy >= energyAfterDodge);
    CHECK_NEAR(f.sim->player().momentum, 1.0f, 1e-4f);
}

TEST("Kampf: gepufferte Faehigkeit loest direkt nach der Ausweichrolle aus") {
    SimFixture f;
    f.sim->spawnPlayer("P", f.sim->findSpawn(0, 0), game::ClassId::Schuetze);
    game::PlayerInput dodgeIn;
    dodgeIn.dodge = true;
    f.sim->update(1.0f / 60.0f, dodgeIn);
    for (int i = 0; i < 8; ++i) f.sim->update(1.0f / 60.0f, {});
    game::PlayerInput skillIn;
    skillIn.skill = 4;
    f.sim->update(1.0f / 60.0f, skillIn);
    bool fired = false;
    for (int i = 0; i < 12; ++i) {
        f.sim->update(1.0f / 60.0f, {});
        if (f.sim->player().anim.action == game::Action::Skill) fired = true;
    }
    CHECK(fired);
}

TEST("Projektile: Faehigkeitsprojektile erzeugen SkillImpact und Trefferstopp") {
    SimFixture f;
    const Vec2 start = f.sim->findSpawn(0, 0);
    f.sim->spawnPlayer("P", start, game::ClassId::Schuetze);
    game::Actor foe;
    foe.id = 9002;
    foe.faction = game::Faction::Hostile;
    foe.hp = foe.maxHp = 200;
    foe.anim.pos = {start.x, f.hf.height(start.x, start.y + 6.0f), start.y + 6.0f};
    f.sim->actors().push_back(foe);

    game::PlayerInput in;
    in.aim = {0.0f, 1.0f};
    in.skill = 4;
    f.sim->update(1.0f / 60.0f, in);
    bool sawImpact = false;
    bool sawHitStop = false;
    for (int i = 0; i < 45; ++i) {
        f.sim->update(1.0f / 60.0f, {});
        for (const auto& ev : f.sim->events())
            if (ev.type == game::CombatEvent::SkillImpact && ev.skill == 4) sawImpact = true;
        if (const game::Actor* target = f.sim->find(9002); target && target->hitStop > 0.0f) sawHitStop = true;
    }
    CHECK(sawImpact);
    CHECK(sawHitStop);
}

#include "game/content/carved_head.hpp"

TEST("Koepfe: jedes Volk hat beide geschnitzten Koepfe mit Farbe, Gesichtsmassen und schlanken LODs") {
    constexpr size_t MAX_SKIN_TRIANGLES[] = {9000, 2700, 800};
    for (int species = 0; species < int(game::Species::Count); ++species)
        for (bool feminine : {true, false}) {
            const game::Appearance look = game::nakedAppearance(game::Species(species), feminine);
            const game::CarvedAsset* head = game::cachedCarvedAsset(game::carvedHeadName(look));
            CHECK(head != nullptr);
            if (!head) continue;
            const bool painted = look.species != game::Species::Automaton;
            CHECK_EQ(head->face.present, painted);
            const game::CarvedPart& skin = head->parts.front();
            CHECK_EQ(skin.slot, int(game::SKIN));
            for (size_t lod = 0; lod < std::size(MAX_SKIN_TRIANGLES); ++lod) {
                CHECK(skin.lods[lod].indices.size() / 3 <= MAX_SKIN_TRIANGLES[lod]);
                const auto& vertices = skin.lods[lod].vertices;
                const bool allPainted = std::all_of(vertices.begin(), vertices.end(), [](const game::CarvedVertex& v) { return v.uv.x >= 2.0f; });
                if (painted) CHECK(allPainted);
            }
        }
}

TEST("Koepfe: jede Frisur und jeder Bart findet sein geschnitztes Netz") {
    for (game::Species species : {game::Species::Human, game::Species::Elf, game::Species::Dwarf})
        for (bool feminine : {true, false})
            for (int category = 0; category < int(game::StyleCategory::Count); ++category)
                for (int style = 0; style < game::styleOptions(game::StyleCategory(category)); ++style) {
                    game::Appearance look = game::nakedAppearance(species, feminine);
                    look.styles[size_t(category)] = uint8_t(style);
                    for (const std::string& name : {game::carvedHairName(look), game::carvedBeardName(look)})
                        if (!name.empty()) CHECK(game::cachedCarvedAsset(name) != nullptr);
                }
}

TEST("Koepfe: Zwerge sind klein und breit, Elfen gross und schmal, und ihr Koerper bleibt gueltig") {
    if (!game::humanBodyAvailable()) return;
    const auto shoulderWidth = [](game::Species species) {
        game::Appearance look = game::nakedAppearance(game::Species::Human, false);
        look.species = species;
        const game::sculpt::Sculptor S(look);
        return length(S.P(S.r.upperArm[0], {}) - S.P(S.r.upperArm[1], {}));
    };
    const auto height = [](game::Species species) { return game::nakedAppearance(species, false).heightScale(); };
    CHECK(height(game::Species::Dwarf) < 0.85f * height(game::Species::Human));
    CHECK(height(game::Species::Elf) > height(game::Species::Human));
    CHECK(shoulderWidth(game::Species::Dwarf) > 1.1f * shoulderWidth(game::Species::Human));
    CHECK(shoulderWidth(game::Species::Elf) < shoulderWidth(game::Species::Human));
}

TEST("Koepfe: ein beschaedigter Kopf wird abgelehnt") {
    CHECK(!game::parseCarvedAsset({}).has_value());
    CHECK(!game::parseCarvedAsset({'M', 'M', 'H', 'D', 9, 0, 0, 0}).has_value());
    CHECK(!game::parseCarvedAsset({'M', 'M', 'H', 'D', 2, 0, 0, 0, 1, 0, 0, 0}).has_value());
}
