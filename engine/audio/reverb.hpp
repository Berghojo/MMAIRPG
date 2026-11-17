#pragma once
// Cheap stereo reverb for the mixer's send (audio thread): a Schroeder / Freeverb-style network of
// damped feedback combs in parallel followed by allpasses in series, per channel with a small stereo
// spread. All delay lines live in one fixed array (no allocations), processing is block-based, and the
// parameters glide per sample so environment changes never click.
#include <array>
#include <cstddef>

namespace mm {

class Reverb {
public:
    static constexpr int COMBS = 6, ALLPASSES = 3;
    static constexpr int MEMORY = 24000;  // samples of delay memory (~0.5 s)

    Reverb();
    /** Targets: wet level (0 = off), room size 0..1 (tail length), damping 0..1 (high-frequency loss). */
    void set(float wet, float room, float damp);
    /** Jumps to the targets (tests, first use). */
    void snap();
    /** Adds the reverb of the mono `in` (n samples) to the interleaved stereo `out`. */
    void process(const float* in, float* out, int n);
    /** Clears every delay line (silence). */
    void clear();
    float wet() const { return wet_; }
    /** Samples of delay memory the lines use (must fit the fixed array). */
    int memoryUsed() const { return ap_.back().start + ap_.back().len; }

private:
    struct Line {
        int start = 0, len = 1, idx = 0;
        float store = 0;  // comb damping state
    };
    std::array<Line, COMBS * 2> comb_{};
    std::array<Line, ALLPASSES * 2> ap_{};
    std::array<float, MEMORY> mem_{};  // all delay lines
    float wetT_ = 0, roomT_ = 0.5f, dampT_ = 0.4f;
    float wet_ = 0, fb_ = 0.8f, damp_ = 0.4f;
    bool idle_ = false;
};

}  // namespace mm
