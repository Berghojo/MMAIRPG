// Bot brains: a bot looks at the fight and produces the same Intent a player's input would. It never
// fight on its own - WorldSim::applyIntent executes the intent like a player's (see world_sim.hpp). The only
// direct act is the catch-up teleport when a bot is hopelessly stuck far behind the leader.
#include <algorithm>
#include <cmath>
#include <iterator>

#include "game/sim/ability_movement.hpp"
#include "game/sim/formation.hpp"
#include "game/sim/open_way.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
constexpr float LOST_DISTANCE = 45.0f, CATCH_UP_BEHIND = 2.0f;
constexpr float COURSE_PROGRESS = 1.0f, COURSE_CLOSE = 4.0f, COURSE_STALL = 2.5f, COURSE_REPLAN = 6.0f, WAY_POINT_REACH = 0.7f;
constexpr float LEVEL_LOOK = 26.0f, LEVEL_STEP = 1.4f;
constexpr float LEDGE_NEAR = 0.9f, LEDGE_FAR = 1.7f, LEDGE_LOWEST = 0.6f, LEDGE_HIGHEST = 4.6f;
constexpr float LEAP_PATIENCE = 1.2f, LEAP_STEAM = 30.0f, LEAP_CLEARANCE = 0.6f;
constexpr float TRAPPED_AFTER = 5.0f, TRAPPED_WITHIN = 2.5f, ESCAPE_ATTEMPT = 1.2f;
constexpr float ESCAPE_TURNS[] = {0.0f, 0.785f, -0.785f, 1.571f, -1.571f, 2.356f, -2.356f, 3.142f};
constexpr float EDGE_LOOK = 1.6f, EDGE_DROP = 4.0f;
constexpr int COMPANION_WAY_CELLS = 9000, WAY_CELLS_PER_TICK = 300, LEAP_CELLS_PER_TICK = 100;
constexpr float LEAP_WAY_MARGIN = 90.0f, LEAP_WAY_DROP = 30.0f, LANDED_WITHIN = 0.35f, LEAP_SECONDS = 4.0f, LEAP_REACH = 9.0f, STRIDE_PATIENCE = 1.0f, REPLAN_SOON = 0.5f, LEAP_WORTH = 4.0f;
constexpr float LEDGE_SECONDS = 3.0f;
constexpr float COLOSSAL_FIGHT_RANGE = 60.0f, COLOSSAL_SELF_DEFENCE = 5.0f;
float dist2d(const Actor& a, const Actor& b) { return length(flat(a.anim.pos) - flat(b.anim.pos)); }
Vec2 norm(Vec2 v) {
    const float l = length(v);
    return l > 1e-4f ? v * (1.0f / l) : Vec2{0, 0};
}

Vec2 turned(Vec2 v, float angle) {
    const float c = std::cos(angle), s = std::sin(angle);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}
}  // namespace

bool WorldSim::stalled(Actor& a, Vec2 goal) const {
    BotCourse& c = a.course;
    const float distance = length(goal - flat(a.anim.pos));
    c.nearest += length(goal - c.goal);
    c.goal = goal;
    if (distance < c.nearest - COURSE_PROGRESS || distance < COURSE_CLOSE || a.anim.time < c.since) {
        c.nearest = distance;
        c.since = a.anim.time;
    }
    return a.anim.time - c.since > COURSE_STALL && a.anim.time >= c.replan;
}

void WorldSim::planWay(Actor& a, Vec2 goal) const {
    if (!authoredCol_ || authoredCol_->empty() || a.anim.airborne) return;
    OpenWayLimits limits;
    if (a.id != actors_[0].id) limits.mostCells = COMPANION_WAY_CELLS;
    a.course.search = std::make_shared<OpenWaySearch>(a.anim.pos, goal, limits);
    a.course.replan = a.anim.time + COURSE_REPLAN;
    a.course.since = a.anim.time;
}

