#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>

#include "engine/render/glb_loader.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/authored_map.hpp"
#include "game/content/companion_bodies.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/content/enemy_rig.hpp"
#include "game/sim/enemy_motion.hpp"
#include "game/content/minimap_map.hpp"
#include "game/content/water_map.hpp"
#include "game/sim/anim_layers.hpp"
#include "game/content/boss_intro.hpp"
#include "game/sim/ground_marks.hpp"
#include "game/sim/skill_anim.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/shared_map.hpp"
#include "tests/test.hpp"

using namespace mm;

namespace {

constexpr float TICK = 1.0f / 60.0f;

const game::EnemyCatalog& definitions() {
    static const game::EnemyCatalog catalog = [] {
        std::vector<std::string> problems;
        game::EnemyCatalog loaded = game::loadEnemyCatalog(game::resolveAssetDir("enemies"), problems);
        for (const std::string& p : problems) std::cout << "        " << p << "\n";
        CHECK(problems.empty());
        return loaded;
    }();
    return catalog;
}

Heightfield flatGround() {
    Heightfield hf;
    hf.plateau.x0 = hf.plateau.z0 = -400.0f;
    hf.plateau.x1 = hf.plateau.z1 = 400.0f;
    hf.plateau.height = 10.0f;
    hf.plateau.blend = 20.0f;
    return hf;
}

struct Arena {
    Heightfield hf = flatGround();
    game::WorldSim sim;
    explicit Arena(uint32_t seed = 7, game::ClassId cls = game::ClassId::Klinge)
        : sim(hf, seed, [](float, float, float, std::vector<Collider>&) {}) {
        sim.enemyGroupsTarget = 0;
        sim.setEnemies(&definitions());
        sim.spawnPlayer("Held", {0, 0}, cls);
    }
    int spawn(const char* id, Vec2 at, bool hidden = false) { return sim.spawnEnemy(definitions().enemyIndex(id), at, hidden); }
    void run(float seconds, const game::PlayerInput& in = {}) {
        for (int i = 0; i < int(seconds / TICK); ++i) {
            sim.update(TICK, in);
            for (const auto& n : sim.notices()) notices.push_back(n);
        }
    }
    std::vector<game::RewardNotice> notices;
    bool noticed(game::RewardNotice::Kind kind) const {
        return std::any_of(notices.begin(), notices.end(), [&](const auto& n) { return n.kind == kind; });
    }
};

int abilityIndex(const game::EnemyDef& def, const char* id) {
    for (size_t i = 0; i < def.abilities.size(); ++i)
        if (def.abilities[i].id == id) return int(i);
    return -1;
}

void slay(Arena& arena, int id) {
    game::Actor* a = arena.sim.find(id);
    CHECK(a != nullptr);
    a->threat.add(arena.sim.player().id, 500.0f);
    a->enemy.mode = game::EnemyMode::Fight;
    a->evadeTime = 0;
    a->hp = 0.01f;
    a->fx.bleedTime = 1.0f, a->fx.bleed = 5.0f, a->fx.bleedTick = 0.0f, a->fx.bleedBy = arena.sim.player().id;
    arena.run(0.1f);
}

std::vector<game::EnemyDef> modelledBodies() {
    std::vector<game::EnemyDef> bodies = game::enemyCatalog().enemies;
    bodies.insert(bodies.end(), game::companionBodies().begin(), game::companionBodies().end());
    return bodies;
}

}  // namespace

TEST("Gegner: Definitionen aller Fraktionen laden fehlerfrei und vollstaendig") {
    const game::EnemyCatalog& c = definitions();
    CHECK_EQ(int(c.factions.size()), 6);
    CHECK_EQ(int(c.enemies.size()), 4 * int(c.factions.size()));
    const char* ids[] = {"junk_snatcher", "lookout", "boiler_bruiser", "scrap_baron", "mossling", "reedwalker", "bog_guardian", "mire_warden",
                         "ash_crawler", "patrol_automaton", "furnace_colossus", "forge_overlord",
                         "covenant_acolyte", "shadow_knight", "covenant_sentinel", "covenant_archon",
                         "sky_deckhand", "glider_scout", "boarding_guard", "corsair_admiral",
                         "time_wisp", "void_sentinel", "time_golem", "chronophage_monarch"};
    const game::EnemyRank ranks[] = {game::EnemyRank::Common, game::EnemyRank::Specialist, game::EnemyRank::Elite, game::EnemyRank::Boss};
    for (int i = 0; i < int(std::size(ids)); ++i) {
        const game::EnemyDef* e = c.enemy(c.enemyIndex(ids[i]));
        CHECK(e != nullptr);
        CHECK(e->rank == ranks[i % 4]);
        CHECK(e->loot >= 0);
        CHECK(e->abilities.size() >= 3);
        const bool signature = std::any_of(e->abilities.begin(), e->abilities.end(), [](const auto& a) { return a.signature; });
        CHECK_EQ(signature, e->towering());
        for (const auto& a : e->abilities) CHECK(game::skillAnimTiming(a.anim).length > 0);
    }
    CHECK_EQ(int(c.enemies[size_t(c.enemyIndex("scrap_baron"))].phases.size()), 2);
    CHECK_EQ(int(c.enemies[size_t(c.enemyIndex("mire_warden"))].phases.size()), 2);
    CHECK_EQ(int(c.enemies[size_t(c.enemyIndex("forge_overlord"))].phases.size()), 2);
    CHECK_EQ(int(c.enemies[size_t(c.enemyIndex("covenant_archon"))].phases.size()), 2);
    CHECK_EQ(int(c.enemies[size_t(c.enemyIndex("corsair_admiral"))].phases.size()), 2);
    CHECK_EQ(int(c.enemies[size_t(c.enemyIndex("chronophage_monarch"))].phases.size()), 2);
    CHECK_EQ(int(c.quests.size()), 4 * int(c.factions.size()));
    for (const game::EnemyFaction& f : c.factions) CHECK(f.hideout >= 0);
}

TEST("Gegner: fehlerhafte Definitionen werden mit Fundstelle abgelehnt") {
    game::EnemyCatalog c;
    std::vector<std::string> problems;
    CHECK(!game::addEnemyDefinitions("{ kaputt", c, problems));
    CHECK_EQ(int(problems.size()), 1);
    problems.clear();
    const std::string bad = R"({"faction": {"id": "x", "name": "X"}, "enemies": [{"id": "a", "name": "A", "model": "m", "rank": "riese", "archetype": "melee", "health": 10, "damage": 1, "loot": "fehlt",
        "attack": {"id": "h", "name": "H", "kind": "strike", "anim": "claw_swipe", "windup": 0.4, "cooldown": 1}}]})";
    CHECK(!game::addEnemyDefinitions(bad, c, problems));
    CHECK_EQ(int(problems.size()), 2);
    CHECK(problems[0].find("/enemies/a") != std::string::npos);
    CHECK(c.enemies.empty());
}

TEST("Gegner: Werte aendern sich allein durch die Definitionsdatei") {
    const std::string text = R"({"faction": {"id": "x", "name": "X"}, "props": [{"id": "crystal", "model": "k"}], "enemies": [{"id": "a", "name": "A", "model": "m", "rank": "elite", "archetype": "magic", "health": 321, "damage": 7, "run": 6.5,
        "attack": {"id": "h", "name": "H", "kind": "throw", "missile": "crystal", "anim": "scrap_toss", "windup": 0.4, "cooldown": 1, "range": [0, 12]}}]})";
    game::EnemyCatalog c;
    std::vector<std::string> problems;
    CHECK(game::addEnemyDefinitions(text, c, problems));
    Heightfield hf = flatGround();
    game::WorldSim sim(hf, 3, [](float, float, float, std::vector<Collider>&) {});
    sim.enemyGroupsTarget = 0;
    sim.setEnemies(&c);
    sim.spawnPlayer("Held", {0, 0});
    const int id = sim.spawnEnemy(0, {20, 0});
    CHECK_NEAR(sim.find(id)->maxHp, 321.0f, 0.01f);
    CHECK(sim.find(id)->kind == game::EnemyKind::Brute);
}

TEST("Gegner: Modelle haben drei Stufen, das Skelett und bleiben im Dreiecksbudget") {
    for (const game::EnemyDef& e : modelledBodies()) {
        const std::string path = game::resolveAssetPath(e.model);
        CHECK(!path.empty());
        GlbAsset model;
        CHECK(loadGlbAsset(path, model));
        size_t triangles[3] = {0, 0, 0};
        for (const auto& p : model.primitives)
            for (int lod = 0; lod < 3; ++lod)
                if (p.nodeName == "LOD" + std::to_string(lod)) triangles[lod] += p.mesh.indices.size() / 3;
        CHECK(triangles[0] > 5000 && triangles[0] <= 160000);
        CHECK(triangles[1] > 0 && triangles[1] < triangles[0] / 2);
        CHECK(triangles[2] > 0 && triangles[2] <= (e.model.find("storm_golem") != std::string::npos ? 5200 : 3000));
        std::set<std::string> bones;
        for (const auto& skin : model.skins) bones.insert(skin.jointNames.begin(), skin.jointNames.end());
        for (const char* need : {"pelvis", "chest", "head", "hand_l", "hand_r", "foot_l", "foot_r"}) CHECK(bones.count(need) == 1);
    }
}

