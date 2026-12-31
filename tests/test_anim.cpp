// Procedural animation: idle library, weapon profiles, stride relation, pose continuity.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "engine/core/jobs.hpp"
#include "engine/terrain/heightfield.hpp"
#include "game/content/appearance.hpp"
#include "game/content/characters.hpp"
#include "game/content/items.hpp"
#include "game/sim/anim_layers.hpp"
#include "game/sim/character.hpp"
#include "game/sim/clip_anim.hpp"
#include "game/sim/npc_anim.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;

namespace {
constexpr float MAX_PELVIS_STEP = 0.011f;
constexpr float MAX_COMBO_ROT_STEP = 0.06f;
constexpr float MAX_BLOW_ROT_STEP = 0.14f, MAX_BLOW_PELVIS_STEP = 0.03f;
mm::JobSystem& animJobs() {
    static mm::JobSystem jobs(4);
    return jobs;
}
Vec3 translation(const Mat4& m) { return {m.m[12], m.m[13], m.m[14]}; }

/** Hand-joint gap (m) between the hand and the holster's virtual hand at the socket switch (weaponDrawn 0.5). */
struct GripGap {
    float pos = 0;
    bool found = false;
};
GripGap gripGap(const game::CharacterModel& m, game::Weapon w, const mm::Pose* override = nullptr, game::Offhand oh = game::Offhand::None,
               int bone = -1) {
    const auto& rig = game::humanoidRig();
    if (bone < 0) bone = rig.hand[1];
    game::CharacterState s;
    s.weapon = uint8_t(w);
    s.offhand = uint8_t(oh);
    s.weaponDrawn = 0.5f;
    s.seed = 7;
    Heightfield hf;
    hf.seed = 1337;
    game::Ground g{&hf};
    s.pos = {0, hf.height(0, 0), 0};
    for (const game::RigidPart& p : m.rigid)
        if (p.bone == rig.hand[1] && p.stowBone >= 0) s.stowReach = int(p.reach);
    mm::Pose pose;
    Mat4 root;
    game::HumanoidAnimator().evaluate(s, g, pose, root);
    if (override) pose = *override;
    std::vector<Mat4> world;
    computeWorld(m.skel, pose, Mat4{}, world);
    GripGap out;
    for (const game::RigidPart& p : m.rigid) {
        if (p.bone != bone || p.stowBone < 0) continue;
        const Mat4 virtualHand = world[size_t(p.stowBone)] * p.stowLocal * p.local.inverse();
        out.pos = length(translation(virtualHand) - translation(world[size_t(bone)]));
        out.found = true;
        break;
    }
    return out;
}
game::CharacterModel weaponModel(game::Weapon w, game::Offhand oh = game::Offhand::None) {
    game::Appearance a = game::presetAppearance(game::Species::Human, 0);
    a.equipment[game::EQ_WEAPON] = uint8_t(std::max(0, game::findItem(game::EQ_WEAPON, int(w), 0)));
    a.equipment[game::EQ_OFFHAND] = uint8_t(std::max(0, game::findItem(game::EQ_OFFHAND, int(oh), 0)));
    return game::buildCharacter(a, {1, &animJobs()});
}
}  // namespace

// Temporary: fits the grab poses of the profile table (MM_TUNE_GRAB=1 mm_tests).
TEST("Werkzeug: Griffposen an die Holster anpassen (nur mit MM_TUNE_GRAB)") {
    if (!std::getenv("MM_TUNE_GRAB")) return;
    const int only = std::atoi(std::getenv("MM_TUNE_GRAB"));  // 1 = all weapons, else the Weapon id + 1
    for (int w = 1; w < int(game::Weapon::Count); ++w) {
        if (only > 1 && w != only - 1) continue;
        const game::CharacterModel m = weaponModel(game::Weapon(w));
        const auto& prof = game::weaponAnimProfile(uint8_t(w));
        const game::ArmReach orig = prof.grab;
        // through the real evaluate(): the fitted values go straight into the profile table
        auto cost = [&](const float* x) {
            game::overrideGrabPose(uint8_t(w), {x[0], x[1], x[2], x[3], x[4]});
            return gripGap(m, game::Weapon(w)).pos + 0.02f * (std::abs(x[3]) + std::abs(x[4]));
        };
        const float lo[5] = {-1.6f, -1.2f, 0.0f, -1.5f, -0.2f}, hi[5] = {2.7f, 2.4f, 2.6f, 1.7f, 0.7f};  // torso: at most ~70 deg twist, ~40 deg bend
        float best[5] = {0, 0, 0, 0, 0}, bc = 1e9f;
        float x[5];
        for (x[0] = lo[0]; x[0] <= hi[0]; x[0] += 0.2f)
            for (x[1] = lo[1]; x[1] <= hi[1]; x[1] += 0.2f)
                for (x[2] = lo[2]; x[2] <= hi[2]; x[2] += 0.25f)
                    for (x[3] = lo[3]; x[3] <= hi[3]; x[3] += 0.2f)
                        for (x[4] = lo[4]; x[4] <= hi[4]; x[4] += 0.15f) {
                            const float c = cost(x);
                            if (c < bc) bc = c, std::copy(x, x + 5, best);
                        }
        for (float stepSize = 0.1f; stepSize > 0.005f; stepSize *= 0.5f)
            for (int it = 0; it < 40; ++it) {
                bool moved = false;
                for (int k = 0; k < 5; ++k)
                    for (float d : {-stepSize, stepSize}) {
                        float y[5];
                        std::copy(best, best + 5, y);
                        y[k] = std::clamp(y[k] + d, lo[k], hi[k]);
                        const float c = cost(y);
                        if (c < bc) bc = c, std::copy(y, y + 5, best), moved = true;
                    }
                if (!moved) break;
            }
        game::overrideGrabPose(uint8_t(w), orig);
        const float now = gripGap(m, game::Weapon(w)).pos;
        game::overrideGrabPose(uint8_t(w), {best[0], best[1], best[2], best[3], best[4]});
        const float fitted = gripGap(m, game::Weapon(w)).pos;
        game::overrideGrabPose(uint8_t(w), orig);
        std::printf("    %s: jetzt %.3f m -> %.3f m: {%.2ff, %.2ff, %.2ff, %.2ff, %.2ff}\n", prof.name, double(now), double(fitted), double(best[0]), double(best[1]), double(best[2]), double(best[3]),
                    double(best[4]));
    }
}

// Temporary: fits the off-hand grab poses (MM_TUNE_OFFHAND=1 mm_tests): left arm fwd/out/elbow + spine pitch.
TEST("Werkzeug: Nebenhand-Griffposen anpassen (nur mit MM_TUNE_OFFHAND)") {
    if (!std::getenv("MM_TUNE_OFFHAND")) return;
    const auto& rig = game::humanoidRig();
    const std::pair<game::Weapon, game::Offhand> kits[] = {{game::Weapon::Cleaver, game::Offhand::Cleaver}, {game::Weapon::Sabre, game::Offhand::RiotShield},
                                                           {game::Weapon::Sabre, game::Offhand::TowerShield}};
    for (const auto& [wpn, oh] : kits) {
        const game::CharacterModel m = weaponModel(wpn, oh);
        if (std::atoi(std::getenv("MM_TUNE_OFFHAND")) > 1 && int(oh) != std::atoi(std::getenv("MM_TUNE_OFFHAND")) - 1) continue;
        const int bone = oh == game::Offhand::Cleaver ? rig.hand[0] : rig.foreArm[0];  // shields sit on the forearm
        const game::ArmReach orig = game::offhandAnimProfile(uint8_t(oh)).grab;
        auto cost = [&](const float* x) {
            game::overrideOffhandGrab(uint8_t(oh), {x[0], x[1], x[2], 0, x[3]});
            return gripGap(m, wpn, nullptr, oh, bone).pos + 0.02f * std::abs(x[3]);
        };
        const float lo[4] = {-2.0f, -1.2f, 0.0f, -0.2f}, hi[4] = {3.0f, 2.0f, 2.6f, 0.6f};
        float best[4] = {}, bc = 1e9f, x[4];
        for (x[0] = lo[0]; x[0] <= hi[0]; x[0] += 0.15f)
            for (x[1] = lo[1]; x[1] <= hi[1]; x[1] += 0.15f)
                for (x[2] = lo[2]; x[2] <= hi[2]; x[2] += 0.2f)
                    for (x[3] = lo[3]; x[3] <= hi[3]; x[3] += 0.2f) {
                        const float c = cost(x);
                        if (c < bc) bc = c, std::copy(x, x + 4, best);
                    }
        for (float st = 0.08f; st > 0.004f; st *= 0.5f)
            for (int it = 0; it < 40; ++it) {
                bool moved = false;
                for (int k = 0; k < 4; ++k)
                    for (float d : {-st, st}) {
                        float y[4];
                        std::copy(best, best + 4, y);
                        y[k] = std::clamp(y[k] + d, lo[k], hi[k]);
                        const float c = cost(y);
                        if (c < bc) bc = c, std::copy(y, y + 4, best), moved = true;
                    }
                if (!moved) break;
            }
        game::overrideOffhandGrab(uint8_t(oh), orig);
        const float now = gripGap(m, wpn, nullptr, oh, bone).pos;
        game::overrideOffhandGrab(uint8_t(oh), {best[0], best[1], best[2], 0, best[3]});
        const float fitted = gripGap(m, wpn, nullptr, oh, bone).pos;
        game::overrideOffhandGrab(uint8_t(oh), orig);
        std::printf("    %s: jetzt %.3f m -> %.3f m: {%.2ff, %.2ff, %.2ff, 0.0f, %.2ff}\n", game::offhandAnimProfile(uint8_t(oh)).name, double(now),
                    double(fitted), double(best[0]), double(best[1]), double(best[2]), double(best[3]));
    }
}

