#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <set>

#include "engine/render/glb_loader.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/authored_map.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/content/enemy_rig.hpp"
#include "game/content/minimap_map.hpp"
#include "game/sim/skill_anim.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;

namespace {

constexpr float TICK = 1.0f / 60.0f;
constexpr float CANAL_SURFACE = 3.4f;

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

}  // namespace

TEST("Gegner: Definitionen beider Fraktionen laden fehlerfrei und vollstaendig") {
    const game::EnemyCatalog& c = definitions();
    CHECK_EQ(int(c.factions.size()), 2);
    CHECK_EQ(int(c.enemies.size()), 4 * int(c.factions.size()));
    const char* ids[] = {"junk_snatcher", "lookout", "boiler_bruiser", "scrap_baron", "mossling", "reedwalker", "bog_guardian", "mire_warden"};
    const int levels[] = {2, 5, 8, 10, 12, 15, 18, 20};
    const game::EnemyRank ranks[] = {game::EnemyRank::Common, game::EnemyRank::Specialist, game::EnemyRank::Elite, game::EnemyRank::Boss};
    for (int i = 0; i < int(std::size(ids)); ++i) {
        const game::EnemyDef* e = c.enemy(c.enemyIndex(ids[i]));
        CHECK(e != nullptr);
        CHECK_EQ(e->level, levels[i]);
        CHECK(e->rank == ranks[i % 4]);
        CHECK(e->loot >= 0);
        CHECK(e->abilities.size() >= 3);
        const bool signature = std::any_of(e->abilities.begin(), e->abilities.end(), [](const auto& a) { return a.signature; });
        CHECK_EQ(signature, e->towering());
        for (const auto& a : e->abilities) CHECK(game::skillAnimTiming(a.anim).length > 0);
    }
    CHECK_EQ(int(c.enemies[size_t(c.enemyIndex("scrap_baron"))].phases.size()), 2);
    CHECK_EQ(int(c.enemies[size_t(c.enemyIndex("mire_warden"))].phases.size()), 2);
    CHECK_EQ(int(c.quests.size()), 4 * int(c.factions.size()));
    for (const game::EnemyFaction& f : c.factions) CHECK(f.hideout >= 0);
}

TEST("Gegner: fehlerhafte Definitionen werden mit Fundstelle abgelehnt") {
    game::EnemyCatalog c;
    std::vector<std::string> problems;
    CHECK(!game::addEnemyDefinitions("{ kaputt", c, problems));
    CHECK_EQ(int(problems.size()), 1);
    problems.clear();
    const std::string bad = R"({"faction": {"id": "x", "name": "X"}, "enemies": [{"id": "a", "name": "A", "model": "m", "level": 99,
        "rank": "riese", "archetype": "melee", "health": 10, "damage": 1, "loot": "fehlt",
        "attack": {"id": "h", "name": "H", "kind": "strike", "anim": "claw_swipe", "windup": 0.4, "cooldown": 1}}]})";
    CHECK(!game::addEnemyDefinitions(bad, c, problems));
    CHECK(problems.size() >= 3);
    CHECK(problems[0].find("/enemies/a") != std::string::npos);
    CHECK(c.enemies.empty());
}

TEST("Gegner: Werte aendern sich allein durch die Definitionsdatei") {
    const std::string text = R"({"faction": {"id": "x", "name": "X"}, "props": [{"id": "crystal", "model": "k"}], "enemies": [{"id": "a", "name": "A", "model": "m", "level": 3,
        "rank": "elite", "archetype": "magic", "health": 321, "damage": 7, "run": 6.5,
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
    for (const game::EnemyDef& e : definitions().enemies) {
        const std::string path = game::resolveAssetPath(e.model);
        CHECK(!path.empty());
        GlbAsset model;
        CHECK(loadGlbAsset(path, model));
        size_t triangles[3] = {0, 0, 0};
        for (const auto& p : model.primitives)
            for (int lod = 0; lod < 3; ++lod)
                if (p.nodeName == "LOD" + std::to_string(lod)) triangles[lod] += p.mesh.indices.size() / 3;
        CHECK(triangles[0] > 5000 && triangles[0] <= 30000);
        CHECK(triangles[1] > 0 && triangles[1] < triangles[0] / 2);
        CHECK(triangles[2] > 0 && triangles[2] <= 3000);
        std::set<std::string> bones;
        for (const auto& skin : model.skins) bones.insert(skin.jointNames.begin(), skin.jointNames.end());
        for (const char* need : {"pelvis", "chest", "head", "hand_l", "hand_r", "foot_l", "foot_r"}) CHECK(bones.count(need) == 1);
    }
}

