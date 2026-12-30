#include <algorithm>
#include <cmath>

#include "game/content/maps.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float FAREWELL_SECONDS = 7.0f;
constexpr float MARCH_WARNING = 2.4f, MARCH_ACCELERATION = 2.6f, CREEP = 1.4f, SLOWING_DISTANCE = 12.0f;
constexpr float ROOTING_SECONDS = 1.2f, SAME_GROUND = 0.5f;
constexpr float FORCED_PACE = 0.75f;
constexpr float RIFT_REACH = 2.6f, RIFT_STEP_OUT = 6.0f, RIFT_IN_SIGHT = 90.0f;
constexpr float TRAIL_NEAR = 30.0f, TRAIL_AHEAD = 8.0f;
constexpr float THRUST_RATE = 2.2f;
constexpr float WAKE_SPREAD = 9.0f, WAKE_TICK = 0.5f;
constexpr float MARCH_TURN_RATE = 0.45f, STANDING_TURN_RATE = 0.22f, TURN_DEADBAND = 0.4f;
constexpr float MARCHING_SLACK = 1.5f, STANDING_SLACK = 4.0f;
constexpr float FOOTFALL_DAMAGE = 42.0f, FOOTFALL_KNOCKBACK = 9.0f, FOOTFALL_MARGIN = 1.5f, CRUSHING = 1000.0f;
constexpr float FOOTING_RATE = 1.6f, FOOT_ON_GROUND = 4.0f, FOOT_ACTOR_SCALE = 3.0f;
constexpr float STOMP_REACH = 17.0f, STOMP_RING_GAP = 0.6f;
constexpr float PAUSE_AFTER_MARCH = 2.0f;
constexpr float BOMBARD_NEAREST = 60.0f, BOMBARD_DAMAGE = 30.0f, BOMBARD_KNOCKBACK = 7.0f;
constexpr float UNEVEN_AT_MOST = 16.0f;
constexpr float BESIDE_FOOT = 3.5f;
constexpr float SWEEP_GAP = 0.4f, STREET_HEIGHT = 6.0f;
constexpr float FALLEN_BELOW = 25.0f, KEEP_BEHIND = 26.0f, FIGHTING_SHARE = 0.8f, CHASE_SLACK = 20.0f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 heading(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
float yawTo(Vec2 from, Vec2 to) { return std::atan2(to.x - from.x, to.y - from.y); }
float turnTowards(float from, float to, float most) { return from + std::clamp(std::remainder(to - from, 2 * PI), -most, most); }
float smooth(float x) { return x * x * (3.0f - 2.0f * x); }

bool firstGroup(size_t foot, size_t feet) { return feet == 4 ? foot == 0 || foot == 3 : foot == 0 || foot == 3 || foot == 4; }
bool strides(size_t foot, size_t with, size_t feet) { return feet == 2 ? foot == with : firstGroup(foot, feet) == firstGroup(with, feet); }

}

Vec2 WorldSim::steady(Vec2 at) const { return findSpawn(at.x, at.y); }

Vec2 WorldSim::colossalField() const {
    const BossRouteGraph& graph = district()->colossus.route;
    const RouteProgress& route = colossalRoute();
    if (!route.travelling()) return graph.nodes[size_t(std::max(0, route.node()))].field;
    const BossRouteEdge& edge = graph.edges[size_t(route.edge)];
    if (edge.via == Locomotion::Portal) return graph.nodes[size_t(route.along * 2 < edge.length ? edge.from : edge.to)].field;
    const std::vector<Vec2> walk = graph.walk(route.edge);
    return alongPolyline(walk, std::max(0.0f, nearestAlong(walk, colossus_.at) - KEEP_BEHIND));
}

std::vector<int> WorldSim::colossalLegsTaken() const {
    if (!district() || !colossusFights()) return {};
    return legsTaken(district()->colossus.route, colossalRoute());
}