void WorldSim::lookForWay(Actor& a) const {
    BotCourse& c = a.course;
    if (!c.search || !c.search->advance(*authoredCol_, c.search->leaps() ? LEAP_CELLS_PER_TICK : WAY_CELLS_PER_TICK)) return;
    const bool onFoot = !c.search->leaps();
    const bool deadEnd = !c.search->arrived();
    c.way = c.search->way();
    c.next = 0;
    c.strode = a.anim.time;
    c.search.reset();
    if (!onFoot || !deadEnd || a.anim.airborne || a.maxSteam < LEAP_STEAM) return;
    if (length(c.goal - flat(a.anim.pos)) < LEAP_WORTH) return;
    OpenWayLimits limits;
    limits.highestLeap = LEDGE_HIGHEST;
    limits.margin = LEAP_WAY_MARGIN;
    limits.deepestDrop = LEAP_WAY_DROP;
    if (a.id != actors_[0].id) limits.mostCells = COMPANION_WAY_CELLS;
    c.way.clear();
    c.search = std::make_shared<OpenWaySearch>(a.anim.pos, c.goal, limits);
}

bool WorldSim::targetOnOtherLevel(const Actor& a) const {
    if (a.anim.time < a.course.replan) return false;
    const auto target = std::find_if(actors_.begin(), actors_.end(), [&](const Actor& o) { return o.id == a.target; });
    if (target == actors_.end() || target->anim.airborne || dist2d(a, *target) > LEVEL_LOOK) return false;
    return std::abs(target->anim.pos.y - a.anim.pos.y) > LEVEL_STEP;
}

bool WorldSim::edgeAhead(const Actor& a, Vec2 course) const {
    if (!authoredCol_ || authoredCol_->empty() || a.anim.airborne) return false;
    const Vec2 ahead = flat(a.anim.pos) + course * EDGE_LOOK;
    return ground_.height(ahead.x, ahead.y, a.anim.pos.y) < a.anim.pos.y - EDGE_DROP;
}

Vec2 WorldSim::botCourse(Actor& a, Vec2 goal) {
    BotCourse& c = a.course;
    if (stalled(a, goal) || (c.way.empty() && targetOnOtherLevel(a))) planWay(a, goal);
    lookForWay(a);
    const Vec2 me = flat(a.anim.pos);
    if (c.crossing) return norm(flat(c.landing) - me);
    if (c.search && c.search->leaps()) return {0, 0};
    while (c.next < c.way.size() && length(c.way[c.next].at - me) < WAY_POINT_REACH) {
        ++c.next;
        c.strode = a.anim.time;
    }
    if (c.next < c.way.size()) return norm(c.way[c.next].at - me);
    c.way.clear();
    c.next = 0;
    const Vec2 course = steer(a, goal);
    if (!edgeAhead(a, course)) return course;
    if (a.anim.time < c.replan) return {0, 0};
    planWay(a, goal);
    lookForWay(a);
    return c.way.empty() ? Vec2{0, 0} : norm(c.way.front().at - me);
}

bool WorldSim::catchUp(Actor& a) {
    const Actor& leader = actors_[0];
    if (a.rival || a.id == leader.id || !leader.alive() || leader.anim.diving || a.instance != leader.instance || dist2d(a, leader) < LOST_DISTANCE) return false;
    const Vec2 behind = flat(leader.anim.pos) - Vec2{std::sin(leader.anim.yaw), std::cos(leader.anim.yaw)} * CATCH_UP_BEHIND;
    const Vec2 spot = walkable(leader, behind.x, behind.y) ? behind : flat(leader.anim.pos);
    a.anim.pos = {spot.x, leader.anim.pos.y, spot.y};
    a.anim.velocity = {0, 0};
    a.course = {};
    return true;
}

bool WorldSim::ledgeTowards(const Actor& a, Vec2 course, float& top) const {
    for (const float reach : {LEDGE_NEAR, LEDGE_FAR}) {
        const Vec2 at = flat(a.anim.pos) + course * reach;
        if (!authoredCol_->groundHeight(at.x, at.y, a.anim.pos.y, LEDGE_HIGHEST, top)) continue;
        if (top - a.anim.pos.y > LEDGE_LOWEST) return true;
    }
    return false;
}

bool WorldSim::trapped(Actor& a, const Intent& in) const {
    BotCourse& c = a.course;
    const bool resting = length(in.move) < 0.1f || in.attack || a.anim.time < c.anchored;
    if (resting || length(flat(a.anim.pos) - c.anchor) > TRAPPED_WITHIN) {
        c.anchor = flat(a.anim.pos);
        c.anchored = a.anim.time;
    }
    return a.anim.time - c.anchored > TRAPPED_AFTER;
}

