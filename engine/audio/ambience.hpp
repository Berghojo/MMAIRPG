#pragma once
// Ambience logic on the game thread (pure, GL-free, tested): which background bed plays how loud
// (crossfaded over ~2 s when the listener changes place), the environment's reverb, and a small pool
// of positional loop voices for steam vents near the listener.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace mm {

enum class Bed : uint8_t { World, City, Undercity, Count };
constexpr size_t BEDS = size_t(Bed::Count);
using BedWeights = std::array<float, BEDS>;

/** Mix level of each bed (voice gain): with loops normalised to LOOP_RMS (-20 dBFS) and the centred pan
 * (-3 dB) the beds sit at about -39.5 (wind), -37 (city) and -36 dBFS RMS (Undercity): clearly under
 * footsteps and combat. */
inline float bedLevel(Bed b) {
    constexpr float level[BEDS] = {0.15f, 0.2f, 0.22f};
    return level[size_t(b)];
}

/** Where the listener is -> target weights (sum 1): the Undercity while a run is active, otherwise the
 * open world blending into the city with the district's plateau mask (0 outside .. 1 in the streets). */
inline BedWeights bedTargets(bool undercity, float cityMask) {
    if (undercity) return {0, 0, 1};
    const float x = std::clamp((cityMask - 0.15f) / 0.7f, 0.0f, 1.0f);
    const float c = x * x * (3 - 2 * x);
    return {1 - c, c, 0};
}

/** Moves the bed weights linearly towards their targets (a full swap takes `fadeSec`) and turns them
 * into equal-power gains (uncorrelated beds: the summed power stays constant through a crossfade). */
class BedFader {
public:
    explicit BedFader(float fadeSec = 2.0f) : fade_(fadeSec) {}
    void snap(const BedWeights& target) { w_ = target; }
    void update(const BedWeights& target, float dt) {
        const float step = fade_ > 0 ? dt / fade_ : 1.0f;
        for (size_t i = 0; i < BEDS; ++i) w_[i] += std::clamp(target[i] - w_[i], -step, step);
    }
    float weight(Bed b) const { return w_[size_t(b)]; }
    /** Equal-power gain of a bed: sqrt of its share of the summed weights. */
    float gain(Bed b) const {
        float sum = 0;
        for (float w : w_) sum += w;
        return sum > 1e-6f ? std::sqrt(std::max(0.0f, w_[size_t(b)]) / sum) : 0.0f;
    }
    const BedWeights& weights() const { return w_; }

private:
    float fade_;
    BedWeights w_{1, 0, 0};
};

/** Reverb send settings per environment (a breath of space on the moor, light street slap, a big wet cistern below). */
struct ReverbSetting {
    float wet = 0, room = 0.5f, damp = 0.5f;
};
inline ReverbSetting environmentReverb(const BedWeights& w) {
    constexpr ReverbSetting env[BEDS] = {{0.04f, 0.35f, 0.6f}, {0.10f, 0.55f, 0.45f}, {0.32f, 0.88f, 0.3f}};
    ReverbSetting r{0, 0, 0};
    float sum = 0;
    for (size_t i = 0; i < BEDS; ++i) {
        r.wet += env[i].wet * w[i], r.room += env[i].room * w[i], r.damp += env[i].damp * w[i];
        sum += w[i];
    }
    if (sum > 1e-6f) r.room /= sum, r.damp /= sum, r.wet /= sum;
    return r;
}

/** At most VOICES looping emitters among many fixed positions: the nearest within `startDist` play,
 * a playing one stops beyond `stopDist` (hysteresis), and a clearly nearer emitter takes the farthest
 * slot (one swap per update, so walking along a row of vents never thrashes). */
class LoopPool {
public:
    static constexpr int VOICES = 4;
    struct Slot {
        int index = -1;       // into the emitter list
        uint32_t handle = 0;  // mixer voice
    };
    float startDist = 16, stopDist = 20, swapMargin = 4;

    /** `start(i)` starts emitter i and returns its voice (0: failed, retried later), `stop(handle)` ends one.
     * `listId` identifies the emitter list: a different list stops every slot first. */
    template <class Start, class Stop>
    void update(Vec3 listener, const std::vector<Vec3>& emitters, int listId, Start&& start, Stop&& stop) {
        if (listId != list_) {
            clear(stop);
            list_ = listId;
        }
        auto dist = [&](int i) { return length(emitters[size_t(i)] - listener); };
        for (Slot& s : slots_)
            if (s.index >= 0 && (size_t(s.index) >= emitters.size() || dist(s.index) > stopDist)) {
                stop(s.handle);
                s = {};
            }
        auto playing = [&](int i) {
            for (const Slot& s : slots_)
                if (s.index == i) return true;
            return false;
        };
        auto nearestFree = [&](float& d) {
            int best = -1;
            d = startDist;
            for (int i = 0; i < int(emitters.size()); ++i)
                if (const float di = dist(i); di < d && !playing(i)) d = di, best = i;
            return best;
        };
        for (Slot& s : slots_) {
            if (s.index >= 0) continue;
            float d;
            const int i = nearestFree(d);
            if (i < 0) return;  // nothing more in range: no swap needed either
            if (const uint32_t h = start(i)) s = {i, h};
            else return;
        }
        // full: a clearly nearer emitter replaces the farthest playing one
        float d;
        const int i = nearestFree(d);
        if (i < 0) return;
        Slot* far = &slots_[0];
        for (Slot& s : slots_)
            if (dist(s.index) > dist(far->index)) far = &s;
        if (d + swapMargin < dist(far->index)) {
            stop(far->handle);
            *far = {};
            if (const uint32_t h = start(i)) *far = {i, h};
        }
    }
    template <class Stop>
    void clear(Stop&& stop) {
        for (Slot& s : slots_)
            if (s.index >= 0) stop(s.handle), s = {};
    }
    int active() const {
        int n = 0;
        for (const Slot& s : slots_) n += s.index >= 0;
        return n;
    }
    const std::array<Slot, VOICES>& slots() const { return slots_; }

private:
    std::array<Slot, VOICES> slots_{};
    int list_ = -1;
};

}  // namespace mm