void WorldSim::climbOnto(const MeshCollisionBvh& rubble) {
    constexpr float DEEPEST_BURIED = 8.0f;
    for (Actor& a : actors_) {
        float down = 0;
        const Vec3 above = a.anim.pos + Vec3{0, DEEPEST_BURIED, 0};
        if (a.colossal == NOT_COLOSSAL && rubble.raycast(above, {0, -1, 0}, DEEPEST_BURIED, down)) a.anim.pos.y = above.y - down;
    }
}

std::vector<std::pair<Vec2, Vec2>> WorldSim::colossalRifts() const {
    std::vector<std::pair<Vec2, Vec2>> out;
    for (const int k : colossalLegsTaken())
        if (const BossRouteEdge& edge = district()->colossus.route.edges[size_t(k)]; edge.via == Locomotion::Portal) out.push_back({edge.way.front(), edge.way.back()});
    return out;
}

Vec2 WorldSim::pursuitGoal(Vec2 from, Vec2 field) const {
    const BossRouteGraph& graph = district()->colossus.route;
    const std::vector<int> taken = colossalLegsTaken();
    for (auto leg = taken.rbegin(); leg != taken.rend(); ++leg) {
        const BossRouteEdge& edge = graph.edges[size_t(*leg)];
        if (edge.via == Locomotion::Portal) {
            const float toRift = length(edge.way.front() - from);
            if (toRift < RIFT_IN_SIGHT && toRift + length(field - edge.way.back()) < length(field - from)) return edge.way.front();
            continue;
        }
        const std::vector<Vec2> walk = graph.walk(*leg);
        const float reached = nearestAlong(walk, from);
        if (length(alongPolyline(walk, reached) - from) > TRAIL_NEAR) continue;
        const float end = leg == taken.rbegin() ? nearestAlong(walk, field) : polylineLength(walk);
        if (reached + TRAIL_AHEAD < end) return alongPolyline(walk, reached + TRAIL_AHEAD);
    }
    return field;
}

const BossRouteNode& WorldSim::colossalStop() const {
    const BossRouteGraph& graph = district()->colossus.route;
    const RouteProgress& route = colossalRoute();
    return graph.nodes[size_t(route.travelling() ? graph.edges[size_t(route.edge)].to : std::max(0, route.node()))];
}

Vec2 WorldSim::partGround(size_t part) const { return colossalStop().parts[part]; }

void WorldSim::rootPart(size_t part, float dt) {
    RootedPart& root = colossus_.partRoots[part];
    const Vec2 ground = partGround(part);
    const bool stays = length(ground - root.at) < SAME_GROUND && !colossusOnTrial();
    root.grown = std::clamp(root.grown + (stays ? dt : -dt) / ROOTING_SECONDS, 0.0f, 1.0f);
    if (!stays && root.grown <= 0) root.at = ground;
}

Vec2 WorldSim::colossalPartAt(size_t part) const { return part < colossus_.partRoots.size() ? colossus_.partRoots[part].at : Vec2{}; }

float WorldSim::colossalPartGrown(size_t part) const { return part < colossus_.partRoots.size() ? colossus_.partRoots[part].grown : 0.0f; }

Vec2 WorldSim::footRest(const ColossalLegsDef& legs, size_t foot) const {
    const Vec2 ahead = heading(colossus_.yaw), aside{ahead.y, -ahead.x};
    return colossus_.at + aside * legs.stance[foot].x + ahead * legs.stance[foot].y;
}

Vec2 WorldSim::clearOfFeet(Vec2 at) const {
    for (const ColossalFoot& foot : colossus_.feet) {
        const Actor* leg = find(foot.actor);
        const Vec2 away = at - foot.at;
        const float distance = length(away), kept = leg ? leg->girth + BESIDE_FOOT : 0.0f;
        if (distance >= kept) continue;
        at = foot.at + (distance > 0.1f ? away * (1.0f / distance) : heading(colossus_.yaw)) * kept;
    }
    return at;
}