TEST("Gegner: jede Animation ist stetig, endlich und endet neutral") {
    for (int k = int(game::SkillAnim::None) + 1; k < int(game::SkillAnim::Total); ++k) {
        const auto anim = game::SkillAnim(k);
        const auto& tm = game::skillAnimTiming(anim);
        CHECK(tm.release > 0 && tm.impact() < tm.length);
        const float step = 1.0f / 120.0f;
        game::SkillPose last = game::enemySkillPose(anim, 0);
        for (float t = step; t < tm.length; t += step) {
            const game::SkillPose p = game::enemySkillPose(anim, t);
            for (auto field : {&game::SkillPose::spinePitch, &game::SkillPose::rFwd, &game::SkillPose::lFwd, &game::SkillPose::drop, &game::SkillPose::hop}) {
                CHECK(std::isfinite(p.*field));
                CHECK(std::abs((p.*field) * p.weight - (last.*field) * last.weight) < 0.75f);
            }
            last = p;
        }
        CHECK(last.weight < 0.15f);
    }
}

TEST("Gegner: Schrottdieb lauert verborgen und springt erst bei Annaeherung heraus") {
    Arena arena;
    const int id = arena.spawn("junk_snatcher", {15, 0}, true);
    arena.run(2.0f);
    CHECK(arena.sim.find(id)->enemy.hidden());
    CHECK(arena.sim.aimAssist(arena.sim.player(), {1, 0}, 40.0f, false) == nullptr);
    game::MapView view;
    view.radiusPx = 200.0f;
    game::MapMarkers markers;
    game::selectActorMarkers(view, arena.sim.actors(), arena.sim.player().id, false, markers);
    for (int i = 0; i < markers.count; ++i) CHECK(markers.items[size_t(i)].kind != game::MapMarkerKind::Hostile);
    arena.sim.player().anim.pos.x = 10.5f;
    arena.run(0.1f);
    CHECK(arena.sim.find(id)->enemy.mode == game::EnemyMode::Emerging);
    CHECK(arena.sim.find(id)->anim.skillAnim == game::SkillAnim::EnemySpawn);
    arena.run(6.0f);
    CHECK(arena.sim.player().hp < arena.sim.player().maxHp);
}

TEST("Gegner: Alarm ruft Verbuendete, Leine bringt sie heim und heilt") {
    Arena arena;
    const int scout = arena.spawn("lookout", {20, 0}), near = arena.spawn("junk_snatcher", {38, 0}), far = arena.spawn("junk_snatcher", {90, 0});
    arena.run(1.0f);
    CHECK(!arena.sim.find(scout)->threat.empty());
    CHECK(!arena.sim.find(near)->threat.empty());
    CHECK(arena.sim.find(far)->threat.empty());
    arena.sim.find(scout)->hp = 40;
    arena.sim.player().anim.pos = {-120, 10, 0};
    arena.run(8.0f);
    const game::Actor* back = arena.sim.find(scout);
    CHECK(back != nullptr);
    if (!back) return;
    CHECK(back->threat.empty());
    CHECK_NEAR(back->hp, back->maxHp, 0.01f);
}

TEST("Gegner: Spaeher haelt Abstand, wirft Kristalle und legt Fallen, die festhalten") {
    Arena arena;
    const int id = arena.spawn("lookout", {11, 0});
    bool thrown = false, trapped = false;
    for (int i = 0; i < int(14.0f / TICK); ++i) {
        arena.sim.update(TICK, {});
        arena.sim.player().hp = arena.sim.player().maxHp;
        for (const auto& p : arena.sim.projectiles()) thrown |= p.missile == definitions().propIndex("crystal");
        if (!arena.sim.traps().empty() && !trapped && arena.sim.traps()[0].arming <= 0) {
            arena.sim.player().anim.pos = arena.sim.traps()[0].pos;
            arena.sim.update(TICK, {});
            trapped = arena.sim.player().fx.slowTime > 0 && arena.sim.player().fx.slow > 0.5f;
        }
    }
    CHECK(thrown);
    CHECK(trapped);
    CHECK(length(Vec2{arena.sim.find(id)->anim.pos.x - arena.sim.player().anim.pos.x, arena.sim.find(id)->anim.pos.z - arena.sim.player().anim.pos.z}) > 4.0f);
}

TEST("Gegner: Kesselschlag wird angekuendigt, trifft nach dem Ausholen und laesst sich ausweichen") {
    Arena arena(11, game::ClassId::Bollwerk);
    const int id = arena.spawn("boiler_bruiser", {3, 0});
    const game::EnemyDef& def = *definitions().enemy(definitions().enemyIndex("boiler_bruiser"));
    const int slam = abilityIndex(def, "kesselschlag");
    CHECK(slam > 0);
    arena.run(1.2f);
    CHECK(arena.sim.commandEnemy(id, slam));
    float wait = 0;
    while (arena.sim.telegraphs().empty() && wait < 4.0f) arena.sim.update(TICK, {}), wait += TICK;
    CHECK(!arena.sim.telegraphs().empty());
    const float before = arena.sim.player().hp = arena.sim.player().maxHp;
    arena.run(def.abilities[size_t(slam)].windup * 0.8f);
    CHECK_NEAR(arena.sim.player().hp, before, 0.01f);
    arena.run(def.abilities[size_t(slam)].windup * 0.3f);
    CHECK(arena.sim.player().hp < before - def.damage);

    Arena safe(11, game::ClassId::Bollwerk);
    const int other = safe.spawn("boiler_bruiser", {3, 0});
    safe.run(1.2f);
    safe.sim.commandEnemy(other, slam);
    wait = 0;
    while (safe.sim.telegraphs().empty() && wait < 4.0f) safe.sim.update(TICK, {}), wait += TICK;
    safe.sim.player().hp = safe.sim.player().maxHp;
    safe.sim.player().anim.pos.x -= 8.0f;
    safe.run(def.abilities[size_t(slam)].windup * 1.05f);
    CHECK_NEAR(safe.sim.player().hp, safe.sim.player().maxHp, 0.01f);
}

TEST("Gegner: jede Faehigkeit jedes Rostbuben laeuft durch und hinterlaesst keinen haengenden Zustand") {
    for (size_t e = 0; e < definitions().enemies.size(); ++e) {
        const game::EnemyDef& def = definitions().enemies[e];
        for (size_t k = 0; k < def.abilities.size(); ++k) {
            Arena arena(uint32_t(100 + 10 * e + k));
            const float distance = std::max(1.5f, 0.5f * (def.abilities[k].range.min + std::min(def.abilities[k].range.max, 12.0f)));
            const int id = arena.sim.spawnEnemy(int(e), {distance, 0});
            arena.sim.commandEnemy(id, int(k));
            bool used = false;
            for (int i = 0; i < int(8.0f / TICK); ++i) {
                arena.sim.player().hp = arena.sim.player().maxHp;
                arena.sim.update(TICK, {});
                const game::Actor* a = arena.sim.find(id);
                CHECK(a != nullptr);
                used |= a->enemy.ability == int(k);
                CHECK(std::isfinite(a->anim.pos.x) && std::isfinite(a->anim.pos.y));
            }
            CHECK(used);
            for (const auto& t : arena.sim.telegraphs()) CHECK(t.tick > 0 || t.time <= t.windup + TICK);
            CHECK(arena.sim.telegraphs().size() < 24);
        }
    }
}

TEST("Gegner: Schrottbaron wechselt bei 66 und 33 Prozent die Phase und ruft Helfer") {
    Arena arena(5, game::ClassId::Bollwerk);
    const int id = arena.spawn("scrap_baron", {4, 0});
    const int snatcher = definitions().enemyIndex("junk_snatcher");
    auto live = [&](float seconds) {
        for (int i = 0; i < int(seconds / TICK); ++i) {
            arena.sim.player().hp = arena.sim.player().maxHp;
            arena.sim.update(TICK, {});
        }
    };
    live(3.0f);
    CHECK_EQ(arena.sim.find(id)->enemy.phase, 0);
    arena.sim.find(id)->hp = arena.sim.find(id)->maxHp * 0.6f;
    bool ring = false;
    for (int i = 0; i < 600; ++i) {
        live(TICK * 1.01f);
        for (const auto& t : arena.sim.telegraphs()) ring |= t.shape == game::Telegraph::Ring;
    }
    CHECK_EQ(arena.sim.find(id)->enemy.phase, 1);
    CHECK(ring);
    CHECK(!arena.sim.announcement().empty());
    arena.sim.find(id)->hp = arena.sim.find(id)->maxHp * 0.3f;
    live(8.0f);
    CHECK_EQ(arena.sim.find(id)->enemy.phase, 2);
    const auto helpers = std::count_if(arena.sim.actors().begin(), arena.sim.actors().end(), [&](const auto& a) { return a.enemy.def == snatcher; });
    CHECK(helpers >= 2);
    CHECK(arena.sim.find(id)->damageMul > 1.1f);
}

TEST("Gegner: ein Boss stellt sich einmal vor und ist dabei nicht zu verletzen") {
    Arena arena(5, game::ClassId::Bollwerk);
    const int id = arena.spawn("corsair_admiral", {6, 0});
    for (int i = 0; i < 120 && arena.sim.find(id)->enemy.presenting <= 0; ++i) arena.sim.update(TICK, {});
    CHECK(arena.sim.find(id)->enemy.presenting > game::BOSS_INTRO_SECONDS * 0.9f);
    std::vector<game::GroundMark> marks;
    game::appendBossBoundaries(arena.sim, marks);
    CHECK_EQ(marks.size(), size_t(1));
    CHECK_NEAR(marks[0].radius, arena.sim.enemyDef(*arena.sim.find(id))->leash, 0.01f);
    const Vec3 at = arena.sim.find(id)->anim.pos;
    for (int i = 0; i < int(2.0f / TICK); ++i) arena.sim.update(TICK, {});
    CHECK(length(arena.sim.find(id)->anim.pos - at) < 0.5f);
    CHECK_NEAR(arena.sim.find(id)->hp, arena.sim.find(id)->maxHp, 0.5f);
    for (int i = 0; i < int(4.0f / TICK); ++i) arena.sim.player().hp = arena.sim.player().maxHp, arena.sim.update(TICK, {});
    CHECK_EQ(arena.sim.find(id)->enemy.presenting, 0.0f);
    CHECK(arena.sim.find(id)->enemy.presented);
}

