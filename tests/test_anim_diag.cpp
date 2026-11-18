// Headless pose diagnostic: drives the real WorldSim with a scripted input timeline for every class (and species),
// samples the procedural animator on every sim tick and measures what reads as "wonky" on screen:
//   - pops: a joint's per-frame rotation change far above its neighbouring frames (discontinuity, rad)
//   - angular velocity of every joint in world space (rad/s)
//   - foot slide: drift of a planted ankle from where it touched down (m)
//   - joint limits: knee / elbow bending backwards or past their range, spine and neck over-twist, wrist bend
//   - hand-to-grip gap of two-handed grips (rifle fore-end), hands inside the torso, feet crossing
// MM_ANIM_DIAG=1 prints the worst frame of every metric with the phase it happened in.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "engine/terrain/heightfield.hpp"
#include "game/content/appearance.hpp"
#include "game/sim/anim_layers.hpp"
#include "game/sim/character.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;

namespace {
constexpr float INF = 1e9f;

float qAngle(const Quat& a, const Quat& b) {
    const float d = std::min(1.0f, std::abs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w));
    return 2.0f * std::acos(d);
}
/** Signed angle of a rotation about one local axis (the swing part is ignored). */
float twistAbout(const Quat& q, int axis) {
    const float c = axis == 0 ? q.x : axis == 1 ? q.y : q.z;
    float a = 2.0f * std::atan2(c, q.w);
    if (a > PI) a -= 2 * PI;
    if (a < -PI) a += 2 * PI;
    return a;
}
float rotAngle(const Quat& q) { return 2.0f * std::acos(std::min(1.0f, std::abs(q.w))); }

/** One measured worst value and where it happened. */
struct Worst {
    float v = 0;
    std::string where;
    void max(float x, const std::string& w) {
        if (x > v) v = x, where = w;
    }
    void min(float x, const std::string& w) {
        if (x < v) v = x, where = w;
    }
};

struct DiagStats {
    Worst pop;            // rad: per-frame change above both neighbouring frames (60 Hz)
    Worst omega;          // rad/s: fastest joint rotation (world)
    Worst slide;          // m: drift of a planted ankle since touch-down
    Worst kneeBack;       // rad: knee bent backwards (hyperextension)
    Worst kneeMax;        // rad
    Worst elbowBack;      // rad: elbow bent backwards
    Worst elbowMax;       // rad
    Worst spineTwist;     // rad: chest yaw against the pelvis
    Worst neckTwist;      // rad: head yaw against the chest
    Worst wrist;          // rad: hand rotation against the forearm
    Worst gripGap;        // m: off hand to its grip point on a two-handed weapon
    Worst handInTorso;    // m: how deep a hand sits inside the torso capsule
    Worst footCross{INF}; // m: smallest left-right ankle separation (local frame; < 0 = crossed)
    Worst bob;            // m: pelvis height range over a steady run cycle
    Worst rootYawStep;    // rad: largest one-frame change of the root facing
};

struct ClassKit {
    game::ClassId cls;
    game::Weapon weapon;
    game::Offhand offhand;
    const char* name;
};
const ClassKit KITS[] = {{game::ClassId::Bollwerk, game::Weapon::Sabre, game::Offhand::TowerShield, "Bollwerk"},
                         {game::ClassId::Feldscher, game::Weapon::LanternStaff, game::Offhand::None, "Feldscher"},
                         {game::ClassId::Klinge, game::Weapon::Cleaver, game::Offhand::Cleaver, "Klinge"},
                         {game::ClassId::Schuetze, game::Weapon::Rifle, game::Offhand::None, "Schuetze"}};

/** The scripted session: phase name and the input of the frame. */
struct Script {
    float t;
    const char* phase;
    game::PlayerInput in;
    bool resetCooldowns = false;
    bool enemyAttacks = false;
};