namespace {
float quatAngle(const Quat& a, const Quat& b) {
    const float d = std::min(1.0f, std::abs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w));
    return 2.0f * std::acos(d);
}
/** Largest joint rotation change (rad) and root offset change (rig m) between two poses. */
void poseDelta(const mm::Pose& a, const mm::Pose& b, float& rot, float& off) {
    rot = 0;
    for (size_t i = 0; i < a.rotation.size(); ++i) rot = std::max(rot, quatAngle(a.rotation[i], b.rotation[i]));
    off = length(a.rootOffset - b.rootOffset);
}
/** Terrain for the animation tests: seed 1337 around a plain with walkable slopes (up to ~13 deg; the origin of
 * that seed is a 45 deg sea-floor flank no one walks on). */
struct AnimWorld {
    Heightfield hf;
    game::Ground ground;
    mm::Vec3 start() const { return {-100, ground.height(-100, 1600), 1600}; }
    AnimWorld() {
        hf.seed = 1337;
        ground.hf = &hf;
    }
};
}  // namespace

TEST("Waffenprofile: eine Zeile je Waffe, Hammer schwer und beidhaendig, Saebel leicht und schnell") {
    CHECK_EQ(game::weaponAnimProfileCount(), int(game::Weapon::Count));
    for (int w = 0; w < int(game::Weapon::Count); ++w) {
        const auto& p = game::weaponAnimProfile(uint8_t(w));
        CHECK(p.name != nullptr);
        CHECK(p.heaviness >= 0 && p.heaviness <= 1);
        CHECK(p.drawTime > 0.1f && p.drawTime < 1.5f);
        if (w > 0) CHECK(p.holster > 0);
    }
    const auto& hammer = game::weaponAnimProfile(uint8_t(game::Weapon::Hammer));
    const auto& sabre = game::weaponAnimProfile(uint8_t(game::Weapon::Sabre));
    CHECK(hammer.heaviness > 0.9f && hammer.twoHanded && hammer.holster == uint8_t(game::StowReach::Back));
    CHECK(sabre.heaviness < 0.2f && !sabre.twoHanded && sabre.holster == uint8_t(game::StowReach::Hip));
    CHECK(hammer.drawTime > sabre.drawTime);                  // a visible heave
    CHECK(&game::weaponAnimProfile(200) == &game::weaponAnimProfile(0));  // unknown ids: unarmed row
    // heavy weapon in hand: longer steps, slower cadence at the same speed
    CHECK(game::actorStepLength(4.2f, 1.0f) > game::actorStepLength(4.2f, 0.0f) * 1.1f);
}

TEST("Waffe ziehen: Hand am Holster beim Griffwechsel (kein Teleport der Waffe)") {
    for (int w = 1; w < int(game::Weapon::Count); ++w) {
        const game::CharacterModel m = weaponModel(game::Weapon(w));
        const GripGap gap = gripGap(m, game::Weapon(w));
        std::printf("    %s: Hand %.3f m vom Holstergriff\n", game::weaponAnimProfile(uint8_t(w)).name, double(gap.pos));
        CHECK(gap.found);
        // the renderer glides the weapon over the last cm (Game::addCharacter); before the fit it was 0.3-0.85 m.
        // Sabre, staff and rifle keep a gap: their sockets sit where a comfortable torso twist cannot reach exactly
        // (the rifle's sling stands 8 cm off the back).
        const bool loose = w == int(game::Weapon::LanternStaff) || w == int(game::Weapon::Sabre) || w == int(game::Weapon::Rifle);
        CHECK(gap.pos < (loose ? 0.17f : 0.1f));
    }
    // off hand: the second cleaver (mirrored lower-back socket) and the tower shield (forearm, from the back)
    const auto& rig = game::humanoidRig();
    const game::CharacterModel dual = weaponModel(game::Weapon::Cleaver, game::Offhand::Cleaver);
    const GripGap left = gripGap(dual, game::Weapon::Cleaver, nullptr, game::Offhand::Cleaver, rig.hand[0]);
    CHECK(left.found);
    CHECK(left.pos < 0.1f);
    std::printf("    Zweitklinge: Hand %.3f m vom Holstergriff\n", double(left.pos));
    for (const game::Offhand oh : {game::Offhand::RiotShield, game::Offhand::TowerShield}) {
        const game::CharacterModel bulwark = weaponModel(game::Weapon::Sabre, oh);
        const GripGap shield = gripGap(bulwark, game::Weapon::Sabre, nullptr, oh, rig.foreArm[0]);
        std::printf("    %s: Unterarm %.3f m vom Holstergriff\n", game::offhandAnimProfile(uint8_t(oh)).name, double(shield.pos));
        CHECK(shield.found);
        CHECK(shield.pos < 0.15f);  // forearm-mounted: the renderer glides the shield onto the arm
    }
}

TEST("Nebenhand-Profile: Schild schwer und oben, Zweitklinge wechselt die Hand, Gewehr bereit") {
    CHECK_EQ(game::offhandAnimProfileCount(), int(game::Offhand::Count));
    const auto& shield = game::offhandAnimProfile(uint8_t(game::Offhand::TowerShield));
    const auto& riot = game::offhandAnimProfile(uint8_t(game::Offhand::RiotShield));
    CHECK(riot.holdInSwing > 0.5f && riot.bulk < shield.bulk);  // the riot shield is the lighter one
    const auto& blade = game::offhandAnimProfile(uint8_t(game::Offhand::Cleaver));
    CHECK(shield.holdInSwing > 0.5f && shield.mainLow && !shield.dual);
    CHECK(blade.dual && blade.holdInSwing == 0.0f);
    CHECK_EQ(game::offhandAnimProfile(200).bulk, 0.0f);  // unknown ids fall back to "none"
    // Bollwerk: a light sabre behind a tower shield counts as heavy
    CHECK(game::loadoutHeaviness(uint8_t(game::Weapon::Sabre), uint8_t(game::Offhand::TowerShield)) >= 0.5f);
    CHECK_EQ(game::loadoutHeaviness(uint8_t(game::Weapon::Sabre), 0), 0.0f);
    CHECK(game::RIFLE_PROFILE.twoHanded && game::RIFLE_PROFILE.rest == game::WeaponRest::Shouldered);
    CHECK(&game::weaponAnimProfile(uint8_t(game::Weapon::Rifle)) == &game::RIFLE_PROFILE);  // the table's rifle row
    CHECK(!game::weaponAnimProfile(uint8_t(game::Weapon::LanternStaff)).twoHanded);  // one hand on the staff, one free

    // dual blades: Attack2 swings the left arm, Attack1 the right; the shield arm barely moves in a swing
    AnimWorld w;
    const game::HumanoidAnimator anim;
    const auto& rig = game::humanoidRig();
    auto armMotion = [&](game::Weapon wpn, game::Offhand oh, game::Action act, int arm) {
        game::CharacterState s;
        s.weapon = uint8_t(wpn), s.offhand = uint8_t(oh), s.weaponDrawn = 1, s.pos = w.start();
        mm::Pose rest, hit;
        Mat4 root;
        const float dt = 1.0f / 120;
        for (int i = 0; i < 120; ++i) game::stepAnimation(s, dt);
        anim.evaluate(s, w.ground, rest, root);
        s.action = act, s.actionTime = 0;
        float most = 0;
        for (float t = 0; t < game::actionDuration(act); t += dt) {
            s.actionTime = t;
            game::stepAnimation(s, dt);
            anim.evaluate(s, w.ground, hit, root);
            most = std::max(most, quatAngle(rest.rotation[size_t(rig.upperArm[size_t(arm)])], hit.rotation[size_t(rig.upperArm[size_t(arm)])]));
        }
        return most;
    };
    CHECK(armMotion(game::Weapon::Cleaver, game::Offhand::Cleaver, game::Action::Attack2, 0) >
          armMotion(game::Weapon::Cleaver, game::Offhand::None, game::Action::Attack2, 0));
    CHECK(armMotion(game::Weapon::Cleaver, game::Offhand::Cleaver, game::Action::Attack1, 1) > 1.0f);
    CHECK(armMotion(game::Weapon::Sabre, game::Offhand::TowerShield, game::Action::Attack1, 0) < 0.35f);
}

TEST("Idle-Varianten: deterministisch, nie zweimal hintereinander, je Figur versetzt") {
    int distinctTotal = 0;
    for (uint32_t seed = 1; seed <= 24; ++seed) {
        const float first = game::idleFirstDelay(seed);
        CHECK(first >= 3.0f && first <= 6.0f);
        CHECK(game::idleVariantAt(seed, first - 0.01f).variant == game::IdleVariant::None);  // nothing straight away
        game::IdleVariant last = game::IdleVariant::None, run = game::IdleVariant::None;
        bool seen[int(game::IdleVariant::Count)] = {};
        int runs = 0;
        for (float c = 0; c < 240.0f; c += 0.05f) {
            const game::IdleSlot a = game::idleVariantAt(seed, c), b = game::idleVariantAt(seed, c);
            CHECK(a.variant == b.variant && a.u == b.u);  // pure function
            if (a.variant == game::IdleVariant::None) continue;
            CHECK(a.u >= 0 && a.u < 1);
            if (a.variant != run) {
                CHECK(a.variant != last);  // the next variant is a different one
                last = a.variant;
                ++runs;
            }
            run = a.variant;
            seen[int(a.variant)] = true;
        }
        int distinct = 0;
        for (bool s : seen) distinct += s;
        CHECK(runs >= 18);  // one every 7..12 s
        CHECK(distinct == int(game::IdleVariant::Count) - 1);
        distinctTotal += distinct;
    }
    CHECK(distinctTotal > 0);
    // actors desync: two seeds do not play the same variant at the same moments
    int same = 0, both = 0;
    for (float c = 0; c < 120.0f; c += 0.1f) {
        const auto a = game::idleVariantAt(11, c), b = game::idleVariantAt(12, c);
        if (a.variant != game::IdleVariant::None && b.variant != game::IdleVariant::None) ++both, same += a.variant == b.variant;
    }
    CHECK(same < both || both == 0);
}