TEST("Bossauftritt: Name und Titel stehen getrennt, die Kamera bleibt vor dem Boss") {
    const game::BossTitle title = game::bossTitleOf("Ferrum, der Schmiedeherr");
    CHECK_EQ(title.name, std::string("Ferrum"));
    CHECK_EQ(title.rank, std::string("Der Schmiedeherr"));
    CHECK_EQ(game::bossTitleOf("Namenlos").rank, std::string());
    for (int k = 0; k <= 20; ++k) {
        const float share = float(k) / 20.0f;
        const game::EntranceView view = game::bossIntroView(share, {3, 1, 5}, 0.7f, 3.0f);
        const Vec3 way = view.eye - Vec3{3, 1, 5};
        CHECK(way.x * std::sin(0.7f) + way.z * std::cos(0.7f) > 1.5f);
        CHECK(way.y > 0.2f);
    }
    CHECK_EQ(game::bossTitleShown(0.0f), 0.0f);
    CHECK_NEAR(game::bossTitleShown(0.6f), 1.0f, 1e-4f);
    CHECK_EQ(game::letterboxShare(4.2f, 0.0f), 0.0f);
}

TEST("Gegner: Leben waechst mit der Gruppe in der Naehe") {
    Arena alone(3), group(3);
    group.sim.fillParty(5);
    const int single = alone.spawn("scrap_baron", {8, 0}), many = group.spawn("scrap_baron", {8, 0});
    alone.run(0.3f), group.run(0.3f);
    const game::EnemyDef& def = *definitions().enemy(definitions().enemyIndex("scrap_baron"));
    CHECK_NEAR(alone.sim.find(single)->maxHp, def.health, 0.5f);
    CHECK_NEAR(group.sim.find(many)->maxHp, def.health * (1.0f + 4.0f * def.partyHealth), 1.0f);
}

TEST("Gegner: Modell folgt der Animation mit den Fuessen am Boden, auch gefallen") {
    static const game::HumanoidAnimator animator;
    Heightfield hf = flatGround();
    game::Ground ground;
    ground.hf = &hf;
    for (const game::EnemyDef& e : modelledBodies()) {
        GlbAsset asset;
        CHECK(loadGlbAsset(game::resolveAssetPath(e.model), asset));
        const game::EnemyRig rig = game::buildEnemyRig(asset.skins.front());
        CHECK(rig.valid());
        if (!rig.legs.empty() || rig.core >= 0 || e.posture.hover > 0) continue;
        for (const float speed : {0.0f, 1.5f, 4.5f}) {
            game::CharacterState s;
            s.pos = {0, 10, 0};
            s.scale = e.scale;
            s.velocity = {0, speed};
            s.walkPhase = 0.3f;
            Pose pose;
            Mat4 root;
            std::vector<Mat4> world;
            animator.evaluate(s, ground, pose, root);
            game::poseEnemy(rig, e, s, pose, root, world);
            const float lowest = std::min(world[size_t(rig.foot[0])].m[13], world[size_t(rig.foot[1])].m[13]);
            const game::HumanoidRig& human = game::humanoidRig();
            std::vector<Mat4> reference;
            computeWorld(human.skel, pose, root, reference);
            CHECK_NEAR(lowest, std::min(reference[size_t(human.foot[0])].m[13], reference[size_t(human.foot[1])].m[13]), 0.01f);
            CHECK(world[size_t(rig.find("head"))].m[13] > 10.0f + 0.7f * e.scale);
            s.action = game::Action::Death;
            s.actionTime = e.motions ? e.motions->death.seconds : game::actionDuration(game::Action::Death);
            animator.evaluate(game::bodyBeneath(e.motions.get(), s), ground, pose, root);
            game::poseEnemy(rig, e, s, pose, root, world);
            const game::PartShift shape = game::shapeInDeath(e.motions.get(), s);
            const float sunk = shape[game::SHAPE_SUNK] * e.scale;
            const bool dissolved = shape[game::SHAPE_WIDTH] <= -1.0f;
            CHECK(dissolved || world[size_t(rig.find("head"))].m[13] < 10.0f + 1.25f * e.scale);
            for (const Mat4& m : world) CHECK(std::isfinite(m.m[13]) && m.m[13] > 9.6f - sunk);
        }
    }
}

TEST("Gegner: Niederlage bringt Erfahrung, Beute und Stufenaufstieg") {
    Arena arena;
    const int id = arena.spawn("scrap_baron", {4, 0});
    const float gear = arena.sim.gearScore();
    slay(arena, id);
    CHECK(!arena.sim.find(id)->alive());
    CHECK(arena.sim.progress().level >= 5);
    CHECK(arena.sim.progress().coins >= 90);
    CHECK(arena.sim.progress().items[size_t(definitions().itemIndex("baronsfaust"))] == 1);
    CHECK(arena.sim.gearScore() > gear + 0.07f);
    CHECK(arena.noticed(game::RewardNotice::Experience));
    CHECK(arena.noticed(game::RewardNotice::LevelUp));
    CHECK(arena.noticed(game::RewardNotice::Item));
}

TEST("Gegner: Simulation mit allen Rostbuben ist deterministisch") {
    auto trace = [] {
        Arena arena(42, game::ClassId::Bollwerk);
        arena.spawn("junk_snatcher", {6, 2});
        arena.spawn("lookout", {12, -3});
        arena.spawn("boiler_bruiser", {9, 5});
        arena.spawn("scrap_baron", {14, 0});
        game::PlayerInput in;
        in.attack = true;
        in.aim = {1, 0};
        arena.run(12.0f, in);
        float sum = 0;
        for (const auto& a : arena.sim.actors()) sum += a.anim.pos.x * 3.1f + a.anim.pos.z * 7.7f + a.hp + a.anim.yaw;
        return sum;
    };
    const float first = trace();
    CHECK(first == trace());
}

struct Streets {
    std::unique_ptr<game::MapPlan> map = std::make_unique<game::MapPlan>();
    std::unique_ptr<game::AuthoredMapData> data = std::make_unique<game::AuthoredMapData>();
    std::unique_ptr<game::WorldSim> sim;
    explicit Streets(game::MapId id, uint32_t seed = 9) {
        CHECK(mmtest::copyMap(id, *map, *data));
        sim = std::make_unique<game::WorldSim>(map->hf, seed, [](float, float, float, std::vector<Collider>&) {});
        sim->setAuthoredCollision(&data->collision);
        sim->setMap(map.get());
        sim->enemyGroupsTarget = 0;
        sim->setEnemies(&definitions());
        sim->spawnPlayer("Held", map->spawn);
    }
    void step() {
        sim->player().hp = sim->player().maxHp;
        sim->update(TICK, {});
    }
};

bool sameGroups(const game::WorldSim& a, const game::WorldSim& b) {
    if (a.enemyGroups().size() != b.enemyGroups().size()) return false;
    for (size_t i = 0; i < a.enemyGroups().size(); ++i)
        if (a.enemyGroups()[i].def != b.enemyGroups()[i].def || length(a.enemyGroups()[i].at - b.enemyGroups()[i].at) > 0) return false;
    return true;
}

void checkRoaming(game::MapId id) {
    Streets streets(id);
    std::map<int, Vec2> firstSeen;
    float marched = 0;
    int wet = 0;
    bool everyoneLurks = true;
    for (int i = 0; i < int(40.0f / TICK); ++i) {
        streets.step();
        for (const game::EnemyGroup& group : streets.sim->enemyGroups()) {
            const game::RoamingGroup& def = definitions().groups[size_t(group.def)];
            const auto [start, fresh] = firstSeen.try_emplace(group.id, group.at);
            if (fresh) {
                everyoneLurks &= group.ambush;
                CHECK(def.weightOn(streets.map->info().key) > 0);
                CHECK(length(group.at - streets.map->spawn) >= 39.0f);
            }
            marched = std::max(marched, length(group.at - start->second));
        }
        if (i % 30) continue;
        for (const game::Actor& a : streets.sim->actors())
            if (a.enemy.active() && a.alive()) wet += streets.map->water.covers({a.anim.pos.x, a.anim.pos.z}, a.anim.pos.y);
    }
    CHECK(!firstSeen.empty());
    CHECK(everyoneLurks || marched > 6.0f);
    CHECK_EQ(wet, 0);
}

TEST("Gegner: Streifen ziehen durch Aussenbezirk") { checkRoaming(game::MapId::Aussenbezirk); }
TEST("Gegner: Streifen ziehen durch Innenstadt") { checkRoaming(game::MapId::Innenstadt); }
TEST("Gegner: Streifen ziehen durch Hafenviertel") { checkRoaming(game::MapId::Hafenviertel); }
TEST("Gegner: Streifen ziehen durch Industriebezirk") { checkRoaming(game::MapId::Industriebezirk); }
TEST("Gegner: Streifen ziehen durch die Tiefe") { checkRoaming(game::MapId::DieTiefe); }
TEST("Gegner: Streifen ziehen durch Wissenschaftsbezirk") { checkRoaming(game::MapId::Wissenschaftsbezirk); }
TEST("Gegner: Streifen ziehen durch Atoxic") { checkRoaming(game::MapId::Atoxic); }

