#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>
#include <vector>

#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float ECHO_AFTER = 0.4f, SHADE_REACHES_UP = 3.0f;
constexpr float ACROSS_AHEAD = 1.6f, THREADS_JOIN_WITHIN = 14.0f, SAME_ANCHOR = 0.8f, THREAD_BITES_EVERY = 1.0f, THREAD_HEIGHT_REACH = 2.5f, THREAD_TOUCHES = 0.7f;
constexpr float DRAGGED_ABOVE = 7.0f, DRAGGED_HARDER = 2.0f, LEAPT_OVER = 6.0f, TAUT_REACH = 1.5f;
constexpr float RIPE_BELOW = 0.3f, BURNT_OUT_FUSE = 0.1f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 headingOf(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
float bodyRadius(const Actor& o) { return std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o)); }
float turnOf(Vec2 from, Vec2 to, Vec2 point) { return (to.x - from.x) * (point.y - from.y) - (to.y - from.y) * (point.x - from.x); }
bool segmentsCross(Vec2 a, Vec2 b, Vec2 c, Vec2 d) { return turnOf(a, b, c) * turnOf(a, b, d) < 0 && turnOf(c, d, a) * turnOf(c, d, b) < 0; }

float distanceToThread(Vec2 point, Vec2 from, Vec2 to) {
    const Vec2 way = to - from;
    const float along = std::clamp(dot(point - from, way) / std::max(dot(way, way), 1e-6f), 0.0f, 1.0f);
    return length(point - from - way * along);
}

bool deliversByCue(const SkillDef& sk) {
    return std::any_of(sk.markers.begin(), sk.markers.begin() + sk.markerCount, [](const AbilityMarker& m) {
        return m.cue == AbilityCue::Strike || m.cue == AbilityCue::Burst || m.cue == AbilityCue::Hunt || m.cue == AbilityCue::Reap;
    });
}

void forgetAnchors(SkillEffects& fx, int index) {
    if (index + 1 < fx.threadCount) fx.threads[size_t(index) + 1].tied = false;
    for (int k = index; k + 1 < fx.threadCount; ++k) fx.threads[size_t(k)] = fx.threads[size_t(k) + 1];
    --fx.threadCount;
}

bool stillSore(const SkillEffects& fx, int by, int serial) {
    return std::any_of(fx.scars.begin(), fx.scars.end(), [&](const ThreadScar& s) { return s.pause > 0 && s.by == by && s.serial == serial; });
}

void scar(SkillEffects& fx, int by, int serial) {
    ThreadScar& oldest = *std::min_element(fx.scars.begin(), fx.scars.end(), [](const ThreadScar& a, const ThreadScar& b) { return a.pause < b.pause; });
    oldest = {by, serial, THREAD_BITES_EVERY};
}
}  // namespace

void WorldSim::castShade(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    SkillEffects& fx = owner.fx;
    fx.shadeTime = t.seconds;
    fx.shadeShare = t.amount * m.share;
    fx.shadeReach = t.radius;
    fx.shadePos = {m.where.x, ground_.height(m.where.x, m.where.z, m.where.y), m.where.z};
    fx.shadeYaw = std::atan2(m.direction.x, m.direction.y);
    fx.shadeSlot = m.slot, fx.shadeFrom = m.def.id, fx.shadeBuild = m.def.build;
}

void WorldSim::shadeRemembers(Actor& a, float amount) {
    if (a.fx.shadeTime <= 0) return;
    const auto free = std::find_if(a.fx.echoes.begin(), a.fx.echoes.end(), [](const ShadeEcho& e) { return e.left <= 0; });
    if (free != a.fx.echoes.end()) *free = {ECHO_AFTER, amount};
}

void WorldSim::shadeFollows(Actor& a, const SkillDef& sk, const EvolvedMoment& m, float amount) {
    if (predicting_ || a.fx.shadeTime <= 0 || m.generation != 0 || (a.ability.swings == 0 && deliversByCue(sk))) return;
    constexpr int CUES_PER_USE = 64;
    const int blow = a.swingId * CUES_PER_USE + a.ability.swings + 1;
    if (std::exchange(a.fx.shadeBlow, blow) != blow) shadeRemembers(a, amount);
}

void WorldSim::strikeFromShade(Actor& owner, float amount) {
    const SkillEffects& fx = owner.fx;
    const Vec3 from = fx.shadePos;
    const float harm = amount * fx.shadeShare, reach = fx.shadeReach;
    const int slot = fx.shadeSlot;
    const SkillDef& sk = abilityDef(fx.shadeFrom, fx.shadeBuild);
    CombatEvent shown{CombatEvent::Flourish, owner.id, 0, reach, from, -1, AttackStyle::Sword, uint8_t(BodyFlourish::ShadeStrikes)};
    shown.from = from;
    events_.push_back(shown);
    int struck = 0;
    for (Actor& o : actors_) {
        if (!hostileTo(owner, o) || !o.alive() || std::abs(o.anim.pos.y - from.y) > SHADE_REACHES_UP * o.anim.scale) continue;
        if (length(flat(o.anim.pos) - flat(from)) > reach + bodyRadius(o)) continue;
        if (!struck) struck = o.id;
        damageFrom(owner.id, from, o, harm, sk.threat, false);
    }
    if (!struck) return;
    const Actor* first = find(struck);
    const Vec2 towards = unitOr(flat(first->anim.pos) - flat(from), headingOf(owner.fx.shadeYaw));
    raise(owner, TriggerEvent::ShadeStruck, {sk, slot, from, towards, struck, 0, 1});
}

