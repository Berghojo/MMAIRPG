#include "engine/net/interpolation.hpp"

#include <algorithm>

namespace mm {

void SnapshotInterpolator::push(Snapshot s, double localTime) {
    const double off = s.time - localTime;
    if (!hasOffset_) {
        offset_ = off;
        hasOffset_ = true;
    } else {
        // follow the clock slowly, but jump forward at once if packets arrive earlier
        offset_ = off > offset_ ? off : offset_ + (off - offset_) * 0.05;
    }
    if (!buffer_.empty() && s.time <= buffer_.back().time) return;  // stale / duplicate
    buffer_.push_back(std::move(s));
    if (buffer_.size() > 64) buffer_.pop_front();
}

void SnapshotInterpolator::sample(double localTime, std::unordered_map<int, InterpolatedEntity>& out) {
    out.clear();
    if (buffer_.empty()) return;
    const double t = renderTime(localTime);
    while (buffer_.size() > 2 && buffer_[1].time <= t) buffer_.pop_front();

    const Snapshot* a = &buffer_.front();
    const Snapshot* c = a;
    if (t >= buffer_.back().time) {
        a = c = &buffer_.back();  // starved: hold newest state, no extrapolation
    } else if (t > buffer_.front().time) {
        for (size_t i = 0; i + 1 < buffer_.size(); ++i)
            if (buffer_[i].time <= t && t <= buffer_[i + 1].time) {
                a = &buffer_[i];
                c = &buffer_[i + 1];
                break;
            }
    }
    const double span = c->time - a->time;
    const double k = span > 0 ? std::clamp((t - a->time) / span, 0.0, 1.0) : 0.0;
    std::unordered_map<int, const EntityState*> prev;
    for (const auto& e : a->entities) prev[e.id] = &e;
    for (const auto& e : c->entities) {
        InterpolatedEntity ie;
        static_cast<EntityState&>(ie) = e;
        if (auto it = prev.find(e.id); it != prev.end()) {
            const EntityState& p = *it->second;
            ie.x = p.x + (e.x - p.x) * k;
            ie.y = p.y + (e.y - p.y) * k;
            ie.hp = k < 0.5 ? p.hp : e.hp;
            ie.moving = p.x != e.x || p.y != e.y;
        }
        out.emplace(e.id, std::move(ie));
    }
}

}  // namespace mm