TEST("Gegner: Streifen entstehen bei gleichem Startwert gleich und bei anderem anders") {
    Streets first(game::MapId::Aussenbezirk, 9), again(game::MapId::Aussenbezirk, 9), other(game::MapId::Aussenbezirk, 10);
    for (int i = 0; i < int(12.0f / TICK); ++i) first.step(), again.step(), other.step();
    CHECK(!first.sim->enemyGroups().empty());
    CHECK(sameGroups(*first.sim, *again.sim));
    CHECK(!sameGroups(*first.sim, *other.sim));
}

TEST("Gegner: eine besiegte Streife verschwindet und spaeter zieht eine neue durch das Gebiet") {
    Streets streets(game::MapId::Aussenbezirk);
    game::WorldSim& sim = *streets.sim;
    for (int i = 0; i < int(30.0f / TICK) && sim.enemyGroups().empty(); ++i) streets.step();
    CHECK(!sim.enemyGroups().empty());
    if (sim.enemyGroups().empty()) return;
    const int beaten = sim.enemyGroups().front().id;
    const std::vector<int> members = sim.enemyGroups().front().members;
    for (const int id : members) {
        game::Actor* a = sim.find(id);
        a->threat.add(sim.player().id, 500.0f);
        a->hp = 0.01f;
        a->fx.bleedTime = 1.0f, a->fx.bleed = 5.0f, a->fx.bleedTick = 0.0f, a->fx.bleedBy = sim.player().id;
    }
    streets.step();
    for (const int id : members) CHECK(!sim.find(id)->alive());
    auto present = [&] { return std::any_of(sim.enemyGroups().begin(), sim.enemyGroups().end(), [&](const auto& g) { return g.id == beaten; }); };
    auto newer = [&] { return std::any_of(sim.enemyGroups().begin(), sim.enemyGroups().end(), [&](const auto& g) { return g.id > beaten; }); };
    for (int i = 0; i < int(90.0f / TICK) && (present() || !newer()); ++i) streets.step();
    CHECK(!present());
    CHECK(newer());
}

TEST("Gegner: jede Gruppe und Praesenz verweist auf Gegner der eigenen Fraktion") {
    const game::EnemyCatalog& c = definitions();
    std::set<int> fielded;
    for (const game::RoamingGroup& group : c.groups) {
        CHECK(!group.members.empty());
        for (const game::GroupMember& m : group.members) {
            CHECK_EQ(c.enemies[size_t(m.enemy)].faction, group.faction);
            CHECK(m.max >= m.min && m.max > 0);
            fielded.insert(m.enemy);
        }
        for (const game::GroupPresence& p : group.presence) CHECK(c.factions[size_t(group.faction)].groupsOn(p.map) > 0);
    }
    CHECK_EQ(int(fielded.size()), int(c.enemies.size()));
}

TEST("Gegner: Wasserkarte trifft nur, was unter dem Wasserspiegel steht") {
    game::WaterMap water;
    CHECK(!water.covers({1, 1}, 0));
    water.build({{{0, 2, 0}, {10, 2, 0}, {0, 2, 10}}});
    CHECK(water.covers({2, 2}, 1.0f));
    CHECK(!water.covers({9, 9}, 1.0f));
    CHECK(!water.covers({2, 2}, 6.0f));
}

float damageShare(const char* id, Vec2 from, float overheated) {
    Arena arena;
    const int enemy = arena.spawn(id, {30, 0});
    game::Actor& a = *arena.sim.find(enemy);
    a.anim.yaw = 0;
    a.enemy.overheated = overheated;
    return arena.sim.enemyDamageShare(a, Vec2{a.anim.pos.x, a.anim.pos.z} + from);
}

TEST("Gegner: Aschenpanzer haelt vorn, gibt von hinten nach und steht ueberhitzt offen") {
    const game::EnemyDef& def = *definitions().enemy(definitions().enemyIndex("furnace_colossus"));
    const float front = damageShare("furnace_colossus", {0, 3}, 0), back = damageShare("furnace_colossus", {0, -3}, 0), open = damageShare("furnace_colossus", {0, 3}, 2.0f);
    CHECK(front > 0);
    CHECK_NEAR(front / back, (1.0f - def.armour.front) / (1.0f - def.armour.back), 0.01f);
    CHECK_NEAR(open / front, def.heat.exposed / (1.0f - def.armour.front), 0.01f);
}

TEST("Gegner: Aschenspul ueberhitzt im Kampf, haelt still und kuehlt wieder ab") {
    for (const char* id : {"ash_crawler", "patrol_automaton", "furnace_colossus", "forge_overlord"}) {
        Arena arena(21, game::ClassId::Bollwerk);
        const int enemy = arena.spawn(id, {3, 0});
        const game::EnemyDef& def = *definitions().enemy(definitions().enemyIndex(id));
        CHECK(def.heat.active());
        float waited = 0, hot = 0;
        bool acted = false, cooled = false, discharged = false;
        for (; waited < 60.0f && !(cooled && (def.heat.cast < 0 || discharged)); waited += TICK) {
            arena.sim.player().hp = arena.sim.player().maxHp;
            arena.sim.update(TICK, {});
            const game::Actor& a = *arena.sim.find(enemy);
            if (a.enemy.overheated > 0) hot += TICK, acted |= a.enemy.ability >= 0;
            else cooled |= hot > 0;
            discharged |= cooled && a.enemy.ability >= 0 && a.enemy.ability == def.heat.cast;
        }
        CHECK(cooled);
        CHECK(!acted);
        CHECK_NEAR(hot, def.heat.seconds, 0.2f);
        CHECK_EQ(discharged, def.heat.cast >= 0);
    }
}

TEST("Gegner: Aschenkriecher setzt vier Beine, ohne sie zu dehnen oder zu rutschen") {
    const game::EnemyDef& e = *game::enemyCatalog().enemy(game::enemyCatalog().enemyIndex("ash_crawler"));
    GlbAsset asset;
    CHECK(loadGlbAsset(game::resolveAssetPath(e.model), asset));
    const game::EnemyRig rig = game::buildEnemyRig(asset.skins.front());
    CHECK_EQ(int(rig.legs.size()), 4);
    auto place = [](const Mat4& m) { return Vec3{m.m[12], m.m[13], m.m[14]}; };
    auto pose = [&](const game::CharacterState& s) {
        std::vector<Mat4> world;
        game::poseEnemy(rig, e, s, Pose{}, Mat4{}, world);
        for (const game::EnemyRig::Leg& leg : rig.legs) {
            const Vec3 hip = place(rig.joints[size_t(leg.hip)].bind), knee = place(rig.joints[size_t(leg.knee)].bind), foot = place(rig.joints[size_t(leg.foot)].bind);
            CHECK_NEAR(length(place(world[size_t(leg.hip)]) - place(world[size_t(leg.knee)])), length(hip - knee), 0.002f);
            CHECK_NEAR(length(place(world[size_t(leg.foot)]) - place(world[size_t(leg.knee)])), length(foot - knee), 0.002f);
        }
        for (const Mat4& m : world)
            for (const float v : m.m) CHECK(std::isfinite(v));
        return world;
    };
    game::CharacterState walk;
    walk.velocity = {0, e.walk};
    float slip = 0;
    std::vector<Mat4> last;
    const float travelPerCycle = game::actorStepLength(e.walk) * 2.0f * e.stride;
    for (int i = 0; i <= 20; ++i) {
        walk.walkPhase = 0.02f + 0.02f * float(i);
        const std::vector<Mat4> now = pose(walk);
        const int foot = rig.legs[0].foot;
        if (!last.empty()) slip = std::max(slip, std::abs(place(now[size_t(foot)]).z - place(last[size_t(foot)]).z + 0.02f * travelPerCycle));
        last = now;
    }
    CHECK(slip < 0.004f);
    for (int k = int(game::SkillAnim::None) + 1; k < int(game::SkillAnim::Total); ++k) {
        game::CharacterState act;
        act.action = game::Action::Skill;
        act.skillAnim = game::SkillAnim(k);
        const float length = game::skillAnimTiming(act.skillAnim).length;
        for (float t = 0; t < length; t += 0.05f) act.actionTime = t, pose(act);
    }
    game::CharacterState fallen;
    const Vec3 standing = place(pose(fallen)[size_t(rig.find("pelvis"))]);
    fallen.action = game::Action::Death;
    fallen.actionTime = e.motions->death.seconds;
    CHECK(place(pose(fallen)[size_t(rig.find("pelvis"))]).y < standing.y - 0.2f);
}

TEST("Gegner: unbekannte Requisiten werden abgelehnt") {
    const std::string bad = R"({"faction": {"id": "x", "name": "X"}, "enemies": [{"id": "a", "name": "A", "model": "m", "rank": "elite", "archetype": "magic", "health": 321, "damage": 7,
        "attack": {"id": "h", "name": "H", "kind": "throw", "missile": "fehlt", "anim": "scrap_toss", "windup": 0.4, "cooldown": 1, "range": [0, 12]}}]})";
    game::EnemyCatalog fresh;
    std::vector<std::string> problems;
    CHECK(!game::addEnemyDefinitions(bad, fresh, problems));
    CHECK(!problems.empty() && problems[0].find("missile") != std::string::npos);
}

TEST("Gegner: Moorzirkel waechst nach, sobald er eine Weile nicht getroffen wird") {
    Arena arena;
    const int moss = arena.spawn("mossling", {40, 0}), thief = arena.spawn("junk_snatcher", {-40, 0});
    for (int id : {moss, thief}) arena.sim.find(id)->hp *= 0.5f, arena.sim.find(id)->regenDelay = 60.0f;
    arena.run(2.0f);
    CHECK_NEAR(arena.sim.find(moss)->hp, 0.5f * arena.sim.find(moss)->maxHp, 0.5f);
    arena.run(6.0f);
    CHECK(arena.sim.find(moss)->hp > 0.62f * arena.sim.find(moss)->maxHp);
    CHECK_NEAR(arena.sim.find(thief)->hp, 0.5f * arena.sim.find(thief)->maxHp, 0.5f);
}

