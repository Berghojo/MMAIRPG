#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include "game/sim/ability_library.hpp"
#include "game/sim/move_poses.hpp"
#include "game/sim/training_arena.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;
using namespace game;

namespace {
constexpr float FRAME = 1.0f / 60;
constexpr ClassId CLASSES[] = {ClassId::Bollwerk, ClassId::Feldscher, ClassId::Klinge, ClassId::Schuetze, ClassId::Ronin};

const Heightfield& level() {
    static const Heightfield ground = levelTrainingGround();
    return ground;
}

struct Runner {
    std::unique_ptr<WorldSim> sim = std::make_unique<WorldSim>(level(), 1, [](float, float, float, std::vector<Collider>&) {});
    int form;
    int evolved = 0;

    Runner(ClassId cls, int wornForm) : form(wornForm) {
        sim->enemyGroupsTarget = 0;
        sim->spawnPlayer("P", {0, 0}, cls);
        hero().anim.yaw = 0;
    }
    Actor& hero() { return sim->player(); }
    void step(const PlayerInput& in) {
        hero().anim.attackForm = uint8_t(form);
        sim->update(FRAME, in);
        for (const CombatEvent& e : sim->events()) evolved += e.type == CombatEvent::Evolved && e.skill == BASIC_SLOT && e.attacker == hero().id ? 1 : 0;
    }
};

struct Leap {
    float metres = 0, seconds = 0, energy = 0;
    int evolved = 0;
};

Leap leapOf(ClassId cls, int form) {
    Runner run(cls, form);
    PlayerInput press;
    press.dodge = true, press.move = {0, 1};
    const Vec3 start = run.hero().anim.pos;
    const float full = run.hero().energy;
    run.step(press);
    Leap leap;
    leap.energy = full - run.hero().energy;
    for (int i = 0; i < 60 && inDodgeBurst(run.hero().anim); ++i) leap.seconds += FRAME, run.step({});
    leap.metres = length(run.hero().anim.pos - start);
    for (int i = 0; i < 36; ++i) run.step({});
    leap.evolved = run.evolved;
    return leap;
}

const MoveForm& formOf(ClassId cls, int form) { return abilityLibrary().moves[size_t(cls)][size_t(form)]; }

bool sameDodge(const DodgeForm& a, const DodgeForm& b) {
    return a.name == b.name || (a.move == b.move && a.distance == b.distance && a.burst == b.burst && a.carrier == AbilityId::None && b.carrier == AbilityId::None);
}

bool sameFlight(const FlightForm& a, const FlightForm& b) {
    return a.name == b.name || (a.move == b.move && a.speed == b.speed && a.climb == b.climb && a.drain == b.drain && a.turn == b.turn);
}

float topFlightSpeed(ClassId cls, int form) {
    Runner run(cls, form);
    float top = 0;
    for (int i = 0; i < 180; ++i) {
        PlayerInput in;
        in.move = {0, 1}, in.jump = i == 0, in.jumpHeld = true;
        run.hero().steam = run.hero().maxSteam;
        run.step(in);
        if (run.hero().steamBoosting) top = std::max(top, length(run.hero().anim.velocity));
    }
    return top;
}
}  // namespace

TEST("Bewegung der Pfade: jeder Pfad weicht so weit und so lange aus, wie seine Form sagt") {
    for (const ClassId cls : CLASSES)
        for (int form = 0; form < ATTACK_FORMS; ++form) {
            const DodgeForm& dodge = formOf(cls, form).dodge;
            const Leap leap = leapOf(cls, form);
            CHECK_NEAR(leap.metres, dodge.distance, 0.2f * dodge.distance);
            CHECK_NEAR(leap.seconds, dodge.burst, 1.6f * FRAME);
            CHECK_NEAR(leap.energy, dodge.energy, 1.5f);
        }
}

TEST("Bewegung der Pfade: die Wirkung einer Form tritt ein, die schlichte hat keine") {
    for (const ClassId cls : CLASSES)
        for (int form = 0; form < ATTACK_FORMS; ++form) {
            const bool changes = formOf(cls, form).dodge.carrier != AbilityId::None;
            CHECK_EQ(leapOf(cls, form).evolved > 0, changes);
            CHECK_EQ(changes, form != PLAIN_FORM);
        }
}

TEST("Bewegung der Pfade: jede Form einer Klasse unterscheidet sich von den anderen") {
    for (const ClassId cls : CLASSES)
        for (int one = 0; one < ATTACK_FORMS; ++one)
            for (int other = one + 1; other < ATTACK_FORMS; ++other) {
                CHECK(!sameDodge(formOf(cls, one).dodge, formOf(cls, other).dodge));
                CHECK(!sameFlight(formOf(cls, one).flight, formOf(cls, other).flight));
            }
}

TEST("Bewegung der Pfade: im Flug zaehlt die Form") {
    constexpr int WIND = 4;
    CHECK(topFlightSpeed(ClassId::Ronin, WIND) > topFlightSpeed(ClassId::Ronin, PLAIN_FORM) + 1);
}

TEST("Bewegung der Pfade: Haltungen laufen glatt und kehren zur Ruhe zurueck") {
    constexpr float BURST = 0.2f, LENGTH = 0.28f, TICK = 1.0f / 240, SMOOTH = 0.09f, REST = 0.03f;
    for (int m = 1; m < int(DodgeMove::Count); ++m)
        for (const Vec2 way : {Vec2{0, 1}, Vec2{1, 0}}) {
            SkillPose last = dodgePose(DodgeMove(m), way, 0, BURST, LENGTH);
            for (float t = TICK; t <= LENGTH; t += TICK) {
                const SkillPose now = dodgePose(DodgeMove(m), way, t, BURST, LENGTH);
                CHECK(std::max({std::abs(now.drop - last.drop), std::abs(now.lunge - last.lunge), std::abs(now.side - last.side), std::abs(now.hop - last.hop)}) < SMOOTH);
                last = now;
            }
            const SkillPose end = dodgePose(DodgeMove(m), way, LENGTH, BURST, LENGTH);
            CHECK(std::max({end.rightWeight, end.drop, std::abs(end.lunge), std::abs(end.side), end.hop}) < REST);
            CHECK(std::abs(std::remainder(end.spin, 2 * PI)) < 0.05f && std::abs(std::remainder(end.tumble, 2 * PI)) < 0.05f);
        }
    for (int m = 0; m < int(FlightMove::Count); ++m)
        for (const float k : {0.0f, 0.5f, 1.0f}) CHECK(std::abs(flightPosture(FlightMove(m), k, 1.3f).bodyPitch) <= 0.9f);
}
