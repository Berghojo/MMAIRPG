#include <algorithm>
#include <cmath>
#include <utility>

#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float NOTICED_FROM = 11.0f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 headingOf(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
float yawOf(Vec2 direction) { return std::atan2(direction.x, direction.y); }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
bool light(const Actor& o) { return o.kind != EnemyKind::Boss && o.kind != EnemyKind::Brute && colossalGirth(o) <= 0; }
float girthOf(const Actor& o) { return std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o)); }
bool isNode(ZoneKind kind) { return kind == ZoneKind::Drone || kind == ZoneKind::Scout || kind == ZoneKind::Relay || kind == ZoneKind::Wingman || kind == ZoneKind::Lens; }
float distanceToSegment(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab = b - a;
    const float squared = dot(ab, ab), along = squared > 1e-8f ? std::clamp(dot(p - a, ab) / squared, 0.0f, 1.0f) : 0.0f;
    return length(p - (a + ab * along));
}
/** 0, 1, -1, 2, -2 ...: bodies on a rope end up side by side. */
float fanned(size_t index) { return float((index + 1) / 2) * (index % 2 ? 1.0f : -1.0f); }
}  // namespace

// ---------------------------------------------------------------------------------------------- the hook

/** The moment the hook sits: whoever is on it answers to `Hooked`, and light bodies come along the rope. */
void WorldSim::biteHook(Actor& a, const SkillDef& sk) {
    constexpr float HELD = 0.7f, LET_GO = 0.3f;
    if (predicting_) return;
    AbilityRun& run = a.ability;
    Actor* o = find(run.hooked);
    if (!o || !hostileTo(a, *o)) return;
    const int caught = o->id;
    const Vec2 way = unitOr(flat(o->anim.pos) - flat(a.anim.pos), run.aim);
    o->fx.ropeBy = a.id, o->fx.ropeTime = sk.motion.end - sk.motion.start + LET_GO;
    if (run.reeling) applyControl(a.id, *o, HELD, 0, 0, 0, way);
    if (run.reeling && light(*o)) run.prey.push_back({caught, o->anim.pos, 0});
    raise(a, TriggerEvent::Hooked, {sk, run.slot, o->anim.pos, way, caught, 0, 1});
    if (sk.skewers > 0) skewerLine(a, sk, caught);
}

/** Reeled in, the bodies slide up to the hero; when the hero flies instead, whoever is swept up slides along with them. */
void WorldSim::dragPrey(Actor& a, const SkillDef&, float to) {
    constexpr float IN_FRONT = 1.7f, STEP = 0.5f, DAZED = 0.35f;
    if (predicting_) return;
    AbilityRun& run = a.ability;
    for (const AbilityRun::Prey& p : run.prey) {
        Actor* o = find(p.id);
        if (!o || !o->alive()) continue;
        const Vec2 ahead = rotateOnGround(run.aim, p.turn) * IN_FRONT;
        const Vec3 goal = a.anim.pos + Vec3{ahead.x, 0, ahead.y};
        const Vec3 at = p.from + (goal - p.from) * to;
        o->dashTime = 0;
        o->fx.stunTime = std::max(o->fx.stunTime, DAZED);
        o->anim.yaw = yawOf(run.aim * -1.0f);
        const float level = std::exchange(o->anim.pos.y, at.y);
        if (!walkable(*o, at.x, at.z)) {
            o->anim.pos.y = level;
            continue;
        }
        o->anim.pos = {at.x, ground_.height(at.x, at.z, at.y + STEP), at.z};
    }
}

std::vector<int> WorldSim::skewered(const Actor& a, const SkillDef& sk) const {
    constexpr float OTHER_LEVEL = 3.0f;
    const Vec2 from = flat(a.anim.pos), way = a.ability.direction;
    bool walled = false;
    const float reach = freeWay(a, way, sk.motion.distance, walled);
    std::vector<std::pair<float, int>> line;
    for (const Actor& o : actors_) {
        const Vec2 to = flat(o.anim.pos) - from;
        const float along = dot(to, way);
        if (hostileTo(a, o) && along > 0 && along <= reach + girthOf(o) && length(to - way * along) <= sk.skewers + girthOf(o) && std::abs(o.anim.pos.y - a.anim.pos.y) <= OTHER_LEVEL)
            line.push_back({along, o.id});
    }
    std::sort(line.begin(), line.end());
    std::vector<int> out;
    for (const auto& [along, id] : line) out.push_back(id);
    return out;
}