TEST("Idle-Ebene: stetig in der Zeit, Spezies verschieden, Menge nicht im Gleichtakt") {
    for (int sp = 0; sp < int(game::Species::Count); ++sp)
        for (float combat : {0.0f, 1.0f}) {
            game::IdleInput in;
            in.seed = 77;
            in.species = game::Species(sp);
            in.combat = combat;
            const float dt = 1.0f / 240;
            game::IdlePose prev = game::idleLayer(in);
            float worst = 0;
            static_assert(sizeof(game::IdlePose) == 22 * sizeof(float));
            auto maxDiff = [](const game::IdlePose& a, const game::IdlePose& b) {
                return std::max({std::abs(a.spinePitch - b.spinePitch), std::abs(a.spineRoll - b.spineRoll), std::abs(a.chestYaw - b.chestYaw),
                                 std::abs(a.headYaw - b.headYaw), std::abs(a.headPitch - b.headPitch), std::abs(a.headRoll - b.headRoll),
                                 std::abs(a.lFwd - b.lFwd), std::abs(a.lOut - b.lOut), std::abs(a.lElbow - b.lElbow), std::abs(a.rFwd - b.rFwd),
                                 std::abs(a.rOut - b.rOut), std::abs(a.rElbow - b.rElbow), std::abs(a.shoulderDrop - b.shoulderDrop),
                                 std::abs(a.crouch - b.crouch), std::abs(a.hipShift - b.hipShift), std::abs(a.hipRoll - b.hipRoll),
                                 std::abs(a.footFwd[0] - b.footFwd[0]), std::abs(a.footFwd[1] - b.footFwd[1]), std::abs(a.footSide[0] - b.footSide[0]),
                                 std::abs(a.footSide[1] - b.footSide[1]), std::abs(a.footLift[0] - b.footLift[0]), std::abs(a.footLift[1] - b.footLift[1])});
            };
            for (int i = 1; i < 240 * 90; ++i) {
                in.time = in.stillClock = float(i) * dt;
                const game::IdlePose p = game::idleLayer(in);
                worst = std::max(worst, maxDiff(prev, p));
                prev = p;
            }
            CHECK(worst < 0.05f);
        }
    game::IdleInput h, a, r;
    h.time = a.time = r.time = 10.3f;
    a.species = game::Species::Automaton;
    r.species = game::Species::Ratfolk;
    const auto ph = game::idleLayer(h), pa = game::idleLayer(a), pr = game::idleLayer(r);
    CHECK(ph.headYaw != pa.headYaw || ph.headPitch != pa.headPitch);
    CHECK(ph.headPitch != pr.headPitch || ph.headRoll != pr.headRoll);
    CHECK(game::speciesStyle(game::Species::Ratfolk).hunch > 0.15f);
    CHECK(game::speciesStyle(game::Species::Automaton).sway < 0.6f);
    // the crowd: neighbouring NPC seeds breathe and shift weight out of phase
    game::IdleInput n1, n2;
    n1.seed = 1001, n2.seed = 1002;
    n1.time = n2.time = 42.0f;
    const auto q1 = game::idleLayer(n1), q2 = game::idleLayer(n2);
    CHECK(std::abs(q1.hipShift - q2.hipShift) > 1e-4f || std::abs(q1.spinePitch - q2.spinePitch) > 1e-4f);
    // weight 0 (walking): no idle offsets at all
    game::IdleInput w0;
    w0.weight = 0;
    w0.time = 5;
    CHECK_EQ(game::idleLayer(w0).hipShift, 0.0f);
}

namespace {
/** Dash like WorldSim: DODGE_DIST in the DODGE_BURST, speed falling linearly from the peak to DODGE_END_SPEED along
 * dodgeDir (local: x right, y forward), facing kept; afterwards (recovery) the movement input takes over again. */
Vec2 dashVelocity(const game::CharacterState& s) {
    const float tau = std::min(s.actionTime / game::DODGE_BURST, 1.0f);
    const float peak = 2.0f * game::DODGE_DIST / game::DODGE_BURST - game::DODGE_END_SPEED;
    const float v = peak + (game::DODGE_END_SPEED - peak) * tau;
    const float cy = std::cos(s.yaw), sy = std::sin(s.yaw);
    // local right = -X of the facing frame (world: (-cos yaw, sin yaw)), forward = (sin yaw, cos yaw)
    const Vec2 right{-cy, sy}, fwd{sy, cy};
    return (right * s.dodgeDir.x + fwd * s.dodgeDir.y) * v;
}

/** Drives a combatant through every state (idle, run, turn, stop, draw, combo, hit, roll, cast, running swing,
 * jump, stow, long idle) like WorldSim does and reports the largest per-step pose change. */
void scriptedRun(uint8_t weapon, game::Species sp, float dt, float& maxRot, float& maxOff, int& variants) {
    AnimWorld w;
    const game::HumanoidAnimator anim;
    game::CharacterState s;
    s.weapon = weapon;
    s.species = sp;
    s.seed = 99;
    s.scale = 1.05f;
    s.pos = w.start();
    mm::Pose prev, pose;
    Mat4 root;
    maxRot = maxOff = 0;
    variants = 0;
    game::IdleVariant lastV = game::IdleVariant::None;
    const float drawTime = game::weaponAnimProfile(weapon).drawTime;
    const float end = 46.0f;
    bool first = true;
    for (float T = 0; T < end; T += dt) {
        // ---- intent
        float target = 0;
        int draw = 0;  // +1 draw, -1 stow
        if (T >= 3 && T < 6) target = 4.2f;
        if (T >= 4.5f && T < 5.5f) s.yaw += 1.4f * dt;
        if (T >= 7.5f) draw = 1;
        if (T >= 8.5f && T < 8.5f + dt) s.action = game::Action::Attack1, s.actionTime = 0;
        if (T >= 12.0f && T < 12.0f + dt) s.action = game::Action::Hit, s.actionTime = 0, s.hitDir = 0.7f;
        if (T >= 13.0f && T < 13.0f + dt) s.action = game::Action::Dodge, s.actionTime = 0, s.dodgeDir = {-0.6f, -0.8f};
        if (T >= 14.0f && T < 16.0f) target = 1.9f;
        if (T >= 14.5f && T < 14.5f + dt) s.action = game::Action::Cast, s.actionTime = 0;
        if (T >= 16.0f && T < 18.0f) target = 6.6f;
        if (T >= 16.5f && T < 16.5f + dt) s.action = game::Action::Attack1, s.actionTime = 0;  // swing at a sprint
        if (T >= 19.0f && T < 19.0f + dt) s.airborne = true, s.vertVel = 7.0f;
        if (T >= 21.0f) draw = -1;
        // ---- sim
        if (s.action != game::Action::None) {
            s.actionTime += dt;
            const float dur = game::actionDuration(s.action);
            if (s.actionTime >= dur) {
                const game::Action a = s.action;
                s.action = a == game::Action::Attack1 && T < 12 ? game::Action::Attack2
                           : a == game::Action::Attack2          ? game::Action::Attack3
                                                                 : game::Action::None;
                s.actionTime = 0;
            }
        }
        const Vec2 want{std::sin(s.yaw) * target, std::cos(s.yaw) * target};
        if (s.action == game::Action::Dodge && s.actionTime < game::DODGE_BURST) s.velocity = dashVelocity(s);
        else s.velocity = s.velocity + (want - s.velocity) * (1.0f - std::exp(-dt * 10.0f));
        s.pos.x += s.velocity.x * dt, s.pos.z += s.velocity.y * dt;
        const float speed = length(s.velocity);
        if (s.action != game::Action::Dodge) s.walkPhase = std::fmod(s.walkPhase + speed * dt / (2.0f * game::actorStepLength(speed, game::heavyInHand(s))), 1.0f);
        const float gy = w.ground.height(s.pos.x, s.pos.z);
        if (s.airborne) {
            s.pos.y += s.vertVel * dt;
            s.vertVel -= 22.0f * dt;
            if (s.pos.y <= gy && s.vertVel < 0) s.pos.y = gy, s.airborne = false, s.vertVel = 0;
        } else {
            s.pos.y = gy;
        }
        if (draw) s.weaponDrawn = std::clamp(s.weaponDrawn + float(draw) * dt / (s.action != game::Action::None ? 0.2f : drawTime), 0.0f, 1.0f);
        s.time = T;
        game::stepAnimation(s, dt);
        anim.evaluate(s, w.ground, pose, root);
        const game::IdleVariant v = game::idleVariantAt(s.seed, s.dyn.stillClock).variant;
        if (v != game::IdleVariant::None && v != lastV && s.dyn.idleW > 0.9f) ++variants;
        lastV = v;
        if (!first) {
            float r, o;
            poseDelta(prev, pose, r, o);
            if (std::getenv("MM_ANIM_DIAG") && (r > 0.06f || o > MAX_PELVIS_STEP)) {
                int worstJ = 0;
                for (size_t j = 0; j < pose.rotation.size(); ++j)
                    if (quatAngle(prev.rotation[j], pose.rotation[j]) > quatAngle(prev.rotation[size_t(worstJ)], pose.rotation[size_t(worstJ)])) worstJ = int(j);
                std::printf("      T=%.4f r=%.3f o=%.4f joint %s action %d drawn %.3f air %d idleW %.2f\n", double(T), double(r), double(o),
                            game::humanoidRig().skel.bones()[size_t(worstJ)].name.c_str(), int(s.action), double(s.weaponDrawn), int(s.airborne), double(s.dyn.idleW));
            }
            maxRot = std::max(maxRot, r);
            maxOff = std::max(maxOff, o);
        }
        first = false;
        std::swap(prev, pose);
    }
}
}  // namespace