Vec2 WorldSim::escapeCourse(const Actor& a, Vec2 course) const {
    const float trying = a.anim.time - a.course.anchored - TRAPPED_AFTER;
    const size_t attempt = size_t(std::max(0.0f, trying) / ESCAPE_ATTEMPT);
    return turned(course, ESCAPE_TURNS[attempt % std::size(ESCAPE_TURNS)]);
}

bool WorldSim::crossGap(Actor& a, Intent& in) const {
    BotCourse& c = a.course;
    if (c.crossing) {
        const bool landed = !a.anim.airborne && a.anim.time > c.leapt;
        const bool missed = a.anim.time - c.leapt > LEAP_SECONDS || length(flat(c.landing) - flat(a.anim.pos)) > LEAP_REACH;
        c.crossing = !landed && !missed;
        if (missed) {
            c.way.clear();
            c.next = 0;
        }
        if (!c.crossing) {
            c.strode = a.anim.time;
            return false;
        }
    }
    if (!c.crossing) {
        if (c.next >= c.way.size() || length(in.move) < 0.01f || a.anim.airborne || in.attack || a.anim.action != Action::None) {
            c.strode = a.anim.time;
            return false;
        }
        const bool balks = a.anim.time - c.strode > STRIDE_PATIENCE;
        if (!c.way[c.next].leap && !balks) return false;
        in.attack = false;
        in.skill = -1;
        if (a.steam < LEAP_STEAM) {
            in.move = {0, 0};
            return true;
        }
        c.landing = {c.way[c.next].at.x, c.way[c.next].height, c.way[c.next].at.y};
        c.crossing = in.jump = true;
        c.leapt = c.since = a.anim.time;
    }
    const Vec2 left = flat(c.landing) - flat(a.anim.pos);
    const float distance = length(left);
    in.move = distance < LANDED_WITHIN ? Vec2{0, 0} : norm(left) * std::min(1.0f, distance);
    in.jumpHeld = a.anim.pos.y < c.landing.y + LEAP_CLEARANCE;
    in.gentleThrust = true;
    in.attack = in.dodge = false;
    in.skill = -1;
    return true;
}

void WorldSim::leapLedge(Actor& a, Intent& in) const {
    BotCourse& c = a.course;
    if (!authoredCol_ || authoredCol_->empty() || a.instance || crossGap(a, in)) return;
    const auto target = std::find_if(actors_.begin(), actors_.end(), [&](const Actor& o) { return o.id == a.target; });
    const bool targetAbove = target != actors_.end() && target->anim.pos.y > a.anim.pos.y + LEVEL_STEP && dist2d(a, *target) < LEVEL_LOOK;
    const Vec2 course = norm((targetAbove ? flat(target->anim.pos) : c.goal) - flat(a.anim.pos));
    const bool stuck = trapped(a, in);
    if (!a.anim.airborne) {
        float top = 0;
        const bool waiting = a.anim.time - c.since > LEAP_PATIENCE && length(in.move) > 0;
        c.leap = stuck ? escapeCourse(a, course) : course;
        c.ledge = (targetAbove || waiting || stuck) && a.steam > LEAP_STEAM && ledgeTowards(a, c.leap, top) ? top : NO_LEDGE;
        in.jump = c.ledge > NO_LEDGE;
        c.leapt = a.anim.time;
    } else if (a.anim.time - c.leapt > LEDGE_SECONDS) {
        c.ledge = NO_LEDGE;
    }
    if (c.ledge <= NO_LEDGE && !stuck) return;
    in.move = c.leap;
    in.jumpHeld = a.anim.pos.y < c.ledge + LEAP_CLEARANCE;
    in.gentleThrust = true;
    in.attack = false;
    in.skill = -1;
    c.replan = std::min(c.replan, a.anim.time + REPLAN_SOON);
    c.way.clear();
    c.next = 0;
}

Intent WorldSim::botIntent(Actor& a, float dt) {
    if (catchUp(a)) return {};
    Intent in = decide(a, dt);
    leapLedge(a, in);
    considerRope(a, in);
    return in;
}

