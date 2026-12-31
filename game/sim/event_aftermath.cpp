#include <algorithm>
#include <cmath>

#include "game/content/enemy_defs.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float BLESSED_SECONDS = 360.0f, RUINED_SECONDS = 300.0f, NEGLECTED_SECONDS = 150.0f, HELD_SECONDS = 480.0f, SIGNS_FALL_SECONDS = 4.0f;
constexpr float SPOT_RING = 4.5f, SAME_PLACE = 25.0f, HEALED_FROM = 40.0f, TICK_SECONDS = 0.8f;
constexpr float FEAST_HEALING = 0.02f, STEAM_REFILL = 60.0f, ENERGY_REFILL = 12.0f, LEAST_LIFE = 0.15f, SPARED_ENEMY_LIFE = 0.1f;
constexpr float CAMP_WAKES = 75.0f, CAMP_SLEEPS = 170.0f, CAMP_NEAR = 60.0f, CAMP_REWARD = 0.4f, CAMP_RING = 4.0f;
constexpr float NEWS_SECONDS = 6.0f;
constexpr int CAMP_BODIES = 6;
constexpr float POST_RING = 8.5f, POST_ASTRAY = 13.0f, POST_STEP = 1.2f, POSTS_APART = 5.0f;
constexpr int POSTS = 3;
constexpr size_t MOST_TRACES = 10, SPOTS = 3;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }

struct Harm {
    float life = 0, slow = 0, energy = 0;
};
Harm harmOf(TraceKind kind) {
    switch (kind) {
        case TraceKind::Fire: return {0.04f, 0, 0};
        case TraceKind::Steam: return {0.03f, 0.15f, 0};
        case TraceKind::Spores: return {0.015f, 0.35f, 0};
        case TraceKind::Curse: return {0.015f, 0, 12.0f};
        case TraceKind::Rift: return {0, 0.5f, 0};
        default: return {};
    }
}
}

void WorldSim::leaveTrace(const WorldEvent& e, EventOutcome outcome) {
    const EventDef& def = eventDefs_->events[size_t(e.def)];
    const EnemyTheme* theme = enemies_ ? enemies_->theme(def.theme) : nullptr;
    const TraceKind kind = traceOf(def, theme ? theme->id : std::string(), outcome);
    const Vec2 at = eventFocus(e);
    if (outcome == EventOutcome::Success) std::erase_if(traces_, [&](const EventTrace& t) { return traceHarms(t.kind) && t.actors.empty() && length(t.at - at) < HEALED_FROM; });
    std::erase_if(traces_, [&](const EventTrace& t) { return t.actors.empty() && length(t.at - at) < 1.0f; });
    if (kind == TraceKind::None) return;
    EventTrace trace;
    trace.id = nextTrace_++;
    trace.kind = kind, trace.def = e.def, trace.at = at;
    if (traceHarms(kind)) trace.faction = occupierOf(e.def), occupy(trace);
    trace.life = !traceHarms(kind) ? (outcome == EventOutcome::Success ? BLESSED_SECONDS : 0.5f * BLESSED_SECONDS) : trace.held() ? HELD_SECONDS : e.begun() ? RUINED_SECONDS : NEGLECTED_SECONDS;
    const EventSite& site = eventSite(e);
    trace.spots = traceSpots(at);
    for (size_t k = 0; k < std::min(SPOTS, site.objectives.size()); ++k) trace.spots[k] = eventObjective(e, k);
    if (traces_.size() >= MOST_TRACES) dismissCamp(traces_.front()), traces_.erase(traces_.begin());
    traces_.push_back(std::move(trace));
}

std::vector<Vec2> WorldSim::traceSpots(Vec2 at) const {
    std::vector<Vec2> spots;
    for (size_t k = 0; k < SPOTS; ++k) {
        const float around = 2 * PI * float(k) / float(SPOTS) + 0.7f;
        spots.push_back(findSpawn(at.x + std::sin(around) * SPOT_RING, at.y + std::cos(around) * SPOT_RING));
    }
    return spots;
}