TEST("Animation: keine Spruenge bei Zustandswechseln (Lauf, Combo, Rolle, Sprung, Ziehen, Idle)") {
    const std::pair<game::Weapon, game::Species> cases[] = {
        {game::Weapon::Sabre, game::Species::Human}, {game::Weapon::Hammer, game::Species::Automaton},
        {game::Weapon::Cleaver, game::Species::Ratfolk}, {game::Weapon::LanternStaff, game::Species::Human}};
    for (const auto& [wpn, sp] : cases) {
        float rot, off;
        int variants;
        scriptedRun(uint8_t(wpn), sp, 1.0f / 960, rot, off, variants);
        std::printf("    %s/%s: max %.4f rad, %.4f m je 1/960 s, %d Idle-Varianten\n", game::weaponAnimProfile(uint8_t(wpn)).name,
                    game::speciesName(sp), double(rot), double(off), variants);
        CHECK(rot < 0.06f);   // < 58 rad/s: fast strikes, but no pop
        CHECK(off < MAX_PELVIS_STEP);
        CHECK(variants >= 1);  // the long idle at the end plays variants
    }
}

TEST("Ausweichen: Sprint in acht Richtungen stetig, Uebergang in Lauf und Angriff, Richtung sichtbar") {
    CHECK_EQ(game::actionDuration(game::Action::Dodge), game::DODGE_TIME);  // the pose spans the whole sim dash
    AnimWorld w;
    const game::HumanoidAnimator anim;
    const auto& rig = game::humanoidRig();
    const Vec2 dirs[] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}, {0.7071f, 0.7071f}, {-0.7071f, 0.7071f}, {0.7071f, -0.7071f}, {-0.7071f, -0.7071f}};
    const game::Species species[] = {game::Species::Human, game::Species::Automaton, game::Species::Ratfolk};
    mm::Pose burst[4];  // mid-burst pose of the four main directions (human, sabre)
    int pops = 0;
    for (int di = 0; di < 8; ++di) {
        for (const game::Species sp : species) {
            for (int wpn = 1; wpn <= int(game::Weapon::Hammer); wpn += 2) {  // sabre (light), hammer (heavy)
                game::CharacterState s;
                s.weapon = uint8_t(wpn);
                s.weaponDrawn = 1;
                s.species = sp;
                s.seed = 7;
                s.pos = w.start();
                s.velocity = {0, 4.2f};
                mm::Pose prev, pose;
                Mat4 root;
                float worstR = 0, worstO = 0;
                int dashes = 0;
                const float dt = 1.0f / 960;
                for (int i = 0; i < 960 * 2; ++i) {
                    const float T = float(i) * dt;
                    // dash, a second dash out of its recovery (other direction), then a swing out of that recovery
                    if (i == 480) s.action = game::Action::Dodge, s.actionTime = 0, s.dodgeDir = dirs[di], dashes = 1;
                    if (s.action != game::Action::None) {
                        s.actionTime += dt;
                        if (s.action == game::Action::Dodge && s.actionTime >= game::DODGE_BURST + 0.02f) {
                            if (dashes == 1) s.actionTime = 0, s.dodgeDir = dirs[(di + 3) % 8], dashes = 2;
                            else s.action = game::Action::Attack1, s.actionTime = 0;
                        } else if (s.actionTime >= game::actionDuration(s.action)) {
                            s.action = game::Action::None, s.actionTime = 0;
                        }
                    }
                    if (s.action == game::Action::Dodge && s.actionTime < game::DODGE_BURST) s.velocity = dashVelocity(s);
                    else s.velocity = s.velocity + (Vec2{0, 4.2f} - s.velocity) * (1.0f - std::exp(-dt * 14.0f));
                    s.pos.x += s.velocity.x * dt, s.pos.z += s.velocity.y * dt;
                    s.pos.y = w.ground.height(s.pos.x, s.pos.z);
                    const float speed = length(s.velocity);
                    if (s.action != game::Action::Dodge) s.walkPhase = std::fmod(s.walkPhase + speed * dt / (2.0f * game::actorStepLength(speed, game::heavyInHand(s))), 1.0f);
                    s.time = T;
                    game::stepAnimation(s, dt);
                    anim.evaluate(s, w.ground, pose, root);
                    if (i > 0) {
                        float r, o;
                        poseDelta(prev, pose, r, o);
                        worstR = std::max(worstR, r), worstO = std::max(worstO, o);
                        if (std::getenv("MM_ANIM_DIAG") && (r > 0.06f || o > MAX_PELVIS_STEP)) {
                            int wj = 0;
                            for (size_t j = 0; j < pose.rotation.size(); ++j)
                                if (quatAngle(prev.rotation[j], pose.rotation[j]) > quatAngle(prev.rotation[size_t(wj)], pose.rotation[size_t(wj)])) wj = int(j);
                            std::printf("      dir %d T=%.4f r=%.3f o=%.4f %s action %d at %.3f\n", di, double(T), double(r), double(o),
                                        rig.skel.bones()[size_t(wj)].name.c_str(), int(s.action), double(s.actionTime));
                        }
                    }
                    if (di < 4 && sp == game::Species::Human && wpn == 1 && s.action == game::Action::Dodge &&
                        dashes == 1 && s.actionTime < 0.35f * game::DODGE_TIME)
                        burst[di] = pose;
                    std::swap(prev, pose);
                }
                if (worstR >= 0.06f || worstO >= MAX_PELVIS_STEP)
                    std::printf("    Richtung %d %s %s: %.4f rad, %.4f m je 1/960 s\n", di, game::speciesName(sp),
                                game::weaponAnimProfile(uint8_t(wpn)).name, double(worstR), double(worstO));
                if (worstR >= 0.06f || worstO >= MAX_PELVIS_STEP) ++pops;
            }
        }
    }
    CHECK_EQ(pops, 0);
    // the four dashes read differently: forward pitches the pelvis forward, back leans back, sideways roll opposite
    const size_t pel = size_t(rig.pelvis);
    const Vec3 upF = burst[0].rotation[pel].rotate({0, 1, 0}), upB = burst[1].rotation[pel].rotate({0, 1, 0});
    const Vec3 upR = burst[2].rotation[pel].rotate({0, 1, 0}), upL = burst[3].rotation[pel].rotate({0, 1, 0});
    CHECK(upF.z > upB.z + 0.1f);  // torso tipped forward vs back
    CHECK(upR.x < upL.x - 0.1f);  // dash right (-X): leans right; dash left: leans left
    CHECK(burst[0].rootOffset.y < -0.05f);  // low silhouette
}

TEST("Waffe ziehen und wegstecken: stetig im Lauf, Griffwechsel an der Hand") {
    AnimWorld w;
    const game::HumanoidAnimator anim;
    for (int wpn = 1; wpn < int(game::Weapon::Count); ++wpn) {
        game::CharacterState s;
        s.weapon = uint8_t(wpn);
        s.pos = w.start();
        s.velocity = {0, 4.2f};
        mm::Pose prev, pose;
        Mat4 root;
        float worst = 0;
        const float dt = 1.0f / 960;
        for (int i = 0; i < 960 * 3; ++i) {
            const float T = float(i) * dt;
            s.weaponDrawn = T < 1.5f ? std::min(1.0f, T / 0.6f) : std::max(0.0f, 1.0f - (T - 1.5f) / 0.6f);
            s.pos.z += 4.2f * dt;
            s.pos.y = w.ground.height(s.pos.x, s.pos.z);
            s.walkPhase = std::fmod(s.walkPhase + 4.2f * dt / (2.0f * game::actorStepLength(4.2f, game::heavyInHand(s))), 1.0f);
            s.time = T;
            game::stepAnimation(s, dt);
            anim.evaluate(s, w.ground, pose, root);
            if (i > 0) {
                float r, o;
                poseDelta(prev, pose, r, o);
                worst = std::max(worst, r);
                if (std::getenv("MM_ANIM_DIAG") && r > 0.04f) {
                    int wj = 0;
                    for (size_t j = 0; j < pose.rotation.size(); ++j)
                        if (quatAngle(prev.rotation[j], pose.rotation[j]) > quatAngle(prev.rotation[size_t(wj)], pose.rotation[size_t(wj)])) wj = int(j);
                    std::printf("      waffe %d T=%.4f r=%.3f %s drawn %.3f\n", wpn, double(T), double(r), game::humanoidRig().skel.bones()[size_t(wj)].name.c_str(), double(s.weaponDrawn));
                }
            }
            std::swap(prev, pose);
        }
        CHECK(worst < 0.04f);
    }
}