Script scriptAt(float T, int frame) {
    Script s{T, "idle", {}};
    auto pressEvery = [&](float period) { return frame % std::max(1, int(period * 60.0f + 0.5f)) == 0; };
    game::PlayerInput& in = s.in;
    if (T < 1.5f) s.phase = "idle";
    else if (T < 3.0f) s.phase = "run", in.move = {0, 1};
    else if (T < 4.0f) s.phase = "sprint", in.move = {0, 1}, in.sprint = true;
    else if (T < 5.0f) s.phase = "kehrt (180 Grad im Lauf)", in.move = {0, -1};
    else if (T < 6.0f) s.phase = "halt";
    else if (T < 7.5f) {
        s.phase = "ziehen";
        in.toggleWeapon = frame == int(6.0f * 60);
    } else if (T < 9.0f) s.phase = "combo im Stand", in.attack = pressEvery(0.15f);
    else if (T < 11.0f) s.phase = "angriff seitwaerts laufend", in.move = {1, 0}, in.attack = pressEvery(0.15f);
    else if (T < 12.0f) s.phase = "angriff rueckwaerts laufend", in.move = {0, -1}, in.attack = pressEvery(0.15f);
    else if (T < 13.0f) {
        s.phase = "ausweichen";
        in.dodge = frame == int(12.0f * 60) || frame == int(12.5f * 60);
        in.move = T < 12.5f ? Vec2{1, 0} : Vec2{0, 0};
    } else if (T < 14.0f) {
        s.phase = "sprung";
        in.jump = frame == int(13.0f * 60);
    } else if (T < 24.0f) {  // the four skills standing, 2.5 s apart
        const int k = int((T - 14.0f) / 2.5f);
        static const char* names[] = {"faehigkeit 1 im Stand", "faehigkeit 2 im Stand", "faehigkeit 3 im Stand", "faehigkeit 4 im Stand"};
        s.phase = names[k];
        if (frame == int((14.0f + 2.5f * float(k)) * 60)) in.skill = k, s.resetCooldowns = true;
    } else if (T < 34.0f) {  // the four skills while running in circles
        const int k = int((T - 24.0f) / 2.5f);
        static const char* names[] = {"faehigkeit 1 im Lauf", "faehigkeit 2 im Lauf", "faehigkeit 3 im Lauf", "faehigkeit 4 im Lauf"};
        s.phase = names[k];
        const float a = (T - 24.0f) * 0.9f;
        in.move = {std::sin(a), std::cos(a)};
        if (frame == int((24.6f + 2.5f * float(k)) * 60)) in.skill = k, s.resetCooldowns = true;
    } else if (T < 36.0f) {
        s.phase = "treffer";
        s.enemyAttacks = true;
    } else if (T < 38.0f) {
        s.phase = "wegstecken im Lauf", in.move = {-1, 0};
        in.toggleWeapon = frame == int(36.5f * 60);
    } else s.phase = "idle am Ende";
    return s;
}
constexpr float SCRIPT_END = 41.0f;

