#pragma once
#include "game/content/maps.hpp"

namespace game {

class Travel {
public:
    enum class Phase : uint8_t { Idle, Closing, Descending, Loading, Arriving, Opening };
    static constexpr float CLOSE_TIME = 1.0f, DESCEND_TIME = 1.4f, ARRIVE_TIME = 1.2f, OPEN_TIME = 1.0f;
    static constexpr float CAGE_DROP = 6.0f;
    static constexpr float TRAIN_RUN = 70.0f;

    bool start(MapId from, int fromElevator, MapId to, int toElevator, TransitMode mode = TransitMode::Elevator);
    void update(float dt);
    bool swapNow() const { return phase_ == Phase::Loading; }
    void loaded();

    Phase phase() const { return phase_; }
    bool active() const { return phase_ != Phase::Idle; }
    MapId from() const { return from_; }
    MapId to() const { return to_; }
    TransitMode mode() const { return mode_; }
    int elevator() const { return phase_ <= Phase::Loading ? fromElevator_ : toElevator_; }
    float fade() const;
    float gate() const;
    float inCage() const;
    float cageOffset() const;
    float trainOffset() const;

private:
    Phase phase_ = Phase::Idle;
    float t_ = 0;
    MapId from_ = MapId::Count, to_ = MapId::Count;
    TransitMode mode_ = TransitMode::Elevator;
    int fromElevator_ = -1, toElevator_ = -1;
};

}
