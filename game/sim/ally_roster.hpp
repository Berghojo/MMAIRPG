#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/content/ally_defs.hpp"

namespace game {

constexpr int MOST_ALLIES = 12;
constexpr int LOWEST_READINESS = 0, USUAL_READINESS = 2, HIGHEST_READINESS = 3;
constexpr float CHAMPION_REST_SECONDS = 600.0f;

/** Which defenders answer a call; the champion stands in for one of the line. */
struct AllyRoster {
    int line = 0, specialist = 0, support = 0;
    bool champion = false;

    int total() const { return line + specialist + support + (champion ? 1 : 0); }
};

enum class AllyCall : uint8_t { Event, Escalation, Titan };

/** `lot` is a seeded number: it settles who comes when there is only room for one helper, and whether a champion joins an event. */
AllyRoster allyRoster(int readiness, AllyCall call, bool championReady, uint32_t lot);

/** Direct damage of the defenders is bought with damage dealt by heroes, so it stays a fixed share of the fight. */
struct AllyLedger {
    float hero = 0, allied = 0;
    float credit = 0, startup = 0;

    void open(float grant) { credit = startup = grant; }
    void earn(float dealt, float share, float most) { hero += dealt, credit = std::max(credit, std::min(credit + dealt * share, most)); }
    float spend(float wanted) {
        const float paid = std::clamp(wanted, 0.0f, credit);
        credit -= paid, allied += paid;
        return paid;
    }
};

enum class AllyMode : uint8_t { Arrive, Hold, Retreat, Cheer, Leave };

struct AllyState {
    int unit = -1;
    int squad = 0, anchor = 0;
    AllyMode mode = AllyMode::Arrive;
    float modeTime = 0;
    std::array<float, ALLY_ABILITIES> cooldown{};
    std::array<float, ALLY_BARKS> barkRest{};
    int cast = -1;
    bool released = false;
    int target = 0;
    float pause = 0;
    mm::Vec2 post;
    mm::Vec2 postOf{1e9f, 1e9f};
    int turns = 0;
    float detour = 0;

    bool active() const { return unit >= 0; }
    bool leaving() const { return mode == AllyMode::Cheer || mode == AllyMode::Leave; }
};

/** An opening a defender has laid on a foe: the next ordinary hits of any hero use it up. */
struct AllyMark {
    int unit = -1, ability = 0;
    float left = 0;
    int hits = 0;

    bool active() const { return left > 0 && hits > 0; }
};

struct AllySquad {
    int id = 0;
    int event = 0, checkpoint = -1;
    mm::Vec2 focus, gate, front{0, 1};
    float floor = 0, gateFloor = 0;
    float quiet = 0, absent = 0;
    bool settled = false, won = false;
    AllyLedger ledger;

    bool titan() const { return checkpoint >= 0; }
};

struct AllyCue {
    enum Kind : uint8_t { Cast, Release, Bark, Arrive, Depart } kind = Cast;
    int ally = 0;
    int index = 0;
    int target = 0;
};

}  // namespace game