/** Runs the script for one class and species and returns the measured worst values. */
DiagStats diagnose(const ClassKit& kit, game::Species species) {
    Heightfield hf;
    hf.seed = 1337;
    game::WorldSim sim(hf, 1, [](float, float, float, std::vector<Collider>&) {});
    sim.enemyGroupsTarget = 1;
    sim.spawnPlayer("P", sim.findSpawn(0, 0), kit.cls);
    sim.update(1.0f / 60, {});
    sim.enemyGroupsTarget = 0;
    int enemy = 0;
    for (const game::Actor& a : sim.actors())
        if (a.faction == game::Faction::Hostile && !enemy) enemy = a.id;
    // the other members of the spawned group are taken out of the way
    for (game::Actor& a : sim.actors())
        if (a.faction == game::Faction::Hostile && a.id != enemy) a.anim.pos.x += 500, a.home.x += 500;

    const game::HumanoidAnimator animator;
    const auto& rig = game::humanoidRig();
    const auto& bones = rig.skel.bones();
    const size_t J = rig.skel.size();
    DiagStats st;
    mm::Pose pose;
    Mat4 root;
    std::vector<Mat4> world;
    std::vector<Quat> wq(J), prevQ(J);
    std::vector<float> dPrev(J, 0), dPrev2(J, 0);
    std::vector<std::string> wherePrev(1);
    bool havePrev = false;
    float prevYaw = 0;
    Vec3 touch[2];
    bool planted[2] = {false, false};
    float bobLo = INF, bobHi = -INF;
    const float dt = 1.0f / 60;
    std::string prevWhere;
    const int frames = int(SCRIPT_END * 60);
    for (int f = 0; f < frames; ++f) {
        const float T = float(f) * dt;
        const Script sc = scriptAt(T, f);
        game::Actor& p = sim.player();
        p.anim.weapon = uint8_t(kit.weapon), p.anim.offhand = uint8_t(kit.offhand), p.anim.species = species;
        p.hp = p.maxHp;
        if (sc.resetCooldowns) p.cooldown.fill(0);
        if (game::Actor* e = sim.find(enemy)) {  // the target stays 6 m to the side of the player (4 m while it strikes)
            e->hp = e->maxHp = 1e6f;
            e->attackCooldown = sc.enemyAttacks ? std::min(e->attackCooldown, 0.3f) : 100.0f;
            const float d = sc.enemyAttacks ? 1.6f : 6.0f;
            e->anim.pos = p.anim.pos + Vec3{d, 0, 0};
            e->anim.pos.y = hf.height(e->anim.pos.x, e->anim.pos.z);
            e->anim.velocity = {0, 0};
            if (sc.enemyAttacks) e->anim.yaw = -PI / 2;
        }
        game::PlayerInput in = sc.in;
        in.aim = {0, 1};
        sim.update(dt, in);
        const game::Actor& q = sim.player();
        const game::CharacterState& s = q.anim;
        animator.evaluate(s, sim.ground(), pose, root);
        computeWorld(rig.skel, pose, root, world);
        // world rotations: root facing, then the local chain
        const float visYaw = std::atan2(root.m[8], root.m[10]);  // the drawn facing (may lag the sim's)
        const Quat rootQ = Quat::axisAngle({0, 1, 0}, visYaw);
        for (size_t j = 0; j < J; ++j) wq[j] = (bones[j].parent < 0 ? rootQ : wq[size_t(bones[j].parent)]) * pose.rotation[j];
        if (T < 1.0f) {  // springs settle
            prevQ = wq;
            prevYaw = visYaw;
            continue;
        }
        const std::string where = std::string(sc.phase) + " T=" + std::to_string(T).substr(0, 5);
        // ---- pops and angular velocity
        st.rootYawStep.max(std::abs(std::remainder(visYaw - prevYaw, 2 * PI)), where);
        for (size_t j = 0; j < J; ++j) {
            const float d = qAngle(prevQ[j], wq[j]);
            st.omega.max(d / dt, where + " " + bones[j].name);
            if (havePrev) st.pop.max(dPrev[j] - std::max(dPrev2[j], d), prevWhere + " " + bones[j].name);
            dPrev2[j] = dPrev[j];
            dPrev[j] = d;
        }
        havePrev = true;
        prevWhere = where;
        prevQ = wq;
        prevYaw = visYaw;
        // ---- legs: knee range, planted feet, crossing
        const float sc0 = s.scale;
        for (int side = 0; side < 2; ++side) {
            const float knee = twistAbout(pose.rotation[size_t(rig.shin[size_t(side)])], 0);
            st.kneeBack.max(-knee, where);
            st.kneeMax.max(knee, where);
            const Vec3 ankle{world[size_t(rig.foot[size_t(side)])].m[12], world[size_t(rig.foot[size_t(side)])].m[13],
                             world[size_t(rig.foot[size_t(side)])].m[14]};
            const float above = ankle.y - sim.ground().height(ankle.x, ankle.z);
            const bool down = !s.airborne && above < 0.095f * sc0;
            if (down && !planted[side]) touch[side] = ankle;
            if (down && planted[side] && s.action != game::Action::Dodge && s.action != game::Action::Death)
                st.slide.max(length(Vec2{ankle.x - touch[side].x, ankle.z - touch[side].z}), where + (side ? " rechts" : " links"));
            planted[side] = down;
        }
        {
            const Vec3 aL{world[size_t(rig.foot[0])].m[12], 0, world[size_t(rig.foot[0])].m[14]};
            const Vec3 aR{world[size_t(rig.foot[1])].m[12], 0, world[size_t(rig.foot[1])].m[14]};
            const Vec3 local = rootQ.conjugate().rotate(aL - aR);  // left is +X
            if (!s.airborne && s.action != game::Action::Death) st.footCross.min(local.x / sc0, where);
        }
        // ---- arms: elbow range, wrist, hands in the torso
        for (int side = 0; side < 2; ++side) {
            const float bend = -twistAbout(pose.rotation[size_t(rig.foreArm[size_t(side)])], 0);  // fwd(b) = rx(-b)
            st.elbowBack.max(-bend, where + (side ? " rechts" : " links"));
            st.elbowMax.max(bend, where + (side ? " rechts" : " links"));
            st.wrist.max(rotAngle(pose.rotation[size_t(rig.hand[size_t(side)])]), where + (side ? " rechts" : " links"));
            const Mat4& hm = world[size_t(rig.hand[size_t(side)])];
            const Vec3 hand{hm.m[12], hm.m[13], hm.m[14]};
            const Mat4 &pm = world[size_t(rig.spine)], &nm = world[size_t(rig.neck)];
            const Vec3 a{pm.m[12], pm.m[13], pm.m[14]}, b{nm.m[12], nm.m[13], nm.m[14]};
            const Vec3 ab = b - a;
            const float u = std::clamp(dot(hand - a, ab) / std::max(dot(ab, ab), 1e-6f), 0.0f, 1.0f);
            const float r = length(hand - (a + ab * u));
            if (s.action != game::Action::Death) st.handInTorso.max(0.13f * sc0 - r, where + (side ? " rechts" : " links"));
        }
        // ---- spine / neck twist (yaw against the parent)
        {
            const Quat chestRel = wq[size_t(rig.pelvis)].conjugate() * wq[size_t(rig.chest)];
            const Quat headRel = wq[size_t(rig.chest)].conjugate() * wq[size_t(rig.head)];
            st.spineTwist.max(std::abs(twistAbout(chestRel, 1)), where);
            st.neckTwist.max(std::abs(twistAbout(headRel, 1)), where);
        }
        // ---- two-handed grip: rifle shouldered (springed grip closed)
        if (kit.weapon == game::Weapon::Rifle && s.dyn.grip > 0.99f && s.action != game::Action::Death) {
            const Mat4& rh = world[size_t(rig.hand[1])];
            const Vec3 hr{rh.m[12], rh.m[13], rh.m[14]};
            const Vec3 grip = hr + wq[size_t(rig.hand[1])].rotate({0, 0, game::RIFLE_PROFILE.offGrip * sc0});
            const Mat4& lh = world[size_t(rig.hand[0])];
            st.gripGap.max(length(Vec3{lh.m[12], lh.m[13], lh.m[14]} - grip), where);
        }
        // ---- pelvis bob over a steady run
        if (std::string(sc.phase) == "run" && T > 2.2f) {
            const float y = world[size_t(rig.pelvis)].m[13] - s.pos.y;
            bobLo = std::min(bobLo, y), bobHi = std::max(bobHi, y);
        }
    }
    st.bob.v = bobHi - bobLo;
    st.bob.where = "run";
    return st;
}