void WorldSim::skewerLine(Actor& a, const SkillDef& sk, int bitten) {
    constexpr size_t MOST = 9;
    constexpr float FAN = 0.3f, HELD = 0.7f, FURTHER_SHARE = 0.75f;
    AbilityRun& run = a.ability;
    for (const int id : skewered(a, sk)) {
        Actor* o = find(id);
        if (!o || !o->alive() || id == bitten) continue;
        const Vec2 way = run.direction;
        skillHit(a, *o, sk, sk.damage * FURTHER_SHARE * outgoing(a), way, {sk, run.slot, o->anim.pos, way, id, 1, FURTHER_SHARE});
        if (!o->alive() || !light(*o) || run.prey.size() >= MOST) continue;
        o->fx.ropeBy = a.id;
        applyControl(a.id, *o, HELD, 0, 0, 0, way);
        run.prey.push_back({id, o->anim.pos, FAN * fanned(run.prey.size())});
    }
}

/** The current of the rope beats twice a second until the time is up, a body falls or the rope is too long. */
void WorldSim::tickTether(Actor& victim, float dt) {
    constexpr float BEAT = 0.5f, HOLDS = 0.6f, LONGEST = 34.0f;
    SkillEffects& fx = victim.fx;
    Actor* by = find(fx.tetherBy);
    const SkillDef& sk = abilityDef(fx.tetherFrom, fx.tetherBuild);
    const AbilityTrigger& t = sk.triggers[size_t(fx.tetherTrigger)];
    fx.tetherTime -= dt;
    if (!by) {
        fx.tetherTime = 0;
        return;
    }
    const Vec2 way = unitOr(flat(victim.anim.pos) - flat(by->anim.pos), headingOf(by->anim.yaw));
    const EvolvedMoment moment{sk, fx.tetherSlot, victim.anim.pos, way, victim.id, 1, 1};
    if (fx.tetherTime <= 0 || !victim.alive() || !by->alive() || by->instance != victim.instance || length(flat(victim.anim.pos) - flat(by->anim.pos)) > LONGEST) {
        fx.tetherTime = 0;
        return raise(*by, TriggerEvent::TetherEnd, moment);
    }
    if ((fx.tetherBeat -= dt) > 0) return;
    fx.tetherBeat += BEAT;
    applyControl(by->id, victim, HOLDS, 0, 0, 0, way);
    damageFrom(by->id, by->anim.pos, victim, t.damage * outgoing(*by), sk.threat, false);
    raise(*by, TriggerEvent::TetherBeat, moment);
}

// ---------------------------------------------------------------------------------------------- thrown bodies

/** Who stands too firmly to be thrown takes the force at once. */
void WorldSim::hurl(const Actor& by, Actor& o, float damage, int generation, const SkillDef* from, int slot) {
    constexpr float FLIES = 0.35f;
    if (damage <= 0 || !o.alive()) return;
    if (o.dashTime <= 0) {
        if (!light(o)) damageFrom(by.id, by.anim.pos, o, damage, 1.0f, false);
        return;
    }
    SkillEffects& fx = o.fx;
    fx.hurlTime = FLIES, fx.hurlDamage = damage, fx.hurlBy = by.id, fx.hurlGeneration = generation, fx.hurlSlot = slot;
    fx.hurlFrom = from ? from->id : AbilityId::None;
    fx.hurlBuild = from ? from->build : AbilityBuild{};
}

