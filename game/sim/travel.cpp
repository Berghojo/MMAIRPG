#include "game/sim/travel.hpp"

#include <algorithm>

namespace game {

namespace {
float ease(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
}  // namespace

bool Travel::start(MapId from, int fromElevator, MapId to, int toElevator) {
    if (active()) return false;
    from_ = from, to_ = to;
    fromElevator_ = fromElevator, toElevator_ = toElevator;
    phase_ = Phase::Closing;
    t_ = 0;
    return true;
}

void Travel::update(float dt) {
    if (phase_ == Phase::Idle || phase_ == Phase::Loading) return;  // Loading waits for loaded()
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
    case Phase::Closing: return ease(t_ / CLOSE_TIME * 2 - 1);  // second half: the party is in
    case Phase::Descending:
    case Phase::Loading:
    case Phase::Arriving: return 1;
    case Phase::Opening: return 1 - ease(t_ / OPEN_TIME * 2);    // first half: then the party steps out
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

float Travel::cageOffset() const {
    switch (phase_) {
    case Phase::Descending: return -CAGE_DROP * ease(t_ / DESCEND_TIME);
    case Phase::Loading: return -CAGE_DROP;
    case Phase::Arriving: return -CAGE_DROP * (1 - ease(t_ / ARRIVE_TIME));
    default: return 0;
    }
}

}  // namespace game