void WorldSim::layThread(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    const ThreadAnchor anchor{m.where, t.seconds, t.damage * outgoing(owner) * m.share, 0, false, m.slot, m.def.id, m.def.build};
    if (t.radius <= 0) return driveAnchor(owner.fx, anchor);
    const Vec2 ahead = flat(m.where) + m.direction * ACROSS_AHEAD, aside = Vec2{-m.direction.y, m.direction.x} * t.radius;
    for (const Vec2 end : {ahead - aside, ahead + aside}) {
        ThreadAnchor post = anchor;
        post.at = {end.x, m.where.y, end.y};
        driveAnchor(owner.fx, post);
    }
}

void WorldSim::driveAnchor(SkillEffects& fx, ThreadAnchor anchor) {
    anchor.at.y = ground_.height(anchor.at.x, anchor.at.z, anchor.at.y);
    const Vec3 at = anchor.at;
    if (fx.threadCount > 0) {
        ThreadAnchor& last = fx.threads[size_t(fx.threadCount) - 1];
        const float gap = length(flat(last.at) - flat(at));
        if (gap < SAME_ANCHOR) {
            last.left = std::max(last.left, anchor.left), last.damage = std::max(last.damage, anchor.damage);
            return;
        }
        anchor.tied = gap <= THREADS_JOIN_WITHIN;
    }
    if (fx.threadCount == MAX_THREAD_ANCHORS) forgetAnchors(fx, 0);
    if (fx.threadCount == 0) anchor.tied = false;
    anchor.serial = ++fx.threadSerial;
    fx.threads[size_t(fx.threadCount++)] = anchor;
}

void WorldSim::cutByThread(Actor& owner, Actor& victim, const ThreadAnchor& thread, float damage) {
    const Vec3 at = victim.anim.pos;
    const int victimId = victim.id;
    flourish(BodyFlourish::ThreadSnaps, owner, victim);
    damageFrom(owner.id, at, victim, damage, 1.0f, false);
    if (Actor* o = find(victimId); o && o->alive()) addFrost(owner, *o, 1);
    const Vec2 towards = unitOr(flat(at) - flat(owner.anim.pos), headingOf(owner.anim.yaw));
    raise(owner, TriggerEvent::ThreadCut, {abilityDef(thread.from, thread.build), thread.slot, at, towards, victimId, 0, 1});
}

void WorldSim::walkIntoThreads(Actor& o, float dt) {
    SkillEffects& fx = o.fx;
    for (ThreadScar& s : fx.scars) s.pause = std::max(0.0f, s.pause - dt);
    const Vec2 now = flat(o.anim.pos);
    Vec2 before = std::exchange(fx.threadSeenValid, true) ? fx.threadSeen : now;
    fx.threadSeen = now;
    if (predicting_ || !o.alive()) return;
    if (length(now - before) > LEAPT_OVER) before = now;
    const bool dragged = o.dashTime > 0 || o.fx.hurlTime > 0 || length(now - before) > DRAGGED_ABOVE * dt;
    const float touch = THREAD_TOUCHES * bodyRadius(o);
    for (size_t h = 0; h < actors_.size(); ++h) {
        for (int k = 1; o.alive() && k < actors_[h].fx.threadCount; ++k) {
            Actor& owner = actors_[h];
            const ThreadAnchor thread = owner.fx.threads[size_t(k)];
            if (!thread.tied || !hostileTo(owner, o) || std::abs(o.anim.pos.y - thread.at.y) > THREAD_HEIGHT_REACH * o.anim.scale) continue;
            const Vec2 from = flat(owner.fx.threads[size_t(k) - 1].at), to = flat(thread.at);
            const bool touches = distanceToThread(now, from, to) <= touch && (steadfast(o) || distanceToThread(before, from, to) > touch);
            if (!touches && !segmentsCross(before, now, from, to)) continue;
            if (stillSore(o.fx, owner.id, thread.serial)) continue;
            scar(o.fx, owner.id, thread.serial);
            cutByThread(owner, o, thread, thread.damage * (dragged ? DRAGGED_HARDER : 1.0f));
        }
    }
}