float WorldSim::footFloor(Vec2 at) const {
    const float under = floorAt(colossus_.at), floor = floorAt(at);
    return std::abs(floor - under) > UNEVEN_AT_MOST ? under : floor;
}

void WorldSim::plantFeet(const DistrictDef& def) {
    const ColossalLegsDef& legs = def.colossus.legs;
    for (size_t i = 0; i < legs.stance.size(); ++i) {
        ColossalFoot foot;
        foot.at = foot.from = foot.to = footRest(legs, i);
        foot.floor = foot.floorFrom = foot.floorTo = footFloor(foot.at);
        Actor a;
        a.id = nextId_++;
        a.faction = Faction::Hostile;
        a.kind = EnemyKind::Boss;
        a.external = true;
        a.engaged = true;
        a.colossal = COLOSSAL_FOOT;
        a.name = def.colossus.name;
        a.anim.scale = FOOT_ACTOR_SCALE;
        a.anim.pos = {foot.at.x, foot.floor, foot.at.y};
        a.girth = legs.foot;
        a.hp = a.maxHp = 1;
        actors_.push_back(a);
        foot.actor = a.id;
        foot.health = a.hp;
        colossus_.feet.push_back(foot);
    }
}

void WorldSim::removeParts() {
    for (int& id : colossus_.parts) {
        removeActor(id);
        id = 0;
    }
    colossus_.shards.clear();
}

void WorldSim::removeColossus() {
    for (const ColossalFoot& foot : colossus_.feet) removeActor(foot.actor);
    removeActor(colossus_.body);
    colossus_ = {};
}

void WorldSim::woundThroughFeet() {
    Actor* boss = find(colossus_.body);
    if (!boss) return;
    float lost = 0;
    for (const ColossalFoot& foot : colossus_.feet)
        if (const Actor* leg = find(foot.actor)) lost += std::max(0.0f, foot.health - leg->hp);
    if (lost > 0 && boss->alive()) {
        boss->hp = std::max(stationFloor(*boss), boss->hp - lost);
        if (!boss->alive()) {
            boss->anim.action = Action::Death;
            boss->anim.actionTime = 0;
        }
    }
    for (ColossalFoot& foot : colossus_.feet) {
        Actor* leg = find(foot.actor);
        if (!leg) continue;
        leg->maxHp = boss->maxHp;
        leg->hp = foot.health = boss->hp;
        leg->regenDelay = 1;
        leg->threat.clear();
    }
}

void WorldSim::stepWith(const DistrictDef& def, ColossalFoot& foot, Vec2 to, float seconds) {
    foot.from = foot.at;
    foot.to = to;
    foot.floorFrom = foot.floor;
    foot.floorTo = footFloor(to);
    foot.progress = 0;
    foot.seconds = seconds;
    if (!districts_->status(def.map).encounter.active) return;
    Telegraph t;
    t.owner = colossus_.body;
    t.center = to;
    t.radius = def.colossus.legs.foot + FOOTFALL_MARGIN;
    t.windup = seconds;
    t.amount = FOOTFALL_DAMAGE * districts_->influence(def.map, InfluenceOn::Damage);
    t.knockback = FOOTFALL_KNOCKBACK;
    t.destruction = CRUSHING;
    t.animStarted = true;
    telegraphs_.push_back(t);
}

void WorldSim::swingFoot(const DistrictDef& def, ColossalFoot& foot, float dt) {
    if (foot.planted()) return;
    foot.progress = std::min(1.0f, foot.progress + dt / std::max(0.1f, foot.seconds));
    const float along = smooth(foot.progress);
    foot.at = foot.from + (foot.to - foot.from) * along;
    foot.floor = foot.floorFrom + (foot.floorTo - foot.floorFrom) * along;
    foot.lift = foot.planted() ? 0.0f : def.colossus.legs.lift * std::sin(PI * foot.progress);
}