void WorldSim::settleHurled(Actor& a, float dt) {
    constexpr float TOUCH = 0.35f, DAZED = 0.5f, BOWLED = 1.6f, PASSED_ON = 0.6f, WALL_AHEAD = 0.45f;
    SkillEffects& fx = a.fx;
    fx.hurlTime -= dt;
    Actor* by = find(fx.hurlBy);
    if (!by || !a.alive() || a.dashTime <= 0) fx.hurlTime = 0;
    if (fx.hurlTime <= 0) return;
    const SkillDef* from = fx.hurlFrom != AbilityId::None ? &abilityDef(fx.hurlFrom, fx.hurlBuild) : nullptr;
    const float damage = fx.hurlDamage;
    const int generation = fx.hurlGeneration, slot = fx.hurlSlot, thrown = a.id;
    const Vec2 flight = a.dashDir;
    const auto collide = [&](Vec3 at) {
        if (from) raise(*by, TriggerEvent::Crashed, {*from, slot, at, flight, thrown, generation, 1});
    };
    for (Actor& o : actors_) {
        const Vec2 way = flat(o.anim.pos) - flat(a.anim.pos);
        if (o.id == a.id || (o.fx.hurlTime > 0 && o.dashSpeed >= a.dashSpeed) || !hostileTo(*by, o) || length(way) > girthOf(a) + girthOf(o) + TOUCH || dot(way, a.dashDir) <= 0) continue;
        const Vec3 between = (a.anim.pos + o.anim.pos) * 0.5f + Vec3{0, 1.0f, 0};
        fx.hurlTime = 0, a.dashTime = 0;
        events_.push_back({CombatEvent::Crash, by->id, o.id, damage, between});
        applyControl(by->id, o, DAZED, 0, 0, BOWLED, unitOr(way + flight, flight));
        if (generation < DEEPEST_GENERATION) hurl(*by, o, damage * PASSED_ON, generation + 1, from, slot);
        damageFrom(by->id, between, o, damage, 1.0f, false);
        applyControl(by->id, a, DAZED, 0, 0, 0, flight);
        damageFrom(by->id, between, a, damage, 1.0f, false);
        return collide(between - Vec3{0, 1.0f, 0});
    }
    const bool answered = from && std::any_of(from->triggers.begin(), from->triggers.begin() + from->triggerCount, [](const AbilityTrigger& t) { return t.on == TriggerEvent::Crashed; });
    if (const Vec2 ahead = flat(a.anim.pos) + flight * (girthOf(a) + WALL_AHEAD); !answered || walkable(a, ahead.x, ahead.y)) return;
    const Vec3 at = a.anim.pos;
    fx.hurlTime = 0, a.dashTime = 0;
    events_.push_back({CombatEvent::Crash, by->id, a.id, damage, at + Vec3{0, 1.0f, 0}});
    applyControl(by->id, a, DAZED, 0, 0, 0, flight);
    damageFrom(by->id, at, a, damage, 1.0f, false);
    collide(at);
}

// ---------------------------------------------------------------------------------------------- unexploded bombs

void WorldSim::igniteDuds(int instance, Vec3 at, float reach, float yaw, float halfAngle) {
    constexpr float BODY = 0.6f, OTHER_LEVEL = 4.0f, CATCHES = 0.14f, POINT_BLANK_METRES = 1.0f;
    for (AbilityZone& z : zones_) {
        if (z.kind != ZoneKind::Dud || z.instance != instance || z.primed > 0) continue;
        const Vec2 way = flat(z.pos) - flat(at);
        const float metres = length(way);
        if (metres > reach + BODY || std::abs(z.pos.y - at.y) > OTHER_LEVEL) continue;
        if (metres > POINT_BLANK_METRES && std::abs(std::remainder(yawOf(way) - yaw, 2 * PI)) > halfAngle) continue;
        const ZoneDef& def = zoneDef(abilityDef(z.ability, z.build), z.part);
        if (z.time >= def.fuse && z.time < def.life) z.primed = CATCHES;
    }
}

bool WorldSim::strikesDud(const Projectile& pr, Vec2 before) {
    constexpr float WIDE = 0.75f, HIGH = 2.4f, AT_ONCE = 0.02f;
    const Actor* by = find(pr.owner);
    if (!by || by->faction != Faction::Player) return false;
    for (AbilityZone& z : zones_) {
        const ZoneDef& def = zoneDef(abilityDef(z.ability, z.build), z.part);
        if (z.kind != ZoneKind::Dud || z.instance != by->instance || z.time < def.fuse || z.time >= def.life || std::abs(pr.pos.y - z.pos.y) > HIGH) continue;
        if (distanceToSegment(flat(z.pos), before, flat(pr.pos)) > WIDE) continue;
        z.primed = AT_ONCE;
        return true;
    }
    return false;
}

void WorldSim::tendDud(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def, float dt) {
    z.sinceTick = 0;
    if (z.primed <= 0 || (z.primed -= dt) > 0) return;
    z.time = def.life;
    zoneBlast(owner, sk, z, z.pos);
}