void WorldSim::tightenThreads(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    const float damage = t.damage * outgoing(owner) * m.share;
    const std::array<ThreadAnchor, MAX_THREAD_ANCHORS> threads = owner.fx.threads;
    const int count = std::exchange(owner.fx.threadCount, 0);
    std::vector<std::pair<int, int>> caught;
    for (const Actor& o : actors_) {
        if (!hostileTo(owner, o) || !o.alive()) continue;
        for (int k = 1; k < count; ++k) {
            const ThreadAnchor& thread = threads[size_t(k)];
            if (!thread.tied || std::abs(o.anim.pos.y - thread.at.y) > THREAD_HEIGHT_REACH * o.anim.scale) continue;
            if (distanceToThread(flat(o.anim.pos), flat(threads[size_t(k) - 1].at), flat(thread.at)) > TAUT_REACH + bodyRadius(o)) continue;
            caught.push_back({o.id, k});
            break;
        }
    }
    for (int k = 0; k < count; ++k) {
        CombatEvent broken{CombatEvent::Flourish, owner.id, 0, 0, threads[size_t(k)].at, -1, AttackStyle::Sword, uint8_t(BodyFlourish::ThreadSnaps)};
        broken.from = threads[size_t(k)].at;
        events_.push_back(broken);
    }
    for (const auto& [victim, thread] : caught)
        if (Actor* o = find(victim); o && o->alive()) cutByThread(owner, *o, threads[size_t(thread)], damage);
}

void WorldSim::kindle(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    const auto light = [&](Actor& o) {
        if (!hostileTo(owner, o) || !o.alive()) return;
        setAlight(owner, o, m.def, t.damage * m.share, t.seconds, false);
        SkillEffects& fx = o.fx;
        fx.bleedTime = std::max(fx.bleedTime, t.seconds);
        fx.kindle = std::max(fx.kindle, t.amount);
        fx.kindleBy = owner.id, fx.kindleSlot = m.slot, fx.kindleFrom = m.def.id, fx.kindleBuild = m.def.build;
    };
    if (t.radius <= 0) {
        if (Actor* o = find(m.subject)) light(*o);
        return;
    }
    for (Actor& o : actors_)
        if (length(flat(o.anim.pos) - flat(m.where)) <= t.radius + bodyRadius(o)) light(o);
}

float WorldSim::fireStoked(const Actor& a) {
    const float missing = std::clamp(1.0f - a.hp / std::max(a.maxHp, 1.0f), 0.0f, 1.0f);
    return 1.0f + a.fx.kindle * missing;
}

void WorldSim::loseBladeElements(Actor& o) {
    SkillEffects& fx = o.fx;
    if (!predicting_ && fx.ripe && !fx.smouldering) burntBodies_.push_back({o.id, fx.kindleBy, fx.kindleSlot, fx.kindleFrom, fx.kindleBuild, o.anim.pos, BURNT_OUT_FUSE});
    fx.kindle = 0, fx.ripe = false;
    fx.shadeTime = 0, fx.echoes = {};
    fx.threadCount = 0;
}

void WorldSim::updateBurntOut(float dt) {
    for (BurntBody& b : burntBodies_) b.fuse -= dt;
    dueBurntBodies_.clear();
    std::copy_if(burntBodies_.begin(), burntBodies_.end(), std::back_inserter(dueBurntBodies_), [](const BurntBody& b) { return b.fuse <= 0; });
    std::erase_if(burntBodies_, [](const BurntBody& b) { return b.fuse <= 0; });
    for (const BurntBody& b : dueBurntBodies_) {
        Actor* by = find(b.by);
        if (!by) continue;
        CombatEvent burst{CombatEvent::Flourish, by->id, 0, 0, b.at, -1, AttackStyle::Sword, uint8_t(BodyFlourish::BurntOut)};
        burst.from = b.at;
        events_.push_back(burst);
        raise(*by, TriggerEvent::BurntOut, {abilityDef(b.from, b.build), b.slot, b.at, headingOf(by->anim.yaw), b.victim, 0, 1});
    }
}

void WorldSim::tickBladeElements(Actor& a, float dt) {
    SkillEffects& fx = a.fx;
    fx.shadeTime = std::max(0.0f, fx.shadeTime - dt);
    for (int k = fx.threadCount - 1; k >= 0; --k)
        if ((fx.threads[size_t(k)].left -= dt) <= 0) forgetAnchors(fx, k);
    if (fx.kindle > 0 && fx.bleedTime <= 0) fx.kindle = 0;
    fx.ripe = fx.kindle > 0 && a.alive() && a.hp < RIPE_BELOW * a.maxHp;
    if (heroic(a) && a.alive()) guardThreads(a);
    walkIntoThreads(a, dt);
    for (size_t k = 0; k < a.fx.echoes.size(); ++k) {
        ShadeEcho& echo = a.fx.echoes[k];
        if (echo.left <= 0 || (echo.left -= dt) > 0) continue;
        echo.left = 0;
        if (a.fx.shadeTime > 0 && a.alive() && !predicting_) strikeFromShade(a, echo.damage);
    }
}

}  // namespace game