void WorldSim::stepAsNeeded(const DistrictDef& def) {
    const ColossalLegsDef& legs = def.colossus.legs;
    const size_t count = colossus_.feet.size();
    if (std::any_of(colossus_.feet.begin(), colossus_.feet.end(), [](const ColossalFoot& f) { return !f.planted(); })) return;
    const float speed = length(colossus_.pace);
    const Vec2 course = speed > 0.1f ? colossus_.pace * (1.0f / speed) : Vec2{0, 0};
    std::vector<float> behind(count);
    size_t worst = 0;
    for (size_t i = 0; i < count; ++i) {
        const Vec2 off = footRest(legs, i) - colossus_.feet[i].at;
        const float ahead = dot(off, course);
        behind[i] = speed > 0.1f ? ahead + 0.5f * length(off - course * ahead) : length(off);
        if (behind[i] > behind[worst]) worst = i;
    }
    const float slack = speed > 0.1f ? MARCHING_SLACK : STANDING_SLACK;
    if (count == 0 || behind[worst] < slack) return;
    const RouteProgress& route = colossalRoute();
    const float left = route.travelling() ? def.colossus.route.edges[size_t(route.edge)].length - route.along : 0.0f;
    const Vec2 lead = course * std::min(left, 1.5f * speed * legs.step);
    for (size_t i = 0; i < count; ++i)
        if (strides(i, worst, count)) stepWith(def, colossus_.feet[i], footRest(legs, i) + lead, legs.step);
}

void WorldSim::hoverFeet(const DistrictDef& def, float dt) {
    const ColossalLegsDef& legs = def.colossus.legs;
    const bool burning = districts_->status(def.map).encounter.active && colossus_.rising <= 0 && colossus_.farewell <= 0 && length(colossus_.pace) > 0.1f;
    for (size_t i = 0; i < colossus_.feet.size(); ++i) {
        ColossalFoot& foot = colossus_.feet[i];
        foot.at = foot.at + (footRest(legs, i) - foot.at) * std::min(1.0f, THRUST_RATE * dt);
        foot.from = foot.to = foot.at;
        foot.floor = footFloor(foot.at);
        foot.seconds -= dt;
        if (!burning || foot.seconds > 0) continue;
        foot.seconds = legs.step * float(colossus_.feet.size());
        Telegraph t;
        t.owner = colossus_.body;
        t.center = foot.at + colossus_.pace * legs.step;
        t.radius = legs.foot + FOOTFALL_MARGIN;
        t.windup = legs.step;
        t.amount = FOOTFALL_DAMAGE * districts_->influence(def.map, InfluenceOn::Damage);
        t.knockback = FOOTFALL_KNOCKBACK;
        t.destruction = CRUSHING;
        t.animStarted = true;
        telegraphs_.push_back(t);
    }
}

void WorldSim::tendFeet(const DistrictDef& def, float dt) {
    const Actor* boss = find(colossus_.body);
    if (def.colossus.legs.glides) {
        hoverFeet(def, dt);
    } else {
        for (ColossalFoot& foot : colossus_.feet) swingFoot(def, foot, dt);
        if (boss && boss->alive() && colossus_.farewell <= 0 && colossus_.rising <= 0 && colossus_.stagger <= 0) stepAsNeeded(def);
    }
    float ground = 0;
    for (const ColossalFoot& foot : colossus_.feet) {
        ground += foot.floor / float(colossus_.feet.size());
        Actor* leg = find(foot.actor);
        if (!leg) continue;
        leg->anim.pos = {foot.at.x, foot.floor + foot.lift, foot.at.y};
        leg->anim.velocity = {0, 0};
        leg->anim.yaw = colossus_.yaw;
    }
    if (!colossus_.feet.empty()) colossus_.footing += (ground - colossus_.footing) * std::min(1.0f, FOOTING_RATE * dt);
}