TEST("Gegner: jede Animation ist stetig, endlich und endet neutral") {
    for (int k = int(game::SkillAnim::Count) + 1; k < int(game::SkillAnim::Total); ++k) {
        const auto anim = game::SkillAnim(k);
        const auto& tm = game::skillAnimTiming(anim);
        CHECK(tm.release > 0 && tm.impact() < tm.length);
        const float step = 1.0f / 120.0f;
        game::SkillPose last = game::skillPose(anim, 0);
        for (float t = step; t < tm.length; t += step) {
            const game::SkillPose p = game::skillPose(anim, t);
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
            CHECK(arena.sim.telegraphs().size() < 12);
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
    for (const game::EnemyDef& e : definitions().enemies) {
        GlbAsset asset;
        CHECK(loadGlbAsset(game::resolveAssetPath(e.model), asset));
        const game::EnemyRig rig = game::buildEnemyRig(asset.skins.front());
        CHECK(rig.valid());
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
            game::poseEnemy(rig, e.posture, s, pose, root, world);
            const float lowest = std::min(world[size_t(rig.foot[0])].m[13], world[size_t(rig.foot[1])].m[13]);
            const game::HumanoidRig& human = game::humanoidRig();
            std::vector<Mat4> reference;
            computeWorld(human.skel, pose, root, reference);
            CHECK_NEAR(lowest, std::min(reference[size_t(human.foot[0])].m[13], reference[size_t(human.foot[1])].m[13]), 0.01f);
            CHECK(world[size_t(rig.find("head"))].m[13] > 10.0f + 0.7f * e.scale);
            s.action = game::Action::Death;
            s.actionTime = game::actionDuration(game::Action::Death);
            animator.evaluate(s, ground, pose, root);
            game::poseEnemy(rig, e.posture, s, pose, root, world);
            CHECK(world[size_t(rig.find("head"))].m[13] < 10.0f + 0.6f * e.scale);
            for (const Mat4& m : world) CHECK(std::isfinite(m.m[13]) && m.m[13] > 9.7f);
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

TEST("Gegner: Lager im Aussenbezirk erscheinen nahe, stehen begehbar, werden abgebaut und kehren wieder") {
    auto map = std::make_unique<game::MapPlan>();
    auto data = std::make_unique<game::AuthoredMapData>();
    CHECK(game::loadAuthoredMap(game::MapId::Aussenbezirk, 1337, *map, *data));
    game::WorldSim sim(map->hf, 9, [](float, float, float, std::vector<Collider>&) {});
    sim.setAuthoredCollision(&data->collision);
    sim.setMap(map.get());
    sim.enemyGroupsTarget = 0;
    sim.setEnemies(&definitions());
    sim.spawnPlayer("Held", map->spawn);
    auto count = [&] { return std::count_if(sim.actors().begin(), sim.actors().end(), [](const auto& a) { return a.enemy.active(); }); };
    sim.update(TICK, {});
    CHECK_EQ(int(count()), 0);
    CHECK_EQ(int(sim.progress().quests[0].state), int(game::QuestProgress::Active));
    for (const game::EnemyCamp& camp : definitions().camps) {
        const Vec2 at = sim.findSpawn(camp.at.x, camp.at.y - 32.0f);
        sim.player().anim.pos = {at.x, map->spawnY, at.y};
        for (int i = 0; i < 40; ++i) sim.player().hp = sim.player().maxHp, sim.update(TICK, {});
        for (size_t s = 0; s < camp.spawns.size(); ++s) {
            const auto found = std::find_if(sim.actors().begin(), sim.actors().end(), [&](const auto& a) { return a.enemy.camp >= 0 && definitions().camps[size_t(a.enemy.camp)].id == camp.id && a.enemy.spawn == int(s); });
            CHECK(found != sim.actors().end());
            if (found == sim.actors().end()) continue;
            CHECK(length(found->home - camp.at - camp.spawns[s].at) < 9.0f);
            CHECK(std::abs(found->anim.pos.y - map->spawnY) < 2.0f);
            CHECK(sim.floorAt(found->home) > CANAL_SURFACE + 0.8f);
        }
    }
    const int lastCamp = int(definitions().camps.size()) - 1, lastSpawn = int(definitions().camps.back().spawns.size()) - 1;
    auto isWatched = [&](const game::Actor& a) { return a.enemy.active() && a.enemy.camp == lastCamp && a.enemy.spawn == lastSpawn; };
    const auto thief = std::find_if(sim.actors().begin(), sim.actors().end(), isWatched);
    CHECK(thief != sim.actors().end());
    const int fallen = thief->id;
    const float respawn = definitions().enemies[size_t(thief->enemy.def)].respawn;
    thief->threat.add(sim.player().id, 500.0f);
    thief->hp = 0.01f;
    thief->fx.bleedTime = 1.0f, thief->fx.bleed = 5.0f, thief->fx.bleedTick = 0.0f, thief->fx.bleedBy = sim.player().id;
    auto standing = [&] { return std::any_of(sim.actors().begin(), sim.actors().end(), [&](const auto& a) { return isWatched(a) && a.alive(); }); };
    sim.update(TICK, {});
    CHECK(!sim.find(fallen)->alive());
    float waited = 0;
    while (!standing() && waited < respawn + 20.0f) sim.player().hp = sim.player().maxHp, sim.update(TICK, {}), waited += TICK;
    CHECK(standing());
    CHECK(waited > respawn - 1.0f);
    sim.player().anim.pos = {map->spawn.x, map->spawnY, map->spawn.y - 200.0f};
    for (int i = 0; i < 30; ++i) sim.update(TICK, {});
    CHECK_EQ(int(count()), 0);
}

TEST("Gegner: Fraktionen laden nach Stufe und unbekannte Requisiten werden abgelehnt") {
    const game::EnemyCatalog& c = definitions();
    for (size_t f = 1; f < c.factions.size(); ++f) CHECK(c.factions[f - 1].maxLevel <= c.factions[f].minLevel);
    const std::string bad = R"({"faction": {"id": "x", "name": "X"}, "enemies": [{"id": "a", "name": "A", "model": "m", "level": 3,
        "rank": "elite", "archetype": "magic", "health": 321, "damage": 7,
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
    game::Actor& moss = *arena.sim.find(id);
    moss.fx.stunTime = 20.0f;
    moss.anim.pos = pool;
    moss.hp = 0.4f * moss.maxHp;
    const float wounded = moss.hp;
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