Intent WorldSim::decide(Actor& a, float /*dt*/) {
    Intent in;
    const ClassDef& cd = classDef(a.cls);
    const Actor& leader = a.rival ? a : actors_[0];
    const Vec2 me = flat(a.anim.pos);
    auto ready = [&](int slot) { return skillReady(a, slot); };

    // ---- the fight around the leader
    Actor* nearest = nullptr;  // nearest enemy in the fight
    Actor* loose = nullptr;    // tank: an enemy hitting someone else (big ones first)
    Actor* tank = nullptr;
    float dn = 1e9f, looseScore = 1e9f;
    Vec2 enemyCentre{0, 0}, partyCentre{0, 0};
    int enemies = 0, near = 0, members = 0;
    for (Actor& o : actors_) {
        if (!o.reachable() || o.instance != a.instance) continue;
        if (o.faction == a.faction) {
            if (o.slot < 0) continue;
            if (o.id != a.id && classDef(o.cls).role == PartyRole::Tank && !tank) tank = &o;
            if (o.id != a.id) partyCentre = partyCentre + flat(o.anim.pos), ++members;
            continue;
        }
        if (o.colossal == COLOSSAL_FOOT && !colossusOpen()) continue;
        const bool fighting = a.rival || o.engaged || o.target != 0 || !o.threat.empty();
        if (!fighting || dist2d(o, leader) > (o.colossal == NOT_COLOSSAL ? 24.0f : COLOSSAL_FIGHT_RANGE)) continue;
        ++enemies;
        enemyCentre = enemyCentre + flat(o.anim.pos);
        const float d = dist2d(a, o) - colossalGirth(o);
        if (d < 4.5f) ++near;
        if (d < dn) dn = d, nearest = &o;
        if (o.target != a.id) {
            const float s = d - (o.kind == EnemyKind::Boss ? 12.0f : o.kind == EnemyKind::Brute ? 6.0f : 0.0f);
            if (s < looseScore) looseScore = s, loose = &o;
        }
    }
    if (enemies) enemyCentre = enemyCentre * (1.0f / float(enemies));
    partyCentre = members ? partyCentre * (1.0f / float(members)) : flat(leader.anim.pos);

    // ---- danger first: walk (or dash) out of hostile telegraphs; skills below may still fire on the move. The dash
    // keeps the facing (towards the fight), so escaping a cone or a circle on top of the bot is a side dash
    bool fleeing = escapeSegment(a, in.move);
    for (const Telegraph& t : telegraphs_) {
        if (fleeing) break;
        if (t.heal || t.soak || t.segment >= 0 || t.from == a.faction || !t.contains(me)) continue;
        Vec2 dir;
        if (t.shape == Telegraph::Ring) dir = t.center - me;  // the safe spot is inside the ring
        else if (t.shape == Telegraph::Cone || t.shape == Telegraph::Lane) {
            const Vec2 axis{std::sin(t.yaw), std::cos(t.yaw)}, side{-axis.y, axis.x};
            dir = dot(me - t.center, side) >= 0 ? side : side * -1.0f;
        } else {
            dir = me - t.center;  // radially out: the shortest way
            if (length(dir) < 0.6f) {  // centred on the bot: dash sideways, each bot to its own side (deterministic)
                const float side = a.id % 2 ? PI / 2 : -PI / 2;
                dir = {std::sin(a.anim.yaw + side), std::cos(a.anim.yaw + side)};
            }
        }
        in.move = norm(dir);
        if (t.windup - t.time < 0.5f && a.energy >= WorldSim::movesOf(a).dodge.energy) in.dodge = true;  // too late to walk: dash out (Energie is kept for this)
        fleeing = true;
        break;
    }

    // ---- focus: the tank's target, else the leader's, else the nearest enemy
    Actor* focus = nullptr;
    if (cd.role == PartyRole::Tank) focus = loose ? loose : nearest;
    else {
        for (int id : {tank ? tank->target : 0, leader.target})
            if (Actor* t = id ? find(id) : nullptr; !focus && t && t->alive() && t->faction != a.faction && dist2d(*t, leader) < 24.0f) focus = t;
        if (!focus) focus = nearest;
    }
    if (cd.role != PartyRole::Tank && dn > COLOSSAL_SELF_DEFENCE)
        if (Actor* prey = colossalPrey(a)) focus = prey;
    a.target = focus ? focus->id : 0;
    in.target = a.target;
    const float girth = focus ? colossalGirth(*focus) : 0.0f;
    const float fd = focus ? dist2d(a, *focus) - girth : 1e9f;

    // ---- skills by role (docs/class_concepts.md "Bots"): the first that fits. A bot aims like a player: `aim` points
    // at what the skill is for, `target` names it (an ally for heals and the rescue, else the enemy)
    auto interruptible = [](const Actor* e) { return e && e->casting > 0 && e->kind != EnemyKind::Boss; };
    auto inReach = [&](int slot) {
        const SkillDef& sk = skillOf(a, slot);
        return fd < sk.motion.distance + std::max(sk.radius, sk.pathWidth) * 0.85f;
    };
    constexpr float BOT_CHARGE = 0.7f, HURRIED_CHARGE = 0.25f, FOE_TOO_CLOSE = 3.5f;
    if (const SkillDef* sk = runningAbility(a); sk && sk->charge.active() && !a.ability.released && focus) {
        const bool pours = sk->beam > 0 && fd >= FOE_TOO_CLOSE && fd < 0.8f * sk->range;
        const float wanted = pours ? sk->charge.seconds + sk->beamSeconds : (fd < FOE_TOO_CLOSE ? HURRIED_CHARGE : BOT_CHARGE) * sk->charge.seconds;
        in.heldSkill = a.ability.held < wanted ? a.ability.slot : -1;
        in.aim = norm(flat(focus->anim.pos) - me);
    }
    auto cast = [&](int slot, const Actor* at) {
        in.skill = in.heldSkill = slot;
        if (!at) return;
        in.target = at->id;
        in.aim = norm(flat(at->anim.pos) - me);
    };
    auto attacksWith = [&](int slot) {
        constexpr float WELL_INSIDE = 0.8f;
        return ready(slot) && fd < WELL_INSIDE * evolvedHarmReach(skillOf(a, slot));
    };
    const bool worthy = focus && (focus->kind == EnemyKind::Boss || focus->kind == EnemyKind::Brute || near >= 3);
    bool staffTime = false;  // healer: nobody needs healing, so the lantern staff joins the melee (its sparks heal)
    if (cd.role == PartyRole::Healer) {
        Actor* low = nullptr;
        Actor* fallen = nullptr;
        float k = 2;
        int hurt = 0;
        for (Actor& o : actors_) {
            if (o.faction != a.faction || o.slot < 0 || o.instance != a.instance) continue;
            const float d = dist2d(a, o);
            if (!o.alive()) {
                if (d <= cd.skills[4].allyRadius && !fallen) fallen = &o;
                continue;
            }
            if (d > cd.skills[1].range) continue;
            const float f = o.hp / o.maxHp;
            hurt += f < 0.85f && d < cd.skills[0].allyRadius ? 1 : 0;
            if (f < k && o.id != a.id) k = f, low = &o;
        }
        const float own = a.hp / a.maxHp;
        const bool pressed = dn < 3.0f && nearest && nearest->target == a.id;
        const float distance = low ? dist2d(a, *low) : 1e9f;
        if ((fallen || (low && k < 0.25f && hurt >= 2)) && ready(4)) cast(4, low);
        else if (low && k < 0.45f && ready(1)) cast(1, low);
        else if (((pressed && own < 0.6f) || (low && k < 0.4f && distance < cd.skills[3].allyRadius)) && ready(3)) cast(3, nullptr);
        else if (low && hurt >= 2 && distance < cd.skills[2].allyRadius && ready(2)) cast(2, low);
        else if (low && k < 0.7f && ready(1)) cast(1, low);
        else if (((low && k < 0.92f && distance < cd.skills[0].allyRadius) || own < 0.9f) && ready(0)) cast(0, nullptr);
        else if (focus && worthy && attacksWith(4)) cast(4, nullptr);
        else if (focus && attacksWith(2)) cast(2, focus);
        else if (focus && attacksWith(1)) cast(1, &a);
        else if (focus && attacksWith(3)) cast(3, focus);
        else if (focus && fd < cd.skills[0].radius && ready(0)) cast(0, nullptr);
        staffTime = focus && (!low || k >= 0.85f);
    } else if (focus) {
        switch (a.cls) {
            case ClassId::Bollwerk: {
                int endangered = 0;
                for (const Actor& o : actors_)
                    endangered += o.faction == a.faction && o.slot >= 0 && o.alive() && o.instance == a.instance && o.hp < o.maxHp * 0.5f && dist2d(a, o) < cd.skills[4].allyRadius ? 1 : 0;
                const bool unheld = focus->target != a.id && focus->target != 0;
                if (interruptible(focus) && inReach(3) && ready(3)) cast(3, focus);
                else if (interruptible(focus) && fd < cd.skills[2].range && ready(2)) cast(2, focus);
                else if ((endangered >= 2 || a.hp < a.maxHp * 0.3f || (near >= 3 && a.breath >= MAX_BREATH) || (worthy && attacksWith(4))) && ready(4)) cast(4, focus);
                else if (fd > 3.5f && fd < cd.skills[2].range && ready(2)) cast(2, focus);
                else if (((unheld && fd < cd.skills[1].radius) || (near >= 1 && a.hp < a.maxHp * 0.75f) || (near >= 2 && attacksWith(1))) && ready(1)) cast(1, focus);
                else if ((near >= 2 || (worthy && attacksWith(3))) && inReach(3) && ready(3)) cast(3, focus);
                else if (inReach(0) && ready(0)) cast(0, focus);
                break;
            }
            case ClassId::Klinge: {
                const bool burst = focus->kind == EnemyKind::Boss || focus->kind == EnemyKind::Brute || near >= 3;
                const bool pressed = focus->target == a.id && fd < 3.2f;
                if (pressed && ready(3)) cast(3, focus);
                else if (fd > 3.5f && fd < cd.skills[1].range && ready(1)) cast(1, focus);
                else if (burst && fd < cd.skills[4].huntRange * 0.7f && ready(4)) cast(4, focus);
                else if ((near >= 2 || focus->kind == EnemyKind::Boss) && fd < cd.skills[2].radius && ready(2)) cast(2, focus);
                else if (inReach(0) && ready(0)) cast(0, focus);
                break;
            }
            case ClassId::Ronin: {
                const bool strong = focus->kind == EnemyKind::Boss || focus->kind == EnemyKind::Brute || near >= 3;
                const bool pressed = focus->target == a.id && fd < 3.2f;
                const float dash = skillOf(a, 3).motion.distance;
                if (pressed && ready(2)) cast(2, focus);
                else if (fd > cd.skills[0].waveRange && fd < cd.skills[0].waveRange + dash && ready(3)) cast(3, focus);
                else if (strong && fd < cd.skills[4].waveRange * 0.7f && ready(4)) cast(4, focus);
                else if ((near >= 2 || strong || focus->target == a.id) && fd < cd.skills[0].waveRange && a.fx.shield <= 0 && ready(1)) cast(1, focus);
                else if (fd < cd.skills[0].waveRange - 2.0f && ready(0)) cast(0, focus);
                else if (near >= 1 && fd < cd.skills[3].motion.distance - 1.5f && ready(3)) cast(3, focus);
                break;
            }
            case ClassId::Schuetze: {
                const bool burst = focus->kind == EnemyKind::Boss || focus->kind == EnemyKind::Brute || enemies >= 4;
                const float buckshot = cd.skills[2].radius;
                const AbilityZone* field = fieldToCollapse(a, 4);
                const auto inside = [&](const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance && length(flat(o.anim.pos) - flat(field->pos)) <= chargedReach(*field); };
                if (field && field->time > 3.5f && std::any_of(actors_.begin(), actors_.end(), inside)) in.skill = 4;
                else if (dn < 0.5f * buckshot && ready(2)) cast(2, nearest);
                else if (burst && fd < cd.skills[4].range * 0.8f && ready(4)) cast(4, focus);
                else if (dn < 7.0f && dn > 2.0f && nearest->target == a.id && ready(1)) cast(1, nearest);
                else if (fd > 12.0f && fd < cd.skills[3].range && focus->hp < focus->maxHp * 0.3f && enemies <= 1 && !fleeing && ready(3)) cast(3, focus);
                else if (fd < cd.skills[0].range - 4.0f && ready(0)) cast(0, focus);
                break;
            }
            default: break;
        }
    }
    if (fleeing) {
        in.sprint = true;
        return in;
    }
    if (raidPositioning(a, in) || trialErrand(a, in) || followColossus(a, in) || colossalErrand(a, in)) return in;

    // ---- positioning
    const Vec2 leaderPos = flat(leader.anim.pos);
    if (focus) {
        const Vec2 fp = flat(focus->anim.pos);
        const float reach = girth > 0 ? girth + 1.4f : 1.7f * focus->anim.scale;
        Vec2 goal;
        const bool shooter = a.cls == ClassId::Schuetze || a.cls == ClassId::Ronin;
        if (cd.role == PartyRole::Tank) {
            // stand on the far side of the enemy: it turns its back (and its cleaves) away from the group
            const Vec2 away = girth > 0 && district() ? norm(colossalField() - fp) : norm(fp - partyCentre);
            goal = fp + (length(away) > 0 ? away : norm(me - fp)) * reach;
        } else if (cd.role == PartyRole::Healer && staffTime) {
            const Vec2 side = norm(me - fp);  // staff reach: a little further out than the blades
            goal = fp + (length(side) > 0 ? side : Vec2{-1, 0}) * (reach + 0.8f);
        } else if (cd.role == PartyRole::Healer) {
            const Vec2 anchor = tank && tank->alive() ? flat(tank->anim.pos) : leaderPos;
            const Vec2 back = norm(anchor - (enemies ? enemyCentre : fp));
            goal = anchor + (length(back) > 0 ? back : Vec2{0, -1}) * cd.preferredRange;
        } else if (shooter) {
            const Vec2 from = norm(me - fp);
            const Vec2 dir = length(from) > 0 ? from : Vec2{0, -1};
            const Vec2 orbit{-dir.y, dir.x};
            const float side = std::sin(a.anim.time * 0.8f + float(a.id)) >= 0.0f ? 1.0f : -1.0f;
            goal = fp + dir * (girth + std::clamp(fd, std::min(8.0f, 0.75f * cd.preferredRange), cd.preferredRange)) + orbit * (side * 2.2f);
        } else {
            const Vec2 side = norm(me - fp);
            goal = fp + (length(side) > 0 ? side : Vec2{1, 0}) * reach;
        }
        in.move = botMove(a, goal, 0.5f);
        if (const SkillDef* running = runningAbility(a); running && AbilityMovementController::steerable(running->motion)) in.move = norm(fp - me);
        if (length(in.move) < 0.05f && cd.role != PartyRole::Healer && !shooter && fd > 0.5f)
            in.move = norm(fp - me) * 0.05f;
        const bool closeFighter = a.cls == ClassId::Klinge;
        in.sprint = (cd.role == PartyRole::Tank || closeFighter) ? fd > 3.2f : fd > 12.0f;
        // class basic attack: keep pressing while a step runs so the combo chains (the sim queues it in the window);
        // the Schuetze shoots from range (the rifle aims at the focus itself), everyone else fights back up close
        const Action act = a.anim.action;
        const bool free = act == Action::None || act == Action::Attack1 || act == Action::Attack2 || act == Action::Attack3;
        const float facingErr = std::abs(angleDiff(a.anim.yaw, std::atan2(fp.x - me.x, fp.y - me.y)));
        if (shooter) {
            if (fd < basicAttack(cd.attackStyle, a.anim.attackForm).reach() - 1.0f && in.skill < 0 && free) in.attack = true;
        } else {
            const bool melee = cd.role == PartyRole::Tank || closeFighter || staffTime || fd < 2.4f;
            const float extra = cd.attackStyle == AttackStyle::LanternStaff ? 1.6f : 0.9f;  // the staff reaches further
            if (melee && fd < reach - girth + extra && (facingErr < 0.9f || fd < 2.0f) && in.skill < 0 && free) in.attack = true;
        }
        return in;
    }
    // ---- no fight: follow the leader in formation (healer and gunner a little further back)
    if (a.rival) return in;
    if (a.id == leader.id) {
        in.move = leaderObjectiveMove(a);
        in.sprint = length(in.move) > 0.9f;
        return in;
    }
    if (!leader.alive()) return in;
    const Vec2 fwd{std::sin(leader.anim.yaw), std::cos(leader.anim.yaw)}, right{fwd.y, -fwd.x};
    const FormationSpot spot = formationSpot(a.slot, a.cls);
    Vec2 goal = leaderPos - fwd * spot.back + right * spot.side;
    if (!walkable(a, goal.x, goal.y)) goal = leaderPos - fwd * 1.0f;
    const float dist = length(goal - me);
    in.move = botMove(a, goal, 0.6f);
    in.sprint = dist > 9.0f;
    return in;
}

}  // namespace game