void WorldSim::setOut(const DistrictDef& def) {
    const RouteChoice choice = districts_->decideRoute(def.map);
    if (choice.edge < 0) return;
    districts_->depart(def.map, choice);
    colossus_.wadeIn = MARCH_WARNING;
    const BossRouteNode& next = def.colossus.route.nodes[size_t(def.colossus.route.edges[size_t(choice.edge)].to)];
    if (choice.forced) announce(def.colossus.name + " bricht sich gewaltsam eine Bahn: " + next.name + "!");
    else announce(next.announce.empty() ? def.colossus.name + " zieht weiter: " + next.name + "!" : next.announce);
}

void WorldSim::arrive(const DistrictDef& def) {
    districts_->arrive(def.map);
    restoreParts();
    colossus_.pace = {0, 0};
    colossus_.faded = 0;
    colossus_.pause = std::max(colossus_.pause, PAUSE_AFTER_MARCH);
    const BossRouteNode& node = def.colossus.route.nodes[size_t(colossalRoute().node())];
    if (!node.trap.empty() && districts_->status(def.map).flag(node.trap) > 0) {
        colossus_.stagger = def.colossus.ritual.stagger;
        announce(def.colossus.name + " laeuft in die Falle: jetzt zuschlagen!");
    }
}

void WorldSim::march(const DistrictDef& def, float dt) {
    colossus_.wadeIn = std::max(0.0f, colossus_.wadeIn - dt);
    if (colossus_.wadeIn > 0 || colossus_.stagger > 0) {
        colossus_.pace = {0, 0};
        return;
    }
    RouteProgress& route = districts_->encounter(def.map).route;
    const BossNavigationController controller(def.colossus.route, route);
    const BossRouteEdge& edge = def.colossus.route.edges[size_t(route.edge)];
    const float cruising = edge.length / edge.seconds * (route.forced ? FORCED_PACE : 1.0f);
    const Vec2 before = colossus_.at;
    if (edge.via == Locomotion::Portal) {
        route.along += cruising * dt;
        colossus_.faded = 1.0f - std::abs(2.0f * std::min(1.0f, route.along / edge.length) - 1.0f);
        colossus_.pace = {0, 0};
        if (const Vec2 now = controller.position(); length(now - before) > 1.0f) {
            colossus_.at = now;
            colossus_.yaw = controller.yaw();
            for (size_t i = 0; i < colossus_.feet.size(); ++i) colossus_.feet[i].at = footRest(def.colossus.legs, i);
            colossus_.footing = floorAt(now);
        }
    } else {
        const float way = controller.yaw();
        colossus_.yaw = turnTowards(colossus_.yaw, way, MARCH_TURN_RATE * dt);
        const float aligned = std::max(0.0f, std::cos(way - colossus_.yaw));
        const float eased = std::clamp((edge.length - route.along) / SLOWING_DISTANCE, std::min(1.0f, CREEP / cruising), 1.0f);
        const float speed = std::min(cruising * aligned * aligned * eased, length(colossus_.pace) + MARCH_ACCELERATION * dt);
        route.along += speed * dt;
        colossus_.at = controller.position();
        colossus_.pace = heading(way) * speed;
        leaveWake(def, dt);
    }
    if (route.along >= edge.length) arrive(def);
}

void WorldSim::rest(const DistrictDef& def, float dt) {
    if (districts_->atDestination(def.map)) {
        if (!colossus_.finale) announce(def.colossus.finale);
        colossus_.finale = true;
        return;
    }
    if (colossus_.channel > 0 || colossus_.stagger > 0 || colossus_.rising > 0 || titanTrial()) return;
    RouteProgress& route = districts_->encounter(def.map).route;
    route.halt -= dt;
    if (route.halt <= 0) setOut(def);
}