void WorldSim::updateEntanglements(float dt) {
    if (predicting_) return;
    for (size_t k = 0; k < actors_.size(); ++k) {
        SkillEffects& fx = actors_[k].fx;
        for (float* left : {&fx.chainTime, &fx.tossTime, &fx.ropeTime, &fx.exposeTime, &fx.dominoTime, &fx.sparkTime, &fx.sparkPause, &fx.fencePause}) *left = std::max(0.0f, *left - dt);
        if (fx.tetherTime > 0) tickTether(actors_[k], dt);
        if (actors_[k].fx.hurlTime > 0) settleHurled(actors_[k], dt);
    }
}

// ---------------------------------------------------------------------------------------------- shots

/** A bouncing shot turns to the next enemy it has not hit yet; with nobody new around it goes back to one it knows. */
bool WorldSim::flyOn(Projectile& pr, const Actor& owner, int hit) {
    constexpr float REACH = 15.0f, KEEPS = 0.8f;
    const Actor* next = nullptr;
    for (const bool fresh : {true, false}) {
        float nearest = REACH;
        for (const Actor& o : actors_) {
            const float way = length(flat(o.anim.pos) - flat(pr.pos));
            if (o.id == hit || !hostileTo(owner, o) || way >= nearest || (fresh && std::find(pr.hits.begin(), pr.hits.end(), o.id) != pr.hits.end())) continue;
            next = &o, nearest = way;
        }
        if (next) break;
    }
    if (!next) return false;
    --pr.bounces;
    pr.dir = unitOr(flat(next->anim.pos) - flat(pr.pos), pr.dir);
    pr.left = REACH;
    pr.damage *= KEEPS;
    std::erase(pr.hits, next->id);
    aimFromAbove(pr, *next);
    events_.push_back({CombatEvent::Impact, pr.owner, 0, 0, pr.pos, pr.skill});
    return true;
}

void WorldSim::passLens(Projectile& pr, Vec2 before) {
    constexpr float WIDTH = 0.95f, HEIGHT = 2.6f, OWN_MUZZLE = 1.0f, FAN = 0.17f;
    const SkillDef& sk = abilityDef(pr.ability, pr.build);
    if (sk.prism <= 0 || pr.flown < OWN_MUZZLE) return;
    const bool passes = std::any_of(zones_.begin(), zones_.end(), [&](const AbilityZone& z) {
        return z.owner == pr.owner && isNode(z.kind) && std::abs(z.pos.y + 1.4f - pr.pos.y) < HEIGHT && distanceToSegment(flat(z.pos), before, flat(pr.pos)) <= WIDTH;
    });
    if (!passes) return;
    pr.split = true;
    for (const float side : {-1.0f, 1.0f}) {
        Projectile ray = pr;
        ray.dir = rotateOnGround(pr.dir, side * FAN);
        ray.damage *= sk.prism, ray.share *= sk.prism;
        bornProjectiles_.push_back(std::move(ray));
    }
    events_.push_back({CombatEvent::ZoneTick, pr.owner, 0, 0, pr.pos, pr.skill});
}

/** The pellets of a shot do not drop: they unfold rotors and hunt on, spread over the cone they were fired in. */
void WorldSim::releaseSwarm(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    if (predicting_) return;
    constexpr float SPEED = 17.0f, WIDEST = 1.4f, ENDLESS = 1000.0f;
    const SkillDef& plain = abilityDef(m.def.id, m.def.build);
    const float stronger = plain.damage > 0 ? m.def.damage / plain.damage : 1.0f;
    for (int k = 0; k < t.count; ++k) {
        const float side = t.count > 1 ? 2.0f * float(k) / float(t.count - 1) - 1.0f : 0.0f;
        Projectile drone = abilityShot(owner, m.def, m.slot, rotateOnGround(m.direction, side * std::min(WIDEST * m.def.halfAngle, PI)), t.damage * stronger * m.share * outgoing(owner));
        drone.generation = m.generation + 1, drone.share = m.share;
        drone.speed = SPEED, drone.left = ENDLESS, drone.hunts = t.seconds, drone.drone = true;
        drone.climb = 0.05f * float(k % 3);
        bornProjectiles_.push_back(std::move(drone));
    }
}