namespace {
/** Largest horizontal drift (m) of a planted ankle over its stance phases at a steady speed. */
float actorFootSlide(float speed, uint8_t weapon, float scale) {
    AnimWorld w;
    const game::HumanoidAnimator anim;
    const auto& rig = game::humanoidRig();
    game::CharacterState s;
    s.weapon = weapon;
    s.weaponDrawn = 1;
    s.scale = scale;
    s.pos = w.start();
    s.velocity = {0, speed};
    const float dt = 1.0f / 480;
    mm::Pose pose;
    Mat4 root;
    std::vector<Mat4> world;
    float worst = 0;
    Vec3 planted{};
    bool inStance = false;
    for (int i = 0; i < 480 * 4; ++i) {
        s.pos.z += speed * dt;
        s.pos.y = w.ground.height(s.pos.x, s.pos.z);
        s.walkPhase = std::fmod(s.walkPhase + speed * dt / (2.0f * game::actorStepLength(speed, game::heavyInHand(s))), 1.0f);
        s.time = float(i) * dt;
        game::stepAnimation(s, dt);
        if (i < 480) continue;  // springs settle
        anim.evaluate(s, w.ground, pose, root);
        computeWorld(rig.skel, pose, root, world);
        const Vec3 ankle = translation(world[size_t(rig.foot[0])]);
        const float sf = game::actorStanceFraction(speed, game::heavyInHand(s));
        const bool stance = s.walkPhase > 0.08f * sf && s.walkPhase < 0.92f * sf;
        if (stance && !inStance) planted = ankle;
        if (stance) worst = std::max(worst, length(Vec2{ankle.x - planted.x, ankle.z - planted.z}));
        inStance = stance;
    }
    return worst;
}
}  // namespace

TEST("Schrittlaenge passt zur Geschwindigkeit: Standfuss rutscht nicht (Kaempfer und Stadtbewohner)") {
    game::setClipAnimationEnabled(false);
    for (float v : {1.0f, 1.9f, 3.0f, 4.2f, 5.5f, 6.6f, 8.5f})
        for (uint8_t wpn : {uint8_t(game::Weapon::Sabre), uint8_t(game::Weapon::Hammer)}) {
            const float slide = actorFootSlide(v, wpn, wpn == uint8_t(game::Weapon::Hammer) ? 1.1f : 1.0f);
            if (slide >= 0.03f) std::printf("    %.1f m/s, Waffe %d: Fuss rutscht %.3f m\n", double(v), int(wpn), double(slide));
            CHECK(slide < 0.03f);
        }
    game::setClipAnimationEnabled(true);
    // stride grows with speed, cadence too
    CHECK(game::actorStanceTravel(6.6f) > game::actorStanceTravel(1.9f) * 0.75f);
    CHECK(6.6f / game::actorStepLength(6.6f) > 1.9f / game::actorStepLength(1.9f));
    // townsfolk: the sim's npcStepLength, the animator plants with the same value
    AnimWorld w;
    const auto& rig = game::humanoidRig();
    for (float v : {1.0f, 1.4f, 3.0f}) {
        game::NpcPoseInput in;
        in.speed = v;
        in.seed = 5;
        in.ground = &w.ground;
        mm::Pose pose;
        Mat4 root;
        std::vector<Mat4> world;
        float worst = 0, z = 0, phase = 0;
        Vec3 planted{};
        bool inStance = false;
        const float sf = 0.6f + (0.3f - 0.6f) * game::smoothRange(2.2f, 3.6f, v);
        for (int i = 0; i < 480 * 3; ++i) {
            const float dt = 1.0f / 480;
            z += v * dt;
            phase = std::fmod(phase + v * dt / (2.0f * game::npcStepLength(v)), 1.0f);
            in.pos = {0, w.ground.height(0, z), z};
            in.walkPhase = phase;
            in.time = float(i) * dt;
            game::evaluateNpcPose(in, pose, root);
            computeWorld(rig.skel, pose, root, world);
            const Vec3 ankle = translation(world[size_t(rig.foot[0])]);
            const bool stance = phase > 0.08f * sf && phase < 0.92f * sf;
            if (stance && !inStance) planted = ankle;
            if (stance) worst = std::max(worst, length(Vec2{ankle.x - planted.x, ankle.z - planted.z}));
            inStance = stance;
        }
        if (worst >= 0.03f) std::printf("    NPC %.1f m/s: Fuss rutscht %.3f m\n", double(v), double(worst));
        CHECK(worst < 0.03f);
    }
}

TEST("Kurvenlage: in der Linkskurve neigt sich der Koerper nach links, Bremsen schaukelt nach") {
    AnimWorld w;
    const game::HumanoidAnimator anim;
    const auto& rig = game::humanoidRig();
    auto headX = [&](float yawRate) {
        game::CharacterState s;
        s.pos = w.start();
        const float dt = 1.0f / 120;
        for (int i = 0; i < 120; ++i) {
            s.yaw += yawRate * dt;
            s.velocity = Vec2{std::sin(s.yaw), std::cos(s.yaw)} * 4.2f;
            s.pos.x += s.velocity.x * dt, s.pos.z += s.velocity.y * dt;
            s.pos.y = w.ground.height(s.pos.x, s.pos.z);
            s.walkPhase = 0.25f;  // same leg phase in both runs
            game::stepAnimation(s, dt);
        }
        mm::Pose pose;
        Mat4 root;
        anim.evaluate(s, w.ground, pose, root);
        std::vector<Mat4> world;
        computeWorld(rig.skel, pose, Mat4{}, world);  // root space: +X = left
        return translation(world[size_t(rig.head)]).x;
    };
    CHECK(headX(1.5f) > headX(0.0f) + 0.03f);   // yaw increasing = turning left
    CHECK(headX(-1.5f) < headX(0.0f) - 0.03f);
    // braking: leans back, then the spring rocks forward past upright
    game::CharacterState s;
    s.pos = w.start();
    const float dt = 1.0f / 120;
    float minLean = 0, maxAfter = 0;
    for (int i = 0; i < 240; ++i) {
        const float target = i < 120 ? 4.2f : 0.0f;
        s.velocity.y += (target - s.velocity.y) * (1.0f - std::exp(-dt * 10.0f));
        game::stepAnimation(s, dt);
        if (i >= 120) {
            minLean = std::min(minLean, s.dyn.lean.y);
            if (minLean < -0.05f) maxAfter = std::max(maxAfter, s.dyn.lean.y);
        }
    }
    CHECK(minLean < -0.1f);
    CHECK(maxAfter > 0.005f);
}

TEST("Schwere Waffe: tieferer Schwerpunkt im Schlag, breiterer Stand, Schritt nur im Stehen") {
    AnimWorld w;
    const game::HumanoidAnimator anim;
    const auto& rig = game::humanoidRig();
    auto lowest = [&](game::Weapon wpn, float speed, float& leadFoot) {
        game::CharacterState s;
        s.weapon = uint8_t(wpn);
        s.weaponDrawn = 1;
        s.pos = w.start();
        s.velocity = {0, speed};
        s.action = game::Action::Attack1;
        const float dt = 1.0f / 240;
        float low = 1e9f;
        leadFoot = -1e9f;
        mm::Pose pose;
        Mat4 root;
        std::vector<Mat4> world;
        for (float T = 0; T < game::actionDuration(game::Action::Attack1); T += dt) {
            s.actionTime = T;
            s.pos.z += speed * dt;
            s.pos.y = w.ground.height(s.pos.x, s.pos.z);
            s.walkPhase = std::fmod(s.walkPhase + speed * dt / (2.0f * game::actorStepLength(speed, game::heavyInHand(s))), 1.0f);
            game::stepAnimation(s, dt);
            anim.evaluate(s, w.ground, pose, root);
            low = std::min(low, pose.rootOffset.y);
            computeWorld(rig.skel, pose, Mat4{}, world);
            leadFoot = std::max(leadFoot, translation(world[size_t(rig.foot[0])]).z);
        }
        return low;
    };
    float leadHammer, leadSabre, leadRun;
    const float hammer = lowest(game::Weapon::Hammer, 0, leadHammer), sabre = lowest(game::Weapon::Sabre, 0, leadSabre);
    CHECK(hammer < sabre - 0.04f);       // the hammer pulls the body down
    CHECK(leadHammer > 0.15f);           // standing: a step into the swing
    CHECK(leadHammer >= leadSabre);
    lowest(game::Weapon::Hammer, 6.6f, leadRun);
    CHECK(leadRun < 0.75f);              // sprinting: the legs keep their stride (no extra lunge step)
    // combat stance with a heavy weapon is wider than with a sabre
    game::IdleInput a, b;
    a.combat = b.combat = 1;
    b.heavy = 1;
    CHECK(game::idleLayer(b).footSide[0] > game::idleLayer(a).footSide[0]);
    CHECK(game::idleLayer(b).crouch > game::idleLayer(a).crouch);
}