void WorldSim::leaveWake(const DistrictDef& def, float dt) {
    const ColossalDef& c = def.colossus;
    if (c.wake < 0 || (colossus_.wakeIn -= dt) > 0) return;
    colossus_.wakeIn = c.wakeGap;
    const ColossalAttackDef& attack = c.attacks[size_t(c.wake)];
    const Vec2 ahead = heading(colossus_.yaw), aside{ahead.y, -ahead.x};
    for (int k = 0; k < attack.count; ++k) {
        Telegraph t = colossalTelegraph(def, attack);
        t.center = colossus_.at - ahead * c.girth + aside * ((float(k) - 0.5f * float(attack.count - 1)) * WAKE_SPREAD);
        if (attack.seconds > 0) {
            t.arming = attack.windup;
            t.windup = attack.windup + attack.seconds;
            t.tick = WAKE_TICK;
            t.drift = aside * (attack.speed * (k % 2 == 0 ? 1.0f : -1.0f));
        }
        telegraphs_.push_back(t);
    }
}

void WorldSim::useRifts() {
    const std::vector<std::pair<Vec2, Vec2>> rifts = colossalRifts();
    for (const auto& [here, there] : rifts)
        for (Actor& a : actors_) {
            if (!partyMember(a) || !a.alive()) continue;
            const bool enters = length(flat(a.anim.pos) - here) < RIFT_REACH, returns = length(flat(a.anim.pos) - there) < RIFT_REACH;
            if (!enters && !returns) continue;
            const Vec2 mouth = enters ? there : here;
            const Vec2 out = steady(mouth + heading(a.anim.yaw) * RIFT_STEP_OUT);
            a.anim.pos = {out.x, floorAt(out), out.y};
        }
}

void WorldSim::faceHeroes(const DistrictDef& def, float dt) {
    colossus_.pace = {0, 0};
    const std::vector<Vec2> heroes = heroesNear(colossus_.at, def.colossus.arena);
    if (heroes.empty() || colossus_.rising > 0 || colossus_.stagger > 0) return;
    Vec2 middle;
    for (const Vec2 h : heroes) middle = middle + h * (1.0f / float(heroes.size()));
    const float want = yawTo(colossus_.at, middle);
    if (std::abs(std::remainder(want - colossus_.yaw, 2 * PI)) > TURN_DEADBAND) colossus_.yaw = turnTowards(colossus_.yaw, want, STANDING_TURN_RATE * dt);
}

void WorldSim::trample(const DistrictDef& def, float dt) {
    if (!districts_->status(def.map).encounter.active || colossus_.farewell > 0) return;
    districts_->trample(def.map, colossus_.at, colossus_.footing);
    colossus_.sweepIn -= dt;
    if (colossus_.sweepIn > 0) return;
    colossus_.sweepIn = SWEEP_GAP;
    strikeGround(colossus_.at, def.colossus.reachAt(STREET_HEIGHT));
}

void WorldSim::standColossus(const DistrictDef& def, float dt) {
    woundThroughFeet();
    Actor* boss = find(colossus_.body);
    if (!boss) return;
    const ColossalDef& c = def.colossus;
    colossus_.rising = std::max(0.0f, colossus_.rising - dt);
    if (boss->alive() && colossus_.farewell <= 0) {
        if (colossusMarches()) {
            march(def, dt);
        } else {
            faceHeroes(def, dt);
            rest(def, dt);
        }
        trample(def, dt);
        useRifts();
    }
    tendFeet(def, dt);
    const float leaving = colossus_.farewell > 0 ? 1.0f - colossus_.farewell / FAREWELL_SECONDS : 0.0f;
    const float under = std::max(colossus_.rising / COLOSSAL_RISE_SECONDS, boss->alive() ? leaving : 0.0f);
    colossus_.sunk = under * under * (c.vessel.empty() ? c.height : c.legs.hip);
    boss->anim.pos = {colossus_.at.x, colossus_.footing - colossus_.sunk, colossus_.at.y};
    boss->anim.yaw = colossus_.yaw;
    boss->anim.velocity = {0, 0};
    boss->regenDelay = 1;
    boss->threat.clear();
    if (boss->anim.action == Action::None) boss->enemy.rate = 1;
}