/** Turns towards the nearest enemy it has not passed through yet, sharper the closer it is, and circles while nobody is left. */
void WorldSim::huntOn(Projectile& drone, float dt) const {
    constexpr float UNFOLDS = 1.6f, REACH = 16.0f, TURN_COST = 2.0f, TURNS = 7.0f, BENDS = 2.4f, IDLE_TURN = 2.6f, CHEST = 1.1f, STEEPEST = 1.2f, LEVELS = 9.0f;
    const Actor* owner = find(drone.owner);
    if (!owner || drone.flown < UNFOLDS) return;
    const float heading = std::atan2(drone.dir.x, drone.dir.y);
    const Actor* mark = nullptr;
    float best = REACH, turn = drone.drone ? IDLE_TURN * dt : 0.0f, way = 1;
    for (const Actor& o : actors_) {
        const Vec2 to = flat(o.anim.pos) - flat(drone.pos);
        const float distance = length(to);
        if (!hostileTo(*owner, o) || distance >= REACH || std::find(drone.hits.begin(), drone.hits.end(), o.id) != drone.hits.end()) continue;
        const float off = std::remainder(std::atan2(to.x, to.y) - heading, 2 * PI), cost = distance + TURN_COST * std::abs(off);
        if (cost >= best) continue;
        const float most = std::max(TURNS, BENDS * drone.speed / std::max(distance, 0.3f)) * dt;
        mark = &o, best = cost, way = std::max(distance, 0.5f), turn = std::clamp(off, -most, most);
    }
    drone.dir = rotateOnGround(drone.dir, turn);
    const float climb = mark ? std::clamp((mark->anim.pos.y + CHEST * mark->anim.scale - drone.pos.y) / way, -STEEPEST, STEEPEST) : 0.0f;
    drone.climb += (climb - drone.climb) * (1.0f - std::exp(-LEVELS * dt));
}

// ---------------------------------------------------------------------------------------------- machines

/** Drones line up beside the hero: right, left, further right, further left. */
void WorldSim::flyBeside(AbilityZone& z, const Actor& owner, const ZoneDef& def, float dt) const {
    constexpr float FOLLOWS = 9.0f, BEHIND = 0.35f, NEXT_PAIR = 1.1f;
    int place = 0;
    for (const AbilityZone& o : zones_) {
        if (&o == &z) break;
        place += o.kind == ZoneKind::Wingman && o.owner == z.owner;
    }
    const Vec2 ahead = headingOf(owner.anim.yaw), side = rightOf(ahead) * ((place % 2 ? -1.0f : 1.0f) * (def.radius + NEXT_PAIR * float(place / 2)));
    Vec3 goal = owner.anim.pos + Vec3{side.x - ahead.x * BEHIND, 0, side.y - ahead.y * BEHIND};
    if (owner.ability.beaming > 0) {
        constexpr float BEFORE = 1.3f, APART = 1.0f;
        const Vec2 flank = rightOf(owner.ability.aim) * (place % 2 ? -APART : APART);
        goal = owner.anim.pos + Vec3{owner.ability.aim.x * BEFORE + flank.x, 0, owner.ability.aim.y * BEFORE + flank.y};
    }
    z.pos = z.pos + (goal - z.pos) * (1.0f - std::exp(-dt * FOLLOWS));
    z.yaw += std::remainder(owner.anim.yaw - z.yaw, 2 * PI) * (1.0f - std::exp(-dt * FOLLOWS));
}

/** Metres a straight line at this height stays clear of walls and ground. */
float WorldSim::openAhead(Vec3 from, Vec2 direction, float reach) const {
    constexpr float STEP = 0.5f;
    if (authoredCol_ && !authoredCol_->empty() && !run_.active)
        if (float hit = 0; authoredCol_->raycast(from, {direction.x, 0, direction.y}, reach, hit)) reach = std::min(reach, hit);
    for (float way = STEP; way < reach; way += STEP) {
        const Vec3 at = from + Vec3{direction.x, 0, direction.y} * way;
        const bool wall = run_.active && dungeon_ ? !dungeon_->walkable(at.x, at.z, 0.0f) : (city_ && city_->blocked(at.x, at.z, 0.0f)) || at.y < ground_.height(at.x, at.z, at.y);
        if (wall) return way;
    }
    return reach;
}

