#include <algorithm>
#include <cmath>

#include "game/sim/ability_library.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float CHEST_HEIGHT = 1.0f, BENEATH_FROM = 1.8f, BENEATH_DEEPEST = 32.0f, BENEATH_SPREAD = 1.3f;
constexpr float SWOOP_DEEPEST = 16.0f, SWOOP_SPEED = 38.0f, SWOOP_STOPS_ABOVE = 1.6f, SWOOP_SECONDS = 0.7f, SWOOP_ARRIVES = 1.6f;
constexpr float STEEPEST_LOOK = 1.25f, LOOK_RATE = 18.0f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
bool attacking(const CharacterState& s) { return s.action == Action::Attack1 || s.action == Action::Attack2 || s.action == Action::Attack3; }
bool strikesUpClose(const SkillDef& sk) {
    if (sk.waveRange > 0 || sk.damage <= 0) return false;
    return std::any_of(sk.markers.begin(), sk.markers.begin() + sk.markerCount, [](const AbilityMarker& m) { return m.cue == AbilityCue::Strike || m.cue == AbilityCue::Burst || m.cue == AbilityCue::Reap; });
}
}  // namespace

/** Whoever flies also finds the enemies below: the crosshair counts, but straight down every heading is right. */
const Actor* WorldSim::preyBelow(const Actor& p, Vec2 aim, float range) const {
    constexpr float NOBODY = 1e9f, TURNS_AWAY = 0.6f;
    if (!p.anim.airborne || p.anim.diving) return nullptr;
    const Vec2 ahead = length(aim) > 1e-3f ? aim * (1.0f / length(aim)) : Vec2{std::sin(p.anim.yaw), std::cos(p.anim.yaw)};
    const Actor* best = nullptr;
    float nearest = NOBODY;
    for (const Actor& o : actors_) {
        const float drop = p.anim.pos.y - o.anim.pos.y;
        if (o.id == p.id || o.instance != p.instance || o.faction == p.faction || !o.reachable() || drop < BENEATH_FROM || drop > BENEATH_DEEPEST) continue;
        const Vec2 way = flat(o.anim.pos) - flat(p.anim.pos);
        const float distance = length(way);
        if (distance > std::min(range, BENEATH_SPREAD * drop) + colossalGirth(o)) continue;
        const float away = distance > ACTOR_RADIUS ? 1.0f - dot(way, ahead) / distance : 0.0f;
        const float score = (distance + 0.5f * drop) * (1.0f + TURNS_AWAY * away * std::min(1.0f, distance / drop));
        if (score < nearest && canSee(p, o)) nearest = score, best = &o;
    }
    return best;
}

bool WorldSim::canSee(const Actor& from, const Actor& to) const {
    if (run_.active || !authoredCol_ || authoredCol_->empty()) return true;
    const Vec3 eye = from.anim.pos + Vec3{0, CHEST_HEIGHT, 0}, way = to.anim.pos + Vec3{0, CHEST_HEIGHT * to.anim.scale, 0} - eye;
    const float metres = length(way);
    float hit = metres;
    return metres < ACTOR_RADIUS || !authoredCol_->raycast(eye, way * (1.0f / metres), metres, hit);
}

const Actor* WorldSim::airborneMark(const Actor& a) const {
    if (!a.anim.airborne) return nullptr;
    const int id = a.ability.active() ? a.ability.target : attacking(a.anim) ? a.aimTarget : 0;
    const Actor* mark = id ? find(id) : nullptr;
    return mark && mark->faction != a.faction && mark->reachable() ? mark : nullptr;
}

/** Turns weapon and gaze down to the enemy; a pure picture for the pose, nothing in the fight reads it. */
void WorldSim::lookDown(Actor& a, float dt) {
    const Actor* mark = airborneMark(a);
    float wanted = 0;
    if (mark) wanted = std::clamp(std::atan2(a.anim.pos.y - mark->anim.pos.y, std::max(length(flat(mark->anim.pos) - flat(a.anim.pos)), 0.3f)), 0.0f, STEEPEST_LOOK);
    a.anim.aimDown += (wanted - a.anim.aimDown) * (1.0f - std::exp(-LOOK_RATE * dt));
}

/** A blow in the hand carries the flying body down onto an enemy out of reach; the blow waits until it arrives. */
bool WorldSim::swoop(Actor& a, float reachDown, float dt) {
    const Actor* mark = airborneMark(a);
    const float drop = mark ? a.anim.pos.y - mark->anim.pos.y : 0.0f;
    const bool begins = a.swoopTime <= 0 && drop > reachDown && drop < SWOOP_DEEPEST;
    const bool goesOn = a.swoopTime > 0 && a.swoopTime < SWOOP_SECONDS && drop > SWOOP_STOPS_ABOVE;
    if (!begins && !goesOn) {
        a.swoopTime = 0;
        return false;
    }
    a.swoopTime += dt;
    const Vec2 way = flat(mark->anim.pos) - flat(a.anim.pos);
    const float distance = length(way), seconds = std::max((drop - 0.5f * SWOOP_STOPS_ABOVE) / SWOOP_SPEED, dt);
    a.steamBoosting = false;
    if (distance > SWOOP_ARRIVES) glide(a, way * (std::min((distance - SWOOP_ARRIVES) / seconds, SWOOP_SPEED) * dt / distance), dt, true);
    const float from = a.anim.pos.y;
    a.anim.vertVel = -SWOOP_SPEED;
    settleInAir(a, from, GRAVITY, dt);
    if (a.anim.airborne && a.anim.pos.y - mark->anim.pos.y <= SWOOP_STOPS_ABOVE) a.anim.vertVel = 0;
    return true;
}

bool WorldSim::swoopWithAbility(Actor& a, float dt) {
    const SkillDef* sk = runningAbility(a);
    if (!sk || classDef(a.cls).attackStyle == AttackStyle::Rifle || !strikesUpClose(*sk) || a.ability.time > sk->impact) return a.swoopTime = 0, false;
    return swoop(a, AIR_ABILITY_REACH - 1.0f, dt);
}

}  // namespace game