namespace {
/** One class combo as WorldSim chains it: every step of the basic attack (twice), Rifle: six shots, the vent, two
 * shots; then a dash out of the recovery and a stop. Records the pose jumps, the strike frames and the hand
 * positions (rig space) at the wind-up peak and the strike of each step. */
struct ComboRun {
    float worstR = 0, worstO = 0;
    const char* worstMove = "";
    float worstAt = 0;
    int strikesOutside = 0, strikes = 0;
    struct StepShot {
        int step;
        Vec3 handWind[2], handHit[2], handGuard[2], handFollow[2];  // follow: 50 ms after the active window
        float recoil;  // largest joint change in the 50 ms after the shot (rifle)
    };
    std::vector<StepShot> shots;
};
ComboRun classCombo(game::AttackStyle style, game::Weapon wpn, game::Offhand oh, game::Species sp, float speed, int form = game::PLAIN_FORM, bool hurried = false) {
    AnimWorld w;
    const game::HumanoidAnimator anim;
    const auto& rig = game::humanoidRig();
    const game::BasicAttack& ba = game::basicAttack(style, form);
    std::vector<int> steps;
    if (style == game::AttackStyle::Rifle && ba.lastBeforeCooling()) steps = {0, 0, game::RIFLE_LAST_SHOT, game::RIFLE_VENT, 0, 0, game::RIFLE_LAST_SHOT};
    else if (style == game::AttackStyle::Rifle) steps = {0, 0, 0, 0, 0, 0, 1, 0, 0};
    else for (int rep = 0; rep < 2; ++rep) for (int k = 0; k < ba.steps; ++k) steps.push_back(k);
    game::CharacterState s;
    s.weapon = uint8_t(wpn);
    s.offhand = uint8_t(oh);
    s.species = sp;
    s.seed = 5;
    s.weaponDrawn = 1;
    s.pos = w.start();
    s.velocity = {0, speed};
    ComboRun out;
    mm::Pose prev, pose, afterShot;
    Mat4 root;
    std::vector<Mat4> world;
    const float dt = 1.0f / 960;
    size_t next = 0;
    bool dashed = false, struck = false, winded = false, followed = false;
    ComboRun::StepShot cur{};
    float shotAt = -1;
    auto hands = [&](Vec3* h) {
        computeWorld(rig.skel, pose, Mat4{}, world);
        for (int i = 0; i < 2; ++i) h[i] = translation(world[size_t(rig.hand[size_t(i)])]);
    };
    auto start = [&](int step) {
        s.action = step == 0 ? game::Action::Attack1 : step == 1 ? game::Action::Attack2 : game::Action::Attack3;
        s.attackStyle = style;
        s.attackForm = uint8_t(form);
        s.attackStep = uint8_t(step);
        s.actionTime = 0;
        cur = {};
        cur.step = step;
        struck = winded = followed = false;
        const float hit = game::animStrikeTime(s);
        const game::AttackStep& st = ba.step[size_t(step)];
        if (st.active > 0) {
            ++out.strikes;
            if (hit < st.windup || hit >= st.windup + st.active) ++out.strikesOutside;
        }
    };
    for (int i = 0; i < 960 * 9; ++i) {
        const float T = float(i) * dt;
        if (i == 480) start(steps[next++]);
        if (s.action != game::Action::None) {
            s.actionTime += dt;
            const game::AttackStep& running = ba.step[size_t(s.attackStep)];
            const float over = hurried && !ba.projectile ? running.windup + running.active + 0.5f * running.recovery : game::animActionLength(s);
            if (s.action != game::Action::Dodge && s.actionTime >= over) {
                out.shots.push_back(cur);
                if (next < steps.size()) start(steps[next++]);
                else s.action = game::Action::Dodge, s.actionTime = 0, s.dodgeDir = {0.7071f, -0.7071f}, dashed = true;
            } else if (s.action == game::Action::Dodge && s.actionTime >= game::DODGE_TIME) {
                s.action = game::Action::None, s.actionTime = 0;
            }
        }
        const float want = dashed && s.action == game::Action::None ? 0.0f : speed;
        if (s.action == game::Action::Dodge && s.actionTime < game::DODGE_BURST) s.velocity = dashVelocity(s);
        else s.velocity = s.velocity + (Vec2{0, want} - s.velocity) * (1.0f - std::exp(-dt * 10.0f));
        s.pos.x += s.velocity.x * dt, s.pos.z += s.velocity.y * dt;
        s.pos.y = w.ground.height(s.pos.x, s.pos.z);
        const float v = length(s.velocity);
        if (s.action != game::Action::Dodge) s.walkPhase = std::fmod(s.walkPhase + v * dt / (2.0f * game::actorStepLength(v, game::heavyInHand(s))), 1.0f);
        s.time = T;
        game::stepAnimation(s, dt);
        anim.evaluate(s, w.ground, pose, root);
        if (s.action != game::Action::None && s.action != game::Action::Dodge) {
            const game::AttackStep& st = ba.step[size_t(s.attackStep)];
            if (s.actionTime < dt * 1.5f) hands(cur.handGuard);
            if (!winded && s.actionTime >= st.windup) hands(cur.handWind), winded = true;
            if (!followed && s.actionTime >= st.windup + st.active + 0.05f) hands(cur.handFollow), followed = true;
            if (!struck && s.actionTime >= game::animStrikeTime(s)) hands(cur.handHit), struck = true, shotAt = s.actionTime, afterShot = pose;
            if (struck && s.actionTime - shotAt < 0.05f) {
                float r, o;
                poseDelta(afterShot, pose, r, o);
                cur.recoil = std::max(cur.recoil, r);
            }
        }
        if (i > 0) {
            float r, o;
            poseDelta(prev, pose, r, o);
            if (std::getenv("MM_ANIM_DIAG") && (r > 0.06f || o > MAX_PELVIS_STEP)) {
                int wj = 0;
                for (size_t j = 0; j < pose.rotation.size(); ++j)
                    if (quatAngle(prev.rotation[j], pose.rotation[j]) > quatAngle(prev.rotation[size_t(wj)], pose.rotation[size_t(wj)])) wj = int(j);
                std::printf("      style %d T=%.4f r=%.3f o=%.4f %s action %d step %d at %.3f\n", int(style), double(T), double(r), double(o),
                            rig.skel.bones()[size_t(wj)].name.c_str(), int(s.action), int(s.attackStep), double(s.actionTime));
            }
            if (r > out.worstR) out.worstMove = s.action == game::Action::Dodge ? "Ausweichen" : game::attackMoveName(ba.step[size_t(s.attackStep)].move), out.worstAt = s.actionTime;
            out.worstR = std::max(out.worstR, r), out.worstO = std::max(out.worstO, o);
        }
        std::swap(prev, pose);
    }
    return out;
}
}  // namespace

namespace {
struct ArmedStyle {
    game::AttackStyle style;
    game::Weapon weapon;
    game::Offhand offhand;
};
void checkEveryForm(const ArmedStyle& armed) {
    int tooFast = 0, outside = 0;
    for (int form = 0; form < game::ATTACK_FORMS; ++form)
        for (const float speed : {0.0f, 6.6f}) {
            const ComboRun run = classCombo(armed.style, armed.weapon, armed.offhand, game::Species::Human, speed, form, true);
            std::printf("    %s %.1f m/s: max %.4f rad (%s bei %.3f s), %.4f m je 1/960 s\n", game::basicAttack(armed.style, form).name.c_str(), double(speed), double(run.worstR), run.worstMove, double(run.worstAt), double(run.worstO));
            tooFast += run.worstR < MAX_BLOW_ROT_STEP && run.worstO < MAX_BLOW_PELVIS_STEP ? 0 : 1, outside += run.strikesOutside;
        }
    CHECK_EQ(tooFast, 0);
    CHECK_EQ(outside, 0);
}
}  // namespace

TEST("Klassen-Angriffe: jede Pfadform des Bollwerks laeuft stetig, auch frueh verkettet") { checkEveryForm({game::AttackStyle::SabreShield, game::Weapon::Sabre, game::Offhand::TowerShield}); }
TEST("Klassen-Angriffe: jede Pfadform des Feldschers laeuft stetig, auch frueh verkettet") { checkEveryForm({game::AttackStyle::LanternStaff, game::Weapon::LanternStaff, game::Offhand::None}); }
TEST("Klassen-Angriffe: jede Pfadform der Klinge laeuft stetig, auch frueh verkettet") { checkEveryForm({game::AttackStyle::DualCleaver, game::Weapon::Cleaver, game::Offhand::Cleaver}); }
TEST("Klassen-Angriffe: jede Pfadform des Schuetzen laeuft stetig") { checkEveryForm({game::AttackStyle::Rifle, game::Weapon::Rifle, game::Offhand::None}); }
TEST("Klassen-Angriffe: jede Pfadform des Ronins laeuft stetig, auch frueh verkettet") { checkEveryForm({game::AttackStyle::GreatKatana, game::Weapon::GreatKatana, game::Offhand::None}); }