/** Whoever keeps holding a full charge pours it out: a beam through everyone in line, fed by the companion drones. Letting go still fires the shot. */
void WorldSim::burnBeam(Actor& a, const SkillDef& sk, float dt) {
    constexpr float EVERY = 0.15f, HALF_WIDTH = 0.55f, HEIGHT = 1.35f, LEVEL = 2.2f, FED = 0.35f, SHARE = 0.4f;
    AbilityRun& run = a.ability;
    run.beaming += dt;
    const Vec3 muzzle = a.anim.pos + Vec3{0, HEIGHT * a.anim.scale, 0};
    run.beamReach = openAhead(muzzle, run.aim, sk.range);
    run.beamTick += dt;
    if (predicting_ || run.beamTick < EVERY) return;
    run.beamTick -= EVERY;
    const auto feeds = [&](const AbilityZone& z) { return z.kind == ZoneKind::Wingman && z.owner == a.id && z.instance == a.instance; };
    const float amount = sk.beam * (1.0f + FED * float(std::count_if(zones_.begin(), zones_.end(), feeds))) * outgoing(a);
    const Vec2 from = flat(a.anim.pos), to = from + run.aim * run.beamReach, aim = run.aim;
    const int slot = run.slot;
    const Vec3 end = muzzle + Vec3{aim.x, 0, aim.y} * run.beamReach;
    events_.push_back({CombatEvent::Beam, a.id, 0, 0, end, slot});
    for (Actor& o : actors_)
        if (hostileTo(a, o) && std::abs(o.anim.pos.y - a.anim.pos.y) <= LEVEL * std::max(1.0f, o.anim.scale) && distanceToSegment(flat(o.anim.pos), from, to) <= HALF_WIDTH + girthOf(o))
            skillHit(a, o, sk, amount, aim, {sk, slot, o.anim.pos, aim, o.id, 1, SHARE});
}

void WorldSim::raisePassives(float dt) {
    constexpr float EVERY = 0.5f;
    if (predicting_ || (passivesIn_ -= dt) > 0) return;
    passivesIn_ = EVERY;
    for (Actor& a : actors_) {
        if (a.slot < 0 || a.external || a.faction != Faction::Player || !a.alive() || a.decoy.active()) continue;
        for (int slot = 0; slot < SKILL_SLOTS; ++slot) raise(a, TriggerEvent::Passive, {skillOf(a, slot), slot, a.anim.pos, headingOf(a.anim.yaw), 0, 0, 1});
    }
}

/** An armed companion drone sends the ability's own shot at the nearest enemy, but it never starts a fight. */
void WorldSim::fireAlongside(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def) {
    constexpr float ENGAGES = 16.0f, LOOKS_AGAIN = 0.2f, FIGHTING_SECONDS = 6.0f, HEIGHT = 1.5f, STRENGTH = 0.5f;
    if (owner.ability.beaming > 0) return;
    const Actor* mark = nearestEnemy(owner, z.pos, ENGAGES, 0);
    const bool fights = mark && (owner.combatTime < FIGHTING_SECONDS || mark->target == owner.id || mark->hp < mark->maxHp);
    z.sinceTick = fights ? 0.0f : def.tick - LOOKS_AGAIN;
    if (!fights) return;
    if (!owner.ability.active() || owner.ability.slot != z.slot) owner.triggered[size_t(z.slot)] = {};
    const Vec2 aim = unitOr(flat(mark->anim.pos) - flat(z.pos), headingOf(z.yaw));
    Projectile shot = abilityShot(owner, sk, z.slot, aim, def.damage * outgoing(owner));
    shot.pos = z.pos + Vec3{aim.x * 0.4f, HEIGHT, aim.y * 0.4f};
    shot.generation = 1, shot.share = STRENGTH;
    aimFromAbove(shot, *mark);
    events_.push_back({CombatEvent::ZoneTick, owner.id, mark->id, def.damage, shot.pos, z.slot});
    bornProjectiles_.push_back(std::move(shot));
}

/** Scuttles towards the nearest enemy but never far from its owner; without one it stays at the owner's heels. */
void WorldSim::tendLayer(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def, float dt) {
    constexpr float LEASH = 9.0f, HEELS = 2.0f, SAFE = 4.5f, LOST = 25.0f;
    if (length(flat(z.pos) - flat(owner.anim.pos)) > LOST) z.pos = owner.anim.pos;
    const Actor* mark = nearestEnemy(owner, z.pos, def.radius, 0);
    const Vec2 home = flat(owner.anim.pos), out = mark ? flat(mark->anim.pos) - home : flat(z.pos) - home;
    const float way = mark ? std::clamp(length(out) - SAFE, HEELS, LEASH) : HEELS;
    crawlTowards(z, owner, home + unitOr(out, rightOf(headingOf(owner.anim.yaw))) * way, def.crawl, dt);
    if (z.time < def.fuse || z.sinceTick < def.tick) return;
    z.sinceTick = 0;
    raise(owner, TriggerEvent::Laid, {sk, z.slot, z.pos, headingOf(z.yaw), 0, 0, 1});
}