bool WorldSim::keptClear(Vec2 at) const {
    return std::any_of(traces_.begin(), traces_.end(), [&](const EventTrace& t) { return t.kind == TraceKind::Guarded && length(t.at - at) < traceReach(t.kind); });
}

void WorldSim::blessHeroes(const EventTrace& trace, float dt) {
    for (Actor& a : actors_) {
        if (!partyMember(a) || !a.alive() || length(flat(a.anim.pos) - trace.at) > traceReach(trace.kind)) continue;
        if (trace.kind == TraceKind::Feast) a.hp = std::min(a.maxHp, a.hp + FEAST_HEALING * a.maxHp * dt);
        if (trace.kind != TraceKind::Repaired) continue;
        a.steam = std::min(a.maxSteam, a.steam + STEAM_REFILL * dt);
        a.energy = std::min(a.maxEnergy, a.energy + ENERGY_REFILL * dt);
    }
}

/** Wears down friend and foe alike but never strikes anybody dead: a place to avoid, or to lure enemies into. */
void WorldSim::plagueWalkers(const EventTrace& trace) {
    const Harm harm = harmOf(trace.kind);
    const float reach = traceReach(trace.kind);
    for (Actor& a : actors_) {
        if (!a.reachable() || a.instance || a.external || a.colossal != NOT_COLOSSAL || a.anim.airborne) continue;
        const Vec2 here = flat(a.anim.pos);
        if (std::none_of(trace.spots.begin(), trace.spots.end(), [&](Vec2 spot) { return length(spot - here) < reach; })) continue;
        const bool hostile = a.faction == Faction::Hostile;
        if (hostile && (a.kind == EnemyKind::Boss || std::find(trace.actors.begin(), trace.actors.end(), a.id) != trace.actors.end())) continue;
        const float left = a.maxHp * (hostile ? SPARED_ENEMY_LIFE : LEAST_LIFE);
        if (harm.life > 0 && a.hp > left) damageFrom(0, a.anim.pos, a, std::min(harm.life * a.maxHp, a.hp - left), 0.0f, false, true);
        if (harm.energy > 0) a.energy = std::max(0.0f, a.energy - harm.energy);
        if (harm.slow > 0 && hostile) applyControl(0, a, 0, harm.slow, 2 * TICK_SECONDS, 0, {});
        else if (harm.slow > 0) afflict(a, harm.slow, 1.5f * TICK_SECONDS, 0, trace.at);
    }
}

std::vector<int> WorldSim::occupantsOf(int def) const {
    for (const EventStage& stage : eventDefs_->events[size_t(def)].stages)
        for (const EventWave& wave : stage.waves)
            if (std::vector<int> band = warbandOf(wave, CAMP_BODIES, 0); !band.empty()) return band.resize(std::min(band.size(), size_t(CAMP_BODIES))), band;
    return {};
}

int WorldSim::occupierOf(int def) const {
    const std::vector<int> band = occupantsOf(def);
    return band.empty() || !enemies_ ? -1 : enemies_->enemies[size_t(band.front())].faction;
}

void WorldSim::manCamp(EventTrace& trace) {
    const std::vector<int> band = occupantsOf(trace.def);
    trace.manned = true;
    for (size_t k = 0; k < band.size(); ++k) {
        const float around = 2 * PI * float(k) / float(CAMP_BODIES);
        const Vec2 post = findSpawn(trace.at.x + std::sin(around) * CAMP_RING, trace.at.y + std::cos(around) * CAMP_RING);
        const int id = spawnEnemy(band[k], post);
        if (Actor* fresh = find(id)) fresh->home = post, fresh->enemy.garrison = trace.id, emerge(*fresh), trace.actors.push_back(id);
    }
}

void WorldSim::dismissCamp(EventTrace& trace) {
    for (const int id : trace.actors)
        if (const Actor* a = find(id); a && a->alive()) removeActor(id);
    trace.actors.clear();
    trace.manned = false;
}