TEST("Klassen-Angriffe: ganze Combos stetig im Stand und im Lauf, Treffer im aktiven Fenster") {
    struct Case {
        game::AttackStyle style;
        game::Weapon wpn;
        game::Offhand oh;
        const char* name;
    };
    const Case cases[] = {{game::AttackStyle::SabreShield, game::Weapon::Sabre, game::Offhand::TowerShield, "Bollwerk"},
                          {game::AttackStyle::LanternStaff, game::Weapon::LanternStaff, game::Offhand::None, "Feldscher"},
                          {game::AttackStyle::DualCleaver, game::Weapon::Cleaver, game::Offhand::Cleaver, "Klinge"},
                          {game::AttackStyle::Rifle, game::Weapon::Rifle, game::Offhand::None, "Schuetze"},
                          {game::AttackStyle::GreatKatana, game::Weapon::GreatKatana, game::Offhand::None, "Ronin"},
                          {game::AttackStyle::Sword, game::Weapon::Cleaver, game::Offhand::Cleaver, "Schwert (Doppelklinge)"}};
    const game::Species species[] = {game::Species::Human, game::Species::Automaton, game::Species::Ratfolk};
    for (const Case& c : cases) {
        for (const float speed : {0.0f, 4.2f, 6.6f}) {
            const game::Species sp = species[size_t(speed / 3.0f)];
            const ComboRun run = classCombo(c.style, c.wpn, c.oh, sp, speed);
            std::printf("    %s %s %.1f m/s: max %.4f rad, %.4f m je 1/960 s, %d/%d Treffer im Fenster\n", c.name, game::speciesName(sp),
                        double(speed), double(run.worstR), double(run.worstO), run.strikes - run.strikesOutside, run.strikes);
            const bool figured = c.style != game::AttackStyle::Sword;
            CHECK(run.worstR < (figured ? MAX_BLOW_ROT_STEP : MAX_COMBO_ROT_STEP));
            CHECK(run.worstO < (figured ? MAX_BLOW_PELVIS_STEP : MAX_PELVIS_STEP));
            CHECK_EQ(run.strikesOutside, 0);
            CHECK(run.strikes > 0);
            if (speed > 0) continue;
            // the strikes read: shield bash drives the shield (left hand) forward, the thrust reaches far ahead,
            // the cleavers alternate hands and cross high for the finisher, the rifle kicks on every shot
            for (size_t n = 0; n < run.shots.size(); ++n) {
                const auto& sh = run.shots[n];
                if (c.style == game::AttackStyle::SabreShield && sh.step == 2) CHECK(sh.handHit[0].z > sh.handWind[0].z + 0.06f);
                if (c.style == game::AttackStyle::LanternStaff && sh.step == 1) CHECK(sh.handHit[1].z > sh.handWind[1].z + 0.12f);
                if (c.style == game::AttackStyle::DualCleaver && sh.step < 3) {
                    const int swingHand = sh.step == 1 ? 1 : 0;  // left, right, left
                    CHECK(sh.handHit[swingHand].z > sh.handWind[swingHand].z + 0.06f);
                }
                if (c.style == game::AttackStyle::DualCleaver && sh.step == 3) {
                    const float spreadWind = sh.handWind[0].x - sh.handWind[1].x;
                    const float spreadFollow = sh.handFollow[0].x - sh.handFollow[1].x;
                    CHECK(sh.handWind[0].y > 1.5f && sh.handWind[1].y > 1.5f && spreadWind < 0.15f);  // crossed over the head
                    CHECK(spreadFollow > spreadWind + 0.6f);                                          // wide apart after it
                    CHECK(sh.handHit[0].y < sh.handWind[0].y - 0.2f);
                }
                if (c.style == game::AttackStyle::Rifle && sh.step == 0 && std::getenv("MM_ANIM_DIAG"))
                    std::printf("      schuss: rueckstoss %.3f griff %.3f rechte hand y %.2f z %.2f\n", double(sh.recoil), double(length(sh.handHit[0] - sh.handHit[1])), double(sh.handHit[1].y), double(sh.handHit[1].z));
                if (c.style == game::AttackStyle::Rifle && sh.step == 0 && n > 0 && run.shots[n - 1].step == 0) {  // shouldered
                    CHECK(sh.recoil > 0.05f);  // visible kick
                    CHECK(length(sh.handHit[0] - sh.handHit[1]) < 0.5f);  // off hand on the fore-end
                    CHECK(sh.handHit[1].y > 1.05f);  // shouldered, not at the hip
                }
            }
        }
    }
}

TEST("Dampfantrieb: Druck steigt im Ausholen, Kolben schlaegt beim Treffer aus und faehrt zurueck") {
    game::CharacterState s;
    s.weapon = uint8_t(game::Weapon::Cleaver);
    s.offhand = uint8_t(game::Offhand::Cleaver);
    s.weaponDrawn = 1;
    s.action = game::Action::Attack2;
    s.attackStyle = game::AttackStyle::DualCleaver;
    s.attackStep = 1;  // the right hand's chop
    const float dur = game::animActionLength(s), hit = game::animStrikeTime(s);
    CHECK(hit > 0 && hit < dur);
    s.actionTime = 0;
    const float idle = game::weaponSteam(s, false).pressure;
    s.actionTime = hit * 0.8f;
    game::SteamDrive d = game::weaponSteam(s, false);
    CHECK(d.pressure > idle + 0.3f);
    CHECK(d.piston < 0.2f);
    CHECK_EQ(d.sinceHit, -1.0f);
    CHECK_EQ(game::weaponSteam(s, true).sinceHit, -1.0f);  // the left cleaver waits for its own chop
    s.actionTime = hit + 0.04f;
    d = game::weaponSteam(s, false);
    CHECK(d.piston > 0.9f);
    CHECK_NEAR(d.sinceHit, 0.04f, 1e-3f);
    CHECK(d.spin > 0.3f && d.spin <= 1.0f);
    s.actionTime = dur;
    d = game::weaponSteam(s, false);
    CHECK(d.piston < 0.02f);
    CHECK_NEAR(d.spin, 1.0f, 1e-4f);  // whole turns: back to the rest angle
    // cross finisher: both blades fire; stowed weapons are cold
    s.attackStep = 3;
    s.actionTime = game::animStrikeTime(s) + 0.05f;
    CHECK(game::weaponSteam(s, false).piston > 0.9f && game::weaponSteam(s, true).piston > 0.9f);
    s.weaponDrawn = 0;
    CHECK_EQ(game::weaponSteam(s, false).pressure, 0.0f);
}

TEST("Tod: der Schlag wirft den Koerper weg, er schlaegt hart auf und bleibt liegen") {
    const game::HumanoidRig& rig = game::humanoidRig();
    Heightfield hf;
    hf.seed = 1337;
    const game::Ground g{&hf};
    auto pelvisAt = [&](float hitDir, float u, Mat4& pelvis) {
        game::CharacterState s;
        s.pos = {0, hf.height(0, 0), 0};
        s.action = game::Action::Death;
        s.hitDir = hitDir;
        s.actionTime = u * game::actionDuration(game::Action::Death);
        mm::Pose pose;
        Mat4 root;
        game::HumanoidAnimator().evaluate(s, g, pose, root);
        std::vector<Mat4> world;
        computeWorld(rig.skel, pose, Mat4{}, world);
        pelvis = world[size_t(rig.pelvis)];
        return translation(world[size_t(rig.pelvis)]);
    };
    Mat4 m;
    const Vec3 stand = pelvisAt(0, 0, m);
    const Vec3 early = pelvisAt(0, 0.2f, m);
    const Vec3 down = pelvisAt(0, game::DEATH_IMPACT, m);
    const Vec3 end = pelvisAt(0, 1, m);
    CHECK(stand.y - early.y < 0.4f);  // still going down when the impact comes
    CHECK(stand.y - down.y > 0.6f);   // on the ground at the impact
    CHECK(std::abs(end.y - down.y) < 0.05f);  // and stays there after the bounce
    CHECK(down.z < stand.z - 0.2f);  // struck from the front: thrown backwards
    // struck from behind: pitched forwards onto the face (the pelvis turns the other way)
    Mat4 back, front;
    pelvisAt(0, 1, back);
    pelvisAt(PI, 1, front);
    const Vec3 upBack = back.transformDir({0, 1, 0}), upFront = front.transformDir({0, 1, 0});
    CHECK(upBack.z < -0.7f);
    CHECK(upFront.z > 0.7f);
}

TEST("Turnaround-Pose hebt beide Arme symmetrisch, der Rest bleibt in der Bindepose") {
    const auto& rig = game::humanoidRig();
    std::vector<Mat4> bind, raised;
    computeWorld(rig.skel, game::characterBindRotations(), Mat4{}, bind);
    computeWorld(rig.skel, game::characterTurnaroundPose(0.75f), Mat4{}, raised);
    for (int s = 0; s < 2; ++s) {
        const Vec3 handBind = translation(bind[size_t(rig.hand[size_t(s)])]);
        const Vec3 handRaised = translation(raised[size_t(rig.hand[size_t(s)])]);
        CHECK(handRaised.y > handBind.y + 0.05f);
        CHECK(std::abs(handRaised.x) > std::abs(handBind.x));
    }
    const Vec3 left = translation(raised[size_t(rig.hand[0])]), right = translation(raised[size_t(rig.hand[1])]);
    CHECK_NEAR(left.x, -right.x, 1e-4f);
    CHECK_NEAR(left.y, right.y, 1e-4f);
    for (int f = 0; f < 2; ++f) CHECK_NEAR(length(translation(raised[size_t(rig.foot[size_t(f)])]) - translation(bind[size_t(rig.foot[size_t(f)])])), 0.0f, 1e-5f);
}