/** Circles above its owner and points at the thickest crowd in sight; the ability answers `spotted` with whatever it drops there. */
void WorldSim::tendSpotter(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def, float dt) {
    constexpr float CIRCLE = 3.2f, CIRCLES = 1.1f, FOLLOWS = 4.0f, CROWD = 3.5f, LOOKS_AGAIN = 0.3f, WORTH_METRES = 4.0f;
    const Vec2 around = headingOf(z.time * CIRCLES);
    const Vec3 goal = owner.anim.pos + Vec3{around.x * CIRCLE, 0, around.y * CIRCLE};
    z.pos = z.pos + (goal - z.pos) * (1.0f - std::exp(-dt * FOLLOWS));
    z.yaw = yawOf(rightOf(around));
    if (z.time < def.fuse) z.sinceTick = def.tick;
    if (z.time < def.fuse || z.sinceTick < def.tick) return;
    const Actor* mark = nullptr;
    float best = 0;
    for (const Actor& o : actors_) {
        const float way = length(flat(o.anim.pos) - flat(owner.anim.pos));
        if (!hostileTo(owner, o) || way > def.radius) continue;
        float worth = def.radius - way;
        for (const Actor& n : actors_)
            if (n.id != o.id && hostileTo(owner, n) && length(flat(n.anim.pos) - flat(o.anim.pos)) <= CROWD) worth += WORTH_METRES;
        if (!mark || worth > best) mark = &o, best = worth;
    }
    z.sinceTick = mark ? 0.0f : def.tick - LOOKS_AGAIN;
    if (!mark) return;
    const Vec3 at = mark->anim.pos;
    raise(owner, TriggerEvent::Spotted, {sk, z.slot, at, unitOr(flat(at) - flat(owner.anim.pos), headingOf(owner.anim.yaw)), mark->id, 0, 1});
}

void WorldSim::crawlTowards(AbilityZone& z, const Actor& owner, Vec2 goal, float speed, float dt) const {
    constexpr float TURNS = 8.0f;
    const Vec2 way = goal - flat(z.pos);
    z.pace = {};
    if (length(way) < 0.05f) return;
    const Vec2 straight = way * (1.0f / length(way));
    for (const float turn : {0.0f, 0.7f, -0.7f, 1.4f, -1.4f}) {
        const Vec2 heading = rotateOnGround(straight, turn), next = flat(z.pos) + heading * std::min(speed * dt, length(way));
        if (!walkable(owner, next.x, next.y)) continue;
        z.pace = heading * speed;
        z.walked += length(next - flat(z.pos));
        z.pos = {next.x, ground_.height(next.x, next.y, z.pos.y), next.y};
        z.yaw += std::remainder(yawOf(heading) - z.yaw, 2 * PI) * (1.0f - std::exp(-dt * TURNS));
        return;
    }
}

/** True in the moment it goes off. */
bool WorldSim::tendMine(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def, float dt) {
    constexpr float MUZZLE = 0.7f;
    if (z.time >= def.life) return true;
    if (z.time < def.fuse) {
        z.sinceTick = 0;
        return false;
    }
    if (z.primed > 0) {
        z.primed -= dt;
        return z.primed <= 0;
    }
    if (mineTriggered(z, owner, def)) return true;
    const Actor* prey = def.crawl > 0 || def.shots > 0 ? nearestEnemy(owner, z.pos, NOTICED_FROM, 0) : nullptr;
    z.pace = {};
    if (prey && def.crawl > 0) crawlTowards(z, owner, flat(prey->anim.pos), def.crawl, dt);
    if (def.shots <= 0 || z.sinceTick < def.tick) return false;
    z.sinceTick = prey ? 0.0f : def.tick;
    if (!prey) return false;
    const Vec2 aim = unitOr(flat(prey->anim.pos) - flat(z.pos), headingOf(z.yaw));
    Projectile pr = abilityShot(owner, sk, z.slot, aim, def.shots * outgoing(owner));
    pr.pos = z.pos + Vec3{aim.x * 0.3f, MUZZLE, aim.y * 0.3f};
    pr.left = NOTICED_FROM + 2.0f;
    aimFromAbove(pr, *prey);
    projectiles_.push_back(pr);
    events_.push_back({CombatEvent::ZoneTick, owner.id, prey->id, def.shots, pr.pos, z.slot});
    return false;
}