void printStats(const char* name, const char* sp, const DiagStats& d, bool detail) {
    std::printf("    %-9s %-9s pop %.3f rad | omega %5.1f rad/s | Fuss rutscht %.3f m | Knie rueckw. %.3f max %.2f | Ellbogen rueckw. %.3f max %.2f |"
                " Rumpf %.2f Hals %.2f Handgelenk %.2f | Griff %.3f m | Hand im Rumpf %.3f m | Fuesse %.3f m | Wippen %.3f m | Drehung %.2f rad/Bild\n",
                name, sp, double(d.pop.v), double(d.omega.v), double(d.slide.v), double(d.kneeBack.v), double(d.kneeMax.v), double(d.elbowBack.v),
                double(d.elbowMax.v), double(d.spineTwist.v), double(d.neckTwist.v), double(d.wrist.v), double(d.gripGap.v), double(d.handInTorso.v),
                double(d.footCross.v), double(d.bob.v), double(d.rootYawStep.v));
    if (!detail) return;
    const std::pair<const char*, const Worst*> rows[] = {
        {"pop", &d.pop}, {"omega", &d.omega}, {"rutschen", &d.slide}, {"knie rueckwaerts", &d.kneeBack}, {"knie max", &d.kneeMax},
        {"ellbogen rueckwaerts", &d.elbowBack}, {"ellbogen max", &d.elbowMax}, {"rumpf", &d.spineTwist}, {"hals", &d.neckTwist},
        {"handgelenk", &d.wrist}, {"griff", &d.gripGap}, {"hand im rumpf", &d.handInTorso}, {"fuesse", &d.footCross}, {"drehung", &d.rootYawStep}};
    for (const auto& [n, w] : rows) std::printf("        %-20s %.3f  %s\n", n, double(w->v), w->where.c_str());
}
}  // namespace

TEST("Animationsdiagnose: alle Klassen durch Lauf, Kampf, Ausweichen, Faehigkeiten (Spruenge, Rutschen, Gelenkgrenzen, Griff)") {
    const bool detail = std::getenv("MM_ANIM_DIAG") != nullptr;
    const game::Species species[] = {game::Species::Human, game::Species::Automaton, game::Species::Ratfolk};
    for (const ClassKit& kit : KITS)
        for (const game::Species sp : species) {
            const DiagStats d = diagnose(kit, sp);
            printStats(kit.name, game::speciesName(sp), d, detail);
        }
}
