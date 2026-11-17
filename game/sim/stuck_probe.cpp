#include "game/sim/stuck_probe.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <cstdio>
#include <memory>

#include "engine/core/rng.hpp"
#include "engine/terrain/heightfield.hpp"
#include "game/content/city.hpp"
#include "game/sim/dungeon.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

const char* stuckReasonName(StuckReason r) {
    switch (r) {
        case StuckReason::GoalBlocked: return "Ziel blockiert";
        case StuckReason::NoPath: return "kein Weg";
        case StuckReason::Oscillating: return "pendelt";
        case StuckReason::Building: return "Gebaeude/Mauer";
        case StuckReason::Prop: return "Hindernis";
        case StuckReason::Crowd: return "Gedraenge";
        case StuckReason::Slope: return "Hang/Wasser";
        default: return "unklar";
    }
}

const char* stuckScenarioName(StuckScenario s) {
    switch (s) {
        case StuckScenario::TownDay: return "stadt-tag";
        case StuckScenario::TownDusk: return "stadt-abend";
        case StuckScenario::TownFight: return "stadt-kampf";
        case StuckScenario::WallChase: return "mauer-jagd";
        case StuckScenario::DungeonLeash: return "dungeon-leine";
        default: return "?";
    }
}

namespace {
Vec2 flat(const Vec3& p) { return {p.x, p.z}; }

/** Per-actor watch: an anchor that moves along once the actor leaves a 1 m circle around it. */
struct Track {
    Vec2 anchor, last;
    float time = 0, travelled = 0;
    int episode = -1;  // index into the report's cases while stuck
    bool seen = false, ever = false;
};

struct Probe {
    const StuckProbeConfig& cfg;
    StuckReport& rep;
    std::map<uint64_t, Track> tracks;  // ordered: deterministic report
    std::map<int, uint8_t> stages;     // last seen Npc::unstick

    // returns the track's open episode index (or -1); `classify` is only called when a new episode opens
    template <typename F>
    void observe(uint64_t key, bool npc, Vec2 pos, bool wants, F&& classify) {
        Track& t = tracks[key];
        if (!t.seen || !wants) {
            close(t);
            t = Track{pos, pos, 0, 0, -1, true, t.ever};
            return;
        }
        t.time += cfg.dt;
        t.travelled += length(pos - t.last);
        t.last = pos;
        if (length(pos - t.anchor) > 1.0f) {
            close(t);
            t.anchor = pos, t.time = 0, t.travelled = 0;
            return;
        }
        if (t.time < cfg.threshold) return;
        if (t.episode < 0) {
            StuckCase c = classify(t.travelled);
            c.npc = npc;
            c.pos = pos;
            c.seconds = t.time;
            rep.byReason[size_t(c.reason)]++;
            (npc ? rep.npcEpisodes : rep.hostileEpisodes)++;
            if (!t.ever) (npc ? rep.npcActors : rep.hostileActors)++;
            t.ever = true;
            t.episode = int(rep.cases.size());
            rep.cases.push_back(std::move(c));
            (npc ? rep.npcSeconds : rep.hostileSeconds) += t.time;
            return;
        }
        rep.cases[size_t(t.episode)].seconds = t.time;
        (npc ? rep.npcSeconds : rep.hostileSeconds) += cfg.dt;
    }
    static void close(Track& t) { t.episode = -1; }
};
}  // namespace