TEST("Gegner: Sporenstoss hinterlaesst einen Pfuhl, der Helden bremst und verletzt und das Moor heilt") {
    Arena arena;
    const int id = arena.spawn("mossling", {1.5f, 0});
    const game::EnemyDef& def = *definitions().enemy(definitions().enemyIndex("mossling"));
    arena.run(1.2f);
    CHECK(arena.sim.commandEnemy(id, abilityIndex(def, "sporenstoss")));
    for (int i = 0; i < int(4.0f / TICK) && arena.sim.pools().empty(); ++i) arena.sim.update(TICK, {});
    CHECK_EQ(int(arena.sim.pools().size()), 1);
    if (arena.sim.pools().empty()) return;
    const Vec3 pool = arena.sim.pools()[0].pos;
    const auto moss = [&]() -> game::Actor& { return *arena.sim.find(id); };
    moss().fx.stunTime = 20.0f;
    moss().anim.pos = pool;
    moss().hp = 0.4f * moss().maxHp;
    const float wounded = moss().hp;
    arena.sim.player().fx = {};
    arena.sim.player().anim.pos = pool + Vec3{1.6f, 0, 0};
    const float before = arena.sim.player().hp;
    arena.run(1.6f);
    CHECK(arena.sim.player().hp < before);
    CHECK(arena.sim.player().fx.slow > 0.2f);
    CHECK(arena.sim.find(id)->hp > wounded);
    arena.run(7.0f);
    CHECK(std::none_of(arena.sim.pools().begin(), arena.sim.pools().end(), [&](const auto& p) { return length(p.pos - pool) < 0.01f; }));
}

TEST("Gegner: Schilfgaenger segnet nur verletzte Verbuendete der eigenen Fraktion") {
    Arena arena;
    const int healer = arena.spawn("reedwalker", {12, 0}), guard = arena.spawn("bog_guardian", {14, 4}), thief = arena.spawn("junk_snatcher", {14, -4});
    const game::EnemyDef& def = *definitions().enemy(definitions().enemyIndex("reedwalker"));
    const int blessing = abilityIndex(def, "moossegen");
    CHECK(blessing > 0);
    for (int id : {guard, thief}) arena.sim.find(id)->hp *= 0.4f;
    CHECK(arena.sim.commandEnemy(healer, blessing));
    for (int i = 0; i < int(5.0f / TICK) && arena.sim.find(guard)->enemy.mendTime <= 0; ++i) arena.sim.update(TICK, {});
    CHECK(arena.sim.find(guard)->enemy.mendTime > 0);
    CHECK_EQ(arena.sim.find(thief)->enemy.mendTime, 0.0f);
    CHECK_NEAR(arena.sim.find(guard)->enemy.mend, def.abilities[size_t(blessing)].mend / def.abilities[size_t(blessing)].duration, 1e-4f);
}

TEST("Gegner: kurze Beine machen kuerzere Schritte") {
    Arena arena;
    const int moss = arena.spawn("mossling", {40, 0});
    const game::EnemyDef& def = *definitions().enemy(definitions().enemyIndex("mossling"));
    CHECK(def.stride < 0.8f);
    float travelled = 0, cycles = 0;
    arena.sim.find(moss)->threat.add(arena.sim.player().id, 500.0f);
    arena.sim.find(moss)->enemy.mode = game::EnemyMode::Fight;
    for (int i = 0; i < 120; ++i) {
        const game::Actor before = *arena.sim.find(moss);
        arena.sim.update(TICK, {});
        const game::Actor& after = *arena.sim.find(moss);
        travelled += length(after.anim.pos - before.anim.pos);
        const float step = after.anim.walkPhase - before.anim.walkPhase;
        cycles += step < -0.5f ? step + 1.0f : std::max(step, 0.0f);
    }
    CHECK(cycles > 0.5f);
    CHECK(travelled / cycles < 2.4f);
}

namespace {
const game::EnemyDef& enemyNamed(const char* id) { return *definitions().enemy(definitions().enemyIndex(id)); }

void strike(Arena& arena, int target, float amount) {
    const auto a = [&]() -> game::Actor& { return *arena.sim.find(target); };
    a().fx.bleed = amount / arena.sim.enemyDamageShare(a(), Vec2{a().anim.pos.x, a().anim.pos.z});
    a().fx.bleedTime = 1.0f, a().fx.bleedTick = 0.0f, a().fx.bleedBy = arena.sim.player().id;
    arena.sim.update(TICK, {});
    a().fx.bleedTime = 0;
}

void provoke(Arena& arena, int target) {
    game::Actor& a = *arena.sim.find(target);
    a.threat.add(arena.sim.player().id, 5.0f);
    a.enemy.mode = game::EnemyMode::Fight;
}
}  // namespace

TEST("Gegner: Barriere schuetzt das Leben, bricht mit Taumeln und laedt sich nach einer Pause auf") {
    for (const char* id : {"covenant_acolyte", "shadow_knight", "covenant_sentinel", "covenant_archon"}) {
        Arena arena(11, game::ClassId::Bollwerk);
        const game::EnemyDef& def = enemyNamed(id);
        const int enemy = arena.spawn(id, {26, 0});
        arena.run(0.1f);
        const float full = def.barrier.strength * def.health;
        CHECK(def.barrier.active());
        CHECK_NEAR(arena.sim.find(enemy)->enemy.barrier, full, 0.5f);
        provoke(arena, enemy);
        strike(arena, enemy, full * 0.4f);
        CHECK_NEAR(arena.sim.find(enemy)->hp, def.health, 0.5f);
        CHECK(arena.sim.find(enemy)->enemy.barrier < full * 0.7f);
        strike(arena, enemy, full * 1.2f);
        const auto broken = [&]() -> const game::Actor& { return *arena.sim.find(enemy); };
        CHECK(broken().hp < def.health);
        CHECK(broken().enemy.barrier <= 0);
        CHECK(broken().enemy.staggered > 0);
        CHECK(broken().anim.skillAnim == game::SkillAnim::BarrierBreak);
        const Vec2 side{broken().anim.pos.x + std::sin(broken().anim.yaw), broken().anim.pos.z + std::cos(broken().anim.yaw)};
        CHECK_NEAR(arena.sim.enemyDamageShare(broken(), side), (1.0f - game::defenseReduction(def.defense)) * def.barrier.exposed, 0.001f);
        float reeled = 0;
        for (; arena.sim.find(enemy)->enemy.staggered > 0 && reeled < 10.0f; reeled += TICK) {
            CHECK(arena.sim.find(enemy)->enemy.ability < 0);
            arena.sim.player().hp = arena.sim.player().maxHp;
            arena.sim.update(TICK, {});
        }
        CHECK_NEAR(reeled, def.barrier.stagger, 0.2f);
        for (float t = 0; t < def.barrier.delay + def.barrier.recharge + 1.0f; t += TICK) {
            arena.sim.player().hp = arena.sim.player().maxHp;
            arena.sim.update(TICK, {});
        }
        CHECK(arena.sim.find(enemy)->enemy.barrier > 0.9f * full);
    }
}

TEST("Gegner: gebrochene Barriere unterbricht das letzte Urteil und loescht seine Ankuendigung") {
    Arena arena(12, game::ClassId::Bollwerk);
    const game::EnemyDef& def = enemyNamed("covenant_archon");
    const int enemy = arena.spawn("covenant_archon", {7, 0});
    provoke(arena, enemy);
    arena.sim.commandEnemy(enemy, abilityIndex(def, "letztes_urteil"));
    arena.run(1.0f);
    CHECK_EQ(arena.sim.find(enemy)->enemy.ability, abilityIndex(def, "letztes_urteil"));
    CHECK_EQ(int(arena.sim.telegraphs().size()), 1);
    strike(arena, enemy, def.health);
    arena.run(0.1f);
    CHECK(arena.sim.find(enemy)->enemy.ability < 0);
    CHECK(arena.sim.find(enemy)->enemy.staggered > 0);
    CHECK(arena.sim.telegraphs().empty());
}

TEST("Gegner: Fluchmale zehren, machen verwundbar und entladen sich beim fuenften Mal") {
    Arena arena(13, game::ClassId::Bollwerk);
    const game::EnemyDef& def = enemyNamed("covenant_acolyte");
    const int enemy = arena.spawn("covenant_acolyte", {8, 0});
    provoke(arena, enemy);
    int most = 0;
    bool drained = false, burst = false;
    for (float t = 0; t < 60.0f && !burst; t += TICK) {
        const auto hero = [&]() -> game::Actor& { return arena.sim.player(); };
        const int before = hero().fx.curse.marks;
        const float healthBefore = hero().hp = hero().maxHp;
        if (arena.sim.find(enemy)->enemy.ability < 0) arena.sim.commandEnemy(enemy, 0);
        arena.sim.update(TICK, {});
        const game::CurseState& curse = arena.sim.player().fx.curse;
        most = std::max(most, curse.marks);
        if (curse.marks > 0) CHECK_NEAR(curse.vulnerability(), 1.0f + def.attack().curse.weaken * float(curse.marks), 0.001f);
        drained |= curse.marks == before && before > 0 && arena.sim.player().hp < healthBefore;
        burst = before == game::MAX_CURSE_MARKS - 1 && curse.marks == 0 && arena.sim.player().hp < healthBefore - def.damage;
    }
    CHECK_EQ(most, game::MAX_CURSE_MARKS - 1);
    CHECK(drained);
    CHECK(burst);
}