/** One bolt after the other, each on somebody else; an empty field is struck all the same. */
void WorldSim::stormStrike(AbilityZone& z, Actor& owner, const SkillDef& sk) {
    constexpr float SPLASH = 1.6f;
    const ZoneDef& def = zoneDef(sk, z.part);
    const int strike = z.strikes++;
    std::vector<int> below;
    for (const Actor& o : actors_)
        if (hostileTo(owner, o) && length(flat(o.anim.pos) - flat(z.pos)) <= def.radius + girthOf(o)) below.push_back(o.id);
    Vec3 at = z.pos;
    if (!below.empty()) at = find(below[size_t(z.serial * 5 + strike * 7) % below.size()])->anim.pos;
    else if (const Vec2 out = headingOf(2.4f * float(strike + z.serial)) * (def.radius * std::sqrt(std::fmod(0.618f * float(strike), 1.0f))); true)
        at = {z.pos.x + out.x, ground_.height(z.pos.x + out.x, z.pos.z + out.y, z.pos.y), z.pos.z + out.y};
    events_.push_back({CombatEvent::SkyBolt, owner.id, 0, 1.3f, at, z.slot});
    for (Actor& o : actors_) {
        if (!hostileTo(owner, o) || length(flat(o.anim.pos) - flat(at)) > SPLASH + girthOf(o)) continue;
        if (def.stun > 0) applyControl(owner.id, o, def.stun, 0, 0, 0, {});
        setOffShaken(owner.id, o, z.slot);
        damageFrom(owner.id, at + Vec3{0, 6, 0}, o, def.damage * outgoing(owner), 1.0f, false);
    }
}

/** Falls after its fuse, then hunts on its own: it walks up, raises both fists and brings them down in front of it. */
void WorldSim::tendGolem(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def, float dt) {
    constexpr float SEES = 20.0f, LANDING = 1.4f, FISTS_AHEAD = 1.5f, HEELS = 4.0f, LAST_POWER = 2.0f, LAST_WIDTH = 0.8f;
    if (z.time < def.fuse) return;
    if (!std::exchange(z.blasted, true)) {
        z.sinceTick = 0;
        return zoneBlast(owner, sk, z, z.pos, LANDING, LANDING);
    }
    if (z.time >= def.life) {
        if (def.last > 0) zoneBlast(owner, sk, z, z.pos, 1.0f + LAST_POWER * def.last, 1.0f + LAST_WIDTH * def.last);
        return;
    }
    if (z.swing >= 0) {
        const float before = std::exchange(z.swing, z.swing + dt);
        z.pace = {};
        if (before < GOLEM_BLOW && z.swing >= GOLEM_BLOW) {
            const Vec2 ahead = headingOf(z.yaw) * FISTS_AHEAD;
            const Vec3 at = z.pos + Vec3{ahead.x, 0, ahead.y};
            zoneBlast(owner, sk, z, at);
            if (def.heir) raise(owner, TriggerEvent::ZoneTick, {sk, z.slot, at, headingOf(z.yaw), 0, 1, 1});
        }
        if (z.swing >= GOLEM_SWING) z.swing = -1, z.sinceTick = 0;
        return;
    }
    const Actor* prey = nearestEnemy(owner, z.pos, SEES, 0);
    const Vec2 goal = flat(prey ? prey->anim.pos : owner.anim.pos), way = goal - flat(z.pos);
    const float gap = length(way) - (prey ? girthOf(*prey) : 0.0f);
    if (prey && gap <= FISTS_AHEAD + 0.4f * def.radius) {
        z.pace = {};
        z.yaw += std::remainder(yawOf(way) - z.yaw, 2 * PI) * (1.0f - std::exp(-dt * 10.0f));
        if (z.sinceTick >= def.tick) z.swing = 0;
        return;
    }
    z.pace = {};
    if (prey || gap > HEELS) crawlTowards(z, owner, goal, def.crawl, dt);
}

}  // namespace game