StuckReport runStuckProbe(const StuckProbeConfig& cfg, JobSystem* jobs) {
    StuckReport rep;
    Probe probe{cfg, rep, {}};
    // ---- the world as game.cpp builds it (no renderer: no vegetation colliders)
    Heightfield hf;
    hf.seed = cfg.seed;
    const CityPlan city = planCity(hf, cfg.seed ^ 0xc17du, {0, 0});
    hf.plateau = city.plateau;
    const CitySite site = cityDungeonSite(city);
    const DungeonLayout dungeon = generateDungeon(hf, site.pos, cfg.seed ^ 0x5eedu, 0.0f, 0.0f, site.yaw);
    WorldSim sim(hf, cfg.seed, [](float, float, float, std::vector<Collider>&) {});
    sim.setDungeon(&dungeon);
    sim.setCity(&city);
    const bool town = cfg.scenario == StuckScenario::TownDay || cfg.scenario == StuckScenario::TownDusk || cfg.scenario == StuckScenario::TownFight;
    if (!town) sim.enemyGroupsTarget = 0;
    const Vec2 spawn = sim.findSpawn(city.spawn.x, city.spawn.y);
    sim.spawnPlayer("Probe", spawn);
    auto player = [&]() -> Actor& { return sim.player(); };
    auto invulnerable = [&] { player().hp = player().maxHp = 1e7f; };
    invulnerable();
    auto place = [&](Actor& a, Vec2 p) {
        a.anim.pos = {p.x, sim.ground().height(p.x, p.y), p.y};
        a.anim.velocity = {0, 0};
    };

    std::unique_ptr<NpcSim> npcs;
    const float hour = cfg.scenario == StuckScenario::TownDusk ? 18.3f : 9.5f;
    if (town) {
        NpcWorld nw;
        const CityPlan* c = &city;
        const Heightfield* h = &hf;
        nw.colliders = [c](float x, float z, float r, std::vector<Collider>& out) { c->colliders(x, z, r, out); };
        nw.blocked = [c](float x, float z) { return c->blocked(x, z, 0.3f); };
        nw.reachable = [c](float x, float z) { return c->reachable(x, z); };
        nw.height = [h](float x, float z) { return h->height(x, z); };
        npcs = std::make_unique<NpcSim>(cityNav(city), cfg.seed ^ 0x6e7063u, std::move(nw));
        npcs->populate(cfg.npcs, hour);
    }
    // tour stops of the player in town: the plaza, then sidewalk nodes all over the district (near-tier AI everywhere)
    std::vector<Vec2> tour{spawn};
    if (npcs) {
        const auto& nodes = npcs->nav().data().nodes;
        for (int k = 0; k < 24 && !nodes.empty(); ++k) {
            const Vec2 p = nodes[hash2(cfg.seed, k, 515) % nodes.size()].pos;
            if (city.reachable(p.x, p.y) && !city.blocked(p.x, p.y, 0.6f)) tour.push_back(p);
        }
    }

    // ---- scenario setup
    const int hostileId = 90000;
    std::vector<Vec2> legs;  // DungeonLeash: player positions over time
    if (cfg.scenario == StuckScenario::WallChase) {
        // the longest wall piece: the player stands 5 m inside, three hostiles 9 m outside
        size_t best = 0;
        for (size_t i = 1; i < city.walls.size(); ++i)
            if (std::max(city.walls[i].width(), city.walls[i].depth()) > std::max(city.walls[best].width(), city.walls[best].depth())) best = i;
        const Rect w = city.walls[best];
        const Vec2 mid = w.center(), ctr = city.bounds.center();
        Vec2 in = w.width() > w.depth() ? Vec2{0, ctr.y > mid.y ? 1.0f : -1.0f} : Vec2{ctr.x > mid.x ? 1.0f : -1.0f, 0};
        const float half = std::min(w.width(), w.depth()) * 0.5f;
        Vec2 inside = sim.findSpawn(mid.x + in.x * (half + 5), mid.y + in.y * (half + 5));
        place(player(), inside);
        for (int k = 0; k < 3; ++k) {
            Actor e;
            e.id = hostileId + k;
            e.faction = Faction::Hostile;
            e.name = "Mauerjaeger";
            e.hp = e.maxHp = 400;
            const Vec2 along = w.width() > w.depth() ? Vec2{1, 0} : Vec2{0, 1};
            const Vec2 at = mid - in * (half + 9) + along * (float(k) * 3 - 3);
            e.home = at - in * 6.0f;
            e.anim.pos = {at.x, hf.height(at.x, at.y), at.y};
            sim.actors().push_back(e);
        }
    } else if (cfg.scenario == StuckScenario::DungeonLeash) {
        place(player(), dungeon.portal);
        PlayerInput go;
        go.interact = true;
        sim.update(cfg.dt, go);
        invulnerable();
        for (const PackSpawn& pk : dungeon.packs) legs.push_back(pk.pos);
    }

    // ---- run
    const int ticks = int(cfg.seconds / cfg.dt);
    double npcMs = 0;
    for (int tick = 0; tick < ticks; ++tick) {
        const float t = float(tick) * cfg.dt;
        if (town && tick % int(20.0f / cfg.dt) == 0) place(player(), tour[size_t(tick / int(20.0f / cfg.dt)) % tour.size()]);
        if (cfg.scenario == StuckScenario::TownFight && tick == int(5.0f / cfg.dt)) {  // as Game::updateNpcs' townFight
            place(player(), spawn);
            const Vec2 at = sim.findSpawn(spawn.x + 9.0f, spawn.y);
            Actor e;
            e.id = hostileId;
            e.faction = Faction::Draugr;
            e.name = "Kesselbrecher";
            e.hp = e.maxHp = 400;
            e.home = at;
            e.anim.pos = {at.x, hf.height(at.x, at.y), at.y};
            sim.actors().push_back(e);
            for (int k = 0; k < 2; ++k) npcs->spawn(NpcRole::Guard, sim.findSpawn(spawn.x - 14.0f, spawn.y + (k ? 1.5f : -1.5f)), hour);
        }
        if (cfg.scenario == StuckScenario::DungeonLeash && !legs.empty()) {
            // every 30 s: run into the next pack, 4 s later back to the entrance hall
            const int period = int(30.0f / cfg.dt), phase = tick % period, leg = tick / period;
            if (phase == 0) place(player(), legs[size_t(leg) % legs.size()]);
            if (phase == int(4.0f / cfg.dt)) place(player(), dungeon.entrance);
        }
        if (cfg.scenario == StuckScenario::TownFight && tick == int(5.0f / cfg.dt) + int(60.0f / cfg.dt))  // the fight is over
            if (Actor* e = sim.find(hostileId)) e->hp = 0;
        invulnerable();
        sim.update(cfg.dt, {});
        if (npcs) {
            const auto t0 = std::chrono::steady_clock::now();
            npcs->update(cfg.dt, hour + t / 100.0f, &sim, jobs);
            npcMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        }
        ++rep.ticks;

        // ---- townsfolk
        if (npcs) {
            const std::vector<Npc>& all = npcs->npcs();
            for (const Npc& n : all) {
                uint8_t& st = probe.stages[n.id];
                if (n.unstick > st && n.unstick < 6) rep.unstickStages[n.unstick]++;
                st = n.unstick;
                if (n.id == cfg.trace && tick % int(1.0f / cfg.dt) == 0) {
                    std::printf("t %5.1f #%d %s/%s pos (%.2f, %.2f) goal (%.2f, %.2f) lod %d arrived %d stuck %.1f speed %.2f path %d/%d:", double(t), n.id,
                                npcRoleName(n.role), npcActivityName(n.activity), double(n.pos.x), double(n.pos.y), double(n.goal.x), double(n.goal.y), n.lod,
                                n.arrived, double(n.stuck), double(n.speed), n.pathIndex, int(n.path.size()));
                    for (const Vec2& q : n.path) std::printf(" (%.1f,%.1f)%s", double(q.x), double(q.y), city.blocked(q.x, q.y, 0.3f) ? "!" : "");
                    std::printf("\n");
                }
                const bool wants = !n.hidden && !n.arrived && !n.anchored && n.activity != NpcActivity::Down && n.activity != NpcActivity::Engage;
                probe.observe(uint64_t(n.id), true, n.pos, wants, [&](float travelled) {
                    StuckCase c;
                    c.id = n.id;
                    c.what = std::string(npcRoleName(n.role)) + "/" + npcActivityName(n.activity);
                    c.goal = n.goal;
                    c.lod = n.lod;
                    const Vec2 next = n.path.empty() ? n.goal : n.path[size_t(std::min(n.pathIndex, int(n.path.size()) - 1))];
                    const Vec2 dir = length(next - n.pos) > 1e-3f ? normalize(next - n.pos) : Vec2{0, 0};
                    NavGraph& nav = npcs->nav();
                    std::vector<int> route;
                    const int goalNode = n.poi >= 0 && nav.data().pois[size_t(n.poi)].node >= 0 ? nav.data().pois[size_t(n.poi)].node : nav.nearestNode(n.goal);
                    std::vector<Collider> props;
                    city.colliders(n.pos.x, n.pos.y, 2.0f, props);
                    bool prop = false;
                    for (const Collider& p : props) prop = prop || length(Vec2{p.x, p.z} - n.pos) < p.radius + 0.32f + 0.3f;
                    int crowd = 0;
                    for (const Npc& o : all) crowd += o.id != n.id && !o.hidden && length(o.pos - n.pos) < 1.0f;
                    if (city.blocked(n.goal.x, n.goal.y, 0.3f) || !city.reachable(n.goal.x, n.goal.y)) c.reason = StuckReason::GoalBlocked;
                    else if (!nav.route(nav.nearestNode(n.pos), goalNode, route)) c.reason = StuckReason::NoPath;
                    else if (travelled > 3.0f) c.reason = StuckReason::Oscillating;
                    else if (city.blocked(n.pos.x + dir.x * 0.5f, n.pos.y + dir.y * 0.5f, 0.3f)) c.reason = StuckReason::Building;
                    else if (prop) c.reason = StuckReason::Prop;
                    else if (crowd > 0) c.reason = StuckReason::Crowd;
                    else c.reason = StuckReason::Unknown;
                    return c;
                });
            }
        }
        // ---- hostiles (open world and instance)
        for (const Actor& a : sim.actors()) {
            if (a.faction != Faction::Hostile || a.external) continue;
            Vec2 goal = flat(a.anim.pos);
            bool wants = false;
            const Actor* tgt = a.target ? sim.find(a.target) : nullptr;
            if (!a.alive()) {
            } else if (a.instance) {
                if (a.kind == EnemyKind::Boss) {
                } else if (a.engaged && tgt) {
                    goal = flat(tgt->anim.pos);
                    wants = length(goal - flat(a.anim.pos)) > 3.5f;
                } else if (!a.engaged) {
                    goal = a.home;
                    wants = length(goal - flat(a.anim.pos)) > 1.0f;
                }
            } else if (a.evadeTime > 0) {
                goal = a.home;
                wants = length(goal - flat(a.anim.pos)) > 1.0f;
            } else if (a.ai == Actor::Ai::Chase && tgt) {
                goal = flat(tgt->anim.pos);
                wants = true;
            }
            probe.observe(uint64_t(1) << 40 | uint32_t(a.id), false, flat(a.anim.pos), wants, [&](float travelled) {
                StuckCase c;
                c.id = a.id;
                c.what = a.name + (a.instance ? (a.engaged ? "/verfolgt" : "/kehrt heim") : a.evadeTime > 0 ? "/kehrt heim" : "/jagt");
                c.goal = goal;
                const Vec2 p = flat(a.anim.pos);
                const Vec2 dir = length(goal - p) > 1e-3f ? normalize(goal - p) : Vec2{0, 0};
                const Vec2 ahead = p + dir * 0.6f;
                if (a.instance) {
                    c.reason = !dungeon.walkable(ahead.x, ahead.y, 0.38f) ? StuckReason::Building : travelled > 3.0f ? StuckReason::Oscillating : StuckReason::Unknown;
                } else if (city.blocked(ahead.x, ahead.y, 0.38f)) {
                    c.reason = StuckReason::Building;
                } else if (hf.height(ahead.x, ahead.y) - hf.height(p.x, p.y) > 0.6f * 1.1f || hf.height(ahead.x, ahead.y) < Heightfield::SEA_LEVEL - 0.7f) {
                    c.reason = StuckReason::Slope;
                } else {
                    c.reason = travelled > 3.0f ? StuckReason::Oscillating : StuckReason::Unknown;
                }
                return c;
            });
        }
    }
    rep.watched = int(probe.tracks.size());
    rep.msPerTick = rep.ticks ? npcMs / rep.ticks : 0;
    return rep;
}

}  // namespace game
