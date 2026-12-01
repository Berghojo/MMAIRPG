// Bot brains: a bot looks at the fight and produces the same Intent a player's input would. It never
// fight on its own - WorldSim::applyIntent executes the intent like a player's (see world_sim.hpp). The only
// direct act is the catch-up teleport when a bot is hopelessly stuck far behind the leader.
#include <algorithm>
#include <cmath>

#include "game/sim/formation.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
float dist2d(const Actor& a, const Actor& b) { return length(flat(a.anim.pos) - flat(b.anim.pos)); }
Vec2 norm(Vec2 v) {
    const float l = length(v);
    return l > 1e-4f ? v * (1.0f / l) : Vec2{0, 0};
}
}  // namespace

Intent WorldSim::botIntent(Actor& a, float /*dt*/) {
    Intent in;
    const ClassDef& cd = classDef(a.cls);
    const Actor& leader = actors_[0];
    const Vec2 me = flat(a.anim.pos);
    // Skills are gated by cooldown and charges only. Bots pace charge skills: they spend one and wait for it to come
    // back, keeping the rest as a reserve (`urgent` spends it), so a short lockout does not turn a kit into a spam loop.
    auto urgent = [&](int slot) { return skillReady(a, slot); };
    auto ready = [&](int slot) {
        const SkillDef& sk = cd.skills[size_t(slot)];
        return urgent(slot) && (sk.charges <= 1 || skillCharges(a, slot) >= sk.charges);
    };

    // ---- the fight around the leader
    Actor* nearest = nullptr;  // nearest enemy in the fight
    Actor* loose = nullptr;    // tank: an enemy hitting someone else (big ones first)
    Actor* tank = nullptr;
    float dn = 1e9f, looseScore = 1e9f;
    Vec2 enemyCentre{0, 0}, partyCentre{0, 0};
    int enemies = 0, near = 0, members = 0;
    for (Actor& o : actors_) {
        if (!o.alive() || o.instance != a.instance) continue;
        if (o.faction == a.faction) {
            if (o.slot < 0) continue;
            if (o.id != a.id && classDef(o.cls).role == PartyRole::Tank && !tank) tank = &o;
            if (o.id != a.id) partyCentre = partyCentre + flat(o.anim.pos), ++members;
            continue;
        }
        const bool fighting = o.engaged || o.target != 0 || !o.threat.empty();
        if (!fighting || dist2d(o, leader) > 24.0f) continue;
        ++enemies;
        enemyCentre = enemyCentre + flat(o.anim.pos);
        const float d = dist2d(a, o);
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
        else if (t.shape == Telegraph::Cone) {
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
        if (t.windup - t.time < 0.5f && a.energy >= DODGE_ENERGY) in.dodge = true;  // too late to walk: dash out (Energie is kept for this)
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
    a.target = focus ? focus->id : 0;
    in.target = a.target;
    const float fd = focus ? dist2d(a, *focus) : 1e9f;

    // ---- skills by role (docs/class_concepts.md "Bots"): the first that fits. A bot aims like a player: `aim` points
    // at what the skill is for, `target` names it (an ally for heals and the rescue, else the enemy)
    auto interruptible = [](const Actor* e) { return e && e->casting > 0 && e->kind != EnemyKind::Boss; };
    auto inReach = [&](int slot) { return fd < cd.skills[size_t(slot)].range + 0.4f; };
    auto cast = [&](int slot, const Actor* at) {
        in.skill = slot;
        if (!at) return;
        in.target = at->id;
        in.aim = norm(flat(at->anim.pos) - me);
    };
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
                if (d <= cd.skills[4].range && !fallen) fallen = &o;
                continue;
            }
            if (d > cd.skills[0].range) continue;
            const float f = o.hp / o.maxHp;
            hurt += f < 0.8f ? 1 : 0;
            if (f < k && o.id != a.id) k = f, low = &o;
        }
        if ((fallen || (low && k < 0.3f)) && ready(4)) cast(4, fallen ? fallen : low);                            // Notventil
        else if (low && hurt >= 2 && ready(1)) cast(1, low);                                                      // Heilnebel
        else if (low && (k < 0.5f ? urgent(0) : k < 0.85f && ready(0))) cast(0, low);                             // Heiltinktur
        else if (low && k < 0.7f && dist2d(a, *low) > 3.0f && dist2d(a, *low) < cd.skills[3].dash && ready(3)) cast(3, low);  // sprint over
        else if (focus && fd < cd.skills[2].range && fd > 4.0f && ready(2)) cast(2, focus);                       // nothing to heal: acid
        staffTime = focus && (!low || k >= 0.85f);
    } else if (focus) {
        switch (a.cls) {
            case ClassId::Bollwerk: {
                Actor* endangered = nullptr;  // an ally under 40 % something is hitting
                for (Actor& o : actors_) {
                    if (!o.alive() || o.instance != a.instance || o.faction == a.faction) continue;
                    if (Actor* v = o.target && o.target != a.id ? find(o.target) : nullptr;
                        v && v->alive() && v->hp < v->maxHp * 0.4f && dist2d(a, *v) <= cd.skills[4].range && dist2d(a, *v) > 3.0f)
                        endangered = v;
                }
                const bool loose = focus->target != a.id && focus->target != 0;
                if (interruptible(focus) && fd < cd.skills[3].dash + 1.5f && ready(3)) cast(3, focus);   // Schottsprung
                else if (endangered && ready(4)) cast(4, endangered);                                      // Eiserner Beistand
                else if (loose && fd > 6.0f && inReach(1) && ready(1)) cast(1, focus);                     // anchor it in
                else if ((loose || near >= 2) && fd < cd.skills[2].range && ready(2)) cast(2, focus);      // steam blast: taunt
                else if (fd > 3.0f && fd < cd.skills[0].dash + 1.0f && ready(0)) cast(0, focus);           // ram in
                break;
            }
            case ClassId::Klinge:
                if (interruptible(focus) && fd < cd.skills[4].dash + 1.5f && ready(4)) cast(4, focus);                       // Schlachterhieb interrupts
                else if (focus->hp < focus->maxHp * cd.skills[4].threshold && fd < cd.skills[4].dash + 1.5f && ready(4)) cast(4, focus);
                else if (focus->fx.bleedTime > 3.0f && fd < cd.skills[3].dash && ready(3)) cast(3, focus);                  // Aderlass
                else if (fd > 4.5f && fd < cd.skills[0].dash && ready(0)) cast(0, focus);                                  // Hakensprung
                else if (fd > 4.5f && inReach(2) && ready(2)) cast(2, focus);                                              // Beilwurf
                else if ((near >= 2 || focus->fx.bleedTime <= 0) && fd < 3.5f && ready(1)) cast(1, focus);                // Kreiselhieb
                break;
            case ClassId::Schuetze: {
                int clustered = 0;
                for (const Actor& o : actors_)
                    if (o.faction != a.faction && o.alive() && o.instance == a.instance) clustered += dist2d(o, *focus) < 3.5f ? 1 : 0;
                if (interruptible(focus) && inReach(4) && ready(4)) cast(4, focus);                         // Prellschuss on a wind-up
                else if (dn < 3.5f && (dn < 1.8f ? urgent(3) : ready(3))) cast(3, nearest);                 // too close: jump back
                else if (dn < 3.5f && nearest && ready(4)) cast(4, nearest);                                 // or push it away
                else if (clustered >= 2 && inReach(2) && ready(2)) cast(2, focus);                          // Druckgranate
                else if (fd < 9.0f && ready(1)) cast(1, focus);                                              // Schrotfaecher
                else if (dn > 8.0f && inReach(0) && ready(0)) cast(0, focus);                                // Fernrohrschuss
                break;
            }
            default: break;
        }
    }
    if (fleeing) {
        in.sprint = true;
        return in;
    }
    if (raidPositioning(a, in)) return in;

    // ---- positioning
    const Vec2 leaderPos = flat(leader.anim.pos);
    if (focus) {
        const Vec2 fp = flat(focus->anim.pos);
        const float reach = 1.7f * focus->anim.scale;
        Vec2 goal;
        if (cd.role == PartyRole::Tank) {
            // stand on the far side of the enemy: it turns its back (and its cleaves) away from the group
            const Vec2 away = norm(fp - partyCentre);
            goal = fp + (length(away) > 0 ? away : norm(me - fp)) * reach;
        } else if (cd.role == PartyRole::Healer && staffTime) {
            const Vec2 side = norm(me - fp);  // staff reach: a little further out than the blades
            goal = fp + (length(side) > 0 ? side : Vec2{-1, 0}) * (reach + 0.8f);
        } else if (cd.role == PartyRole::Healer) {
            const Vec2 anchor = tank && tank->alive() ? flat(tank->anim.pos) : leaderPos;
            const Vec2 back = norm(anchor - (enemies ? enemyCentre : fp));
            goal = anchor + (length(back) > 0 ? back : Vec2{0, -1}) * cd.preferredRange;
        } else if (a.cls == ClassId::Schuetze) {
            const Vec2 from = norm(me - fp);
            const Vec2 dir = length(from) > 0 ? from : Vec2{0, -1};
            const Vec2 orbit{-dir.y, dir.x};
            const float side = std::sin(a.anim.time * 0.8f + float(a.id)) >= 0.0f ? 1.0f : -1.0f;
            goal = fp + dir * std::clamp(fd, 8.0f, cd.preferredRange) + orbit * (side * 2.2f);
        } else {
            const Vec2 side = norm(me - fp);
            goal = fp + (length(side) > 0 ? side : Vec2{1, 0}) * reach;
        }
        in.move = botMove(a, goal, 0.5f);
        if (length(in.move) < 0.05f && cd.role != PartyRole::Healer && a.cls != ClassId::Schuetze && fd > 0.5f)
            in.move = norm(fp - me) * 0.05f;
        in.sprint = (cd.role == PartyRole::Tank || a.cls == ClassId::Klinge) ? fd > 3.2f : fd > 12.0f;
        // class basic attack: keep pressing while a step runs so the combo chains (the sim queues it in the window);
        // the Schuetze shoots from range (the rifle aims at the focus itself), everyone else fights back up close
        const Action act = a.anim.action;
        const bool free = act == Action::None || act == Action::Attack1 || act == Action::Attack2 || act == Action::Attack3;
        const float facingErr = std::abs(angleDiff(a.anim.yaw, std::atan2(fp.x - me.x, fp.y - me.y)));
        if (a.cls == ClassId::Schuetze) {
            if (fd < basicAttack(cd.attackStyle).step[0].range - 1.0f && in.skill < 0 && free) in.attack = true;
        } else {
            const bool melee = cd.role == PartyRole::Tank || a.cls == ClassId::Klinge || staffTime || fd < 2.4f;
            const float extra = cd.attackStyle == AttackStyle::LanternStaff ? 1.6f : 0.9f;  // the staff reaches further
            if (melee && fd < reach + extra && (facingErr < 0.9f || fd < 2.0f) && in.skill < 0 && free) in.attack = true;
        }
        return in;
    }
    // ---- no fight: follow the leader in formation (healer and gunner a little further back)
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
    if (dist > 45.0f) {  // hopelessly stuck behind geometry: catch up
        a.anim.pos = {goal.x, ground_.height(goal.x, goal.y), goal.y};
        return in;
    }
    in.move = botMove(a, goal, 0.6f);
    in.sprint = dist > 9.0f;
    return in;
}

}  // namespace game