void WorldSim::keepOutsideColossus() {
    for (const ColossalFoot& foot : colossus_.feet) {
        const Actor* leg = find(foot.actor);
        if (!leg || foot.lift > FOOT_ON_GROUND) continue;
        for (Actor& a : actors_) {
            if (a.colossal != NOT_COLOSSAL) continue;
            const Vec2 off = flat(a.anim.pos) - foot.at;
            const float distance = length(off);
            if (distance >= leg->girth) continue;
            const Vec2 out = distance > 1e-3f ? off * (1.0f / distance) : heading(colossus_.yaw);
            a.anim.pos.x = foot.at.x + out.x * leg->girth;
            a.anim.pos.z = foot.at.y + out.y * leg->girth;
        }
    }
}

void WorldSim::stomp(const DistrictDef& def, const ColossalAttackDef& attack) {
    const ColossalLegsDef& legs = def.colossus.legs;
    const Vec2 aim = colossalAim(def, attack, 0);
    size_t chosen = colossus_.feet.size();
    float best = 1e9f;
    for (size_t i = 0; i < colossus_.feet.size(); ++i) {
        const float d = length(footRest(legs, i) - aim);
        if (colossus_.feet[i].planted() && d < best) best = d, chosen = i;
    }
    if (chosen == colossus_.feet.size()) return;
    const Vec2 rest = footRest(legs, chosen), off = aim - rest;
    const Vec2 to = rest + off * std::min(1.0f, STOMP_REACH / std::max(0.1f, length(off)));
    stepWith(def, colossus_.feet[chosen], to, attack.windup);
    for (int k = 1; k < attack.count; ++k) {
        Telegraph ring = colossalTelegraph(def, attack);
        ring.center = to;
        ring.shape = Telegraph::Ring;
        ring.inner = legs.foot + FOOTFALL_MARGIN + float(k - 1) * (attack.radius + attack.spacing);
        ring.radius = ring.inner + attack.radius;
        ring.windup += STOMP_RING_GAP * float(k);
        telegraphs_.push_back(ring);
    }
}

void WorldSim::bombard(const DistrictDef& def, float dt) {
    if (def.colossus.bombardGap <= 0 || colossus_.stagger > 0 || (colossus_.bombardIn -= dt) > 0) return;
    colossus_.bombardIn = def.colossus.bombardGap;
    const DistrictStatus& status = districts_->status(def.map);
    std::vector<int> standing;
    for (size_t i = 0; i < def.structures.size(); ++i)
        if (def.structures[i].house() && def.structures[i].building != def.colossus.vessel && status.structures[i].integrity > 0 &&
            length(def.structures[i].at - colossus_.at) > BOMBARD_NEAREST)
            standing.push_back(int(i));
    colossus_.bombarded = standing.empty() ? -1 : standing[size_t(rng_.intRange(0, int(standing.size()) - 1))];
    if (colossus_.bombarded < 0) return;
    const StructureDef& house = def.structures[size_t(colossus_.bombarded)];
    Telegraph t;
    t.owner = colossus_.body;
    t.center = house.at;
    t.radius = length(house.half);
    t.windup = COLOSSAL_SHELL_SECONDS;
    t.amount = BOMBARD_DAMAGE;
    t.knockback = BOMBARD_KNOCKBACK;
    t.destruction = CRUSHING;
    t.animStarted = true;
    telegraphs_.push_back(t);
}

bool WorldSim::followColossus(Actor& a, Intent& in) {
    const DistrictDef* def = district();
    if (!def || !colossusFights() || a.id != actors_[0].id) return false;
    const Vec2 field = colossalField();
    const float close = colossusMarches() ? CHASE_SLACK : def->colossus.arena * FIGHTING_SHARE;
    if (a.anim.pos.y < floorAt(field) - FALLEN_BELOW) {
        const Vec2 back = steady(field);
        a.anim.pos = {back.x, floorAt(back), back.y};
        a.course = {};
        return false;
    }
    if (length(flat(a.anim.pos) - field) < close) return false;
    in.move = botMove(a, pursuitGoal(flat(a.anim.pos), field), 1.5f);
    in.sprint = true;
    return true;
}

}