TEST("Ragdoll: Tod startet aus der Pose, bleibt ueber dem Boden, deterministisch und kommt zur Ruhe") {
    AnimWorld w;
    const game::HumanoidAnimator anim;
    const auto runDeath = [&](float hitDir, std::vector<Vec3>& endJoints, float& minClearance, float& settleSpeed) {
        game::CharacterState s;
        s.pos = w.start();
        s.velocity = {0, 3.2f};
        s.weaponDrawn = 1.0f;
        const float dt = 1.0f / 60.0f;
        for (int i = 0; i < 15; ++i) {
            s.time += dt;
            game::stepAnimation(s, dt, &w.ground);
        }
        game::applyHitImpulse(s, hitDir, 1.2f);
        s.action = game::Action::Death;
        s.actionTime = 0.0f;
        s.hitDir = hitDir;
        minClearance = 1e9f;
        const float cy = std::cos(s.yaw), sy = std::sin(s.yaw);
        for (int i = 0; i < 95; ++i) {
            s.time += dt;
            s.actionTime = std::min(s.actionTime + dt, game::actionDuration(game::Action::Death));
            game::stepAnimation(s, dt, &w.ground);
            CHECK(s.dyn.ragdollActive);
            for (int n = 0; n < game::AnimDynamics::RAGDOLL_NODES; ++n) {
                const Vec3 p = s.dyn.ragdollPos[size_t(n)];
                const float wx = s.pos.x + (p.x * cy + p.z * sy) * s.scale;
                const float wz = s.pos.z + (-p.x * sy + p.z * cy) * s.scale;
                const float worldY = s.pos.y + p.y * s.scale;
                minClearance = std::min(minClearance, worldY - w.ground.height(wx, wz));
            }
        }
        settleSpeed = 0.0f;
        for (int n = 0; n < game::AnimDynamics::RAGDOLL_NODES; ++n)
            settleSpeed = std::max(settleSpeed, length(s.dyn.ragdollPos[size_t(n)] - s.dyn.ragdollPrev[size_t(n)]) * 120.0f);
        mm::Pose pose;
        Mat4 root;
        anim.evaluate(s, w.ground, pose, root);
        std::vector<Mat4> world;
        computeWorld(game::humanoidRig().skel, pose, Mat4{}, world);
        endJoints.clear();
        for (const Mat4& m : world) endJoints.push_back(translation(m));
        s.action = game::Action::None;
        game::stepAnimation(s, dt, &w.ground);
        CHECK(!s.dyn.ragdollActive);
        return s.dyn.ragdollPos[0];
    };
    std::vector<Vec3> jointsA, jointsB, jointsRear;
    float clearA = 0, clearB = 0, clearRear = 0, speedA = 0, speedB = 0, speedRear = 0;
    const Vec3 pelvisFront = runDeath(0.0f, jointsA, clearA, speedA);
    runDeath(0.0f, jointsB, clearB, speedB);
    const Vec3 pelvisRear = runDeath(PI, jointsRear, clearRear, speedRear);
    CHECK(clearA >= 0.0f);
    CHECK(clearRear >= 0.0f);
    CHECK(speedA < 0.25f);
    CHECK(pelvisFront.y < 0.45f);
    CHECK(pelvisFront.z < pelvisRear.z - 0.3f);
    CHECK_EQ(jointsA.size(), jointsB.size());
    for (size_t i = 0; i < jointsA.size(); ++i) CHECK_NEAR(length(jointsA[i] - jointsB[i]), 0.0f, 1e-5f);
}

TEST("Animation: fluessiges Kurvenlegen, Becken-Oberkoerper-Entkopplung und Schwung-Haltung stetig") {
    AnimWorld w;
    const game::HumanoidAnimator anim;
    const auto& rig = game::humanoidRig();
    game::CharacterState s;
    s.weapon = uint8_t(game::Weapon::Sabre);
    s.weaponDrawn = 1.0f;
    s.pos = w.start();
    const float dt = 1.0f / 960;
    mm::Pose prev, pose;
    Mat4 root;
    float worstR = 0.0f, worstO = 0.0f;
    float turnBankRoll = 0.0f, turnHeadRoll = 0.0f, diagPelvisYaw = 0.0f, diagChestYaw = 0.0f;
    for (int i = 0; i < 960 * 3; ++i) {
        const float T = float(i) * dt;
        s.momentum = std::clamp(T / 0.8f, 0.0f, 1.0f);
        if (T < 1.0f) {
            s.yaw += 2.2f * dt;
            s.velocity = {std::sin(s.yaw) * 5.8f, std::cos(s.yaw) * 5.8f};
        } else {
            const float blend = std::clamp((T - 1.0f) / 0.25f, 0.0f, 1.0f);
            const float travelAngle = s.yaw + blend * (mm::PI * 0.25f);
            s.velocity = {std::sin(travelAngle) * 5.6f, std::cos(travelAngle) * 5.6f};
        }
        s.pos.x += s.velocity.x * dt;
        s.pos.z += s.velocity.y * dt;
        s.pos.y = w.ground.height(s.pos.x, s.pos.z);
        const float spd = length(s.velocity);
        s.walkPhase = std::fmod(s.walkPhase + spd * dt / (2.0f * game::actorStepLength(spd, 0.0f)), 1.0f);
        s.time = T;
        game::stepAnimation(s, dt, &w.ground);
        anim.evaluate(s, w.ground, pose, root);
        if (i > 0) {
            float r, o;
            poseDelta(prev, pose, r, o);
            worstR = std::max(worstR, r);
            worstO = std::max(worstO, o);
        }
        if (std::abs(T - 0.7f) < dt * 0.6f) {
            const Vec3 up = pose.rotation[size_t(rig.pelvis)].rotate({0, 1, 0});
            std::vector<Mat4> world;
            computeWorld(rig.skel, pose, Mat4{}, world);
            turnBankRoll = up.x;
            turnHeadRoll = world[size_t(rig.head)].transformDir({0, 1, 0}).x;
        }
        if (std::abs(T - 2.4f) < dt * 0.6f) {
            diagPelvisYaw = s.dyn.pelvisTwist;
            const Vec3 chFwd = pose.rotation[size_t(rig.chest)].rotate({0, 0, 1});
            diagChestYaw = std::atan2(chFwd.x, chFwd.z);
        }
        std::swap(prev, pose);
    }
    CHECK(worstR < 0.06f);
    CHECK(worstO < MAX_PELVIS_STEP);
    CHECK(std::abs(turnBankRoll) > 0.03f);
    CHECK(std::abs(turnHeadRoll) < std::abs(turnBankRoll) * 0.85f);
    CHECK(diagPelvisYaw > 0.08f);
    CHECK(std::abs(diagChestYaw) < std::abs(diagPelvisYaw));
}

TEST("Schuetze: Zielfernrohr liegt bei gezielten Schuessen am Auge und hoeher als beim Hueftfaecher") {
    Heightfield hf;
    hf.seed = 1337;
    const game::Ground ground{&hf};
    const game::HumanoidAnimator anim;
    const auto& rig = game::humanoidRig();
    auto evalAt = [&](game::Action action, game::AbilityId ability, float at) {
        game::CharacterState s;
        s.pos = {0, ground.height(0, 0), 0};
        s.weapon = uint8_t(game::Weapon::Rifle);
        s.weaponDrawn = 1.0f;
        s.attackStyle = game::AttackStyle::Rifle;
        s.attackStep = 0;
        s.action = action;
        s.ability = ability;
        s.actionTime = at;
        Pose pose;
        Mat4 root;
        anim.evaluate(s, ground, pose, root);
        std::vector<Mat4> world;
        computeWorld(rig.skel, pose, root, world);
        const Mat4& hand = world[size_t(rig.hand[1])];
        const Mat4& head = world[size_t(rig.head)];
        const Vec3 ocular = hand.transformPoint({0.0f, 0.074f, -0.11f});
        const Vec3 eye = head.transformPoint({-0.03f, 0.08f, 0.08f});
        const float headRollX = head.transformDir({0.0f, 1.0f, 0.0f}).x;
        return std::tuple<Vec3, Vec3, float>{ocular, eye, headRollX};
    };

    const auto [scopeOc, scopeEye, scopeRoll] = evalAt(game::Action::Skill, game::AbilityId::AetherPulse, game::abilityDef(game::AbilityId::AetherPulse).impact);
    const auto [shotOc, shotEye, shotRoll] = evalAt(game::Action::Attack1, game::AbilityId::None, 0.05f);
    const auto [hipOc, hipEye, hipRoll] = evalAt(game::Action::Skill, game::AbilityId::PowderMine, 0.18f);

    CHECK(length(scopeOc - scopeEye) < 0.08f);
    CHECK(length(shotOc - shotEye) < 0.08f);
    CHECK((shotEye.y - shotOc.y) < (hipEye.y - hipOc.y) - 0.12f);
    CHECK(scopeRoll < -0.1f);
    CHECK(shotRoll < -0.1f);
    CHECK(std::abs(hipRoll) < 0.05f);
}

TEST("Idle-Ebene: vier Klassen zeigen mit gezogener Waffe eigene Kampfhaltungen") {
    Heightfield hf;
    hf.seed = 1337;
    const game::Ground ground{&hf};
    const game::HumanoidAnimator anim;
    const auto& rig = game::humanoidRig();
    struct Loadout {
        game::Weapon weapon;
        game::Offhand offhand;
        game::AttackStyle style;
    };
    const Loadout loadouts[4] = {
        {game::Weapon::Sabre, game::Offhand::TowerShield, game::AttackStyle::SabreShield},
        {game::Weapon::LanternStaff, game::Offhand::None, game::AttackStyle::LanternStaff},
        {game::Weapon::Cleaver, game::Offhand::Cleaver, game::AttackStyle::DualCleaver},
        {game::Weapon::Rifle, game::Offhand::None, game::AttackStyle::Rifle},
    };
    std::array<Pose, 4> poses;
    for (int i = 0; i < 4; ++i) {
        game::CharacterState s;
        s.pos = {0, ground.height(0, 0), 0};
        s.seed = 42;
        s.time = 2.5f;
        s.weapon = uint8_t(loadouts[i].weapon);
        s.offhand = uint8_t(loadouts[i].offhand);
        s.attackStyle = loadouts[i].style;
        s.weaponDrawn = 1.0f;
        Mat4 root;
        anim.evaluate(s, ground, poses[size_t(i)], root);
    }
    for (int i = 0; i < 4; ++i)
        for (int j = i + 1; j < 4; ++j) {
            float rotDiff = 0.0f, offDiff = 0.0f;
            poseDelta(poses[size_t(i)], poses[size_t(j)], rotDiff, offDiff);
            CHECK(rotDiff > 0.12f || offDiff > 0.02f);
        }
    CHECK(rig.chest >= 0);
}