TEST("Gegner: Fluch weicht mit der Zeit, mit dem Tod des Urhebers oder Helden und beim Bruch einer Barriere") {
    const auto cursedArena = [](Arena& arena) {
        const int enemy = arena.spawn("covenant_acolyte", {30, 0});
        game::CurseState& curse = arena.sim.player().fx.curse;
        curse.marks = 3, curse.left = 4.0f, curse.tick = 1.0f, curse.by = enemy;
        return enemy;
    };
    Arena waiting(14);
    cursedArena(waiting);
    waiting.run(3.5f);
    CHECK_EQ(waiting.sim.player().fx.curse.marks, 3);
    waiting.run(0.8f);
    CHECK_EQ(waiting.sim.player().fx.curse.marks, 0);

    Arena killing(14);
    slay(killing, cursedArena(killing));
    Arena breaking(14);
    const int warded = cursedArena(breaking);
    strike(breaking, warded, enemyNamed("covenant_acolyte").health * 0.5f);
    CHECK(breaking.sim.find(warded)->alive());
    CHECK_EQ(breaking.sim.player().fx.curse.marks, 0);
    Arena finishing(14);
    const int last = cursedArena(finishing);
    finishing.sim.find(last)->enemy.barrier = 0;
    slay(finishing, last);
    CHECK_EQ(finishing.sim.player().fx.curse.marks, 0);
    Arena falling(14);
    falling.sim.find(cursedArena(falling))->hp = 1e6f;
    const auto hero = [&]() -> game::Actor& { return falling.sim.player(); };
    hero().hp = 0.01f, hero().fx.curse.drain = 5.0f, hero().fx.curse.tick = 0.0f;
    falling.run(0.1f);
    CHECK(!falling.sim.player().alive());
    CHECK_EQ(falling.sim.player().fx.curse.marks, 0);
}

TEST("Gegner: Schutzwall legt Verbuendeten eine Barriere um, die nach ihrer Zeit vergeht") {
    Arena arena(15, game::ClassId::Bollwerk);
    const game::EnemyDef& sentinel = enemyNamed("covenant_sentinel");
    const int wall = abilityIndex(sentinel, "schutzwall");
    const int caster = arena.spawn("covenant_sentinel", {10, 0}), ally = arena.spawn("covenant_acolyte", {12, 3});
    provoke(arena, caster);
    arena.sim.find(ally)->enemy.barrier = 0;
    arena.sim.commandEnemy(caster, wall);
    const float granted = sentinel.abilities[size_t(wall)].ward * enemyNamed("covenant_acolyte").health;
    float peak = 0;
    for (float t = 0; t < 3.0f; t += TICK) {
        arena.sim.player().hp = arena.sim.player().maxHp;
        arena.sim.update(TICK, {});
        peak = std::max(peak, arena.sim.find(ally)->enemy.barrier);
    }
    CHECK_NEAR(peak, granted, 1.0f);
}

namespace {
bool until(Arena& arena, float seconds, const std::function<bool()>& reached) {
    for (int i = 0; i < int(seconds / TICK); ++i) {
        arena.sim.player().hp = arena.sim.player().maxHp;
        arena.sim.update(TICK, {});
        if (reached()) return true;
    }
    return false;
}

int flyingScout(Arena& arena, Vec2 at) {
    const int id = arena.spawn("glider_scout", at);
    provoke(arena, id);
    const float height = enemyNamed("glider_scout").flight.height;
    CHECK(until(arena, 5.0f, [&] { return arena.sim.find(id)->enemy.lift >= height; }));
    return id;
}
}  // namespace

TEST("Gegner: Gleiterspaeher hebt im Kampf ab, schwebt und landet wieder") {
    Arena arena;
    const int id = flyingScout(arena, {9, 0});
    const game::EnemyDef& def = enemyNamed("glider_scout");
    CHECK(arena.sim.find(id)->anim.airborne);
    CHECK_NEAR(arena.sim.find(id)->anim.pos.y, 10.0f + def.flight.height, 0.05f);
    CHECK_NEAR(arena.sim.find(id)->anim.wings, 1.0f, 0.3f);
    CHECK(until(arena, def.flight.seconds + 6.0f, [&] { return arena.sim.find(id)->enemy.lift <= 0; }));
    CHECK(!arena.sim.find(id)->anim.airborne);
    CHECK_NEAR(arena.sim.find(id)->anim.pos.y, 10.0f, 0.05f);
}

TEST("Gegner: unter fliegenden Gegnern liegt ein Schatten, und der Zielring bleibt am Boden") {
    Arena arena;
    const int id = arena.spawn("glider_scout", {9, 0});
    std::vector<game::GroundMark> marks;
    game::appendFlightShades(arena.sim, marks);
    CHECK(marks.empty());
    provoke(arena, id);
    const float height = enemyNamed("glider_scout").flight.height;
    CHECK(until(arena, 5.0f, [&] { return arena.sim.find(id)->enemy.lift >= height; }));
    game::appendFlightShades(arena.sim, marks);
    game::appendTargetRings(arena.sim, arena.sim.find(id), marks);
    CHECK_EQ(marks.size(), size_t(2));
    const Vec3 body = arena.sim.find(id)->anim.pos;
    for (const game::GroundMark& mark : marks) {
        CHECK_NEAR(mark.at.x, body.x, 0.001f);
        CHECK_NEAR(mark.at.z, body.z, 0.001f);
        CHECK_NEAR(mark.at.y, body.y - height, 0.05f);
        CHECK(mark.radius > 0 && mark.strength > 0);
    }
    CHECK(marks[0].kind == game::GroundMark::Shade);
    CHECK(marks[1].kind == game::GroundMark::Target);
}

TEST("Gegner: Schaden im Flug holt den Gleiter herunter und macht ihn verwundbar") {
    Arena arena;
    const int id = flyingScout(arena, {9, 0});
    const game::EnemyDef& def = enemyNamed("glider_scout");
    strike(arena, id, def.flight.breakAt * def.health * 0.5f);
    CHECK_NEAR(arena.sim.find(id)->enemy.crashed, 0.0f, 0.001f);
    strike(arena, id, def.flight.breakAt * def.health * 3.0f);
    CHECK(arena.sim.find(id)->enemy.crashed > 0);
    CHECK(arena.sim.find(id)->anim.skillAnim == game::SkillAnim::GliderCrash);
    arena.run(0.6f);
    CHECK_NEAR(arena.sim.find(id)->enemy.lift, 0.0f, 0.001f);
    arena.run(def.flight.stagger);
    CHECK_NEAR(arena.sim.find(id)->enemy.crashed, 0.0f, 0.001f);
    CHECK(arena.sim.find(id)->enemy.aloft <= 0);
}

TEST("Gegner: Sturzflug beginnt nur in der Luft und endet am Boden") {
    Arena arena;
    const int id = arena.spawn("glider_scout", {8, 0});
    provoke(arena, id);
    const int dive = abilityIndex(enemyNamed("glider_scout"), "sturzflug");
    arena.sim.commandEnemy(id, dive);
    CHECK(until(arena, 6.0f, [&] { return arena.sim.find(id)->enemy.ability == dive; }));
    CHECK(arena.sim.find(id)->enemy.lift > 1.5f);
    CHECK(until(arena, 3.0f, [&] { return arena.sim.find(id)->enemy.ability != dive; }));
    CHECK_NEAR(arena.sim.find(id)->enemy.lift, 0.0f, 0.001f);
}

TEST("Gegner: Deckssprung setzt ueber den Helden, der Ruecksprung schafft Abstand") {
    Arena arena;
    const int deckhand = arena.spawn("sky_deckhand", {3, 0});
    provoke(arena, deckhand);
    arena.run(1.6f);
    arena.sim.find(deckhand)->anim.pos.x = 3, arena.sim.find(deckhand)->anim.pos.z = 0;
    const int over = abilityIndex(enemyNamed("sky_deckhand"), "deckssprung");
    arena.sim.commandEnemy(deckhand, over);
    CHECK(until(arena, 4.0f, [&] { return arena.sim.find(deckhand)->enemy.ability == over; }));
    const Vec3 hero = arena.sim.player().anim.pos;
    const Vec3 before = arena.sim.find(deckhand)->anim.pos;
    CHECK(until(arena, 3.0f, [&] { return arena.sim.find(deckhand)->enemy.ability != over; }));
    const Vec3 after = arena.sim.find(deckhand)->anim.pos;
    CHECK((before.x - hero.x) * (after.x - hero.x) + (before.z - hero.z) * (after.z - hero.z) < 0);

    Arena open(9);
    const int scout = open.spawn("glider_scout", {3, 0});
    provoke(open, scout);
    const int back = abilityIndex(enemyNamed("glider_scout"), "ruecksprung");
    open.sim.commandEnemy(scout, back);
    CHECK(until(open, 6.0f, [&] { return open.sim.find(scout)->enemy.ability == back; }));
    const float near = length(open.sim.find(scout)->anim.pos - open.sim.player().anim.pos);
    CHECK(until(open, 3.0f, [&] { return open.sim.find(scout)->enemy.ability != back; }));
    CHECK(length(open.sim.find(scout)->anim.pos - open.sim.player().anim.pos) > near + 4.0f);
}

