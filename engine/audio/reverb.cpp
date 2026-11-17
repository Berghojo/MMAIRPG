#include "engine/audio/reverb.hpp"

#include <algorithm>
#include <cmath>

namespace mm {

namespace {
// Freeverb's tunings at 44.1 kHz, rescaled to the mixer's 48 kHz; mutually prime-ish so the echoes don't line up
constexpr int COMB_TUNING[Reverb::COMBS] = {1116, 1188, 1277, 1356, 1422, 1491};
constexpr int AP_TUNING[Reverb::ALLPASSES] = {556, 441, 341};
constexpr int SPREAD = 23;  // right channel: slightly longer lines (decorrelates the two sides)
constexpr float SCALE = 48000.0f / 44100.0f;

/** Flushes values that would become denormals (the decaying tail would otherwise slow the CPU down). */
inline float undenormal(float x) { return (x + 1e-20f) - 1e-20f; }
}  // namespace

Reverb::Reverb() {
    int at = 0;
    for (int ch = 0; ch < 2; ++ch) {
        for (int k = 0; k < COMBS; ++k) {
            Line& l = comb_[size_t(ch * COMBS + k)];
            l.start = at;
            l.len = int(float(COMB_TUNING[k] + ch * SPREAD) * SCALE);
            at += l.len;
        }
        for (int k = 0; k < ALLPASSES; ++k) {
            Line& l = ap_[size_t(ch * ALLPASSES + k)];
            l.start = at;
            l.len = int(float(AP_TUNING[k] + ch * SPREAD) * SCALE);
            at += l.len;
        }
    }
    // at <= mem_.size() is checked by the unit test (Reverb: Impulsantwort ...)
}

void Reverb::set(float wet, float room, float damp) {
    wetT_ = std::clamp(wet, 0.0f, 1.0f);
    roomT_ = std::clamp(room, 0.0f, 1.0f);
    dampT_ = std::clamp(damp, 0.0f, 1.0f);
}

void Reverb::snap() {
    wet_ = wetT_;
    fb_ = 0.7f + 0.28f * roomT_;
    damp_ = 0.4f * dampT_;
}

void Reverb::clear() {
    mem_.fill(0.0f);
    for (Line& l : comb_) l.idx = 0, l.store = 0;
    for (Line& l : ap_) l.idx = 0;
}

void Reverb::process(const float* in, float* out, int n) {
    const float fbT = 0.7f + 0.28f * roomT_, dampT = 0.4f * dampT_;
    if (wet_ < 1e-5f && wetT_ < 1e-5f) {  // fully dry (outdoors): no work; restart from silence later
        wet_ = wetT_, fb_ = fbT, damp_ = dampT;
        if (!idle_) clear(), idle_ = true;
        return;
    }
    idle_ = false;
    constexpr float GLIDE = 0.0005f;  // ~40 ms parameter glide
    float* mem = mem_.data();
    for (int i = 0; i < n; ++i) {
        wet_ += (wetT_ - wet_) * GLIDE;
        fb_ += (fbT - fb_) * GLIDE;
        damp_ += (dampT - damp_) * GLIDE;
        const float x = in[i] * 0.015f;  // Freeverb's fixed input gain (6 combs sum up)
        for (int ch = 0; ch < 2; ++ch) {
            float acc = 0;
            for (int k = 0; k < COMBS; ++k) {
                Line& l = comb_[size_t(ch * COMBS + k)];
                float& cell = mem[l.start + l.idx];
                const float y = cell;
                l.store = undenormal(y * (1 - damp_) + l.store * damp_);
                cell = x + l.store * fb_;
                if (++l.idx >= l.len) l.idx = 0;
                acc += y;
            }
            for (int k = 0; k < ALLPASSES; ++k) {
                Line& l = ap_[size_t(ch * ALLPASSES + k)];
                float& cell = mem[l.start + l.idx];
                const float b = cell;
                cell = undenormal(acc + b * 0.5f);
                acc = b - acc;
                if (++l.idx >= l.len) l.idx = 0;
            }
            out[2 * i + ch] += acc * wet_ * 3.0f;
        }
    }
}

}  // namespace mm
