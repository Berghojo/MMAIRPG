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

    // ---- skills by role (docs/class_concepts.md "How the bots use the new kit": the first that fits)
    auto interruptible = [](const Actor* e) { return e && e->casting > 0 && e->kind != EnemyKind::Boss; };
    auto inReach = [&](int slot) { return fd < cd.skills[size_t(slot)].range + 0.4f; };
    bool staffTime = false;  // healer: nobody needs healing, so the lantern staff joins the melee (its sparks heal)
    if (cd.role == PartyRole::Healer) {
        Actor* low = nullptr;
        Actor* fallen = nullptr;
        Actor* salveFor = nullptr;  // a hurt ally without a salve running, the tank first
        float k = 2, salveScore = 2;
        int hurt = 0;
        for (Actor& o : actors_) {
            if (o.faction != a.faction || o.slot < 0 || o.instance != a.instance) continue;
            const float d = dist2d(a, o);
            if (!o.alive()) {
                if (d <= cd.skills[7].range && !fallen) fallen = &o;
                continue;
            }
            if (d > cd.skills[0].range) continue;
            const float f = o.hp / o.maxHp;
            hurt += f < 0.8f ? 1 : 0;
            if (f < k) k = f, low = &o;
            const float sc = f - (classDef(o.cls).role == PartyRole::Tank ? 0.15f : 0.0f);
            if (f < 0.95f && o.fx.regenTicks <= 0 && sc < salveScore) salveScore = sc, salveFor = &o;
        }
        if (low && k < 0.35f && ready(2)) in.skill = 2, in.target = low->id;                 // Notventil
        else if (fallen && ready(7)) in.skill = 7, in.target = fallen->id;                    // Riechsalz
        else if (hurt >= 3 && ready(5)) in.skill = 5;                                         // Lazarettglocke
        else if (low && hurt >= 2 && ready(1)) in.skill = 1, in.target = low->id;           // Heilnebel
        else if (low && (k < 0.5f ? urgent(0) : k < 0.85f && ready(0))) in.skill = 0, in.target = low->id;  // Heiltinktur: all vials when it's bad
        else if (dn < 3.5f && ready(6)) in.skill = 6;                                         // Blendlaterne: get off me
        else if (salveFor && ready(4)) in.skill = 4, in.target = salveFor->id;              // Wundsalbe
        else if (focus && fd < cd.skills[3].range && ready(3) && fd > 4.0f) in.skill = 3;  // nothing to heal: acid
        staffTime = focus && (!low || k >= 0.85f);
    } else if (focus) {
        switch (a.cls) {
            case ClassId::Bollwerk: {
                Actor* endangered = nullptr;  // an ally under 40 % something is hitting
                int hurt = 0;
                bool bossWindup = false;
                for (Actor& o : actors_) {
                    if (!o.alive() || o.instance != a.instance) continue;
                    if (o.faction != a.faction) {
                        bossWindup = bossWindup || (o.kind == EnemyKind::Boss && o.casting > 0 && dist2d(a, o) < 14.0f);
                        if (Actor* v = o.target && o.target != a.id ? find(o.target) : nullptr;
                            v && v->alive() && v->hp < v->maxHp * 0.4f && dist2d(a, *v) <= cd.skills[7].range && dist2d(a, *v) > 3.0f)
                            endangered = v;
                    } else if (o.slot >= 0 && dist2d(a, o) <= cd.skills[6].radius && o.hp < o.maxHp * 0.7f) {
                        ++hurt;
                    }
                }
                if (interruptible(focus) && inReach(5) && ready(5)) in.skill = 5;                                       // Schottschlag
                else if (focus->target != a.id && focus->target != 0 && ready(0) && fd < cd.skills[0].range) in.skill = 0;  // taunt it off
                else if (endangered && ready(7)) in.skill = 7, in.target = endangered->id;                               // Eiserner Beistand
                else if ((hurt >= 2 || bossWindup) && ready(6)) in.skill = 6;                                            // Dampfwand
                else if (focus->target != a.id && focus->target != 0 && fd > 6.0f && inReach(4) && ready(4)) in.skill = 4;  // anchor it in
                else if ((a.hp < a.maxHp * 0.7f || focus->casting > 0) && ready(1) && fd < 8) in.skill = 1;           // steam shield
                else if (near >= 2 && ready(3)) in.skill = 3;                                                            // vent for threat
                else if (fd > 5 && fd < cd.skills[2].range && ready(2)) in.skill = 2;                                   // ram in
                break;
            }
            case ClassId::Klinge:
                if (interruptible(focus) && inReach(5) && ready(5)) in.skill = 5;                                       // Knaufschlag
                else if (focus->hp < focus->maxHp * cd.skills[7].threshold && inReach(7) && ready(7)) in.skill = 7;    // Schlachterhieb
                else if (focus->fx.bleedTime > 3.0f && inReach(6) && ready(6)) in.skill = 6;                            // Aderlass
                else if (fd > 4.5f && fd < cd.skills[0].range && ready(0)) in.skill = 0;
                else if (fd > 4.5f && inReach(4) && ready(4)) in.skill = 4;                                             // Beilwurf
                else if (near >= 2 && ready(1)) in.skill = 1;
                else if (fd < 2.6f && focus->fx.bleedTime <= 0 && ready(2)) in.skill = 2;
                else if (fd < 3.0f && ready(3)) in.skill = 3;
                break;
            case ClassId::Schuetze: {
                int clustered = 0, hunting = 0;
                for (const Actor& o : actors_) {
                    if (o.faction == a.faction || !o.alive() || o.instance != a.instance) continue;
                    clustered += dist2d(o, *focus) < 3.5f ? 1 : 0;
                    hunting += o.target == a.id ? 1 : 0;
                }
                if (interruptible(focus) && inReach(5) && ready(5)) in.skill = 5;                         // Prellschuss on a wind-up
                else if (dn < 3.5f && (dn < 1.8f ? urgent(3) : ready(3))) in.skill = 3;                   // too close: jump back
                else if (dn < 3.5f && nearest && ready(5)) in.skill = 5, in.target = nearest->id;          // or push it away
                else if (hunting > 0 && tank && tank->alive() && ready(7)) in.skill = 7;                   // Nebeltopf: leave it to the tank
                else if (clustered >= 3 && fd < cd.skills[6].range && ready(6)) in.skill = 6;              // Sperrfeuer
                else if (clustered >= 2 && fd < cd.skills[2].range && ready(2)) in.skill = 2;
                else if (fd < 9.0f && ready(1)) in.skill = 1;
                else if (dn > 8.0f && fd < cd.skills[4].range && ready(4)) in.skill = 4;                   // Fernrohrschuss
                else if (fd < cd.skills[0].range && ready(0)) in.skill = 0;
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
