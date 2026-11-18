#pragma once
// MAPS: the elevator ride between two maps as a small pure state machine (no GL, unit-tested). The client
// (game.cpp) feeds it the frame time, swaps the map on the single frame `swapNow()` reports, and reads the
// fade, the cage gate and the cage height from it for drawing. Input is ignored while a ride runs.
//
//   Closing    the party steps into the cage, the gate shuts behind it  (fade 0)
//   Descending the cage sinks into the shaft, the screen fades to black (fade 0 -> 1)
//   Loading    one frame at full black: the old map is unloaded, the new one built, the party moved
//   Arriving   the cage rises into the destination headframe            (fade 1 -> 0)
//   Opening    the gate opens, the party steps out, control returns    (fade 0)
//
// The sim keeps the party at the lift's arrival point the whole time; stepping into and out of the cage is
// drawn only (inCage() blends the drawn position towards the cage centre).
#include "game/content/maps.hpp"

namespace game {

class Travel {
public:
    enum class Phase : uint8_t { Idle, Closing, Descending, Loading, Arriving, Opening };
    static constexpr float CLOSE_TIME = 1.0f, DESCEND_TIME = 1.4f, ARRIVE_TIME = 1.2f, OPEN_TIME = 1.0f;
    static constexpr float CAGE_DROP = 6.0f;  // metres the cage sinks / rises while visible

    /** Starts a ride from lift `fromElevator` of `from` to `to` / `toElevator`; false while one is running. */
    bool start(MapId from, int fromElevator, MapId to, int toElevator);
    /** Advances the ride. */
    void update(float dt);
    /** True on the one Loading step: switch the map now, then call `loaded()`. */
    bool swapNow() const { return phase_ == Phase::Loading; }
    void loaded();

    Phase phase() const { return phase_; }
    bool active() const { return phase_ != Phase::Idle; }
    MapId from() const { return from_; }
    MapId to() const { return to_; }
    /** The lift the party rides in: the departure lift until the swap, then the arrival lift. */
    int elevator() const { return phase_ <= Phase::Loading ? fromElevator_ : toElevator_; }
    /** Black overlay 0..1. */
    float fade() const;
    /** Cage gate 0 open .. 1 shut. */
    float gate() const;
    /** How far the riders are drawn inside the cage: 0 at the arrival point .. 1 at the cage centre. */
    float inCage() const;
    /** Cage floor offset below the landing (m, <= 0). */
    float cageOffset() const;

private:
    Phase phase_ = Phase::Idle;
    float t_ = 0;  // seconds in the current phase
    MapId from_ = MapId::Count, to_ = MapId::Count;
    int fromElevator_ = -1, toElevator_ = -1;
};

}  // namespace game