bool WorldSim::holdsCamp(EventTrace& trace) {
    const float away = nearestPlayerDistance(trace.at);
    if (!trace.manned) {
        if (away < CAMP_WAKES) manCamp(trace);
        return !trace.manned || !trace.actors.empty();
    }
    if (away > CAMP_SLEEPS) return dismissCamp(trace), true;
    const bool stands = std::any_of(trace.actors.begin(), trace.actors.end(), [&](int id) { const Actor* a = find(id); return a && a->alive(); });
    if (stands) return true;
    if (away < CAMP_NEAR) {
        const EventDef& def = eventDefs_->events[size_t(trace.def)];
        const int coins = int(std::lround(CAMP_REWARD * float(def.coins)));
        progress_.coins += coins;
        notices_.push_back({RewardNotice::Coins, "Platz befreit", coins});
        grantExperience(int(std::lround(CAMP_REWARD * float(def.xp))));
        announce("Der Platz ist befreit. Er gehoert wieder den Leuten.");
    }
    return false;
}

std::vector<Vec2> WorldSim::labourPosts(Vec2 at) const {
    std::vector<Vec2> posts;
    const float floor = floorAt(at);
    for (int k = 0; k < 2 * POSTS && int(posts.size()) < POSTS; ++k) {
        const float around = 2 * PI * float(k) / float(POSTS) + (k < POSTS ? 1.7f : 0.65f);
        const Vec2 post = findSpawn(at.x + std::sin(around) * POST_RING, at.y + std::cos(around) * POST_RING);
        const bool apart = std::all_of(posts.begin(), posts.end(), [&](Vec2 other) { return length(other - post) > POSTS_APART; });
        if (apart && length(post - at) < POST_ASTRAY && std::abs(floorAt(post) - floor) < POST_STEP) posts.push_back(post);
    }
    return posts;
}

void WorldSim::occupy(EventTrace& trace) {
    if (trace.faction >= 0) trace.posts = labourPosts(trace.at);
}

/** The signs come down within a few seconds; nothing harms anybody any more. */
void WorldSim::freePlace(EventTrace& trace) {
    trace.actors.clear();
    trace.freed = true;
    trace.life = std::min(trace.life, trace.age + SIGNS_FALL_SECONDS);
}

std::string WorldSim::newsOf(const EventTrace& trace) const {
    if (!trace.held() || !enemies_) return traceNews(trace.kind);
    return "Ueberrannt: " + enemies_->factions[size_t(trace.faction)].name + ". Vertreibt sie, dann gehoert der Platz wieder den Leuten!";
}

void WorldSim::updateTraces(float dt) {
    const bool titanWakes = colossusFights();
    for (size_t k = 0; k < traces_.size(); ++k) {
        EventTrace& trace = traces_[k];
        const bool besieged = titanWakes && !farFromTrouble(trace.at);
        trace.age += dt;
        if (!besieged && trace.age >= NEWS_SECONDS && trace.age - dt < NEWS_SECONDS && nearestPlayerDistance(trace.at) < EVENT_ENGAGE_RANGE) announce(newsOf(trace));
        const bool busyAgain = std::any_of(worldEvents_.begin(), worldEvents_.end(), [&](const WorldEvent& e) { return e.engaged && length(eventFocus(e) - trace.at) < SAME_PLACE; });
        if (trace.age > trace.life || busyAgain) {
            dismissCamp(trace);
            trace.kind = TraceKind::None;
            continue;
        }
        if (besieged) {
            if (trace.manned) dismissCamp(trace);
            continue;
        }
        if (trace.held() && !holdsCamp(trace)) freePlace(trace);
        if (trace.freed) continue;
        if (!traceHarms(trace.kind)) blessHeroes(trace, dt);
        else if ((trace.sinceTick += dt) >= TICK_SECONDS) trace.sinceTick = 0, plagueWalkers(trace);
    }
    std::erase_if(traces_, [](const EventTrace& t) { return t.kind == TraceKind::None; });
}

void WorldSim::layTrace(int def, TraceKind kind, Vec2 at) {
    EventTrace trace;
    trace.id = nextTrace_++;
    trace.kind = kind, trace.def = def, trace.at = at, trace.life = RUINED_SECONDS;
    if (traceHarms(kind)) trace.faction = occupierOf(def), occupy(trace);
    trace.spots = traceSpots(at);
    traces_.push_back(std::move(trace));
}

}  // namespace game