TEST("Gegner: Luftlandung wird angekuendigt, setzt Matrosen ab und bleibt begrenzt") {
    Arena arena;
    const int guard = arena.spawn("boarding_guard", {14, 0});
    provoke(arena, guard);
    const int sailor = definitions().enemyIndex("sky_deckhand");
    const int drop = abilityIndex(enemyNamed("boarding_guard"), "verstaerkung");
    auto sailors = [&] { return std::count_if(arena.sim.actors().begin(), arena.sim.actors().end(), [&](const auto& a) { return a.alive() && a.enemy.def == sailor; }); };
    auto falling = [&] { return std::count_if(arena.sim.telegraphs().begin(), arena.sim.telegraphs().end(), [&](const auto& t) { return t.summon == sailor; }); };
    arena.sim.commandEnemy(guard, drop);
    CHECK(until(arena, 5.0f, [&] { return falling() == 2; }));
    CHECK_EQ(int(sailors()), 0);
    for (const auto& t : arena.sim.telegraphs()) CHECK_NEAR(t.launch.y - t.drop, 10.0f, 0.1f);
    CHECK(until(arena, 5.0f, [&] { return sailors() == 2; }));
    CHECK_EQ(int(falling()), 0);
    until(arena, 150.0f, [] { return false; });
    CHECK(sailors() >= 2 && sailors() <= 5);
}

TEST("Gegner: ein Schuss auf den fliegenden Gleiter steigt zu ihm auf") {
    Arena arena(7, game::ClassId::Schuetze);
    const int id = flyingScout(arena, {10, 0});
    bool climbs = false;
    game::PlayerInput fire;
    const float full = arena.sim.find(id)->hp;
    for (int i = 0; i < int(4.0f / TICK); ++i) {
        const Vec3 to = arena.sim.find(id)->anim.pos - arena.sim.player().anim.pos;
        fire.aim = normalize(Vec2{to.x, to.z});
        fire.target = id;
        fire.attack = i % 20 == 0;
        arena.sim.player().hp = arena.sim.player().maxHp;
        arena.sim.update(TICK, fire);
        for (const auto& p : arena.sim.projectiles()) climbs |= p.owner == arena.sim.player().id && p.climb > 0;
    }
    CHECK(climbs);
    CHECK(arena.sim.find(id)->hp < full);
}

namespace {
int castNow(Arena& arena, const char* enemy, const char* ability, Vec2 at) {
    const int id = arena.spawn(enemy, at);
    provoke(arena, id);
    arena.run(1.6f);
    const int index = abilityIndex(enemyNamed(enemy), ability);
    arena.sim.commandEnemy(id, index);
    CHECK(until(arena, 6.0f, [&] { return arena.sim.find(id)->enemy.ability == index; }));
    return id;
}
bool finished(Arena& arena, int id, int ability) {
    return until(arena, 5.0f, [&] { return arena.sim.find(id)->enemy.ability != ability; });
}
}  // namespace

TEST("Gegner: Phasenschritt kuendigt den Ankunftsort an und endet hinter dem Helden") {
    Arena arena;
    const int id = castNow(arena, "void_sentinel", "phasenschritt", {8, 0});
    const auto& marks = arena.sim.telegraphs();
    const auto mark = std::find_if(marks.begin(), marks.end(), [&](const auto& t) { return t.arrival; });
    CHECK(mark != marks.end());
    const Vec2 announced = mark->center;
    const Vec3 hero = arena.sim.player().anim.pos, before = arena.sim.find(id)->anim.pos;
    float jump = 0;
    Vec3 last = before, landed = before;
    until(arena, 1.6f, [&] {
        const Vec3 now = arena.sim.find(id)->anim.pos;
        if (length(now - last) > jump) jump = length(now - last), landed = now;
        last = now;
        return false;
    });
    CHECK(jump > 3.0f);
    CHECK(length(Vec2{landed.x, landed.z} - announced) < 0.6f);
    CHECK((before.x - hero.x) * (landed.x - hero.x) + (before.z - hero.z) * (landed.z - hero.z) < 0);
}

TEST("Gegner: Flackern bringt das Zeitirrlicht auf Abstand") {
    Arena arena;
    const int id = arena.spawn("time_wisp", {3, 0});
    provoke(arena, id);
    const int flicker = abilityIndex(enemyNamed("time_wisp"), "flackern");
    float farthest = 0;
    Vec3 last = arena.sim.find(id)->anim.pos;
    arena.sim.commandEnemy(id, flicker);
    until(arena, 12.0f, [&] {
        const Vec3 now = arena.sim.find(id)->anim.pos, hero = arena.sim.player().anim.pos;
        if (length(now - last) > 2.0f) farthest = length(now - hero) - length(last - hero);
        last = now;
        return farthest > 0;
    });
    CHECK(farthest > 4.0f);
}

TEST("Gegner: Echoschlag trifft dieselbe Stelle dreimal nacheinander") {
    Arena arena;
    const int id = castNow(arena, "time_golem", "echoschlag", {4, 0});
    const game::EnemyDef& def = enemyNamed("time_golem");
    const game::EnemyAbility& slam = def.abilities[size_t(abilityIndex(def, "echoschlag"))];
    std::vector<game::Telegraph> waves;
    for (const auto& t : arena.sim.telegraphs())
        if (t.owner == id) waves.push_back(t);
    CHECK_EQ(int(waves.size()), 1 + slam.echoes);
    for (size_t i = 0; i < waves.size(); ++i) {
        CHECK_EQ(waves[i].echo, int(i));
        CHECK_NEAR(length(waves[i].center - waves[0].center), 0.0f, 0.001f);
        CHECK_NEAR(waves[i].windup, waves[0].windup + slam.echoGap * float(i), 0.001f);
    }
}

TEST("Gegner: Zeitfeld laesst Abklingzeiten des Helden stocken und beschleunigt das Dominium") {
    Arena arena;
    const int id = castNow(arena, "void_sentinel", "zeitblase", {7, 0});
    CHECK(until(arena, 5.0f, [&] { return !arena.sim.pools().empty(); }));
    CHECK(until(arena, 1.0f, [&] { return arena.sim.player().fx.stallTime > 0; }));
    const game::EnemyDef& def = enemyNamed("void_sentinel");
    const game::EnemyPoolSpec& pool = def.abilities[size_t(abilityIndex(def, "zeitblase"))].pool;
    CHECK_NEAR(arena.sim.player().fx.stall, pool.stall, 0.001f);
    arena.sim.player().cooldown[0] = 5.0f;
    for (int i = 0; i < int(1.0f / TICK); ++i) arena.sim.update(TICK, {});
    CHECK_NEAR(arena.sim.player().cooldown[0], 5.0f - (1.0f - pool.stall), 0.08f);
    const Vec3 centre = arena.sim.pools().front().pos;
    arena.sim.find(id)->anim.pos.x = centre.x, arena.sim.find(id)->anim.pos.z = centre.z;
    arena.sim.update(TICK, {});
    CHECK_NEAR(arena.sim.find(id)->enemy.poolHaste, pool.haste, 0.001f);
}

TEST("Gegner: Rueckspulung holt Leben zurueck, ein Schildbruch verhindert sie") {
    const game::EnemyDef& def = enemyNamed("time_golem");
    const int rewind = abilityIndex(def, "rueckspulung");
    for (const bool interrupted : {false, true}) {
        Arena arena;
        const int id = arena.spawn("time_golem", {9, 0});
        provoke(arena, id);
        until(arena, 6.0f, [] { return false; });
        game::Actor& golem = *arena.sim.find(id);
        golem.enemy.barrier = 0;
        golem.hp -= 0.10f * golem.maxHp;
        const float wounded = golem.hp;
        arena.sim.commandEnemy(id, rewind);
        CHECK(until(arena, 3.4f, [&] { return arena.sim.find(id)->enemy.ability == rewind; }));
        CHECK(arena.sim.find(id)->enemy.barrier > 0);
        if (interrupted) strike(arena, id, def.health);
        finished(arena, id, rewind);
        if (interrupted) CHECK(arena.sim.find(id)->hp <= wounded);
        else CHECK_NEAR(arena.sim.find(id)->hp, wounded + 0.10f * arena.sim.find(id)->maxHp, 0.03f * arena.sim.find(id)->maxHp);
    }
}

TEST("Gegner: Ringe kreisen, das Irrlicht schwebt und sinkt gefallen zu Boden") {
    static const game::HumanoidAnimator animator;
    Heightfield hf = flatGround();
    game::Ground ground;
    ground.hf = &hf;
    for (const char* name : {"time_wisp", "void_sentinel", "time_golem", "chronophage_monarch"}) {
        const game::EnemyDef& e = *game::enemyCatalog().enemy(game::enemyCatalog().enemyIndex(name));
        GlbAsset asset;
        CHECK(loadGlbAsset(game::resolveAssetPath(e.model), asset));
        const game::EnemyRig rig = game::buildEnemyRig(asset.skins.front());
        auto posed = [&](float time, bool fallen) {
            game::CharacterState s;
            s.pos = {0, 10, 0};
            s.scale = e.scale;
            s.time = time;
            if (fallen) s.action = game::Action::Death, s.actionTime = e.motions->death.seconds;
            Pose pose;
            Mat4 root;
            std::vector<Mat4> world;
            animator.evaluate(game::bodyBeneath(e.motions.get(), s), ground, pose, root);
            game::poseEnemy(rig, e, s, pose, root, world);
            for (const Mat4& m : world) CHECK(std::isfinite(m.m[13]));
            return world;
        };
        const auto early = posed(1.0f, false), late = posed(2.0f, false);
        int rings = 0;
        for (size_t i = 0; i < rig.joints.size(); ++i) {
            if (rig.joints[i].name.rfind("orbit_", 0) != 0) continue;
            ++rings;
            float turned = 0;
            for (int k = 0; k < 11; ++k) turned += std::abs(early[i].m[k] - late[i].m[k]);
            CHECK(turned > 0.3f);
        }
        CHECK(rings >= 1);
        const size_t body = size_t(rig.core >= 0 ? rig.core : rig.find("chest"));
        CHECK(early[body].m[13] > 10.0f + 0.8f * e.scale);
        game::CharacterState fallen;
        fallen.action = game::Action::Death, fallen.actionTime = e.motions->death.seconds;
        const bool dissolved = game::shapeInDeath(e.motions.get(), fallen)[game::SHAPE_WIDTH] <= -1.0f;
        CHECK(dissolved || posed(5.0f, true)[body].m[13] < 10.0f + 0.6f * e.scale);
        if (e.posture.hover > 0) CHECK(std::min(early[size_t(rig.foot[0])].m[13], early[size_t(rig.foot[1])].m[13]) > 10.0f + 0.1f * e.scale);
    }
}

