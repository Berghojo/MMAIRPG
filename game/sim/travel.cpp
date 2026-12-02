#include "game/sim/travel.hpp"

#include <algorithm>

namespace game {

namespace {
float ease(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
}

bool Travel::start(MapId from, int fromElevator, MapId to, int toElevator, TransitMode mode) {
    if (active()) return false;
    from_ = from, to_ = to;
    mode_ = mode;
    fromElevator_ = fromElevator, toElevator_ = toElevator;
    phase_ = Phase::Closing;
    t_ = 0;
    return true;
}

void Travel::update(float dt) {
    if (phase_ == Phase::Idle || phase_ == Phase::Loading) return;
    t_ += std::max(dt, 0.0f);
    auto next = [&](float len, Phase p) {
        if (t_ < len) return;
        t_ = 0;
        phase_ = p;
    };
    switch (phase_) {
        case Phase::Closing: next(CLOSE_TIME, Phase::Descending); break;
        case Phase::Descending: next(DESCEND_TIME, Phase::Loading); break;
        case Phase::Arriving: next(ARRIVE_TIME, Phase::Opening); break;
        case Phase::Opening: next(OPEN_TIME, Phase::Idle); break;
        default: break;
    }
}

void Travel::loaded() {
    if (phase_ != Phase::Loading) return;
    phase_ = Phase::Arriving;
    t_ = 0;
}

float Travel::fade() const {
    switch (phase_) {
        case Phase::Descending: return ease(t_ / DESCEND_TIME);
        case Phase::Loading: return 1;
        case Phase::Arriving: return 1 - ease(t_ / ARRIVE_TIME);
        default: return 0;
    }
}

float Travel::gate() const {
    switch (phase_) {
        case Phase::Closing: return ease(t_ / CLOSE_TIME * 2 - 1);
        case Phase::Descending:
        case Phase::Loading:
        case Phase::Arriving: return 1;
        case Phase::Opening: return 1 - ease(t_ / OPEN_TIME * 2);
        default: return 0;
    }
}

float Travel::inCage() const {
    switch (phase_) {
        case Phase::Closing: return ease(t_ / CLOSE_TIME * 2);
        case Phase::Descending:
        case Phase::Loading:
        case Phase::Arriving: return 1;
        case Phase::Opening: return 1 - ease(t_ / OPEN_TIME * 2 - 1);
        default: return 0;
    }
}

float Travel::trainOffset() const {
    if (mode_ != TransitMode::Train) return 0;
    switch (phase_) {
        case Phase::Descending: {
            const float t = std::clamp(t_ / DESCEND_TIME, 0.0f, 1.0f);
            return TRAIN_RUN * t * t;
        }
        case Phase::Loading: return TRAIN_RUN;
        case Phase::Arriving: {
            const float t = 1 - std::clamp(t_ / ARRIVE_TIME, 0.0f, 1.0f);
            return -TRAIN_RUN * t * t;
        }
        default: return 0;
    }
}

float Travel::cageOffset() const {
    if (mode_ != TransitMode::Elevator) return 0;
    switch (phase_) {
        case Phase::Descending: return -CAGE_DROP * ease(t_ / DESCEND_TIME);
        case Phase::Loading: return -CAGE_DROP;
        case Phase::Arriving: return -CAGE_DROP * (1 - ease(t_ / ARRIVE_TIME));
        default: return 0;
    }
}

}
