#pragma once
#include <deque>
#include <unordered_map>

#include "engine/net/protocol.hpp"

namespace mm {

struct InterpolatedEntity : EntityState {
    bool moving = false;
};

/**
 * Entity interpolation: remote entities are shown `delay` seconds in the past and
 * blended between the two snapshots around that time - hides jitter and low tick rates.
 */
class SnapshotInterpolator {
public:
    explicit SnapshotInterpolator(double delay = 0.12) : delay_(delay) {}

    void push(Snapshot s, double localTime);
    double renderTime(double localTime) const { return localTime + offset_ - delay_; }
    void sample(double localTime, std::unordered_map<int, InterpolatedEntity>& out);
    size_t size() const { return buffer_.size(); }

private:
    std::deque<Snapshot> buffer_;
    double delay_;
    double offset_ = 0;  // estimated serverTime - localTime
    bool hasOffset_ = false;
};

}  // namespace mm