TEST("Gegner: Fraktionen sind je Rang gleich stark, damit jede Karte offen steht") {
    const game::EnemyCatalog& c = definitions();
    const game::EnemyRank ranks[] = {game::EnemyRank::Common, game::EnemyRank::Specialist, game::EnemyRank::Elite, game::EnemyRank::Boss};
    for (const game::EnemyRank rank : ranks) {
        float weakest = 1e9f, toughest = 0, softest = 1e9f, hardest = 0;
        for (const game::EnemyDef& e : c.enemies) {
            if (e.rank != rank) continue;
            weakest = std::min(weakest, e.health), toughest = std::max(toughest, e.health);
            softest = std::min(softest, e.damage), hardest = std::max(hardest, e.damage);
        }
        CHECK(toughest < weakest * 1.3f);
        CHECK(hardest < softest * 1.3f);
    }
    for (const game::QuestDef& q : c.quests)
        if (q.after >= 0) CHECK(c.quests[size_t(q.after)].map.empty() || q.map == c.quests[size_t(q.after)].map);
}

namespace {

std::string overlayJson(const char* enemy, const char* replaces, const char* ability) {
    return std::string(R"({"themes":[{"id":"probe","name":"Probe","overlays":[{"enemy":")") + enemy + R"(","replaces":")" + replaces + R"(","ability":)" + ability + "}]}]}";
}

bool themeRejected(const std::string& json, const char* because) {
    game::EnemyCatalog catalog = definitions();
    std::vector<std::string> problems;
    const bool accepted = game::addEnemyThemes(json, catalog, problems);
    const bool named = std::any_of(problems.begin(), problems.end(), [&](const std::string& p) { return p.find(because) != std::string::npos; });
    return !accepted && named && catalog.themes.size() == definitions().themes.size() && catalog.variants.size() == definitions().variants.size();
}

constexpr const char* PLAIN_CIRCLE = R"({"id":"neu","name":"Neu","kind":"area","anim":"boiler_slam","windup":1.0,"radius":3})";

}  // namespace

TEST("Gegner: Themen werden nur vollstaendig und mit Fundstelle angenommen") {
    game::EnemyCatalog catalog = definitions();
    std::vector<std::string> problems;
    CHECK(game::addEnemyThemes(overlayJson("mossling", "sporenstoss", PLAIN_CIRCLE), catalog, problems));
    CHECK(problems.empty());
    CHECK(themeRejected(overlayJson("niemand", "sporenstoss", PLAIN_CIRCLE), "niemand"));
    CHECK(themeRejected(overlayJson("mossling", "wurzelfaust", PLAIN_CIRCLE), "Grundangriff"));
    CHECK(themeRejected(overlayJson("mossling", "nichts", PLAIN_CIRCLE), "nichts"));
    CHECK(themeRejected(overlayJson("reedwalker", "moossegen", PLAIN_CIRCLE), "angreifende"));
    CHECK(themeRejected(overlayJson("mossling", "sporenstoss", R"({"id":"neu","name":"Neu","kind":"area","anim":"boiler_slam","windup":1.0,"damage":9})"), "'damage' erbt"));
    CHECK(themeRejected(overlayJson("mossling", "sporenstoss", R"({"id":"neu","name":"Neu","kind":"rally","anim":"boiler_slam","windup":1.0})"), "muss angreifen"));
    CHECK(themeRejected(overlayJson("mossling", "sporenstoss", R"({"id":"neu","name":"Neu","kind":"area","anim":"boiler_slam","windup":0.2})"), "Ausholen"));
    CHECK(themeRejected(overlayJson("mossling", "sporenstoss",
                                    R"({"id":"neu","name":"Neu","kind":"area","anim":"boiler_slam","windup":1.0,"pool":{"seconds":30,"radius":3,"damage":2}})"),
                        "Pfuhl"));
}

TEST("Gegner: ein Thema tauscht Faehigkeiten, laesst Leben und Staerke wie sie sind") {
    const game::EnemyCatalog& c = definitions();
    CHECK(c.themes.size() >= 6);
    for (size_t t = 0; t < c.themes.size(); ++t) {
        int overlaid = 0;
        for (int e = 0; e < int(c.enemies.size()); ++e) {
            if (!c.overlaid(e, int(t))) continue;
            ++overlaid;
            const game::EnemyDef& base = *c.enemy(e);
            const game::EnemyDef& themed = *c.enemy(e, int(t));
            CHECK_EQ(themed.id, base.id);
            CHECK_EQ(themed.health, base.health);
            CHECK_EQ(themed.damage, base.damage);
            CHECK_EQ(themed.abilities.size(), base.abilities.size());
            int swapped = 0;
            for (size_t k = 0; k < base.abilities.size(); ++k) {
                const game::EnemyAbility& made = themed.abilities[k];
                if (made.id == base.abilities[k].id) continue;
                ++swapped;
                CHECK_EQ(made.cooldown, base.abilities[k].cooldown);
                CHECK(made.windup >= 0.5f);
            }
            CHECK(swapped >= 1 && swapped <= 2);
        }
        CHECK(overlaid >= 2);
    }
}

TEST("Gegner: jede Themenfaehigkeit kuendigt sich an und laeuft ohne haengenden Zustand durch") {
    const game::EnemyCatalog& c = definitions();
    for (size_t t = 0; t < c.themes.size(); ++t)
        for (int e = 0; e < int(c.enemies.size()); ++e) {
            if (!c.overlaid(e, int(t))) continue;
            const game::EnemyDef& themed = *c.enemy(e, int(t));
            for (size_t k = 1; k < themed.abilities.size(); ++k) {
                const game::EnemyAbility& ability = themed.abilities[k];
                if (ability.id == c.enemy(e)->abilities[k].id) continue;
                Arena arena(uint32_t(300 + 10 * e + k));
                const float distance = std::max(1.5f, 0.5f * (ability.range.min + std::min(ability.range.max, 12.0f)));
                const int id = arena.sim.spawnEnemy(e, {distance, 0});
                arena.sim.find(id)->enemy.theme = int(t);
                arena.sim.commandEnemy(id, int(k));
                bool used = false, warned = false;
                for (int i = 0; i < int(8.0f / TICK); ++i) {
                    arena.sim.player().hp = arena.sim.player().maxHp;
                    arena.sim.update(TICK, {});
                    const game::Actor* a = arena.sim.find(id);
                    if (a->enemy.ability != int(k)) continue;
                    used = true;
                    warned |= !arena.sim.telegraphs().empty() || ability.kind == game::EnemyAbilityKind::Throw || ability.kind == game::EnemyAbilityKind::Trap;
                }
                CHECK(used);
                CHECK(warned);
                CHECK(arena.sim.telegraphs().size() < 32);
                for (const game::EnemyPool& pool : arena.sim.pools())
                    if (pool.owner == id && pool.theme >= 0) CHECK_EQ(pool.theme, int(t));
            }
        }
}

namespace {

float harmOfFighter(int enemy, int theme) {
    constexpr uint32_t FIGHTS = 8;
    constexpr float SECONDS = 60.0f, HEALTH = 100000.0f;
    float harm = 0;
    for (uint32_t seed = 1; seed <= FIGHTS; ++seed) {
        Arena arena(seed);
        const int id = arena.sim.spawnEnemy(enemy, {6, 0});
        arena.sim.find(id)->enemy.theme = theme;
        arena.sim.find(id)->threat.add(arena.sim.player().id, 100.0f);
        for (int i = 0; i < int(SECONDS / TICK); ++i) {
            game::Actor& hero = arena.sim.player();
            hero.hp = hero.maxHp = HEALTH;
            game::PlayerInput in;
            const float t = float(i) * TICK;
            if (std::fmod(t, 2.0f) < 0.9f) in.move = {std::sin(t * 0.8f), std::cos(t * 0.8f)};
            arena.sim.update(TICK, in);
            harm += std::max(0.0f, HEALTH - arena.sim.player().hp);
        }
    }
    return harm / float(FIGHTS);
}

}  // namespace

TEST("Gegner: kein Gegner mit Thema teilt im Einzelgefecht weit mehr oder weniger aus") {
    constexpr float WEAKEST_ALONE = 0.4f, STRONGEST_ALONE = 1.6f;
    const game::EnemyCatalog& c = definitions();
    for (int e = 0; e < int(c.enemies.size()); ++e) {
        float plain = 0;
        for (size_t t = 0; t < c.themes.size(); ++t) {
            if (!c.overlaid(e, int(t))) continue;
            if (plain <= 0) plain = harmOfFighter(e, -1);
            const float ratio = harmOfFighter(e, int(t)) / plain;
            if (std::getenv("MM_THEME_PROBE")) std::cout << "        " << c.themes[t].id << " " << c.enemies[size_t(e)].id << " " << ratio << "\n";
            CHECK(ratio > WEAKEST_ALONE && ratio < STRONGEST_ALONE);
        }
    }
}
